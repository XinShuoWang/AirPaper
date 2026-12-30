"""Verify the Arduino flash layout and export only the populated prefix."""
import argparse
import json
import subprocess
from hashlib import sha256
from pathlib import Path
from struct import unpack_from

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("target", nargs="?", default="esp32s3", choices=("esp32s3", "esp32s3-debug", "esp32s3-panel-check"))
parser.add_argument("--metadata", nargs=3, metavar=("CLI", "FQBN", "DROP_KEY"))
args = parser.parse_args()
target = args.target
root = Path(__file__).resolve().parents[1] / "build" / target
image = (root / "AirPaper.ino.merged.bin").read_bytes()
if len(image) != 16 * 1024 * 1024:
    raise SystemExit("Expected Arduino 16 MiB merged image")
for offset, suffix in [(0, "bootloader.bin"), (0x8000, "partitions.bin"), (0x10000, "bin")]:
    data = (root / ("AirPaper.ino." + suffix)).read_bytes()
    if not data or image[offset:offset + len(data)] != data:
        raise SystemExit(f"Merged image mismatch at {offset:#x}")
    if offset != 0x8000:
        if data[0] != 0xe9 or unpack_from("<H", data, 12)[0] != 9 or data[3] >> 4 != 4:
            raise SystemExit(f"Expected ESP32-S3 16 MiB header at {offset:#x}")
        if data[23] != 1 or sha256(data[:-32]).digest() != data[-32:]:
            raise SystemExit(f"Invalid image hash at {offset:#x}")

if not any(image[0x8000 + n:0x8004 + n] == b"\xaa\x50\x00\x10" and
           unpack_from("<II", image, 0x8004 + n) == (0x10000, 0x300000)
           for n in range(0, 0xc00, 32)):
    raise SystemExit("Missing expected app partition")
if all(byte == 255 for byte in image[0xe000:0x10000]):
    raise SystemExit("Missing OTA selection block")
end = 0x10000 + len(data)
if len(data) > 0x300000 or image[end:].strip(b"\xff"):
    raise SystemExit("Application too large or unexpected data after it")
suffix = target[len("esp32s3"):]
output = root / f"AirPaper-ESP32S3-N16R8{suffix}.bin"
output.write_bytes(image[:end])
print(f"{output.name}  offset=0x0 bytes={end} sha256={sha256(image[:end]).hexdigest()}")

# Only a fresh compile can attest which toolchain and source tree produced it.
if args.metadata:
    cli, fqbn, drop_key = args.metadata
    project = root.parents[1]

    def run(*command):
        return subprocess.check_output(command, cwd=project, text=True).strip()

    platforms = json.loads(run(cli, "core", "list", "--format", "json"))["platforms"]
    core = next(p for p in platforms if p["id"] == "esp32:esp32")
    tracked = (project / ".git").exists()
    info = {
        "file": output.name, "bytes": end, "offset": 0,
        "sha256": sha256(image[:end]).hexdigest(), "no_panel": suffix == "-debug",
        "panel_check": suffix == "-panel-check",
        "revision": run("git", "rev-parse", "HEAD") if tracked else None,
        "dirty": bool(run("git", "status", "--porcelain", "--", "firmware", "tools",
                          "third_party", "patches", "Makefile")) if tracked else None,
        "fqbn": fqbn, "arduino_cli": run(cli, "version"),
        "esp32_core": core["installed_version"], "drop_inputs_sha256": drop_key,
    }
    output.with_suffix(".json").write_text(json.dumps(info, indent=2) + "\n")
