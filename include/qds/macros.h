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

#ifndef QDS_MACROS_H
#define QDS_MACROS_H

#define QDS_MAX(a, b) ((a) > (b) ? (a) : (b))
#define QDS_MIN(a, b) ((a) < (b) ? (a) : (b))

#define QDS_AT(buf, idx, elem_size)                                            \
    ((void *)((unsigned char *)(buf) + (idx) * (elem_size)))

#define QDS_UNUSED(x) (void)(x)
#define QDS_API __attribute__((visibility("default")))

#endif /* QDS_MACROS_H */