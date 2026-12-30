"""Compare fixed reference frames with both preview and the headless sketch."""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image, ImageChops

fixtures = Path(__file__).resolve().parents[1] / "fixtures"
preview, sketch = sys.argv[1:]
with tempfile.TemporaryDirectory() as tmp:
    ppm = Path(tmp) / "preview.ppm"
    cases = (fixtures / "frames.txt").read_text().splitlines()
    assert cases, "No reference frames"
    for line in cases:
        name, expected_crc = line.split()
        jpeg = fixtures / f"{name}.jpg"
        subprocess.run([preview, jpeg, ppm], check=True, timeout=10)
        with Image.open(ppm) as actual, Image.open(jpeg.with_suffix(".png")) as expected:
            assert actual.size == expected.size == (480, 720)
            delta = ImageChops.difference(expected.convert("RGB"), actual).getbbox()
            assert delta is None, f"{name}: preview differs in rectangle {delta}"
        ppm.unlink()

        result = subprocess.run([sketch, "debug"], input=jpeg.read_bytes(),
                                check=True, timeout=12, capture_output=True)
        frames = re.findall(r"^panel=SKIPPED frame_bytes=172800 frame_crc32=([0-9a-f]{8})$",
                            result.stdout.decode(), re.MULTILINE)
        assert frames == [expected_crc], (name, expected_crc, frames)
        print(f"{name}: exact RGB preview and packed frame CRC32 {expected_crc}")
