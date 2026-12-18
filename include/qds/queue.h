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

#ifndef QDS_QUEUE_H
#define QDS_QUEUE_H

#include <qds/deque.h>

struct qds_queue {
    struct qds_deque deque;
};

#define qds_queue_size(queue) qds_deque_size(&(queue)->deque)
#define qds_queue_empty(queue) qds_deque_empty(&(queue)->deque)
#define qds_queue_front(queue) qds_deque_front(&(queue)->deque)
#define qds_queue_back(queue) qds_deque_back(&(queue)->deque)
#define qds_queue_allocator(queue) qds_deque_allocator(&(queue)->deque)

QDS_API extern int qds_queue_init(struct qds_queue *queue, size_t elem_size,
                                  const struct qds_allocator *allocator);
QDS_API extern void qds_queue_free(struct qds_queue *queue);
QDS_API extern int qds_queue_push(struct qds_queue *queue, const void *data);
QDS_API extern int qds_queue_push_range(struct qds_queue *queue,
                                        const void *data, size_t n);
QDS_API extern int qds_queue_pop(struct qds_queue *queue, void *store);
QDS_API extern void qds_queue_clear(struct qds_queue *queue);

#endif /* QDS_QUEUE_H */