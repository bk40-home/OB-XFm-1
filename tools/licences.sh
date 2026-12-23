#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
# What a release has to go out with (LICENSING.md), as one text:   sh tools/licences.sh > obxfm1-X.Y-licences.txt
set -e
cd "$(dirname "$0")/.."
echo "OB-X FM-1. Its source: https://github.com/bk40-home/OB-XFm-1"
for f in LICENSING.md docs/licences/hexefx-MIT.txt base/NOTICE base/bsp/NOTICE LICENSE base/LICENSE base/LICENSES/*.txt; do
    printf '\n\n======== %s ========\n\n' "$f"
    cat "$f"
done
