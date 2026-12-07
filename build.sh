#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# NIMB-101: build through fm1-base (the base/ submodule).
#   ./build.sh [--release X.Y] [--rfm1] [--web] ...
set -e
cd "$(dirname "$0")"
exec python3 base/tools/build.py app "$@"
