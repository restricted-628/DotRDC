"""Cook the owner-authored save spiral source texture into the native UI atlas."""

import argparse
import hashlib
import math
from pathlib import Path
import struct

SOURCE_SHA256 = "8c8c279ad4eb9ab9bee8be4f1d714da09e64f271ce322343cbd1be678434e808"
SIZE = 32
ATLAS_SIZE = 128
INTRO_FRAMES = 24
# The reveal follows the center of the supplied stroke, from its inner
# tip to its outer tip. Coverage and color always come from the texture.
STROKE = (
    (17, 12.5), (15, 13), (13, 14), (12.8, 16), (14, 17.6), (17, 18),
    (19, 17), (20.5, 15), (21, 12.5), (19.5, 10), (17.5, 9), (14, 8.8),
    (11, 10), (8.8, 12.5), (8.8, 16), (10, 19), (12.5, 21), (16, 22),
    (20, 21.5), (23, 19), (24, 16), (24.5, 12), (23.5, 9), (21.5, 6),
    (18, 4.8), (14, 4.7), (10, 5.5), (7, 7.5), (5.5, 10), (5, 14),
    (5, 17), (6.5, 21), (9, 24), (13, 26), (17, 26), (22, 25.5),
    (26, 23), (28.5, 20), (29.5, 17), (30, 14),
)
WHITE = 0x0fff


def morton(x, y, bits):
    return sum((((x >> bit) & 1) * 2 + ((y >> bit) & 1)) << (2 * bit)
               for bit in range(bits))


def decode(source):
    data = source.read_bytes()
    if hashlib.sha256(data).hexdigest() != SOURCE_SHA256:
        raise ValueError("unexpected save spiral source texture")
    codebook = struct.unpack_from("<1024H", data, 28)
    indices = data[2076:]
    # Decode the whole upper-right cell in its stored orientation.
    # Index and codebook words are both Y-first.
    return tuple(tuple(codebook[4 * indices[morton((x + 96) // 2, y // 2, 6)] +
                                morton(x % 2, y % 2, 1)]
                       for x in range(SIZE)) for y in range(SIZE))


def reveal_frames(source):
    segments = []
    length = 0.0
    for (x, y), (end_x, end_y) in zip(STROKE, STROKE[1:]):
        dx, dy = end_x - x, end_y - y
        span = math.hypot(dx, dy)
        segments.append((x, y, dx, dy, span, length))
        length += span

    distances = {}
    for y, row in enumerate(source):
        for x, word in enumerate(row):
            if word >> 12 == 0:
                continue
            candidates = []
            for sx, sy, dx, dy, span, start in segments:
                fraction = ((x - sx) * dx + (y - sy) * dy) / (span * span)
                fraction = min(1.0, max(0.0, fraction))
                distance = (x - sx - fraction * dx) ** 2 + (y - sy - fraction * dy) ** 2
                candidates.append((distance, start + fraction * span))
            distances[x, y] = min(candidates)[1]

    # Fade the moving tip over five texels, preserving the source alpha
    # behind it. The final frame keeps the full decoded source coverage.
    for stage in range(INTRO_FRAMES):
        front = 1.5 + stage * (length + 1.0) / INTRO_FRAMES
        yield tuple(tuple(
            WHITE | (round((word >> 12) *
                           min(1.0, max(0.0, (front - distances.get((x, y), front)) / 5))) << 12)
            for x, word in enumerate(row)) for y, row in enumerate(source))
    yield source


def pack(frames):
    crops = []
    for i, frame in enumerate(frames):
        if i == len(frames) - 1:
            crops.append((0, 0, SIZE, SIZE))
            continue
        visible = [(x, y) for y, row in enumerate(frame) for x, word in enumerate(row)
                   if word >> 12]
        xs, ys = zip(*visible)
        crops.append((min(xs) - 1, min(ys) - 1, max(xs) + 2, max(ys) + 2))

    rows = [0] * ATLAS_SIZE
    texels = [WHITE] * (ATLAS_SIZE * ATLAS_SIZE)
    placements = [None] * len(frames)
    # Place the larger crops first, with transparent gutters from the source.
    for i in sorted(range(len(frames)), key=lambda i: (-crops[i][3] + crops[i][1], i)):
        x0, y0, x1, y1 = crops[i]
        width, height = x1 - x0, y1 - y0
        mask = (1 << width) - 1
        placement = next(((x, y) for y in range(ATLAS_SIZE - height + 1)
                          for x in range(ATLAS_SIZE - width + 1)
                          if not any(row & (mask << x) for row in rows[y:y + height])), None)
        if placement is None:
            raise ValueError("save reveal stages do not fit the atlas")
        left, top = placement
        placements[i] = (left, top, width, height, x0, y0)
        for dy in range(height):
            rows[top + dy] |= mask << left
            for dx in range(width):
                at = morton(left + dx, top + dy, 7)
                texels[at] = frames[i][y0 + dy][x0 + dx]
    return placements, struct.pack(f"<{len(texels)}H", *texels)


def cook(source, output):
    # The supplied atlas stores the spiral mirrored horizontally. Reveal in
    # source coordinates, then reflect every frame before computing its crop.
    frames = tuple(tuple(row[::-1] for row in frame)
                   for frame in reveal_frames(decode(source)))
    placements, pixels = pack(frames)
    lines = [
        f"enum {{ save_spiral_width = {ATLAS_SIZE}, save_spiral_height = {ATLAS_SIZE}, "
        f"save_spiral_intro_frames = {INTRO_FRAMES} }};",
        "static const struct { unsigned x, y, width, height, left, top; } save_spiral_stages[] = {",
        *(f"    {{ {', '.join(map(str, stage))} }}," for stage in placements),
        "};",
        "static const _Alignas(32) uint8_t save_spiral_pixels[] = {",
    ]
    for at in range(0, len(pixels), 16):
        lines.append("    " + ", ".join(f"0x{value:02x}" for value in pixels[at:at + 16]) + ",")
    lines.extend(("};", ""))
    output.write_text("\n".join(lines))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    cook(args.source, args.output)
