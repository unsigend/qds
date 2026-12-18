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

#ifndef QDS_LIST_H
#define QDS_LIST_H

#include <stddef.h>

#include <qds/common.h>
#include <qds/macros.h>

/* A doubly linked list that owns its elements. */

struct qds_list_node {
    struct qds_list_node *prev;
    struct qds_list_node *next;
    void *data;
};

struct qds_list {
    struct qds_list_node head;
    size_t len;
    void *(*dup)(const void *data);
    void (*free)(void *data);
    const struct qds_allocator *allocator;
};

#define qds_list_size(list) ((list)->len)
#define qds_list_empty(list) ((list)->len == 0)
#define qds_list_allocator(list) ((list)->allocator)
#define qds_list_begin(list) ((list)->head.next)
#define qds_list_end(list) (&(list)->head)
#define qds_list_next(node) ((node)->next)
#define qds_list_prev(node) ((node)->prev)
#define qds_list_data(node) ((node)->data)
#define qds_list_front(list) ((list)->head.next->data)
#define qds_list_back(list) ((list)->head.prev->data)
#define qds_list_foreach(node, list)                                           \
    for ((node) = qds_list_begin(list); (node) != qds_list_end(list);          \
         (node) = qds_list_next(node))

QDS_API extern void qds_list_init(struct qds_list *list,
                                  void *(*dup_fn)(const void *data),
                                  void (*free_fn)(void *data),
                                  const struct qds_allocator *allocator);
QDS_API extern void qds_list_free(struct qds_list *list);
QDS_API extern void qds_list_clear(struct qds_list *list);
QDS_API extern int qds_list_insert(struct qds_list *list,
                                   struct qds_list_node *pos, void *data);
QDS_API extern void qds_list_del(struct qds_list *list,
                                 struct qds_list_node *node, void **store);
QDS_API extern size_t qds_list_del_if(struct qds_list *list,
                                      int (*pred)(const void *data, void *ctx),
                                      void *ctx);
QDS_API extern int qds_list_push_back(struct qds_list *list, void *data);
QDS_API extern int qds_list_push_front(struct qds_list *list, void *data);
QDS_API extern int qds_list_pop_back(struct qds_list *list, void **store);
QDS_API extern int qds_list_pop_front(struct qds_list *list, void **store);
QDS_API extern void qds_list_sort(struct qds_list *list,
                                  int (*cmp)(const void *, const void *));
QDS_API extern void qds_list_merge(struct qds_list *list,
                                   struct qds_list *other,
                                   int (*cmp)(const void *, const void *));

QDS_API extern void qds_list_reverse(struct qds_list *list);

#endif /* QDS_LIST_H */