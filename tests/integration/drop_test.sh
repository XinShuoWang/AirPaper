#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
src="${DROP_SRC:-$(bash tools/prepare.sh)/src}"
if [[ ! -f "$src/airdrop/core/ad_airpaper.h" ]]; then
  echo "Missing patched ESP32Drop source in $src. Check DROP_SRC." >&2
  exit 1
fi
mkdir -p .work
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Wno-unused-function ${CXXFLAGS:--O2} \
  -Itests/support/drop_host -I"$src/airdrop/core" tests/integration/drop_test.cpp -lz -o .work/drop_test
.work/drop_test
