#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
# The patches against OB-Xf's own files, on this computer (no FM-1, no JieLi toolchain).
#   sh tools/patch/check.sh [OB-Xf checkout]          (default: ../OB-Xf; pinned: d7b28e5)
# After a change to tools/patch/ox_params.py or the banks: python3 tools/patch/gen_patches.py, then this.
set -e
cd "$(dirname "$0")/../.."
O=$(cd "${1:-../OB-Xf}" && pwd)
OUT=build/patch
mkdir -p "$OUT"
cc -std=c99 -O2 -Wall -Wextra -Werror -Wdouble-promotion -Wconversion -pedantic -Iapp/patch -Iapp/patch/gen \
   tests/patch_test.c app/patch/ox_patch.c app/patch/gen/ox_params.c app/patch/gen/ox_factory.c -o "$OUT/patch_test"
"$OUT/patch_test"
"$OUT/patch_test" --dump > "$OUT/dump.tsv"
python3 tools/patch/check.py "$O" "$OUT/dump.tsv" app/patch/gen
# the library page reads the same files: the same records (needs Node and fm1-kit beside this repo)
KIT="${FM1_KIT:-../fm1-kit}"
if command -v node > /dev/null && [ -f "$KIT/library/model.js" ]; then
    python3 tools/gen_library_page.py --data "$OUT/library.json"
    DIR="$O/assets/installer/Surge Synth Team/OB-Xf/Patches"
    node tests/library_test.js "$OUT/library.json" "$KIT" --files "$DIR" "$OUT/page.tsv"
    python3 tools/patch/check_page.py "$DIR" "$OUT/page.tsv"
fi
