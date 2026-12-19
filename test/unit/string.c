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

/* Unit tests for <qds/string.h>. Spec: docs/api/string.rst. */

#include <errno.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <qds/string.h>
#include <utest.h>

#define MIB ((size_t)1024 * 1024)

/* Allocator: counts calls and live blocks, and can be told to fail. */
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

/* Expected capacity after an operation that needs length l. */
static size_t grown(size_t cap, size_t l)
{
    if (l <= cap)
        return cap;
    return l < MIB ? 2 * l : l + MIB;
}

/* True if s holds exactly bytes expect[0..n), terminated, consistent header. */
static bool str_eq(const qds_str s, const void *expect, size_t n)
{
    if (qds_str_len(s) != n || qds_str_cap(s) < n)
        return false;
    if (qds_str_avail(s) != qds_str_cap(s) - n)
        return false;
    if ((qds_str_empty(s) != 0) != (n == 0))
        return false;
    if (qds_str_hdr(s)->len != n || qds_str_hdr(s)->buf != s)
        return false;
    return memcmp(s, expect, n) == 0 && s[n] == '\0';
}

#define STR_EQ(s, lit) str_eq((s), (lit), sizeof(lit) - 1)

static int sign(int x)
{
    return (x > 0) - (x < 0);
}

UTEST_CASE(qds_str_init)
{
    struct counting_alloc ca;
    qds_str s = NULL;
    qds_str sentinel = (char *)&ca;

    EXPECT_EQ_INT(qds_str_init(&s, "hello", NULL), 0);
    EXPECT_NOTNULL(s);
    if (!s)
        return;
    EXPECT_TRUE(STR_EQ(s, "hello"));
    EXPECT_EQ_STR(s, "hello");
    EXPECT_EQ_PTR(qds_str_allocator(s), &qds_allocator_libc);
    qds_str_free(s);

    EXPECT_EQ_INT(qds_str_init(&s, NULL, NULL), 0);
    EXPECT_TRUE(STR_EQ(s, ""));
    qds_str_free(s);

    EXPECT_EQ_INT(qds_str_init(&s, "", NULL), 0);
    EXPECT_TRUE(STR_EQ(s, ""));
    EXPECT_TRUE(qds_str_empty(s));
    qds_str_free(s);

    /* Custom allocator: one block per string. */
    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_str_init(&s, "abc", &ca.base), 0);
    EXPECT_TRUE(STR_EQ(s, "abc"));
    EXPECT_EQ_PTR(qds_str_allocator(s), &ca.base);
    EXPECT_EQ_UINT(ca.live, 1);
    qds_str_free(s);
    EXPECT_EQ_UINT(ca.live, 0);

    /* Failure leaves *s untouched. */
    ca.fail = true;
    s = sentinel;
    EXPECT_EQ_INT(qds_str_init(&s, "abc", &ca.base), -ENOMEM);
    EXPECT_EQ_PTR(s, sentinel);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_str_initlen)
{
    struct counting_alloc ca;
    qds_str s = NULL;
    qds_str sentinel = (char *)&ca;
    static const char bin[] = {'a', '\0', 'b', '\0', 'c'};

    EXPECT_EQ_INT(qds_str_initlen(&s, bin, sizeof(bin), NULL), 0);
    EXPECT_NOTNULL(s);
    if (!s)
        return;
    EXPECT_TRUE(str_eq(s, bin, sizeof(bin)));
    EXPECT_EQ_UINT(strlen(s), 1);
    qds_str_free(s);

    /* Prefix of a longer buffer. */
    EXPECT_EQ_INT(qds_str_initlen(&s, "hello world", 5, NULL), 0);
    EXPECT_TRUE(STR_EQ(s, "hello"));
    qds_str_free(s);

    EXPECT_EQ_INT(qds_str_initlen(&s, "xyz", 0, NULL), 0);
    EXPECT_TRUE(STR_EQ(s, ""));
    qds_str_free(s);

    /* NULL init: empty, capacity reserved. */
    EXPECT_EQ_INT(qds_str_initlen(&s, NULL, 100, NULL), 0);
    EXPECT_TRUE(STR_EQ(s, ""));
    EXPECT_GE_UINT(qds_str_cap(s), 100);
    qds_str_free(s);

    EXPECT_EQ_INT(qds_str_initlen(&s, NULL, 0, NULL), 0);
    EXPECT_TRUE(STR_EQ(s, ""));
    qds_str_free(s);

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_str_initlen(&s, NULL, 64, &ca.base), 0);
    EXPECT_EQ_UINT(ca.live, 1);
    /* Reserved capacity is usable without allocating. */
    ca.fail = true;
    EXPECT_EQ_INT(qds_str_catlen(&s, "0123456789012345678901234567890123456789"
                                     "012345678901234567890123",
                                 64),
                  0);
    EXPECT_EQ_UINT(qds_str_len(s), 64);
    ca.fail = false;
    qds_str_free(s);
    EXPECT_EQ_UINT(ca.live, 0);

    ca.fail = true;
    s = sentinel;
    EXPECT_EQ_INT(qds_str_initlen(&s, bin, sizeof(bin), &ca.base), -ENOMEM);
    EXPECT_EQ_PTR(s, sentinel);
    EXPECT_EQ_INT(qds_str_initlen(&s, NULL, 10, &ca.base), -ENOMEM);
    EXPECT_EQ_PTR(s, sentinel);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_str_dup)
{
    struct counting_alloc ca;
    qds_str s = NULL, d = NULL;
    qds_str sentinel = (char *)&ca;
    static const char bin[] = {'x', '\0', 'y'};

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_str_initlen(&s, bin, sizeof(bin), &ca.base), 0);
    if (!s)
        return;
    EXPECT_EQ_INT(qds_str_dup(&d, s), 0);
    EXPECT_NOTNULL(d);
    if (!d)
        return;
    EXPECT_NE_PTR(d, s);
    EXPECT_TRUE(str_eq(d, bin, sizeof(bin)));
    EXPECT_EQ_PTR(qds_str_allocator(d), &ca.base);
    EXPECT_EQ_UINT(ca.live, 2);

    /* Independent copies. */
    d[0] = 'z';
    EXPECT_TRUE(str_eq(s, bin, sizeof(bin)));
    qds_str_free(d);

    /* Empty source. */
    qds_str_clear(s);
    EXPECT_EQ_INT(qds_str_dup(&d, s), 0);
    EXPECT_TRUE(STR_EQ(d, ""));
    qds_str_free(d);

    ca.fail = true;
    d = sentinel;
    EXPECT_EQ_INT(qds_str_dup(&d, s), -ENOMEM);
    EXPECT_EQ_PTR(d, sentinel);
    EXPECT_TRUE(STR_EQ(s, ""));
    ca.fail = false;

    qds_str_free(s);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_str_free)
{
    struct counting_alloc ca;
    qds_str s = NULL;

    qds_str_free(NULL);

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_str_init(&s, "abc", &ca.base), 0);
    EXPECT_EQ_INT(qds_str_reserve(&s, 4096), 0);
    EXPECT_EQ_UINT(ca.live, 1);
    qds_str_free(s);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(accessors)
{
    qds_str s = NULL;

    EXPECT_EQ_INT(qds_str_init(&s, "abcd", NULL), 0);
    if (!s)
        return;
    EXPECT_EQ_UINT(qds_str_len(s), 4);
    EXPECT_EQ_UINT(qds_str_hdr(s)->len, 4);
    EXPECT_EQ_PTR(qds_str_hdr(s)->buf, s);
    EXPECT_EQ_UINT(qds_str_avail(s), qds_str_cap(s) - 4);
    EXPECT_FALSE(qds_str_empty(s));
    EXPECT_EQ_PTR(qds_str_allocator(s), &qds_allocator_libc);

    /* Works on a const handle. */
    const qds_str cs = s;
    EXPECT_EQ_UINT(qds_str_len(cs), 4);
    EXPECT_GE_UINT(qds_str_cap(cs), 4);

    /* Every byte up to cap is writable, plus the terminator. */
    EXPECT_EQ_INT(qds_str_reserve(&s, 32), 0);
    memset(s, 'q', qds_str_cap(s));
    s[qds_str_cap(s)] = '\0';
    qds_str_update_len(s);
    EXPECT_EQ_UINT(qds_str_len(s), qds_str_cap(s));
    EXPECT_EQ_UINT(qds_str_avail(s), 0);
    qds_str_free(s);
}

UTEST_CASE(qds_str_reserve)
{
    struct counting_alloc ca;
    qds_str s = NULL, old;
    size_t cap, calls;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_str_init(&s, "hello", &ca.base), 0);
    if (!s)
        return;

    EXPECT_EQ_INT(qds_str_reserve(&s, 100), 0);
    EXPECT_GE_UINT(qds_str_cap(s), 100);
    EXPECT_TRUE(STR_EQ(s, "hello"));
    EXPECT_EQ_UINT(ca.live, 1);

    /* Not above the current capacity: no allocation, no shrink. */
    cap = qds_str_cap(s);
    old = s;
    calls = ca.calls;
    ca.fail = true;
    EXPECT_EQ_INT(qds_str_reserve(&s, 10), 0);
    EXPECT_EQ_INT(qds_str_reserve(&s, cap), 0);
    EXPECT_EQ_INT(qds_str_reserve(&s, 0), 0);
    EXPECT_EQ_PTR(s, old);
    EXPECT_EQ_UINT(qds_str_cap(s), cap);
    EXPECT_EQ_UINT(ca.calls, calls);

    /* Failure: unchanged. */
    EXPECT_EQ_INT(qds_str_reserve(&s, cap + 1000), -ENOMEM);
    EXPECT_EQ_PTR(s, old);
    EXPECT_EQ_UINT(qds_str_cap(s), cap);
    EXPECT_TRUE(STR_EQ(s, "hello"));
    ca.fail = false;

    /* Large reserve keeps contents. */
    EXPECT_EQ_INT(qds_str_reserve(&s, 2 * MIB), 0);
    EXPECT_GE_UINT(qds_str_cap(s), 2 * MIB);
    EXPECT_TRUE(STR_EQ(s, "hello"));

    qds_str_free(s);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_str_shrink_to_fit)
{
    struct counting_alloc ca;
    qds_str s = NULL, old;
    size_t cap;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_str_init(&s, "abc", &ca.base), 0);
    if (!s)
        return;
    EXPECT_EQ_INT(qds_str_reserve(&s, 1000), 0);

    /* Failure: unchanged. */
    cap = qds_str_cap(s);
    old = s;
    ca.fail = true;
    qds_str_shrink_to_fit(&s);
    EXPECT_EQ_PTR(s, old);
    EXPECT_EQ_UINT(qds_str_cap(s), cap);
    EXPECT_TRUE(STR_EQ(s, "abc"));
    ca.fail = false;

    /* Non-binding: only contents and cap >= len are guaranteed. */
    qds_str_shrink_to_fit(&s);
    EXPECT_TRUE(STR_EQ(s, "abc"));
    EXPECT_LE_UINT(qds_str_cap(s), cap);
    EXPECT_EQ_UINT(ca.live, 1);

    /* Still usable afterwards. */
    EXPECT_EQ_INT(qds_str_cat(&s, "def"), 0);
    EXPECT_TRUE(STR_EQ(s, "abcdef"));

    qds_str_clear(s);
    qds_str_shrink_to_fit(&s);
    EXPECT_TRUE(STR_EQ(s, ""));

    qds_str_free(s);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_str_clear)
{
    qds_str s = NULL;
    size_t cap;

    EXPECT_EQ_INT(qds_str_init(&s, "some text", NULL), 0);
    if (!s)
        return;
    cap = qds_str_cap(s);
    qds_str_clear(s);
    EXPECT_TRUE(STR_EQ(s, ""));
    EXPECT_EQ_UINT(qds_str_cap(s), cap);
    EXPECT_EQ_STR(s, "");

    qds_str_clear(s);
    EXPECT_TRUE(STR_EQ(s, ""));

    EXPECT_EQ_INT(qds_str_cat(&s, "new"), 0);
    EXPECT_TRUE(STR_EQ(s, "new"));
    qds_str_free(s);
}

UTEST_CASE(qds_str_set_len)
{
    qds_str s = NULL;
    size_t cap;

    EXPECT_EQ_INT(qds_str_init(&s, NULL, NULL), 0);
    if (!s)
        return;
    EXPECT_EQ_INT(qds_str_reserve(&s, 16), 0);
    cap = qds_str_cap(s);

    memcpy(s, "abcdef", 6);
    qds_str_set_len(s, 6);
    EXPECT_TRUE(STR_EQ(s, "abcdef"));

    qds_str_set_len(s, 3);
    EXPECT_TRUE(STR_EQ(s, "abc"));

    /* Binary content is kept; the terminator is written. */
    memcpy(s, "x\0y\0z", 5);
    s[5] = 'Q';
    qds_str_set_len(s, 5);
    EXPECT_TRUE(str_eq(s, "x\0y\0z", 5));

    qds_str_set_len(s, cap);
    EXPECT_EQ_UINT(qds_str_len(s), cap);
    EXPECT_EQ_CHAR(s[cap], '\0');
    EXPECT_EQ_UINT(qds_str_avail(s), 0);

    qds_str_set_len(s, 0);
    EXPECT_TRUE(STR_EQ(s, ""));
    EXPECT_EQ_UINT(qds_str_cap(s), cap);
    qds_str_free(s);
}

UTEST_CASE(qds_str_update_len)
{
    qds_str s = NULL;

    EXPECT_EQ_INT(qds_str_init(&s, "hello world", NULL), 0);
    if (!s)
        return;
    s[5] = '\0';
    qds_str_update_len(s);
    EXPECT_TRUE(STR_EQ(s, "hello"));

    EXPECT_EQ_INT(qds_str_reserve(&s, 64), 0);
    snprintf(s, qds_str_cap(s) + 1, "%d-%s", 42, "xy");
    qds_str_update_len(s);
    EXPECT_TRUE(STR_EQ(s, "42-xy"));

    s[0] = '\0';
    qds_str_update_len(s);
    EXPECT_TRUE(STR_EQ(s, ""));
    qds_str_free(s);
}

UTEST_CASE(qds_str_cat)
{
    struct counting_alloc ca;
    qds_str s = NULL, old;
    size_t cap, calls;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_str_init(&s, "foo", &ca.base), 0);
    if (!s)
        return;

    cap = qds_str_cap(s);
    EXPECT_EQ_INT(qds_str_cat(&s, "bar"), 0);
    EXPECT_TRUE(STR_EQ(s, "foobar"));
    EXPECT_EQ_UINT(qds_str_cap(s), grown(cap, 6));

    EXPECT_EQ_INT(qds_str_cat(&s, ""), 0);
    EXPECT_TRUE(STR_EQ(s, "foobar"));

    /* Fits: no allocation. */
    EXPECT_EQ_INT(qds_str_reserve(&s, 64), 0);
    cap = qds_str_cap(s);
    old = s;
    calls = ca.calls;
    ca.fail = true;
    EXPECT_EQ_INT(qds_str_cat(&s, "baz"), 0);
    EXPECT_TRUE(STR_EQ(s, "foobarbaz"));
    EXPECT_EQ_PTR(s, old);
    EXPECT_EQ_UINT(qds_str_cap(s), cap);
    EXPECT_EQ_UINT(ca.calls, calls);

    /* Needs growth and fails: unchanged. */
    {
        char big[256];
        memset(big, 'b', sizeof(big) - 1);
        big[sizeof(big) - 1] = '\0';
        EXPECT_EQ_INT(qds_str_cat(&s, big), -ENOMEM);
        EXPECT_EQ_PTR(s, old);
        EXPECT_EQ_UINT(qds_str_cap(s), cap);
        EXPECT_TRUE(STR_EQ(s, "foobarbaz"));

        ca.fail = false;
        EXPECT_EQ_INT(qds_str_cat(&s, big), 0);
        EXPECT_EQ_UINT(qds_str_len(s), 9 + 255);
        EXPECT_EQ_UINT(qds_str_cap(s), grown(cap, 9 + 255));
        EXPECT_EQ_INT(memcmp(s, "foobarbaz", 9), 0);
        EXPECT_EQ_INT(memcmp(s + 9, big, 255), 0);
        EXPECT_EQ_CHAR(s[9 + 255], '\0');
    }

    qds_str_free(s);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_str_catlen)
{
    struct counting_alloc ca;
    qds_str s = NULL, old;
    size_t cap;
    static const char bin[] = {'\0', '1', '\0', '2'};

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_str_init(&s, "a", &ca.base), 0);
    if (!s)
        return;

    cap = qds_str_cap(s);
    EXPECT_EQ_INT(qds_str_catlen(&s, bin, sizeof(bin)), 0);
    EXPECT_TRUE(str_eq(s, "a\0" "1\0" "2", 5));
    EXPECT_EQ_UINT(qds_str_cap(s), grown(cap, 5));

    EXPECT_EQ_INT(qds_str_catlen(&s, NULL, 0), 0);
    EXPECT_EQ_INT(qds_str_catlen(&s, "zzz", 0), 0);
    EXPECT_TRUE(str_eq(s, "a\0" "1\0" "2", 5));

    /* Failure: unchanged. */
    cap = qds_str_cap(s);
    old = s;
    ca.fail = true;
    {
        static char big[300];
        EXPECT_EQ_INT(qds_str_catlen(&s, big, sizeof(big)), -ENOMEM);
    }
    EXPECT_EQ_PTR(s, old);
    EXPECT_EQ_UINT(qds_str_cap(s), cap);
    EXPECT_TRUE(str_eq(s, "a\0" "1\0" "2", 5));
    ca.fail = false;

    qds_str_free(s);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(growth)
{
    qds_str s = NULL;
    char *buf;
    size_t cap;

    buf = malloc(3 * MIB);
    EXPECT_NOTNULL(buf);
    if (!buf)
        return;
    for (size_t i = 0; i < 3 * MIB; i++)
        buf[i] = (char)('a' + i % 26);

    /* Below 1 MiB: double the needed length. */
    EXPECT_EQ_INT(qds_str_init(&s, NULL, NULL), 0);
    if (!s) {
        free(buf);
        return;
    }
    cap = qds_str_cap(s);
    EXPECT_EQ_INT(qds_str_catlen(&s, buf, 10), 0);
    EXPECT_EQ_UINT(qds_str_cap(s), grown(cap, 10));
    if (cap < 10)
        EXPECT_EQ_UINT(qds_str_cap(s), 20);

    /* Successive appends follow the policy exactly. */
    for (size_t step = 1; step < 5000; step += 37) {
        size_t len = qds_str_len(s);
        cap = qds_str_cap(s);
        EXPECT_EQ_INT(qds_str_catlen(&s, buf + len, step), 0);
        EXPECT_EQ_UINT(qds_str_cap(s), grown(cap, len + step));
    }
    EXPECT_TRUE(str_eq(s, buf, qds_str_len(s)));
    qds_str_free(s);

    /* Just below 1 MiB: doubled. */
    EXPECT_EQ_INT(qds_str_init(&s, NULL, NULL), 0);
    EXPECT_EQ_INT(qds_str_catlen(&s, buf, MIB - 1), 0);
    EXPECT_EQ_UINT(qds_str_cap(s), 2 * (MIB - 1));
    EXPECT_TRUE(str_eq(s, buf, MIB - 1));
    qds_str_free(s);

    /* Exactly 1 MiB: plus 1 MiB. */
    EXPECT_EQ_INT(qds_str_init(&s, NULL, NULL), 0);
    EXPECT_EQ_INT(qds_str_catlen(&s, buf, MIB), 0);
    EXPECT_EQ_UINT(qds_str_cap(s), 2 * MIB);
    EXPECT_TRUE(str_eq(s, buf, MIB));

    /* Above: plus 1 MiB again. */
    EXPECT_EQ_INT(qds_str_catlen(&s, buf + MIB, MIB + 5), 0);
    EXPECT_EQ_UINT(qds_str_cap(s), (2 * MIB + 5) + MIB);
    EXPECT_TRUE(str_eq(s, buf, 2 * MIB + 5));
    qds_str_free(s);

    /* cpy follows the same rule. */
    EXPECT_EQ_INT(qds_str_init(&s, NULL, NULL), 0);
    cap = qds_str_cap(s);
    EXPECT_EQ_INT(qds_str_cpylen(&s, buf, 100), 0);
    EXPECT_EQ_UINT(qds_str_cap(s), grown(cap, 100));
    EXPECT_EQ_INT(qds_str_cpylen(&s, buf, MIB + 1), 0);
    EXPECT_EQ_UINT(qds_str_cap(s), MIB + 1 + MIB);
    EXPECT_TRUE(str_eq(s, buf, MIB + 1));
    qds_str_free(s);

    free(buf);
}

UTEST_CASE(qds_str_catfmt)
{
    struct counting_alloc ca;
    qds_str s = NULL, old;
    size_t cap;
    char expect[512];

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_str_init(&s, "n=", &ca.base), 0);
    if (!s)
        return;

    cap = qds_str_cap(s);
    EXPECT_EQ_INT(qds_str_catfmt(&s, "%d,%s,%c", -42, "xy", 'z'), 0);
    EXPECT_TRUE(STR_EQ(s, "n=-42,xy,z"));
    EXPECT_EQ_UINT(qds_str_cap(s), grown(cap, 10));

    EXPECT_EQ_INT(qds_str_catfmt(&s, "%s", ""), 0);
    EXPECT_TRUE(STR_EQ(s, "n=-42,xy,z"));

    /* Output longer than the free space. */
    qds_str_shrink_to_fit(&s);
    snprintf(expect, sizeof(expect), "n=-42,xy,z%0300d|%zu", 7, (size_t)123);
    EXPECT_EQ_INT(qds_str_catfmt(&s, "%0300d|%zu", 7, (size_t)123), 0);
    EXPECT_TRUE(str_eq(s, expect, strlen(expect)));

    /* Failure when growth is needed: unchanged. */
    qds_str_shrink_to_fit(&s);
    cap = qds_str_cap(s);
    old = s;
    ca.fail = true;
    EXPECT_EQ_INT(qds_str_catfmt(&s, "%0400d", 1), -ENOMEM);
    EXPECT_EQ_PTR(s, old);
    EXPECT_EQ_UINT(qds_str_cap(s), cap);
    EXPECT_TRUE(str_eq(s, expect, strlen(expect)));
    ca.fail = false;

    /* Into an empty string. */
    qds_str_clear(s);
    EXPECT_EQ_INT(qds_str_catfmt(&s, "%s-%u", "abc", 9u), 0);
    EXPECT_TRUE(STR_EQ(s, "abc-9"));

    qds_str_free(s);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_str_cpy)
{
    struct counting_alloc ca;
    qds_str s = NULL, old;
    size_t cap, calls;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_str_init(&s, "a fairly long string", &ca.base), 0);
    if (!s)
        return;

    /* Shorter: capacity kept, no allocation. */
    cap = qds_str_cap(s);
    old = s;
    calls = ca.calls;
    EXPECT_EQ_INT(qds_str_cpy(&s, "short"), 0);
    EXPECT_TRUE(STR_EQ(s, "short"));
    EXPECT_EQ_UINT(qds_str_cap(s), cap);
    EXPECT_EQ_PTR(s, old);
    EXPECT_EQ_UINT(ca.calls, calls);

    EXPECT_EQ_INT(qds_str_cpy(&s, ""), 0);
    EXPECT_TRUE(STR_EQ(s, ""));
    EXPECT_EQ_UINT(qds_str_cap(s), cap);

    /* Longer: grows by the policy. */
    EXPECT_EQ_INT(qds_str_cpy(&s, "this one is longer than the first string"),
                  0);
    EXPECT_TRUE(STR_EQ(s, "this one is longer than the first string"));
    EXPECT_EQ_UINT(qds_str_cap(s), grown(cap, 40));

    /* Failure: unchanged. */
    {
        char big[200];
        memset(big, 'k', sizeof(big) - 1);
        big[sizeof(big) - 1] = '\0';
        cap = qds_str_cap(s);
        old = s;
        ca.fail = true;
        EXPECT_EQ_INT(qds_str_cpy(&s, big), -ENOMEM);
        EXPECT_EQ_PTR(s, old);
        EXPECT_EQ_UINT(qds_str_cap(s), cap);
        EXPECT_TRUE(STR_EQ(s, "this one is longer than the first string"));
        ca.fail = false;
    }

    qds_str_free(s);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_str_cpylen)
{
    struct counting_alloc ca;
    qds_str s = NULL, old;
    size_t cap;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_str_init(&s, "abcdef", &ca.base), 0);
    if (!s)
        return;

    cap = qds_str_cap(s);
    EXPECT_EQ_INT(qds_str_cpylen(&s, "x\0y", 3), 0);
    EXPECT_TRUE(str_eq(s, "x\0y", 3));
    EXPECT_EQ_UINT(qds_str_cap(s), cap);

    EXPECT_EQ_INT(qds_str_cpylen(&s, "hello", 2), 0);
    EXPECT_TRUE(STR_EQ(s, "he"));

    EXPECT_EQ_INT(qds_str_cpylen(&s, NULL, 0), 0);
    EXPECT_TRUE(STR_EQ(s, ""));
    EXPECT_EQ_UINT(qds_str_cap(s), cap);

    old = s;
    ca.fail = true;
    {
        static char big[500];
        EXPECT_EQ_INT(qds_str_cpylen(&s, big, sizeof(big)), -ENOMEM);
    }
    EXPECT_EQ_PTR(s, old);
    EXPECT_EQ_UINT(qds_str_cap(s), cap);
    EXPECT_TRUE(STR_EQ(s, ""));
    ca.fail = false;

    qds_str_free(s);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_str_substr)
{
    qds_str s = NULL;
    size_t cap;

    EXPECT_EQ_INT(qds_str_init(&s, "hello world", NULL), 0);
    if (!s)
        return;
    cap = qds_str_cap(s);

    EXPECT_EQ_INT(qds_str_substr(s, 6, 5), 0);
    EXPECT_TRUE(STR_EQ(s, "world"));
    EXPECT_EQ_UINT(qds_str_cap(s), cap);

    /* n clamped. */
    EXPECT_EQ_INT(qds_str_substr(s, 1, SIZE_MAX), 0);
    EXPECT_TRUE(STR_EQ(s, "orld"));
    EXPECT_EQ_INT(qds_str_substr(s, 2, 100), 0);
    EXPECT_TRUE(STR_EQ(s, "ld"));

    /* Whole string. */
    EXPECT_EQ_INT(qds_str_substr(s, 0, 2), 0);
    EXPECT_TRUE(STR_EQ(s, "ld"));

    /* Out of range: unchanged. */
    EXPECT_EQ_INT(qds_str_substr(s, 3, 1), -ERANGE);
    EXPECT_EQ_INT(qds_str_substr(s, SIZE_MAX, 0), -ERANGE);
    EXPECT_TRUE(STR_EQ(s, "ld"));

    /* n == 0 and pos == len: empty. */
    EXPECT_EQ_INT(qds_str_substr(s, 1, 0), 0);
    EXPECT_TRUE(STR_EQ(s, ""));
    EXPECT_EQ_INT(qds_str_substr(s, 0, 5), 0);
    EXPECT_TRUE(STR_EQ(s, ""));

    EXPECT_EQ_INT(qds_str_cpy(&s, "abc"), 0);
    EXPECT_EQ_INT(qds_str_substr(s, 3, 1), 0);
    EXPECT_TRUE(STR_EQ(s, ""));

    /* Binary content. */
    EXPECT_EQ_INT(qds_str_cpylen(&s, "a\0b\0c\0d", 7), 0);
    EXPECT_EQ_INT(qds_str_substr(s, 1, 4), 0);
    EXPECT_TRUE(str_eq(s, "\0b\0c", 4));
    qds_str_free(s);
}

UTEST_CASE(qds_str_trim)
{
    qds_str s = NULL;
    size_t cap;

    EXPECT_EQ_INT(qds_str_init(&s, "  xxhi there xx  ", NULL), 0);
    if (!s)
        return;
    cap = qds_str_cap(s);

    qds_str_trim(s, " x");
    EXPECT_TRUE(STR_EQ(s, "hi there"));
    EXPECT_EQ_UINT(qds_str_cap(s), cap);

    /* Nothing to trim. */
    qds_str_trim(s, " x");
    EXPECT_TRUE(STR_EQ(s, "hi there"));

    /* Empty set: no-op. */
    qds_str_trim(s, "");
    EXPECT_TRUE(STR_EQ(s, "hi there"));

    /* One side only. */
    EXPECT_EQ_INT(qds_str_cpy(&s, "\t\nleft"), 0);
    qds_str_trim(s, " \t\n");
    EXPECT_TRUE(STR_EQ(s, "left"));
    EXPECT_EQ_INT(qds_str_cpy(&s, "right\r\n"), 0);
    qds_str_trim(s, "\r\n");
    EXPECT_TRUE(STR_EQ(s, "right"));

    /* Everything trimmed. */
    EXPECT_EQ_INT(qds_str_cpy(&s, "aaaa"), 0);
    qds_str_trim(s, "a");
    EXPECT_TRUE(STR_EQ(s, ""));
    qds_str_trim(s, "a");
    EXPECT_TRUE(STR_EQ(s, ""));

    /* Interior '\0' is not in any cset: trimming stops there. */
    EXPECT_EQ_INT(qds_str_cpylen(&s, "  a\0b  ", 7), 0);
    qds_str_trim(s, " ");
    EXPECT_TRUE(str_eq(s, "a\0b", 3));
    qds_str_free(s);
}

UTEST_CASE(qds_str_cmp)
{
    qds_str a = NULL, b = NULL;

    EXPECT_EQ_INT(qds_str_init(&a, "abc", NULL), 0);
    EXPECT_EQ_INT(qds_str_init(&b, "abc", NULL), 0);
    if (!a || !b)
        return;
    EXPECT_EQ_INT(qds_str_cmp(a, b), 0);
    EXPECT_EQ_INT(qds_str_cmp(a, a), 0);

    EXPECT_EQ_INT(qds_str_cpy(&b, "abd"), 0);
    EXPECT_EQ_INT(sign(qds_str_cmp(a, b)), -1);
    EXPECT_EQ_INT(sign(qds_str_cmp(b, a)), 1);

    /* Prefix is smaller. */
    EXPECT_EQ_INT(qds_str_cpy(&b, "ab"), 0);
    EXPECT_EQ_INT(sign(qds_str_cmp(a, b)), 1);
    EXPECT_EQ_INT(sign(qds_str_cmp(b, a)), -1);

    /* Empty strings. */
    EXPECT_EQ_INT(qds_str_cpy(&b, ""), 0);
    EXPECT_EQ_INT(sign(qds_str_cmp(b, a)), -1);
    EXPECT_EQ_INT(qds_str_cpy(&a, ""), 0);
    EXPECT_EQ_INT(qds_str_cmp(a, b), 0);

    /* Bytes are unsigned. */
    EXPECT_EQ_INT(qds_str_cpy(&a, "\x80"), 0);
    EXPECT_EQ_INT(qds_str_cpy(&b, "\x01"), 0);
    EXPECT_EQ_INT(sign(qds_str_cmp(a, b)), 1);

    /* Binary: past an interior '\0'. */
    EXPECT_EQ_INT(qds_str_cpylen(&a, "a\0b", 3), 0);
    EXPECT_EQ_INT(qds_str_cpylen(&b, "a\0c", 3), 0);
    EXPECT_EQ_INT(sign(qds_str_cmp(a, b)), -1);
    EXPECT_EQ_INT(qds_str_cpylen(&b, "a\0", 2), 0);
    EXPECT_EQ_INT(sign(qds_str_cmp(a, b)), 1);
    EXPECT_EQ_INT(qds_str_cpylen(&b, "a", 1), 0);
    EXPECT_EQ_INT(sign(qds_str_cmp(b, a)), -1);

    qds_str_free(a);
    qds_str_free(b);
}

static int catvfmt_wrap(qds_str *s, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));

static int catvfmt_wrap(qds_str *s, const char *fmt, ...)
{
    va_list ap;
    int err;

    va_start(ap, fmt);
    err = qds_str_catvfmt(s, fmt, ap);
    va_end(ap);
    return err;
}

UTEST_CASE(qds_str_catvfmt)
{
    struct counting_alloc ca;
    qds_str s = NULL, old;
    size_t cap;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_str_init(&s, "x", &ca.base), 0);
    if (!s)
        return;

    cap = qds_str_cap(s);
    EXPECT_EQ_INT(catvfmt_wrap(&s, "[%d|%s]", 5, "ab"), 0);
    EXPECT_TRUE(STR_EQ(s, "x[5|ab]"));
    EXPECT_EQ_UINT(qds_str_cap(s), grown(cap, 7));

    cap = qds_str_cap(s);
    old = s;
    ca.fail = true;
    EXPECT_EQ_INT(catvfmt_wrap(&s, "%0200d", 0), -ENOMEM);
    EXPECT_EQ_PTR(s, old);
    EXPECT_EQ_UINT(qds_str_cap(s), cap);
    EXPECT_TRUE(STR_EQ(s, "x[5|ab]"));
    ca.fail = false;

    qds_str_free(s);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_str_insert)
{
    struct counting_alloc ca;
    qds_str s = NULL, old;
    size_t cap;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_str_init(&s, "held", &ca.base), 0);
    if (!s)
        return;

    cap = qds_str_cap(s);
    EXPECT_EQ_INT(qds_str_insert(&s, 2, "llo wor", 7), 0);
    EXPECT_TRUE(STR_EQ(s, "hello world"));
    EXPECT_EQ_UINT(qds_str_cap(s), grown(cap, 11));

    EXPECT_EQ_INT(qds_str_insert(&s, 0, ">", 1), 0);
    EXPECT_TRUE(STR_EQ(s, ">hello world"));
    EXPECT_EQ_INT(qds_str_insert(&s, 12, "<", 1), 0);
    EXPECT_TRUE(STR_EQ(s, ">hello world<"));

    EXPECT_EQ_INT(qds_str_insert(&s, 3, NULL, 0), 0);
    EXPECT_TRUE(STR_EQ(s, ">hello world<"));

    /* Binary. */
    EXPECT_EQ_INT(qds_str_insert(&s, 1, "\0\0", 2), 0);
    EXPECT_TRUE(STR_EQ(s, ">\0\0hello world<"));

    /* Out of range: unchanged. */
    EXPECT_EQ_INT(qds_str_insert(&s, 16, "x", 1), -ERANGE);
    EXPECT_EQ_INT(qds_str_insert(&s, SIZE_MAX, "x", 1), -ERANGE);
    EXPECT_TRUE(STR_EQ(s, ">\0\0hello world<"));

    /* Failure: unchanged. */
    {
        static char big[400];
        cap = qds_str_cap(s);
        old = s;
        ca.fail = true;
        EXPECT_EQ_INT(qds_str_insert(&s, 3, big, sizeof(big)), -ENOMEM);
        EXPECT_EQ_PTR(s, old);
        EXPECT_EQ_UINT(qds_str_cap(s), cap);
        EXPECT_TRUE(STR_EQ(s, ">\0\0hello world<"));
        ca.fail = false;
    }

    /* Into an empty string. */
    qds_str_clear(s);
    EXPECT_EQ_INT(qds_str_insert(&s, 0, "abc", 3), 0);
    EXPECT_TRUE(STR_EQ(s, "abc"));

    qds_str_free(s);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_str_erase)
{
    qds_str s = NULL;
    size_t cap;

    EXPECT_EQ_INT(qds_str_init(&s, "hello cruel world", NULL), 0);
    if (!s)
        return;
    cap = qds_str_cap(s);

    EXPECT_EQ_INT(qds_str_erase(s, 5, 6), 0);
    EXPECT_TRUE(STR_EQ(s, "hello world"));
    EXPECT_EQ_UINT(qds_str_cap(s), cap);

    EXPECT_EQ_INT(qds_str_erase(s, 0, 1), 0);
    EXPECT_TRUE(STR_EQ(s, "ello world"));

    /* n clamped: erase to end. */
    EXPECT_EQ_INT(qds_str_erase(s, 4, SIZE_MAX), 0);
    EXPECT_TRUE(STR_EQ(s, "ello"));

    EXPECT_EQ_INT(qds_str_erase(s, 2, 0), 0);
    EXPECT_EQ_INT(qds_str_erase(s, 4, 3), 0);
    EXPECT_TRUE(STR_EQ(s, "ello"));

    EXPECT_EQ_INT(qds_str_erase(s, 5, 1), -ERANGE);
    EXPECT_TRUE(STR_EQ(s, "ello"));

    EXPECT_EQ_INT(qds_str_cpylen(&s, "a\0b\0c", 5), 0);
    EXPECT_EQ_INT(qds_str_erase(s, 1, 2), 0);
    EXPECT_TRUE(STR_EQ(s, "a\0c"));

    EXPECT_EQ_INT(qds_str_erase(s, 0, 3), 0);
    EXPECT_TRUE(STR_EQ(s, ""));
    EXPECT_EQ_UINT(qds_str_cap(s), cap);
    qds_str_free(s);
}

UTEST_CASE(qds_str_replace)
{
    struct counting_alloc ca;
    qds_str s = NULL, old;
    size_t cap, calls;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_str_init(&s, "hello world", &ca.base), 0);
    if (!s)
        return;

    /* Same length, shorter, longer. */
    EXPECT_EQ_INT(qds_str_replace(&s, 0, 5, "HELLO", 5), 0);
    EXPECT_TRUE(STR_EQ(s, "HELLO world"));

    cap = qds_str_cap(s);
    old = s;
    calls = ca.calls;
    EXPECT_EQ_INT(qds_str_replace(&s, 6, 5, "W", 1), 0);
    EXPECT_TRUE(STR_EQ(s, "HELLO W"));
    EXPECT_EQ_PTR(s, old);
    EXPECT_EQ_UINT(ca.calls, calls);
    EXPECT_EQ_UINT(qds_str_cap(s), cap);

    EXPECT_EQ_INT(qds_str_replace(&s, 5, 1, ", dear ", 7), 0);
    EXPECT_TRUE(STR_EQ(s, "HELLO, dear W"));
    EXPECT_EQ_UINT(qds_str_cap(s), grown(cap, 13));

    /* n clamped; pos == length appends. */
    EXPECT_EQ_INT(qds_str_replace(&s, 12, SIZE_MAX, "Z!", 2), 0);
    EXPECT_TRUE(STR_EQ(s, "HELLO, dear Z!"));
    EXPECT_EQ_INT(qds_str_replace(&s, 14, 3, "?", 1), 0);
    EXPECT_TRUE(STR_EQ(s, "HELLO, dear Z!?"));

    /* Empty replacement erases. */
    EXPECT_EQ_INT(qds_str_replace(&s, 5, 7, NULL, 0), 0);
    EXPECT_TRUE(STR_EQ(s, "HELLOZ!?"));

    EXPECT_EQ_INT(qds_str_replace(&s, 9, 0, "x", 1), -ERANGE);
    EXPECT_TRUE(STR_EQ(s, "HELLOZ!?"));

    /* Failure: unchanged. */
    {
        static char big[300];
        cap = qds_str_cap(s);
        old = s;
        ca.fail = true;
        EXPECT_EQ_INT(qds_str_replace(&s, 1, 1, big, sizeof(big)), -ENOMEM);
        EXPECT_EQ_PTR(s, old);
        EXPECT_EQ_UINT(qds_str_cap(s), cap);
        EXPECT_TRUE(STR_EQ(s, "HELLOZ!?"));
        ca.fail = false;
    }

    qds_str_free(s);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_str_resize)
{
    struct counting_alloc ca;
    qds_str s = NULL, old;
    size_t cap;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_str_init(&s, "abc", &ca.base), 0);
    if (!s)
        return;

    cap = qds_str_cap(s);
    EXPECT_EQ_INT(qds_str_resize(&s, 6, '.'), 0);
    EXPECT_TRUE(STR_EQ(s, "abc..."));
    EXPECT_EQ_UINT(qds_str_cap(s), grown(cap, 6));

    cap = qds_str_cap(s);
    EXPECT_EQ_INT(qds_str_resize(&s, 2, '.'), 0);
    EXPECT_TRUE(STR_EQ(s, "ab"));
    EXPECT_EQ_UINT(qds_str_cap(s), cap);

    EXPECT_EQ_INT(qds_str_resize(&s, 2, 'x'), 0);
    EXPECT_TRUE(STR_EQ(s, "ab"));

    EXPECT_EQ_INT(qds_str_resize(&s, 4, '\0'), 0);
    EXPECT_TRUE(STR_EQ(s, "ab\0\0"));

    EXPECT_EQ_INT(qds_str_resize(&s, 0, 'x'), 0);
    EXPECT_TRUE(STR_EQ(s, ""));

    /* Failure: unchanged. */
    cap = qds_str_cap(s);
    old = s;
    ca.fail = true;
    EXPECT_EQ_INT(qds_str_resize(&s, cap + 100, 'z'), -ENOMEM);
    EXPECT_EQ_PTR(s, old);
    EXPECT_EQ_UINT(qds_str_cap(s), cap);
    EXPECT_TRUE(STR_EQ(s, ""));
    /* Within capacity: no allocation. */
    EXPECT_EQ_INT(qds_str_resize(&s, cap, 'z'), 0);
    EXPECT_EQ_UINT(qds_str_len(s), cap);
    ca.fail = false;

    qds_str_free(s);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_str_tolower)
{
    qds_str s = NULL;

    EXPECT_EQ_INT(qds_str_initlen(&s, "Hello, WORLD 123 @[`{\0Z\xC4", 24, NULL),
                  0);
    if (!s)
        return;
    qds_str_tolower(s);
    EXPECT_TRUE(str_eq(s, "hello, world 123 @[`{\0z\xC4", 24));

    qds_str_toupper(s);
    EXPECT_TRUE(str_eq(s, "HELLO, WORLD 123 @[`{\0Z\xC4", 24));

    qds_str_clear(s);
    qds_str_tolower(s);
    qds_str_toupper(s);
    EXPECT_TRUE(STR_EQ(s, ""));
    qds_str_free(s);
}

UTEST_CASE(qds_str_starts_with)
{
    qds_str s = NULL;

    EXPECT_EQ_INT(qds_str_initlen(&s, "pre\0fix", 7, NULL), 0);
    if (!s)
        return;

    EXPECT_TRUE(qds_str_starts_with(s, "pre", 3));
    EXPECT_TRUE(qds_str_starts_with(s, "pre\0f", 5));
    EXPECT_TRUE(qds_str_starts_with(s, "pre\0fix", 7));
    EXPECT_TRUE(qds_str_starts_with(s, NULL, 0));
    EXPECT_FALSE(qds_str_starts_with(s, "prE", 3));
    EXPECT_FALSE(qds_str_starts_with(s, "pre\0fix!", 8));
    EXPECT_FALSE(qds_str_starts_with(s, "fix", 3));

    EXPECT_TRUE(qds_str_ends_with(s, "fix", 3));
    EXPECT_TRUE(qds_str_ends_with(s, "\0fix", 4));
    EXPECT_TRUE(qds_str_ends_with(s, "pre\0fix", 7));
    EXPECT_TRUE(qds_str_ends_with(s, NULL, 0));
    EXPECT_FALSE(qds_str_ends_with(s, "fiX", 3));
    EXPECT_FALSE(qds_str_ends_with(s, "!pre\0fix", 8));
    EXPECT_FALSE(qds_str_ends_with(s, "pre", 3));

    qds_str_clear(s);
    EXPECT_TRUE(qds_str_starts_with(s, "", 0));
    EXPECT_TRUE(qds_str_ends_with(s, "", 0));
    EXPECT_FALSE(qds_str_starts_with(s, "a", 1));
    EXPECT_FALSE(qds_str_ends_with(s, "a", 1));
    qds_str_free(s);
}

UTEST_CASE(qds_str_find)
{
    qds_str s = NULL;

    /* 0123456789012 */
    EXPECT_EQ_INT(qds_str_init(&s, "abcabcabd\0abd", NULL), 0);
    EXPECT_EQ_INT(qds_str_cpylen(&s, "abcabcabd\0abd", 13), 0);
    if (!s)
        return;

    EXPECT_EQ_UINT(qds_str_find(s, 0, "abc", 3), 0);
    EXPECT_EQ_UINT(qds_str_find(s, 1, "abc", 3), 3);
    EXPECT_EQ_UINT(qds_str_find(s, 4, "abc", 3), QDS_STR_NPOS);
    EXPECT_EQ_UINT(qds_str_find(s, 0, "abd", 3), 6);
    EXPECT_EQ_UINT(qds_str_find(s, 7, "abd", 3), 10);
    EXPECT_EQ_UINT(qds_str_find(s, 10, "abd", 3), 10);
    EXPECT_EQ_UINT(qds_str_find(s, 11, "abd", 3), QDS_STR_NPOS);
    EXPECT_EQ_UINT(qds_str_find(s, 0, "d\0a", 3), 8);
    EXPECT_EQ_UINT(qds_str_find(s, 0, "abcabcabd\0abd", 13), 0);
    EXPECT_EQ_UINT(qds_str_find(s, 0, "abcabcabd\0abdx", 14), QDS_STR_NPOS);
    EXPECT_EQ_UINT(qds_str_find(s, 0, "x", 1), QDS_STR_NPOS);
    EXPECT_EQ_UINT(qds_str_find(s, 12, "d", 1), 12);

    /* Empty needle and pos limits. */
    EXPECT_EQ_UINT(qds_str_find(s, 0, NULL, 0), 0);
    EXPECT_EQ_UINT(qds_str_find(s, 5, "", 0), 5);
    EXPECT_EQ_UINT(qds_str_find(s, 13, "", 0), 13);
    EXPECT_EQ_UINT(qds_str_find(s, 14, "", 0), QDS_STR_NPOS);
    EXPECT_EQ_UINT(qds_str_find(s, 14, "a", 1), QDS_STR_NPOS);
    EXPECT_EQ_UINT(qds_str_find(s, SIZE_MAX, "a", 1), QDS_STR_NPOS);

    /* Overlapping candidates. */
    EXPECT_EQ_INT(qds_str_cpy(&s, "aaab"), 0);
    EXPECT_EQ_UINT(qds_str_find(s, 0, "aab", 3), 1);

    qds_str_clear(s);
    EXPECT_EQ_UINT(qds_str_find(s, 0, "", 0), 0);
    EXPECT_EQ_UINT(qds_str_find(s, 0, "a", 1), QDS_STR_NPOS);
    qds_str_free(s);
}

UTEST_CASE(qds_str_rfind)
{
    qds_str s = NULL;

    EXPECT_EQ_INT(qds_str_initlen(&s, "abcabcabd\0abd", 13, NULL), 0);
    if (!s)
        return;

    EXPECT_EQ_UINT(qds_str_rfind(s, QDS_STR_NPOS, "abc", 3), 3);
    EXPECT_EQ_UINT(qds_str_rfind(s, 3, "abc", 3), 3);
    EXPECT_EQ_UINT(qds_str_rfind(s, 2, "abc", 3), 0);
    EXPECT_EQ_UINT(qds_str_rfind(s, 0, "abc", 3), 0);
    EXPECT_EQ_UINT(qds_str_rfind(s, QDS_STR_NPOS, "abd", 3), 10);
    EXPECT_EQ_UINT(qds_str_rfind(s, 9, "abd", 3), 6);
    EXPECT_EQ_UINT(qds_str_rfind(s, 5, "abd", 3), QDS_STR_NPOS);
    EXPECT_EQ_UINT(qds_str_rfind(s, 100, "d\0a", 3), 8);
    EXPECT_EQ_UINT(qds_str_rfind(s, 0, "abcabcabd\0abd", 13), 0);
    EXPECT_EQ_UINT(qds_str_rfind(s, QDS_STR_NPOS, "abcabcabd\0abdx", 14),
                   QDS_STR_NPOS);
    EXPECT_EQ_UINT(qds_str_rfind(s, QDS_STR_NPOS, "x", 1), QDS_STR_NPOS);
    EXPECT_EQ_UINT(qds_str_rfind(s, QDS_STR_NPOS, "a", 1), 10);

    /* Empty needle: min(pos, length). */
    EXPECT_EQ_UINT(qds_str_rfind(s, QDS_STR_NPOS, NULL, 0), 13);
    EXPECT_EQ_UINT(qds_str_rfind(s, 4, "", 0), 4);

    qds_str_clear(s);
    EXPECT_EQ_UINT(qds_str_rfind(s, QDS_STR_NPOS, "", 0), 0);
    EXPECT_EQ_UINT(qds_str_rfind(s, QDS_STR_NPOS, "a", 1), QDS_STR_NPOS);
    qds_str_free(s);
}

/* True if out[base..] holds exactly the pieces exp[0..n) (C strings). */
static bool pieces_eq(struct qds_vec *out, size_t base, const char *const *exp,
                      size_t n)
{
    if (qds_vec_size(out) != base + n)
        return false;
    for (size_t i = 0; i < n; i++) {
        qds_str p = *(qds_str *)qds_vec_at(out, base + i);
        if (!str_eq(p, exp[i], strlen(exp[i])))
            return false;
    }
    return true;
}

static void pieces_free(struct qds_vec *out)
{
    for (size_t i = 0; i < qds_vec_size(out); i++)
        qds_str_free(*(qds_str *)qds_vec_at(out, i));
    qds_vec_free(out);
}

UTEST_CASE(qds_str_split)
{
    struct counting_alloc ca;
    struct qds_vec out, bad;
    qds_str s = NULL;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_vec_init(&out, sizeof(qds_str), NULL), 0);
    EXPECT_EQ_INT(qds_str_init(&s, "a,bb,,ccc", &ca.base), 0);
    if (!s)
        return;

    {
        const char *exp[] = {"a", "bb", "", "ccc"};
        EXPECT_EQ_INT(qds_str_split(s, ",", 1, &out), 0);
        EXPECT_TRUE(pieces_eq(&out, 0, exp, 4));
        EXPECT_EQ_PTR(qds_str_allocator(*(qds_str *)qds_vec_at(&out, 0)),
                      &ca.base);
        EXPECT_EQ_UINT(ca.live, 5);
        EXPECT_TRUE(STR_EQ(s, "a,bb,,ccc"));
    }

    /* Appends after existing elements; leading/trailing separators. */
    {
        const char *exp[] = {"", "x", ""};
        EXPECT_EQ_INT(qds_str_cpy(&s, "::x::"), 0);
        EXPECT_EQ_INT(qds_str_split(s, "::", 2, &out), 0);
        EXPECT_TRUE(pieces_eq(&out, 4, exp, 3));
    }
    pieces_free(&out);
    EXPECT_EQ_UINT(ca.live, 1);

    /* No separator: one piece. Separator longer than s: one piece. */
    {
        const char *exp[] = {"::x::"};
        EXPECT_EQ_INT(qds_vec_init(&out, sizeof(qds_str), NULL), 0);
        EXPECT_EQ_INT(qds_str_split(s, ";", 1, &out), 0);
        EXPECT_TRUE(pieces_eq(&out, 0, exp, 1));
        EXPECT_EQ_INT(qds_str_split(s, "::x::!", 6, &out), 0);
        EXPECT_TRUE(pieces_eq(&out, 1, exp, 1));
        pieces_free(&out);
    }

    /* Whole string is the separator: two empty pieces. Non-overlapping. */
    {
        const char *exp2[] = {"", ""};
        const char *exp3[] = {"", "", "a"};
        EXPECT_EQ_INT(qds_vec_init(&out, sizeof(qds_str), NULL), 0);
        EXPECT_EQ_INT(qds_str_cpy(&s, "ab"), 0);
        EXPECT_EQ_INT(qds_str_split(s, "ab", 2, &out), 0);
        EXPECT_TRUE(pieces_eq(&out, 0, exp2, 2));
        pieces_free(&out);

        EXPECT_EQ_INT(qds_vec_init(&out, sizeof(qds_str), NULL), 0);
        EXPECT_EQ_INT(qds_str_cpy(&s, "aaaaa"), 0);
        EXPECT_EQ_INT(qds_str_split(s, "aa", 2, &out), 0);
        EXPECT_TRUE(pieces_eq(&out, 0, exp3, 3));
        pieces_free(&out);
    }

    /* Binary separator and pieces. */
    EXPECT_EQ_INT(qds_vec_init(&out, sizeof(qds_str), NULL), 0);
    EXPECT_EQ_INT(qds_str_cpylen(&s, "a\0b\0\0c", 6), 0);
    EXPECT_EQ_INT(qds_str_split(s, "\0", 1, &out), 0);
    EXPECT_EQ_UINT(qds_vec_size(&out), 4);
    {
        const char *exp[] = {"a", "b", "", "c"};
        EXPECT_TRUE(pieces_eq(&out, 0, exp, 4));
    }
    pieces_free(&out);

    /* Empty s: no pieces. */
    EXPECT_EQ_INT(qds_vec_init(&out, sizeof(qds_str), NULL), 0);
    qds_str_clear(s);
    EXPECT_EQ_INT(qds_str_split(s, ",", 1, &out), 0);
    EXPECT_EQ_UINT(qds_vec_size(&out), 0);

    /* Invalid: empty separator, wrong element size. */
    EXPECT_EQ_INT(qds_str_cpy(&s, "a,b"), 0);
    EXPECT_EQ_INT(qds_str_split(s, NULL, 0, &out), -EINVAL);
    EXPECT_EQ_UINT(qds_vec_size(&out), 0);
    EXPECT_EQ_INT(qds_vec_init(&bad, sizeof(int), NULL), 0);
    EXPECT_EQ_INT(qds_str_split(s, ",", 1, &bad), -EINVAL);
    EXPECT_EQ_UINT(qds_vec_size(&bad), 0);
    qds_vec_free(&bad);

    /* Failure part-way: out keeps its old elements, pieces freed. */
    {
        const char *exp[] = {"a", "b"};
        EXPECT_EQ_INT(qds_str_split(s, ",", 1, &out), 0);
        EXPECT_EQ_INT(qds_str_cpy(&s, "x,y,z"), 0);
        ca.fail = true;
        EXPECT_EQ_INT(qds_str_split(s, ",", 1, &out), -ENOMEM);
        ca.fail = false;
        EXPECT_TRUE(pieces_eq(&out, 0, exp, 2));
        EXPECT_EQ_UINT(ca.live, 3);
    }
    pieces_free(&out);

    qds_str_free(s);
    EXPECT_EQ_UINT(ca.live, 0);
}

UTEST_CASE(qds_str_join)
{
    struct counting_alloc ca;
    qds_str s = NULL, old;
    qds_str v[3] = {NULL, NULL, NULL};
    size_t cap, calls;

    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_str_init(&v[0], "a", NULL), 0);
    EXPECT_EQ_INT(qds_str_init(&v[1], "", NULL), 0);
    EXPECT_EQ_INT(qds_str_initlen(&v[2], "c\0c", 3, NULL), 0);
    EXPECT_EQ_INT(qds_str_init(&s, "> ", &ca.base), 0);
    if (!s || !v[0] || !v[1] || !v[2])
        return;

    cap = qds_str_cap(s);
    calls = ca.calls;
    EXPECT_EQ_INT(qds_str_join(&s, v, 3, ", ", 2), 0);
    EXPECT_TRUE(STR_EQ(s, "> a, , c\0c"));
    EXPECT_EQ_UINT(qds_str_cap(s), grown(cap, 10));
    EXPECT_LE_UINT(ca.calls - calls, 1);

    /* Empty separator; single element; n == 0. */
    qds_str_clear(s);
    EXPECT_EQ_INT(qds_str_join(&s, v, 3, NULL, 0), 0);
    EXPECT_TRUE(STR_EQ(s, "ac\0c"));
    qds_str_clear(s);
    EXPECT_EQ_INT(qds_str_join(&s, v, 1, "--", 2), 0);
    EXPECT_TRUE(STR_EQ(s, "a"));
    EXPECT_EQ_INT(qds_str_join(&s, v, 0, "--", 2), 0);
    EXPECT_EQ_INT(qds_str_join(&s, NULL, 0, NULL, 0), 0);
    EXPECT_TRUE(STR_EQ(s, "a"));

    /* Failure: unchanged. */
    {
        static char big[300];
        EXPECT_EQ_INT(qds_str_cpylen(&v[1], big, sizeof(big)), 0);
    }
    cap = qds_str_cap(s);
    old = s;
    ca.fail = true;
    EXPECT_EQ_INT(qds_str_join(&s, v, 3, "|", 1), -ENOMEM);
    EXPECT_EQ_PTR(s, old);
    EXPECT_EQ_UINT(qds_str_cap(s), cap);
    EXPECT_TRUE(STR_EQ(s, "a"));
    ca.fail = false;

    /* split then join round-trips. */
    {
        struct qds_vec out;
        EXPECT_EQ_INT(qds_vec_init(&out, sizeof(qds_str), NULL), 0);
        EXPECT_EQ_INT(qds_str_cpy(&s, "x::yy::::z"), 0);
        EXPECT_EQ_INT(qds_str_split(s, "::", 2, &out), 0);
        qds_str_clear(s);
        EXPECT_EQ_INT(qds_str_join(&s, qds_vec_data(&out), qds_vec_size(&out),
                                   "::", 2),
                      0);
        EXPECT_TRUE(STR_EQ(s, "x::yy::::z"));
        pieces_free(&out);
    }

    for (int i = 0; i < 3; i++)
        qds_str_free(v[i]);
    qds_str_free(s);
    EXPECT_EQ_UINT(ca.live, 0);
}

/* xorshift64: deterministic across platforms. */
static uint64_t rng_state = 0x9E3779B97F4A7C15ull;

static uint64_t rng(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 7;
    rng_state ^= rng_state << 17;
    return rng_state;
}

UTEST_CASE(random_ops)
{
    struct counting_alloc ca;
    qds_str s = NULL;
    char *m;
    size_t len = 0, mcap = 1 << 16;
    char src[512];

    m = malloc(mcap);
    EXPECT_NOTNULL(m);
    if (!m)
        return;
    counting_alloc_init(&ca);
    EXPECT_EQ_INT(qds_str_init(&s, NULL, &ca.base), 0);
    if (!s) {
        free(m);
        return;
    }

    for (int step = 0; step < 20000; step++) {
        size_t n = rng() % sizeof(src);
        size_t cap = qds_str_cap(s);

        for (size_t i = 0; i < n; i++)
            src[i] = "ab \0xyz"[rng() % 7];
        if (len + n >= mcap)
            n = 0;

        switch (rng() % 10) {
        case 0:
        case 1:
            EXPECT_EQ_INT(qds_str_catlen(&s, src, n), 0);
            memcpy(m + len, src, n);
            len += n;
            EXPECT_EQ_UINT(qds_str_cap(s), grown(cap, len));
            break;
        case 2:
            src[n] = '\0';
            n = strlen(src);
            EXPECT_EQ_INT(qds_str_cat(&s, src), 0);
            memcpy(m + len, src, n);
            len += n;
            EXPECT_EQ_UINT(qds_str_cap(s), grown(cap, len));
            break;
        case 3:
            if (rng() % 8 == 0) {
                EXPECT_EQ_INT(qds_str_cpylen(&s, src, n), 0);
                memcpy(m, src, n);
                len = n;
                EXPECT_EQ_UINT(qds_str_cap(s), grown(cap, len));
            }
            break;
        case 4: {
            size_t pos = len ? rng() % (len + 1) : 0;
            size_t cnt = rng() % (len + 2);
            EXPECT_EQ_INT(qds_str_substr(s, pos, cnt), 0);
            if (cnt > len - pos)
                cnt = len - pos;
            memmove(m, m + pos, cnt);
            len = cnt;
            EXPECT_EQ_UINT(qds_str_cap(s), cap);
            break;
        }
        case 5: {
            size_t b = 0, e = len;
            qds_str_trim(s, "a ");
            while (b < e && (m[b] == 'a' || m[b] == ' '))
                b++;
            while (e > b && (m[e - 1] == 'a' || m[e - 1] == ' '))
                e--;
            memmove(m, m + b, e - b);
            len = e - b;
            EXPECT_EQ_UINT(qds_str_cap(s), cap);
            break;
        }
        case 6:
            if (rng() % 16 == 0) {
                qds_str_clear(s);
                len = 0;
            }
            break;
        case 7:
            EXPECT_EQ_INT(qds_str_reserve(&s, rng() % 2048), 0);
            break;
        case 8:
            if (rng() % 8 == 0)
                qds_str_shrink_to_fit(&s);
            break;
        case 9: {
            /* Write directly, then set_len. */
            size_t k = rng() % 16;
            if (qds_str_avail(s) >= k) {
                memcpy(s + len, src, k);
                memcpy(m + len, src, k);
                len += k;
                qds_str_set_len(s, len);
            }
            break;
        }
        }
        if (!str_eq(s, m, len) || ca.live != 1) {
            EXPECT_TRUE(str_eq(s, m, len));
            EXPECT_EQ_UINT(ca.live, 1);
            break;
        }
    }

    qds_str_free(s);
    EXPECT_EQ_UINT(ca.live, 0);
    free(m);
}

UTEST_SUITE(string)
{
    UTEST_RUNCASE(qds_str_init);
    UTEST_RUNCASE(qds_str_initlen);
    UTEST_RUNCASE(qds_str_dup);
    UTEST_RUNCASE(qds_str_free);
    UTEST_RUNCASE(accessors);
    UTEST_RUNCASE(qds_str_reserve);
    UTEST_RUNCASE(qds_str_shrink_to_fit);
    UTEST_RUNCASE(qds_str_clear);
    UTEST_RUNCASE(qds_str_set_len);
    UTEST_RUNCASE(qds_str_update_len);
    UTEST_RUNCASE(qds_str_cat);
    UTEST_RUNCASE(qds_str_catlen);
    UTEST_RUNCASE(growth);
    UTEST_RUNCASE(qds_str_catfmt);
    UTEST_RUNCASE(qds_str_cpy);
    UTEST_RUNCASE(qds_str_cpylen);
    UTEST_RUNCASE(qds_str_substr);
    UTEST_RUNCASE(qds_str_trim);
    UTEST_RUNCASE(qds_str_cmp);
    UTEST_RUNCASE(qds_str_catvfmt);
    UTEST_RUNCASE(qds_str_insert);
    UTEST_RUNCASE(qds_str_erase);
    UTEST_RUNCASE(qds_str_replace);
    UTEST_RUNCASE(qds_str_resize);
    UTEST_RUNCASE(qds_str_tolower);
    UTEST_RUNCASE(qds_str_starts_with);
    UTEST_RUNCASE(qds_str_find);
    UTEST_RUNCASE(qds_str_rfind);
    UTEST_RUNCASE(qds_str_split);
    UTEST_RUNCASE(qds_str_join);
    UTEST_RUNCASE(random_ops);
}
