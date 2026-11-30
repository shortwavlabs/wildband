#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Stephane P. Pericat
# Which WILDBAND builds are built and installed? The source commit and SHA-256 of each binary, and whether what is
# installed for this user is exactly what is in the build directory. Read-only. Exit 0 only if AU and VST3 both match.
#   tools/installed_identity.sh [build-dir]
cd "$(dirname "$0")/.." || exit 2
BUILD="${1:-build}"
STATUS=0
show() {   # label, bundle
    if [ ! -d "$2" ]; then echo "$1: not present"; return 1; fi
    echo "$1: commit $(sed -n 's/^commit //p' "$2/Contents/Resources/BUILD.txt" 2>/dev/null | grep . || echo 'not recorded (older than the identity mechanism)')"
    echo "    $(sed -n 's/^configuration /configuration /p' "$2/Contents/Resources/BUILD.txt" 2>/dev/null), $(sed -n 's/^rings /rings /p' "$2/Contents/Resources/BUILD.txt" 2>/dev/null)"
    echo "    sha256 $(shasum -a 256 "$2/Contents/MacOS/WILDBAND" | cut -d' ' -f1)"
}
ART="$BUILD/WILDBAND_Plugin_artefacts/Release"
show "standalone (built)" "$BUILD/WILDBAND_artefacts/Release/WILDBAND.app"
for f in "AU|AU/WILDBAND.component|Components/WILDBAND.component" "VST3|VST3/WILDBAND.vst3|VST3/WILDBAND.vst3"; do
    name=${f%%|*}; rest=${f#*|}; built="$ART/${rest%%|*}"
    show "$name (built)" "$built"
    for where in "$HOME/Library/Audio/Plug-Ins" "/Library/Audio/Plug-Ins"; do
        installed="$where/${rest#*|}"
        [ "$where" = "/Library/Audio/Plug-Ins" ] && [ ! -d "$installed" ] && continue
        show "$name (installed, $(echo "$where" | sed "s|^$HOME|~|"))" "$installed" || { STATUS=1; continue; }
        if diff -rq "$built" "$installed" >/dev/null 2>&1; then echo "    MATCHES the build"; else echo "    DIFFERS from the build"; STATUS=1; fi
    done
done
exit $STATUS
