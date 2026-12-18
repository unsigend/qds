/* qds - A minimal, modern data structure library in C
 * Copyright (C) 2026 - 2027 Yixiang Qiu. All rights reserved.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <errno.h>
#include <limits.h>
#include <string.h>

#include <qds/common.h>
#include <qds/list.h>

static inline struct qds_list_node *alloc_node(struct qds_list *list,
                                               void *data)
{
    struct qds_list_node *node;

    node = list->allocator->alloc(list->allocator->ctx, sizeof(*node));
    if (node == NULL)
        return NULL;

    if (list->dup) {
        node->data = list->dup(data);
        if (node->data == NULL) {
            list->allocator->free(list->allocator->ctx, node);
            return NULL;
        }
    } else
        node->data = data;
    node->next = NULL;
    node->prev = NULL;

    return node;
}

void qds_list_init(struct qds_list *list, void *(*dup_fn)(const void *data),
                   void (*free_fn)(void *data),
                   const struct qds_allocator *allocator)
{
    memset(list, 0, sizeof(*list));

    list->dup = dup_fn;
    list->free = free_fn;
    if (allocator == NULL)
        list->allocator = &qds_allocator_libc;
    else
        list->allocator = allocator;

    list->head.next = &list->head;
    list->head.prev = &list->head;
}

void qds_list_free(struct qds_list *list)
{
    if (list == NULL)
        return;

    qds_list_clear(list);
}

void qds_list_clear(struct qds_list *list)
{
    if (list->len == 0)
        return;

    struct qds_list_node *node = list->head.next;
    struct qds_list_node *next;

    while (node != &list->head) {
        next = node->next;
        if (list->free)
            list->free(node->data);
        list->allocator->free(list->allocator->ctx, node);
        node = next;
    }

    list->head.next = &list->head;
    list->head.prev = &list->head;
    list->len = 0;
}

int qds_list_insert(struct qds_list *list, struct qds_list_node *pos,
                    void *data)
{
    struct qds_list_node *node;

    node = alloc_node(list, data);
    if (node == NULL)
        return -ENOMEM;

    node->next = pos;
    node->prev = pos->prev;
    pos->prev = node;
    node->prev->next = node;
    list->len++;

    return 0;
}

void qds_list_del(struct qds_list *list, struct qds_list_node *node,
                  void **store)
{
    if (node == &list->head)
        return;

    if (store != NULL)
        *store = node->data;
    else if (list->free)
        list->free(node->data);

    node->prev->next = node->next;
    node->next->prev = node->prev;
    list->allocator->free(list->allocator->ctx, node);
    list->len--;
}

size_t qds_list_del_if(struct qds_list *list,
                       int (*pred)(const void *data, void *ctx), void *ctx)
{
    size_t count = 0;
    struct qds_list_node *node, *next;

    for (node = qds_list_begin(list); node != qds_list_end(list); node = next) {
        next = qds_list_next(node);
        if (pred(qds_list_data(node), ctx)) {
            qds_list_del(list, node, NULL);
            count++;
        }
    }

    return count;
}

int qds_list_push_back(struct qds_list *list, void *data)
{
    return qds_list_insert(list, qds_list_end(list), data);
}

int qds_list_push_front(struct qds_list *list, void *data)
{
    return qds_list_insert(list, qds_list_begin(list), data);
}

int qds_list_pop_back(struct qds_list *list, void **store)
{
    if (qds_list_empty(list))
        return -ENOENT;

    qds_list_del(list, list->head.prev, store);

    return 0;
}

int qds_list_pop_front(struct qds_list *list, void **store)
{
    if (qds_list_empty(list))
        return -ENOENT;

    qds_list_del(list, list->head.next, store);

    return 0;
}

/* Merge two sorted singly linked (next only, NULL-terminated) runs. On equal
 * keys the node from a comes first, so a must hold the earlier elements. */
static struct qds_list_node *merge(struct qds_list_node *a,
                                   struct qds_list_node *b,
                                   int (*cmp)(const void *, const void *))
{
    struct qds_list_node dummy;
    struct qds_list_node *tail = &dummy;

    while (a && b) {
        if (cmp(b->data, a->data) < 0) {
            tail->next = b;
            b = b->next;
        } else {
            tail->next = a;
            a = a->next;
        }
        tail = tail->next;
    }
    tail->next = a ? a : b;

    return dummy.next;
}

/* Detach the nodes of list as a NULL-terminated chain (next only) and leave
 * the list empty. Returns NULL for an empty list. */
static struct qds_list_node *detach(struct qds_list *list)
{
    struct qds_list_node *first = list->head.next;

    if (list->len == 0)
        return NULL;

    list->head.prev->next = NULL;
    list->head.next = &list->head;
    list->head.prev = &list->head;

    return first;
}

/* Link a NULL-terminated chain back into list: restore prev links and close
 * the ring through the sentinel. Does not touch len. */
static void attach(struct qds_list *list, struct qds_list_node *first)
{
    struct qds_list_node *prev = &list->head;

    for (; first; first = first->next) {
        first->prev = prev;
        prev->next = first;
        prev = first;
    }
    prev->next = &list->head;
    list->head.prev = prev;
}

/* Bottom-up merge sort, as libstdc++ std::list::sort: bins[i] holds a sorted
 * run of 2^i nodes (or NULL). Each node is carried up like a binary counter.
 * Higher bins hold earlier elements, so they are always the left operand of
 * merge(), which keeps the sort stable. O(n log n), no allocation. */
void qds_list_sort(struct qds_list *list,
                   int (*cmp)(const void *, const void *))
{
    struct qds_list_node *bins[sizeof(size_t) * CHAR_BIT];
    struct qds_list_node *node, *next, *carry;
    size_t fill = 0, i;

    if (qds_list_size(list) < 2)
        return;

    for (node = detach(list); node; node = next) {
        next = node->next;
        node->next = NULL;

        carry = node;
        for (i = 0; i < fill && bins[i]; i++) {
            carry = merge(bins[i], carry, cmp);
            bins[i] = NULL;
        }
        bins[i] = carry;
        if (i == fill)
            fill++;
    }

    /* Lower bins hold later elements: fold them in from the bottom. */
    carry = NULL;
    for (i = 0; i < fill; i++) {
        if (bins[i])
            carry = merge(bins[i], carry, cmp);
    }

    attach(list, carry);
}

void qds_list_merge(struct qds_list *list, struct qds_list *other,
                    int (*cmp)(const void *, const void *))
{
    struct qds_list_node *a, *b;

    if (list == other || other->len == 0)
        return;

    a = detach(list);
    b = detach(other);
    attach(list, merge(a, b, cmp));

    list->len += other->len;
    other->len = 0;
}

void qds_list_reverse(struct qds_list *list)
{
    struct qds_list_node *node = &list->head;
    struct qds_list_node *next;

    /* Swap next and prev of every node, sentinel included. */
    do {
        next = node->next;
        node->next = node->prev;
        node->prev = next;
        node = next;
    } while (node != &list->head);
}
