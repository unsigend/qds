vector
======

``#include <qds/vector.h>``

Dynamic array of fixed-size elements. Same semantics as C++ ``std::vector``.
Elements are plain values copied in with ``memcpy``. Capacity grows by 2x.

Any call that reallocates invalidates element pointers. Source pointers passed
to ``insert`` and ``push`` may point into the vector itself.

Types
-----

.. c:struct:: qds_vec

   Vector handle. Allocated by the caller. Fields are private; use the accessors.

Accessors
---------

Unchecked macros. Each may evaluate ``vec`` more than once.

.. c:macro:: qds_vec_size(vec)

   Number of elements.

   **Complexity:** O(1).

.. c:macro:: qds_vec_cap(vec)

   Capacity in elements.

   **Complexity:** O(1).

.. c:macro:: qds_vec_elem_size(vec)

   Element size in bytes.

   **Complexity:** O(1).

.. c:macro:: qds_vec_allocator(vec)

   Allocator in use.

   **Complexity:** O(1).

.. c:macro:: qds_vec_empty(vec)

   Nonzero if ``vec`` has no elements.

   **Complexity:** O(1).

.. c:macro:: qds_vec_data(vec)

   Pointer to the first element. ``NULL`` if nothing is allocated.

   **Complexity:** O(1).

.. c:macro:: qds_vec_at(vec, idx)

   Pointer (``void *``) to element ``idx``. Requires ``idx < size``.

   **Complexity:** O(1).

.. c:macro:: qds_vec_front(vec)

   Pointer to the first element. Requires a non-empty vector.

   **Complexity:** O(1).

.. c:macro:: qds_vec_back(vec)

   Pointer to the last element. Requires a non-empty vector.

   **Complexity:** O(1).

Lifetime
--------

.. c:function:: int qds_vec_init(struct qds_vec *vec, size_t elem_size, const struct qds_allocator *allocator)

   Initialize an empty vector. Allocates nothing.
   ``allocator`` may be ``NULL`` for :c:var:`qds_allocator_libc`.

   **Returns:** 0, or ``-EINVAL`` if ``elem_size`` is 0.

   **Complexity:** O(1).

.. c:function:: void qds_vec_free(struct qds_vec *vec)

   Release the buffer. ``vec`` may be initialized again.

   **Complexity:** O(1).

Capacity
--------

.. c:function:: int qds_vec_reserve(struct qds_vec *vec, size_t cap)

   Grow capacity to at least ``cap`` elements. Never shrinks.

   **Returns:** 0, or ``-ENOMEM``.

   **Complexity:** O(size) if it reallocates, else O(1).

.. c:function:: void qds_vec_shrink_to_fit(struct qds_vec *vec)

   Request capacity be reduced to size. Non-binding; unchanged on failure.

   **Complexity:** O(size).

Modifiers
---------

.. c:function:: void qds_vec_clear(struct qds_vec *vec)

   Remove all elements. Capacity is kept.

   **Complexity:** O(1).

.. c:function:: int qds_vec_insert(struct qds_vec *vec, size_t idx, const void *data)

   Insert a copy of ``data`` before position ``idx``. ``idx == size`` appends.

   **Returns:** 0, ``-ERANGE`` if ``idx > size``, or ``-ENOMEM``.

   **Complexity:** O(size - idx), amortized.

.. c:function:: int qds_vec_insert_range(struct qds_vec *vec, size_t idx, const void *data, size_t n)

   Insert ``n`` elements from ``data`` before position ``idx``.
   If ``n`` is 0, does nothing and ``data`` may be ``NULL``.

   **Returns:** 0, ``-ERANGE`` if ``idx > size``, or ``-ENOMEM``.

   **Complexity:** O(n + size - idx), amortized.

.. c:function:: int qds_vec_del(struct qds_vec *vec, size_t idx)

   Remove element ``idx``. Later elements shift down; order is kept.

   **Returns:** 0, ``-ENOENT`` if empty, or ``-ERANGE`` if ``idx >= size``.

   **Complexity:** O(size - idx).

.. c:function:: int qds_vec_push(struct qds_vec *vec, const void *data)

   Append a copy of ``data``.

   **Returns:** 0, or ``-ENOMEM``.

   **Complexity:** amortized O(1).

.. c:function:: int qds_vec_push_range(struct qds_vec *vec, const void *data, size_t n)

   Append ``n`` elements from ``data``.
   If ``n`` is 0, does nothing and ``data`` may be ``NULL``.

   **Returns:** 0, or ``-ENOMEM``.

   **Complexity:** amortized O(n).

.. c:function:: int qds_vec_pop(struct qds_vec *vec)

   Remove the last element. Read it first with :c:macro:`qds_vec_back`.

   **Returns:** 0, or ``-ENOENT`` if empty.

   **Complexity:** O(1).

Example
-------

.. code-block:: c

   struct qds_vec v;
   qds_vec_init(&v, sizeof(int), NULL);

   for (int i = 0; i < 10; i++)
       qds_vec_push(&v, &i);

   int last = *(int *)qds_vec_back(&v);   /* 9 */
   qds_vec_pop(&v);

   qds_vec_free(&v);
