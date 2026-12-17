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
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <qds/common.h>
#include <qds/vector.h>

#define GROW_FACTOR 2

#define MAX(a, b) ((a) > (b) ? (a) : (b))

static inline int inside_vec(struct qds_vec *vec, const void *p)
{
    return (uintptr_t)p >= (uintptr_t)vec->data &&
           (uintptr_t)p < (uintptr_t)vec->data + vec->len * vec->elem_size;
}

static inline size_t index_of(struct qds_vec *vec, const void *p)
{
    return ((uintptr_t)p - (uintptr_t)vec->data) / vec->elem_size;
}

/* Grow the vector amortized guarantees the new capacity is at least double the
 * old one and push still cost amortized O(1). */
static inline int grow_amortized(struct qds_vec *vec, size_t needed)
{
    size_t required = vec->len + needed;
    size_t newcap = MAX(GROW_FACTOR * vec->cap, required);
    return qds_vec_reserve(vec, newcap);
}

int qds_vec_init(struct qds_vec *vec, size_t elem_size,
                 const struct qds_allocator *allocator)
{
    if (elem_size == 0)
        return -EINVAL;

    memset(vec, 0, sizeof(struct qds_vec));
    vec->elem_size = elem_size;
    if (allocator == NULL)
        vec->allocator = &qds_allocator_libc;
    else
        vec->allocator = allocator;

    return 0;
}

void qds_vec_free(struct qds_vec *vec)
{
    if (vec == NULL)
        return;
    qds_vec_clear(vec);
    vec->allocator->free(vec->allocator->ctx, vec->data);
    memset(vec, 0, sizeof(struct qds_vec));
}

int qds_vec_reserve(struct qds_vec *vec, size_t cap)
{
    void *buf;

    if (cap <= vec->cap)
        return 0;

    buf = vec->allocator->realloc(vec->allocator->ctx, vec->data,
                                  cap * vec->elem_size);
    if (buf == NULL)
        return -ENOMEM;

    vec->data = buf;
    vec->cap = cap;

    return 0;
}

void qds_vec_shrink_to_fit(struct qds_vec *vec)
{
    void *buf;

    if (vec->len == vec->cap)
        return;

    if (vec->len == 0) {
        vec->allocator->free(vec->allocator->ctx, vec->data);
        vec->data = NULL;
        vec->cap = 0;
        return;
    }

    buf = vec->allocator->realloc(vec->allocator->ctx, vec->data,
                                  vec->len * vec->elem_size);

    if (buf == NULL) /* if failed keep the original capacity */
        return;

    vec->data = buf;
    vec->cap = vec->len;
}

void qds_vec_clear(struct qds_vec *vec) { vec->len = 0; }

int qds_vec_insert(struct qds_vec *vec, size_t idx, const void *data)
{
    int err;
    int inside;
    size_t data_idx;

    if (idx > vec->len)
        return -ERANGE;

    inside = inside_vec(vec, data);
    data_idx = inside ? index_of(vec, data) : 0;

    if (vec->len == vec->cap) {
        if ((err = grow_amortized(vec, 1)))
            return err;
    }

    memmove(qds_vec_at(vec, idx + 1), qds_vec_at(vec, idx),
            (vec->len - idx) * vec->elem_size);

    if (inside) {
        if (data_idx < idx)
            data = qds_vec_at(vec, data_idx);
        else
            data = qds_vec_at(vec, data_idx + 1);
    }

    memcpy(qds_vec_at(vec, idx), data, vec->elem_size);
    vec->len++;

    return 0;
}

int qds_vec_insert_range(struct qds_vec *vec, size_t idx, const void *data,
                         size_t n)
{
    int err;

    if (n == 0)
        return 0;
    if (idx > vec->len)
        return -ERANGE;

    if (vec->len + n > vec->cap) {
        if ((err = grow_amortized(vec, n)))
            return err;
    }

    memmove(qds_vec_at(vec, idx + n), qds_vec_at(vec, idx),
            (vec->len - idx) * vec->elem_size);
    memcpy(qds_vec_at(vec, idx), data, n * vec->elem_size);
    vec->len += n;
    return 0;
}

int qds_vec_del(struct qds_vec *vec, size_t idx, void *store)
{
    if (vec->len == 0)
        return -ENOENT;
    if (idx >= vec->len)
        return -ERANGE;

    if (store)
        memcpy(store, qds_vec_at(vec, idx), vec->elem_size);
    memmove(qds_vec_at(vec, idx), qds_vec_at(vec, idx + 1),
            (vec->len - idx - 1) * vec->elem_size);
    vec->len--;

    return 0;
}

int qds_vec_push(struct qds_vec *vec, const void *data)
{
    int err;

    if (vec->len == vec->cap) {
        int inside = inside_vec(vec, data);
        size_t data_idx = inside ? index_of(vec, data) : 0;

        if ((err = grow_amortized(vec, 1)))
            return err;
        if (inside)
            data = qds_vec_at(vec, data_idx);
    }

    memcpy(qds_vec_at(vec, vec->len), data, vec->elem_size);
    vec->len++;
    return 0;
}

int qds_vec_push_range(struct qds_vec *vec, const void *data, size_t n)
{
    int err;

    if (n == 0)
        return 0;

    if (vec->len + n > vec->cap) {
        if ((err = grow_amortized(vec, n)))
            return err;
    }

    memcpy(qds_vec_at(vec, vec->len), data, n * vec->elem_size);
    vec->len += n;
    return 0;
}

int qds_vec_pop(struct qds_vec *vec, void *store)
{
    if (vec->len == 0)
        return -ENOENT;
    if (store)
        memcpy(store, qds_vec_back(vec), vec->elem_size);
    vec->len--;
    return 0;
}

void qds_vec_sort(struct qds_vec *vec, int (*cmp)(const void *, const void *))
{
    if (vec->len == 0)
        return;
    qsort(vec->data, vec->len, vec->elem_size, cmp);
}