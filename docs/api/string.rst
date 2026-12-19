string
======

``#include <qds/string.h>``

Binary-safe dynamic string, after Redis ``sds``. The handle,
:c:type:`qds_str`, is a ``char *`` to the first byte. A header
(:c:struct:`qds_str_hdr`) sits just before it in the same allocation. The
text is always followed by a ``'\0'``, so the handle can be passed to any
function that reads a C string.

- **Binary data:** the string may contain ``'\0'`` bytes. Its length is the
  stored length, not ``strlen``. C library functions stop at the first ``'\0'``.
- **C strings:** :c:func:`qds_str_init`, :c:func:`qds_str_cat`,
  :c:func:`qds_str_cpy` and :c:func:`qds_str_trim` take C strings. Every other
  function takes bytes as ``(t, len)`` and is binary-safe. ``t`` may be
  ``NULL`` when ``len`` is 0.
- **Capacity:** ``cap`` counts bytes available for text, without the
  terminator. The buffer holds ``cap + 1`` bytes. Writing ``s[0]`` through
  ``s[cap - 1]`` is allowed. Call :c:func:`qds_str_set_len` or
  :c:func:`qds_str_update_len` afterwards.
- **Reallocation:** functions that take ``qds_str *s`` may reallocate. On
  success ``*s`` is updated and every other copy of the old pointer is
  invalid. On failure ``*s`` and the string are unchanged.
- **Growth:** an operation allocates only when the new length ``L`` exceeds
  ``cap``. It then sets ``cap`` to ``2 * L`` if ``L`` is below 1 MiB
  (1048576 bytes), else to ``L + 1 MiB``.
- **Aliasing:** a source that points into ``*s`` (``t``, a ``catfmt``
  argument, or an element of ``v`` in :c:func:`qds_str_join`) is undefined
  behavior. Size overflow is not checked (undefined behavior).
- **Allocator:** memory comes from the allocator given to
  :c:func:`qds_str_init` or :c:func:`qds_str_initlen` (``alloc``, ``realloc``
  and ``free`` only).

Types
-----

.. c:type:: qds_str

   ``char *``: a string created by :c:func:`qds_str_init`,
   :c:func:`qds_str_initlen` or :c:func:`qds_str_dup`. Passing a plain C
   string where a ``qds_str`` is expected is undefined behavior. The compiler
   does not check this: any ``char *`` converts to ``qds_str``.

   ``const qds_str`` is ``char *const``: it marks an argument the function
   does not modify, but does not make the bytes ``const``.

.. c:struct:: qds_str_hdr

   Header stored before the text. Fields are private. Use the accessors.

   The macro ``qds_str_hdr(s)`` (same name, no clash in C) returns the
   header of ``s`` as ``struct qds_str_hdr *``. Unchecked, O(1).

Accessors
---------

Unchecked macros. ``s`` must be a live :c:type:`qds_str`. Each may evaluate its
argument more than once.

.. c:macro:: qds_str_len(s)

   Length in bytes, without the terminator.

   **Complexity:** O(1).

.. c:macro:: qds_str_cap(s)

   Capacity in bytes, without the terminator.

   **Complexity:** O(1).

.. c:macro:: qds_str_avail(s)

   Free bytes: ``cap - len``.

   **Complexity:** O(1).

.. c:macro:: qds_str_empty(s)

   Nonzero if the length is 0.

   **Complexity:** O(1).

.. c:macro:: qds_str_allocator(s)

   Allocator in use.

   **Complexity:** O(1).

Lifetime
--------

.. c:function:: int qds_str_init(qds_str *s, const char *init, const struct qds_allocator *allocator)

   Create a string holding a copy of the C string ``init``. ``init`` may be
   ``NULL`` (empty string). ``allocator`` may be ``NULL`` for
   :c:var:`qds_allocator_libc`.

   **Returns:** 0, or ``-ENOMEM`` (``*s`` untouched).

   **Complexity:** O(n).

.. c:function:: int qds_str_initlen(qds_str *s, const void *init, size_t len, const struct qds_allocator *allocator)

   Create a string holding a copy of ``len`` bytes at ``init``. If ``init``
   is ``NULL``, the string is empty with capacity at least ``len``.

   **Returns:** 0, or ``-ENOMEM`` (``*s`` untouched).

   **Complexity:** O(len).

.. c:function:: int qds_str_dup(qds_str *dst, const qds_str s)

   Create a copy of ``s``, with the same allocator.

   **Returns:** 0, or ``-ENOMEM`` (``*dst`` untouched).

   **Complexity:** O(n).

.. c:function:: void qds_str_free(qds_str s)

   Release the string. ``NULL`` is a no-op.

   **Complexity:** O(1).

Capacity
--------

.. c:function:: int qds_str_reserve(qds_str *s, size_t cap)

   Grow capacity to at least ``cap`` bytes. Never shrinks. Does not allocate if
   ``cap`` is not above the current capacity.

   **Returns:** 0, or ``-ENOMEM``.

   **Complexity:** O(n) if it reallocates, else O(1).

.. c:function:: void qds_str_shrink_to_fit(qds_str *s)

   Request capacity be reduced to the length. Non-binding. Unchanged on
   failure.

   **Complexity:** O(n).

.. c:function:: void qds_str_clear(qds_str s)

   Set the length to 0. Capacity is kept.

   **Complexity:** O(1).

.. c:function:: void qds_str_set_len(qds_str s, size_t len)

   Set the length to ``len`` and write ``'\0'`` at ``s[len]``. For text
   written directly into the buffer. ``len > cap`` is undefined behavior.

   **Complexity:** O(1).

.. c:function:: void qds_str_update_len(qds_str s)

   Set the length to ``strlen(s)``. The buffer must contain a ``'\0'``
   within its ``cap + 1`` bytes.

   **Complexity:** O(n).

Modifiers
---------

In this section ``n`` is the current length and ``m`` the length of the
source.

.. c:function:: int qds_str_cat(qds_str *s, const char *t)

   Append the C string ``t``.

   **Returns:** 0, or ``-ENOMEM``.

   **Complexity:** O(m), or O(n + m) if it reallocates.

.. c:function:: int qds_str_catlen(qds_str *s, const void *t, size_t len)

   Append ``len`` bytes at ``t``. ``t`` may be ``NULL`` if ``len`` is 0.

   **Returns:** 0, or ``-ENOMEM``.

   **Complexity:** O(len), or O(n + len) if it reallocates.

.. c:function:: int qds_str_catfmt(qds_str *s, const char *fmt, ...)

   Append text formatted as by ``printf``.

   **Returns:** 0, ``-ENOMEM``, or ``-EINVAL`` if formatting fails.

   **Complexity:** O(m), or O(n + m) if it reallocates, where ``m`` is the
   output length.

.. c:function:: int qds_str_catvfmt(qds_str *s, const char *fmt, va_list ap)

   :c:func:`qds_str_catfmt` with a ``va_list``, as ``vprintf``. ``ap`` is
   indeterminate afterwards. The caller still calls ``va_end``.

   **Returns:** 0, ``-ENOMEM``, or ``-EINVAL`` if formatting fails.

   **Complexity:** as :c:func:`qds_str_catfmt`.

.. c:function:: int qds_str_cpy(qds_str *s, const char *t)

   Replace the contents with the C string ``t``. Capacity never shrinks.

   **Returns:** 0, or ``-ENOMEM``.

   **Complexity:** O(m).

.. c:function:: int qds_str_cpylen(qds_str *s, const void *t, size_t len)

   Replace the contents with ``len`` bytes at ``t``. ``t`` may be ``NULL``
   if ``len`` is 0. Capacity never shrinks.

   **Returns:** 0, or ``-ENOMEM``.

   **Complexity:** O(len).

.. c:function:: int qds_str_insert(qds_str *s, size_t pos, const void *t, size_t len)

   Insert ``len`` bytes at ``t`` before index ``pos``. ``pos == length``
   appends.

   **Returns:** 0, ``-ERANGE`` if ``pos > length``, or ``-ENOMEM``.

   **Complexity:** O(n + len).

.. c:function:: int qds_str_erase(qds_str s, size_t pos, size_t n)

   Remove the bytes ``[pos, pos + n)``. ``n`` is clamped to
   ``length - pos``. Never allocates. Capacity is kept.

   **Returns:** 0, or ``-ERANGE`` if ``pos > length`` (string unchanged).

   **Complexity:** O(length - pos).

.. c:function:: int qds_str_replace(qds_str *s, size_t pos, size_t n, const void *t, size_t len)

   Replace the bytes ``[pos, pos + n)`` with ``len`` bytes at ``t``. ``n``
   is clamped to ``length - pos``. Allocates only if the result is longer
   than ``cap``.

   **Returns:** 0, ``-ERANGE`` if ``pos > length``, or ``-ENOMEM``.

   **Complexity:** O(length + len).

.. c:function:: int qds_str_resize(qds_str *s, size_t len, char fill)

   Set the length to ``len``. When growing, new bytes are set to ``fill``.
   When shrinking, the tail is dropped and capacity is kept.

   **Returns:** 0, or ``-ENOMEM``.

   **Complexity:** O(len - length) when growing (plus O(length) if it
   reallocates), else O(1).

.. c:function:: int qds_str_substr(qds_str s, size_t pos, size_t n)

   Keep only the bytes ``[pos, pos + n)``, in place. ``n`` is clamped to
   ``len - pos``, as in C++ ``std::string::substr``. Capacity is kept.

   **Returns:** 0, or ``-ERANGE`` if ``pos > len`` (string unchanged).

   **Complexity:** O(length).

.. c:function:: void qds_str_trim(qds_str s, const char *cset)

   Remove from both ends every byte found in the C string ``cset``, in
   place. ``cset`` cannot hold ``'\0'``. Capacity is kept.

   **Complexity:** O(n * k), where ``k`` is ``strlen(cset)``.

.. c:function:: void qds_str_tolower(qds_str s)

   Convert ASCII ``A``-``Z`` to lowercase, in place. Other bytes are
   unchanged. The locale is not used.

   **Complexity:** O(n).

.. c:function:: void qds_str_toupper(qds_str s)

   Convert ASCII ``a``-``z`` to uppercase, in place, as
   :c:func:`qds_str_tolower`.

   **Complexity:** O(n).

Operations
----------

.. c:function:: int qds_str_cmp(const qds_str a, const qds_str b)

   Compare ``a`` and ``b`` bytewise as ``unsigned char`` (``memcmp``). If one
   is a prefix of the other, the shorter is smaller.

   **Returns:** <0, 0 or >0.

   **Complexity:** O(min(len(a), len(b))).

Search
------

In this section ``n`` is the length of ``s``.

.. c:macro:: QDS_STR_NPOS

   ``SIZE_MAX``. Returned by :c:func:`qds_str_find` and
   :c:func:`qds_str_rfind` when there is no match. As ``pos`` to
   :c:func:`qds_str_rfind`, it means the end.

.. c:function:: bool qds_str_starts_with(const qds_str s, const void *t, size_t len)

   True if ``s`` begins with the ``len`` bytes at ``t``. Always true for
   ``len == 0``.

   **Complexity:** O(len).

.. c:function:: bool qds_str_ends_with(const qds_str s, const void *t, size_t len)

   True if ``s`` ends with the ``len`` bytes at ``t``. Always true for
   ``len == 0``.

   **Complexity:** O(len).

.. c:function:: size_t qds_str_find(const qds_str s, size_t pos, const void *t, size_t len)

   Index of the first occurrence of the ``len`` bytes at ``t`` that starts
   at or after ``pos``, as C++ ``std::string::find``. An empty ``t`` matches
   at ``pos`` if ``pos <= n``.

   **Returns:** the index, or :c:macro:`QDS_STR_NPOS` (also if ``pos > n``).

   **Complexity:** O(n * len) worst case.

.. c:function:: size_t qds_str_rfind(const qds_str s, size_t pos, const void *t, size_t len)

   Index of the last occurrence of the ``len`` bytes at ``t`` that starts at
   or before ``pos``, as C++ ``std::string::rfind``. Pass
   :c:macro:`QDS_STR_NPOS` to search the whole string. An empty ``t``
   matches at ``min(pos, n)``.

   **Returns:** the index, or :c:macro:`QDS_STR_NPOS`.

   **Complexity:** O(n * len) worst case.

Split and join
--------------

.. c:function:: int qds_str_split(const qds_str s, const void *sep, size_t len, struct qds_vec *out)

   Split ``s`` at every occurrence of the ``len`` bytes at ``sep``, left to
   right, without overlap. Each piece is appended to ``out`` as a new
   :c:type:`qds_str` with the allocator of ``s``. ``out`` must be an
   initialized :c:struct:`qds_vec` with element size ``sizeof(qds_str)``.
   Its existing elements are kept.

   ``k`` separators give ``k + 1`` pieces. Empty pieces are kept (``",a,"``
   gives ``""``, ``"a"``, ``""``). An empty ``s`` gives no pieces. ``s`` is
   unchanged.

   The caller owns the pieces: call :c:func:`qds_str_free` on each before
   :c:func:`qds_vec_free`.

   **Returns:** 0, ``-EINVAL`` if ``len == 0`` or the element size is wrong,
   or ``-ENOMEM``. On error ``out`` holds the same elements as before (its
   capacity may have grown).

   **Complexity:** O(n * len) for the search, plus O(n) to copy.

.. c:function:: int qds_str_join(qds_str *s, const qds_str *v, size_t n, const void *sep, size_t len)

   Append ``v[0]``, ``sep``, ``v[1]``, ..., ``v[n - 1]`` to ``*s``. ``sep``
   is ``len`` bytes and may be empty. ``n == 0`` is a no-op. At most one
   allocation. To build a fresh string, start from an empty one.

   **Returns:** 0, or ``-ENOMEM``.

   **Complexity:** O(total length appended), plus O(length of ``*s``) if it
   reallocates.

Example
-------

.. code-block:: c

   qds_str s;

   if (qds_str_init(&s, "hello", NULL) != 0)
       return -ENOMEM;
   qds_str_cat(&s, ", world");
   qds_str_catfmt(&s, " %d", 42);          /* "hello, world 42" */
   qds_str_substr(s, 7, 5);                /* "world" */
   qds_str_insert(&s, 0, "big ", 4);       /* "big world" */
   if (qds_str_starts_with(s, "big", 3))
       printf("%s (%zu)\n", s, qds_str_len(s));
   qds_str_free(s);
