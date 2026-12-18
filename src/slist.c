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

#include <qds/slist.h>

static inline struct qds_slist_node *alloc_node(struct qds_slist *slist,
                                                void *data)
{
    struct qds_slist_node *node;

    node = slist->allocator->alloc(slist->allocator->ctx, sizeof(*node));
    if (node == NULL)
        return NULL;

    if (slist->dup) {
        node->data = slist->dup(data);
        if (node->data == NULL) {
            slist->allocator->free(slist->allocator->ctx, node);
            return NULL;
        }
    } else
        node->data = data;
    node->next = NULL;

    return node;
}

void qds_slist_init(struct qds_slist *slist, void *(*dup_fn)(const void *data),
                    void (*free_fn)(void *data),
                    const struct qds_allocator *allocator)
{
    memset(slist, 0, sizeof(*slist));

    slist->dup = dup_fn;
    slist->free = free_fn;
    if (allocator == NULL)
        slist->allocator = &qds_allocator_libc;
    else
        slist->allocator = allocator;
}

void qds_slist_free(struct qds_slist *slist)
{
    if (slist == NULL)
        return;

    qds_slist_clear(slist);
}

void qds_slist_clear(struct qds_slist *slist)
{
    if (slist->len == 0)
        return;

    struct qds_slist_node *node = slist->head.next;
    struct qds_slist_node *next;

    while (node) {
        next = node->next;
        if (slist->free)
            slist->free(node->data);
        slist->allocator->free(slist->allocator->ctx, node);
        node = next;
    }

    slist->head.next = NULL;
    slist->len = 0;
}

int qds_slist_insert_after(struct qds_slist *slist, struct qds_slist_node *pos,
                           void *data)
{
    struct qds_slist_node *node;

    node = alloc_node(slist, data);
    if (node == NULL)
        return -ENOMEM;

    node->next = pos->next;
    pos->next = node;
    slist->len++;

    return 0;
}

int qds_slist_del_after(struct qds_slist *slist, struct qds_slist_node *pos,
                        void **store)
{
    struct qds_slist_node *node;

    if (qds_slist_empty(slist) || pos->next == NULL)
        return -ENOENT;

    if (store != NULL)
        *store = pos->next->data;
    else if (slist->free)
        slist->free(pos->next->data);

    node = pos->next;
    pos->next = node->next;
    slist->allocator->free(slist->allocator->ctx, node);
    slist->len--;

    return 0;
}

int qds_slist_push_front(struct qds_slist *slist, void *data)
{
    return qds_slist_insert_after(slist, qds_slist_before_begin(slist), data);
}

int qds_slist_pop_front(struct qds_slist *slist, void **store)
{
    if (qds_slist_empty(slist))
        return -ENOENT;

    qds_slist_del_after(slist, qds_slist_before_begin(slist), store);

    return 0;
}

/* Merge two sorted NULL-terminated chains. On equal keys the node from a
 * comes first, so a must hold the earlier elements. */
static struct qds_slist_node *merge(struct qds_slist_node *a,
                                    struct qds_slist_node *b,
                                    int (*cmp)(const void *, const void *))
{
    struct qds_slist_node dummy;
    struct qds_slist_node *tail = &dummy;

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

/* Same as list.c::qds_list_sort(), but for singly linked list. */
void qds_slist_sort(struct qds_slist *slist,
                    int (*cmp)(const void *, const void *))
{
    struct qds_slist_node *bins[sizeof(size_t) * CHAR_BIT];
    struct qds_slist_node *node, *next, *carry;
    size_t fill = 0, i;

    if (qds_slist_size(slist) < 2)
        return;

    for (node = slist->head.next; node; node = next) {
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

    slist->head.next = carry;
}

void qds_slist_merge(struct qds_slist *slist, struct qds_slist *other,
                     int (*cmp)(const void *, const void *))
{
    if (slist == other || other->len == 0)
        return;

    slist->head.next = merge(slist->head.next, other->head.next, cmp);
    slist->len += other->len;

    other->head.next = NULL;
    other->len = 0;
}

size_t qds_slist_del_if(struct qds_slist *slist,
                        int (*pred)(const void *data, void *ctx), void *ctx)
{
    size_t count = 0;
    struct qds_slist_node *node, *next;

    for (node = &slist->head; node->next;) {
        next = node->next;
        if (pred(next->data, ctx)) {
            qds_slist_del_after(slist, node, NULL);
            count++;

        } else
            node = next;
    }

    return count;
}

void qds_slist_reverse(struct qds_slist *slist)
{
    struct qds_slist_node *prev = NULL;
    struct qds_slist_node *node = slist->head.next;
    struct qds_slist_node *next;

    while (node) {
        next = node->next;
        node->next = prev;
        prev = node;
        node = next;
    }
    slist->head.next = prev;
}