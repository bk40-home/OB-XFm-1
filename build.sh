#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
# Build the firmware: app/build/obxfm1.fwsc
#   sh build.sh [--release X.Y]
#   FM1B_TOOLCHAIN   open (default): tidelands/pi32v2-llvm, fetched once, pinned, into ~/.pi32v2-llvm      as for M-Vsynth2
#                    jieli: JieLi's, from JIELI_TOOLCHAIN (default ~/.jieli/toolchain)
#   AC79_SDK         the AC79 SDK's checkout, for the package's boot files (default ~/fw-AC79_AIoT_SDK)
set -e
cd "$(dirname "$0")"
TAG=pi32v2-23.1.8-6
SHA=18573c12d80b9c94d69b5a977e6a1f971d8c79729eec958a7bf882fe6d35a983
[ -f base/bsp/chip/fm1_sys.h ] || { echo "build.sh: base/ is empty or incomplete: git submodule update --init --recursive"; exit 1; }
export AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}"
PY="${PYTHON:-python3}"
"$PY" -c 'import PIL' 2>/dev/null || { echo "build.sh: $PY has no Pillow (pip3 install Pillow)"; exit 1; }
export FM1B_TOOLCHAIN="${FM1B_TOOLCHAIN:-open}"
if [ "$FM1B_TOOLCHAIN" = open ]; then
    if [ -z "$FM1B_OPEN_TC" ]; then
        D="$HOME/.pi32v2-llvm/$TAG"
        if [ ! -x "$D/bin/clang" ]; then
            F="pi32v2-llvm-${TAG#pi32v2-}-linux-x64.tar.xz"
            echo "build.sh: fetching $F (67 MB, once) into $D"
            mkdir -p "$D.new"
            curl --proto '=https' -fL --retry 3 -o "$D.tar.xz" "https://github.com/tidelands/pi32v2-llvm/releases/download/$TAG/$F"
            echo "$SHA  $D.tar.xz" | sha256sum -c - || { echo "build.sh: wrong checksum, not unpacked"; exit 1; }
            tar -xJf "$D.tar.xz" -C "$D.new" --strip-components=1
            [ -x "$D.new/bin/clang" ] || { echo "build.sh: no bin/clang in the package"; exit 1; }
            mv "$D.new" "$D"
        fi
        export FM1B_OPEN_TC="$D/bin"
    fi
else
    export JIELI_TOOLCHAIN="${JIELI_TOOLCHAIN:-$HOME/.jieli/toolchain}"
fi
echo "toolchain: $FM1B_TOOLCHAIN"
exec "$PY" base/tools/build.py app "$@"
