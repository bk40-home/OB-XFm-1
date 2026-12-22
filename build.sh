#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
# Build the firmware: app/build/obxfm1.fwsc
#   sh build.sh [--release X.Y]
#   JIELI_TOOLCHAIN  JieLi's Linux toolchain (default ~/.jieli/toolchain)      as for M-Vsynth2 and M-vance
#   AC79_SDK         the AC79 SDK's checkout (default ~/fw-AC79_AIoT_SDK)
set -e
cd "$(dirname "$0")"
[ -f base/bsp/chip/fm1_sys.h ] || { echo "build.sh: base/ is empty or incomplete: git submodule update --init --recursive"; exit 1; }
export JIELI_TOOLCHAIN="${JIELI_TOOLCHAIN:-$HOME/.jieli/toolchain}"
export AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}"
PY="${PYTHON:-python3}"
"$PY" -c 'import PIL' 2>/dev/null || { echo "build.sh: $PY has no Pillow (pip3 install Pillow)"; exit 1; }
exec "$PY" base/tools/build.py app "$@"
