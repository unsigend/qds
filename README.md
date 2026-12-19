<p align="center">
  <img src="assets/logo.png" alt="qds" width="440">
</p>

<p align="center">
  A minimal, modern data structure library in C.
</p>

<p align="center">
  <a href="https://github.com/unsigend/qds/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/unsigend/qds/ci.yml?branch=main&label=CI" alt="CI"></a>
  <a href="https://unsigend.github.io/qds/"><img src="https://img.shields.io/github/actions/workflow/status/unsigend/qds/docs.yml?branch=main&label=docs" alt="docs"></a>
  <img src="https://img.shields.io/badge/version-0.1.0-blue" alt="version">
  <img src="https://img.shields.io/badge/C-17-A8B9CC?logo=c&logoColor=white" alt="C17">
  <img src="https://img.shields.io/badge/platform-Linux%20%7C%20macOS-lightgrey" alt="platform">
  <a href="LICENSE"><img src="https://img.shields.io/github/license/unsigend/qds?color=green" alt="license"></a>
</p>

<p align="center">
  <a href="https://unsigend.github.io/qds/">Documentation</a> ·
  <a href="https://github.com/unsigend/qds">Source</a>
</p>

---

qds is a collection of data structures in plain C17, built around a small,
consistent API.

## Features

- **Minimal:** plain C17, no dependencies beyond libc.
- **Efficient:** cache-friendly layouts and low overhead.
- **Consistent API:** one naming scheme, `init` / `free` lifetime, negative errno error codes.
- **Safe failure:** a failed call leaves the structure unchanged.
- **Pluggable allocator.**
- **Static and shared library builds.**

## Modules

| Module | Header | Description |
|---|---|---|
| [common](https://unsigend.github.io/qds/api/common.html) | `<qds/common.h>` | Allocator interface, swap and reverse utilities |
| [vector](https://unsigend.github.io/qds/api/vector.html) | `<qds/vector.h>` | Dynamic array |
| [stack](https://unsigend.github.io/qds/api/stack.html) | `<qds/stack.h>` | LIFO adapter over vector |
| [deque](https://unsigend.github.io/qds/api/deque.html) | `<qds/deque.h>` | Double-ended queue (ring buffer) |
| [queue](https://unsigend.github.io/qds/api/queue.html) | `<qds/queue.h>` | FIFO adapter over deque |
| [list](https://unsigend.github.io/qds/api/list.html) | `<qds/list.h>` | Doubly linked list (owns its elements) |
| [slist](https://unsigend.github.io/qds/api/slist.html) | `<qds/slist.h>` | Singly linked list (owns its elements) |
| [string](https://unsigend.github.io/qds/api/string.html) | `<qds/string.h>` | Binary-safe dynamic string (sds-style) |

## Build

Requires a C17 compiler (Clang or GCC) and GNU Make. Python 3 is needed only for the docs.

```sh
make all            # static and shared library
make DEBUG=1 all    # -O0 -g3 with ASan and UBSan
```

Output goes to `build/<os>/lib`: `libqds.a` and `libqds.so` (Linux) or `libqds.dylib` (macOS).

## Testing

Unit tests live in `test/unit/`, one `<module>.c` per module, using the bundled
`utest` framework.

```sh
make test                 # all unit tests
make test-vector          # one module
make DEBUG=1 test         # with ASan and UBSan
```

## Make targets

| Target | Description |
|---|---|
| `make all` | Build static and shared libraries |
| `make static` | Build `libqds.a` |
| `make shared` | Build `libqds.so` / `libqds.dylib` |
| `make DEBUG=1 <target>` | Build with `-O0 -g3` and sanitizers (`SAN=address,undefined`) |
| `make DEBUG=1 SAN=thread` | Build with ThreadSanitizer |
| `make test` | Build and run all unit tests |
| `make test-<module>` | Run one module's unit tests, e.g. `make test-vector` |
| `make doc` | Build docs and serve them at `localhost:8000` with live reload |
| `make doc-html` | Build docs into `build/docs` |
| `make doc-check` | Check every public `qds_*` symbol is documented |
| `make docker` | Build the image and open a shell with the repo mounted |
| `make clang` | Generate `compile_commands.json` |
| `make line` | Count source and header lines |
| `make clean` | Remove `build/` |
| `make version` | Print the library version |

## Conventions

- Failing functions return `0` or a negative errno: `-ENOMEM`, `-EINVAL`, `-ENOENT`, `-ERANGE`.
- The caller owns the container struct; `init` and `free` manage its memory.
- Unchecked accessors have preconditions. Violating them is undefined behavior.
- Containers are not thread-safe unless documented otherwise.

## Documentation

Full API reference: **<https://unsigend.github.io/qds/>**

Build it locally with `make doc`.

## License

Copyright © 2026 - 2027 Yixiang Qiu.

Released under the [GNU General Public License v3.0 or later](LICENSE).
