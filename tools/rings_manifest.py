#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Stephane P. Pericat
"""Which upstream files are compiled into WILDBAND's Rings library: path, SHA-256, licence notice found in the file.

    python3 -I tools/rings_manifest.py BUILD RINGS_DIR            prints the manifest
    python3 -I tools/rings_manifest.py BUILD RINGS_DIR --check    compares it with licenses/rings-manifest.csv (ctest: rings_manifest)

The list comes from the compiler's own dependency files for the wildband_rings target, so nothing compiled is missed.
"""
import hashlib, os, re, shlex, sys
build, rings = sys.argv[1], os.path.realpath(sys.argv[2])
over = os.path.realpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "third_party", "overrides"))      # recorded modifications of upstream
files = set()
target = os.path.join(build, "CMakeFiles", "wildband_rings.dir")
objects = [w for line in open(os.path.join(target, "link.txt")) for w in shlex.split(line) if w.endswith(".o")]      # today's objects: a removed source leaves its old .d behind
for o in objects:
    for word in re.split(r"\s+", open(os.path.join(build, o + ".d")).read().replace("\\\n", " ")):
        p = os.path.realpath(word) if word.startswith("/") else ""
        if p.startswith((rings + os.sep, over + os.sep)): files.add(p)
rows = ["path,sha256,notice"]
for p in sorted(files):
    data = open(p, "rb").read()
    notice = "MIT" if b"Permission is hereby granted, free of charge" in data else "NONE"
    name = os.path.relpath(p, rings) if p.startswith(rings + os.sep) else "override/" + os.path.relpath(p, over)
    rows.append(f"{name},{hashlib.sha256(data).hexdigest()},{notice}")
text = "\n".join(rows) + "\n"
if "--check" not in sys.argv:
    sys.stdout.write(text); sys.exit(0)
want = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "licenses", "rings-manifest.csv")).read()
bad = [r for r in rows[1:] if r.endswith(",NONE")]
print(f"{len(rows) - 1} upstream files compiled, {len(bad)} without an MIT notice, manifest {'matches' if text == want else 'DIFFERS'}")
if text != want:
    a, b = set(rows), set(want.split("\n"))
    for r in sorted(a - b): print("  compiled, not in the manifest:", r)
    for r in sorted(b - a - {""}): print("  in the manifest, not compiled:", r)
sys.exit(0 if text == want and not bad and len(rows) > 1 else 1)
