"""Shared JPEG and EXIF fixture builders."""
import io
import struct


def jpeg(image, **kwargs):
    buf = io.BytesIO()
    image.save(buf, "JPEG", quality=91, **kwargs)
    return buf.getvalue()


def segment(marker, data):
    return b"\xff" + bytes([marker]) + struct.pack(">H", 2 + len(data)) + data


def exif(orientation, date=b"2024:02:29 19:34:00", endian="<", ptr=None, gps=None):
    def pack(fmt, *args):
        return struct.pack(endian + fmt, *args)

    def dms(degrees):
        # Unsigned rational degrees, minutes, seconds to 1/10000 second.
        minutes, seconds = divmod(round(abs(degrees) * 3600 * 10000), 60 * 10000)
        return pack("6I", minutes // 60, 1, minutes % 60, 1, seconds, 10000)

    tiff = (b"II" if endian == "<" else b"MM") + pack("HI", 42, 8)
    entries = 1 + (date is not None) + (gps is not None)
    offset = 8 + 2 + 12 * entries + 4
    tiff += pack("H", entries) + pack("HHIHH", 0x0112, 3, 1, orientation, 0)
    data = b""
    if date is not None:
        tiff += pack("HHII", 0x8769, 4, 1, offset)
        data = pack("HHHIII", 1, 0x9003, 2, 20, offset + 18 if ptr is None else ptr, 0)
        data += date + b"\0"
    if gps is not None:
        lat, lon = gps
        start = offset + len(data)
        tiff += pack("HHII", 0x8825, 4, 1, start)
        data += pack("H", 4)
        data += pack("HHIc3x", 1, 2, 2, b"S" if lat < 0 else b"N")
        data += pack("HHII", 2, 5, 3, start + 54)
        data += pack("HHIc3x", 3, 2, 2, b"W" if lon < 0 else b"E")
        data += pack("HHIII", 4, 5, 3, start + 54 + 24, 0)
        data += dms(lat) + dms(lon)
    return segment(0xE1, b"Exif\0\0" + tiff + pack("I", 0) + data)


def with_meta(data, *segments):
    return data[:2] + b"".join(segments) + data[2:]
