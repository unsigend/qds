deque
=====

``#include <qds/deque.h>``

Double-ended queue of fixed-size elements, stored in a ring buffer.
Same semantics as C++ ``std::deque``. Elements are plain values copied in
with ``memcpy``. Capacity is 0 or a power of two and grows by 2x.

Storage is not contiguous: there is no ``data`` accessor.
Source pointers (``data``) must not point into the deque; undefined behavior.

Calls that reallocate invalidate all element pointers. ``insert``,
``insert_range``, ``del`` and ``sort`` move elements; pointers into the deque
no longer refer to the same values.
The byte size (``capacity * elem_size``) must not exceed ``SIZE_MAX``;
overflow is undefined behavior and not checked.

Types
-----

.. c:struct:: qds_deque

   Deque handle. Allocated by the caller. Fields are private; use the accessors.

Accessors
---------

Unchecked macros. Each may evaluate ``deque`` more than once.

.. c:macro:: qds_deque_size(deque)

   Number of elements.

   **Complexity:** O(1).

.. c:macro:: qds_deque_cap(deque)

   Capacity in elements: 0 or a power of two.

   **Complexity:** O(1).

.. c:macro:: qds_deque_elem_size(deque)

   Element size in bytes.

   **Complexity:** O(1).

.. c:macro:: qds_deque_allocator(deque)

   Allocator in use.

   **Complexity:** O(1).

.. c:macro:: qds_deque_empty(deque)

   Nonzero if ``deque`` has no elements.

   **Complexity:** O(1).

.. c:macro:: qds_deque_at(deque, idx)

   Pointer (``void *``) to element ``idx``, counted from the front.
   Requires ``idx < size``.

   **Complexity:** O(1).

.. c:macro:: qds_deque_front(deque)

   Pointer to the first element. Requires a non-empty deque.

   **Complexity:** O(1).

.. c:macro:: qds_deque_back(deque)

   Pointer to the last element. Requires a non-empty deque.

   **Complexity:** O(1).

Lifetime
--------

.. c:function:: int qds_deque_init(struct qds_deque *deque, size_t elem_size, const struct qds_allocator *allocator)

   Initialize an empty deque. Allocates nothing.
   ``allocator`` may be ``NULL`` for :c:var:`qds_allocator_libc`.

   **Returns:** 0, or ``-EINVAL`` if ``elem_size`` is 0.

   **Complexity:** O(1).

.. c:function:: void qds_deque_free(struct qds_deque *deque)

   Release the buffer. ``deque`` may be initialized again. ``NULL`` is a no-op.

   **Complexity:** O(1).

Capacity
--------

.. c:function:: int qds_deque_reserve(struct qds_deque *deque, size_t cap)

   Grow capacity to at least ``cap`` elements, rounded up to a power of two.
   Never shrinks.

   **Returns:** 0, or ``-ENOMEM`` (deque unchanged).

   **Complexity:** O(size) if it reallocates, else O(1).

.. c:function:: void qds_deque_shrink_to_fit(struct qds_deque *deque)

   Request capacity be reduced to the smallest power of two not below size.
   Non-binding. Elements may be moved even if it fails; their order is kept.

   **Complexity:** O(size).

Modifiers
---------

.. c:function:: void qds_deque_clear(struct qds_deque *deque)

   Remove all elements. Capacity is kept.

   **Complexity:** O(1).

.. c:function:: int qds_deque_insert(struct qds_deque *deque, size_t idx, const void *data)

   Insert a copy of ``data`` before position ``idx``. ``idx == size`` appends.
   Shifts the shorter side.

   **Returns:** 0, ``-ERANGE`` if ``idx > size``, or ``-ENOMEM``
   (deque unchanged on error).

   **Complexity:** O(min(idx, size - idx)), amortized.

.. c:function:: int qds_deque_insert_range(struct qds_deque *deque, size_t idx, const void *data, size_t n)

   Insert ``n`` elements from ``data`` before position ``idx``, in order.
   If ``n`` is 0, does nothing and ``data`` may be ``NULL``.

   **Returns:** 0, ``-ERANGE`` if ``idx > size``, or ``-ENOMEM``
   (deque unchanged on error).

   **Complexity:** O(n + min(idx, size - idx)), amortized.

.. c:function:: int qds_deque_del(struct qds_deque *deque, size_t idx, void *store)

   Remove element ``idx`` and copy it to ``store``. ``store`` may be ``NULL``
   to discard it. Shifts the shorter side; order is kept.

   **Returns:** 0, ``-ENOENT`` if empty, or ``-ERANGE`` if ``idx >= size``
   (``store`` untouched on error).

   **Complexity:** O(min(idx, size - idx)).

.. c:function:: int qds_deque_push_back(struct qds_deque *deque, const void *data)

   Append a copy of ``data``.

   **Returns:** 0, or ``-ENOMEM`` (deque unchanged).

   **Complexity:** amortized O(1).

.. c:function:: int qds_deque_push_back_range(struct qds_deque *deque, const void *data, size_t n)

   Append ``n`` elements from ``data``, in order: ``data[n - 1]`` ends at the back.
   If ``n`` is 0, does nothing and ``data`` may be ``NULL``.

   **Returns:** 0, or ``-ENOMEM`` (deque unchanged).

   **Complexity:** amortized O(n).

.. c:function:: int qds_deque_push_front(struct qds_deque *deque, const void *data)

   Prepend a copy of ``data``.

   **Returns:** 0, or ``-ENOMEM`` (deque unchanged).

   **Complexity:** amortized O(1).

.. c:function:: int qds_deque_push_front_range(struct qds_deque *deque, const void *data, size_t n)

   Prepend ``n`` elements from ``data``, in order (not reversed):
   ``data[0]`` ends at the front. If ``n`` is 0, does nothing and ``data``
   may be ``NULL``.

   **Returns:** 0, or ``-ENOMEM`` (deque unchanged).

   **Complexity:** amortized O(n).

.. c:function:: int qds_deque_pop_back(struct qds_deque *deque, void *store)

   Remove the last element and copy it to ``store``.
   ``store`` may be ``NULL`` to discard it.

   **Returns:** 0, or ``-ENOENT`` if empty (``store`` untouched).

   **Complexity:** O(1).

.. c:function:: int qds_deque_pop_front(struct qds_deque *deque, void *store)

   Remove the first element and copy it to ``store``.
   ``store`` may be ``NULL`` to discard it.

   **Returns:** 0, or ``-ENOENT`` if empty (``store`` untouched).

   **Complexity:** O(1).

Operations
----------

.. c:function:: void qds_deque_sort(struct qds_deque *deque, int (*cmp)(const void *, const void *))

   Sort elements in place by ``cmp`` (as ``qsort``). Not stable.
   If the elements wrap around the buffer end, they are first rotated to be
   contiguous. No-op on an empty deque.

   **Complexity:** O(n log n) typical, plus O(cap) to rotate if wrapped.

Example
-------

.. code-block:: c

   struct qds_deque d;
   qds_deque_init(&d, sizeof(int), NULL);

   for (int i = 0; i < 3; i++) {
       qds_deque_push_back(&d, &i);    /* ... 0 1 2 */
       qds_deque_push_front(&d, &i);   /* 2 1 0 ... */
   }

   int x;
   qds_deque_pop_front(&d, &x);   /* x == 2 */
   qds_deque_pop_back(&d, &x);    /* x == 2 */

   qds_deque_free(&d);
