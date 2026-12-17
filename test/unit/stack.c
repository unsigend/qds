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

/* Unit tests for <qds/stack.h>. Spec: docs/api/stack.rst. */

#include <errno.h>
#include <stdbool.h>
#include <stdlib.h>

#include <qds/stack.h>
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

static int top_int(struct qds_stack *s)
{
    return *(int *)qds_stack_top(s);
}

UTEST_CASE(qds_stack_init)
{
    struct qds_stack s;
    struct counting_alloc ca;

    EXPECT_EQ_INT(qds_stack_init(&s, sizeof(int), NULL), 0);
    EXPECT_EQ_UINT(qds_stack_size(&s), 0);
    EXPECT_TRUE(qds_stack_empty(&s));
    EXPECT_EQ_PTR(qds_stack_allocator(&s), &qds_allocator_libc);
    qds_stack_free(&s);

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_stack_init(&s, sizeof(int), &ca.base), 0);
    EXPECT_EQ_PTR(qds_stack_allocator(&s), &ca.base);
    EXPECT_EQ_UINT(ca.live, 0);
    qds_stack_free(&s);

    EXPECT_EQ_INT(qds_stack_init(&s, 0, NULL), -EINVAL);
}

UTEST_CASE(qds_stack_free)
{
    struct qds_stack s;
    struct counting_alloc ca;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_stack_init(&s, sizeof(int), &ca.base), 0);
    for (int i = 0; i < 100; i++)
        EXPECT_EQ_INT(qds_stack_push(&s, &i), 0);
    qds_stack_free(&s);
    EXPECT_EQ_UINT(ca.live, 0);

    /* Re-initialize and reuse. */
    EXPECT_EQ_INT(qds_stack_init(&s, sizeof(int), &ca.base), 0);
    int x = 5;
    EXPECT_EQ_INT(qds_stack_push(&s, &x), 0);
    EXPECT_EQ_INT(top_int(&s), 5);
    qds_stack_free(&s);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_stack_push)
{
    struct qds_stack s;
    struct counting_alloc ca;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_stack_init(&s, sizeof(int), &ca.base), 0);
    for (int i = 0; i < 100; i++) {
        EXPECT_EQ_INT(qds_stack_push(&s, &i), 0);
        EXPECT_EQ_INT(top_int(&s), i);
        EXPECT_EQ_UINT(qds_stack_size(&s), (size_t)i + 1);
    }
    EXPECT_FALSE(qds_stack_empty(&s));

    /* Source inside the stack. */
    EXPECT_EQ_INT(qds_stack_push(&s, qds_stack_top(&s)), 0);
    EXPECT_EQ_INT(top_int(&s), 99);
    EXPECT_EQ_UINT(qds_stack_size(&s), 101);

    qds_stack_free(&s);
    EXPECT_EQ_UINT(ca.live, 0);

    /* Allocation failure: stack unchanged. */
    EXPECT_EQ_INT(qds_stack_init(&s, sizeof(int), &ca.base), 0);
    ca.fail = true;
    int x = 1;
    EXPECT_EQ_INT(qds_stack_push(&s, &x), -ENOMEM);
    EXPECT_TRUE(qds_stack_empty(&s));
    ca.fail = false;
    qds_stack_free(&s);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_stack_push_range)
{
    struct qds_stack s;
    struct counting_alloc ca;
    int src[] = {10, 20, 30, 40};
    int out;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_stack_init(&s, sizeof(int), &ca.base), 0);

    /* n == 0: no-op, data may be NULL. */
    EXPECT_EQ_INT(qds_stack_push_range(&s, NULL, 0), 0);
    EXPECT_TRUE(qds_stack_empty(&s));

    /* Last element ends on top; pops in reverse order. */
    EXPECT_EQ_INT(qds_stack_push_range(&s, src, 4), 0);
    EXPECT_EQ_UINT(qds_stack_size(&s), 4);
    EXPECT_EQ_INT(top_int(&s), 40);
    for (int i = 3; i >= 0; i--) {
        EXPECT_EQ_INT(qds_stack_pop(&s, &out), 0);
        EXPECT_EQ_INT(out, src[i]);
    }

    /* Allocation failure: stack unchanged. */
    int x = 7;
    EXPECT_EQ_INT(qds_stack_push(&s, &x), 0);
    size_t size = qds_stack_size(&s);
    int big[256] = {0};
    ca.fail = true;
    EXPECT_EQ_INT(qds_stack_push_range(&s, big, 256), -ENOMEM);
    ca.fail = false;
    EXPECT_EQ_UINT(qds_stack_size(&s), size);
    EXPECT_EQ_INT(top_int(&s), 7);

    qds_stack_free(&s);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_stack_pop)
{
    struct qds_stack s;
    int out = -1;

    EXPECT_EQ_INT(qds_stack_init(&s, sizeof(int), NULL), 0);

    /* Empty: -ENOENT, store untouched. */
    EXPECT_EQ_INT(qds_stack_pop(&s, &out), -ENOENT);
    EXPECT_EQ_INT(out, -1);
    EXPECT_EQ_INT(qds_stack_pop(&s, NULL), -ENOENT);

    /* LIFO order. */
    for (int i = 0; i < 10; i++)
        EXPECT_EQ_INT(qds_stack_push(&s, &i), 0);
    for (int i = 9; i >= 0; i--) {
        EXPECT_EQ_INT(qds_stack_pop(&s, &out), 0);
        EXPECT_EQ_INT(out, i);
    }
    EXPECT_TRUE(qds_stack_empty(&s));

    /* NULL store discards. */
    int x = 3;
    EXPECT_EQ_INT(qds_stack_push(&s, &x), 0);
    EXPECT_EQ_INT(qds_stack_pop(&s, NULL), 0);
    EXPECT_TRUE(qds_stack_empty(&s));

    qds_stack_free(&s);
}

UTEST_CASE(qds_stack_clear)
{
    struct qds_stack s;
    struct counting_alloc ca;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_stack_init(&s, sizeof(int), &ca.base), 0);

    /* Clear on empty. */
    qds_stack_clear(&s);
    EXPECT_TRUE(qds_stack_empty(&s));

    for (int i = 0; i < 20; i++)
        EXPECT_EQ_INT(qds_stack_push(&s, &i), 0);
    qds_stack_clear(&s);
    EXPECT_TRUE(qds_stack_empty(&s));
    EXPECT_EQ_UINT(qds_stack_size(&s), 0);

    /* Capacity kept: refilling needs no allocation. */
    ca.fail = true;
    for (int i = 0; i < 20; i++)
        EXPECT_EQ_INT(qds_stack_push(&s, &i), 0);
    ca.fail = false;
    EXPECT_EQ_INT(top_int(&s), 19);

    qds_stack_free(&s);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_SUITE(stack)
{
    UTEST_RUNCASE(qds_stack_init);
    UTEST_RUNCASE(qds_stack_free);
    UTEST_RUNCASE(qds_stack_push);
    UTEST_RUNCASE(qds_stack_push_range);
    UTEST_RUNCASE(qds_stack_pop);
    UTEST_RUNCASE(qds_stack_clear);
}
