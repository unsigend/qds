list
====

``#include <qds/list.h>``

Doubly linked list of ``void *`` elements. Same semantics as C++ ``std::list``,
without splice and unique. Circular, with a sentinel
node stored inside :c:struct:`qds_list`.

Element ownership is set by two callbacks given to :c:func:`qds_list_init`:

- ``dup``: if set, insert and push store ``dup(data)`` and the caller keeps
  ``data``. A ``NULL`` return is an allocation failure. If ``dup`` is ``NULL``,
  the list stores ``data`` itself and takes ownership of it.
- ``free``: if set, called on each element the list destroys (``del`` and
  ``pop`` without ``store``, ``clear``, ``free``). If ``NULL``, elements are
  never freed by the list.

Notes:

- ``del`` and ``pop`` with a non-``NULL`` ``store`` hand the element to the
  caller: ``free`` is not called.
- Node memory comes from the allocator. Node pointers stay valid until their
  node is removed. No operation (sort, merge and reverse included) moves or
  invalidates other nodes.
- The list points into itself. Copying or moving a :c:struct:`qds_list` after
  :c:func:`qds_list_init` is undefined behavior.
- With ``dup`` unset, inserting a pointer the list already owns is undefined
  behavior (it would be freed twice).

Types
-----

.. c:struct:: qds_list_node

   List node. Fields are private. Use the accessors.

.. c:struct:: qds_list

   List handle. Allocated by the caller. Fields are private. Use the accessors.

Accessors
---------

Unchecked macros. Each may evaluate its arguments more than once.

.. c:macro:: qds_list_size(list)

   Number of elements.

   **Complexity:** O(1).

.. c:macro:: qds_list_empty(list)

   Nonzero if ``list`` has no elements.

   **Complexity:** O(1).

.. c:macro:: qds_list_allocator(list)

   Allocator in use.

   **Complexity:** O(1).

.. c:macro:: qds_list_front(list)

   First element (``void *``). Requires a non-empty list.

   **Complexity:** O(1).

.. c:macro:: qds_list_back(list)

   Last element (``void *``). Requires a non-empty list.

   **Complexity:** O(1).

Iteration
---------

Unchecked macros. Positions are node pointers. The end position is the
sentinel. The list is circular: ``next`` of the last node and ``prev`` of the
first node is the end.

.. c:macro:: qds_list_begin(list)

   First node, or ``qds_list_end(list)`` if empty.

   **Complexity:** O(1).

.. c:macro:: qds_list_end(list)

   Past-the-end position (the sentinel). Must not be dereferenced with
   :c:macro:`qds_list_data`. ``qds_list_prev(qds_list_end(list))`` is the last
   node.

   **Complexity:** O(1).

.. c:macro:: qds_list_next(node)

   Following node.

   **Complexity:** O(1).

.. c:macro:: qds_list_prev(node)

   Preceding node.

   **Complexity:** O(1).

.. c:macro:: qds_list_data(node)

   Element stored in ``node`` (``void *``). ``node`` must not be the end.

   **Complexity:** O(1).

.. c:macro:: qds_list_foreach(node, list)

   ``for`` loop over every node, front to back. ``node`` is a
   ``struct qds_list_node *`` variable. Removing ``node`` inside the loop is
   undefined behavior.

   **Complexity:** O(n) for the whole loop.

Lifetime
--------

.. c:function:: void qds_list_init(struct qds_list *list, void *(*dup_fn)(const void *data), void (*free_fn)(void *data), const struct qds_allocator *allocator)

   Initialize an empty list. Allocates nothing. ``dup_fn`` and ``free_fn`` may
   be ``NULL``. ``allocator`` may be ``NULL`` for :c:var:`qds_allocator_libc`.

   **Complexity:** O(1).

.. c:function:: void qds_list_free(struct qds_list *list)

   Call ``free`` on every element and release every node. ``list`` may be
   initialized again. ``NULL`` is a no-op.

   **Complexity:** O(n).

Modifiers
---------

.. c:function:: void qds_list_clear(struct qds_list *list)

   Call ``free`` on every element and release every node. The list stays
   initialized and empty.

   **Complexity:** O(n).

.. c:function:: int qds_list_insert(struct qds_list *list, struct qds_list_node *pos, void *data)

   Insert ``data`` before ``pos``. ``pos`` is a node of ``list`` or
   ``qds_list_end(list)`` (appends).

   **Returns:** 0, or ``-ENOMEM`` if the node allocation fails or ``dup``
   returns ``NULL``. On error the list is unchanged and ``data`` stays owned
   by the caller.

   **Complexity:** O(1).

.. c:function:: void qds_list_del(struct qds_list *list, struct qds_list_node *node, void **store)

   Remove ``node``. If ``store`` is not ``NULL``, the element is written to
   ``*store`` and owned by the caller. Otherwise ``free`` is called on it.
   ``node`` must be a node of ``list``, not the end.

   **Complexity:** O(1).

.. c:function:: int qds_list_push_back(struct qds_list *list, void *data)

   Append ``data``. Same as ``insert`` at ``qds_list_end(list)``.

   **Returns:** 0, or ``-ENOMEM`` (as :c:func:`qds_list_insert`).

   **Complexity:** O(1).

.. c:function:: int qds_list_push_front(struct qds_list *list, void *data)

   Prepend ``data``. Same as ``insert`` at ``qds_list_begin(list)``.

   **Returns:** 0, or ``-ENOMEM`` (as :c:func:`qds_list_insert`).

   **Complexity:** O(1).

.. c:function:: int qds_list_pop_back(struct qds_list *list, void **store)

   Remove the last element. ``store`` as in :c:func:`qds_list_del`.

   **Returns:** 0, or ``-ENOENT`` if empty (``store`` untouched).

   **Complexity:** O(1).

.. c:function:: int qds_list_pop_front(struct qds_list *list, void **store)

   Remove the first element. ``store`` as in :c:func:`qds_list_del`.

   **Returns:** 0, or ``-ENOENT`` if empty (``store`` untouched).

   **Complexity:** O(1).

Operations
----------

.. c:function:: void qds_list_sort(struct qds_list *list, int (*cmp)(const void *, const void *))

   Sort elements by ``cmp``. Stable. ``cmp`` receives the stored elements
   themselves (not pointers to them) and returns <0, 0 or >0 as for ``qsort``.
   Nodes are relinked, not copied: node pointers stay valid and keep their
   element. Allocates nothing.

   **Complexity:** O(n log n).

.. c:function:: void qds_list_merge(struct qds_list *list, struct qds_list *other, int (*cmp)(const void *, const void *))

   Move every node of ``other`` into ``list``, both sorted by ``cmp``. The
   result is sorted. On equal elements, those from ``list`` come first.
   ``other`` is left empty. No-op if ``list == other``. Nodes are relinked,
   not copied: no allocation, no ``dup`` or ``free`` calls, and node pointers
   from ``other`` stay valid, now in ``list``.

   Both lists must use the same allocator, else undefined behavior. Moved
   elements are later destroyed by the ``free`` of ``list``. If either list is
   not sorted, the order of the result is unspecified.

   **Complexity:** O(size(list) + size(other)).

.. c:function:: size_t qds_list_del_if(struct qds_list *list, int (*pred)(const void *data, void *ctx), void *ctx)

   Remove every element for which ``pred(data, ctx)`` is nonzero, calling
   ``free`` on each. ``pred`` is called once per element, front to back.
   The order of the rest is kept. ``ctx`` is passed through to ``pred`` and may
   be ``NULL``.

   **Returns:** number of elements removed.

   **Complexity:** O(n).

.. c:function:: void qds_list_reverse(struct qds_list *list)

   Reverse the order of elements. Nodes are relinked: node pointers stay
   valid. Allocates nothing.

   **Complexity:** O(n).

Example
-------

.. code-block:: c

   static void *dup_str(const void *s) { return strdup(s); }

   struct qds_list l;
   struct qds_list_node *n;
   qds_list_init(&l, dup_str, free, NULL);

   qds_list_push_back(&l, "b");
   qds_list_push_front(&l, "a");           /* a b */

   qds_list_foreach(n, &l)
       puts(qds_list_data(n));

   void *s;
   qds_list_pop_front(&l, &s);             /* s is "a", caller owns it */
   free(s);

   qds_list_free(&l);                      /* frees "b" */
