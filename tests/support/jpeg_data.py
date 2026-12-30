"""Shared JPEG and EXIF fixture builders."""
import io
import struct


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
