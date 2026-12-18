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

/* Unit tests for <qds/deque.h>. Spec: docs/api/deque.rst. */

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <qds/deque.h>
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

static bool is_pow2_or_zero(size_t x) { return (x & (x - 1)) == 0; }

static int *int_at(struct qds_deque *d, size_t idx)
{
    return qds_deque_at(d, idx);
}

/* True if d holds exactly expect[0..n), front to back. */
static bool deque_eq(struct qds_deque *d, const int *expect, size_t n)
{
    if (qds_deque_size(d) != n)
        return false;
    for (size_t i = 0; i < n; i++)
        if (*int_at(d, i) != expect[i])
            return false;
    return true;
}

/* True if d holds exactly 0, 1, ..., n - 1. */
static bool deque_is_seq(struct qds_deque *d, size_t n)
{
    if (qds_deque_size(d) != n)
        return false;
    for (size_t i = 0; i < n; i++)
        if (*int_at(d, i) != (int)i)
            return false;
    return true;
}

/* Push_back 0, 1, ..., n - 1. */
static bool push_seq(struct qds_deque *d, int n)
{
    for (int i = 0; i < n; i++)
        if (qds_deque_push_back(d, &i) != 0)
            return false;
    return true;
}

/*
 * Make an empty deque of capacity cap whose ring start is shifted by off,
 * then push_back 0..n-1. With off + n > cap the contents wrap around the
 * end of the buffer. Requires off < cap and n <= cap.
 */
static bool make_wrapped(struct qds_deque *d, size_t cap, size_t off, int n)
{
    int x = -1;

    if (qds_deque_reserve(d, cap) != 0 || qds_deque_cap(d) != cap)
        return false;
    for (size_t i = 0; i < off; i++)
        if (qds_deque_push_back(d, &x) != 0)
            return false;
    for (size_t i = 0; i < off; i++)
        if (qds_deque_pop_front(d, NULL) != 0)
            return false;
    return push_seq(d, n) && qds_deque_cap(d) == cap;
}

/* State of an int deque, for the strong failure guarantee. */
#define SNAP_MAX 256

struct snapshot {
    size_t len;
    size_t cap;
    void *front;
    int elems[SNAP_MAX];
};

static bool snap_take(struct snapshot *s, struct qds_deque *d)
{
    s->len = qds_deque_size(d);
    s->cap = qds_deque_cap(d);
    s->front = s->len ? qds_deque_front(d) : NULL;
    if (s->len > SNAP_MAX)
        return false;
    for (size_t i = 0; i < s->len; i++)
        s->elems[i] = *int_at(d, i);
    return true;
}

static bool snap_same(const struct snapshot *s, struct qds_deque *d)
{
    if (qds_deque_size(d) != s->len || qds_deque_cap(d) != s->cap)
        return false;
    if (s->len && qds_deque_front(d) != s->front)
        return false;
    return deque_eq(d, s->elems, s->len);
}

/* Reference model: plain array with memmove. */
#define MODEL_MAX 2048

struct model {
    size_t len;
    int a[MODEL_MAX];
};

static void model_insert(struct model *m, size_t idx, const int *src, size_t n)
{
    memmove(m->a + idx + n, m->a + idx, (m->len - idx) * sizeof(int));
    memcpy(m->a + idx, src, n * sizeof(int));
    m->len += n;
}

static int model_del(struct model *m, size_t idx)
{
    int x = m->a[idx];

    memmove(m->a + idx, m->a + idx + 1, (m->len - idx - 1) * sizeof(int));
    m->len--;
    return x;
}

static uint32_t rng_state;

static uint32_t rng(void)
{
    rng_state = rng_state * 1664525u + 1013904223u;
    return rng_state >> 8;
}

static int cmp_int(const void *a, const void *b)
{
    int x = *(const int *)a, y = *(const int *)b;

    return (x > y) - (x < y);
}

struct point {
    int x;
    double y;
    char tag;
};

UTEST_CASE(qds_deque_init)
{
    struct qds_deque d;
    struct counting_alloc ca;

    /* Default allocator. */
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), NULL), 0);
    EXPECT_EQ_UINT(qds_deque_size(&d), 0);
    EXPECT_EQ_UINT(qds_deque_cap(&d), 0);
    EXPECT_EQ_UINT(qds_deque_elem_size(&d), sizeof(int));
    EXPECT_TRUE(qds_deque_empty(&d));
    EXPECT_EQ_PTR(qds_deque_allocator(&d), &qds_allocator_libc);
    qds_deque_free(&d);

    /* Custom allocator: stored, and nothing allocated yet. */
    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
    EXPECT_EQ_PTR(qds_deque_allocator(&d), &ca.base);
    EXPECT_EQ_UINT(ca.calls, 0);
    qds_deque_free(&d);
    EXPECT_EQ_UINT(ca.live, 0);

    /* Odd and large element sizes. */
    EXPECT_EQ_INT(qds_deque_init(&d, 3, NULL), 0);
    EXPECT_EQ_UINT(qds_deque_elem_size(&d), 3);
    qds_deque_free(&d);

    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(struct point), NULL), 0);
    EXPECT_EQ_UINT(qds_deque_elem_size(&d), sizeof(struct point));
    qds_deque_free(&d);

    /* Zero element size. */
    EXPECT_EQ_INT(qds_deque_init(&d, 0, NULL), -EINVAL);
    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_deque_init(&d, 0, &ca.base), -EINVAL);
    EXPECT_EQ_UINT(ca.calls, 0);
}

UTEST_CASE(qds_deque_free)
{
    struct qds_deque d;
    struct counting_alloc ca;

    /* NULL: no-op. */
    qds_deque_free(NULL);

    /* Never allocated. */
    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
    qds_deque_free(&d);
    EXPECT_EQ_UINT(ca.live, 0);

    /* After growth from both ends. */
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
    for (int i = 0; i < 100; i++) {
        EXPECT_EQ_INT(qds_deque_push_back(&d, &i), 0);
        EXPECT_EQ_INT(qds_deque_push_front(&d, &i), 0);
    }
    EXPECT_GT_UINT(ca.live, 0);
    qds_deque_free(&d);
    EXPECT_EQ_UINT(ca.live, 0);

    /* Re-initialize with a different element size. */
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(struct point), &ca.base), 0);
    EXPECT_EQ_UINT(qds_deque_size(&d), 0);
    struct point p = {.x = 1, .y = 2.5, .tag = 'a'};
    EXPECT_EQ_INT(qds_deque_push_front(&d, &p), 0);
    EXPECT_EQ_INT(((struct point *)qds_deque_front(&d))->x, 1);
    qds_deque_free(&d);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_deque_reserve)
{
    struct qds_deque d;
    struct counting_alloc ca;
    struct snapshot s;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);

    /* Zero on an empty deque: no-op. */
    EXPECT_EQ_INT(qds_deque_reserve(&d, 0), 0);
    EXPECT_EQ_UINT(qds_deque_cap(&d), 0);

    /* Rounds up to a power of two. */
    EXPECT_EQ_INT(qds_deque_reserve(&d, 10), 0);
    EXPECT_EQ_UINT(qds_deque_cap(&d), 16);
    EXPECT_EQ_UINT(qds_deque_size(&d), 0);

    /* Exact power of two is kept. */
    EXPECT_EQ_INT(qds_deque_reserve(&d, 32), 0);
    EXPECT_EQ_UINT(qds_deque_cap(&d), 32);
    EXPECT_EQ_INT(qds_deque_reserve(&d, 33), 0);
    EXPECT_EQ_UINT(qds_deque_cap(&d), 64);

    /* Never shrinks. */
    EXPECT_EQ_INT(qds_deque_reserve(&d, 5), 0);
    EXPECT_EQ_INT(qds_deque_reserve(&d, 0), 0);
    EXPECT_EQ_UINT(qds_deque_cap(&d), 64);

    /* Pushing up to capacity does not reallocate. */
    size_t calls = ca.calls;
    EXPECT_TRUE(push_seq(&d, 64));
    EXPECT_EQ_UINT(ca.calls, calls);
    EXPECT_EQ_UINT(qds_deque_cap(&d), 64);
    qds_deque_free(&d);

    /* Growing a wrapped deque keeps order, for every ring offset. */
    for (size_t off = 0; off < 8; off++) {
        for (int n = 0; n <= 8; n++) {
            EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
            EXPECT_TRUE(make_wrapped(&d, 8, off, n));
            EXPECT_EQ_INT(qds_deque_reserve(&d, 20), 0);
            EXPECT_EQ_UINT(qds_deque_cap(&d), 32);
            EXPECT_TRUE(deque_is_seq(&d, (size_t)n));
            /* Both ends still work after the move. */
            int x = -1;
            EXPECT_EQ_INT(qds_deque_push_front(&d, &x), 0);
            x = n;
            EXPECT_EQ_INT(qds_deque_push_back(&d, &x), 0);
            EXPECT_EQ_INT(*int_at(&d, 0), -1);
            EXPECT_EQ_INT(qds_deque_pop_front(&d, NULL), 0);
            EXPECT_TRUE(deque_is_seq(&d, (size_t)n + 1));
            qds_deque_free(&d);
        }
    }
    EXPECT_EQ_UINT(ca.live, 0);

    /* Allocation failure: deque unchanged. */
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
    EXPECT_TRUE(make_wrapped(&d, 8, 5, 6));
    EXPECT_TRUE(snap_take(&s, &d));
    ca.fail = true;
    EXPECT_EQ_INT(qds_deque_reserve(&d, 9), -ENOMEM);
    EXPECT_TRUE(snap_same(&s, &d));
    /* Within capacity: no allocation needed, still succeeds. */
    EXPECT_EQ_INT(qds_deque_reserve(&d, 8), 0);
    EXPECT_TRUE(snap_same(&s, &d));
    ca.fail = false;
    qds_deque_free(&d);

    /* Allocation failure on an empty deque. */
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
    ca.fail = true;
    EXPECT_EQ_INT(qds_deque_reserve(&d, 8), -ENOMEM);
    EXPECT_EQ_UINT(qds_deque_cap(&d), 0);
    EXPECT_EQ_UINT(qds_deque_size(&d), 0);
    ca.fail = false;
    qds_deque_free(&d);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_deque_shrink_to_fit)
{
    struct qds_deque d;
    struct counting_alloc ca;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);

    /* Never allocated: nothing to do. */
    qds_deque_shrink_to_fit(&d);
    EXPECT_EQ_UINT(qds_deque_size(&d), 0);
    EXPECT_EQ_UINT(qds_deque_cap(&d), 0);

    /* Excess capacity: contents kept, power of two, never grows. */
    EXPECT_EQ_INT(qds_deque_reserve(&d, 128), 0);
    EXPECT_TRUE(push_seq(&d, 10));
    qds_deque_shrink_to_fit(&d);
    EXPECT_TRUE(deque_is_seq(&d, 10));
    EXPECT_GE_UINT(qds_deque_cap(&d), 10);
    EXPECT_LE_UINT(qds_deque_cap(&d), 128);
    EXPECT_TRUE(is_pow2_or_zero(qds_deque_cap(&d)));
    qds_deque_free(&d);

    /* Wrapped contents survive the shrink, at every offset. */
    for (size_t off = 0; off < 32; off += 3) {
        EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
        EXPECT_TRUE(make_wrapped(&d, 32, off, 5));
        qds_deque_shrink_to_fit(&d);
        EXPECT_TRUE(deque_is_seq(&d, 5));
        EXPECT_GE_UINT(qds_deque_cap(&d), 5);
        EXPECT_TRUE(is_pow2_or_zero(qds_deque_cap(&d)));
        /* Still usable at both ends. */
        int x = 5;
        EXPECT_EQ_INT(qds_deque_push_back(&d, &x), 0);
        x = -1;
        EXPECT_EQ_INT(qds_deque_push_front(&d, &x), 0);
        EXPECT_EQ_INT(qds_deque_pop_front(&d, NULL), 0);
        EXPECT_TRUE(deque_is_seq(&d, 6));
        qds_deque_free(&d);
    }
    EXPECT_EQ_UINT(ca.live, 0);

    /* After clear: empty and usable. */
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
    EXPECT_TRUE(push_seq(&d, 20));
    qds_deque_clear(&d);
    qds_deque_shrink_to_fit(&d);
    EXPECT_EQ_UINT(qds_deque_size(&d), 0);
    EXPECT_TRUE(is_pow2_or_zero(qds_deque_cap(&d)));
    EXPECT_TRUE(push_seq(&d, 5));
    EXPECT_TRUE(deque_is_seq(&d, 5));
    qds_deque_free(&d);
    EXPECT_EQ_UINT(ca.live, 0);

    /* Allocation failure: contents and capacity kept (layout may change). */
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
    EXPECT_TRUE(make_wrapped(&d, 64, 60, 10));
    ca.fail = true;
    qds_deque_shrink_to_fit(&d);
    ca.fail = false;
    EXPECT_GE_UINT(qds_deque_cap(&d), 10);
    EXPECT_TRUE(is_pow2_or_zero(qds_deque_cap(&d)));
    EXPECT_TRUE(deque_is_seq(&d, 10));
    qds_deque_free(&d);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_deque_clear)
{
    struct qds_deque d;
    struct counting_alloc ca;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);

    /* Never allocated. */
    qds_deque_clear(&d);
    EXPECT_TRUE(qds_deque_empty(&d));
    EXPECT_EQ_UINT(qds_deque_cap(&d), 0);

    /* Wrapped: capacity kept, refill without allocating. */
    EXPECT_TRUE(make_wrapped(&d, 16, 12, 10));
    qds_deque_clear(&d);
    EXPECT_TRUE(qds_deque_empty(&d));
    EXPECT_EQ_UINT(qds_deque_size(&d), 0);
    EXPECT_EQ_UINT(qds_deque_cap(&d), 16);

    size_t calls = ca.calls;
    EXPECT_TRUE(push_seq(&d, 16));
    EXPECT_EQ_UINT(ca.calls, calls);
    EXPECT_TRUE(deque_is_seq(&d, 16));

    /* Clear then push_front up to capacity, also without allocating. */
    qds_deque_clear(&d);
    for (int i = 15; i >= 0; i--)
        EXPECT_EQ_INT(qds_deque_push_front(&d, &i), 0);
    EXPECT_EQ_UINT(ca.calls, calls);
    EXPECT_TRUE(deque_is_seq(&d, 16));

    qds_deque_free(&d);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_deque_push_back)
{
    struct qds_deque d;
    struct counting_alloc ca;
    struct snapshot s;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);

    /* Order, size, and power-of-two capacity through growth. */
    for (int i = 0; i < 1000; i++) {
        EXPECT_EQ_INT(qds_deque_push_back(&d, &i), 0);
        EXPECT_EQ_INT(*(int *)qds_deque_back(&d), i);
        EXPECT_TRUE(is_pow2_or_zero(qds_deque_cap(&d)));
        EXPECT_GE_UINT(qds_deque_cap(&d), qds_deque_size(&d));
    }
    EXPECT_TRUE(deque_is_seq(&d, 1000));
    EXPECT_EQ_INT(*(int *)qds_deque_front(&d), 0);
    qds_deque_free(&d);

    /* Growth from a full, wrapped ring, at every offset. */
    for (size_t off = 0; off < 8; off++) {
        EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
        EXPECT_TRUE(make_wrapped(&d, 8, off, 8));
        int x = 8;
        EXPECT_EQ_INT(qds_deque_push_back(&d, &x), 0);
        EXPECT_EQ_UINT(qds_deque_cap(&d), 16);
        EXPECT_TRUE(deque_is_seq(&d, 9));
        qds_deque_free(&d);
    }

    /* Allocation failure on a full ring: unchanged. */
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
    EXPECT_TRUE(make_wrapped(&d, 8, 3, 8));
    EXPECT_TRUE(snap_take(&s, &d));
    ca.fail = true;
    int x = 99;
    EXPECT_EQ_INT(qds_deque_push_back(&d, &x), -ENOMEM);
    ca.fail = false;
    EXPECT_TRUE(snap_same(&s, &d));
    qds_deque_free(&d);

    /* Allocation failure on first push. */
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
    ca.fail = true;
    EXPECT_EQ_INT(qds_deque_push_back(&d, &x), -ENOMEM);
    ca.fail = false;
    EXPECT_TRUE(qds_deque_empty(&d));
    EXPECT_EQ_UINT(qds_deque_cap(&d), 0);
    qds_deque_free(&d);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_deque_push_front)
{
    struct qds_deque d;
    struct counting_alloc ca;
    struct snapshot s;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);

    /* First push into a never-allocated deque. */
    int x = 999;
    EXPECT_EQ_INT(qds_deque_push_front(&d, &x), 0);
    EXPECT_EQ_UINT(qds_deque_size(&d), 1);
    EXPECT_EQ_PTR(qds_deque_front(&d), qds_deque_back(&d));
    EXPECT_EQ_INT(qds_deque_pop_back(&d, NULL), 0);

    /* Reverse order through growth. */
    for (int i = 999; i >= 0; i--) {
        EXPECT_EQ_INT(qds_deque_push_front(&d, &i), 0);
        EXPECT_EQ_INT(*(int *)qds_deque_front(&d), i);
        EXPECT_TRUE(is_pow2_or_zero(qds_deque_cap(&d)));
    }
    EXPECT_TRUE(deque_is_seq(&d, 1000));
    qds_deque_free(&d);

    /* Growth from a full, wrapped ring, at every offset. */
    for (size_t off = 0; off < 8; off++) {
        EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
        EXPECT_TRUE(make_wrapped(&d, 8, off, 8));
        x = -1;
        EXPECT_EQ_INT(qds_deque_push_front(&d, &x), 0);
        EXPECT_EQ_UINT(qds_deque_cap(&d), 16);
        EXPECT_TRUE(deque_eq(&d, (int[]){-1, 0, 1, 2, 3, 4, 5, 6, 7}, 9));
        qds_deque_free(&d);
    }

    /* Allocation failure on a full ring: unchanged. */
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
    EXPECT_TRUE(make_wrapped(&d, 8, 5, 8));
    EXPECT_TRUE(snap_take(&s, &d));
    ca.fail = true;
    EXPECT_EQ_INT(qds_deque_push_front(&d, &x), -ENOMEM);
    ca.fail = false;
    EXPECT_TRUE(snap_same(&s, &d));
    qds_deque_free(&d);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_deque_push_back_range)
{
    struct qds_deque d;
    struct counting_alloc ca;
    struct snapshot s;
    int src[40];

    for (int i = 0; i < 40; i++)
        src[i] = 100 + i;
    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);

    /* n == 0: no-op, data may be NULL. */
    EXPECT_EQ_INT(qds_deque_push_back_range(&d, NULL, 0), 0);
    EXPECT_TRUE(qds_deque_empty(&d));
    EXPECT_EQ_UINT(ca.calls, 0);

    /* Into empty: order kept, data[n - 1] is the back. */
    EXPECT_EQ_INT(qds_deque_push_back_range(&d, src, 5), 0);
    EXPECT_TRUE(deque_eq(&d, src, 5));
    EXPECT_EQ_INT(*(int *)qds_deque_back(&d), src[4]);
    qds_deque_free(&d);

    /* Every offset and a spread of n, wrapping and growing, against the
     * model. */
    static const size_t ns[] = {1, 2, 5, 6, 7, 20, 40};
    for (size_t k = 0; k < sizeof(ns) / sizeof(ns[0]); k++) {
        for (size_t off = 0; off < 16; off++) {
            struct model m = {0};
            for (int i = 0; i < 10; i++)
                m.a[m.len++] = i;
            EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
            EXPECT_TRUE(make_wrapped(&d, 16, off, 10));
            EXPECT_EQ_INT(qds_deque_push_back_range(&d, src, ns[k]), 0);
            model_insert(&m, m.len, src, ns[k]);
            EXPECT_TRUE(deque_eq(&d, m.a, m.len));
            EXPECT_TRUE(is_pow2_or_zero(qds_deque_cap(&d)));
            EXPECT_GE_UINT(qds_deque_cap(&d), m.len);
            qds_deque_free(&d);
        }
    }

    /* Allocation failure: unchanged. */
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
    EXPECT_TRUE(make_wrapped(&d, 16, 13, 10));
    EXPECT_TRUE(snap_take(&s, &d));
    ca.fail = true;
    EXPECT_EQ_INT(qds_deque_push_back_range(&d, src, 7), -ENOMEM);
    EXPECT_EQ_INT(qds_deque_push_back_range(&d, src, 40), -ENOMEM);
    ca.fail = false;
    EXPECT_TRUE(snap_same(&s, &d));
    qds_deque_free(&d);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_deque_push_front_range)
{
    struct qds_deque d;
    struct counting_alloc ca;
    struct snapshot s;
    int src[40];

    for (int i = 0; i < 40; i++)
        src[i] = 100 + i;
    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);

    /* n == 0: no-op, data may be NULL. */
    EXPECT_EQ_INT(qds_deque_push_front_range(&d, NULL, 0), 0);
    EXPECT_TRUE(qds_deque_empty(&d));
    EXPECT_EQ_UINT(ca.calls, 0);

    /* Order kept (not reversed): data[0] is the front. */
    EXPECT_EQ_INT(qds_deque_push_front_range(&d, src, 5), 0);
    EXPECT_TRUE(deque_eq(&d, src, 5));
    EXPECT_EQ_INT(qds_deque_push_front_range(&d, src + 10, 2), 0);
    EXPECT_TRUE(
        deque_eq(&d, (int[]){110, 111, 100, 101, 102, 103, 104}, 7));
    EXPECT_EQ_INT(*(int *)qds_deque_front(&d), src[10]);
    qds_deque_free(&d);

    /* Every offset and a spread of n, wrapping and growing, against the
     * model. */
    static const size_t ns[] = {1, 2, 5, 6, 7, 20, 40};
    for (size_t k = 0; k < sizeof(ns) / sizeof(ns[0]); k++) {
        for (size_t off = 0; off < 16; off++) {
            struct model m = {0};
            for (int i = 0; i < 10; i++)
                m.a[m.len++] = i;
            EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
            EXPECT_TRUE(make_wrapped(&d, 16, off, 10));
            EXPECT_EQ_INT(qds_deque_push_front_range(&d, src, ns[k]), 0);
            model_insert(&m, 0, src, ns[k]);
            EXPECT_TRUE(deque_eq(&d, m.a, m.len));
            EXPECT_TRUE(is_pow2_or_zero(qds_deque_cap(&d)));
            EXPECT_GE_UINT(qds_deque_cap(&d), m.len);
            qds_deque_free(&d);
        }
    }

    /* Allocation failure: unchanged. */
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
    EXPECT_TRUE(make_wrapped(&d, 16, 13, 10));
    EXPECT_TRUE(snap_take(&s, &d));
    ca.fail = true;
    EXPECT_EQ_INT(qds_deque_push_front_range(&d, src, 7), -ENOMEM);
    EXPECT_EQ_INT(qds_deque_push_front_range(&d, src, 40), -ENOMEM);
    ca.fail = false;
    EXPECT_TRUE(snap_same(&s, &d));
    qds_deque_free(&d);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_deque_pop_back)
{
    struct qds_deque d;
    int out = -7;

    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), NULL), 0);

    /* Empty: -ENOENT, store untouched. */
    EXPECT_EQ_INT(qds_deque_pop_back(&d, &out), -ENOENT);
    EXPECT_EQ_INT(out, -7);
    EXPECT_EQ_INT(qds_deque_pop_back(&d, NULL), -ENOENT);

    /* Pops across the wrap point. */
    EXPECT_TRUE(make_wrapped(&d, 8, 6, 8));
    for (int i = 7; i >= 0; i--) {
        EXPECT_EQ_INT(qds_deque_pop_back(&d, &out), 0);
        EXPECT_EQ_INT(out, i);
        EXPECT_EQ_UINT(qds_deque_size(&d), (size_t)i);
    }
    EXPECT_TRUE(qds_deque_empty(&d));
    EXPECT_EQ_UINT(qds_deque_cap(&d), 8);

    /* Empty again after draining. */
    out = -7;
    EXPECT_EQ_INT(qds_deque_pop_back(&d, &out), -ENOENT);
    EXPECT_EQ_INT(out, -7);

    /* NULL store discards. */
    EXPECT_TRUE(push_seq(&d, 3));
    EXPECT_EQ_INT(qds_deque_pop_back(&d, NULL), 0);
    EXPECT_TRUE(deque_is_seq(&d, 2));

    /* Pop the element pushed at the other end. */
    qds_deque_clear(&d);
    int x = 42;
    EXPECT_EQ_INT(qds_deque_push_front(&d, &x), 0);
    EXPECT_EQ_INT(qds_deque_pop_back(&d, &out), 0);
    EXPECT_EQ_INT(out, 42);
    EXPECT_TRUE(qds_deque_empty(&d));

    qds_deque_free(&d);
}

UTEST_CASE(qds_deque_pop_front)
{
    struct qds_deque d;
    int out = -7;

    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), NULL), 0);

    /* Empty: -ENOENT, store untouched. */
    EXPECT_EQ_INT(qds_deque_pop_front(&d, &out), -ENOENT);
    EXPECT_EQ_INT(out, -7);
    EXPECT_EQ_INT(qds_deque_pop_front(&d, NULL), -ENOENT);

    /* Pops across the wrap point. */
    EXPECT_TRUE(make_wrapped(&d, 8, 5, 8));
    for (int i = 0; i < 8; i++) {
        EXPECT_EQ_INT(qds_deque_pop_front(&d, &out), 0);
        EXPECT_EQ_INT(out, i);
    }
    EXPECT_TRUE(qds_deque_empty(&d));
    out = -7;
    EXPECT_EQ_INT(qds_deque_pop_front(&d, &out), -ENOENT);
    EXPECT_EQ_INT(out, -7);

    /* NULL store discards. */
    EXPECT_TRUE(push_seq(&d, 3));
    EXPECT_EQ_INT(qds_deque_pop_front(&d, NULL), 0);
    EXPECT_TRUE(deque_eq(&d, (int[]){1, 2}, 2));

    /* FIFO use: the ring cycles many times without growing. */
    qds_deque_clear(&d);
    size_t cap = qds_deque_cap(&d);
    int next_in = 0, next_out = 0;
    for (int round = 0; round < 1000; round++) {
        EXPECT_EQ_INT(qds_deque_push_back(&d, &next_in), 0);
        next_in++;
        if (qds_deque_size(&d) == 3) {
            EXPECT_EQ_INT(qds_deque_pop_front(&d, &out), 0);
            EXPECT_EQ_INT(out, next_out);
            next_out++;
        }
    }
    EXPECT_EQ_UINT(qds_deque_cap(&d), cap);

    qds_deque_free(&d);
}

UTEST_CASE(qds_deque_insert)
{
    struct qds_deque d;
    struct counting_alloc ca;
    struct snapshot s;
    int x;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);

    /* Out of range on an empty deque. */
    x = 1;
    EXPECT_EQ_INT(qds_deque_insert(&d, 1, &x), -ERANGE);
    EXPECT_EQ_UINT(qds_deque_size(&d), 0);

    /* Into empty, then at end, front and middle. */
    x = 20;
    EXPECT_EQ_INT(qds_deque_insert(&d, 0, &x), 0);
    x = 40;
    EXPECT_EQ_INT(qds_deque_insert(&d, 1, &x), 0);
    x = 10;
    EXPECT_EQ_INT(qds_deque_insert(&d, 0, &x), 0);
    x = 30;
    EXPECT_EQ_INT(qds_deque_insert(&d, 2, &x), 0);
    x = 50;
    EXPECT_EQ_INT(qds_deque_insert(&d, 4, &x), 0);
    EXPECT_TRUE(deque_eq(&d, (int[]){10, 20, 30, 40, 50}, 5));

    /* Out of range: unchanged. */
    EXPECT_TRUE(snap_take(&s, &d));
    x = 99;
    EXPECT_EQ_INT(qds_deque_insert(&d, 6, &x), -ERANGE);
    EXPECT_EQ_INT(qds_deque_insert(&d, (size_t)-1, &x), -ERANGE);
    EXPECT_TRUE(snap_same(&s, &d));
    qds_deque_free(&d);

    /* Every position, every ring offset, with room to spare. */
    for (size_t off = 0; off < 16; off++) {
        for (size_t idx = 0; idx <= 10; idx++) {
            struct model m = {0};
            for (int i = 0; i < 10; i++)
                m.a[m.len++] = i;
            EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
            EXPECT_TRUE(make_wrapped(&d, 16, off, 10));
            x = 100;
            EXPECT_EQ_INT(qds_deque_insert(&d, idx, &x), 0);
            model_insert(&m, idx, &x, 1);
            EXPECT_TRUE(deque_eq(&d, m.a, m.len));
            EXPECT_EQ_UINT(qds_deque_cap(&d), 16);
            qds_deque_free(&d);
        }
    }

    /* Every position into a full wrapped ring: growth. */
    for (size_t off = 0; off < 8; off++) {
        for (size_t idx = 0; idx <= 8; idx++) {
            struct model m = {0};
            for (int i = 0; i < 8; i++)
                m.a[m.len++] = i;
            EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
            EXPECT_TRUE(make_wrapped(&d, 8, off, 8));
            x = 100;
            EXPECT_EQ_INT(qds_deque_insert(&d, idx, &x), 0);
            model_insert(&m, idx, &x, 1);
            EXPECT_TRUE(deque_eq(&d, m.a, m.len));
            EXPECT_EQ_UINT(qds_deque_cap(&d), 16);
            qds_deque_free(&d);
        }
    }

    /* Allocation failure on a full ring: unchanged. */
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
    EXPECT_TRUE(make_wrapped(&d, 8, 4, 8));
    EXPECT_TRUE(snap_take(&s, &d));
    ca.fail = true;
    EXPECT_EQ_INT(qds_deque_insert(&d, 3, &x), -ENOMEM);
    EXPECT_EQ_INT(qds_deque_insert(&d, 0, &x), -ENOMEM);
    EXPECT_EQ_INT(qds_deque_insert(&d, 8, &x), -ENOMEM);
    ca.fail = false;
    EXPECT_TRUE(snap_same(&s, &d));
    qds_deque_free(&d);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_deque_insert_range)
{
    struct qds_deque d;
    struct counting_alloc ca;
    struct snapshot s;
    int src[40];

    for (int i = 0; i < 40; i++)
        src[i] = 100 + i;
    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);

    /* n == 0: no-op, data may be NULL, even when idx is valid. */
    EXPECT_EQ_INT(qds_deque_insert_range(&d, 0, NULL, 0), 0);
    EXPECT_TRUE(qds_deque_empty(&d));
    EXPECT_EQ_UINT(ca.calls, 0);

    /* Into empty. */
    EXPECT_EQ_INT(qds_deque_insert_range(&d, 0, src, 3), 0);
    EXPECT_TRUE(deque_eq(&d, src, 3));

    /* Out of range: unchanged. */
    EXPECT_TRUE(snap_take(&s, &d));
    EXPECT_EQ_INT(qds_deque_insert_range(&d, 4, src, 2), -ERANGE);
    EXPECT_EQ_INT(qds_deque_insert_range(&d, (size_t)-1, src, 2), -ERANGE);
    EXPECT_TRUE(snap_same(&s, &d));
    qds_deque_free(&d);

    /* Every position, offset and a spread of n, against the model. */
    static const size_t ns[] = {1, 2, 5, 6, 7, 20, 40};
    for (size_t k = 0; k < sizeof(ns) / sizeof(ns[0]); k++) {
        size_t n = ns[k];
        for (size_t off = 0; off < 16; off += 3) {
            for (size_t idx = 0; idx <= 10; idx++) {
                struct model m = {0};
                for (int i = 0; i < 10; i++)
                    m.a[m.len++] = i;
                EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
                EXPECT_TRUE(make_wrapped(&d, 16, off, 10));
                EXPECT_EQ_INT(qds_deque_insert_range(&d, idx, src, n), 0);
                model_insert(&m, idx, src, n);
                EXPECT_TRUE(deque_eq(&d, m.a, m.len));
                EXPECT_TRUE(is_pow2_or_zero(qds_deque_cap(&d)));
                EXPECT_GE_UINT(qds_deque_cap(&d), m.len);
                qds_deque_free(&d);
            }
        }
    }

    /* Allocation failure: unchanged. */
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
    EXPECT_TRUE(make_wrapped(&d, 16, 13, 10));
    EXPECT_TRUE(snap_take(&s, &d));
    ca.fail = true;
    EXPECT_EQ_INT(qds_deque_insert_range(&d, 4, src, 7), -ENOMEM);
    EXPECT_EQ_INT(qds_deque_insert_range(&d, 0, src, 40), -ENOMEM);
    EXPECT_EQ_INT(qds_deque_insert_range(&d, 10, src, 40), -ENOMEM);
    ca.fail = false;
    EXPECT_TRUE(snap_same(&s, &d));
    qds_deque_free(&d);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_deque_del)
{
    struct qds_deque d;
    struct snapshot s;
    int out;

    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), NULL), 0);

    /* Empty: -ENOENT, store untouched. */
    out = -7;
    EXPECT_EQ_INT(qds_deque_del(&d, 0, &out), -ENOENT);
    EXPECT_EQ_INT(out, -7);

    /* Out of range: -ERANGE, unchanged, store untouched. */
    EXPECT_TRUE(push_seq(&d, 5));
    EXPECT_TRUE(snap_take(&s, &d));
    EXPECT_EQ_INT(qds_deque_del(&d, 5, &out), -ERANGE);
    EXPECT_EQ_INT(qds_deque_del(&d, (size_t)-1, &out), -ERANGE);
    EXPECT_EQ_INT(out, -7);
    EXPECT_TRUE(snap_same(&s, &d));

    /* NULL store discards. */
    EXPECT_EQ_INT(qds_deque_del(&d, 2, NULL), 0);
    EXPECT_TRUE(deque_eq(&d, (int[]){0, 1, 3, 4}, 4));
    qds_deque_free(&d);

    /* Every position, every ring offset, against the model. */
    for (size_t off = 0; off < 16; off++) {
        for (size_t idx = 0; idx < 12; idx++) {
            struct model m = {0};
            for (int i = 0; i < 12; i++)
                m.a[m.len++] = i;
            EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), NULL), 0);
            EXPECT_TRUE(make_wrapped(&d, 16, off, 12));
            EXPECT_EQ_INT(qds_deque_del(&d, idx, &out), 0);
            EXPECT_EQ_INT(out, model_del(&m, idx));
            EXPECT_TRUE(deque_eq(&d, m.a, m.len));
            /* Both ends still consistent. */
            int x = -1;
            EXPECT_EQ_INT(qds_deque_push_front(&d, &x), 0);
            EXPECT_EQ_INT(qds_deque_push_back(&d, &x), 0);
            EXPECT_EQ_INT(qds_deque_pop_front(&d, NULL), 0);
            EXPECT_EQ_INT(qds_deque_pop_back(&d, NULL), 0);
            EXPECT_TRUE(deque_eq(&d, m.a, m.len));
            qds_deque_free(&d);
        }
    }

    /* Drain by deleting from the middle. */
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), NULL), 0);
    EXPECT_TRUE(make_wrapped(&d, 8, 7, 8));
    while (!qds_deque_empty(&d))
        EXPECT_EQ_INT(qds_deque_del(&d, qds_deque_size(&d) / 2, NULL), 0);
    EXPECT_EQ_INT(qds_deque_del(&d, 0, NULL), -ENOENT);
    qds_deque_free(&d);
}

UTEST_CASE(qds_deque_sort)
{
    struct qds_deque d;
    int expect[16];

    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), NULL), 0);

    /* Empty: no-op, never allocated. */
    qds_deque_sort(&d, cmp_int);
    EXPECT_TRUE(qds_deque_empty(&d));
    EXPECT_EQ_UINT(qds_deque_cap(&d), 0);
    qds_deque_free(&d);

    /* Wrapped, reversed contents, at every offset. */
    for (size_t off = 0; off < 16; off++) {
        for (int n = 1; n <= 16; n += 5) {
            EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), NULL), 0);
            EXPECT_EQ_INT(qds_deque_reserve(&d, 16), 0);
            int x = -1;
            for (size_t i = 0; i < off; i++)
                EXPECT_EQ_INT(qds_deque_push_back(&d, &x), 0);
            for (size_t i = 0; i < off; i++)
                EXPECT_EQ_INT(qds_deque_pop_front(&d, NULL), 0);
            for (int i = n - 1; i >= 0; i--)
                EXPECT_EQ_INT(qds_deque_push_back(&d, &i), 0);
            qds_deque_sort(&d, cmp_int);
            EXPECT_TRUE(deque_is_seq(&d, (size_t)n));
            EXPECT_EQ_UINT(qds_deque_cap(&d), 16);

            /* Both ends usable afterwards. */
            x = n;
            EXPECT_EQ_INT(qds_deque_push_back(&d, &x), 0);
            x = -1;
            EXPECT_EQ_INT(qds_deque_push_front(&d, &x), 0);
            EXPECT_EQ_INT(qds_deque_pop_front(&d, NULL), 0);
            EXPECT_TRUE(deque_is_seq(&d, (size_t)n + 1));
            qds_deque_free(&d);
        }
    }

    /* Duplicates and negatives. */
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), NULL), 0);
    int vals[] = {3, -1, 3, 0, -5, 3, 2, -1};
    for (int i = 0; i < 8; i++) {
        int err = i % 2 ? qds_deque_push_front(&d, &vals[i])
                        : qds_deque_push_back(&d, &vals[i]);
        EXPECT_EQ_INT(err, 0);
        expect[i] = vals[i];
    }
    qsort(expect, 8, sizeof(int), cmp_int);
    qds_deque_sort(&d, cmp_int);
    EXPECT_TRUE(deque_eq(&d, expect, 8));
    qds_deque_free(&d);
}

/* The head wraps past the end of the buffer many times in both directions,
 * then every capacity-changing path must still see a valid head. */
UTEST_CASE(head_cycling)
{
    struct qds_deque d;
    struct counting_alloc ca;
    int x, out;

    counting_alloc_init(&ca);

    /* Forward: push_back / pop_front cycles the head, then growth. */
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
    EXPECT_EQ_INT(qds_deque_reserve(&d, 8), 0);
    for (int round = 0; round < 37; round++) {
        x = round;
        EXPECT_EQ_INT(qds_deque_push_back(&d, &x), 0);
        EXPECT_EQ_INT(qds_deque_pop_front(&d, &out), 0);
        EXPECT_EQ_INT(out, round);
    }
    EXPECT_EQ_UINT(qds_deque_cap(&d), 8);
    EXPECT_TRUE(push_seq(&d, 9)); /* fills the ring, then grows */
    EXPECT_EQ_UINT(qds_deque_cap(&d), 16);
    EXPECT_TRUE(deque_is_seq(&d, 9));
    qds_deque_free(&d);

    /* Backward: push_front / pop_back cycles the head, then growth. */
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
    EXPECT_EQ_INT(qds_deque_reserve(&d, 8), 0);
    for (int round = 0; round < 37; round++) {
        x = round;
        EXPECT_EQ_INT(qds_deque_push_front(&d, &x), 0);
        EXPECT_EQ_INT(qds_deque_pop_back(&d, &out), 0);
        EXPECT_EQ_INT(out, round);
    }
    for (int i = 8; i >= 0; i--)
        EXPECT_EQ_INT(qds_deque_push_front(&d, &i), 0);
    EXPECT_EQ_UINT(qds_deque_cap(&d), 16);
    EXPECT_TRUE(deque_is_seq(&d, 9));
    qds_deque_free(&d);

    /* Every head position before growth, shrink, and sort. */
    for (int k = 0; k < 24; k++) {
        EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
        EXPECT_EQ_INT(qds_deque_reserve(&d, 8), 0);
        x = -1;
        for (int i = 0; i < k; i++) {
            EXPECT_EQ_INT(qds_deque_push_back(&d, &x), 0);
            EXPECT_EQ_INT(qds_deque_pop_front(&d, NULL), 0);
        }
        EXPECT_TRUE(push_seq(&d, 6));

        /* Grow with reserve. */
        EXPECT_EQ_INT(qds_deque_reserve(&d, 9), 0);
        EXPECT_TRUE(deque_is_seq(&d, 6));

        /* Shrink back to 8. */
        qds_deque_shrink_to_fit(&d);
        EXPECT_EQ_UINT(qds_deque_cap(&d), 8);
        EXPECT_TRUE(deque_is_seq(&d, 6));

        /* Insert and delete near the front move the head as well. */
        x = 100;
        EXPECT_EQ_INT(qds_deque_insert(&d, 1, &x), 0);
        EXPECT_EQ_INT(qds_deque_del(&d, 1, &out), 0);
        EXPECT_EQ_INT(out, 100);
        EXPECT_TRUE(deque_is_seq(&d, 6));

        /* Sort after reversing the contents. */
        for (int i = 0; i < 6; i++)
            *int_at(&d, (size_t)i) = 5 - i;
        qds_deque_sort(&d, cmp_int);
        EXPECT_TRUE(deque_is_seq(&d, 6));

        /* Fill and grow by push_front. */
        x = -1;
        EXPECT_EQ_INT(qds_deque_push_front(&d, &x), 0);
        EXPECT_EQ_INT(qds_deque_push_front(&d, &x), 0);
        EXPECT_EQ_INT(qds_deque_push_front(&d, &x), 0);
        EXPECT_EQ_UINT(qds_deque_cap(&d), 16);
        for (int i = 0; i < 3; i++)
            EXPECT_EQ_INT(qds_deque_pop_front(&d, NULL), 0);
        EXPECT_TRUE(deque_is_seq(&d, 6));
        qds_deque_free(&d);
    }
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(accessors)
{
    struct qds_deque d;

    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), NULL), 0);
    EXPECT_TRUE(make_wrapped(&d, 8, 5, 8));

    /* at / front / back follow logical order across the wrap. */
    for (size_t i = 0; i < 8; i++)
        EXPECT_EQ_INT(*int_at(&d, i), (int)i);
    EXPECT_EQ_PTR(qds_deque_front(&d), qds_deque_at(&d, 0));
    EXPECT_EQ_PTR(qds_deque_back(&d), qds_deque_at(&d, 7));
    EXPECT_EQ_INT(*(int *)qds_deque_front(&d), 0);
    EXPECT_EQ_INT(*(int *)qds_deque_back(&d), 7);

    /* Writes through at are visible. */
    *int_at(&d, 6) = 42;
    EXPECT_EQ_INT(*int_at(&d, 6), 42);
    int out;
    EXPECT_EQ_INT(qds_deque_pop_back(&d, NULL), 0);
    EXPECT_EQ_INT(qds_deque_pop_back(&d, &out), 0);
    EXPECT_EQ_INT(out, 42);

    /* Single element: front == back. */
    qds_deque_clear(&d);
    int x = 7;
    EXPECT_EQ_INT(qds_deque_push_front(&d, &x), 0);
    EXPECT_EQ_PTR(qds_deque_front(&d), qds_deque_back(&d));
    EXPECT_EQ_INT(*(int *)qds_deque_back(&d), 7);
    qds_deque_free(&d);

    /* Struct elements: values intact across the wrap. */
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(struct point), NULL), 0);
    for (int i = 0; i < 5; i++) {
        struct point p = {.x = i, .y = i * 0.5, .tag = (char)('a' + i)};
        EXPECT_EQ_INT(qds_deque_push_back(&d, &p), 0);
        p.x = -i;
        EXPECT_EQ_INT(qds_deque_push_front(&d, &p), 0);
    }
    for (size_t i = 0; i < 10; i++) {
        struct point *p = qds_deque_at(&d, i);
        int k = i < 5 ? 4 - (int)i : (int)i - 5;
        EXPECT_EQ_INT(p->x, i < 5 ? -k : k);
        EXPECT_EQ_DOUBLE(p->y, k * 0.5);
        EXPECT_EQ_CHAR(p->tag, (char)('a' + k));
    }
    qds_deque_free(&d);
}

/* Random operations against the reference model. */
UTEST_CASE(random_ops)
{
    struct qds_deque d;
    struct counting_alloc ca;
    struct model *m = calloc(1, sizeof(*m));
    int src[8], out, x;

    EXPECT_NOTNULL(m);
    if (!m)
        return;
    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_deque_init(&d, sizeof(int), &ca.base), 0);
    rng_state = 12345;

    for (int step = 0; step < 20000 && m->len + 8 < MODEL_MAX; step++) {
        x = (int)(rng() % 100000);
        switch (rng() % 10) {
        case 0:
            EXPECT_EQ_INT(qds_deque_push_back(&d, &x), 0);
            model_insert(m, m->len, &x, 1);
            break;
        case 1:
            EXPECT_EQ_INT(qds_deque_push_front(&d, &x), 0);
            model_insert(m, 0, &x, 1);
            break;
        case 2:
            if (m->len) {
                EXPECT_EQ_INT(qds_deque_pop_back(&d, &out), 0);
                EXPECT_EQ_INT(out, model_del(m, m->len - 1));
            } else {
                EXPECT_EQ_INT(qds_deque_pop_back(&d, &out), -ENOENT);
            }
            break;
        case 3:
            if (m->len) {
                EXPECT_EQ_INT(qds_deque_pop_front(&d, &out), 0);
                EXPECT_EQ_INT(out, model_del(m, 0));
            } else {
                EXPECT_EQ_INT(qds_deque_pop_front(&d, &out), -ENOENT);
            }
            break;
        case 4: {
            size_t idx = rng() % (m->len + 1);
            EXPECT_EQ_INT(qds_deque_insert(&d, idx, &x), 0);
            model_insert(m, idx, &x, 1);
            break;
        }
        case 5: {
            size_t idx = rng() % (m->len + 1);
            size_t n = rng() % 8;
            for (size_t i = 0; i < n; i++)
                src[i] = x + (int)i;
            EXPECT_EQ_INT(qds_deque_insert_range(&d, idx, src, n), 0);
            model_insert(m, idx, src, n);
            break;
        }
        case 6:
            if (m->len) {
                size_t idx = rng() % m->len;
                EXPECT_EQ_INT(qds_deque_del(&d, idx, &out), 0);
                EXPECT_EQ_INT(out, model_del(m, idx));
            }
            break;
        case 7:
            if (rng() % 16 == 0)
                qds_deque_shrink_to_fit(&d);
            break;
        case 8:
        case 9: {
            size_t n = rng() % 8;
            for (size_t i = 0; i < n; i++)
                src[i] = x + (int)i;
            if (rng() % 2) {
                EXPECT_EQ_INT(qds_deque_push_back_range(&d, src, n), 0);
                model_insert(m, m->len, src, n);
            } else {
                EXPECT_EQ_INT(qds_deque_push_front_range(&d, src, n), 0);
                model_insert(m, 0, src, n);
            }
            break;
        }
        }
        if (!deque_eq(&d, m->a, m->len) ||
            !is_pow2_or_zero(qds_deque_cap(&d)) ||
            qds_deque_cap(&d) < m->len) {
            EXPECT_TRUE(false);
            break;
        }
    }

    qds_deque_sort(&d, cmp_int);
    qsort(m->a, m->len, sizeof(int), cmp_int);
    EXPECT_TRUE(deque_eq(&d, m->a, m->len));

    qds_deque_free(&d);
    EXPECT_EQ_UINT(ca.live, 0);
    free(m);
}

UTEST_SUITE(deque)
{
    UTEST_RUNCASE(qds_deque_init);
    UTEST_RUNCASE(qds_deque_free);
    UTEST_RUNCASE(qds_deque_reserve);
    UTEST_RUNCASE(qds_deque_shrink_to_fit);
    UTEST_RUNCASE(qds_deque_clear);
    UTEST_RUNCASE(qds_deque_push_back);
    UTEST_RUNCASE(qds_deque_push_front);
    UTEST_RUNCASE(qds_deque_push_back_range);
    UTEST_RUNCASE(qds_deque_push_front_range);
    UTEST_RUNCASE(qds_deque_pop_back);
    UTEST_RUNCASE(qds_deque_pop_front);
    UTEST_RUNCASE(qds_deque_insert);
    UTEST_RUNCASE(qds_deque_insert_range);
    UTEST_RUNCASE(qds_deque_del);
    UTEST_RUNCASE(qds_deque_sort);
    UTEST_RUNCASE(head_cycling);
    UTEST_RUNCASE(accessors);
    UTEST_RUNCASE(random_ops);
}
