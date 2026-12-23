#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kris Bishop (bk40-home)
# The site's pictures of the screen again (app/site/img), from the firmware itself: after a change to how the screens look.
set -e
cd "$(dirname "$0")/.."
"${PYTHON:-python3}" base/tools/build.py app --host > /dev/null 2>&1
mkdir -p build/pictures app/site/img
app/build/host/obxfm1_host app/site/pictures.txt build/pictures > /dev/null
cp build/pictures/*.png app/site/img/
ls app/site/img
