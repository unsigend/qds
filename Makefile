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

MKDIR     := mk
SCRIPTDIR := scripts

include $(MKDIR)/config.mk
include $(MKDIR)/toolchain.mk

BUILDDIR  := build/$(OS)
DEPDIR    := $(BUILDDIR)/dep
OBJDIR    := $(BUILDDIR)/obj
LIBDIR    := $(BUILDDIR)/lib
SRCDIR    := src
INCDIR    := include

SRCS := $(shell find $(SRCDIR) -name "*.c" 2>/dev/null)
OBJS := $(patsubst %.c, $(OBJDIR)/%.c.o, $(SRCS))
DEPS := $(patsubst $(OBJDIR)/%.o, $(DEPDIR)/%.d, $(OBJS))

-include $(DEPS)

STATIC_LIB := $(LIBDIR)/lib$(LIB_NAME).a
SHARED_LIB := $(LIBDIR)/lib$(LIB_NAME).$(SHLIB_EXT)

$(OBJDIR)/%.c.o: %.c
	@mkdir -p $(dir $@) $(dir $(DEPDIR)/$*.c.d)
	@$(CC) $(CFLAGS) -MMD -MP -MF $(DEPDIR)/$*.c.d -MT $@ -c $< -o $@
	@echo "  CC    $<"

.PHONY: all static shared test line clang doc doc-html doc-check docker docker-image clean version help
.DEFAULT_GOAL := help

all: static shared

$(STATIC_LIB): $(OBJS)
	@mkdir -p $(LIBDIR)
	@rm -f $@
	@$(AR) $(ARFLAGS) $@ $(OBJS)
	@echo "  AR    $@"

$(SHARED_LIB): $(OBJS)
	@mkdir -p $(LIBDIR)
	@$(CC) $(LDFLAGS_SHLIB) $(LDFLAGS) -o $@ $(OBJS)
	@echo "  LD    $@"

static: $(STATIC_LIB)

test: static
	@$(MAKE) --no-print-directory -C test unit

test-%: static
	@$(MAKE) --no-print-directory -C test unit SUITE=$*

shared: $(SHARED_LIB)

line:
	@$(PYTHON) $(SCRIPTDIR)/linecount.py

clang:
	@$(MAKE) clean
	@bear -- $(MAKE) all

docker-image:
	@docker build -t $(DOCKER_IMAGE) \
		--build-arg UID=$$(id -u) --build-arg GID=$$(id -g) - < Dockerfile

docker: docker-image
	@docker run --rm -it \
		--hostname $(DOCKER_IMAGE) \
		--cap-add=SYS_PTRACE --security-opt seccomp=unconfined \
		-v "$(CURDIR)":/qds -w /qds $(DOCKER_IMAGE)

DOCDIR  := docs
DOCOUT  := build/docs
DOCVENV := .venv
DOCPORT ?= 8000

$(DOCVENV)/.stamp: $(DOCDIR)/requirements.txt
	@$(PYTHON) -m venv $(DOCVENV)
	@$(DOCVENV)/bin/pip install -q --disable-pip-version-check -r $<
	@touch $@

doc-html: $(DOCVENV)/.stamp
	@$(DOCVENV)/bin/sphinx-build -q -W -b html $(DOCDIR) $(DOCOUT)
	@echo "  DOC   $(DOCOUT)/index.html"

doc-check:
	@$(PYTHON) $(SCRIPTDIR)/doccheck.py

doc: $(DOCVENV)/.stamp
	@$(DOCVENV)/bin/sphinx-autobuild -q -W -b html --port $(DOCPORT) \
		--open-browser --watch $(INCDIR) $(DOCDIR) $(DOCOUT)

clean:
	@rm -rf build


version:
	@echo "$(LIB_NAME) v$(VERSION_MAJOR).$(VERSION_MINOR).$(VERSION_PATCH)"

help:
	@echo "$(LIB_NAME) - A minimal, modern data structure library in C v$(VERSION_MAJOR).$(VERSION_MINOR).$(VERSION_PATCH)"
	@echo "Copyright (C) 2026 - 2027 Yixiang Qiu. All rights reserved."
	@echo ""
	@echo "USAGE:"
	@echo "    make all                 - build static and shared libraries"
	@echo "    make static              - build lib$(LIB_NAME).a"
	@echo "    make shared              - build lib$(LIB_NAME).$(SHLIB_EXT)"
	@echo "    make DEBUG=1 <target>    - build with -O0 -g3 and sanitizers ($(SAN))"
	@echo "    make DEBUG=1 SAN=thread  - build with ThreadSanitizer"
	@echo "    make test                - build and run all unit tests"
	@echo "    make test-<module>       - run one module's unit tests (e.g. make test-vector)"
	@echo "    make docker              - build image and open a shell with the repo mounted"
	@echo "    make doc                 - build docs and serve them at localhost:$(DOCPORT)"
	@echo "    make doc-html            - build docs into $(DOCOUT)"
	@echo "    make doc-check           - check every public qds_* symbol is documented"
	@echo ""
	@echo "    make clean               - clean the build directory"
	@echo "    make help                - show this help message"
	@echo "    make clang               - generate compile_commands.json"
	@echo "    make line                - count source and header lines"
	@echo "    make version             - show the version of the library"
	@echo ""
