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

#ifndef QDS_STRING_H
#define QDS_STRING_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <qds/common.h>
#include <qds/macros.h>
#include <qds/vector.h>

/* A binary-safe dynamic string. Inspired by Redis sds. */

typedef char *qds_str;

struct qds_str_hdr {
    size_t len;
    size_t cap;
    const struct qds_allocator *allocator;
    char buf[];
};

#define QDS_STR_NPOS SIZE_MAX

#define qds_str_hdr(s)                                                         \
    ((struct qds_str_hdr *)(void *)((s) - offsetof(struct qds_str_hdr, buf)))
#define qds_str_len(s) (qds_str_hdr(s)->len)
#define qds_str_cap(s) (qds_str_hdr(s)->cap)
#define qds_str_avail(s) (qds_str_hdr(s)->cap - qds_str_hdr(s)->len)
#define qds_str_empty(s) (qds_str_hdr(s)->len == 0)
#define qds_str_allocator(s) (qds_str_hdr(s)->allocator)

QDS_API extern int qds_str_init(qds_str *s, const char *init,
                                const struct qds_allocator *allocator);
QDS_API extern int qds_str_initlen(qds_str *s, const void *init, size_t len,
                                   const struct qds_allocator *allocator);
QDS_API extern int qds_str_dup(qds_str *dst, const qds_str s);
QDS_API extern void qds_str_free(qds_str s);
QDS_API extern int qds_str_reserve(qds_str *s, size_t cap);
QDS_API extern void qds_str_shrink_to_fit(qds_str *s);
QDS_API extern void qds_str_clear(qds_str s);
QDS_API extern void qds_str_set_len(qds_str s, size_t len);
QDS_API extern void qds_str_update_len(qds_str s);
QDS_API extern int qds_str_cat(qds_str *s, const char *t);
QDS_API extern int qds_str_catlen(qds_str *s, const void *t, size_t len);
QDS_API extern int qds_str_catfmt(qds_str *s, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));
QDS_API extern int qds_str_catvfmt(qds_str *s, const char *fmt, va_list ap)
    __attribute__((format(printf, 2, 0)));
QDS_API extern int qds_str_cpy(qds_str *s, const char *t);
QDS_API extern int qds_str_cpylen(qds_str *s, const void *t, size_t len);
QDS_API extern int qds_str_insert(qds_str *s, size_t pos, const void *t,
                                  size_t len);
QDS_API extern int qds_str_erase(qds_str s, size_t pos, size_t n);
QDS_API extern int qds_str_replace(qds_str *s, size_t pos, size_t n,
                                   const void *t, size_t len);
QDS_API extern int qds_str_resize(qds_str *s, size_t len, char fill);
QDS_API extern int qds_str_substr(qds_str s, size_t pos, size_t n);
QDS_API extern void qds_str_trim(qds_str s, const char *cset);
QDS_API extern void qds_str_tolower(qds_str s);
QDS_API extern void qds_str_toupper(qds_str s);
QDS_API extern int qds_str_cmp(const qds_str a, const qds_str b);
QDS_API extern bool qds_str_starts_with(const qds_str s, const void *t,
                                        size_t len);
QDS_API extern bool qds_str_ends_with(const qds_str s, const void *t,
                                      size_t len);
QDS_API extern size_t qds_str_find(const qds_str s, size_t pos, const void *t,
                                   size_t len);
QDS_API extern size_t qds_str_rfind(const qds_str s, size_t pos, const void *t,
                                    size_t len);
QDS_API extern int qds_str_split(const qds_str s, const void *sep, size_t len,
                                 struct qds_vec *out);
QDS_API extern int qds_str_join(qds_str *s, const qds_str *v, size_t n,
                                const void *sep, size_t len);

#endif /* QDS_STRING_H */