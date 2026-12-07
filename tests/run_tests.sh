#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# NIMB-101: smoke checks on the built package (the release workflow's test step).
set -e
python3 - <<'PY'
import pathlib
pkg = pathlib.Path("app/build/nimb-101.fwsc")
assert pkg.is_file(), "app/build/nimb-101.fwsc missing (build first)"
data = pkg.read_bytes()
prod = "".join(
    chr((data[i * 48 + 47] - i - 1) & 0xFF)
    for i in range(20)
    if data[i * 48 + 47] != 0x7D
)
assert prod == "FM-1_101000100", prod
assert len(data) > 100000, len(data)
print("ok nimb-101.fwsc identity", prod, len(data), "bytes")
PY
