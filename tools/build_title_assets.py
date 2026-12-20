#!/usr/bin/env python3
"""Build Dreamcast-ready title assets from the user's original TEXETC.MRG."""

from __future__ import annotations

import argparse
import struct
from pathlib import Path

import dotr_rh2


SCREEN_WIDTH = 640
SCREEN_HEIGHT = 480


def rgb565(red: int, green: int, blue: int) -> int:
    return ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3)


def encode_rgb565(rgba: bytes, width: int, height: int, output_height: int | None = None) -> bytes:
    output_height = output_height or height
    output = bytearray(width * output_height * 2)
    for y in range(output_height):
        source_y = y * height // output_height
        for x in range(width):
            source = (source_y * width + x) * 4
            alpha = rgba[source + 3]
            if alpha:
                value = rgb565(rgba[source], rgba[source + 1], rgba[source + 2])
                struct.pack_into("<H", output, (y * width + x) * 2, value)
    return bytes(output)


def alpha_plane(rgba: bytes) -> bytes:
    return bytes(rgba[index] for index in range(3, len(rgba), 4))


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("texetc", type=Path, help="path to DATA/TEXETC.MRG")
    parser.add_argument("output", type=Path, help="disc ASSETS output directory")
    args = parser.parse_args()

    data = args.texetc.read_bytes()
    records = dotr_rh2.records(data)
    if len(records) < 2:
        raise SystemExit("TEXETC.MRG does not contain the expected title records")

    title = records[0]
    menu = records[1]
    if (title.width, title.height) != (640, 448):
        raise SystemExit(f"unexpected title dimensions: {title.width}x{title.height}")
    if (menu.width, menu.height) != (256, 256):
        raise SystemExit(f"unexpected menu dimensions: {menu.width}x{menu.height}")

    title_rgba = dotr_rh2.rgba_pixels(data, title, True, True, False)
    menu_rgba = dotr_rh2.rgba_pixels(data, menu, True, True, False)

    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "TITLE.RGB").write_bytes(
        encode_rgb565(title_rgba, SCREEN_WIDTH, title.height, SCREEN_HEIGHT)
    )
    (args.output / "MENU.RGB").write_bytes(
        encode_rgb565(menu_rgba, menu.width, menu.height)
    )
    (args.output / "MENU.A8").write_bytes(alpha_plane(menu_rgba))

    print(f"TITLE.RGB: {SCREEN_WIDTH}x{SCREEN_HEIGHT} RGB565")
    print(f"MENU.RGB: {menu.width}x{menu.height} RGB565")
    print(f"MENU.A8: {menu.width}x{menu.height} alpha")
    print(f"output: {args.output}")


if __name__ == "__main__":
    main()
