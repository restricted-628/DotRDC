"""Decode the port's small RGBA Maple sprites on the build host."""
from pathlib import Path
import struct
import zlib

ASSETS = Path(__file__).resolve().parents[1] / "assets"
SIZE = 32


def paeth(left, above, upper_left):
    estimate = left + above - upper_left
    return min((left, above, upper_left), key=lambda value: abs(estimate - value))


def read_sprite(name):
    png = (ASSETS / name).read_bytes()
    if png[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"{name}: expected PNG")
    at = 8
    tag = declaration = None
    compressed = bytearray()
    while at + 12 <= len(png):
        length = int.from_bytes(png[at:at + 4], "big")
        end = at + 12 + length
        tag = png[at + 4:at + 8]
        body = png[at + 8:end - 4]
        if end > len(png) or zlib.crc32(tag + body) != int.from_bytes(png[end - 4:end], "big"):
            raise ValueError(f"{name}: invalid PNG chunk")
        if tag == b"IHDR":
            declaration = struct.unpack(">IIBBBBB", body)
        elif tag == b"IDAT":
            compressed.extend(body)
        elif tag == b"IEND":
            break
        at = end
    if declaration != (SIZE, SIZE, 8, 6, 0, 0, 0) or tag != b"IEND":
        raise ValueError(f"{name}: expected a 32x32 RGBA sprite")
    stride = SIZE * 4
    raw = zlib.decompress(compressed)
    if len(raw) != SIZE * (stride + 1):
        raise ValueError(f"{name}: invalid pixel data")
    above = bytearray(stride)
    pixels = []
    for y in range(SIZE):
        row = raw[y * (stride + 1):(y + 1) * (stride + 1)]
        kind = row[0]
        if kind > 4:
            raise ValueError(f"{name}: invalid PNG filter")
        scan = bytearray(stride)
        for i, value in enumerate(row[1:]):
            l = scan[i - 4] if i >= 4 else 0
            u = above[i]
            ul = above[i - 4] if i >= 4 else 0
            predictors = (0, l, u, (l + u) // 2, paeth(l, u, ul))
            scan[i] = (value + predictors[kind]) & 255
        pixels.extend(struct.iter_unpack("4B", scan))
        above = scan
    return pixels


def argb1555(pixel):
    r, g, b, alpha = pixel
    if not alpha:
        return 0
    r5, g5, b5 = ((value * 31 + 127) // 255 for value in (r, g, b))
    return 0x8000 | r5 << 10 | g5 << 5 | b5
