qds
===

A minimal, modern data structure library in C.

qds is a collection of data structures in plain C17, built around a small,
consistent API.

Version |release| · `Source on GitHub <https://github.com/unsigend/qds>`_

.. toctree::
   :hidden:
   :caption: API

   api/common
   api/vector
   api/stack
   api/deque
   api/queue
   api/list
   api/slist
   api/string

Features
--------

- Minimal: plain C17, no dependencies beyond libc.
- Efficient: cache-friendly layouts and low overhead.
- Consistent API: one naming scheme, ``init`` / ``free`` lifetime, negative
  errno error codes.
- Safe failure: a failed call leaves the structure unchanged.
- Pluggable allocator.
- Static and shared library builds.

Modules
-------

.. list-table::
   :header-rows: 1
   :widths: 20 30 50

   * - Module
     - Header
     - Description
   * - :doc:`common <api/common>`
     - ``<qds/common.h>``
     - Allocator interface, swap and reverse utilities
   * - :doc:`vector <api/vector>`
     - ``<qds/vector.h>``
     - Dynamic array
   * - :doc:`stack <api/stack>`
     - ``<qds/stack.h>``
     - LIFO adapter over vector
   * - :doc:`deque <api/deque>`
     - ``<qds/deque.h>``
     - Double-ended queue (ring buffer)
   * - :doc:`queue <api/queue>`
     - ``<qds/queue.h>``
     - FIFO adapter over deque
   * - :doc:`list <api/list>`
     - ``<qds/list.h>``
     - Doubly linked list (owns its elements)
   * - :doc:`slist <api/slist>`
     - ``<qds/slist.h>``
     - Singly linked list (owns its elements)
   * - :doc:`string <api/string>`
     - ``<qds/string.h>``
     - Binary-safe dynamic string (sds-style)

Build
-----

Requires a C17 compiler (Clang or GCC) and GNU Make. Python 3 is needed only
for the docs.

.. code-block:: sh

   make all            # static and shared library
   make DEBUG=1 all    # -O0 -g3 with ASan and UBSan

Output goes to ``build/<os>/lib``: ``libqds.a`` and ``libqds.so`` (Linux) or
``libqds.dylib`` (macOS).

Testing
-------

Unit tests live in ``test/unit/``, one ``<module>.c`` per module, using the
bundled ``utest`` framework.

.. code-block:: sh

   make test                 # all unit tests
   make test-vector          # one module
   make DEBUG=1 test         # with ASan and UBSan

Make targets
------------

.. list-table::
   :header-rows: 1
   :widths: 35 65

   * - Target
     - Description
   * - ``make all``
     - Build static and shared libraries
   * - ``make static``
     - Build ``libqds.a``
   * - ``make shared``
     - Build ``libqds.so`` / ``libqds.dylib``
   * - ``make DEBUG=1 <target>``
     - Build with ``-O0 -g3`` and sanitizers (``SAN=address,undefined``)
   * - ``make DEBUG=1 SAN=thread``
     - Build with ThreadSanitizer
   * - ``make test``
     - Build and run all unit tests
   * - ``make test-<module>``
     - Run one module's unit tests, e.g. ``make test-vector``
   * - ``make doc``
     - Build docs and serve them at ``localhost:8000`` with live reload
   * - ``make doc-html``
     - Build docs into ``build/docs``
   * - ``make doc-check``
     - Check every public ``qds_*`` symbol is documented
   * - ``make docker``
     - Build the image and open a shell with the repo mounted
   * - ``make clang``
     - Generate ``compile_commands.json``
   * - ``make line``
     - Count source and header lines
   * - ``make clean``
     - Remove ``build/``
   * - ``make version``
     - Print the library version

Conventions
-----------

- Failing functions return ``0`` or a negative errno: ``-ENOMEM``,
  ``-EINVAL``, ``-ENOENT``, ``-ERANGE``.
- The caller owns the container struct; ``init`` and ``free`` manage its
  memory.
- Unchecked accessors have preconditions. Violating them is undefined behavior.
- Containers are not thread-safe unless documented otherwise.

License
-------

Copyright © 2026 - 2027 Yixiang Qiu.

Released under the `GNU General Public License v3.0 or later
<https://github.com/unsigend/qds/blob/main/LICENSE>`_.
