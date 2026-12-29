#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
src="${DROP_SRC:-.work/patched/ESP32Drop/src}"
if [[ ! -f "$src/airdrop/core/ad_airpaper.h" ]]; then
  echo "Missing patched ESP32Drop source in $src. Run make prepare or set DROP_SRC." >&2
  exit 1
fi
mkdir -p .work
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Wno-unused-function ${CXXFLAGS:--O2} \
  -Itests/drop_host -I"$src/airdrop/core" tests/drop_test.cpp -lz -o .work/drop_test
.work/drop_test
