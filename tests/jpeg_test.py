"""Run the real firmware JPEG decoder with deterministic in-memory test vectors."""
import io
import os
import random
import struct
import subprocess
import sys
from PIL import Image, ImageOps


def jpeg(image, **kwargs):
    buf = io.BytesIO()
    image.save(buf, "JPEG", quality=91, **kwargs)
    return buf.getvalue()


def segment(marker, data):
    return b"\xff" + bytes([marker]) + struct.pack(">H", 2 + len(data)) + data


def exif(orientation, date=b"2024:02:29 19:34:00", endian="<", ptr=56):
    def pack(fmt, *args):
        return struct.pack(endian + fmt, *args)

    tiff = (b"II" if endian == "<" else b"MM") + pack("HI", 42, 8)
    tiff += pack("H", 2) + pack("HHIHH", 0x0112, 3, 1, orientation, 0)
    tiff += pack("HHIII", 0x8769, 4, 1, 38, 0)
    tiff += pack("HHHIII", 1, 0x9003, 2, 20, ptr, 0) + date + b"\0"
    return segment(0xE1, b"Exif\0\0" + tiff)


def with_meta(data, *segments):
    return data[:2] + b"".join(segments) + data[2:]


def run(data, chunk=1024, fail=False):
    result = subprocess.run([sys.argv[1], str(chunk)], input=data, capture_output=True,
                            timeout=30)
    assert result.returncode == int(fail) and not result.stderr, (
        result.returncode, result.stdout[:32], result.stderr[:4096])
    if fail:
        return
    header, rgb = result.stdout.split(b"\n", 1)
    x, y, w, h, date = header.decode().split(" ")
    assert len(rgb) == 432 * 576 * 3
    return tuple(map(int, [x, y, w, h])), date, Image.frombytes("RGB", (432, 576), rgb)


def quadrants(size):
    w, h = size
    im = Image.new("RGB", size)
    for x, y, color in [(0, 0, "red"), (1, 0, "lime"), (0, 1, "blue"), (1, 1, "yellow")]:
        im.paste(color, (x * w // 2, y * h // 2, (x + 1) * w // 2, (y + 1) * h // 2))
    return im


def main():
    source = quadrants((96, 72))
    base = jpeg(source)
    for orientation in range(1, 9):
        metadata = exif(orientation, endian="<" if orientation % 2 else ">")
        data = with_meta(base, segment(0xE1, b"xmp" * 3000), metadata)
        bounds, date, canvas = run(data, chunk=orientation)
        assert bounds == ((0, 126, 432, 324) if orientation <= 4 else (0, 0, 432, 576))
        assert date == "2024.02.29"
        expected = ImageOps.exif_transpose(Image.open(io.BytesIO(data)))
        x, y, w, h = bounds
        for u, v in [(1, 1), (3, 1), (1, 3), (3, 3)]:
            ref = expected.getpixel((expected.width * u // 4, expected.height * v // 4))
            got = canvas.getpixel((x + w * u // 4, y + h * v // 4))
            assert max(abs(a - b) for a, b in zip(ref, got)) < 8, (orientation, ref, got)
        if y:
            assert canvas.getpixel((123, y - 1)) == canvas.getpixel((251, y + h)) == (255,) * 3

    for metadata in [b"", exif(9, b"2025:02:29 11:11:11"), exif(1, b"2025:05:09 25:11:11"),
                     exif(6, ptr=0xfffffff0), segment(0xE1, b"Exif\0\0MM\0*\xff\xff\xff\xff")]:
        assert run(with_meta(base, metadata))[1] == ""
    assert run(with_meta(base, exif(1, b"2000:02:29 23:59:59")))[1] == "2000.02.29"
    assert run(with_meta(base, exif(1, b"1900:02:29 23:59:59")))[1] == ""

    for fmt in (0, 1, 2):
        data = jpeg(quadrants((1201, 907)), subsampling=fmt, optimize=True)
        assert run(data, chunk=17)[0] == (0, 125, 432, 326)
    assert run(jpeg(Image.new("L", (1, 1), 90)))[0] == (0, 72, 432, 432)
    assert run(jpeg(Image.new("L", (1, 16384), 127)))[0] == (215, 0, 1, 576)
    # Pillow versions before 10.2 ignore restart_marker_blocks.
    assert run(jpeg(source, restart_marker_blocks=2))[0] == (0, 126, 432, 324)

    # 1/4: an actual >8 MiB JPEG scan. Use seeded noise, without APP padding.
    size = (3024, 4032)
    noisy = Image.frombytes("RGB", size, random.Random(42).randbytes(3024 * 4032 * 3))
    large = jpeg(noisy)
    del noisy
    assert len(large) > 8 * 1024 * 1024
    assert run(large, chunk=701)[0] == (0, 0, 432, 576)
    del large

    # 1/8 and repeated maximum-length APP segments.
    large = jpeg(quadrants((6048, 8064)))
    padded = with_meta(large, segment(0xE2, b"z" * 65533) * 129)
    bounds, _, photo = run(padded, chunk=701)
    assert bounds == (0, 0, 432, 576)
    assert photo.getpixel((431, 575))[2] < 10 and photo.getpixel((0, 0))[0] > 240

    iterations = int(os.environ.get("AIRPAPER_MUTATIONS", "0"))
    if iterations:
        for fmt in range(3):
            noise = random.Random(fmt).randbytes(63 * 53 * 3)
            im = Image.frombytes("RGB", (63, 53), noise)
            seed = jpeg(im, subsampling=fmt, restart_marker_blocks=4, optimize=fmt == 1)
            subprocess.run([sys.argv[1], "--mutate", str(iterations)], check=True,
                           input=with_meta(seed, exif(6)))

    sof = base.index(b"\xff\xc0")
    def dimensions(w, h):
        return base[:sof + 5] + struct.pack(">HH", h, w) + base[sof + 9:]
    for broken in [b"", b"not JPEG", b"\x89PNG\r\n\x1a\n", b"junk" + base, base[:-1],
                   base[:-2], base[:-40] + b"\xff\xd9", base + b"trailer", base + base,
                   jpeg(source, progressive=True), dimensions(0, 1), dimensions(16385, 1),
                   dimensions(8000, 8001), with_meta(base, b"\xff\xe1\xff\xff"),
                   with_meta(base, segment(0xC0, b"\x08")),
                   with_meta(base, segment(0xC4, b"\0\x02" + b"\0" * 17)),
                   with_meta(base, segment(0xDB, b"\0" * 65))]:
        run(broken, chunk=13, fail=True)
    print("jpeg: orientation 1–8, EXIF, layouts, large images, short reads and malformed files passed")


if __name__ == "__main__":
    main()
