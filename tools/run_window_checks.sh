#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Stephane P. Pericat
# The owner's hands-off window, in one sitting (docs/p2/ROUTING.md, sections 16.6 and 16.7, A54): the checks that need a
# real window or the standalone's own wiring. Each uses a settings profile of its own, never the owner's.
#   1. EditorCheck (tools/run_editor_check.sh), DepthCheck and SettingsCheck, as built in the build folder;
#   2. RT-41: p2-routing-3's sealed standalone (read only) opens this build's settings under the test profile a54-older.
#      It must be quit from its own menu (WILDBAND > Quit), so that it saves; this build then reads what it wrote.
#   tools/run_window_checks.sh [build-dir] [screenshot-folder]
set -u
cd "$(dirname "$0")/.."
BUILD="${1:-build}"
SHOTS="${2:-}"
STATUS=0
SETTINGS="$BUILD/wildband_settings_check_artefacts/Release/wildband_settings_check.app/Contents/MacOS/wildband_settings_check"
DEPTH="$BUILD/wildband_depth_check_artefacts/Release/wildband_depth_check.app/Contents/MacOS/wildband_depth_check"
OLDER=auditions/p2-routing-3/build/WILDBAND_artefacts/Release/WILDBAND.app/Contents/MacOS/WILDBAND

echo "== EditorCheck"
sh tools/run_editor_check.sh "$BUILD" $SHOTS || STATUS=1
echo "== DepthCheck"
"$DEPTH" $SHOTS || STATUS=1
echo "== SettingsCheck"
"$SETTINGS" tests/fixtures/pre-rings-state/standalone.settings || STATUS=1
echo "== RT-41: p2-routing-3's standalone and this build's settings (profile a54-older)"
if "$SETTINGS" --a54-write; then
    echo "   p2-routing-3's standalone opens now. Let it play a few seconds, then quit it from its menu (WILDBAND > Quit)."
    "$OLDER" --profile=a54-older || STATUS=1
    "$SETTINGS" --a54-read || STATUS=1
else
    STATUS=1
fi
echo "window checks: exit $STATUS"
exit $STATUS
