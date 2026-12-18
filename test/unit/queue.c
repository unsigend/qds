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

/* Unit tests for <qds/queue.h>. Spec: docs/api/queue.rst. */

#include <errno.h>
#include <stdbool.h>
#include <stdlib.h>

#include <qds/queue.h>
#include <utest.h>

/* Allocator that counts live blocks and can be told to fail. */
struct counting_alloc {
    struct qds_allocator base;
    size_t live;
    bool fail;
};

static void *ca_alloc(void *ctx, size_t size)
{
    struct counting_alloc *ca = ctx;
    void *p = ca->fail ? NULL : malloc(size);

    if (p)
        ca->live++;
    return p;
}

static void *ca_realloc(void *ctx, void *ptr, size_t size)
{
    struct counting_alloc *ca = ctx;
    void *p = ca->fail ? NULL : realloc(ptr, size);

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
    void *p = ca->fail ? NULL : aligned_alloc(alignment, size);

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

static int front_int(struct qds_queue *q)
{
    return *(int *)qds_queue_front(q);
}

static int back_int(struct qds_queue *q)
{
    return *(int *)qds_queue_back(q);
}

UTEST_CASE(qds_queue_init)
{
    struct qds_queue q;
    struct counting_alloc ca;

    EXPECT_EQ_INT(qds_queue_init(&q, sizeof(int), NULL), 0);
    EXPECT_EQ_UINT(qds_queue_size(&q), 0);
    EXPECT_TRUE(qds_queue_empty(&q));
    EXPECT_EQ_PTR(qds_queue_allocator(&q), &qds_allocator_libc);
    qds_queue_free(&q);

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_queue_init(&q, sizeof(int), &ca.base), 0);
    EXPECT_EQ_PTR(qds_queue_allocator(&q), &ca.base);
    EXPECT_EQ_UINT(ca.live, 0);
    qds_queue_free(&q);

    EXPECT_EQ_INT(qds_queue_init(&q, 0, NULL), -EINVAL);
}

UTEST_CASE(qds_queue_free)
{
    struct qds_queue q;
    struct counting_alloc ca;

    /* NULL: no-op. */
    qds_queue_free(NULL);

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_queue_init(&q, sizeof(int), &ca.base), 0);
    for (int i = 0; i < 100; i++)
        EXPECT_EQ_INT(qds_queue_push(&q, &i), 0);
    qds_queue_free(&q);
    EXPECT_EQ_UINT(ca.live, 0);

    /* Re-initialize and reuse. */
    EXPECT_EQ_INT(qds_queue_init(&q, sizeof(int), &ca.base), 0);
    int x = 5;
    EXPECT_EQ_INT(qds_queue_push(&q, &x), 0);
    EXPECT_EQ_INT(front_int(&q), 5);
    qds_queue_free(&q);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_queue_push)
{
    struct qds_queue q;
    struct counting_alloc ca;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_queue_init(&q, sizeof(int), &ca.base), 0);

    /* Front stays the first pushed; back is the latest. */
    for (int i = 0; i < 100; i++) {
        EXPECT_EQ_INT(qds_queue_push(&q, &i), 0);
        EXPECT_EQ_INT(front_int(&q), 0);
        EXPECT_EQ_INT(back_int(&q), i);
        EXPECT_EQ_UINT(qds_queue_size(&q), (size_t)i + 1);
    }
    EXPECT_FALSE(qds_queue_empty(&q));
    qds_queue_free(&q);

    /* Allocation failure: queue unchanged. */
    EXPECT_EQ_INT(qds_queue_init(&q, sizeof(int), &ca.base), 0);
    ca.fail = true;
    int x = 1;
    EXPECT_EQ_INT(qds_queue_push(&q, &x), -ENOMEM);
    EXPECT_TRUE(qds_queue_empty(&q));
    ca.fail = false;

    /* Allocation failure on a full queue: contents kept. */
    for (int i = 0; i < 8; i++)
        EXPECT_EQ_INT(qds_queue_push(&q, &i), 0);
    while (qds_queue_size(&q) < 16) /* fill to capacity */
        EXPECT_EQ_INT(qds_queue_push(&q, &x), 0);
    ca.fail = true;
    EXPECT_EQ_INT(qds_queue_push(&q, &x), -ENOMEM);
    ca.fail = false;
    EXPECT_EQ_UINT(qds_queue_size(&q), 16);
    EXPECT_EQ_INT(front_int(&q), 0);
    EXPECT_EQ_INT(back_int(&q), 1);

    qds_queue_free(&q);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_queue_push_range)
{
    struct qds_queue q;
    struct counting_alloc ca;
    int src[] = {10, 20, 30, 40};
    int out;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_queue_init(&q, sizeof(int), &ca.base), 0);

    /* n == 0: no-op, data may be NULL. */
    EXPECT_EQ_INT(qds_queue_push_range(&q, NULL, 0), 0);
    EXPECT_TRUE(qds_queue_empty(&q));
    EXPECT_EQ_UINT(ca.live, 0);

    /* data[0] is popped first; appended after existing elements. */
    int x = 7;
    EXPECT_EQ_INT(qds_queue_push(&q, &x), 0);
    EXPECT_EQ_INT(qds_queue_push_range(&q, src, 4), 0);
    EXPECT_EQ_UINT(qds_queue_size(&q), 5);
    EXPECT_EQ_INT(front_int(&q), 7);
    EXPECT_EQ_INT(back_int(&q), 40);
    EXPECT_EQ_INT(qds_queue_pop(&q, &out), 0);
    EXPECT_EQ_INT(out, 7);
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ_INT(qds_queue_pop(&q, &out), 0);
        EXPECT_EQ_INT(out, src[i]);
    }
    EXPECT_TRUE(qds_queue_empty(&q));

    /* Allocation failure: queue unchanged. */
    EXPECT_EQ_INT(qds_queue_push(&q, &x), 0);
    int big[256] = {0};
    ca.fail = true;
    EXPECT_EQ_INT(qds_queue_push_range(&q, big, 256), -ENOMEM);
    ca.fail = false;
    EXPECT_EQ_UINT(qds_queue_size(&q), 1);
    EXPECT_EQ_INT(front_int(&q), 7);
    EXPECT_EQ_INT(back_int(&q), 7);

    qds_queue_free(&q);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_queue_pop)
{
    struct qds_queue q;
    int out = -1;

    EXPECT_EQ_INT(qds_queue_init(&q, sizeof(int), NULL), 0);

    /* Empty: -ENOENT, store untouched. */
    EXPECT_EQ_INT(qds_queue_pop(&q, &out), -ENOENT);
    EXPECT_EQ_INT(out, -1);
    EXPECT_EQ_INT(qds_queue_pop(&q, NULL), -ENOENT);

    /* FIFO order. */
    for (int i = 0; i < 10; i++)
        EXPECT_EQ_INT(qds_queue_push(&q, &i), 0);
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ_INT(qds_queue_pop(&q, &out), 0);
        EXPECT_EQ_INT(out, i);
    }
    EXPECT_TRUE(qds_queue_empty(&q));
    EXPECT_EQ_INT(qds_queue_pop(&q, &out), -ENOENT);

    /* NULL store discards. */
    int x = 3;
    EXPECT_EQ_INT(qds_queue_push(&q, &x), 0);
    EXPECT_EQ_INT(qds_queue_pop(&q, NULL), 0);
    EXPECT_TRUE(qds_queue_empty(&q));

    qds_queue_free(&q);
}

UTEST_CASE(qds_queue_clear)
{
    struct qds_queue q;
    struct counting_alloc ca;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_queue_init(&q, sizeof(int), &ca.base), 0);

    /* Clear on empty. */
    qds_queue_clear(&q);
    EXPECT_TRUE(qds_queue_empty(&q));

    for (int i = 0; i < 20; i++)
        EXPECT_EQ_INT(qds_queue_push(&q, &i), 0);
    qds_queue_clear(&q);
    EXPECT_TRUE(qds_queue_empty(&q));
    EXPECT_EQ_UINT(qds_queue_size(&q), 0);

    /* Capacity kept: refilling needs no allocation. */
    ca.fail = true;
    for (int i = 0; i < 20; i++)
        EXPECT_EQ_INT(qds_queue_push(&q, &i), 0);
    ca.fail = false;
    EXPECT_EQ_INT(front_int(&q), 0);
    EXPECT_EQ_INT(back_int(&q), 19);

    qds_queue_free(&q);
    EXPECT_EQ_UINT(ca.live, 0);
}

/* Steady-state FIFO traffic: the ring wraps many times without growing. */
UTEST_CASE(fifo_cycling)
{
    struct qds_queue q;
    struct counting_alloc ca;
    int next_in = 0, next_out = 0, out;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_queue_init(&q, sizeof(int), &ca.base), 0);
    for (; next_in < 10; next_in++)
        EXPECT_EQ_INT(qds_queue_push(&q, &next_in), 0);

    /* Size stays 10, so capacity 16 suffices: no allocation allowed. */
    ca.fail = true;
    for (int i = 0; i < 1000; i++) {
        EXPECT_EQ_INT(qds_queue_push(&q, &next_in), 0);
        next_in++;
        EXPECT_EQ_INT(qds_queue_pop(&q, &out), 0);
        if (out != next_out++) {
            EXPECT_EQ_INT(out, next_out - 1);
            break;
        }
    }
    ca.fail = false;
    EXPECT_EQ_UINT(qds_queue_size(&q), 10);
    EXPECT_EQ_INT(front_int(&q), next_out);
    EXPECT_EQ_INT(back_int(&q), next_in - 1);

    /* Drain in order. */
    while (!qds_queue_empty(&q)) {
        EXPECT_EQ_INT(qds_queue_pop(&q, &out), 0);
        EXPECT_EQ_INT(out, next_out++);
    }
    EXPECT_EQ_INT(next_out, next_in);

    qds_queue_free(&q);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_SUITE(queue)
{
    UTEST_RUNCASE(qds_queue_init);
    UTEST_RUNCASE(qds_queue_free);
    UTEST_RUNCASE(qds_queue_push);
    UTEST_RUNCASE(qds_queue_push_range);
    UTEST_RUNCASE(qds_queue_pop);
    UTEST_RUNCASE(qds_queue_clear);
    UTEST_RUNCASE(fifo_cycling);
}
