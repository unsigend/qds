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

/* Unit tests for <qds/vector.h>. Spec: docs/api/vector.rst. */

#include <errno.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include <qds/vector.h>
#include <utest.h>

/* Allocator that counts calls and live blocks, and can be told to fail. */
struct counting_alloc {
    struct qds_allocator base;
    size_t calls; /* alloc + realloc + aligned_alloc */
    size_t live;  /* blocks not yet freed */
    bool fail;    /* every allocation returns NULL */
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

static int *int_at(struct qds_vec *v, size_t idx)
{
    return qds_vec_at(v, idx);
}

/* Push 0, 1, ..., n - 1. */
static bool push_seq(struct qds_vec *v, int n)
{
    for (int i = 0; i < n; i++)
        if (qds_vec_push(v, &i) != 0)
            return false;
    return true;
}

/* Push 0, 1, ... until size == capacity (at least one element). */
static bool fill_to_cap(struct qds_vec *v)
{
    int i = (int)qds_vec_size(v);

    do {
        if (qds_vec_push(v, &i) != 0)
            return false;
        i++;
    } while (qds_vec_size(v) < qds_vec_cap(v));
    return true;
}

/* True if v holds exactly expect[0..n). */
static bool vec_eq(struct qds_vec *v, const int *expect, size_t n)
{
    if (qds_vec_size(v) != n)
        return false;
    return n == 0 || memcmp(qds_vec_data(v), expect, n * sizeof(int)) == 0;
}

/* True if v holds exactly 0, 1, ..., n - 1. */
static bool vec_is_seq(struct qds_vec *v, size_t n)
{
    if (qds_vec_size(v) != n)
        return false;
    for (size_t i = 0; i < n; i++)
        if (*int_at(v, i) != (int)i)
            return false;
    return true;
}

/* State of an int vector, for the strong failure guarantee. */
#define SNAP_MAX 256

struct snapshot {
    size_t len;
    size_t cap;
    void *data;
    int elems[SNAP_MAX];
};

static bool snap_take(struct snapshot *s, struct qds_vec *v)
{
    s->len = qds_vec_size(v);
    s->cap = qds_vec_cap(v);
    s->data = qds_vec_data(v);
    if (s->len > SNAP_MAX)
        return false;
    if (s->len)
        memcpy(s->elems, qds_vec_data(v), s->len * sizeof(int));
    return true;
}

static bool snap_same(const struct snapshot *s, struct qds_vec *v)
{
    return qds_vec_size(v) == s->len && qds_vec_cap(v) == s->cap &&
           qds_vec_data(v) == s->data && vec_eq(v, s->elems, s->len);
}

struct point {
    int x;
    double y;
    char tag;
};

UTEST_CASE(qds_vec_init)
{
    struct qds_vec v;
    struct counting_alloc ca;

    /* Default allocator. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), NULL), 0);
    EXPECT_EQ_UINT(qds_vec_size(&v), 0);
    EXPECT_EQ_UINT(qds_vec_cap(&v), 0);
    EXPECT_EQ_UINT(qds_vec_elem_size(&v), sizeof(int));
    EXPECT_TRUE(qds_vec_empty(&v));
    EXPECT_NULL(qds_vec_data(&v));
    EXPECT_EQ_PTR(qds_vec_allocator(&v), &qds_allocator_libc);
    qds_vec_free(&v);

    /* Custom allocator: stored, and nothing allocated yet. */
    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);
    EXPECT_EQ_PTR(qds_vec_allocator(&v), &ca.base);
    EXPECT_EQ_UINT(ca.calls, 0);
    qds_vec_free(&v);
    EXPECT_EQ_UINT(ca.live, 0);

    /* Explicit libc allocator. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &qds_allocator_libc), 0);
    EXPECT_EQ_PTR(qds_vec_allocator(&v), &qds_allocator_libc);
    qds_vec_free(&v);

    /* Odd and large element sizes. */
    EXPECT_EQ_INT(qds_vec_init(&v, 1, NULL), 0);
    EXPECT_EQ_UINT(qds_vec_elem_size(&v), 1);
    qds_vec_free(&v);

    EXPECT_EQ_INT(qds_vec_init(&v, 3, NULL), 0);
    EXPECT_EQ_UINT(qds_vec_elem_size(&v), 3);
    qds_vec_free(&v);

    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(struct point), NULL), 0);
    EXPECT_EQ_UINT(qds_vec_elem_size(&v), sizeof(struct point));
    qds_vec_free(&v);

    /* Zero element size. */
    EXPECT_EQ_INT(qds_vec_init(&v, 0, NULL), -EINVAL);
    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_vec_init(&v, 0, &ca.base), -EINVAL);
    EXPECT_EQ_UINT(ca.calls, 0);
}

UTEST_CASE(qds_vec_free)
{
    struct qds_vec v;
    struct counting_alloc ca;

    /* Never allocated. */
    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);
    qds_vec_free(&v);
    EXPECT_EQ_UINT(ca.live, 0);

    /* After growth: every block released. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);
    EXPECT_TRUE(push_seq(&v, 100));
    EXPECT_GT_UINT(ca.live, 0);
    qds_vec_free(&v);
    EXPECT_EQ_UINT(ca.live, 0);

    /* After reserve and clear. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);
    EXPECT_EQ_INT(qds_vec_reserve(&v, 64), 0);
    EXPECT_TRUE(push_seq(&v, 10));
    qds_vec_clear(&v);
    qds_vec_free(&v);
    EXPECT_EQ_UINT(ca.live, 0);

    /* Re-initialize the same struct with a different element size. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(struct point), &ca.base), 0);
    EXPECT_EQ_UINT(qds_vec_size(&v), 0);
    EXPECT_EQ_UINT(qds_vec_elem_size(&v), sizeof(struct point));
    struct point p = {.x = 1, .y = 2.5, .tag = 'a'};
    EXPECT_EQ_INT(qds_vec_push(&v, &p), 0);
    EXPECT_EQ_INT(((struct point *)qds_vec_front(&v))->x, 1);
    qds_vec_free(&v);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_vec_reserve)
{
    struct qds_vec v;
    struct counting_alloc ca;
    struct snapshot s;
    size_t cap;
    void *data;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);

    /* Zero on an empty vector: no-op. */
    EXPECT_EQ_INT(qds_vec_reserve(&v, 0), 0);
    EXPECT_EQ_UINT(qds_vec_cap(&v), 0);
    EXPECT_EQ_UINT(qds_vec_size(&v), 0);

    /* Grow an empty vector. */
    EXPECT_EQ_INT(qds_vec_reserve(&v, 10), 0);
    EXPECT_GE_UINT(qds_vec_cap(&v), 10);
    EXPECT_EQ_UINT(qds_vec_size(&v), 0);
    EXPECT_NOTNULL(qds_vec_data(&v));

    /* Never shrinks: smaller, equal and zero requests change nothing. */
    cap = qds_vec_cap(&v);
    data = qds_vec_data(&v);
    EXPECT_EQ_INT(qds_vec_reserve(&v, 5), 0);
    EXPECT_EQ_INT(qds_vec_reserve(&v, cap), 0);
    EXPECT_EQ_INT(qds_vec_reserve(&v, 0), 0);
    EXPECT_EQ_UINT(qds_vec_cap(&v), cap);
    EXPECT_EQ_PTR(qds_vec_data(&v), data);

    /* Pushing up to the reserved capacity does not reallocate. */
    EXPECT_TRUE(push_seq(&v, (int)cap));
    EXPECT_EQ_UINT(qds_vec_cap(&v), cap);
    EXPECT_EQ_PTR(qds_vec_data(&v), data);

    /* Growing a non-empty vector keeps size and contents. */
    EXPECT_EQ_INT(qds_vec_reserve(&v, 200), 0);
    EXPECT_GE_UINT(qds_vec_cap(&v), 200);
    EXPECT_TRUE(vec_is_seq(&v, cap));

    /* Allocation failure: vector unchanged. */
    EXPECT_TRUE(snap_take(&s, &v));
    ca.fail = true;
    EXPECT_EQ_INT(qds_vec_reserve(&v, qds_vec_cap(&v) + 1), -ENOMEM);
    EXPECT_TRUE(snap_same(&s, &v));

    /* A request within capacity needs no allocation, so it still succeeds. */
    EXPECT_EQ_INT(qds_vec_reserve(&v, qds_vec_cap(&v)), 0);
    EXPECT_TRUE(snap_same(&s, &v));
    ca.fail = false;
    qds_vec_free(&v);

    /* Allocation failure on an empty vector. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);
    ca.fail = true;
    EXPECT_EQ_INT(qds_vec_reserve(&v, 8), -ENOMEM);
    EXPECT_EQ_UINT(qds_vec_cap(&v), 0);
    EXPECT_EQ_UINT(qds_vec_size(&v), 0);
    EXPECT_NULL(qds_vec_data(&v));
    ca.fail = false;
    qds_vec_free(&v);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_vec_shrink_to_fit)
{
    struct qds_vec v;
    struct counting_alloc ca;
    struct snapshot s;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);

    /* Never allocated: nothing to do. */
    qds_vec_shrink_to_fit(&v);
    EXPECT_EQ_UINT(qds_vec_size(&v), 0);
    EXPECT_EQ_UINT(qds_vec_cap(&v), 0);

    /* Excess capacity: contents kept, capacity never grows. */
    EXPECT_EQ_INT(qds_vec_reserve(&v, 100), 0);
    EXPECT_TRUE(push_seq(&v, 10));
    size_t cap = qds_vec_cap(&v);
    qds_vec_shrink_to_fit(&v);
    EXPECT_TRUE(vec_is_seq(&v, 10));
    EXPECT_GE_UINT(qds_vec_cap(&v), 10);
    EXPECT_LE_UINT(qds_vec_cap(&v), cap);

    /* Still usable afterwards. */
    int x = 10;
    EXPECT_EQ_INT(qds_vec_push(&v, &x), 0);
    EXPECT_TRUE(vec_is_seq(&v, 11));

    /* Already exact: capacity stays equal to size. */
    while (qds_vec_size(&v) < qds_vec_cap(&v)) {
        x = (int)qds_vec_size(&v);
        EXPECT_EQ_INT(qds_vec_push(&v, &x), 0);
    }
    cap = qds_vec_cap(&v);
    qds_vec_shrink_to_fit(&v);
    EXPECT_EQ_UINT(qds_vec_cap(&v), cap);
    EXPECT_TRUE(vec_is_seq(&v, cap));

    qds_vec_free(&v);
    EXPECT_EQ_UINT(ca.live, 0);

    /* After clear: empty and usable. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), NULL), 0);
    EXPECT_TRUE(push_seq(&v, 20));
    qds_vec_clear(&v);
    qds_vec_shrink_to_fit(&v);
    EXPECT_EQ_UINT(qds_vec_size(&v), 0);
    EXPECT_TRUE(push_seq(&v, 5));
    EXPECT_TRUE(vec_is_seq(&v, 5));
    qds_vec_free(&v);

    /* Allocation failure: vector unchanged. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);
    EXPECT_EQ_INT(qds_vec_reserve(&v, 64), 0);
    EXPECT_TRUE(push_seq(&v, 10));
    EXPECT_TRUE(snap_take(&s, &v));
    ca.fail = true;
    qds_vec_shrink_to_fit(&v);
    ca.fail = false;
    EXPECT_TRUE(snap_same(&s, &v));
    qds_vec_free(&v);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_vec_clear)
{
    struct qds_vec v;
    struct counting_alloc ca;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);

    /* Empty vector. */
    qds_vec_clear(&v);
    EXPECT_EQ_UINT(qds_vec_size(&v), 0);
    EXPECT_TRUE(qds_vec_empty(&v));

    /* Keeps capacity and buffer; allocates nothing. */
    EXPECT_TRUE(push_seq(&v, 20));
    size_t cap = qds_vec_cap(&v);
    void *data = qds_vec_data(&v);
    size_t calls = ca.calls;
    qds_vec_clear(&v);
    EXPECT_EQ_UINT(qds_vec_size(&v), 0);
    EXPECT_TRUE(qds_vec_empty(&v));
    EXPECT_EQ_UINT(qds_vec_cap(&v), cap);
    EXPECT_EQ_PTR(qds_vec_data(&v), data);
    EXPECT_EQ_UINT(ca.calls, calls);

    /* Refilling up to the old capacity reuses the buffer. */
    EXPECT_TRUE(push_seq(&v, (int)cap));
    EXPECT_TRUE(vec_is_seq(&v, cap));
    EXPECT_EQ_PTR(qds_vec_data(&v), data);
    EXPECT_EQ_UINT(ca.calls, calls);

    /* Clearing twice is fine. */
    qds_vec_clear(&v);
    qds_vec_clear(&v);
    EXPECT_EQ_UINT(qds_vec_size(&v), 0);

    qds_vec_free(&v);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_vec_insert)
{
    struct qds_vec v;
    struct counting_alloc ca;
    struct snapshot s;
    int x;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);

    /* Out of range on an empty vector. */
    x = 1;
    EXPECT_EQ_INT(qds_vec_insert(&v, 1, &x), -ERANGE);
    EXPECT_EQ_UINT(qds_vec_size(&v), 0);

    /* Into empty, then at end, front and middle. */
    x = 20;
    EXPECT_EQ_INT(qds_vec_insert(&v, 0, &x), 0); /* 20 */
    x = 40;
    EXPECT_EQ_INT(qds_vec_insert(&v, 1, &x), 0); /* 20 40 */
    x = 10;
    EXPECT_EQ_INT(qds_vec_insert(&v, 0, &x), 0); /* 10 20 40 */
    x = 30;
    EXPECT_EQ_INT(qds_vec_insert(&v, 2, &x), 0); /* 10 20 30 40 */
    x = 50;
    EXPECT_EQ_INT(qds_vec_insert(&v, 4, &x), 0); /* 10 20 30 40 50 */
    EXPECT_TRUE(vec_eq(&v, (int[]){10, 20, 30, 40, 50}, 5));

    /* Out of range: unchanged. */
    EXPECT_TRUE(snap_take(&s, &v));
    x = 99;
    EXPECT_EQ_INT(qds_vec_insert(&v, 6, &x), -ERANGE);
    EXPECT_EQ_INT(qds_vec_insert(&v, (size_t)-1, &x), -ERANGE);
    EXPECT_TRUE(snap_same(&s, &v));
    qds_vec_free(&v);

    /* Many front inserts: reverse order, growth along the way. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);
    for (int i = 99; i >= 0; i--)
        EXPECT_EQ_INT(qds_vec_insert(&v, 0, &i), 0);
    EXPECT_TRUE(vec_is_seq(&v, 100));
    EXPECT_GE_UINT(qds_vec_cap(&v), 100);
    qds_vec_free(&v);

    /* Source inside the vector, spare capacity: source shifts during insert. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);
    EXPECT_EQ_INT(qds_vec_reserve(&v, 16), 0);
    EXPECT_TRUE(push_seq(&v, 4)); /* 0 1 2 3 */
    EXPECT_EQ_INT(qds_vec_insert(&v, 0, qds_vec_at(&v, 1)), 0);
    EXPECT_TRUE(vec_eq(&v, (int[]){1, 0, 1, 2, 3}, 5));
    EXPECT_EQ_INT(qds_vec_insert(&v, 2, qds_vec_back(&v)), 0);
    EXPECT_TRUE(vec_eq(&v, (int[]){1, 0, 3, 1, 2, 3}, 6));
    qds_vec_free(&v);

    /* Source inside the vector, full capacity: insert reallocates. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);
    EXPECT_TRUE(fill_to_cap(&v));
    size_t n = qds_vec_size(&v);
    int last = *(int *)qds_vec_back(&v);
    EXPECT_EQ_INT(qds_vec_insert(&v, 0, qds_vec_back(&v)), 0);
    EXPECT_EQ_UINT(qds_vec_size(&v), n + 1);
    EXPECT_EQ_INT(*int_at(&v, 0), last);
    for (size_t i = 1; i <= n; i++)
        EXPECT_EQ_INT(*int_at(&v, i), (int)(i - 1));
    qds_vec_free(&v);

    /* Allocation failure when full: unchanged. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);
    EXPECT_TRUE(fill_to_cap(&v));
    EXPECT_TRUE(snap_take(&s, &v));
    ca.fail = true;
    x = 7;
    EXPECT_EQ_INT(qds_vec_insert(&v, 0, &x), -ENOMEM);
    EXPECT_TRUE(snap_same(&s, &v));
    ca.fail = false;
    qds_vec_free(&v);

    /* Spare capacity: no allocation needed, so it succeeds. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);
    EXPECT_EQ_INT(qds_vec_reserve(&v, 8), 0);
    EXPECT_TRUE(push_seq(&v, 3));
    ca.fail = true;
    x = 9;
    EXPECT_EQ_INT(qds_vec_insert(&v, 1, &x), 0);
    EXPECT_TRUE(vec_eq(&v, (int[]){0, 9, 1, 2}, 4));
    ca.fail = false;
    qds_vec_free(&v);

    /* Odd element size: bytes shift as whole elements. */
    EXPECT_EQ_INT(qds_vec_init(&v, 3, &ca.base), 0);
    EXPECT_EQ_INT(qds_vec_insert(&v, 0, "ccc"), 0);
    EXPECT_EQ_INT(qds_vec_insert(&v, 0, "aaa"), 0);
    EXPECT_EQ_INT(qds_vec_insert(&v, 1, "bbb"), 0);
    EXPECT_EQ_UINT(qds_vec_size(&v), 3);
    EXPECT_TRUE(memcmp(qds_vec_data(&v), "aaabbbccc", 9) == 0);
    qds_vec_free(&v);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_vec_insert_range)
{
    struct qds_vec v;
    struct counting_alloc ca;
    struct snapshot s;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);

    /* Zero elements: no-op, data may be NULL, nothing allocated. */
    EXPECT_EQ_INT(qds_vec_insert_range(&v, 0, NULL, 0), 0);
    EXPECT_EQ_UINT(qds_vec_size(&v), 0);
    EXPECT_EQ_UINT(qds_vec_cap(&v), 0);
    EXPECT_EQ_UINT(ca.calls, 0);

    /* Out of range on an empty vector. */
    EXPECT_EQ_INT(qds_vec_insert_range(&v, 1, (int[]){1}, 1), -ERANGE);
    EXPECT_EQ_UINT(qds_vec_size(&v), 0);

    /* Into empty, then at front, end and middle. */
    EXPECT_EQ_INT(qds_vec_insert_range(&v, 0, (int[]){4, 5}, 2), 0);
    EXPECT_EQ_INT(qds_vec_insert_range(&v, 0, (int[]){0, 1}, 2), 0);
    EXPECT_EQ_INT(qds_vec_insert_range(&v, 4, (int[]){8, 9}, 2), 0);
    EXPECT_EQ_INT(qds_vec_insert_range(&v, 2, (int[]){2, 3}, 2), 0);
    EXPECT_EQ_INT(qds_vec_insert_range(&v, 6, (int[]){6, 7}, 2), 0);
    EXPECT_TRUE(vec_is_seq(&v, 10));

    /* Single element range. */
    EXPECT_EQ_INT(qds_vec_insert_range(&v, 10, (int[]){10}, 1), 0);
    EXPECT_TRUE(vec_is_seq(&v, 11));

    /* Zero elements on a non-empty vector, any valid position. */
    EXPECT_TRUE(snap_take(&s, &v));
    EXPECT_EQ_INT(qds_vec_insert_range(&v, 0, NULL, 0), 0);
    EXPECT_EQ_INT(qds_vec_insert_range(&v, 5, NULL, 0), 0);
    EXPECT_EQ_INT(qds_vec_insert_range(&v, 11, NULL, 0), 0);
    EXPECT_TRUE(snap_same(&s, &v));

    /* Out of range: unchanged. */
    EXPECT_EQ_INT(qds_vec_insert_range(&v, 12, (int[]){1, 2}, 2), -ERANGE);
    EXPECT_EQ_INT(qds_vec_insert_range(&v, (size_t)-1, (int[]){1}, 1),
                  -ERANGE);
    EXPECT_TRUE(snap_same(&s, &v));
    qds_vec_free(&v);

    /* Range much larger than the current capacity. */
    int big[200];
    for (int i = 0; i < 200; i++)
        big[i] = i + 1;
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);
    int zero = 0;
    EXPECT_EQ_INT(qds_vec_push(&v, &zero), 0);
    EXPECT_EQ_INT(qds_vec_insert_range(&v, 1, big, 200), 0);
    EXPECT_TRUE(vec_is_seq(&v, 201));
    EXPECT_GE_UINT(qds_vec_cap(&v), 201);
    qds_vec_free(&v);

    /* Allocation failure: unchanged. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);
    EXPECT_TRUE(fill_to_cap(&v));
    EXPECT_TRUE(snap_take(&s, &v));
    ca.fail = true;
    EXPECT_EQ_INT(qds_vec_insert_range(&v, 1, (int[]){7, 8, 9}, 3), -ENOMEM);
    EXPECT_TRUE(snap_same(&s, &v));
    ca.fail = false;
    qds_vec_free(&v);

    /* Odd element size. */
    EXPECT_EQ_INT(qds_vec_init(&v, 3, &ca.base), 0);
    EXPECT_EQ_INT(qds_vec_insert_range(&v, 0, "aaaddd", 2), 0);
    EXPECT_EQ_INT(qds_vec_insert_range(&v, 1, "bbbccc", 2), 0);
    EXPECT_EQ_UINT(qds_vec_size(&v), 4);
    EXPECT_TRUE(memcmp(qds_vec_data(&v), "aaabbbcccddd", 12) == 0);
    qds_vec_free(&v);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_vec_del)
{
    struct qds_vec v;
    struct snapshot s;
    int out;

    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), NULL), 0);

    /* Empty vector: no element, store untouched. */
    out = -1;
    EXPECT_EQ_INT(qds_vec_del(&v, 0, &out), -ENOENT);
    EXPECT_EQ_INT(qds_vec_del(&v, 5, &out), -ENOENT);
    EXPECT_EQ_INT(qds_vec_del(&v, 0, NULL), -ENOENT);
    EXPECT_EQ_INT(out, -1);

    /* Out of range: unchanged, store untouched. */
    EXPECT_TRUE(push_seq(&v, 10));
    EXPECT_TRUE(snap_take(&s, &v));
    EXPECT_EQ_INT(qds_vec_del(&v, 10, &out), -ERANGE);
    EXPECT_EQ_INT(qds_vec_del(&v, 11, &out), -ERANGE);
    EXPECT_EQ_INT(qds_vec_del(&v, (size_t)-1, &out), -ERANGE);
    EXPECT_EQ_INT(qds_vec_del(&v, 10, NULL), -ERANGE);
    EXPECT_EQ_INT(out, -1);
    EXPECT_TRUE(snap_same(&s, &v));

    /* Last, first, middle: element copied out, order, buffer and
       capacity kept. */
    EXPECT_EQ_INT(qds_vec_del(&v, 9, &out), 0);
    EXPECT_EQ_INT(out, 9);
    EXPECT_TRUE(vec_eq(&v, (int[]){0, 1, 2, 3, 4, 5, 6, 7, 8}, 9));
    EXPECT_EQ_INT(qds_vec_del(&v, 0, &out), 0);
    EXPECT_EQ_INT(out, 0);
    EXPECT_TRUE(vec_eq(&v, (int[]){1, 2, 3, 4, 5, 6, 7, 8}, 8));
    EXPECT_EQ_INT(qds_vec_del(&v, 3, &out), 0);
    EXPECT_EQ_INT(out, 4);
    EXPECT_TRUE(vec_eq(&v, (int[]){1, 2, 3, 5, 6, 7, 8}, 7));
    EXPECT_EQ_UINT(qds_vec_cap(&v), s.cap);
    EXPECT_EQ_PTR(qds_vec_data(&v), s.data);

    /* NULL store discards the element. */
    EXPECT_EQ_INT(qds_vec_del(&v, 1, NULL), 0);
    EXPECT_TRUE(vec_eq(&v, (int[]){1, 3, 5, 6, 7, 8}, 6));

    /* Delete down to empty from the front, then no element. */
    for (int i = 0; i < 6; i++) {
        int expect = *int_at(&v, 0);
        EXPECT_EQ_INT(qds_vec_del(&v, 0, &out), 0);
        EXPECT_EQ_INT(out, expect);
    }
    EXPECT_TRUE(qds_vec_empty(&v));
    EXPECT_EQ_UINT(qds_vec_cap(&v), s.cap);
    EXPECT_EQ_INT(qds_vec_del(&v, 0, &out), -ENOENT);

    /* Still usable. */
    EXPECT_TRUE(push_seq(&v, 3));
    EXPECT_TRUE(vec_is_seq(&v, 3));
    qds_vec_free(&v);

    /* Struct elements: whole element copied. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(struct point), NULL), 0);
    struct point p = {.x = 1, .y = 0.5, .tag = 'a'};
    struct point q = {.x = 2, .y = 1.5, .tag = 'b'};
    struct point r = {0};
    EXPECT_EQ_INT(qds_vec_push(&v, &p), 0);
    EXPECT_EQ_INT(qds_vec_push(&v, &q), 0);
    EXPECT_EQ_INT(qds_vec_del(&v, 0, &r), 0);
    EXPECT_EQ_INT(r.x, 1);
    EXPECT_EQ_DOUBLE(r.y, 0.5);
    EXPECT_EQ_CHAR(r.tag, 'a');
    EXPECT_EQ_INT(((struct point *)qds_vec_front(&v))->x, 2);
    qds_vec_free(&v);

    /* Odd element size: exactly elem_size bytes written. */
    EXPECT_EQ_INT(qds_vec_init(&v, 3, NULL), 0);
    EXPECT_EQ_INT(qds_vec_push_range(&v, "aaabbbccc", 3), 0);
    char buf[] = "xxxx";
    EXPECT_EQ_INT(qds_vec_del(&v, 1, buf), 0);
    EXPECT_TRUE(memcmp(buf, "bbbx", 4) == 0);
    EXPECT_EQ_UINT(qds_vec_size(&v), 2);
    EXPECT_TRUE(memcmp(qds_vec_data(&v), "aaaccc", 6) == 0);
    qds_vec_free(&v);
}

UTEST_CASE(qds_vec_push)
{
    struct qds_vec v;
    struct counting_alloc ca;
    struct snapshot s;
    int x;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);

    /* First push allocates. */
    x = 0;
    EXPECT_EQ_INT(qds_vec_push(&v, &x), 0);
    EXPECT_EQ_UINT(qds_vec_size(&v), 1);
    EXPECT_GE_UINT(qds_vec_cap(&v), 1);
    EXPECT_FALSE(qds_vec_empty(&v));
    EXPECT_NOTNULL(qds_vec_data(&v));

    /* Many pushes: values in order, size <= capacity. */
    for (int i = 1; i < 1000; i++) {
        EXPECT_EQ_INT(qds_vec_push(&v, &i), 0);
        EXPECT_LE_UINT(qds_vec_size(&v), qds_vec_cap(&v));
    }
    EXPECT_TRUE(vec_is_seq(&v, 1000));

    /* Geometric growth: few allocations for 1000 pushes. */
    EXPECT_LE_UINT(ca.calls, 20);
    qds_vec_free(&v);

    /* Spare capacity: no reallocation, pointers stay valid. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);
    EXPECT_EQ_INT(qds_vec_reserve(&v, 8), 0);
    void *data = qds_vec_data(&v);
    size_t cap = qds_vec_cap(&v);
    EXPECT_TRUE(push_seq(&v, (int)cap));
    EXPECT_EQ_PTR(qds_vec_data(&v), data);

    /* Full: capacity doubles. */
    x = (int)cap;
    EXPECT_EQ_INT(qds_vec_push(&v, &x), 0);
    EXPECT_EQ_UINT(qds_vec_cap(&v), 2 * cap);
    EXPECT_TRUE(vec_is_seq(&v, cap + 1));
    qds_vec_free(&v);

    /* Source inside the vector, full capacity. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);
    EXPECT_TRUE(fill_to_cap(&v));
    size_t n = qds_vec_size(&v);
    EXPECT_EQ_INT(qds_vec_push(&v, qds_vec_back(&v)), 0);
    EXPECT_EQ_UINT(qds_vec_size(&v), n + 1);
    EXPECT_EQ_INT(*int_at(&v, n), (int)(n - 1));
    EXPECT_EQ_INT(qds_vec_push(&v, qds_vec_front(&v)), 0);
    EXPECT_EQ_INT(*int_at(&v, n + 1), 0);
    qds_vec_free(&v);

    /* Allocation failure on an empty vector. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);
    ca.fail = true;
    x = 1;
    EXPECT_EQ_INT(qds_vec_push(&v, &x), -ENOMEM);
    EXPECT_EQ_UINT(qds_vec_size(&v), 0);
    EXPECT_EQ_UINT(qds_vec_cap(&v), 0);
    EXPECT_NULL(qds_vec_data(&v));
    ca.fail = false;

    /* Allocation failure when full: unchanged. */
    EXPECT_TRUE(fill_to_cap(&v));
    EXPECT_TRUE(snap_take(&s, &v));
    ca.fail = true;
    EXPECT_EQ_INT(qds_vec_push(&v, &x), -ENOMEM);
    EXPECT_TRUE(snap_same(&s, &v));
    ca.fail = false;

    /* Recovers once memory is available again. */
    x = (int)qds_vec_size(&v);
    EXPECT_EQ_INT(qds_vec_push(&v, &x), 0);
    EXPECT_TRUE(vec_is_seq(&v, s.len + 1));
    qds_vec_free(&v);
    EXPECT_EQ_UINT(ca.live, 0);

    /* Struct elements. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(struct point), NULL), 0);
    for (int i = 0; i < 50; i++) {
        struct point p = {.x = i, .y = i * 0.5, .tag = (char)('a' + i % 26)};
        EXPECT_EQ_INT(qds_vec_push(&v, &p), 0);
    }
    for (size_t i = 0; i < 50; i++) {
        const struct point *p = qds_vec_at(&v, i);
        EXPECT_EQ_INT(p->x, (int)i);
        EXPECT_EQ_DOUBLE(p->y, (double)i * 0.5);
        EXPECT_EQ_CHAR(p->tag, (char)('a' + i % 26));
    }
    qds_vec_free(&v);

    /* One-byte elements. */
    EXPECT_EQ_INT(qds_vec_init(&v, 1, NULL), 0);
    for (const char *c = "hello"; *c; c++)
        EXPECT_EQ_INT(qds_vec_push(&v, c), 0);
    EXPECT_EQ_UINT(qds_vec_size(&v), 5);
    EXPECT_TRUE(memcmp(qds_vec_data(&v), "hello", 5) == 0);
    qds_vec_free(&v);
}

UTEST_CASE(qds_vec_push_range)
{
    struct qds_vec v;
    struct counting_alloc ca;
    struct snapshot s;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);

    /* Zero elements on an empty vector: no-op, nothing allocated. */
    EXPECT_EQ_INT(qds_vec_push_range(&v, NULL, 0), 0);
    EXPECT_EQ_UINT(qds_vec_size(&v), 0);
    EXPECT_EQ_UINT(qds_vec_cap(&v), 0);
    EXPECT_NULL(qds_vec_data(&v));
    EXPECT_EQ_UINT(ca.calls, 0);

    /* Into empty, then append. */
    EXPECT_EQ_INT(qds_vec_push_range(&v, (int[]){0, 1, 2}, 3), 0);
    EXPECT_EQ_INT(qds_vec_push_range(&v, (int[]){3}, 1), 0);
    EXPECT_EQ_INT(qds_vec_push_range(&v, (int[]){4, 5, 6, 7}, 4), 0);
    EXPECT_TRUE(vec_is_seq(&v, 8));

    /* Zero elements on a non-empty vector. */
    EXPECT_TRUE(snap_take(&s, &v));
    EXPECT_EQ_INT(qds_vec_push_range(&v, NULL, 0), 0);
    EXPECT_TRUE(snap_same(&s, &v));
    qds_vec_free(&v);

    /* Range much larger than the current capacity. */
    int big[300];
    for (int i = 0; i < 300; i++)
        big[i] = i;
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);
    EXPECT_EQ_INT(qds_vec_reserve(&v, 4), 0);
    EXPECT_EQ_INT(qds_vec_push_range(&v, big, 300), 0);
    EXPECT_TRUE(vec_is_seq(&v, 300));
    EXPECT_GE_UINT(qds_vec_cap(&v), 300);
    qds_vec_free(&v);

    /* Spare capacity: no reallocation. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);
    EXPECT_EQ_INT(qds_vec_reserve(&v, 16), 0);
    void *data = qds_vec_data(&v);
    EXPECT_EQ_INT(qds_vec_push_range(&v, big, 16), 0);
    EXPECT_EQ_PTR(qds_vec_data(&v), data);
    EXPECT_TRUE(vec_is_seq(&v, 16));
    qds_vec_free(&v);

    /* Allocation failure: unchanged. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);
    ca.fail = true;
    EXPECT_EQ_INT(qds_vec_push_range(&v, big, 3), -ENOMEM);
    EXPECT_EQ_UINT(qds_vec_size(&v), 0);
    EXPECT_EQ_UINT(qds_vec_cap(&v), 0);
    EXPECT_NULL(qds_vec_data(&v));
    ca.fail = false;
    EXPECT_TRUE(fill_to_cap(&v));
    EXPECT_TRUE(snap_take(&s, &v));
    ca.fail = true;
    EXPECT_EQ_INT(qds_vec_push_range(&v, big, 3), -ENOMEM);
    EXPECT_TRUE(snap_same(&s, &v));
    ca.fail = false;
    qds_vec_free(&v);
    EXPECT_EQ_UINT(ca.live, 0);

    /* Odd element size. */
    EXPECT_EQ_INT(qds_vec_init(&v, 3, NULL), 0);
    EXPECT_EQ_INT(qds_vec_push_range(&v, "aaabbb", 2), 0);
    EXPECT_EQ_INT(qds_vec_push_range(&v, "ccc", 1), 0);
    EXPECT_EQ_UINT(qds_vec_size(&v), 3);
    EXPECT_TRUE(memcmp(qds_vec_data(&v), "aaabbbccc", 9) == 0);
    qds_vec_free(&v);
}

UTEST_CASE(qds_vec_pop)
{
    struct qds_vec v;
    int out;

    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), NULL), 0);

    /* Empty vector: no element, store untouched. */
    out = -1;
    EXPECT_EQ_INT(qds_vec_pop(&v, &out), -ENOENT);
    EXPECT_EQ_INT(out, -1);
    EXPECT_EQ_INT(qds_vec_pop(&v, NULL), -ENOENT);
    EXPECT_EQ_UINT(qds_vec_size(&v), 0);

    /* Copies out the last element; buffer and capacity kept. */
    EXPECT_TRUE(push_seq(&v, 5));
    size_t cap = qds_vec_cap(&v);
    void *data = qds_vec_data(&v);
    EXPECT_EQ_INT(qds_vec_pop(&v, &out), 0);
    EXPECT_EQ_INT(out, 4);
    EXPECT_TRUE(vec_is_seq(&v, 4));
    EXPECT_EQ_UINT(qds_vec_cap(&v), cap);
    EXPECT_EQ_PTR(qds_vec_data(&v), data);

    /* NULL store discards the element. */
    EXPECT_EQ_INT(qds_vec_pop(&v, NULL), 0);
    EXPECT_TRUE(vec_is_seq(&v, 3));

    /* Pop down to empty in reverse order, then no element. */
    for (int i = 2; i >= 0; i--) {
        EXPECT_EQ_INT(qds_vec_pop(&v, &out), 0);
        EXPECT_EQ_INT(out, i);
    }
    EXPECT_TRUE(qds_vec_empty(&v));
    out = -1;
    EXPECT_EQ_INT(qds_vec_pop(&v, &out), -ENOENT);
    EXPECT_EQ_INT(out, -1);
    EXPECT_EQ_UINT(qds_vec_cap(&v), cap);

    /* Still usable. */
    EXPECT_TRUE(push_seq(&v, 2));
    EXPECT_TRUE(vec_is_seq(&v, 2));
    qds_vec_free(&v);

    /* Struct elements: whole element copied. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(struct point), NULL), 0);
    struct point p = {.x = 3, .y = 1.5, .tag = 'z'};
    struct point q = {0};
    EXPECT_EQ_INT(qds_vec_push(&v, &p), 0);
    EXPECT_EQ_INT(qds_vec_pop(&v, &q), 0);
    EXPECT_EQ_INT(q.x, 3);
    EXPECT_EQ_DOUBLE(q.y, 1.5);
    EXPECT_EQ_CHAR(q.tag, 'z');
    EXPECT_TRUE(qds_vec_empty(&v));
    qds_vec_free(&v);

    /* Odd element size: exactly elem_size bytes written. */
    EXPECT_EQ_INT(qds_vec_init(&v, 3, NULL), 0);
    EXPECT_EQ_INT(qds_vec_push_range(&v, "aaabbb", 2), 0);
    char buf[] = "xxxx";
    EXPECT_EQ_INT(qds_vec_pop(&v, buf), 0);
    EXPECT_TRUE(memcmp(buf, "bbbx", 4) == 0);
    EXPECT_EQ_UINT(qds_vec_size(&v), 1);
    qds_vec_free(&v);
}

static int cmp_int(const void *a, const void *b)
{
    int x = *(const int *)a;
    int y = *(const int *)b;

    return (x > y) - (x < y);
}

static int cmp_int_desc(const void *a, const void *b)
{
    return cmp_int(b, a);
}

static int cmp_point_x(const void *a, const void *b)
{
    const struct point *p = a;
    const struct point *q = b;

    return cmp_int(&p->x, &q->x);
}

static int cmp_3bytes(const void *a, const void *b)
{
    return memcmp(a, b, 3);
}

/* True if v's ints are in non-decreasing order. */
static bool vec_sorted(struct qds_vec *v)
{
    for (size_t i = 1; i < qds_vec_size(v); i++)
        if (*int_at(v, i - 1) > *int_at(v, i))
            return false;
    return true;
}

UTEST_CASE(qds_vec_sort)
{
    struct qds_vec v;
    struct counting_alloc ca;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), &ca.base), 0);

    /* Empty vector: no-op. */
    qds_vec_sort(&v, cmp_int);
    EXPECT_EQ_UINT(qds_vec_size(&v), 0);
    EXPECT_NULL(qds_vec_data(&v));

    /* Single element. */
    int x = 42;
    EXPECT_EQ_INT(qds_vec_push(&v, &x), 0);
    qds_vec_sort(&v, cmp_int);
    EXPECT_TRUE(vec_eq(&v, (int[]){42}, 1));
    qds_vec_clear(&v);

    /* Already sorted. */
    EXPECT_TRUE(push_seq(&v, 50));
    qds_vec_sort(&v, cmp_int);
    EXPECT_TRUE(vec_is_seq(&v, 50));
    qds_vec_clear(&v);

    /* Reverse order. */
    for (int i = 49; i >= 0; i--)
        EXPECT_EQ_INT(qds_vec_push(&v, &i), 0);
    qds_vec_sort(&v, cmp_int);
    EXPECT_TRUE(vec_is_seq(&v, 50));
    qds_vec_clear(&v);

    /* Duplicates and negatives. */
    EXPECT_EQ_INT(
        qds_vec_push_range(&v, (int[]){3, -1, 3, 0, -7, 3, 2, -1}, 8), 0);
    qds_vec_sort(&v, cmp_int);
    EXPECT_TRUE(vec_eq(&v, (int[]){-7, -1, -1, 0, 2, 3, 3, 3}, 8));
    qds_vec_clear(&v);

    /* Pseudo-random input: sorted, same multiset (sum kept). */
    unsigned seed = 12345;
    long sum = 0;
    for (int i = 0; i < 500; i++) {
        seed = seed * 1103515245u + 12345u;
        x = (int)(seed >> 16) % 1000 - 500;
        sum += x;
        EXPECT_EQ_INT(qds_vec_push(&v, &x), 0);
    }
    size_t cap = qds_vec_cap(&v);
    void *data = qds_vec_data(&v);
    size_t calls = ca.calls;
    qds_vec_sort(&v, cmp_int);
    EXPECT_TRUE(vec_sorted(&v));
    EXPECT_EQ_UINT(qds_vec_size(&v), 500);
    long after = 0;
    for (size_t i = 0; i < 500; i++)
        after += *int_at(&v, i);
    EXPECT_EQ_INT(after, sum);

    /* Sorting allocates nothing through the vector's allocator. */
    EXPECT_EQ_UINT(qds_vec_cap(&v), cap);
    EXPECT_EQ_PTR(qds_vec_data(&v), data);
    EXPECT_EQ_UINT(ca.calls, calls);

    /* Comparator decides the order. */
    qds_vec_sort(&v, cmp_int_desc);
    for (size_t i = 1; i < 500; i++)
        EXPECT_GE_INT(*int_at(&v, i - 1), *int_at(&v, i));
    qds_vec_free(&v);
    EXPECT_EQ_UINT(ca.live, 0);

    /* Struct elements: whole elements move together. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(struct point), NULL), 0);
    for (int i = 0; i < 20; i++) {
        struct point p = {.x = (i * 7) % 20, .y = 0.0, .tag = 'a'};
        p.y = p.x * 2.0;
        p.tag = (char)('a' + p.x);
        EXPECT_EQ_INT(qds_vec_push(&v, &p), 0);
    }
    qds_vec_sort(&v, cmp_point_x);
    for (size_t i = 0; i < 20; i++) {
        const struct point *p = qds_vec_at(&v, i);
        EXPECT_EQ_INT(p->x, (int)i);
        EXPECT_EQ_DOUBLE(p->y, (double)i * 2.0);
        EXPECT_EQ_CHAR(p->tag, (char)('a' + i));
    }
    qds_vec_free(&v);

    /* Odd element size. */
    EXPECT_EQ_INT(qds_vec_init(&v, 3, NULL), 0);
    EXPECT_EQ_INT(qds_vec_push_range(&v, "cccaaabbb", 3), 0);
    qds_vec_sort(&v, cmp_3bytes);
    EXPECT_TRUE(memcmp(qds_vec_data(&v), "aaabbbccc", 9) == 0);
    qds_vec_free(&v);
}

UTEST_CASE(accessors)
{
    struct qds_vec v;

    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(int), NULL), 0);
    EXPECT_TRUE(push_seq(&v, 5));

    EXPECT_EQ_UINT(qds_vec_size(&v), 5);
    EXPECT_GE_UINT(qds_vec_cap(&v), 5);
    EXPECT_EQ_UINT(qds_vec_elem_size(&v), sizeof(int));
    EXPECT_FALSE(qds_vec_empty(&v));

    /* data, front, at and back agree. */
    EXPECT_EQ_PTR(qds_vec_front(&v), qds_vec_data(&v));
    EXPECT_EQ_PTR(qds_vec_at(&v, 0), qds_vec_data(&v));
    EXPECT_EQ_PTR(qds_vec_back(&v), qds_vec_at(&v, 4));
    EXPECT_EQ_PTR(qds_vec_at(&v, 3), (int *)qds_vec_data(&v) + 3);
    EXPECT_EQ_INT(*(int *)qds_vec_front(&v), 0);
    EXPECT_EQ_INT(*(int *)qds_vec_back(&v), 4);

    /* Writes through at are visible. */
    *int_at(&v, 2) = 42;
    EXPECT_EQ_INT(((int *)qds_vec_data(&v))[2], 42);

    /* Single element: front == back. */
    qds_vec_clear(&v);
    int x = 7;
    EXPECT_EQ_INT(qds_vec_push(&v, &x), 0);
    EXPECT_EQ_PTR(qds_vec_front(&v), qds_vec_back(&v));
    EXPECT_EQ_INT(*(int *)qds_vec_back(&v), 7);
    qds_vec_free(&v);

    /* Element stride follows elem_size. */
    EXPECT_EQ_INT(qds_vec_init(&v, sizeof(struct point), NULL), 0);
    struct point p = {0};
    EXPECT_EQ_INT(qds_vec_push(&v, &p), 0);
    EXPECT_EQ_INT(qds_vec_push(&v, &p), 0);
    EXPECT_EQ_UINT((size_t)((char *)qds_vec_at(&v, 1) -
                            (char *)qds_vec_at(&v, 0)),
                   sizeof(struct point));
    qds_vec_free(&v);
}

UTEST_SUITE(vector)
{
    UTEST_RUNCASE(qds_vec_init);
    UTEST_RUNCASE(qds_vec_free);
    UTEST_RUNCASE(qds_vec_reserve);
    UTEST_RUNCASE(qds_vec_shrink_to_fit);
    UTEST_RUNCASE(qds_vec_clear);
    UTEST_RUNCASE(qds_vec_insert);
    UTEST_RUNCASE(qds_vec_insert_range);
    UTEST_RUNCASE(qds_vec_del);
    UTEST_RUNCASE(qds_vec_push);
    UTEST_RUNCASE(qds_vec_push_range);
    UTEST_RUNCASE(qds_vec_pop);
    UTEST_RUNCASE(qds_vec_sort);
    UTEST_RUNCASE(accessors);
}
