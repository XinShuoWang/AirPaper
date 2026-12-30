"""Construct deterministic sender fixtures. The receiver under test is C++."""
import random
import subprocess
import sys
import tempfile
from pathlib import Path
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "support"))
from jpeg_data import exif, jpeg, with_meta

with tempfile.TemporaryDirectory() as directory:
    small, large, progressive = [Path(directory) / f"{name}.jpg"
                                 for name in ("sample", "large", "progressive")]
    image = Image.new("RGB", (160, 120), (255, 0, 0))
    image.paste((0, 255, 0), (80, 0, 160, 120))
    small.write_bytes(with_meta(jpeg(image), exif(1)))
    progressive.write_bytes(jpeg(image, progressive=True))
    data = random.Random(42).randbytes(3024 * 4032 * 3)
    large.write_bytes(jpeg(Image.frombytes("RGB", (3024, 4032), data)))
    del data
    subprocess.run([sys.argv[1], small, large, progressive], timeout=90, check=True)
