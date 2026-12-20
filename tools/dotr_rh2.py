#!/usr/bin/env python3
"""Extract and preview Duelists of the Roses RH2 indexed textures."""

from __future__ import annotations

import argparse
import binascii
import math
import struct
import zlib
from dataclasses import dataclass
from pathlib import Path


MAGIC = b"RH2\0"
MAX_IMAGE_CHUNK = 8192


@dataclass(frozen=True)
class Rh2Record:
    index: int
    offset: int
    size: int
    width: int
    height: int
    palette_offset: int
    pixel_packet_offset: int


def u16(data: bytes, offset: int) -> int:
    return struct.unpack_from("<H", data, offset)[0]


def u32(data: bytes, offset: int) -> int:
    return struct.unpack_from("<I", data, offset)[0]


def records(data: bytes) -> list[Rh2Record]:
    found: list[Rh2Record] = []
    cursor = 0
    while True:
        offset = data.find(MAGIC, cursor)
        if offset < 0:
            break
        if offset + 0x58 <= len(data):
            size = u32(data, offset + 0x08)
            width = u16(data, offset + 0x54)
            height = u16(data, offset + 0x56)
            palette_packet = u32(data, offset + 0x18)
            pixel_packet = u32(data, offset + 0x20)
            if (
                0x100 <= size <= len(data) - offset
                and 0 < width <= 2048
                and 0 < height <= 2048
                and palette_packet + 0x260 <= size
                and pixel_packet + 0x60 <= size
            ):
                found.append(
                    Rh2Record(
                        index=len(found),
                        offset=offset,
                        size=size,
                        width=width,
                        height=height,
                        palette_offset=palette_packet + 0x60,
                        pixel_packet_offset=pixel_packet,
                    )
                )
        cursor = offset + 4
    return found


def read_pixels(data: bytes, record: Rh2Record) -> bytes:
    remaining = record.width * record.height
    packet = record.offset + record.pixel_packet_offset
    output = bytearray()
    record_end = record.offset + record.size
    while remaining:
        start = packet + 0x60
        count = min(remaining, MAX_IMAGE_CHUNK)
        end = start + count
        if end > record_end:
            raise ValueError(f"record {record.index}: truncated pixel packet")
        output.extend(data[start:end])
        remaining -= count
        packet = end
    return bytes(output)


def unswizzle_psmt8(source: bytes, width: int, height: int) -> bytes:
    output = bytearray(width * height)
    for y in range(height):
        for x in range(width):
            block = (y & ~0x0F) * width + (x & ~0x0F) * 2
            swap = (((y + 2) >> 2) & 1) * 4
            pos_y = (((y & ~3) >> 1) + (y & 1)) & 7
            column = pos_y * width * 2 + ((x + swap) & 7) * 4
            byte = ((y >> 1) & 1) + ((x >> 2) & 2)
            source_index = block + column + byte
            if source_index < len(source):
                output[y * width + x] = source[source_index]
    return bytes(output)


def unswizzle_psmt8_pages(source: bytes, width: int, height: int) -> bytes:
    page_width = 128
    page_height = 64
    page_bytes = page_width * page_height
    if width % page_width or height % page_height or len(source) != width * height:
        return unswizzle_psmt8(source, width, height)

    output = bytearray(width * height)
    pages_x = width // page_width
    pages_y = height // page_height
    for page_y in range(pages_y):
        for page_x in range(pages_x):
            page_index = page_y * pages_x + page_x
            start = page_index * page_bytes
            page = unswizzle_psmt8(
                source[start : start + page_bytes],
                page_width,
                page_height,
            )
            for row in range(page_height):
                source_start = row * page_width
                destination = (
                    (page_y * page_height + row) * width
                    + page_x * page_width
                )
                output[destination : destination + page_width] = page[
                    source_start : source_start + page_width
                ]
    return bytes(output)


def palette_index_csm1(index: int) -> int:
    return (index & ~0x18) | ((index & 0x08) << 1) | ((index & 0x10) >> 1)


def decode_palette(
    data: bytes,
    record: Rh2Record,
    csm1: bool,
    force_opaque: bool,
) -> list[tuple[int, int, int, int]]:
    start = record.offset + record.palette_offset
    raw = data[start : start + 512]
    if len(raw) != 512:
        raise ValueError(f"record {record.index}: truncated palette")
    result: list[tuple[int, int, int, int]] = []
    for index in range(256):
        source_index = palette_index_csm1(index) if csm1 else index
        value = u16(raw, source_index * 2)
        red = (value & 0x1F) * 255 // 31
        green = ((value >> 5) & 0x1F) * 255 // 31
        blue = ((value >> 10) & 0x1F) * 255 // 31
        alpha = 255 if force_opaque or value & 0x8000 else 0
        result.append((red, green, blue, alpha))
    return result


def rgba_pixels(
    data: bytes,
    record: Rh2Record,
    swizzle: bool,
    csm1: bool,
    force_opaque: bool,
) -> bytes:
    indices = read_pixels(data, record)
    if swizzle:
        indices = unswizzle_psmt8_pages(indices, record.width, record.height)
    palette = decode_palette(data, record, csm1, force_opaque)
    output = bytearray()
    for index in indices:
        output.extend(palette[index])
    return bytes(output)


def png_chunk(kind: bytes, payload: bytes) -> bytes:
    body = kind + payload
    return struct.pack(">I", len(payload)) + body + struct.pack(">I", binascii.crc32(body) & 0xFFFFFFFF)


def write_png(path: Path, width: int, height: int, rgba: bytes) -> None:
    stride = width * 4
    scanlines = b"".join(b"\0" + rgba[y * stride : (y + 1) * stride] for y in range(height))
    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    path.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + png_chunk(b"IHDR", header)
        + png_chunk(b"IDAT", zlib.compress(scanlines, 9))
        + png_chunk(b"IEND", b"")
    )


def composite_on_checker(rgba: bytes, width: int, height: int) -> bytes:
    result = bytearray(rgba)
    for y in range(height):
        for x in range(width):
            pos = (y * width + x) * 4
            alpha = result[pos + 3]
            checker = 24 if ((x // 8) ^ (y // 8)) & 1 else 8
            for channel in range(3):
                result[pos + channel] = (
                    result[pos + channel] * alpha + checker * (255 - alpha)
                ) // 255
            result[pos + 3] = 255
    return bytes(result)


def make_sheet(
    images: list[tuple[Rh2Record, bytes]],
    columns: int,
    tile_size: int,
) -> tuple[int, int, bytes]:
    rows = math.ceil(len(images) / columns)
    width = columns * tile_size
    height = rows * tile_size
    sheet = bytearray(b"\x08\x08\x08\xff" * (width * height))
    for position, (record, rgba) in enumerate(images):
        tile_x = (position % columns) * tile_size
        tile_y = (position // columns) * tile_size
        scale = min(tile_size / record.width, tile_size / record.height)
        draw_width = max(1, int(record.width * scale))
        draw_height = max(1, int(record.height * scale))
        left = tile_x + (tile_size - draw_width) // 2
        top = tile_y + (tile_size - draw_height) // 2
        for y in range(draw_height):
            source_y = y * record.height // draw_height
            for x in range(draw_width):
                source_x = x * record.width // draw_width
                source = (source_y * record.width + source_x) * 4
                destination = ((top + y) * width + left + x) * 4
                sheet[destination : destination + 4] = rgba[source : source + 4]
    return width, height, bytes(sheet)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--start", type=int, default=0)
    parser.add_argument("--limit", type=int)
    parser.add_argument("--swizzle", action="store_true", help="apply a PSMT8 VRAM unswizzle")
    parser.add_argument("--linear-clut", action="store_true", help="do not apply CSM1 palette ordering")
    parser.add_argument("--opaque", action="store_true", help="preview every palette entry as opaque")
    parser.add_argument("--raw", action="store_true", help="also save each declared RH2 record")
    parser.add_argument("--sheet", action="store_true", help="write sheet.png containing all selected records")
    parser.add_argument("--columns", type=int, default=8)
    parser.add_argument("--tile-size", type=int, default=128)
    args = parser.parse_args()

    data = args.archive.read_bytes()
    all_records = records(data)
    selected = all_records[args.start :]
    if args.limit is not None:
        selected = selected[: args.limit]

    args.output.mkdir(parents=True, exist_ok=True)
    sheet_images: list[tuple[Rh2Record, bytes]] = []
    for record in selected:
        rgba = rgba_pixels(data, record, args.swizzle, not args.linear_clut, args.opaque)
        rgba = composite_on_checker(rgba, record.width, record.height)
        stem = f"{record.index:04d}_{record.width}x{record.height}"
        write_png(args.output / f"{stem}.png", record.width, record.height, rgba)
        sheet_images.append((record, rgba))
        if args.raw:
            start = record.offset
            (args.output / f"{stem}.rh2").write_bytes(data[start : start + record.size])

    if args.sheet and sheet_images:
        width, height, rgba = make_sheet(sheet_images, args.columns, args.tile_size)
        write_png(args.output / "sheet.png", width, height, rgba)

    print(f"archive: {args.archive}")
    print(f"records found: {len(all_records)}")
    print(f"records written: {len(selected)}")
    print(f"output: {args.output}")


if __name__ == "__main__":
    main()
