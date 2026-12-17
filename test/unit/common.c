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

/* Unit tests for <qds/common.h>. Spec: docs/api/common.rst. */

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <qds/common.h>
#include <utest.h>

/* Fill p[0..n) with seed, seed + 1, ... (mod 256). */
static void fill(unsigned char *p, size_t n, unsigned seed)
{
    for (size_t i = 0; i < n; i++)
        p[i] = (unsigned char)(seed + i);
}

static bool is_fill(const unsigned char *p, size_t n, unsigned seed)
{
    for (size_t i = 0; i < n; i++)
        if (p[i] != (unsigned char)(seed + i))
            return false;
    return true;
}

struct point {
    int x;
    double y;
    char tag;
};

UTEST_CASE(qds_allocator_libc)
{
    const struct qds_allocator *a = &qds_allocator_libc;

    EXPECT_NOTNULL(a->alloc);
    EXPECT_NOTNULL(a->realloc);
    EXPECT_NOTNULL(a->free);
    EXPECT_NOTNULL(a->aligned_alloc);

    unsigned char *p = a->alloc(a->ctx, 16);
    EXPECT_NOTNULL(p);
    if (!p)
        return;
    fill(p, 16, 1);
    p = a->realloc(a->ctx, p, 64);
    EXPECT_NOTNULL(p);
    if (!p)
        return;
    EXPECT_TRUE(is_fill(p, 16, 1));
    a->free(a->ctx, p);
    a->free(a->ctx, NULL);

    void *q = a->aligned_alloc(a->ctx, 64, 128);
    EXPECT_NOTNULL(q);
    EXPECT_EQ_UINT((size_t)((uintptr_t)q % 64), 0);
    a->free(a->ctx, q);
}

UTEST_CASE(qds_swap)
{
    int a = 1, b = 2;
    struct point p = {.x = 1, .y = 1.5, .tag = 'p'};
    struct point q = {.x = -2, .y = -2.5, .tag = 'q'};

    /* Scalars. */
    qds_swap(&a, &b, sizeof(int));
    EXPECT_EQ_INT(a, 2);
    EXPECT_EQ_INT(b, 1);

    /* Structs. */
    qds_swap(&p, &q, sizeof(struct point));
    EXPECT_EQ_INT(p.x, -2);
    EXPECT_EQ_DOUBLE(p.y, -2.5);
    EXPECT_EQ_CHAR(p.tag, 'q');
    EXPECT_EQ_INT(q.x, 1);
    EXPECT_EQ_DOUBLE(q.y, 1.5);
    EXPECT_EQ_CHAR(q.tag, 'p');

    /* Same object: unchanged. */
    qds_swap(&a, &a, sizeof(int));
    EXPECT_EQ_INT(a, 2);

    /* Zero size: nothing touched. */
    qds_swap(&a, &b, 0);
    EXPECT_EQ_INT(a, 2);
    EXPECT_EQ_INT(b, 1);

    /* Every size from 1 to 67, at unaligned offsets, no bytes outside. */
    unsigned char buf_l[80], buf_r[80];
    for (size_t sz = 1; sz <= 67; sz++) {
        for (size_t off = 0; off < 4; off++) {
            memset(buf_l, 0xAA, sizeof(buf_l));
            memset(buf_r, 0xBB, sizeof(buf_r));
            fill(buf_l + off + 1, sz, 10);
            fill(buf_r + 3, sz, 200);
            qds_swap(buf_l + off + 1, buf_r + 3, sz);
            EXPECT_TRUE(is_fill(buf_l + off + 1, sz, 200));
            EXPECT_TRUE(is_fill(buf_r + 3, sz, 10));
            /* Guard bytes untouched. */
            EXPECT_EQ_UCHAR(buf_l[off], 0xAA);
            EXPECT_EQ_UCHAR(buf_l[off + 1 + sz], 0xAA);
            EXPECT_EQ_UCHAR(buf_r[2], 0xBB);
            EXPECT_EQ_UCHAR(buf_r[3 + sz], 0xBB);
        }
    }

    /* Swapping twice restores. */
    fill(buf_l, 40, 0);
    fill(buf_r, 40, 100);
    qds_swap(buf_l, buf_r, 40);
    qds_swap(buf_l, buf_r, 40);
    EXPECT_TRUE(is_fill(buf_l, 40, 0));
    EXPECT_TRUE(is_fill(buf_r, 40, 100));

    /* Adjacent, non-overlapping regions of one buffer. */
    fill(buf_l, 20, 0);
    qds_swap(buf_l, buf_l + 10, 10);
    EXPECT_TRUE(is_fill(buf_l, 10, 10));
    EXPECT_TRUE(is_fill(buf_l + 10, 10, 0));
}

UTEST_CASE(qds_reverse)
{
    int a[9];

    /* Empty and single element: no-op; NULL allowed when len <= 1. */
    qds_reverse(NULL, 0, sizeof(int));
    a[0] = 7;
    qds_reverse(a, 1, sizeof(int));
    EXPECT_EQ_INT(a[0], 7);

    /* Zero element size: no-op. */
    for (int i = 0; i < 9; i++)
        a[i] = i;
    qds_reverse(a, 9, 0);
    for (int i = 0; i < 9; i++)
        EXPECT_EQ_INT(a[i], i);

    /* Even and odd lengths. */
    for (size_t n = 2; n <= 9; n++) {
        for (int i = 0; i < 9; i++)
            a[i] = i;
        qds_reverse(a, n, sizeof(int));
        for (size_t i = 0; i < n; i++)
            EXPECT_EQ_INT(a[i], (int)(n - 1 - i));
        /* Elements past len untouched. */
        for (size_t i = n; i < 9; i++)
            EXPECT_EQ_INT(a[i], (int)i);
    }

    /* Reversing twice restores. */
    for (int i = 0; i < 9; i++)
        a[i] = i * 3;
    qds_reverse(a, 9, sizeof(int));
    qds_reverse(a, 9, sizeof(int));
    for (int i = 0; i < 9; i++)
        EXPECT_EQ_INT(a[i], i * 3);

    /* Struct elements. */
    struct point pts[5];
    for (int i = 0; i < 5; i++)
        pts[i] = (struct point){.x = i, .y = i + 0.5, .tag = (char)('a' + i)};
    qds_reverse(pts, 5, sizeof(struct point));
    for (int i = 0; i < 5; i++) {
        EXPECT_EQ_INT(pts[i].x, 4 - i);
        EXPECT_EQ_DOUBLE(pts[i].y, 4 - i + 0.5);
        EXPECT_EQ_CHAR(pts[i].tag, (char)('a' + 4 - i));
    }

    /* Odd element size (3 bytes), byte-exact. */
    unsigned char b[3 * 7 + 1];
    b[21] = 0xCC;
    for (size_t i = 0; i < 7; i++)
        fill(b + 3 * i, 3, (unsigned)(10 * i));
    qds_reverse(b, 7, 3);
    for (size_t i = 0; i < 7; i++)
        EXPECT_TRUE(is_fill(b + 3 * i, 3, (unsigned)(10 * (6 - i))));
    EXPECT_EQ_UCHAR(b[21], 0xCC);

    /* Large element size (crosses word boundaries). */
    unsigned char big[4][37];
    for (size_t i = 0; i < 4; i++)
        fill(big[i], 37, (unsigned)(50 * i));
    qds_reverse(big, 4, 37);
    for (size_t i = 0; i < 4; i++)
        EXPECT_TRUE(is_fill(big[i], 37, (unsigned)(50 * (3 - i))));
}

UTEST_SUITE(common)
{
    UTEST_RUNCASE(qds_allocator_libc);
    UTEST_RUNCASE(qds_swap);
    UTEST_RUNCASE(qds_reverse);
}
