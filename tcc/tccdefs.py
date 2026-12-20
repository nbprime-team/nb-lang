#!/usr/bin/env python3
"""Turn include/tccdefs.h into the C string table tccpp.c #includes.

Upstream's build does this with a host helper (c2str).  The helper is not part
of the vendored tree, so this is the same transformation in Python: every line
becomes a C string literal with newlines escaped.
"""
import sys

src, dst = sys.argv[1], sys.argv[2]
lines = open(src, encoding="utf-8").read().split("\n")
if lines and lines[-1] == "":
    lines.pop()
with open(dst, "w", encoding="utf-8") as f:
    for line in lines:
        f.write('"%s\\n"\n' % line.replace("\\", "\\\\").replace('"', '\\"'))
