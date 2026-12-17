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

#ifndef QDS_VECTOR_H
#define QDS_VECTOR_H

#include <stddef.h>

#include <qds/common.h>
#include <qds/macros.h>

/* A dynamic slab array implementation. Inspired by C++ std::vector. */

struct qds_vec {
    void *data;
    size_t cap;
    size_t len;
    size_t elem_size;
    const struct qds_allocator *allocator;
};

#define qds_vec_size(vec) ((vec)->len)
#define qds_vec_cap(vec) ((vec)->cap)
#define qds_vec_elem_size(vec) ((vec)->elem_size)
#define qds_vec_allocator(vec) ((vec)->allocator)
#define qds_vec_empty(vec) ((vec)->len == 0)
#define qds_vec_at(vec, idx)                                                   \
    ((void *)(((unsigned char *)(vec)->data + (idx) * (vec)->elem_size)))
#define qds_vec_front(vec) qds_vec_at(vec, 0)
#define qds_vec_back(vec) qds_vec_at(vec, (vec)->len - 1)
#define qds_vec_data(vec) ((vec)->data)

QDS_API extern int qds_vec_init(struct qds_vec *vec, size_t elem_size,
                                const struct qds_allocator *allocator);
QDS_API extern void qds_vec_free(struct qds_vec *vec);
QDS_API extern int qds_vec_reserve(struct qds_vec *vec, size_t cap);
QDS_API extern void qds_vec_shrink_to_fit(struct qds_vec *vec);
QDS_API extern void qds_vec_clear(struct qds_vec *vec);
QDS_API extern int qds_vec_insert(struct qds_vec *vec, size_t idx,
                                  const void *data);
QDS_API extern int qds_vec_insert_range(struct qds_vec *vec, size_t idx,
                                        const void *data, size_t n);
QDS_API extern int qds_vec_del(struct qds_vec *vec, size_t idx, void *store);
QDS_API extern int qds_vec_push(struct qds_vec *vec, const void *data);
QDS_API extern int qds_vec_push_range(struct qds_vec *vec, const void *data,
                                      size_t n);
QDS_API extern int qds_vec_pop(struct qds_vec *vec, void *store);
QDS_API extern void qds_vec_sort(struct qds_vec *vec,
                                 int (*cmp)(const void *, const void *));

#endif /* QDS_VECTOR_H */