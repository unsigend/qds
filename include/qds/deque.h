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

#ifndef QDS_DEQUE_H
#define QDS_DEQUE_H

#include <stddef.h>

#include <qds/common.h>
#include <qds/macros.h>

/* A double-ended queue implementation. */

struct qds_deque {
    void *data;
    size_t cap;
    size_t len;
    size_t elem_size;
    size_t head;
    const struct qds_allocator *allocator;
};

#define qds_deque_size(deque) ((deque)->len)
#define qds_deque_empty(deque) ((deque)->len == 0)
#define qds_deque_cap(deque) ((deque)->cap)
#define qds_deque_elem_size(deque) ((deque)->elem_size)
#define qds_deque_allocator(deque) ((deque)->allocator)
#define qds__deque_index(deque, idx)                                           \
    (((deque)->head + (idx)) & ((deque)->cap - 1))
#define qds_deque_at(deque, idx)                                               \
    QDS_AT((deque)->data, (qds__deque_index(deque, idx)), (deque)->elem_size)
#define qds_deque_front(deque) qds_deque_at(deque, 0)
#define qds_deque_back(deque) qds_deque_at(deque, (deque)->len - 1)

QDS_API extern int qds_deque_init(struct qds_deque *deque, size_t elem_size,
                                  const struct qds_allocator *allocator);
QDS_API extern void qds_deque_free(struct qds_deque *deque);
QDS_API extern int qds_deque_reserve(struct qds_deque *deque, size_t cap);
QDS_API extern void qds_deque_shrink_to_fit(struct qds_deque *deque);
QDS_API extern void qds_deque_clear(struct qds_deque *deque);
QDS_API extern int qds_deque_insert(struct qds_deque *deque, size_t idx,
                                    const void *data);
QDS_API extern int qds_deque_insert_range(struct qds_deque *deque, size_t idx,
                                          const void *data, size_t n);
QDS_API extern int qds_deque_del(struct qds_deque *deque, size_t idx,
                                 void *store);
QDS_API extern int qds_deque_push_back(struct qds_deque *deque,
                                       const void *data);
QDS_API extern int qds_deque_push_back_range(struct qds_deque *deque,
                                             const void *data, size_t n);
QDS_API extern int qds_deque_push_front(struct qds_deque *deque,
                                        const void *data);
QDS_API extern int qds_deque_push_front_range(struct qds_deque *deque,
                                              const void *data, size_t n);
QDS_API extern int qds_deque_pop_back(struct qds_deque *deque, void *store);
QDS_API extern int qds_deque_pop_front(struct qds_deque *deque, void *store);
QDS_API extern void qds_deque_sort(struct qds_deque *deque,
                                   int (*cmp)(const void *, const void *));

#endif /* QDS_DEQUE_H */