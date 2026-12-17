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

#include <stdlib.h>
#include <string.h>

#include <qds/common.h>

static void *libc_alloc(void *ctx, size_t size)
{
    QDS_UNUSED(ctx);
    return malloc(size);
}

static void *libc_realloc(void *ctx, void *ptr, size_t size)
{
    QDS_UNUSED(ctx);
    return realloc(ptr, size);
}

static void libc_free(void *ctx, void *ptr)
{
    QDS_UNUSED(ctx);
    free(ptr);
}

static void *libc_aligned_alloc(void *ctx, size_t alignment, size_t size)
{
    QDS_UNUSED(ctx);
    return aligned_alloc(alignment, size);
}

const struct qds_allocator qds_allocator_libc = {
    .ctx = NULL,
    .alloc = libc_alloc,
    .realloc = libc_realloc,
    .free = libc_free,
    .aligned_alloc = libc_aligned_alloc,
};

void qds_swap(void *lhs, void *rhs, size_t sz)
{
    unsigned long word;
    unsigned char byte;
    size_t i = 0;

    if (lhs == rhs)
        return;

    for (; i + sizeof(word) <= sz; i += sizeof(word)) {
        memcpy(&word, (unsigned char *)lhs + i, sizeof(word));
        memcpy((unsigned char *)lhs + i, (unsigned char *)rhs + i,
               sizeof(word));
        memcpy((unsigned char *)rhs + i, &word, sizeof(word));
    }
    for (; i < sz; i++) {
        byte = ((unsigned char *)lhs)[i];
        ((unsigned char *)lhs)[i] = ((unsigned char *)rhs)[i];
        ((unsigned char *)rhs)[i] = byte;
    }
}

void qds_reverse(void *buf, size_t len, size_t sz)
{
    if (len == 0 || len == 1)
        return;

    for (size_t i = 0; i < len / 2; i++)
        qds_swap((unsigned char *)buf + i * sz,
                 (unsigned char *)buf + (len - i - 1) * sz, sz);
}