# qds - A minimal, modern data structure library in C
# Copyright (C) 2026 - 2027 Yixiang Qiu. All rights reserved.
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

CC      := cc
AR      := ar
PYTHON  := python3

UNAME_S := $(shell uname -s)
OS      := $(shell uname -s | tr A-Z a-z)
ifeq ($(UNAME_S),Darwin)
    SHLIB_EXT     := dylib
    LDFLAGS_SHLIB := -dynamiclib -install_name @rpath/lib$(LIB_NAME).dylib
else
    SHLIB_EXT     := so
    LDFLAGS_SHLIB := -shared -Wl,-soname,lib$(LIB_NAME).so
endif

CFLAGS_WARN := -Wall -Wextra -Werror
CFLAGS_WARN += -Wundef
CFLAGS_WARN += -Wshadow
CFLAGS_WARN += -Wstrict-prototypes
CFLAGS_WARN += -Wmissing-prototypes

ifeq ($(DEBUG),1)
    CFLAGS_OPT := -O0 -g3
    CFLAGS_SAN := -fsanitize=$(SAN) -fno-omit-frame-pointer
    ifneq ($(findstring undefined,$(SAN)),)
        CFLAGS_SAN += -fno-sanitize-recover=undefined
    endif
else
    CFLAGS_OPT := -O2 -DNDEBUG
endif

CFLAGS_INC := -I include

CFLAGS  := -std=c17 -fPIC -fvisibility=hidden \
           $(CFLAGS_WARN) $(CFLAGS_OPT) $(CFLAGS_SAN) $(CFLAGS_INC)

LDFLAGS := $(CFLAGS_SAN)

ARFLAGS := rcs
