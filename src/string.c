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
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <qds/string.h>

#define GROW_FACTOR 2
#define GROW_THRESHOLD ((size_t)1024 * 1024) /* 1 MiB */

/* Resize the buffer to hold cap bytes plus the terminator, cap >= len. */
static int resize(qds_str *s, size_t cap)
{
    struct qds_str_hdr *hdr = qds_str_hdr(*s);
    const struct qds_allocator *allocator = hdr->allocator;

    hdr = allocator->realloc(allocator->ctx, hdr,
                             sizeof(struct qds_str_hdr) + cap + 1);
    if (hdr == NULL)
        return -ENOMEM;

    hdr->cap = cap;
    *s = hdr->buf;
    return 0;
}

/* Ensure room for a total length of len, growing by the greedy policy. */
static int make_room(qds_str *s, size_t len)
{
    size_t cap;

    if (len <= qds_str_cap(*s))
        return 0;

    if (len < GROW_THRESHOLD)
        cap = len * GROW_FACTOR;
    else
        cap = len + GROW_THRESHOLD;

    return resize(s, cap);
}

int qds_str_init(qds_str *s, const char *init,
                 const struct qds_allocator *allocator)
{
    return qds_str_initlen(s, init, init ? strlen(init) : 0, allocator);
}

int qds_str_initlen(qds_str *s, const void *init, size_t len,
                    const struct qds_allocator *allocator)
{
    struct qds_str_hdr *hdr;
    size_t alloclen = len + 1;

    if (allocator == NULL)
        allocator = &qds_allocator_libc;

    hdr =
        allocator->alloc(allocator->ctx, sizeof(struct qds_str_hdr) + alloclen);
    if (hdr == NULL)
        return -ENOMEM;

    hdr->len = init ? len : 0;
    hdr->cap = len; /* the capacity of the string is the length of the string
                       not include the null terminator */
    hdr->allocator = allocator;
    *s = hdr->buf;

    if (init && len > 0)
        memcpy(hdr->buf, init, len);
    hdr->buf[hdr->len] = '\0';

    return 0;
}

int qds_str_dup(qds_str *dst, const qds_str s)
{
    struct qds_str_hdr *hdr;
    hdr = qds_str_hdr(s);

    return qds_str_initlen(dst, s, hdr->len, hdr->allocator);
}

void qds_str_free(qds_str s)
{
    struct qds_str_hdr *hdr;

    if (s == NULL)
        return;

    hdr = qds_str_hdr(s);
    hdr->allocator->free(hdr->allocator->ctx, hdr);
}

int qds_str_reserve(qds_str *s, size_t cap)
{
    if (cap <= qds_str_cap(*s))
        return 0;

    return resize(s, cap);
}

void qds_str_shrink_to_fit(qds_str *s)
{
    if (qds_str_len(*s) == qds_str_cap(*s))
        return;

    (void)resize(s, qds_str_len(*s));
}

void qds_str_clear(qds_str s)
{
    struct qds_str_hdr *hdr = qds_str_hdr(s);
    hdr->len = 0;
    hdr->buf[0] = '\0';
}

void qds_str_set_len(qds_str s, size_t len)
{
    struct qds_str_hdr *hdr = qds_str_hdr(s);
    hdr->len = len;
    hdr->buf[len] = '\0';
}

void qds_str_update_len(qds_str s) { qds_str_set_len(s, strlen(s)); }

int qds_str_cat(qds_str *s, const char *t)
{
    return qds_str_catlen(s, t, strlen(t));
}

int qds_str_catlen(qds_str *s, const void *t, size_t len)
{
    size_t oldlen = qds_str_len(*s);
    int err;

    if ((err = make_room(s, oldlen + len)))
        return err;

    if (len > 0)
        memcpy(*s + oldlen, t, len);
    qds_str_set_len(*s, oldlen + len);

    return 0;
}

int qds_str_catfmt(qds_str *s, const char *fmt, ...)
{
    va_list ap;
    int err;

    va_start(ap, fmt);
    err = qds_str_catvfmt(s, fmt, ap);
    va_end(ap);

    return err;
}

int qds_str_catvfmt(qds_str *s, const char *fmt, va_list ap)
{
    size_t oldlen = qds_str_len(*s);
    va_list cp;
    int n, err;

    va_copy(cp, ap);
    n = vsnprintf(NULL, 0, fmt, cp);
    va_end(cp);
    if (n < 0)
        return -EINVAL;

    if ((err = make_room(s, oldlen + (size_t)n)))
        return err;

    vsnprintf(*s + oldlen, (size_t)n + 1, fmt, ap);
    qds_str_set_len(*s, oldlen + (size_t)n);

    return 0;
}

int qds_str_cpy(qds_str *s, const char *t)
{
    return qds_str_cpylen(s, t, strlen(t));
}

int qds_str_cpylen(qds_str *s, const void *t, size_t len)
{
    int err;

    if ((err = make_room(s, len)))
        return err;

    if (len > 0)
        memcpy(*s, t, len);
    qds_str_set_len(*s, len);

    return 0;
}

int qds_str_insert(qds_str *s, size_t pos, const void *t, size_t len)
{
    return qds_str_replace(s, pos, 0, t, len);
}

int qds_str_erase(qds_str s, size_t pos, size_t n)
{
    size_t len = qds_str_len(s);

    if (pos > len)
        return -ERANGE;

    if (n > len - pos)
        n = len - pos;

    memmove(s + pos, s + pos + n, len - pos - n);
    qds_str_set_len(s, len - n);

    return 0;
}

int qds_str_replace(qds_str *s, size_t pos, size_t n, const void *t, size_t len)
{
    size_t oldlen = qds_str_len(*s);
    size_t newlen;
    int err;

    if (pos > oldlen)
        return -ERANGE;

    if (n > oldlen - pos)
        n = oldlen - pos;
    newlen = oldlen - n + len;

    if ((err = make_room(s, newlen)))
        return err;

    memmove(*s + pos + len, *s + pos + n, oldlen - pos - n);
    if (len > 0)
        memcpy(*s + pos, t, len);
    qds_str_set_len(*s, newlen);

    return 0;
}

int qds_str_resize(qds_str *s, size_t len, char fill)
{
    size_t oldlen = qds_str_len(*s);
    int err;

    if (len > oldlen) {
        if ((err = make_room(s, len)))
            return err;
        memset(*s + oldlen, fill, len - oldlen);
    }
    qds_str_set_len(*s, len);

    return 0;
}

int qds_str_substr(qds_str s, size_t pos, size_t n)
{
    size_t len = qds_str_len(s);

    if (pos > len)
        return -ERANGE;

    if (n > len - pos)
        n = len - pos;

    memmove(s, s + pos, n);
    qds_str_set_len(s, n);

    return 0;
}

void qds_str_trim(qds_str s, const char *cset)
{
    size_t k = strlen(cset);
    size_t start = 0, end = qds_str_len(s);

    while (start < end && memchr(cset, s[start], k))
        start++;
    while (end > start && memchr(cset, s[end - 1], k))
        end--;

    memmove(s, s + start, end - start);
    qds_str_set_len(s, end - start);
}

void qds_str_tolower(qds_str s)
{
    size_t len = qds_str_len(s);

    for (size_t i = 0; i < len; i++)
        if (s[i] >= 'A' && s[i] <= 'Z')
            s[i] += 'a' - 'A';
}

void qds_str_toupper(qds_str s)
{
    size_t len = qds_str_len(s);

    for (size_t i = 0; i < len; i++)
        if (s[i] >= 'a' && s[i] <= 'z')
            s[i] -= 'a' - 'A';
}

int qds_str_cmp(const qds_str a, const qds_str b)
{
    size_t len_a = qds_str_len(a);
    size_t len_b = qds_str_len(b);
    int ret = memcmp(a, b, QDS_MIN(len_a, len_b));

    if (ret != 0)
        return ret;
    return (len_a > len_b) - (len_a < len_b);
}

bool qds_str_starts_with(const qds_str s, const void *t, size_t len)
{
    if (len > qds_str_len(s))
        return false;

    return len == 0 || memcmp(s, t, len) == 0;
}

bool qds_str_ends_with(const qds_str s, const void *t, size_t len)
{
    size_t slen = qds_str_len(s);

    if (len > slen)
        return false;

    return len == 0 || memcmp(s + slen - len, t, len) == 0;
}

size_t qds_str_find(const qds_str s, size_t pos, const void *t, size_t len)
{
    size_t slen = qds_str_len(s);
    const char *p, *last;

    if (pos > slen || len > slen - pos)
        return QDS_STR_NPOS;
    if (len == 0)
        return pos;

    /* Candidates start at [pos, slen - len], jump between first-byte hits. */
    p = s + pos;
    last = s + slen - len;
    while ((p = memchr(p, *(const char *)t, (size_t)(last - p) + 1))) {
        if (memcmp(p, t, len) == 0)
            return (size_t)(p - s);
        if (p++ == last)
            break;
    }

    return QDS_STR_NPOS;
}

size_t qds_str_rfind(const qds_str s, size_t pos, const void *t, size_t len)
{
    size_t slen = qds_str_len(s);
    size_t i;

    if (len > slen)
        return QDS_STR_NPOS;

    i = QDS_MIN(pos, slen - len);
    if (len == 0)
        return i;

    for (;;) {
        if (memcmp(s + i, t, len) == 0)
            return i;
        if (i-- == 0)
            break;
    }

    return QDS_STR_NPOS;
}

int qds_str_split(const qds_str s, const void *sep, size_t len,
                  struct qds_vec *out)
{
    size_t slen = qds_str_len(s);
    size_t base = qds_vec_size(out);
    size_t start = 0, idx, end;
    qds_str piece;
    int err;

    if (len == 0 || qds_vec_elem_size(out) != sizeof(qds_str))
        return -EINVAL;

    if (slen == 0)
        return 0;

    for (;;) {
        idx = qds_str_find(s, start, sep, len);
        end = idx == QDS_STR_NPOS ? slen : idx;

        err = qds_str_initlen(&piece, s + start, end - start,
                              qds_str_allocator(s));
        if (err)
            goto fail;
        if ((err = qds_vec_push(out, &piece))) {
            qds_str_free(piece);
            goto fail;
        }

        if (idx == QDS_STR_NPOS)
            break;
        start = idx + len;
    }

    return 0;

fail:
    while (qds_vec_size(out) > base) {
        qds_vec_pop(out, &piece);
        qds_str_free(piece);
    }
    return err;
}

int qds_str_join(qds_str *s, const qds_str *v, size_t n, const void *sep,
                 size_t len)
{
    size_t total = qds_str_len(*s);
    int err;

    if (n == 0)
        return 0;

    for (size_t i = 0; i < n; i++)
        total += qds_str_len(v[i]);
    total += (n - 1) * len;

    /* One allocation up front: the appends below cannot fail. */
    if ((err = make_room(s, total)))
        return err;

    for (size_t i = 0; i < n; i++) {
        if (i > 0)
            qds_str_catlen(s, sep, len);
        qds_str_catlen(s, v[i], qds_str_len(v[i]));
    }

    return 0;
}
