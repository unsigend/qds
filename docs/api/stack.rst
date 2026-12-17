stack
=====

``#include <qds/stack.h>``

LIFO adapter over :c:struct:`qds_vec`. Same semantics as C++ ``std::stack``.
Elements are plain values copied in with ``memcpy``.

Any call that reallocates invalidates element pointers.

Types
-----

.. c:struct:: qds_stack

   Stack handle. Allocated by the caller. Fields are private; use the accessors.

Accessors
---------

Unchecked macros. Each may evaluate ``stack`` more than once.

.. c:macro:: qds_stack_size(stack)

   Number of elements.

   **Complexity:** O(1).

.. c:macro:: qds_stack_empty(stack)

   Nonzero if ``stack`` has no elements.

   **Complexity:** O(1).

.. c:macro:: qds_stack_allocator(stack)

   Allocator in use.

   **Complexity:** O(1).

.. c:macro:: qds_stack_top(stack)

   Pointer (``void *``) to the top element. Requires a non-empty stack.

   **Complexity:** O(1).

Lifetime
--------

.. c:function:: int qds_stack_init(struct qds_stack *stack, size_t elem_size, const struct qds_allocator *allocator)

   Initialize an empty stack. Allocates nothing.
   ``allocator`` may be ``NULL`` for :c:var:`qds_allocator_libc`.

   **Returns:** 0, or ``-EINVAL`` if ``elem_size`` is 0.

   **Complexity:** O(1).

.. c:function:: void qds_stack_free(struct qds_stack *stack)

   Release the buffer. ``stack`` may be initialized again.

   **Complexity:** O(1).

Modifiers
---------

.. c:function:: int qds_stack_push(struct qds_stack *stack, const void *data)

   Push a copy of ``data``. ``data`` may point into the stack.

   **Returns:** 0, or ``-ENOMEM``.

   **Complexity:** amortized O(1).

.. c:function:: int qds_stack_push_range(struct qds_stack *stack, const void *data, size_t n)

   Push ``n`` elements from ``data`` in order; ``data[n - 1]`` ends on top.
   If ``n`` is 0, does nothing and ``data`` may be ``NULL``.
   ``data`` must not point into the stack (undefined behavior).

   **Returns:** 0, or ``-ENOMEM`` (stack unchanged).

   **Complexity:** amortized O(n).

.. c:function:: int qds_stack_pop(struct qds_stack *stack, void *store)

   Remove the top element and copy it to ``store``.
   ``store`` may be ``NULL`` to discard it.

   **Returns:** 0, or ``-ENOENT`` if empty (``store`` untouched).

   **Complexity:** O(1).

.. c:function:: void qds_stack_clear(struct qds_stack *stack)

   Remove all elements. Capacity is kept.

   **Complexity:** O(1).

Example
-------

.. code-block:: c

   struct qds_stack s;
   qds_stack_init(&s, sizeof(int), NULL);

   for (int i = 0; i < 3; i++)
       qds_stack_push(&s, &i);

   int top;
   qds_stack_pop(&s, &top);   /* top == 2 */

   qds_stack_free(&s);
