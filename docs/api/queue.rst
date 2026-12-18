queue
=====

``#include <qds/queue.h>``

FIFO adapter over :c:struct:`qds_deque`. Same semantics as C++ ``std::queue``.
Elements are plain values copied in with ``memcpy``.

Any call that reallocates invalidates element pointers.
Source pointers (``data``) must not point into the queue; undefined behavior.

Types
-----

.. c:struct:: qds_queue

   Queue handle. Allocated by the caller. Fields are private; use the accessors.

Accessors
---------

Unchecked macros. Each may evaluate ``queue`` more than once.

.. c:macro:: qds_queue_size(queue)

   Number of elements.

   **Complexity:** O(1).

.. c:macro:: qds_queue_empty(queue)

   Nonzero if ``queue`` has no elements.

   **Complexity:** O(1).

.. c:macro:: qds_queue_allocator(queue)

   Allocator in use.

   **Complexity:** O(1).

.. c:macro:: qds_queue_front(queue)

   Pointer (``void *``) to the front element, the next to be popped.
   Requires a non-empty queue.

   **Complexity:** O(1).

.. c:macro:: qds_queue_back(queue)

   Pointer (``void *``) to the back element, the last pushed.
   Requires a non-empty queue.

   **Complexity:** O(1).

Lifetime
--------

.. c:function:: int qds_queue_init(struct qds_queue *queue, size_t elem_size, const struct qds_allocator *allocator)

   Initialize an empty queue. Allocates nothing.
   ``allocator`` may be ``NULL`` for :c:var:`qds_allocator_libc`.

   **Returns:** 0, or ``-EINVAL`` if ``elem_size`` is 0.

   **Complexity:** O(1).

.. c:function:: void qds_queue_free(struct qds_queue *queue)

   Release the buffer. ``queue`` may be initialized again. ``NULL`` is a no-op.

   **Complexity:** O(1).

Modifiers
---------

.. c:function:: int qds_queue_push(struct qds_queue *queue, const void *data)

   Push a copy of ``data`` at the back.

   **Returns:** 0, or ``-ENOMEM`` (queue unchanged).

   **Complexity:** amortized O(1).

.. c:function:: int qds_queue_push_range(struct qds_queue *queue, const void *data, size_t n)

   Push ``n`` elements from ``data`` at the back, in order; ``data[0]`` is
   popped first. If ``n`` is 0, does nothing and ``data`` may be ``NULL``.

   **Returns:** 0, or ``-ENOMEM`` (queue unchanged).

   **Complexity:** amortized O(n).

.. c:function:: int qds_queue_pop(struct qds_queue *queue, void *store)

   Remove the front element and copy it to ``store``.
   ``store`` may be ``NULL`` to discard it.

   **Returns:** 0, or ``-ENOENT`` if empty (``store`` untouched).

   **Complexity:** O(1).

.. c:function:: void qds_queue_clear(struct qds_queue *queue)

   Remove all elements. Capacity is kept.

   **Complexity:** O(1).

Example
-------

.. code-block:: c

   struct qds_queue q;
   qds_queue_init(&q, sizeof(int), NULL);

   for (int i = 0; i < 3; i++)
       qds_queue_push(&q, &i);

   int x;
   qds_queue_pop(&q, &x);   /* x == 0 */

   qds_queue_free(&q);
