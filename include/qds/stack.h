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

#ifndef QDS_STACK_H
#define QDS_STACK_H

#include <qds/vector.h>

struct qds_stack {
    struct qds_vec vec;
};

#define qds_stack_top(stack) qds_vec_back(&(stack)->vec)
#define qds_stack_empty(stack) qds_vec_empty(&(stack)->vec)
#define qds_stack_size(stack) qds_vec_size(&(stack)->vec)
#define qds_stack_allocator(stack) qds_vec_allocator(&(stack)->vec)

QDS_API extern int qds_stack_init(struct qds_stack *stack, size_t elem_size,
                                  const struct qds_allocator *allocator);
QDS_API extern void qds_stack_free(struct qds_stack *stack);
QDS_API extern int qds_stack_push(struct qds_stack *stack, const void *data);
QDS_API extern int qds_stack_push_range(struct qds_stack *stack,
                                        const void *data, size_t n);
QDS_API extern int qds_stack_pop(struct qds_stack *stack, void *store);
QDS_API extern void qds_stack_clear(struct qds_stack *stack);

#endif /* QDS_STACK_H */