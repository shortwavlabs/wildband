#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Stephane P. Pericat
# Which WILDBAND builds are built and installed? The build record and SHA-256 of each binary, and whether what is installed
# for this user is exactly what is in the build directory. Read-only. Exit 0 only if the standalone, AU and VST3 are built
# from an identified commit (not unknown, not -dirty) that the binary itself carries, and the installed AU and VST3 match.
#   tools/installed_identity.sh [build-dir]
cd "$(dirname "$0")/.." || exit 2
BUILD="${1:-build}"
STATUS=0
bad() { echo "    PROBLEM: $1"; STATUS=1; }
show() {   # label, bundle
    echo "$1:"
    if [ ! -d "$2" ]; then bad "not present"; return 1; fi
    bin="$2/Contents/MacOS/WILDBAND"; record="$2/Contents/Resources/BUILD.txt"
    commit="$(sed -n 's/^commit //p' "$record" 2>/dev/null)"
    if [ -z "$commit" ]; then bad "no build record (older than the identity mechanism, or incomplete)"
    else
        sed 's/^/    /' "$record"
        echo "$commit" | grep -Eq '^[0-9a-f]{40}$' || bad "the commit is not an identified one"
    fi
    if [ ! -f "$bin" ]; then bad "executable missing"; return 1; fi
    echo "    sha256 $(shasum -a 256 "$bin" | cut -d' ' -f1)"
    [ -n "$commit" ] && { grep -aqF "$commit" "$bin" || bad "the executable does not carry this commit"; }
    return 0
}
ART="$BUILD/WILDBAND_Plugin_artefacts/Release"
show "standalone (built)" "$BUILD/WILDBAND_artefacts/Release/WILDBAND.app"
for f in "AU|AU/WILDBAND.component|Components/WILDBAND.component" "VST3|VST3/WILDBAND.vst3|VST3/WILDBAND.vst3"; do
    name=${f%%|*}; rest=${f#*|}; built="$ART/${rest%%|*}"
    show "$name (built)" "$built"
    for where in "$HOME/Library/Audio/Plug-Ins" "/Library/Audio/Plug-Ins"; do
        installed="$where/${rest#*|}"
        [ "$where" = "/Library/Audio/Plug-Ins" ] && [ ! -d "$installed" ] && continue
        show "$name (installed, $(echo "$where" | sed "s|^$HOME|~|"))" "$installed" || continue
        if diff -rq "$built" "$installed" >/dev/null 2>&1; then echo "    MATCHES the build"; else bad "DIFFERS from the build"; fi
    done
done
exit $STATUS
