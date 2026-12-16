# qds: Agent Rules

## Documentation

### Ownership
- The user writes the public headers (`include/`). Header comments are optional:
  at most a one-line comment, and simple functions may have none.
- Agents write all API documentation, as separate pages under `docs/`.
- Do not add or expand comments in headers unless the user asks.
- Derive the docs from the header signatures and the implementation in `source/`.
  If behavior is unclear (ownership, failure behavior, invalidation), ask the user. Never guess.

### Stack
- Generator: **Sphinx**, using its built-in C domain (`.. c:function::`, `.. c:struct::`, etc.).
- Theme: **Furo**, with minimal customization.
- Do not use Doxygen, Breathe, or Hawkmoth; docs are not extracted from source.
- Deploy: GitHub Actions builds the site and publishes it to GitHub Pages.

### Style
- Target: compact and minimal, like cppreference and Linux kernel docs.
- No marketing prose, emoji, or decorative content. Keep sentences short and technical.
- One `.rst` file per module (e.g. `docs/api/vec.rst`).
- Each function entry follows this order, omitting sections that don't apply:
  1. Signature (`.. c:function::`)
  2. One-line description
  3. Parameters (only if not obvious)
  4. Return value / errors
  5. **Complexity**
  6. Notes: ownership, invalidation, preconditions
  7. Short example (only for non-trivial APIs)

Template:

```rst
qds_vec_push
------------

.. c:function:: int qds_vec_push(qds_vec *v, const void *elem)

   Append a copy of ``elem`` to the end of ``v``.

   :return: 0, or ``-ENOMEM`` (``v`` unchanged).

   **Complexity:** amortized O(1). Invalidates element pointers.
```

### Sync
- When a public header changes, update the matching `docs/api/*.rst` page.
- CI must fail if a public `qds_*` symbol in `include/` has no doc entry.

## Design
- Read `plan/status.md` first: current progress and next steps.
- Follow `plan/plan.md` for scope, order, and references.
- Follow `plan/conventions.md` for naming, errors, allocator, element callbacks, and headers.
- All containers are generic and non-intrusive (they own copies of elements; each container defines only the callbacks it needs).

## General
- Keep responses to the user concise and brief.
