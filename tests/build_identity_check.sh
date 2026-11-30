#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Stephane P. Pericat
# Checks cmake/BuildIdentity.cmake and tools/installed_identity.sh on throw-away repositories and bundles (ctest: build_identity).
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
T="$(mktemp -d)" || exit 2
trap 'rm -rf "$T"' EXIT
N=0; F=0
check() { N=$((N+1)); if [ "$1" = "$2" ]; then echo "  pass  $3"; else F=$((F+1)); echo "  FAIL  $3 (got '$1', wanted '$2')"; fi; }
repo() { git init -q "$1" && git -C "$1" -c user.name=t -c user.email=t@t commit -q --allow-empty -m 1; }
commit() { git -C "$1" add -A && git -C "$1" -c user.name=t -c user.email=t@t commit -q -m "$2"; }
run() { cmake -DSOURCE_DIR="$T/wb" -DJUCE_DIR="$T/wb/deps/juce" -DRINGS_DIR="$RINGS" -DOUT_DIR="$T/out" -DCONFIG="${CONFIG:-Release}" -DTOOLCHAIN=clang -P "$ROOT/cmake/BuildIdentity.cmake" 2>&1; }
field() { sed -n "s/^$1 //p" "$T/out/BUILD.txt"; }
stamp() { shasum "$T/out/BuildIdentity.h" | cut -c1-12; stat -f %m "$T/out/BuildIdentity.h" 2>/dev/null || stat -c %Y "$T/out/BuildIdentity.h"; }

repo "$T/wb"; mkdir -p "$T/wb/src" "$T/wb/notes"; echo a > "$T/wb/src/a.cpp"; echo "deps/" > "$T/wb/.gitignore"; commit "$T/wb" source
HEAD=$(git -C "$T/wb" rev-parse HEAD)
mkdir -p "$T/wb/deps/juce"; echo x > "$T/wb/deps/juce/x"          # unpacked inside the repository, not its own checkout
RINGS=""; run
check "$(field commit)" "$HEAD" "clean source: the exact commit"
check "$(field juce)" "unknown (not its own git checkout)" "a dependency inside the repository that is not its own checkout is not given this repository's commit"
check "$(field rings)" "no" "no Rings: said so"
repo "$T/juce"; rm -rf "$T/wb/deps/juce"; cp -R "$T/juce" "$T/wb/deps/juce"; J=$(git -C "$T/wb/deps/juce" rev-parse HEAD); run
check "$(field juce)" "$J" "a dependency that is its own checkout: its own commit"
S=$(stamp); sleep 1; run; check "$(stamp)" "$S" "nothing changed: the header is untouched, so nothing is recompiled"
git -C "$T/wb/deps/juce" -c user.name=t -c user.email=t@t commit -q --allow-empty -m 2; run
check "$([ "$(stamp)" != "$S" ] && echo changed)" changed "another dependency revision changes the header, so the bundles are relinked and repackaged"
S=$(stamp); CONFIG=Debug; run; check "$([ "$(stamp)" != "$S" ] && echo changed)" changed "another configuration changes the header too"; CONFIG=Release
repo "$T/rings"; echo stmlib/ > "$T/rings/.gitignore"; commit "$T/rings" 2; repo "$T/rings/stmlib"; RINGS="$T/rings"; run
check "$(field rings)" "$(git -C "$T/rings" rev-parse HEAD) stmlib $(git -C "$T/rings/stmlib" rev-parse HEAD)" "Rings and stmlib: their own commits"
mkdir -p "$T/norings"; RINGS="$T/norings"; run; check "$(field rings | cut -c1-7)" unknown "Rings that is not a checkout: unknown"; RINGS=""
echo b >> "$T/wb/src/a.cpp"; run; check "$(field commit)" "$HEAD-dirty" "a changed tracked file: -dirty"
git -C "$T/wb" checkout -q -- src; echo c > "$T/wb/src/new.h"; run; check "$(field commit)" "$HEAD-dirty" "an untracked file where the build reads sources: -dirty"
rm "$T/wb/src/new.h"; echo d > "$T/wb/notes/todo"; run; check "$(field commit)" "$HEAD" "an untracked note elsewhere is not a different source"
mkdir -p "$T/plain"; cmake -DSOURCE_DIR="$T/plain" -DJUCE_DIR="$T/plain" -DRINGS_DIR= -DOUT_DIR="$T/out2" -DCONFIG=Release -DTOOLCHAIN=clang -P "$ROOT/cmake/BuildIdentity.cmake"
check "$(sed -n 's/^commit //p' "$T/out2/BUILD.txt" | cut -c1-7)" unknown "sources without git: unknown, not a guess"

# installed_identity.sh on fake bundles
bundle() { mkdir -p "$1/Contents/MacOS" "$1/Contents/Resources"; printf 'binary %s\n' "$2" > "$1/Contents/MacOS/WILDBAND"; printf 'commit %s\nconfiguration Release\n' "$2" > "$1/Contents/Resources/BUILD.txt"; }
fake() { rm -rf "$T/b" "$T/h"; A="$T/b/WILDBAND_Plugin_artefacts/Release"; P="$T/h/Library/Audio/Plug-Ins"; bundle "$T/b/WILDBAND_artefacts/Release/WILDBAND.app" "$1"; bundle "$A/AU/WILDBAND.component" "$1"; bundle "$A/VST3/WILDBAND.vst3" "$1"; mkdir -p "$P/Components" "$P/VST3"; cp -R "$A/AU/WILDBAND.component" "$P/Components/"; cp -R "$A/VST3/WILDBAND.vst3" "$P/VST3/"; }
installed() { HOME="$T/h" sh "$ROOT/tools/installed_identity.sh" "$T/b" > "$T/ii.txt" 2>&1; echo $?; }
C=0123456789abcdef0123456789abcdef01234567
fake $C; check "$(installed)" 0 "installed equals built: exit 0"
fake $C; rm "$P/Components/WILDBAND.component/Contents/Resources/BUILD.txt"; check "$(installed)" 1 "installed without its record: fails"
fake $C; rm "$P/VST3/WILDBAND.vst3/Contents/MacOS/WILDBAND"; check "$(installed)" 1 "installed without its executable: fails"
fake $C; rm -rf "$P/VST3/WILDBAND.vst3"; check "$(installed)" 1 "not installed: fails"
fake $C; rm -rf "$A/AU/WILDBAND.component"; check "$(installed)" 1 "not built: fails"
fake $C; rm "$T/b/WILDBAND_artefacts/Release/WILDBAND.app/Contents/MacOS/WILDBAND"; check "$(installed)" 1 "standalone without its executable: fails"
fake $C; echo x >> "$P/VST3/WILDBAND.vst3/Contents/MacOS/WILDBAND"; check "$(installed)" 1 "installed differs from built: fails"
fake $C; for f in "$A/AU/WILDBAND.component" "$P/Components/WILDBAND.component"; do printf 'commit %s\n' 1111111111111111111111111111111111111111 > "$f/Contents/Resources/BUILD.txt"; done; check "$(installed)" 1 "a record that the binary does not carry: fails"
fake "$C-dirty"; check "$(installed)" 1 "a dirty build is not an identified one: fails"
fake unknown; check "$(installed)" 1 "an unknown commit: fails"
echo "$N checks, $F failed"
[ $F -eq 0 ]
