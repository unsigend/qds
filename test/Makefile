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

# Invoked from the root Makefile: make test, make test-<module>.

ROOT  := ..
MKDIR := $(ROOT)/mk

include $(MKDIR)/config.mk
include $(MKDIR)/toolchain.mk

BUILDDIR   := $(ROOT)/build/$(OS)
TESTDIR    := $(BUILDDIR)/test
OBJDIR     := $(TESTDIR)/obj
DEPDIR     := $(TESTDIR)/dep
GENDIR     := $(TESTDIR)/gen
STATIC_LIB := $(BUILDDIR)/lib/lib$(LIB_NAME).a

UNITDIR  := unit
UTESTDIR := utest
UNIT_BIN := $(TESTDIR)/unit

# One suite per test/unit/<module>.c, except the runner.
UNIT_SRCS  := $(sort $(wildcard $(UNITDIR)/*.c))
SUITES     := $(basename $(notdir $(filter-out $(UNITDIR)/main.c, $(UNIT_SRCS))))
UTEST_SRCS := $(wildcard $(UTESTDIR)/src/*.c)

UNIT_OBJS  := $(patsubst %.c, $(OBJDIR)/%.c.o, $(UNIT_SRCS))
UTEST_OBJS := $(patsubst %.c, $(OBJDIR)/%.c.o, $(UTEST_SRCS))
DEPS       := $(patsubst $(OBJDIR)/%.o, $(DEPDIR)/%.d, $(UNIT_OBJS) $(UTEST_OBJS))
SUITES_H   := $(GENDIR)/suites.h

-include $(DEPS)

# Same warnings, optimization and sanitizers as the library.
TEST_CFLAGS := -std=c17 -pthread -D_POSIX_C_SOURCE=200809L \
               $(CFLAGS_OPT) $(CFLAGS_SAN)
UNIT_CFLAGS := $(TEST_CFLAGS) -Wall -Wextra -Werror \
               -I $(ROOT)/include -I $(UTESTDIR)/include -I $(GENDIR)
# utest is third-party style code: build it without -Werror.
UTEST_CFLAGS := $(TEST_CFLAGS) -w -I $(UTESTDIR)/include

# utest prints int64_t with %lld, which is long on Linux.
ifneq ($(UNAME_S),Darwin)
    UNIT_CFLAGS += -Wno-format
endif

TEST_LDFLAGS := -pthread $(CFLAGS_SAN)

# Regenerate suites.h and rebuild the runner when test files are added or removed.
SUITES_LIST := $(foreach s,$(SUITES),QDS_SUITE($(s)))
ifneq (x$(SUITES_LIST),x$(shell cat $(SUITES_H) 2>/dev/null || echo missing))
    $(shell rm -f $(OBJDIR)/$(UNITDIR)/main.c.o $(UNIT_BIN); mkdir -p $(GENDIR); \
            printf '$(foreach s,$(SUITES),QDS_SUITE($(s))\n)' | sed 's/^ //' > $(SUITES_H))
endif

.PHONY: unit unit-build

unit: unit-build
	@$(UNIT_BIN) $(SUITE)

unit-build: $(UNIT_BIN)

$(UNIT_BIN): $(UNIT_OBJS) $(UTEST_OBJS) $(STATIC_LIB)
	@mkdir -p $(dir $@)
	@$(CC) $(TEST_LDFLAGS) -o $@ $(UNIT_OBJS) $(UTEST_OBJS) $(STATIC_LIB)
	@echo "  LD    $(@:$(ROOT)/%=%)"

$(OBJDIR)/$(UNITDIR)/%.c.o: $(UNITDIR)/%.c
	@mkdir -p $(dir $@) $(dir $(DEPDIR)/$(UNITDIR)/$*.c.d)
	@$(CC) $(UNIT_CFLAGS) -MMD -MP -MF $(DEPDIR)/$(UNITDIR)/$*.c.d -MT $@ -c $< -o $@
	@echo "  CC    test/$<"

$(OBJDIR)/$(UTESTDIR)/%.c.o: $(UTESTDIR)/%.c
	@mkdir -p $(dir $@) $(dir $(DEPDIR)/$(UTESTDIR)/$*.c.d)
	@$(CC) $(UTEST_CFLAGS) -MMD -MP -MF $(DEPDIR)/$(UTESTDIR)/$*.c.d -MT $@ -c $< -o $@
	@echo "  CC    test/$<"

