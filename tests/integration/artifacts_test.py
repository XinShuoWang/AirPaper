"""Check the three firmware variants, including the isolated display test."""
from hashlib import sha256
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
for suffix in ("", "-debug", "-panel-check"):
    directory = root / "build" / ("esp32s3" + suffix)
    assert (directory / "locations-LICENSE.txt").read_bytes() == (root / "third_party/locations/LICENSE").read_bytes()
    image = directory / ("AirPaper-ESP32S3-N16R8" + suffix + ".bin")
    data = image.read_bytes()
    info = json.loads(image.with_suffix(".json").read_text())
    assert info["file"] == image.name and info["bytes"] == len(data)
    assert info["sha256"] == sha256(data).hexdigest()
    debug, panel_check = suffix == "-debug", suffix == "-panel-check"
    assert info["offset"] == 0 and info["no_panel"] == debug
    assert info["panel_check"] == panel_check
    assert (b"mode=PANEL_CHECK" in data) == panel_check
    assert (b"AirDrop startup failed" in data) != panel_check
    assert (b"mode=NO_PANEL" in data) == debug
    assert (b"largest_internal=" in data) == debug
    assert (b"panel=SKIPPED" in data) == debug
    assert (b"panel=ASLEEP" in data) != debug
    assert (b"panel=ERROR stage=" in data) != debug
    assert all(flag in info["fqbn"] for flag in ("esp32s3", "FlashSize=16M", "PSRAM=opi"))
    assert info["esp32_core"] and info["arduino_cli"]
    if not suffix:
        release = info
    else:
        for key in ("revision", "dirty", "drop_inputs_sha256", "fqbn", "esp32_core"):
            assert info[key] == release[key], f"Mixed build inputs: {key}"
    print(f"{image.name}: valid manifest, size, variant and digest")
