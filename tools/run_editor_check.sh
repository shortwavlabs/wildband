#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Stephane P. Pericat
# The plug-ins' editor (docs/p1/PLUGIN-UI.md): UI-07 read from the source, then wildband_editor_check (UI-01..UI-06, UI-08) in a
# real window against the counting test server on a port of its own (8767). Screenshots go to the folder given.
#   tools/run_editor_check.sh [build-dir] [screenshot-folder]
set -e
cd "$(dirname "$0")/.."
BUILD="${1:-build}"
SHOTS="${2:-}"
TMP="$(mktemp -d)"
LOG="$TMP/server.log"
trap 'S=$?; kill "$SERVER" 2>/dev/null; wait "$SERVER" 2>/dev/null || true; rm -rf "$TMP"; exit $S' EXIT
STATUS=0
echo "UI-07 nothing in the editor calls the radio: tune and resume only in the processor's timer and its cancellation"
if [ -f src/Plugin.cpp ]; then
    python3 -I - src/Plugin.cpp <<'PY' || STATUS=1
import re, sys
text = open(sys.argv[1]).read()
editor = text.index("class WildbandEditor")
calls = [m.start() for m in re.finditer(r"radio\.(tune|resume) \(", text)]
def owner(at):
    head = text.rfind("\n    void ", 0, at)
    return text[head:text.index("(", head)].split()[-1] if head >= 0 else "?"
where = [(owner(at), at < editor) for at in calls]
ok = len(where) > 0 and all(name in ("cancelLocked", "timerCallback") and before for name, before in where)
print("  %s  %d calls, in %s; none in the editor" % ("pass" if ok else "FAIL", len(where), ", ".join(sorted(set(n for n, _ in where)))))
sys.exit(0 if ok else 1)
PY
else
    echo "  ....  (no source here: UI-07 is read from the source tree, not from a candidate folder)"
fi
ffmpeg -v error -y -f lavfi -i "sine=frequency=440:duration=20" -filter:a "volume=0.5" -ac 2 -ar 44100 -b:a 128k "$TMP/a.mp3"
python3 -I tools/stream_test_server.py "$TMP/a.mp3" 8767 --log "$LOG" &
SERVER=$!
sleep 1
B=http://127.0.0.1:8767
export WILDBAND_TEST_STATIONS="$B/live,$B/a,$B/silent,$B/c,$B/slow,$B/a"
export WILDBAND_TEST_LOG="$LOG"
: > "$LOG"                    # the server writes it only when something connects
"$BUILD/wildband_editor_check_artefacts/Release/wildband_editor_check.app/Contents/MacOS/wildband_editor_check" $SHOTS > "$TMP/check.txt" 2>&1 || STATUS=1
grep -v "^JUCE" "$TMP/check.txt" || true
exit $STATUS
