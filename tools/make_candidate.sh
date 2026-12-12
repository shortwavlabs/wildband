#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Stephane P. Pericat
# One folder that holds everything an installed or host qualification uses, from one clean commit: the app, the AU, the VST3, the
# test programs, their fixtures and scripts, with their digests. The procedure (docs/p1/LOGIC-OWNER-CHECKLIST.md) runs from inside
# it only, so that nothing from a later build can slip in. It builds in build/; it installs nothing.
#   tools/make_candidate.sh <new folder>          (outside Git, e.g. auditions/<name>)
set -e
cd "$(dirname "$0")/.."
DEST="$1"
[ -n "$DEST" ] && [ ! -e "$DEST" ] || { echo "give a folder that does not exist yet"; exit 2; }
[ -z "$(git status --porcelain)" ] || { echo "the working tree is not clean"; exit 1; }
COMMIT="$(git rev-parse HEAD)"
cmake --build build --clean-first > /dev/null      # everything anew: make compares times by the second, and an object a second too old would not be rebuilt
cmake --build build --target WILDBAND WILDBAND_Plugin_AU WILDBAND_Plugin_VST3 wildband_room wildband_plugin_check wildband_receive_check wildband_state_check \
    wildband_tuner_check wildband_settings_check wildband_depth_check wildband_panic_check wildband_editor_check wildband_tests wildband_rings_tests \
    wildband_room_section_tests wildband_korupt_tests wildband_korupt_integration_tests wildband_loop_tests wildband_loop_integration_tests \
    wildband_routing_tests wildband_drift_tests wildband_patch_edit_tests > /dev/null      # every program the folder carries, by name: two are not in all, the settings and depth checks (A70; corrected A73)
R=Release
for b in build/WILDBAND_artefacts/$R/WILDBAND.app build/WILDBAND_Plugin_artefacts/$R/AU/WILDBAND.component build/WILDBAND_Plugin_artefacts/$R/VST3/WILDBAND.vst3; do
    [ "$(sed -n 's/^commit //p' "$b/Contents/Resources/BUILD.txt")" = "$COMMIT" ] && grep -aqF "$COMMIT" "$b/Contents/MacOS/WILDBAND" || { echo "$b is not from $COMMIT"; exit 1; }
    codesign --verify --deep "$b"
done
[ -z "$(git status --porcelain)" ] && [ "$(git rev-parse HEAD)" = "$COMMIT" ] || { echo "the tree changed while building"; exit 1; }
mkdir -p "$DEST/build" "$DEST/tools" "$DEST/tests"
for d in WILDBAND_artefacts/$R/WILDBAND.app "WILDBAND_artefacts/$R/WILDBAND Room.app" WILDBAND_Plugin_artefacts/$R/AU/WILDBAND.component WILDBAND_Plugin_artefacts/$R/VST3/WILDBAND.vst3 \
         wildband_plugin_check_artefacts/$R/wildband_plugin_check wildband_receive_check_artefacts/$R/wildband_receive_check wildband_state_check_artefacts/$R/wildband_state_check \
         wildband_tuner_check_artefacts/$R/wildband_tuner_check wildband_settings_check_artefacts/$R/wildband_settings_check.app wildband_depth_check_artefacts/$R/wildband_depth_check.app \
         wildband_panic_check_artefacts/$R/wildband_panic_check wildband_editor_check_artefacts/$R/wildband_editor_check.app \
         wildband_tests wildband_rings_tests wildband_room_section_tests wildband_korupt_tests wildband_korupt_integration_tests wildband_loop_tests wildband_loop_integration_tests \
         wildband_routing_tests wildband_drift_tests wildband_patch_edit_tests; do
    mkdir -p "$DEST/build/$(dirname "$d")"
    ditto "build/$d" "$DEST/build/$d"
done
ditto tests/fixtures "$DEST/tests/fixtures"
cp tools/run_plugin_lifecycle_check.sh tools/run_tuner_check.sh tools/run_panic_check.sh tools/run_editor_check.sh tools/panic_interleavings.py tools/stream_test_server.py tools/installed_identity.sh tools/latency_onsets.py "$DEST/tools/"
cp docs/p1/LOGIC-OWNER-CHECKLIST.md docs/p1/PANIC-HOST-TEST.md docs/p1/PLUGIN-UI-HOST-TEST.md "$DEST/"
[ -f docs/p1/ROOM-AUDITION.md ] && cp docs/p1/ROOM-AUDITION.md "$DEST/"      # ROOM's candidate (docs/p1/ROOM.md)
[ -f docs/p1/KORUPT-AUDITION.md ] && cp docs/p1/KORUPT-AUDITION.md "$DEST/"      # KORUPT's candidate (docs/p1/KORUPT.md)
[ -f docs/p1/LOOP-AUDITION.md ] && cp docs/p1/LOOP-AUDITION.md "$DEST/"      # LOOP's candidate (docs/p1/LOOP.md)
[ -f docs/p2/ROUTING-AUDITION.md ] && cp docs/p2/ROUTING-AUDITION.md docs/p2/ROUTING.md "$DEST/"      # P2 routing's candidate, and the design it links to
[ -f docs/p2/evidence/RT-16-GAIN.md ] && mkdir -p "$DEST/evidence" && cp docs/p2/evidence/RT-16-GAIN.md "$DEST/evidence/"      # the gain report both link to
[ -f docs/p2/evidence/RT-16-TRIM.md ] && cp docs/p2/evidence/RT-16-TRIM.md "$DEST/evidence/"      # KORUPT's trim and the DC blockers, measured (ROUTING.md, A31)
[ -f docs/p2/MODULATION-AUDITION.md ] && cp docs/p2/MODULATION-AUDITION.md docs/p2/DRIFT-AUDIT.md "$DEST/" && cp docs/p2/evidence/A69.txt docs/p2/evidence/A70.txt "$DEST/evidence/"      # P2 modulation's candidate (A70)
[ -f docs/p2/MODULATION-AUDITION-2.md ] && cp docs/p2/MODULATION-AUDITION-2.md docs/p2/CONTROL-COVERAGE-AUDIT.md "$DEST/" && cp docs/p2/evidence/A72-step8.txt docs/p2/evidence/A73.txt "$DEST/evidence/"      # its second, A72's (A73)
[ -f docs/p2/MODULATION-AUDITION-3.md ] && cp docs/p2/MODULATION-AUDITION-3.md docs/p2/MODULATION-DESIGN-REVIEW.md "$DEST/" && cp docs/p2/evidence/A74.txt "$DEST/evidence/"      # its third, A74's
# No renders in a candidate (the owner, 2026-12-08: no listening packs or persistent audio renders; the owner auditions by hand).
# The three render sets it wrote before (KORUPT's port, LOOP's A/B, the routing's gain) stay available from wildband_voice_lab.
echo "$COMMIT" > "$DEST/COMMIT"
(cd "$DEST" && find . -type f ! -name SHA256SUMS ! -name .DS_Store | LC_ALL=C sort | tr '\n' '\0' | xargs -0 shasum -a 256 > SHA256SUMS && shasum -a 256 -c --quiet SHA256SUMS)
echo "candidate $COMMIT in $DEST, $(wc -l < "$DEST/SHA256SUMS" | tr -d ' ') files"
