#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Stephane P. Pericat
# PANIC checks (docs/p1/PANIC-FIX.md): starts the local test server on a port of its own (8766: the lifecycle checks
# use 8765), points the plug-in's stations at it (WILDBAND_TEST_STATIONS), maps a MIDI controller to RECEIVE
# (WILDBAND_TEST_RECEIVE_CC: a mapping, not an activation), and runs
#   tools/run_panic_check.sh [build-dir] [PX-NN ...]
#       the in-process check: PX-01..PX-06, PX-09, PI-01..PI-05, PI-07, PI-08, or the groups named
#   tools/run_panic_check.sh --hosted VST3-BUNDLE AU-BUNDLE [build-dir]
#       the hosted check, PX-07 and PI-06, on these bundles (the built ones, or a candidate's), loaded in process; the AU is
#       registered for this process only, so nothing installed is needed or touched
set -e
cd "$(dirname "$0")/.."
HOSTED=""
if [ "$1" = "--hosted" ]; then HOSTED=1; VST3="$2"; AU="$3"; shift 3; fi
BUILD="${1:-build}"
[ $# -gt 0 ] && shift
TMP="$(mktemp -d)"
LOG="$TMP/server.log"
trap 'S=$?; kill "$SERVER" 2>/dev/null; wait "$SERVER" 2>/dev/null || true; rm -rf "$TMP"; exit $S' EXIT      # the check's status, not the server's
ffmpeg -v error -y -f lavfi -i "sine=frequency=440:duration=20" -filter:a "volume=0.5" -ac 2 -ar 44100 -b:a 128k "$TMP/a.mp3"
python3 -I tools/stream_test_server.py "$TMP/a.mp3" 8766 --log "$LOG" &
SERVER=$!
sleep 1
B=http://127.0.0.1:8766
export WILDBAND_TEST_STATIONS="$B/live,$B/a,$B/silent,$B/c,$B/slow,$B/a"      # 2: never answers; 4: no burst, so BUFFERING lasts its whole prebuffer
export WILDBAND_TEST_RECEIVE_CC=102
STATUS=0
if [ -n "$HOSTED" ]; then
    "$BUILD/wildband_plugin_check_artefacts/Release/wildband_plugin_check" panic=1 "vst3=$VST3" "au=$AU" "lifecycle=$LOG" > "$TMP/check.txt" 2>&1 || STATUS=1
else
    "$BUILD/wildband_panic_check_artefacts/Release/wildband_panic_check" "$@" > "$TMP/check.txt" 2>&1 || STATUS=1
fi
grep -v "^JUCE" "$TMP/check.txt" || true          # the check's own status decides, not grep's
exit $STATUS
