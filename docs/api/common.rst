common
======

``#include <qds/common.h>``

Allocator interface shared by all containers, and generic memory utilities.

Types
-----

.. c:struct:: qds_allocator

   Allocation hooks. Same semantics as the libc functions, plus ``ctx``.

   .. c:member:: void *ctx

      Passed to every hook.

   .. c:member:: void *(*alloc)(void *ctx, size_t size)
   .. c:member:: void *(*realloc)(void *ctx, void *ptr, size_t size)
   .. c:member:: void (*free)(void *ctx, void *ptr)
   .. c:member:: void *(*aligned_alloc)(void *ctx, size_t alignment, size_t size)

      ``alignment`` must be valid and ``size`` a multiple of it.

Variables
---------

.. c:var:: const struct qds_allocator qds_allocator_libc

   Default allocator: ``malloc``, ``realloc``, ``free``, ``aligned_alloc``.
   Used when a container's ``init`` receives ``NULL``.

Utilities
---------

.. c:function:: void qds_swap(void *lhs, void *rhs, size_t sz)

   Swap the ``sz`` bytes at ``lhs`` and ``rhs``.
   ``lhs == rhs`` and ``sz == 0`` do nothing.
   Partially overlapping regions are undefined behavior.

   **Complexity:** O(sz).

.. c:function:: void qds_reverse(void *buf, size_t len, size_t sz)

   Reverse the order of ``len`` elements of ``sz`` bytes each in ``buf``.
   ``len <= 1`` and ``sz == 0`` do nothing, and ``buf`` may then be ``NULL``.

   **Complexity:** O(len * sz).
