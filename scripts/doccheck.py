#!/usr/bin/env python3
"""Fail if a public qds_* symbol in include/ has no entry in docs/api/*.rst."""

import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Public symbols in headers.
HDR_PATTERNS = (
    re.compile(r"^\s*#\s*define\s+(qds_\w+)", re.M),                 # macros
    re.compile(r"\bstruct\s+(qds_\w+)\s*\{"),                         # structs
    re.compile(r"\bQDS_API\b[^;{]*?\b(qds_\w+)\s*[(;\[]", re.S),       # funcs/vars
    re.compile(r"\btypedef\b[^;{]*?\b(qds_\w+)\s*;"),                # typedefs
)

# Documented symbols: name in a C domain directive.
DOC_PATTERN = re.compile(
    r"^\s*\.\.\s+c:(?:function|macro|struct|var|type|union|enum)::\s*(.+)$", re.M)


def header_symbols():
    syms = {}
    for path in sorted(glob.glob(os.path.join(ROOT, "include", "**", "*.h"),
                                 recursive=True)):
        text = open(path, encoding="utf-8").read()
        text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
        text = re.sub(r"//[^\n]*", "", text)
        for pat in HDR_PATTERNS:
            for name in pat.findall(text):
                if name.startswith("qds__"):  # internal helper
                    continue
                syms.setdefault(name, os.path.relpath(path, ROOT))
    return syms


def doc_symbols():
    names = set()
    for path in glob.glob(os.path.join(ROOT, "docs", "api", "*.rst")):
        text = open(path, encoding="utf-8").read()
        for sig in DOC_PATTERN.findall(text):
            # Declared name: identifier before the first '(', else the last one.
            head = sig.split("(", 1)[0]
            ids = re.findall(r"\bqds_\w+", head)
            if ids:
                names.add(ids[-1])
    return names


def main():
    syms = header_symbols()
    documented = doc_symbols()
    missing = sorted(n for n in syms if n not in documented)
    for name in missing:
        sys.stderr.write("undocumented: %s (%s)\n" % (name, syms[name]))
    if missing:
        sys.stderr.write("doccheck: %d of %d public symbols undocumented\n"
                         % (len(missing), len(syms)))
        return 1
    print("doccheck: %d public symbols documented" % len(syms))
    return 0


if __name__ == "__main__":
    sys.exit(main())
