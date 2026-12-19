slist
=====

``#include <qds/slist.h>``

Singly linked list of ``void *`` elements. Same semantics as C++
``std::forward_list``, without splice and unique, plus an O(1) size.
NULL-terminated, with a before-begin node stored inside :c:struct:`qds_slist`.
No tail pointer: there is no push to or access at the back.

Element ownership is set by two callbacks given to :c:func:`qds_slist_init`:

- ``dup``: if set, insert and push store ``dup(data)`` and the caller keeps
  ``data``. A ``NULL`` return is an allocation failure. If ``dup`` is ``NULL``,
  the list stores ``data`` itself and takes ownership of it.
- ``free``: if set, called on each element the list destroys (``del_after``
  and ``pop_front`` without ``store``, ``del_if``, ``clear``, ``free``).
  If ``NULL``, elements are never freed by the list.

Notes:

- ``del_after`` and ``pop_front`` with a non-``NULL`` ``store`` hand the
  element to the caller: ``free`` is not called.
- Node memory comes from the allocator. Node pointers stay valid until their
  node is removed. No operation (sort, merge and reverse included) moves or
  invalidates other nodes.
- No node points back into :c:struct:`qds_slist`, so it may be moved with
  ``memcpy``. A held :c:macro:`qds_slist_before_begin` pointer then refers to
  the old location.
- With ``dup`` unset, inserting a pointer the list already owns is undefined
  behavior (it would be freed twice).

Types
-----

.. c:struct:: qds_slist_node

   List node. Fields are private. Use the accessors.

.. c:struct:: qds_slist

   List handle. Allocated by the caller. Fields are private. Use the accessors.

Accessors
---------

Unchecked macros. Each may evaluate its arguments more than once.

.. c:macro:: qds_slist_size(slist)

   Number of elements.

   **Complexity:** O(1).

.. c:macro:: qds_slist_empty(slist)

   Nonzero if ``slist`` has no elements.

   **Complexity:** O(1).

.. c:macro:: qds_slist_allocator(slist)

   Allocator in use.

   **Complexity:** O(1).

.. c:macro:: qds_slist_front(slist)

   First element (``void *``). Requires a non-empty list.

   **Complexity:** O(1).

Iteration
---------

Unchecked macros. Positions are node pointers. The end is ``NULL``.

.. c:macro:: qds_slist_before_begin(slist)

   Position before the first node, for :c:func:`qds_slist_insert_after` and
   :c:func:`qds_slist_del_after`. Its ``next`` is the first node. Must not be
   used with :c:macro:`qds_slist_data`.

   **Complexity:** O(1).

.. c:macro:: qds_slist_begin(slist)

   First node, or ``NULL`` if empty.

   **Complexity:** O(1).

.. c:macro:: qds_slist_next(node)

   Following node, or ``NULL`` after the last.

   **Complexity:** O(1).

.. c:macro:: qds_slist_data(node)

   Element stored in ``node`` (``void *``).

   **Complexity:** O(1).

.. c:macro:: qds_slist_foreach(node, slist)

   ``for`` loop over every node, front to back. ``node`` is a
   ``struct qds_slist_node *`` variable. Removing ``node`` inside the loop is
   undefined behavior.

   **Complexity:** O(n) for the whole loop.

Lifetime
--------

.. c:function:: void qds_slist_init(struct qds_slist *slist, void *(*dup_fn)(const void *data), void (*free_fn)(void *data), const struct qds_allocator *allocator)

   Initialize an empty list. Allocates nothing. ``dup_fn`` and ``free_fn`` may
   be ``NULL``. ``allocator`` may be ``NULL`` for :c:var:`qds_allocator_libc`.

   **Complexity:** O(1).

.. c:function:: void qds_slist_free(struct qds_slist *slist)

   Call ``free`` on every element and release every node. ``slist`` may be
   initialized again. ``NULL`` is a no-op.

   **Complexity:** O(n).

Modifiers
---------

.. c:function:: void qds_slist_clear(struct qds_slist *slist)

   Call ``free`` on every element and release every node. The list stays
   initialized and empty.

   **Complexity:** O(n).

.. c:function:: int qds_slist_insert_after(struct qds_slist *slist, struct qds_slist_node *pos, void *data)

   Insert ``data`` after ``pos``. ``pos`` is a node of ``slist`` or
   ``qds_slist_before_begin(slist)`` (prepends).

   **Returns:** 0, or ``-ENOMEM`` if the node allocation fails or ``dup``
   returns ``NULL``. On error the list is unchanged and ``data`` stays owned
   by the caller.

   **Complexity:** O(1).

.. c:function:: int qds_slist_del_after(struct qds_slist *slist, struct qds_slist_node *pos, void **store)

   Remove the node after ``pos``. If ``store`` is not ``NULL``, the element is
   written to ``*store`` and owned by the caller. Otherwise ``free`` is called
   on it. ``pos`` is a node of ``slist`` or ``qds_slist_before_begin(slist)``.

   **Returns:** 0, or ``-ENOENT`` if ``pos`` is the last node or the list is
   empty (``store`` untouched).

   **Complexity:** O(1).

.. c:function:: int qds_slist_push_front(struct qds_slist *slist, void *data)

   Prepend ``data``. Same as ``insert_after`` at ``before_begin``.

   **Returns:** 0, or ``-ENOMEM`` (as :c:func:`qds_slist_insert_after`).

   **Complexity:** O(1).

.. c:function:: int qds_slist_pop_front(struct qds_slist *slist, void **store)

   Remove the first element. ``store`` as in :c:func:`qds_slist_del_after`.

   **Returns:** 0, or ``-ENOENT`` if empty (``store`` untouched).

   **Complexity:** O(1).

.. c:function:: size_t qds_slist_del_if(struct qds_slist *slist, int (*pred)(const void *data, void *ctx), void *ctx)

   Remove every element for which ``pred(data, ctx)`` is nonzero, calling
   ``free`` on each. ``pred`` is called once per element, front to back.
   The order of the rest is kept. ``ctx`` is passed through to ``pred`` and may
   be ``NULL``.

   **Returns:** number of elements removed.

   **Complexity:** O(n).

Operations
----------

.. c:function:: void qds_slist_sort(struct qds_slist *slist, int (*cmp)(const void *, const void *))

   Sort elements by ``cmp``. Stable. ``cmp`` receives the stored elements
   themselves (not pointers to them) and returns <0, 0 or >0 as for ``qsort``.
   Nodes are relinked, not copied: node pointers stay valid and keep their
   element. Allocates nothing.

   **Complexity:** O(n log n).

.. c:function:: void qds_slist_merge(struct qds_slist *slist, struct qds_slist *other, int (*cmp)(const void *, const void *))

   Move every node of ``other`` into ``slist``, both sorted by ``cmp``. The
   result is sorted. On equal elements, those from ``slist`` come first.
   ``other`` is left empty. No-op if ``slist == other``. Nodes are relinked,
   not copied: no allocation, no ``dup`` or ``free`` calls, and node pointers
   from ``other`` stay valid, now in ``slist``.

   Both lists must use the same allocator, else undefined behavior. Moved
   elements are later destroyed by the ``free`` of ``slist``. If either list is
   not sorted, the order of the result is unspecified.

   **Complexity:** O(size(slist) + size(other)).

.. c:function:: void qds_slist_reverse(struct qds_slist *slist)

   Reverse the order of elements. Nodes are relinked: node pointers stay
   valid. Allocates nothing.

   **Complexity:** O(n).

Example
-------

.. code-block:: c

   static void *dup_str(const void *s) { return strdup(s); }

   struct qds_slist l;
   struct qds_slist_node *n;
   qds_slist_init(&l, dup_str, free, NULL);

   qds_slist_push_front(&l, "c");
   qds_slist_push_front(&l, "a");                  /* a c */
   qds_slist_insert_after(&l, qds_slist_begin(&l), "b");   /* a b c */

   qds_slist_foreach(n, &l)
       puts(qds_slist_data(n));

   qds_slist_del_after(&l, qds_slist_before_begin(&l), NULL);   /* b c */

   qds_slist_free(&l);
