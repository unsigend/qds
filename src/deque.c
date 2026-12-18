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
#include <limits.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include <qds/deque.h>

/* A ring-buffer based double-ended queue implementation. At any given time, the
 * deque can be in one of these three layouts:
 *
 * 1. Flat:       [x x x x x . . .] head = 0
 * 2. Offset:     [. . . x x x x x] head > 0, head+len <= cap
 * 3. Wrapped:    [x x . . . . x x] head + len > cap
 */

static inline int wrapped_layout(const struct qds_deque *deque)
{
    return deque->head + deque->len > deque->cap;
}

static inline int flat_layout(const struct qds_deque *deque)
{
    return deque->head == 0;
}

static inline size_t round_up_to_pow2(size_t n)
{
    if (n <= 1)
        return 1;

    return 1ULL << (sizeof(unsigned long long) * CHAR_BIT -
                    __builtin_clzll(n - 1));
}

static inline void head_forward(struct qds_deque *deque, size_t steps)
{
    deque->head = (deque->head + steps) & (deque->cap - 1);
}

static inline void head_backward(struct qds_deque *deque, size_t steps)
{
    deque->head = (deque->head - steps) & (deque->cap - 1);
}

/* Shift the elements range from [idx, idx + n) to the right side from high
 * to low by step elements. */
static inline void shift_right(struct qds_deque *deque, size_t idx, size_t n,
                               size_t step)
{
    size_t pidx;

    if (n == 0 || step == 0)
        return;

    pidx = (deque->head + idx) & (deque->cap - 1);
    if (pidx + n + step <= deque->cap) {
        memmove(QDS_AT(deque->data, pidx + step, deque->elem_size),
                QDS_AT(deque->data, pidx, deque->elem_size),
                n * deque->elem_size);
        return;
    }

    for (size_t i = n; i > 0; --i) {
        memcpy(qds_deque_at(deque, idx + i + step - 1),
               qds_deque_at(deque, idx + i - 1), deque->elem_size);
    }
}

/* Shift the elements range from [idx, idx + n) to the left side from low to
 * high by step elements. */
static inline void shift_left(struct qds_deque *deque, size_t idx, size_t n,
                              size_t step)
{
    size_t pidx;

    if (n == 0 || step == 0)
        return;

    pidx = (deque->head + idx) & (deque->cap - 1);
    if (pidx >= step && pidx + n <= deque->cap) {
        memmove(QDS_AT(deque->data, pidx - step, deque->elem_size),
                QDS_AT(deque->data, pidx, deque->elem_size),
                n * deque->elem_size);
        return;
    }

    for (size_t i = 0; i < n; ++i)
        memcpy(qds_deque_at(deque, idx + i - step),
               qds_deque_at(deque, idx + i), deque->elem_size);
}

/* Copy n elements from data to the deque at index idx. May wrap once. */
static inline void copy_in(struct qds_deque *deque, size_t idx,
                           const void *data, size_t n)
{
    size_t pidx = (deque->head + idx) & (deque->cap - 1);
    size_t first_len = QDS_MIN(n, deque->cap - pidx);
    size_t second_len = n - first_len;

    memcpy(QDS_AT(deque->data, pidx, deque->elem_size), data,
           first_len * deque->elem_size);

    if (second_len)
        memcpy(deque->data, QDS_AT(data, first_len, deque->elem_size),
               second_len * deque->elem_size);
}

static void flatten(struct qds_deque *deque)
{
    if (flat_layout(deque)) /* already flat */
        return;

    if (wrapped_layout(deque)) /* wrapped */
    {
        size_t head_len = deque->cap - deque->head;

        qds_reverse(deque->data, deque->cap - head_len, deque->elem_size);
        qds_reverse(QDS_AT(deque->data, deque->head, deque->elem_size),
                    head_len, deque->elem_size);
        qds_reverse(deque->data, deque->cap, deque->elem_size);
    } else /* offset */
    {
        memmove(QDS_AT(deque->data, 0, deque->elem_size),
                QDS_AT(deque->data, deque->head, deque->elem_size),
                deque->len * deque->elem_size);
    }

    deque->head = 0;
}

int qds_deque_init(struct qds_deque *deque, size_t elem_size,
                   const struct qds_allocator *allocator)
{
    if (elem_size == 0)
        return -EINVAL;

    memset(deque, 0, sizeof(struct qds_deque));

    if (allocator)
        deque->allocator = allocator;
    else
        deque->allocator = &qds_allocator_libc;
    deque->elem_size = elem_size;

    return 0;
}

void qds_deque_free(struct qds_deque *deque)
{
    if (deque == NULL)
        return;

    deque->allocator->free(deque->allocator->ctx, deque->data);
    memset(deque, 0, sizeof(struct qds_deque));
}

int qds_deque_reserve(struct qds_deque *deque, size_t cap)
{
    void *buf;

    if (deque->cap >= cap)
        return 0;

    cap = round_up_to_pow2(cap);
    buf = deque->allocator->realloc(deque->allocator->ctx, deque->data,
                                    cap * deque->elem_size);
    if (buf == NULL)
        return -ENOMEM;

    /* Growing the flat or offset deque layout is plain reallocation. But a
     * wrapped deque needs move elements to keep the logical layout. */

    if (wrapped_layout(deque)) {
        size_t head_len, tail_len;

        head_len = deque->cap - deque->head;
        tail_len = deque->len - head_len;

        if (head_len < tail_len) /* copy old head to the end */
        {
            memcpy(QDS_AT(buf, cap - head_len, deque->elem_size),
                   QDS_AT(buf, deque->head, deque->elem_size),
                   head_len * deque->elem_size);

            deque->head = cap - head_len;

        } else /* copy old tail next to the head */
        {
            memcpy(QDS_AT(buf, deque->cap, deque->elem_size),
                   QDS_AT(buf, 0, deque->elem_size),
                   tail_len * deque->elem_size);
        }
    }

    deque->data = buf;
    deque->cap = cap;

    return 0;
}

void qds_deque_shrink_to_fit(struct qds_deque *deque)
{
    size_t newcap;
    void *buf;

    if (deque->cap == deque->len)
        return;

    if (deque->len == 0) {
        deque->allocator->free(deque->allocator->ctx, deque->data);
        deque->data = NULL;
        deque->cap = 0;
        deque->head = 0;
        return;
    }

    newcap = round_up_to_pow2(deque->len);
    if (newcap == deque->cap)
        return;

    flatten(deque);
    buf = deque->allocator->realloc(deque->allocator->ctx, deque->data,
                                    newcap * deque->elem_size);
    if (buf == NULL)
        return;

    deque->data = buf;
    deque->cap = newcap;
}

void qds_deque_clear(struct qds_deque *deque)
{
    deque->len = 0;
    deque->head = 0;
}

int qds_deque_insert(struct qds_deque *deque, size_t idx, const void *data)
{
    int err;
    size_t front_len, back_len;

    if (idx > deque->len)
        return -ERANGE;

    if (deque->len == deque->cap) {
        if ((err = qds_deque_reserve(deque, deque->cap + 1)))
            return err;
    }

    front_len = idx;
    back_len = deque->len - idx;

    if (front_len < back_len) /* shift front side to left to make space */
    {
        shift_left(deque, 0, front_len, 1);
        head_backward(deque, 1);

    } else /* shift back side to right to make space */
        shift_right(deque, idx, back_len, 1);

    memcpy(qds_deque_at(deque, idx), data, deque->elem_size);
    deque->len++;

    return 0;
}

int qds_deque_insert_range(struct qds_deque *deque, size_t idx,
                           const void *data, size_t n)
{
    int err;
    size_t front_len, back_len;

    if (n == 0)
        return 0;
    if (idx > deque->len)
        return -ERANGE;

    if (deque->len + n > deque->cap) {
        if ((err = qds_deque_reserve(deque, deque->len + n)))
            return err;
    }

    front_len = idx;
    back_len = deque->len - idx;

    if (front_len < back_len) /* shift front side to left to make space */
    {
        shift_left(deque, 0, front_len, n);
        head_backward(deque, n);

    } else /* shift back side to right to make space */
        shift_right(deque, idx, back_len, n);

    copy_in(deque, idx, data, n);
    deque->len += n;

    return 0;
}

int qds_deque_del(struct qds_deque *deque, size_t idx, void *store)
{
    size_t front_len, back_len;

    if (deque->len == 0)
        return -ENOENT;
    if (idx >= deque->len)
        return -ERANGE;

    if (store)
        memcpy(store, qds_deque_at(deque, idx), deque->elem_size);

    front_len = idx;
    back_len = deque->len - idx - 1;

    if (front_len < back_len) /* shift front side to right to overwrite */
    {
        shift_right(deque, 0, front_len, 1);
        head_forward(deque, 1);
    } else /* shift back side to left to overwrite */
        shift_left(deque, idx + 1, back_len, 1);

    deque->len--;

    return 0;
}

int qds_deque_push_back(struct qds_deque *deque, const void *data)
{
    int err;

    if (deque->len == deque->cap) {
        if ((err = qds_deque_reserve(deque, deque->cap + 1)))
            return err;
    }

    memcpy(qds_deque_at(deque, deque->len), data, deque->elem_size);
    deque->len++;

    return 0;
}

int qds_deque_push_back_range(struct qds_deque *deque, const void *data,
                              size_t n)
{
    return qds_deque_insert_range(deque, deque->len, data, n);
}

int qds_deque_push_front(struct qds_deque *deque, const void *data)
{
    int err;

    if (deque->len == deque->cap) {
        if ((err = qds_deque_reserve(deque, deque->cap + 1)))
            return err;
    }

    head_backward(deque, 1);
    memcpy(qds_deque_at(deque, 0), data, deque->elem_size);
    deque->len++;

    return 0;
}

int qds_deque_push_front_range(struct qds_deque *deque, const void *data,
                               size_t n)
{
    return qds_deque_insert_range(deque, 0, data, n);
}

int qds_deque_pop_back(struct qds_deque *deque, void *store)
{
    if (deque->len == 0)
        return -ENOENT;

    if (store)
        memcpy(store, qds_deque_at(deque, deque->len - 1), deque->elem_size);

    deque->len--;

    return 0;
}

int qds_deque_pop_front(struct qds_deque *deque, void *store)
{
    if (deque->len == 0)
        return -ENOENT;

    if (store)
        memcpy(store, qds_deque_at(deque, 0), deque->elem_size);

    head_forward(deque, 1);
    deque->len--;

    return 0;
}

void qds_deque_sort(struct qds_deque *deque,
                    int (*cmp)(const void *, const void *))
{
    if (deque->len == 0)
        return;

    if (wrapped_layout(deque))
        flatten(deque);

    qsort(qds_deque_at(deque, 0), deque->len, deque->elem_size, cmp);
}