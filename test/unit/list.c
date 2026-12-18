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

/* Unit tests for <qds/list.h>. Spec: docs/api/list.rst. */

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <qds/list.h>
#include <utest.h>

/* Node allocator: counts calls and live blocks, and can be told to fail. */
struct counting_alloc {
    struct qds_allocator base;
    size_t calls;
    size_t live;
    bool fail;
};

static void *ca_alloc(void *ctx, size_t size)
{
    struct counting_alloc *ca = ctx;
    void *p;

    ca->calls++;
    if (ca->fail)
        return NULL;
    p = malloc(size);
    if (p)
        ca->live++;
    return p;
}

static void *ca_realloc(void *ctx, void *ptr, size_t size)
{
    struct counting_alloc *ca = ctx;
    void *p;

    ca->calls++;
    if (ca->fail)
        return NULL;
    p = realloc(ptr, size);
    if (p && !ptr)
        ca->live++;
    return p;
}

static void ca_free(void *ctx, void *ptr)
{
    struct counting_alloc *ca = ctx;

    if (ptr)
        ca->live--;
    free(ptr);
}

static void *ca_aligned_alloc(void *ctx, size_t alignment, size_t size)
{
    struct counting_alloc *ca = ctx;
    void *p;

    ca->calls++;
    if (ca->fail)
        return NULL;
    p = aligned_alloc(alignment, size);
    if (p)
        ca->live++;
    return p;
}

static void counting_alloc_init(struct counting_alloc *ca)
{
    *ca = (struct counting_alloc){
        .base = {
            .ctx = ca,
            .alloc = ca_alloc,
            .realloc = ca_realloc,
            .free = ca_free,
            .aligned_alloc = ca_aligned_alloc,
        },
    };
}

/* Heap elements with counted dup / free callbacks. */
struct item {
    int key;
    int tag;
};

static size_t items_live; /* items allocated and not yet freed */
static size_t dup_calls;
static size_t free_calls;
static bool dup_fail; /* item_dup returns NULL */

static void items_reset(void)
{
    items_live = 0;
    dup_calls = 0;
    free_calls = 0;
    dup_fail = false;
}

static struct item *item_new(int key, int tag)
{
    struct item *it = malloc(sizeof(*it));

    if (it) {
        it->key = key;
        it->tag = tag;
        items_live++;
    }
    return it;
}

static void item_free(void *p)
{
    free_calls++;
    items_live--;
    free(p);
}

static void *item_dup(const void *p)
{
    const struct item *src = p;

    dup_calls++;
    if (dup_fail)
        return NULL;
    return item_new(src->key, src->tag);
}

static int key_of(const struct qds_list_node *n)
{
    return ((const struct item *)qds_list_data(n))->key;
}

/* cmp receives the stored elements themselves. */
static int cmp_item(const void *a, const void *b)
{
    int x = ((const struct item *)a)->key;
    int y = ((const struct item *)b)->key;

    return (x > y) - (x < y);
}

/*
 * True if list holds exactly keys expect[0..n): checked front to back and
 * back to front, with consistent links and the right size.
 */
static bool list_eq(struct qds_list *l, const int *expect, size_t n)
{
    struct qds_list_node *node, *end = qds_list_end(l);
    size_t i = 0;

    if (qds_list_size(l) != n || (qds_list_empty(l) != 0) != (n == 0))
        return false;
    for (node = qds_list_begin(l); node != end; node = qds_list_next(node)) {
        if (i >= n || key_of(node) != expect[i++])
            return false;
        if (qds_list_prev(qds_list_next(node)) != node)
            return false;
    }
    if (i != n)
        return false;
    for (node = qds_list_prev(end); node != end; node = qds_list_prev(node)) {
        if (i == 0 || key_of(node) != expect[--i])
            return false;
        if (qds_list_next(qds_list_prev(node)) != node)
            return false;
    }
    return i == 0 && qds_list_next(end) == qds_list_begin(l);
}

/* Push_back items with keys 0..n-1 (tags = keys), through item_dup. */
static bool push_seq(struct qds_list *l, int n)
{
    for (int i = 0; i < n; i++) {
        struct item it = {i, i};
        if (qds_list_push_back(l, &it) != 0)
            return false;
    }
    return true;
}

/* Node at position idx (idx == size gives the end). */
static struct qds_list_node *node_at(struct qds_list *l, size_t idx)
{
    struct qds_list_node *n = qds_list_begin(l);

    while (idx--)
        n = qds_list_next(n);
    return n;
}

static uint32_t rng_state;

static uint32_t rng(void)
{
    rng_state = rng_state * 1664525u + 1013904223u;
    return rng_state >> 8;
}

UTEST_CASE(qds_list_init)
{
    struct qds_list l;
    struct counting_alloc ca;

    items_reset();

    /* Default allocator, no callbacks. */
    qds_list_init(&l, NULL, NULL, NULL);
    EXPECT_EQ_UINT(qds_list_size(&l), 0);
    EXPECT_TRUE(qds_list_empty(&l));
    EXPECT_EQ_PTR(qds_list_allocator(&l), &qds_allocator_libc);
    EXPECT_EQ_PTR(qds_list_begin(&l), qds_list_end(&l));
    /* Empty sentinel points to itself. */
    EXPECT_EQ_PTR(qds_list_next(qds_list_end(&l)), qds_list_end(&l));
    EXPECT_EQ_PTR(qds_list_prev(qds_list_end(&l)), qds_list_end(&l));
    EXPECT_TRUE(list_eq(&l, NULL, 0));
    qds_list_free(&l);

    /* Custom allocator: init allocates nothing. */
    counting_alloc_init(&ca);
    qds_list_init(&l, item_dup, item_free, &ca.base);
    EXPECT_EQ_PTR(qds_list_allocator(&l), &ca.base);
    EXPECT_EQ_UINT(ca.calls, 0);
    qds_list_free(&l);
    EXPECT_EQ_UINT(ca.live, 0);
    EXPECT_EQ_UINT(dup_calls, 0);
    EXPECT_EQ_UINT(free_calls, 0);
}

UTEST_CASE(qds_list_free)
{
    struct qds_list l;
    struct counting_alloc ca;

    items_reset();
    counting_alloc_init(&ca);

    /* NULL: no-op. */
    qds_list_free(NULL);

    /* free_fn called on every element; every node released. */
    qds_list_init(&l, item_dup, item_free, &ca.base);
    EXPECT_TRUE(push_seq(&l, 100));
    EXPECT_EQ_UINT(items_live, 100);
    qds_list_free(&l);
    EXPECT_EQ_UINT(free_calls, 100);
    EXPECT_EQ_UINT(items_live, 0);
    EXPECT_EQ_UINT(ca.live, 0);

    /* Re-initialize and reuse. */
    qds_list_init(&l, item_dup, item_free, &ca.base);
    EXPECT_TRUE(push_seq(&l, 3));
    EXPECT_TRUE(list_eq(&l, (int[]){0, 1, 2}, 3));
    qds_list_free(&l);
    EXPECT_EQ_UINT(items_live, 0);
    EXPECT_EQ_UINT(ca.live, 0);

    /* No free_fn: elements are left to the caller. */
    struct item *its[4];
    qds_list_init(&l, NULL, NULL, &ca.base);
    for (int i = 0; i < 4; i++) {
        its[i] = item_new(i, i);
        EXPECT_EQ_INT(qds_list_push_back(&l, its[i]), 0);
    }
    free_calls = 0;
    qds_list_free(&l);
    EXPECT_EQ_UINT(free_calls, 0);
    EXPECT_EQ_UINT(ca.live, 0);
    EXPECT_EQ_UINT(items_live, 4);
    for (int i = 0; i < 4; i++)
        item_free(its[i]);
    EXPECT_EQ_UINT(items_live, 0);
}

UTEST_CASE(qds_list_clear)
{
    struct qds_list l;
    struct counting_alloc ca;

    items_reset();
    counting_alloc_init(&ca);
    qds_list_init(&l, item_dup, item_free, &ca.base);

    /* Clear on empty. */
    qds_list_clear(&l);
    EXPECT_TRUE(list_eq(&l, NULL, 0));
    EXPECT_EQ_UINT(free_calls, 0);

    /* Frees every element and node; the list stays usable. */
    EXPECT_TRUE(push_seq(&l, 20));
    qds_list_clear(&l);
    EXPECT_TRUE(list_eq(&l, NULL, 0));
    EXPECT_EQ_PTR(qds_list_begin(&l), qds_list_end(&l));
    EXPECT_EQ_UINT(free_calls, 20);
    EXPECT_EQ_UINT(items_live, 0);
    EXPECT_EQ_UINT(ca.live, 0);

    EXPECT_TRUE(push_seq(&l, 2));
    EXPECT_TRUE(list_eq(&l, (int[]){0, 1}, 2));

    qds_list_free(&l);
    EXPECT_EQ_UINT(items_live, 0);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_list_push_back)
{
    struct qds_list l;
    struct counting_alloc ca;
    struct item it = {7, 7};

    items_reset();
    counting_alloc_init(&ca);
    qds_list_init(&l, item_dup, item_free, &ca.base);

    /* With dup: a copy is stored, the caller keeps the original. */
    EXPECT_EQ_INT(qds_list_push_back(&l, &it), 0);
    EXPECT_EQ_UINT(dup_calls, 1);
    EXPECT_NE_PTR(qds_list_back(&l), &it);
    EXPECT_EQ_INT(((struct item *)qds_list_back(&l))->key, 7);
    EXPECT_EQ_PTR(qds_list_front(&l), qds_list_back(&l));
    qds_list_clear(&l);

    /* Order through many pushes. */
    for (int i = 0; i < 100; i++) {
        struct item x = {i, i};
        EXPECT_EQ_INT(qds_list_push_back(&l, &x), 0);
        EXPECT_EQ_INT(((struct item *)qds_list_back(&l))->key, i);
        EXPECT_EQ_INT(((struct item *)qds_list_front(&l))->key, 0);
        EXPECT_EQ_UINT(qds_list_size(&l), (size_t)i + 1);
    }
    qds_list_clear(&l);
    EXPECT_TRUE(push_seq(&l, 3));

    /* Node allocation failure: unchanged, no element leaked. */
    size_t live = items_live;
    ca.fail = true;
    EXPECT_EQ_INT(qds_list_push_back(&l, &it), -ENOMEM);
    ca.fail = false;
    EXPECT_TRUE(list_eq(&l, (int[]){0, 1, 2}, 3));
    EXPECT_EQ_UINT(items_live, live);

    /* dup failure: -ENOMEM, unchanged, no node leaked. */
    size_t nodes = ca.live;
    dup_fail = true;
    EXPECT_EQ_INT(qds_list_push_back(&l, &it), -ENOMEM);
    dup_fail = false;
    EXPECT_TRUE(list_eq(&l, (int[]){0, 1, 2}, 3));
    EXPECT_EQ_UINT(ca.live, nodes);
    EXPECT_EQ_UINT(items_live, live);
    qds_list_free(&l);
    EXPECT_EQ_UINT(items_live, 0);
    EXPECT_EQ_UINT(ca.live, 0);

    /* Without dup: the pointer itself is stored and owned by the list. */
    qds_list_init(&l, NULL, item_free, &ca.base);
    dup_calls = 0;
    struct item *p = item_new(1, 1);
    EXPECT_EQ_INT(qds_list_push_back(&l, p), 0);
    EXPECT_EQ_PTR(qds_list_back(&l), p);
    EXPECT_EQ_UINT(dup_calls, 0);

    /* Failure without dup: ownership stays with the caller. */
    struct item *q = item_new(2, 2);
    free_calls = 0;
    ca.fail = true;
    EXPECT_EQ_INT(qds_list_push_back(&l, q), -ENOMEM);
    ca.fail = false;
    EXPECT_EQ_UINT(free_calls, 0);
    EXPECT_EQ_UINT(qds_list_size(&l), 1);
    item_free(q);

    qds_list_free(&l); /* frees p */
    EXPECT_EQ_UINT(items_live, 0);
    EXPECT_EQ_UINT(ca.live, 0);

    /* Without dup or free: NULL is a storable element. */
    qds_list_init(&l, NULL, NULL, &ca.base);
    EXPECT_EQ_INT(qds_list_push_back(&l, NULL), 0);
    EXPECT_EQ_UINT(qds_list_size(&l), 1);
    EXPECT_NULL(qds_list_back(&l));
    qds_list_free(&l);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_list_push_front)
{
    struct qds_list l;
    struct counting_alloc ca;
    struct item it = {7, 7};

    items_reset();
    counting_alloc_init(&ca);
    qds_list_init(&l, item_dup, item_free, &ca.base);

    /* Reverse order. */
    for (int i = 99; i >= 0; i--) {
        struct item x = {i, i};
        EXPECT_EQ_INT(qds_list_push_front(&l, &x), 0);
        EXPECT_EQ_INT(((struct item *)qds_list_front(&l))->key, i);
        EXPECT_EQ_INT(((struct item *)qds_list_back(&l))->key, 99);
    }
    EXPECT_EQ_UINT(dup_calls, 100);
    int seq[100];
    for (int i = 0; i < 100; i++)
        seq[i] = i;
    EXPECT_TRUE(list_eq(&l, seq, 100));
    EXPECT_NE_PTR(qds_list_front(&l), &it);

    /* Node allocation failure: unchanged. */
    size_t live = items_live;
    ca.fail = true;
    EXPECT_EQ_INT(qds_list_push_front(&l, &it), -ENOMEM);
    ca.fail = false;
    EXPECT_TRUE(list_eq(&l, seq, 100));
    EXPECT_EQ_UINT(items_live, live);

    /* dup failure: unchanged, no node leaked. */
    size_t nodes = ca.live;
    dup_fail = true;
    EXPECT_EQ_INT(qds_list_push_front(&l, &it), -ENOMEM);
    dup_fail = false;
    EXPECT_TRUE(list_eq(&l, seq, 100));
    EXPECT_EQ_UINT(ca.live, nodes);

    qds_list_free(&l);
    EXPECT_EQ_UINT(items_live, 0);
    EXPECT_EQ_UINT(ca.live, 0);

    /* Without dup: the pointer itself is stored. */
    qds_list_init(&l, NULL, item_free, &ca.base);
    struct item *p = item_new(1, 1);
    EXPECT_EQ_INT(qds_list_push_front(&l, p), 0);
    EXPECT_EQ_PTR(qds_list_front(&l), p);
    qds_list_free(&l);
    EXPECT_EQ_UINT(items_live, 0);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_list_pop_back)
{
    struct qds_list l;
    struct counting_alloc ca;
    void *out = (void *)&out;

    items_reset();
    counting_alloc_init(&ca);
    qds_list_init(&l, item_dup, item_free, &ca.base);

    /* Empty: -ENOENT, store untouched. */
    EXPECT_EQ_INT(qds_list_pop_back(&l, &out), -ENOENT);
    EXPECT_EQ_PTR(out, (void *)&out);
    EXPECT_EQ_INT(qds_list_pop_back(&l, NULL), -ENOENT);

    /* With store: element handed to the caller, free_fn not called. */
    EXPECT_TRUE(push_seq(&l, 5));
    void *back = qds_list_back(&l);
    EXPECT_EQ_INT(qds_list_pop_back(&l, &out), 0);
    EXPECT_EQ_PTR(out, back);
    EXPECT_EQ_INT(((struct item *)out)->key, 4);
    EXPECT_EQ_UINT(free_calls, 0);
    EXPECT_EQ_UINT(items_live, 5);
    item_free(out);
    EXPECT_TRUE(list_eq(&l, (int[]){0, 1, 2, 3}, 4));

    /* NULL store: element freed. */
    free_calls = 0;
    EXPECT_EQ_INT(qds_list_pop_back(&l, NULL), 0);
    EXPECT_EQ_UINT(free_calls, 1);
    EXPECT_TRUE(list_eq(&l, (int[]){0, 1, 2}, 3));

    /* LIFO from the back, down to empty. */
    for (int i = 2; i >= 0; i--) {
        EXPECT_EQ_INT(qds_list_pop_back(&l, &out), 0);
        EXPECT_EQ_INT(((struct item *)out)->key, i);
        item_free(out);
    }
    EXPECT_TRUE(list_eq(&l, NULL, 0));
    EXPECT_EQ_INT(qds_list_pop_back(&l, NULL), -ENOENT);

    qds_list_free(&l);
    EXPECT_EQ_UINT(items_live, 0);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_list_pop_front)
{
    struct qds_list l;
    struct counting_alloc ca;
    void *out = (void *)&out;

    items_reset();
    counting_alloc_init(&ca);
    qds_list_init(&l, item_dup, item_free, &ca.base);

    /* Empty: -ENOENT, store untouched. */
    EXPECT_EQ_INT(qds_list_pop_front(&l, &out), -ENOENT);
    EXPECT_EQ_PTR(out, (void *)&out);
    EXPECT_EQ_INT(qds_list_pop_front(&l, NULL), -ENOENT);

    /* With store: element handed to the caller, free_fn not called. */
    EXPECT_TRUE(push_seq(&l, 5));
    void *front = qds_list_front(&l);
    EXPECT_EQ_INT(qds_list_pop_front(&l, &out), 0);
    EXPECT_EQ_PTR(out, front);
    EXPECT_EQ_INT(((struct item *)out)->key, 0);
    EXPECT_EQ_UINT(free_calls, 0);
    item_free(out);
    EXPECT_TRUE(list_eq(&l, (int[]){1, 2, 3, 4}, 4));

    /* NULL store: element freed. */
    free_calls = 0;
    EXPECT_EQ_INT(qds_list_pop_front(&l, NULL), 0);
    EXPECT_EQ_UINT(free_calls, 1);
    EXPECT_TRUE(list_eq(&l, (int[]){2, 3, 4}, 3));

    /* FIFO from the front, down to empty. */
    for (int i = 2; i <= 4; i++) {
        EXPECT_EQ_INT(qds_list_pop_front(&l, &out), 0);
        EXPECT_EQ_INT(((struct item *)out)->key, i);
        item_free(out);
    }
    EXPECT_TRUE(list_eq(&l, NULL, 0));
    EXPECT_EQ_INT(qds_list_pop_front(&l, NULL), -ENOENT);

    /* No free_fn: pop with NULL store frees nothing. */
    qds_list_free(&l);
    qds_list_init(&l, NULL, NULL, &ca.base);
    struct item *p = item_new(1, 1);
    EXPECT_EQ_INT(qds_list_push_back(&l, p), 0);
    free_calls = 0;
    EXPECT_EQ_INT(qds_list_pop_front(&l, NULL), 0);
    EXPECT_EQ_UINT(free_calls, 0);
    EXPECT_EQ_UINT(items_live, 1);
    item_free(p);

    qds_list_free(&l);
    EXPECT_EQ_UINT(items_live, 0);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_list_insert)
{
    struct qds_list l;
    struct counting_alloc ca;
    struct item it = {100, 100};

    items_reset();
    counting_alloc_init(&ca);
    qds_list_init(&l, item_dup, item_free, &ca.base);

    /* At end of empty: appends. */
    EXPECT_EQ_INT(qds_list_insert(&l, qds_list_end(&l), &it), 0);
    EXPECT_TRUE(list_eq(&l, (int[]){100}, 1));
    EXPECT_NE_PTR(qds_list_front(&l), &it);
    qds_list_clear(&l);

    /* Every position, against expected order; other nodes keep their
     * addresses. */
    for (size_t idx = 0; idx <= 5; idx++) {
        struct qds_list_node *before[5];
        int expect[6];

        EXPECT_TRUE(push_seq(&l, 5));
        for (size_t i = 0; i < 5; i++)
            before[i] = node_at(&l, i);
        EXPECT_EQ_INT(qds_list_insert(&l, node_at(&l, idx), &it), 0);
        for (size_t i = 0, k = 0; i < 6; i++)
            expect[i] = (i == idx) ? 100 : (int)k++;
        EXPECT_TRUE(list_eq(&l, expect, 6));
        for (size_t i = 0; i < 5; i++)
            EXPECT_EQ_PTR(node_at(&l, i < idx ? i : i + 1), before[i]);
        qds_list_clear(&l);
    }

    /* Failures: unchanged, nothing leaked. */
    EXPECT_TRUE(push_seq(&l, 3));
    size_t live = items_live, nodes = ca.live;
    ca.fail = true;
    EXPECT_EQ_INT(qds_list_insert(&l, node_at(&l, 1), &it), -ENOMEM);
    ca.fail = false;
    dup_fail = true;
    EXPECT_EQ_INT(qds_list_insert(&l, node_at(&l, 1), &it), -ENOMEM);
    dup_fail = false;
    EXPECT_TRUE(list_eq(&l, (int[]){0, 1, 2}, 3));
    EXPECT_EQ_UINT(items_live, live);
    EXPECT_EQ_UINT(ca.live, nodes);

    qds_list_free(&l);
    EXPECT_EQ_UINT(items_live, 0);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_list_del)
{
    struct qds_list l;
    struct counting_alloc ca;
    void *out;

    items_reset();
    counting_alloc_init(&ca);
    qds_list_init(&l, item_dup, item_free, &ca.base);

    /* Every position, with and without store; other nodes keep their
     * addresses. */
    for (size_t idx = 0; idx < 5; idx++) {
        for (int with_store = 0; with_store < 2; with_store++) {
            struct qds_list_node *before[5];
            int expect[4];

            EXPECT_TRUE(push_seq(&l, 5));
            for (size_t i = 0; i < 5; i++)
                before[i] = node_at(&l, i);
            void *data = qds_list_data(before[idx]);
            free_calls = 0;
            out = NULL;
            qds_list_del(&l, before[idx], with_store ? &out : NULL);
            if (with_store) {
                EXPECT_EQ_PTR(out, data);
                EXPECT_EQ_UINT(free_calls, 0);
                item_free(out);
            } else {
                EXPECT_EQ_UINT(free_calls, 1);
            }
            for (size_t i = 0, k = 0; i < 5; i++)
                if (i != idx)
                    expect[k++] = (int)i;
            EXPECT_TRUE(list_eq(&l, expect, 4));
            for (size_t i = 0, k = 0; i < 5; i++)
                if (i != idx)
                    EXPECT_EQ_PTR(node_at(&l, k++), before[i]);
            qds_list_clear(&l);
        }
    }

    /* Only element: back to the empty sentinel state. */
    EXPECT_TRUE(push_seq(&l, 1));
    qds_list_del(&l, qds_list_begin(&l), NULL);
    EXPECT_TRUE(list_eq(&l, NULL, 0));
    EXPECT_EQ_PTR(qds_list_next(qds_list_end(&l)), qds_list_end(&l));
    EXPECT_EQ_PTR(qds_list_prev(qds_list_end(&l)), qds_list_end(&l));

    /* Delete while walking, saving next first. */
    EXPECT_TRUE(push_seq(&l, 10));
    struct qds_list_node *n = qds_list_begin(&l), *next;
    for (; n != qds_list_end(&l); n = next) {
        next = qds_list_next(n);
        if (key_of(n) % 2)
            qds_list_del(&l, n, NULL);
    }
    EXPECT_TRUE(list_eq(&l, (int[]){0, 2, 4, 6, 8}, 5));

    qds_list_free(&l);
    EXPECT_EQ_UINT(items_live, 0);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_list_sort)
{
    struct qds_list l;
    struct counting_alloc ca;

    items_reset();
    counting_alloc_init(&ca);
    qds_list_init(&l, item_dup, item_free, &ca.base);

    /* Empty and single: no-op. */
    qds_list_sort(&l, cmp_item);
    EXPECT_TRUE(list_eq(&l, NULL, 0));
    EXPECT_TRUE(push_seq(&l, 1));
    qds_list_sort(&l, cmp_item);
    EXPECT_TRUE(list_eq(&l, (int[]){0}, 1));
    qds_list_clear(&l);

    /* Already sorted and reversed. */
    EXPECT_TRUE(push_seq(&l, 6));
    qds_list_sort(&l, cmp_item);
    EXPECT_TRUE(list_eq(&l, (int[]){0, 1, 2, 3, 4, 5}, 6));
    qds_list_clear(&l);
    for (int i = 0; i < 6; i++) {
        struct item x = {i, i};
        EXPECT_EQ_INT(qds_list_push_front(&l, &x), 0);
    }
    qds_list_sort(&l, cmp_item);
    EXPECT_TRUE(list_eq(&l, (int[]){0, 1, 2, 3, 4, 5}, 6));
    qds_list_clear(&l);

    /* Random keys with duplicates, at sizes around powers of two:
     * sorted, stable, no allocation, nodes keep their elements. */
    static const int sizes[] = {2, 3, 7, 8, 9, 31, 64, 100, 1000};
    rng_state = 42;
    for (size_t s = 0; s < sizeof(sizes) / sizeof(sizes[0]); s++) {
        int n = sizes[s];
        struct qds_list_node **nodes = malloc((size_t)n * sizeof(*nodes));
        void **datas = malloc((size_t)n * sizeof(*datas));
        EXPECT_NOTNULL(nodes);
        EXPECT_NOTNULL(datas);
        if (!nodes || !datas) {
            free(nodes);
            free(datas);
            break;
        }

        for (int i = 0; i < n; i++) {
            struct item x = {(int)(rng() % 10), i};
            EXPECT_EQ_INT(qds_list_push_back(&l, &x), 0);
        }
        int i = 0;
        struct qds_list_node *node;
        qds_list_foreach(node, &l)
        {
            nodes[i] = node;
            datas[i++] = qds_list_data(node);
        }

        size_t calls = ca.calls, dups = dup_calls;
        qds_list_sort(&l, cmp_item);
        EXPECT_EQ_UINT(ca.calls, calls);
        EXPECT_EQ_UINT(dup_calls, dups);
        EXPECT_EQ_UINT(qds_list_size(&l), (size_t)n);

        bool ordered = true;
        struct item *prev = NULL;
        i = 0;
        qds_list_foreach(node, &l)
        {
            struct item *cur = qds_list_data(node);
            if (prev && (prev->key > cur->key ||
                         (prev->key == cur->key && prev->tag > cur->tag)))
                ordered = false;
            if (qds_list_prev(qds_list_next(node)) != node)
                ordered = false;
            prev = cur;
            i++;
        }
        EXPECT_TRUE(ordered);
        EXPECT_EQ_INT(i, n);
        for (i = 0; i < n; i++)
            EXPECT_EQ_PTR(qds_list_data(nodes[i]), datas[i]);
        EXPECT_EQ_PTR(qds_list_prev(qds_list_begin(&l)), qds_list_end(&l));
        EXPECT_EQ_PTR(qds_list_next(qds_list_prev(qds_list_end(&l))),
                      qds_list_end(&l));

        free(nodes);
        free(datas);
        qds_list_clear(&l);
    }

    qds_list_free(&l);
    EXPECT_EQ_UINT(items_live, 0);
    EXPECT_EQ_UINT(ca.live, 0);
}

/* Build a list of items with the given keys; tags are tag0, tag0 + 1, ... */
static bool push_keys(struct qds_list *l, const int *keys, size_t n, int tag0)
{
    for (size_t i = 0; i < n; i++) {
        struct item x = {keys[i], tag0 + (int)i};
        if (qds_list_push_back(l, &x) != 0)
            return false;
    }
    return true;
}

/* Keys nondecreasing; on equal keys, tags increasing (stable). */
static bool sorted_stable(struct qds_list *l)
{
    struct qds_list_node *node;
    struct item *prev = NULL;

    qds_list_foreach(node, l)
    {
        struct item *cur = qds_list_data(node);
        if (prev && (prev->key > cur->key ||
                     (prev->key == cur->key && prev->tag > cur->tag)))
            return false;
        prev = cur;
    }
    return true;
}

UTEST_CASE(qds_list_merge)
{
    struct qds_list a, b;
    struct counting_alloc ca;

    items_reset();
    counting_alloc_init(&ca);
    qds_list_init(&a, item_dup, item_free, &ca.base);
    qds_list_init(&b, item_dup, item_free, &ca.base);

    /* Both empty, and empty other: no-op. */
    qds_list_merge(&a, &b, cmp_item);
    EXPECT_TRUE(list_eq(&a, NULL, 0));
    EXPECT_TRUE(list_eq(&b, NULL, 0));
    EXPECT_TRUE(push_keys(&a, (int[]){1, 3}, 2, 0));
    qds_list_merge(&a, &b, cmp_item);
    EXPECT_TRUE(list_eq(&a, (int[]){1, 3}, 2));
    EXPECT_TRUE(list_eq(&b, NULL, 0));

    /* Self: no-op. */
    qds_list_merge(&a, &a, cmp_item);
    EXPECT_TRUE(list_eq(&a, (int[]){1, 3}, 2));
    qds_list_clear(&a);

    /* Empty list: takes all of other. */
    EXPECT_TRUE(push_keys(&b, (int[]){2, 4, 6}, 3, 0));
    qds_list_merge(&a, &b, cmp_item);
    EXPECT_TRUE(list_eq(&a, (int[]){2, 4, 6}, 3));
    EXPECT_TRUE(list_eq(&b, NULL, 0));
    qds_list_clear(&a);

    /* Interleaved with duplicates: sorted, list's equal elements first
     * (list tags < 1000 <= other tags), no allocation or callbacks, node
     * pointers from other stay valid. */
    EXPECT_TRUE(push_keys(&a, (int[]){1, 2, 2, 5, 9, 9}, 6, 0));
    EXPECT_TRUE(push_keys(&b, (int[]){0, 2, 5, 5, 9, 10, 11}, 7, 1000));
    struct qds_list_node *bnodes[7];
    void *bdata[7];
    for (size_t i = 0; i < 7; i++) {
        bnodes[i] = node_at(&b, i);
        bdata[i] = qds_list_data(bnodes[i]);
    }
    size_t calls = ca.calls, dups = dup_calls, frees = free_calls;
    qds_list_merge(&a, &b, cmp_item);
    EXPECT_EQ_UINT(ca.calls, calls);
    EXPECT_EQ_UINT(dup_calls, dups);
    EXPECT_EQ_UINT(free_calls, frees);
    EXPECT_TRUE(list_eq(
        &a, (int[]){0, 1, 2, 2, 2, 5, 5, 5, 9, 9, 9, 10, 11}, 13));
    EXPECT_TRUE(sorted_stable(&a));
    EXPECT_TRUE(list_eq(&b, NULL, 0));
    for (size_t i = 0; i < 7; i++)
        EXPECT_EQ_PTR(qds_list_data(bnodes[i]), bdata[i]);

    /* other stays usable. */
    EXPECT_TRUE(push_keys(&b, (int[]){7}, 1, 0));
    EXPECT_TRUE(list_eq(&b, (int[]){7}, 1));

    /* Moved elements are owned by list: freed exactly once. */
    qds_list_free(&a);
    qds_list_free(&b);
    EXPECT_EQ_UINT(items_live, 0);
    EXPECT_EQ_UINT(ca.live, 0);

    /* Random sorted inputs against a merged model. */
    rng_state = 7;
    for (int round = 0; round < 50; round++) {
        int ka[64], kb[64], m[128];
        size_t na = rng() % 64, nb = rng() % 64, i = 0, j = 0, k = 0;

        for (size_t t = 0; t < na; t++)
            ka[t] = (int)(rng() % 20);
        for (size_t t = 0; t < nb; t++)
            kb[t] = (int)(rng() % 20);
        qds_list_init(&a, item_dup, item_free, &ca.base);
        qds_list_init(&b, item_dup, item_free, &ca.base);
        EXPECT_TRUE(push_keys(&a, ka, na, 0));
        EXPECT_TRUE(push_keys(&b, kb, nb, 1000));
        qds_list_sort(&a, cmp_item);
        qds_list_sort(&b, cmp_item);
        for (struct qds_list_node *n = qds_list_begin(&a);
             n != qds_list_end(&a); n = qds_list_next(n))
            ka[i++] = key_of(n);
        for (struct qds_list_node *n = qds_list_begin(&b);
             n != qds_list_end(&b); n = qds_list_next(n))
            kb[j++] = key_of(n);
        i = j = 0;
        while (i < na || j < nb)
            m[k++] = (j >= nb || (i < na && ka[i] <= kb[j])) ? ka[i++]
                                                             : kb[j++];

        qds_list_merge(&a, &b, cmp_item);
        EXPECT_TRUE(list_eq(&a, m, na + nb));
        EXPECT_TRUE(sorted_stable(&a));
        EXPECT_TRUE(list_eq(&b, NULL, 0));
        qds_list_free(&a);
        qds_list_free(&b);
    }
    EXPECT_EQ_UINT(items_live, 0);
    EXPECT_EQ_UINT(ca.live, 0);
}

/* Predicate context: records every key seen, removes keys matching mod. */
struct pred_ctx {
    int mod;
    int rem;
    size_t calls;
    int seen[64];
};

static int pred_mod(const void *data, void *ctx)
{
    struct pred_ctx *c = ctx;
    int key = ((const struct item *)data)->key;

    if (c->calls < 64)
        c->seen[c->calls] = key;
    c->calls++;
    return key % c->mod == c->rem;
}

static int pred_negative(const void *data, void *ctx)
{
    QDS_UNUSED(ctx);
    return ((const struct item *)data)->key < 0;
}

UTEST_CASE(qds_list_del_if)
{
    struct qds_list l;
    struct counting_alloc ca;
    struct pred_ctx c = {2, 1, 0, {0}};

    items_reset();
    counting_alloc_init(&ca);
    qds_list_init(&l, item_dup, item_free, &ca.base);

    /* Empty: 0, pred never called. */
    EXPECT_EQ_UINT(qds_list_del_if(&l, pred_mod, &c), 0);
    EXPECT_EQ_UINT(c.calls, 0);

    /* No match: 0, unchanged; ctx may be NULL. */
    EXPECT_TRUE(push_seq(&l, 5));
    EXPECT_EQ_UINT(qds_list_del_if(&l, pred_negative, NULL), 0);
    EXPECT_TRUE(list_eq(&l, (int[]){0, 1, 2, 3, 4}, 5));
    EXPECT_EQ_UINT(free_calls, 0);
    qds_list_clear(&l);

    /* Remove odd keys: count, order kept, freed, pred once per element
     * front to back, surviving nodes keep their addresses. */
    EXPECT_TRUE(push_seq(&l, 10));
    struct qds_list_node *even[5];
    for (size_t i = 0; i < 5; i++)
        even[i] = node_at(&l, 2 * i);
    free_calls = 0;
    EXPECT_EQ_UINT(qds_list_del_if(&l, pred_mod, &c), 5);
    EXPECT_TRUE(list_eq(&l, (int[]){0, 2, 4, 6, 8}, 5));
    EXPECT_EQ_UINT(free_calls, 5);
    EXPECT_EQ_UINT(items_live, 5);
    EXPECT_EQ_UINT(ca.live, 5);
    EXPECT_EQ_UINT(c.calls, 10);
    for (int i = 0; i < 10; i++)
        EXPECT_EQ_INT(c.seen[i], i);
    for (size_t i = 0; i < 5; i++)
        EXPECT_EQ_PTR(node_at(&l, i), even[i]);
    qds_list_clear(&l);

    /* First and last removed. */
    EXPECT_TRUE(push_keys(&l, (int[]){-1, 1, 2, -3}, 4, 0));
    EXPECT_EQ_UINT(qds_list_del_if(&l, pred_negative, NULL), 2);
    EXPECT_TRUE(list_eq(&l, (int[]){1, 2}, 2));
    qds_list_clear(&l);

    /* All removed: back to the empty sentinel state. */
    EXPECT_TRUE(push_keys(&l, (int[]){-1, -2, -3}, 3, 0));
    EXPECT_EQ_UINT(qds_list_del_if(&l, pred_negative, NULL), 3);
    EXPECT_TRUE(list_eq(&l, NULL, 0));
    EXPECT_EQ_PTR(qds_list_next(qds_list_end(&l)), qds_list_end(&l));
    EXPECT_EQ_PTR(qds_list_prev(qds_list_end(&l)), qds_list_end(&l));
    EXPECT_EQ_UINT(items_live, 0);
    EXPECT_EQ_UINT(ca.live, 0);
    qds_list_free(&l);

    /* No free_fn: removed elements are not freed. */
    struct item *its[3];
    qds_list_init(&l, NULL, NULL, &ca.base);
    for (int i = 0; i < 3; i++) {
        its[i] = item_new(-i, i);
        EXPECT_EQ_INT(qds_list_push_back(&l, its[i]), 0);
    }
    free_calls = 0;
    EXPECT_EQ_UINT(qds_list_del_if(&l, pred_negative, NULL), 2);
    EXPECT_EQ_UINT(free_calls, 0);
    EXPECT_EQ_UINT(qds_list_size(&l), 1);
    EXPECT_EQ_PTR(qds_list_front(&l), its[0]);
    qds_list_free(&l);
    for (int i = 0; i < 3; i++)
        item_free(its[i]);
    EXPECT_EQ_UINT(items_live, 0);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_list_reverse)
{
    struct qds_list l;
    struct counting_alloc ca;

    items_reset();
    counting_alloc_init(&ca);
    qds_list_init(&l, item_dup, item_free, &ca.base);

    /* Empty: still the empty sentinel state. */
    qds_list_reverse(&l);
    EXPECT_TRUE(list_eq(&l, NULL, 0));
    EXPECT_EQ_PTR(qds_list_next(qds_list_end(&l)), qds_list_end(&l));
    EXPECT_EQ_PTR(qds_list_prev(qds_list_end(&l)), qds_list_end(&l));

    /* Single and pair. */
    EXPECT_TRUE(push_seq(&l, 1));
    qds_list_reverse(&l);
    EXPECT_TRUE(list_eq(&l, (int[]){0}, 1));
    EXPECT_TRUE(push_keys(&l, (int[]){1}, 1, 1));
    qds_list_reverse(&l);
    EXPECT_TRUE(list_eq(&l, (int[]){1, 0}, 2));
    qds_list_clear(&l);

    /* Many: reversed, node pointers keep their elements, no allocation. */
    int rev[50];
    struct qds_list_node *nodes[50];
    EXPECT_TRUE(push_seq(&l, 50));
    for (int i = 0; i < 50; i++) {
        rev[i] = 49 - i;
        nodes[i] = node_at(&l, (size_t)i);
    }
    size_t calls = ca.calls;
    qds_list_reverse(&l);
    EXPECT_EQ_UINT(ca.calls, calls);
    EXPECT_TRUE(list_eq(&l, rev, 50));
    for (int i = 0; i < 50; i++)
        EXPECT_EQ_PTR(node_at(&l, (size_t)(49 - i)), nodes[i]);

    /* Twice: original order; the list stays usable at both ends. */
    qds_list_reverse(&l);
    EXPECT_EQ_INT(key_of(qds_list_begin(&l)), 0);
    EXPECT_EQ_INT(key_of(qds_list_prev(qds_list_end(&l))), 49);
    qds_list_reverse(&l);
    EXPECT_TRUE(push_keys(&l, (int[]){-1}, 1, 0));
    EXPECT_EQ_INT(((struct item *)qds_list_back(&l))->key, -1);
    EXPECT_EQ_INT(((struct item *)qds_list_front(&l))->key, 49);
    EXPECT_EQ_INT(qds_list_pop_front(&l, NULL), 0);
    EXPECT_EQ_INT(((struct item *)qds_list_front(&l))->key, 48);
    EXPECT_EQ_UINT(qds_list_size(&l), 50);

    qds_list_free(&l);
    EXPECT_EQ_UINT(items_live, 0);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(iteration)
{
    struct qds_list l;
    struct qds_list_node *n;
    int sum = 0, count = 0;

    items_reset();
    qds_list_init(&l, item_dup, item_free, NULL);

    /* foreach on empty runs zero times. */
    qds_list_foreach(n, &l) count++;
    EXPECT_EQ_INT(count, 0);

    EXPECT_TRUE(push_seq(&l, 5));
    qds_list_foreach(n, &l)
    {
        EXPECT_EQ_INT(key_of(n), count);
        sum += key_of(n);
        count++;
    }
    EXPECT_EQ_INT(count, 5);
    EXPECT_EQ_INT(sum, 10);

    /* Circular through the sentinel. */
    struct qds_list_node *end = qds_list_end(&l);
    EXPECT_EQ_PTR(qds_list_next(end), qds_list_begin(&l));
    EXPECT_EQ_INT(key_of(qds_list_prev(end)), 4);
    EXPECT_EQ_PTR(qds_list_prev(qds_list_begin(&l)), end);
    EXPECT_EQ_PTR(qds_list_next(qds_list_prev(end)), end);
    EXPECT_EQ_PTR(qds_list_data(qds_list_begin(&l)), qds_list_front(&l));
    EXPECT_EQ_PTR(qds_list_data(qds_list_prev(end)), qds_list_back(&l));

    qds_list_free(&l);
    EXPECT_EQ_UINT(items_live, 0);
}

/* Reference model: plain int array of keys. */
#define MODEL_MAX 2048

UTEST_CASE(random_ops)
{
    struct qds_list l;
    struct counting_alloc ca;
    int *m = malloc(MODEL_MAX * sizeof(int));
    size_t len = 0;
    void *out;

    EXPECT_NOTNULL(m);
    if (!m)
        return;
    items_reset();
    counting_alloc_init(&ca);
    qds_list_init(&l, item_dup, item_free, &ca.base);
    rng_state = 12345;

    for (int step = 0; step < 20000 && len + 1 < MODEL_MAX; step++) {
        struct item x = {(int)(rng() % 1000), step};
        size_t idx;

        switch (rng() % 10) {
        case 0:
            EXPECT_EQ_INT(qds_list_push_back(&l, &x), 0);
            m[len++] = x.key;
            break;
        case 1:
            EXPECT_EQ_INT(qds_list_push_front(&l, &x), 0);
            memmove(m + 1, m, len * sizeof(int));
            m[0] = x.key;
            len++;
            break;
        case 2:
            if (len) {
                EXPECT_EQ_INT(qds_list_pop_back(&l, &out), 0);
                EXPECT_EQ_INT(((struct item *)out)->key, m[--len]);
                item_free(out);
            } else {
                EXPECT_EQ_INT(qds_list_pop_back(&l, &out), -ENOENT);
            }
            break;
        case 3:
            if (len) {
                EXPECT_EQ_INT(qds_list_pop_front(&l, NULL), 0);
                memmove(m, m + 1, --len * sizeof(int));
            } else {
                EXPECT_EQ_INT(qds_list_pop_front(&l, NULL), -ENOENT);
            }
            break;
        case 4:
        case 5:
            idx = rng() % (len + 1);
            EXPECT_EQ_INT(qds_list_insert(&l, node_at(&l, idx), &x), 0);
            memmove(m + idx + 1, m + idx, (len - idx) * sizeof(int));
            m[idx] = x.key;
            len++;
            break;
        case 6:
            if (len) {
                idx = rng() % len;
                qds_list_del(&l, node_at(&l, idx), NULL);
                memmove(m + idx, m + idx + 1, (len - idx - 1) * sizeof(int));
                len--;
            }
            break;
        case 8:
            if (rng() % 16 == 0) {
                qds_list_reverse(&l);
                for (size_t i = 0; i < len / 2; i++) {
                    int t = m[i];
                    m[i] = m[len - 1 - i];
                    m[len - 1 - i] = t;
                }
            }
            break;
        case 9:
            if (rng() % 32 == 0) {
                struct pred_ctx c = {7, (int)(rng() % 7), 0, {0}};
                size_t k = 0, removed = 0;
                for (size_t i = 0; i < len; i++) {
                    if (m[i] % 7 == c.rem)
                        removed++;
                    else
                        m[k++] = m[i];
                }
                EXPECT_EQ_UINT(qds_list_del_if(&l, pred_mod, &c), removed);
                EXPECT_EQ_UINT(c.calls, len);
                len = k;
            }
            break;
        case 7:
            if (rng() % 64 == 0) {
                qds_list_sort(&l, cmp_item);
                for (size_t i = 1; i < len; i++)
                    for (size_t j = i; j > 0 && m[j - 1] > m[j]; j--) {
                        int t = m[j];
                        m[j] = m[j - 1];
                        m[j - 1] = t;
                    }
            }
            break;
        }
        if (step % 64 == 0 || len < 16) {
            if (!list_eq(&l, m, len)) {
                EXPECT_TRUE(false);
                break;
            }
        }
        if (items_live != len || ca.live != len) {
            EXPECT_EQ_UINT(items_live, len);
            EXPECT_EQ_UINT(ca.live, len);
            break;
        }
    }
    EXPECT_TRUE(list_eq(&l, m, len));

    qds_list_free(&l);
    EXPECT_EQ_UINT(items_live, 0);
    EXPECT_EQ_UINT(ca.live, 0);
    free(m);
}

UTEST_SUITE(list)
{
    UTEST_RUNCASE(qds_list_init);
    UTEST_RUNCASE(qds_list_free);
    UTEST_RUNCASE(qds_list_clear);
    UTEST_RUNCASE(qds_list_push_back);
    UTEST_RUNCASE(qds_list_push_front);
    UTEST_RUNCASE(qds_list_pop_back);
    UTEST_RUNCASE(qds_list_pop_front);
    UTEST_RUNCASE(qds_list_insert);
    UTEST_RUNCASE(qds_list_del);
    UTEST_RUNCASE(qds_list_sort);
    UTEST_RUNCASE(qds_list_merge);
    UTEST_RUNCASE(qds_list_del_if);
    UTEST_RUNCASE(qds_list_reverse);
    UTEST_RUNCASE(iteration);
    UTEST_RUNCASE(random_ops);
}
