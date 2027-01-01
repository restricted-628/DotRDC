"""Cook bilinear edge texels before handing a field-card base to DMA."""
from hashlib import sha256
import re

WIDTH, HEIGHT, ROWS = 64, 128, 92
SIZE = WIDTH * HEIGHT * 2
NAME = "UI/DUELFLD.PVR"


def address(x, y):
    # Two vertically stacked, twiddled 64x64 ARGB1555 tiles.
    morton = sum(((y >> i) & 1) << (2*i) | ((x >> i) & 1) << (2*i+1) for i in range(6))
    return 2 * ((y // WIDTH) * WIDTH * WIDTH + morton)


def extend(image):
    if len(image) != SIZE:
        raise ValueError("expected one 64x128 field texture")
    for x in range(WIDTH):
        src, dst = address(x, ROWS - 1), address(x, ROWS)
        image[dst:dst+2] = image[src:src+2]


def prepare(bundle, dest):
    # selected_inputs has authenticated the private pack and its role table.
    data = bytearray((bundle / "files" / NAME).read_bytes())
    header = dest / "duel_field_card_ranges.inc"
    text = header.read_text()
    pattern = r'\{(\d+), (\d+), (\d+), \{([^}]*)\}\}'
    used = 0

    def update(match):
        nonlocal used
        start, logical, stored = map(int, match.groups()[:3])
        if (start, logical, stored) != (used, SIZE, SIZE):
            raise ValueError("unexpected field-card layout")
        image = memoryview(data)[start:start+SIZE]
        old = bytes(int(s, 16) for s in match[4].split(","))
        if sha256(image).digest() != old:
            raise ValueError("field-card source disagrees with range table")
        extend(image)
        used += SIZE
        digest = ", ".join(f"0x{v:02x}" for v in sha256(image).digest())
        return f"{{{start}, {SIZE}, {SIZE}, {{{digest}}}}}"

    text = re.sub(pattern, update, text)
    if not used or used != len(data):
        raise ValueError("incomplete field-card ranges")
    output = dest / "files" / NAME
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(data)
    header.write_text(text)
    return output
