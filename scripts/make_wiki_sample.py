#!/usr/bin/env python3
"""Sample Wikipedia titles into a real dictionary: every 150th title,
lowercased, printable ASCII only, deduplicated.  ~200k titles from the
~30M-line enwiki title dump."""
import gzip, sys
src = sys.argv[1]; dst = sys.argv[2]
import sys as _sys
step = int(_sys.argv[3]) if len(_sys.argv) > 3 else 150
out = set()
with gzip.open(src, "rt", errors="ignore") as f:
    for i, line in enumerate(f):
        if i % step:
            continue
        t = line.rstrip("\n").lower()
        if not t or any(not (32 <= ord(c) <= 126) for c in t):
            continue
        out.add(t)
with open(dst, "w", encoding="utf-8") as g:
    for t in sorted(out):
        g.write(t + "\n")
print("titles", len(out))
