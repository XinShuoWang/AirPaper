#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
# Apply in a disposable copy only. git apply in a subdirectory of a checkout
# would silently skip paths outside that subdirectory. Use --directory from root.
dst=.work/patched
mkdir -p .work
rm -rf "$dst"
cp -R third_party/ESP32Drop "$dst"
git apply --whitespace=nowarn --directory="$dst" patches/esp32drop-stream.patch
test -f "$dst/ESP32Drop/src/airdrop/core/ad_airpaper.h"
grep -q '^#define ESP32DROP_AIRPAPER_STREAM 1' "$dst/ESP32Drop/src/airdrop/port/ad_port_esp32.h"
