"""Prepare the two owner-supplied Maple images at their native pixel size."""
import argparse
import hashlib
from pathlib import Path
import struct

from maple_art import SIZE, argb1555, read_sprite


def native_sprite(name):
    pixels = read_sprite(name)
    if name == "maple-controller.png":
        # RGB sampled from the generated face-button edit reference. Keep the
        # owner's shell and transparency and only touch the four 2x2 caps.
        buttons = (
            (25, 9, (8, 219, 4)),    # Y
            (22, 12, (253, 242, 9)), # X
            (28, 12, (19, 78, 250)), # B
            (25, 15, (252, 2, 2)),   # A
        )
        for x, y, rgb in buttons:
            for py in (y, y + 1):
                for px in (x, x + 1):
                    offset = py * SIZE + px
                    if pixels[offset][3] != 255:
                        raise ValueError("face button is outside the opaque controller")
                    pixels[offset] = (*rgb, 255)
    output = bytearray(SIZE * SIZE * 2)
    for i, pixel in enumerate(pixels):
        x, y = i % SIZE, i // SIZE
        index = sum((((x >> b) & 1) << 1 | ((y >> b) & 1)) << (2 * b) for b in range(5))
        struct.pack_into("<H", output, index * 2, argb1555(pixel))
    return bytes(output)


def cook(output):
    output.mkdir(exist_ok=True, parents=True)
    (output / "UI").mkdir(exist_ok=True)
    pad = native_sprite("maple-controller.png")
    (output / "UI/MAPLEPAD.PVR").write_bytes(pad)
    print("UI/MAPLEPAD.PVR", len(pad), hashlib.sha256(pad).hexdigest())

    texture = native_sprite("vmu.png")
    (output / "VMU.PVR").write_bytes(texture)
    lines = ["static const _Alignas(32) uint8_t dotr_save_vmu_pixels[] = {"]
    for i in range(0, len(texture), 16):
        lines.append("    " + ", ".join(f"0x{v:02x}" for v in texture[i:i + 16]) + ",")
    lines.extend(("};", ""))
    (output / "save_vmu.generated.h").write_text("\n".join(lines))
    print("VMU.PVR", len(texture), hashlib.sha256(texture).hexdigest())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    cook(parser.parse_args().output)
