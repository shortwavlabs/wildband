#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Stephane P. Pericat
# KORUPT KQ-02 (docs/p1/KORUPT.md): no Rack SDK or Tapestry code reaches the product (ctest: korupt_no_rack).
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
N=0; F=0
check() { N=$((N+1)); if [ -z "$2" ]; then echo "  pass  $1"; else F=$((F+1)); echo "  FAIL  $1:"; echo "$2"; fi; }
check "KQ-02 no product source includes a Rack or Tapestry header or names rack::" \
    "$(grep -rnE '#include *[<"]((rack|plugin|math|dsp/[a-z]+)\.hpp|([^">]*/)?korupt-dsp\.h)|rack::' "$ROOT/src")"
check "KQ-02 RACK_SDK_DIR and TAPESTRY_DIR reach only the voice lab and the KQ-01 reference" \
    "$(grep -nE 'RACK_SDK_DIR|TAPESTRY_DIR' "$ROOT/CMakeLists.txt" | grep -vE '^[0-9]+:[[:space:]]*(#|if\(|endif)|wildband_voice_lab|wildband_korupt_reference')"
echo "$N checks, $F failed"; [ $F -eq 0 ]
