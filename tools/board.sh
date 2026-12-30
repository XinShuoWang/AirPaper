#!/usr/bin/env bash
# Compile with the local streaming adapter, even if Arduino also has a stock ESP32Drop.
set -euo pipefail
cd "$(dirname "$0")/.."
cli=${ARDUINO_CLI:-arduino-cli}
if ! command -v "$cli" >/dev/null; then
    if [[ -x "/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli" ]]; then
        cli="/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli"
    else
        echo "Arduino CLI missing. See docs/firmware.md for setup." >&2
        exit 127
    fi
fi
url=https://espressif.github.io/arduino-esp32/package_esp32_index.json
fqbn=esp32:esp32:esp32s3:FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi,USBMode=hwcdc,CDCOnBoot=cdc
variant=
flags=-ffp-contract=off
case "${1:-build}" in
    setup)
        "$cli" core update-index --additional-urls "$url"
        "$cli" core install esp32:esp32@3.3.8 --additional-urls "$url"
        exit ;;
    build) ;;
    build-debug)
        variant=-debug
        flags+=" -DAIRPAPER_NO_PANEL=1" ;;
    build-panel-check)
        variant=-panel-check
        flags+=" -DAIRPAPER_PANEL_CHECK=1" ;;
    flash) : "${2:?supply a serial port as the second argument}" ;;
    *) echo "Usage: bash tools/board.sh setup | build | build-debug | build-panel-check | flash PORT" >&2; exit 2 ;;
esac
library=$(bash tools/prepare.sh)
# Keep Arduino's object cache tied to the same ESP32Drop revision as its headers.
revision=$(basename "$(dirname "$library")")
out="$PWD/build/esp32s3$variant"
mkdir -p "$out"
"$cli" compile --fqbn "$fqbn" --library "$PWD/$library" \
    --build-path "$PWD/build/arduino$variant/$revision" \
    --build-property "compiler.cpp.extra_flags=$flags" \
    --output-dir "$out" firmware/AirPaper
test -s "$out/AirPaper.ino.bin"
python3 tools/merged.py "esp32s3$variant" --metadata "$cli" "$fqbn" "$revision"
cp third_party/locations/LICENSE "$out/locations-LICENSE.txt"
if [[ ${1:-} == flash ]]; then
    "$cli" upload --fqbn "$fqbn" --port "$2" --input-dir "$out" firmware/AirPaper
fi
