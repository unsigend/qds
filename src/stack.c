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

#include <qds/stack.h>

int qds_stack_init(struct qds_stack *stack, size_t elem_size,
                   const struct qds_allocator *allocator)
{
    return qds_vec_init(&stack->vec, elem_size, allocator);
}

void qds_stack_free(struct qds_stack *stack)
{
    if (stack == NULL)
        return;

    qds_vec_free(&stack->vec);
}

int qds_stack_push(struct qds_stack *stack, const void *data)
{
    return qds_vec_push(&stack->vec, data);
}

int qds_stack_push_range(struct qds_stack *stack, const void *data, size_t n)
{
    return qds_vec_push_range(&stack->vec, data, n);
}

int qds_stack_pop(struct qds_stack *stack, void *store)
{
    return qds_vec_pop(&stack->vec, store);
}

void qds_stack_clear(struct qds_stack *stack) { qds_vec_clear(&stack->vec); }