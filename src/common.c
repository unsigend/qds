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

#include <qds/common.h>
#include <stdlib.h>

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