"""Run a fresh process per simulated power cycle. No radio or physical GPIO."""
import io
import subprocess
import sys
import zlib
from PIL import Image

image = io.BytesIO()
Image.new("RGB", (32, 48), (206, 50, 30)).save(image, format="JPEG")
outcomes = {
    "dma": b"panel=ERROR stage=start cleanup=OK",
    "spi": b"panel=ERROR stage=start cleanup=OK",
    "busy-high": b"panel=ERROR stage=busy_assert cleanup=OK",
    "busy-low": b"panel=ERROR stage=refresh_ready cleanup=OK",
    "cleanup": b"panel=ERROR stage=cleanup cleanup=ERROR",
    "idle-cleanup": b"panel=ERROR stage=cleanup cleanup=ERROR",
    "write-cleanup": b"panel=ERROR stage=write_frame cleanup=ERROR",
    "ok": b"panel=ASLEEP",
}
for scenario in ["idle", "ram", "awdl", "drop", *outcomes]:
    result = subprocess.run([sys.argv[1], scenario], input=image.getvalue(),
                            stdout=subprocess.PIPE, check=True, timeout=12)
    if scenario in outcomes:
        assert result.stdout.count(b"panel=") == 1 and outcomes[scenario] in result.stdout, result.stdout
    else:
        assert b"panel=" not in result.stdout, result.stdout
print("sketch: boot, idle pins, startup failures, PSRAM, DMA, BUSY, cleanup and one full refresh passed")

# A 32:48 photo fills 384 x 576 pixels at (48, 24). Two pixels share a byte.
for color, pair in [("black", 0x00), ("white", 0x11)]:
    image = io.BytesIO()
    Image.new("RGB", (32, 48), color).save(image, format="JPEG")
    result = subprocess.run([sys.argv[2], "debug"], input=image.getvalue(),
                            stdout=subprocess.PIPE, check=True, timeout=12)
    line = b"\x11" * 24 + bytes([pair]) * 192 + b"\x11" * 24
    frame = b"\x11" * (24 * 240) + line * 576 + b"\x11" * (120 * 240)
    expected = f"panel=SKIPPED frame_bytes=172800 frame_crc32={zlib.crc32(frame):08x}"
    assert result.stdout.count(b"panel=") == 1 and expected.encode() in result.stdout, result.stdout
print("sketch: both debug frames match, no display I/O")
