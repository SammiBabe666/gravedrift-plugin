#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Nola Drift
# Makes engine/gravedrift_engine.{c,h} from the firmware (the submodule firmware/, or the folder given):
#   bash tools/make_engine.sh [FIRMWARE]
# Needs: python3 with the firmware's build packages, emcc, and wasm2c of WABT 1.0.36 (WASM2C=path).
# The result is in the repo, so building the plugin needs none of these.
set -euo pipefail
R="$(cd "$(dirname "$0")/.." && pwd)"; FW="$(cd "${1:-$R/firmware}" && pwd)"; WASM2C="${WASM2C:-wasm2c}"
W="$(mktemp -d)"; trap 'rm -rf "$W"' EXIT
git -C "$FW" archive HEAD | tar x -C "$W"
cd "$W"
python3 tools/build.py --gen-only > /dev/null
# the plugin's look: a window is one calm surface, no double borders, no studs on the corners (gfx.c cv_window)
python3 - <<'P'
p = 'firmware/src/gfx.c'; s = open(p).read()
i = s.index('static void cv_window('); a = s.index('    int32_t b = border == 1', i); e = s.index('    if (b == 3)                                         /* (the lint', a)
s = s[:i] + 'static void cv_rrect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c, uint16_t under);\n' + s[i:a] + '''    int32_t b = border == 1 ? 1 : 3;
    cv_rect(x, y, w, h, T_BG);
    if (border == 1)
        cv_rect(x, y, w, h, T_SURF);
    else
        cv_rrect(x, y, w, h, 5, T_SURF, T_BG);
''' + s[e:]
open(p, 'w').write(s)
P
cp "$R/engine/plugin_engine.c" .
emcc -O2 -ffp-contract=off -std=gnu99 -w '-DFELUCCA_VERSION="1.4.1"' -I. -Ibuild/gen -Ifirmware/src \
    --no-entry -sSTANDALONE_WASM -sTOTAL_STACK=1048576 -sINITIAL_MEMORY=${MEMORY:-33554432} -sFILESYSTEM=0 -o engine.wasm plugin_engine.c
"$WASM2C" engine.wasm -n gravedrift -o gravedrift_engine.c
cp gravedrift_engine.c gravedrift_engine.h engine.wasm "$R/engine/"
echo "engine: $(wc -c < engine.wasm) B wasm, $(wc -c < gravedrift_engine.c) B of C, from $(git -C "$FW" describe --tags --always)"
