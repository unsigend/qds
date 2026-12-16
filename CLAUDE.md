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
- Man-page style: brief, not comprehensive. Every function and macro states its **Complexity** (Big O).
- One `.rst` file per module (e.g. `docs/api/vector.rst`).
- Group entries under short sections (e.g. Types, Accessors, Lifetime, Capacity, Modifiers).
  No per-function headings; the directive itself is the entry.
- Each entry follows this order, omitting sections that don't apply:
  1. Signature (`.. c:function::` / `.. c:macro::` / `.. c:struct::`)
  2. One-line description
  3. Parameters (only if not obvious)
  4. `**Returns:**` value / errors (bold paragraph, not a `:return:` field)
  5. `**Complexity:**` (required for every function and macro)
  6. Notes: ownership, invalidation, preconditions
- One short example per module at most, at the end of the page.

Template:

```rst
Modifiers
---------

.. c:function:: int qds_vec_push(struct qds_vec *vec, const void *data)

   Append a copy of ``data``.

   **Returns:** 0, or ``-ENOMEM``.

   **Complexity:** amortized O(1).
```

- The landing page (`docs/index.rst`) mirrors `README.md`: description, features, modules,
  build, usage, Make targets, license. Keep both in sync.

### Sync
- When a public header changes, update the matching `docs/api/*.rst` page.
- CI must fail if a public `qds_*` symbol in `include/` has no doc entry.

## Design
- Read `plan/status.md` first: current progress and next steps.
- Follow `plan/plan.md` for scope, order, and references.
- Follow `plan/conventions.md` for naming, errors, allocator, element callbacks, and headers.
- All containers are generic and non-intrusive (they own copies of elements; each container defines only the callbacks it needs).

## Source ownership
- Never modify the user's C sources or headers (`include/`, `src/`, `test/utest/`).
  The user writes them to learn. If one needs a change, describe it and let the user do it.
- Agents may write tests (`test/unit/*.c`), docs, scripts, Makefiles, and CI.

## Workflow (per module)
1. User: header. Agent: header review (over-engineering, UB, conventions).
2. Agent: docs from the header; ask about unclear behavior. The docs are the spec.
3. Agent: comprehensive tests from the spec (test-driven).
4. User: implementation, run with `make DEBUG=1 test-<module>`.
5. Test failure: judge against the docs. The docs decide which side is wrong; if the
   docs are silent, it is a spec gap: ask, update the docs, then fix the test or the code.
6. Agent: review after tests pass (complexity, failure guarantee, UB, readability).
   Per module; per function only when the user is stuck.

### Teaching rules (important)
- Give hints, never fixes: point to the line and the problem, not the corrected code.
- If the user shows a knowledge gap (e.g. RB tree rotations, skip list levels), say so,
  tell the user to pause, and point to specific resources (paper, chapter, reference code
  from `plan/plan.md`) before continuing.

## General
- Keep responses to the user concise and brief.
