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

#ifndef QDS_SLIST_H
#define QDS_SLIST_H

#include <stddef.h>

#include <qds/common.h>
#include <qds/macros.h>

/* A singly linked list that owns its elements. */

struct qds_slist_node {
    struct qds_slist_node *next;
    void *data;
};

struct qds_slist {
    struct qds_slist_node head;
    size_t len;
    void *(*dup)(const void *data);
    void (*free)(void *data);
    const struct qds_allocator *allocator;
};

#define qds_slist_size(slist) ((slist)->len)
#define qds_slist_empty(slist) ((slist)->len == 0)
#define qds_slist_allocator(slist) ((slist)->allocator)
#define qds_slist_before_begin(slist) (&(slist)->head)
#define qds_slist_begin(slist) ((slist)->head.next)
#define qds_slist_next(node) ((node)->next)
#define qds_slist_data(node) ((node)->data)
#define qds_slist_front(slist) ((slist)->head.next->data)
#define qds_slist_foreach(node, slist)                                         \
    for ((node) = qds_slist_begin(slist); (node) != NULL;                      \
         (node) = qds_slist_next(node))

QDS_API extern void qds_slist_init(struct qds_slist *slist,
                                   void *(*dup_fn)(const void *data),
                                   void (*free_fn)(void *data),
                                   const struct qds_allocator *allocator);
QDS_API extern void qds_slist_free(struct qds_slist *slist);
QDS_API extern void qds_slist_clear(struct qds_slist *slist);
QDS_API extern int qds_slist_insert_after(struct qds_slist *slist,
                                          struct qds_slist_node *pos,
                                          void *data);
QDS_API extern int qds_slist_del_after(struct qds_slist *slist,
                                       struct qds_slist_node *pos,
                                       void **store);
QDS_API extern int qds_slist_push_front(struct qds_slist *slist, void *data);
QDS_API extern int qds_slist_pop_front(struct qds_slist *slist, void **store);
QDS_API extern void qds_slist_sort(struct qds_slist *slist,
                                   int (*cmp)(const void *, const void *));
QDS_API extern void qds_slist_merge(struct qds_slist *slist,
                                    struct qds_slist *other,
                                    int (*cmp)(const void *, const void *));
QDS_API extern size_t qds_slist_del_if(struct qds_slist *slist,
                                       int (*pred)(const void *data, void *ctx),
                                       void *ctx);
QDS_API extern void qds_slist_reverse(struct qds_slist *slist);

#endif /* QDS_SLIST_H */
