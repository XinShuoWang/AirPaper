"""Run a fresh process per simulated power cycle. No radio or physical GPIO."""
import io
import subprocess
import sys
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
