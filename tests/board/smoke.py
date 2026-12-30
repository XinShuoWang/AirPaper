"""Run a fresh process per simulated power cycle. No radio or physical GPIO."""
import io
import subprocess
import sys
import zlib
from PIL import Image

image = io.BytesIO()
Image.new("RGB", (32, 48), (206, 50, 30)).save(image, format="JPEG")
for scenario in ["ram", "awdl", "drop", "dma", "spi", "ok"]:
    result = subprocess.run([sys.argv[1], scenario], input=image.getvalue(),
                            stdout=subprocess.PIPE, check=True, timeout=12)
    if scenario in ("dma", "spi", "ok"):
        expected = b"panel=ASLEEP" if scenario == "ok" else b"panel=ERROR"
        assert expected in result.stdout, result.stdout
print("sketch: boot, startup failures, PSRAM, DMA, PCB20261113 and one full refresh passed")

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
