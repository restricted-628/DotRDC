"""Convert the source name editor's fixed tint rows into precolored PAL8 tiles."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

from cook_duel_panels import twiddled
from cook_practice import ELF
from monster_inventory import image_reader

WINDOW_SHA = "1b391c954edaa092b3a83dd7a3519dac3134dc1b94f95f65cc173ed2d9d96c74"
PATH = "UI/NAMETILE.PVR"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def encode(executable, windows):
    if sha(executable) != ELF or sha(windows) != WINDOW_SHA:
        raise ValueError("unexpected source executable or converted window surfaces")
    read = image_reader(executable)
    source = read(0x29a930, 38)
    sprite, = struct.unpack_from("<H", source, 36)
    atlas = read(0x2950a0 + sprite * 20, 20)
    u, v, width, height = struct.unpack_from("<4h", atlas)
    slot, = struct.unpack_from("<H", atlas, 16)
    if (u, v, width, height, slot) != (192, 176, 28, 28, 0):
        raise ValueError("unexpected name tile source")
    palette = struct.unpack_from("<256I", windows, 1024)
    tile = [palette[windows[67584 + twiddled(u + x, v + y, 256)]]
            for y in range(height) for x in range(width)]
    if any(color >> 24 != 255 for color in tile):
        raise ValueError("the tile must be opaque")

    output = bytearray(128 * 128)
    colors = {0: 0}
    for row, (red, green, blue) in enumerate(struct.iter_unpack("<3h", read(0x29a7f0, 60))):
        gain = [(value >> 1) * 3 for value in (red, green, blue)]
        origin_x, origin_y = (row % 4) * 28, (row // 4) * 28
        for point, base in enumerate(tile):
            channels = [min(255, (base >> shift & 255) * factor >> 7)
                        for shift, factor in zip((16, 8, 0), gain, strict=True)]
            color = 0xff000000 | channels[0] << 16 | channels[1] << 8 | channels[2]
            idx = colors.setdefault(color, len(colors))
            if idx > 255:
                raise ValueError("name tile palette exceeds PAL8")
            x, y = point % width, point // width
            output[twiddled(origin_x + x, origin_y + y, 128)] = idx
    encoded_palette = struct.pack("<256I", *colors, *([0] * (256 - len(colors))))
    return encoded_palette, bytes(output), len(colors)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("windows", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    palette, texture, used = encode(args.executable.read_bytes(), args.windows.read_bytes())
    package = palette.ljust(2048, b"\0") + texture
    path = args.output / PATH
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(package)
    ranges = [dict(offset=offset, bytes=size, sha256=sha(package[offset:offset + size]))
              for offset, size in ((0, 2048), (2048, len(texture)))]
    manifest = dict(path="/cd/" + PATH, bytes=len(package), sha256=sha(package), colors=used,
                    width=128, height=128, format="PAL8", ranges=ranges)
    (args.output / "ranges.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print(f"{sha(package)} {PATH} {len(package)} bytes, {used} colors")


if __name__ == "__main__":
    main()
