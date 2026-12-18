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

#include <qds/queue.h>

int qds_queue_init(struct qds_queue *queue, size_t elem_size,
                   const struct qds_allocator *allocator)
{
    return qds_deque_init(&queue->deque, elem_size, allocator);
}

void qds_queue_free(struct qds_queue *queue)
{
    if (queue == NULL)
        return;
    qds_deque_free(&queue->deque);
}

int qds_queue_push(struct qds_queue *queue, const void *data)
{
    return qds_deque_push_back(&queue->deque, data);
}

int qds_queue_push_range(struct qds_queue *queue, const void *data, size_t n)
{
    return qds_deque_push_back_range(&queue->deque, data, n);
}

int qds_queue_pop(struct qds_queue *queue, void *store)
{
    return qds_deque_pop_front(&queue->deque, store);
}

void qds_queue_clear(struct qds_queue *queue)
{
    qds_deque_clear(&queue->deque);
}