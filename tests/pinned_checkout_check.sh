#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Stephane P. Pericat
# cmake/PinnedCheckout.cmake on throw-away repositories (RP-01; ctest: pinned_checkout).
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
T="$(mktemp -d)" || exit 2
trap 'rm -rf "$T"' EXIT
N=0; F=0
g() { git -c user.name=t -c user.email=t@t "$@"; }
check() { N=$((N+1)); cmake -DDIR="$2" -DCOMMIT="$3" -DWHAT=Rings -P "$ROOT/cmake/PinnedCheckout.cmake" >"$T/out" 2>&1 && r=accepted || r=refused; if [ "$r" = "$1" ]; then echo "  pass  $4: $r"; else F=$((F+1)); echo "  FAIL  $4: $r"; cat "$T/out"; fi; }
git init -q "$T/r"; echo a > "$T/r/a"; g -C "$T/r" add a; g -C "$T/r" commit -qm 1; PIN=$(git -C "$T/r" rev-parse HEAD)
check accepted "$T/r" "$PIN" "clean, at the pin"
echo b >> "$T/r/a"; check refused "$T/r" "$PIN" "a changed file"; git -C "$T/r" checkout -q -- a
echo c > "$T/r/new"; check refused "$T/r" "$PIN" "an untracked file"; rm "$T/r/new"
g -C "$T/r" commit -q --allow-empty -m 2; check refused "$T/r" "$PIN" "another commit"; git -C "$T/r" reset -q --hard "$PIN"
mkdir "$T/r/inside"; check refused "$T/r/inside" "$PIN" "a folder inside another repository"; rmdir "$T/r/inside"
mkdir "$T/plain"; check refused "$T/plain" "$PIN" "not a checkout"
check refused "$T/absent" "$PIN" "no such folder"
echo "$N checks, $F failed"; [ $F -eq 0 ]
