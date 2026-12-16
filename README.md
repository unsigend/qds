<p align="center">
  <img src="assets/logo.png" alt="qds" width="360">
</p>

<p align="center">
  A minimal, modern data structure library in C.
</p>

<p align="center">
  <a href="https://github.com/unsigend/qds/releases"><img src="https://img.shields.io/badge/version-0.1.0-2563eb" alt="version"></a>
  <a href="https://en.cppreference.com/w/c/17"><img src="https://img.shields.io/badge/C-17-2563eb" alt="C17"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0--or--later-2563eb" alt="license"></a>
  <a href="https://unsigend.github.io/qds/"><img src="https://img.shields.io/badge/docs-online-2563eb" alt="docs"></a>
  <img src="https://img.shields.io/badge/platform-Linux%20%7C%20macOS-2563eb" alt="platform">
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
| [common](https://unsigend.github.io/qds/api/common.html) | `<qds/common.h>` | Allocator interface |
| [vector](https://unsigend.github.io/qds/api/vector.html) | `<qds/vector.h>` | Dynamic array |

## Build

Requires a C17 compiler (Clang or GCC) and GNU Make. Python 3 is needed only for the docs.

```sh
make all            # static and shared library
make DEBUG=1 all    # -O0 -g3 with ASan and UBSan
```

Output goes to `build/<os>/lib`: `libqds.a` and `libqds.so` (Linux) or `libqds.dylib` (macOS).

## Make targets

| Target | Description |
|---|---|
| `make all` | Build static and shared libraries |
| `make static` | Build `libqds.a` |
| `make shared` | Build `libqds.so` / `libqds.dylib` |
| `make DEBUG=1 <target>` | Build with `-O0 -g3` and sanitizers (`SAN=address,undefined`) |
| `make DEBUG=1 SAN=thread` | Build with ThreadSanitizer |
| `make doc` | Build docs and serve them at `localhost:8000` with live reload |
| `make doc-html` | Build docs into `build/docs` |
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
