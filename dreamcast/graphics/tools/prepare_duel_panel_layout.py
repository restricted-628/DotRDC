"""Prepare fixed player-panel background and art quads from the retail ELF."""
import argparse
from pathlib import Path
import struct

from cook_card_frame import Iso
from cook_practice import ELF
from monster_inventory import digest, image_reader


def layout(read, guide_only=False, *, banner_only=False):
    def sprite(address):
        slot, _, x0, y0, x1, y1 = struct.unpack("<BB4H", read(address, 10))
        if slot not in (6, 7) or not (0 <= x0 < x1 <= 256 and 0 <= y0 < y1 <= 256):
            raise ValueError(f"invalid static window art at {address:#x}")
        return slot, x0, y0, x1, y1

    def icon(i):
        return sprite(0x290080 + i * 10)

    def width(row):
        return row[3] - row[1]

    def height(row):
        return row[4] - row[2]

    def header_color(color, modulation=False):
        b, g, r, a = color
        if modulation:
            b, g, r = (min(255, (value * 255 + 64) >> 7) for value in (b, g, r))
        return (min(255, (a * 255 + 64) >> 7) << 24) | (r << 16) | (g << 8) | b

    def vertex(value):
        return str(value) if type(value) is int else f"{value:.2f}f"

    def quad(box, row=None, top=0xFFFFFFFF, bottom=None, uv_bias=0):
        slot, x0, y0, x1, y1 = row or (0, 0, 0, 0, 0)
        xy = ", ".join(vertex(v) for v in box)
        uv = ", ".join(str(v * 16 + uv_bias) for v in (x0, y0, x1, y1))
        return f"    {{{xy}, {{{uv}}}, 0x{top:08x}u, 0x{(top if bottom is None else bottom):08x}u, {slot}}},"

    def art(row, x, y):
        return quad((x, y, width(row), height(row)), row, uv_bias=8)

    def frame_parts(first, x, y, cols, rows, color=0xFFFFFFFF):
        parts = [icon(first + i) for i in range(9)]
        dy = 0
        for r in range(3):
            dx = 0
            for c in range(3):
                i = r * 3 + c
                w = width(parts[i]) * (cols if c == 1 else 1)
                h = height(parts[i]) * (rows if r == 1 else 1)
                if i != 4:
                    yield quad((x + dx - 0.5, y + dy - 0.5, w, h), parts[i], color)
                dx += w
            dy += h

    def group(name, quads):
        lines.append(f"static const panel_quad_t {name}[] = {{")
        lines.extend(quads)
        lines.append("};")

    def dimensions(first, cols, rows):
        return (width(icon(first)) + cols * width(icon(first + 1)) + width(icon(first + 2)),
                height(icon(first)) + rows * height(icon(first + 3)) + height(icon(first + 6)))

    lines = ["/* Private generated authored graphics layout. */"]
    white = 0xFFFFFFFF
    m_left, m_right, m_top, m_bottom = read(0x2BE9C0, 4)
    if banner_only:
        def gradient(style, x, y, cols, rows, side):
            first = 59 + style * 9
            left, right, top, bottom = read(0x2BE9C0 + 4 * style, 4)
            w, h = dimensions(first, cols, rows)
            inside_w = w - left - right
            half = (h - top - bottom) // 2
            colors = read(0x2BE840 + side * 8, 8)
            outer, center = (header_color(colors[i:i + 4]) for i in (0, 4))
            if outer >> 24 != 255 or center >> 24 != 255:
                raise ValueError("unexpected translucent window gradient")
            yield quad((x + left, y + top, inside_w, half), top=outer, bottom=center)
            yield quad((x + left, y + top + half, inside_w, half), top=center, bottom=outer)

        for style in (3, 6):
            first = 59 + style * 9
            left, right, top, bottom = read(0x2BE9C0 + 4 * style, 4)
            w, h = dimensions(first, 51, 10)
            inside_w = w - left - right
            half = (h - top - bottom) // 2
            highlight = icon(47 + 7)
            group(f"banner_frame_{style}", frame_parts(first, 104, 0, 51, 10))
            group(f"banner_highlight_{style}", (
                art(highlight, 104 + left + inside_w // 2 - width(highlight) // 2,
                    top - read(0x2BE9F8 + 7, 1)[0]),
            ))
            for side in range(2):
                colors = read(0x2BE840 + side * 8, 8)
                outer, center = (header_color(colors[i:i + 4]) for i in (0, 4))
                if outer >> 24 != 255 or center >> 24 != 255:
                    raise ValueError("unexpected translucent banner gradient")
                group(f"banner_gradient_{style}_{side}", (
                    quad((104 + left, top, inside_w, half), top=outer, bottom=center),
                    quad((104 + left, top + half, inside_w, half), top=center, bottom=outer),
                ))
        for side in range(2):
            ink = header_color(read(0x2BE844 + side * 8, 4), modulation=True)
            group(f"banner_plates_{side}", (
                *frame_parts(140, 109, 4, 27, 1, ink),
                *frame_parts(140, 136, 33, 11, 1, ink),
            ))
            group(f"banner_rank_plate_{side}", frame_parts(140, 375, 4, 9, 1, ink))
            group(f"banner_defense_plate_{side}", frame_parts(140, 375, 33, 9, 1, ink))
            group(f"banner_bind_plate_{side}", frame_parts(140, 499, 33, 1, 1, ink))
        group("banner_badges", (
            art(sprite(address), x, y)
            for address, x, y in (
                (0x2909A4, 349, 6), (0x2909AE, 349, 35), (0x2909B8, 473, 6),
                (0x2909C2, 473, 35), (0x2909E0, 502, 6), (0x2909EA, 280, 32),
                (0x290080 + 238 * 10, 473, 6), (0x290080 + 239 * 10, 473, 6),
            )
        ))
        group("banner_abilities", (art(sprite(0x2901D4 + i * 10), 0, 35) for i in range(13)))
        group("banner_types", (art(icon(i), 110, 35) for i in range(32)))
        group("banner_attributes", (art(sprite(0x290020 + i * 10), 251, 35) for i in range(9)))
        group("banner_empty_icon", (art(sprite(0x2909F4), 0, 35),))
        for name, sources in (("banner_emblems", (icon(198 + i) for i in range(4))),
                              ("banner_star", (sprite(0x290864),))):
            group(name, (quad((0, 0, width(row) * 3 // 4, height(row) * 3 // 4), row, uv_bias=8)
                         for row in sources))
        timer_style, timer_x = 4, 292
        timer_first = 59 + 9 * timer_style
        group("turn_frame", (*gradient(timer_style, timer_x, 0, 4, 2, 5),
                             *frame_parts(timer_first, timer_x, 0, 4, 2)))
        arrow = icon(47 + 3)
        margin_left, margin_right, margin_top, _ = read(0x2BE9C0 + timer_style * 4, 4)
        shift = read(0x2BE9F8 + 3, 1)[0]
        timer_width, _ = dimensions(timer_first, 4, 2)
        group("turn_arrow", (
            quad((timer_x + margin_left - shift + 0.5, margin_top + 0.5, height(arrow), width(arrow)), arrow),
            quad((timer_x + timer_width - margin_right - height(arrow) + shift - 1.5,
                  margin_top + 0.5, height(arrow), width(arrow)), arrow),
        ))
        digit_ink = header_color(read(0x2BEA00, 4), modulation=True)
        digit_step = read(0x2BE954, 1)[0]
        digits = [sprite(0x290B70 + (2 * 37 + 26 + i) * 10) for i in range(10)]
        group("turn_digits", (
            quad(((digit_step - width(row)) * 0.5, 0, width(row), height(row)), row, digit_ink, uv_bias=8)
            for row in digits
        ))
        lines.append(f"enum {{ TURN_DIGIT_STEP = {digit_step} }};")
        for side in range(2):
            ink = header_color(read(0x2BE844 + side * 8, 4), modulation=True)
            group(f"cost_frame_{side}", (*gradient(6, 0, 0, 8, 3, side),
                                        *frame_parts(59 + 6 * 9, 0, 0, 8, 3),
                                        *frame_parts(140, 33, 4, 3, 1, ink)))
        group("cost_icons", (art(sprite(at), 7, 6) for at in (0x2901CA, 0x2909B8)))
        return "\n".join(lines) + "\n"

    if guide_only:
        first = 59 + 3 * 9
        left, right, top, bottom = read(0x2BE9C0 + 3 * 4, 4)
        icon_width, _ = dimensions(first, 9, 18)
        decoration = icon(49)
        deco_x = left + (icon_width - left - right) // 2 - width(decoration) // 2
        deco_y = top - read(0x2BE9F8 + 2, 1)[0]

        def guide_frame(x, y, row_count, side, decorated):
            w, h = dimensions(first, 9, row_count)
            half = (h - top - bottom) // 2
            if side is not None:
                colors = read(0x2BE840 + side * 8, 8)
                outer, center = (header_color(colors[i:i + 4]) for i in (0, 4))
                if outer >> 24 != 255 or center >> 24 != 255:
                    raise ValueError("unexpected translucent guide gradient")
                yield quad((x + left, y + top, w - left - right, half), top=outer, bottom=center)
                yield quad((x + left, y + top + half, w - left - right, half), top=center, bottom=outer)
            yield from frame_parts(first, x, y, 9, row_count)
            if decorated:
                yield art(decoration, x + deco_x, y + deco_y)

        group("hand_selected_frame", frame_parts(59 + 8 * 9, 0, -4, 12, 19))
        group("hand_order_plate", (art(sprite(0x2902A6), 0, -28),))
        group("guide_left", guide_frame(0, 0, 18, 0, True))
        group("guide_right", guide_frame(0, 0, 18, 1, True))
        group("field_frame", (*guide_frame(0, 0, 18, None, True),
                              *guide_frame(0, 64, 2, 5, False)))
        group("field_backdrop", (
            quad((x + 2, 338, 92, 62), top=header_color(read(0x2BE844 + side * 8, 4)))
            for side, x in enumerate((538, 6))
        ))
        return "\n".join(lines) + "\n"

    pw, ph = dimensions(59, 37, 13)
    inside_w = pw - m_left - m_right
    half = (ph - m_top - m_bottom) // 2
    for side in range(2):
        left = (18, 440)[side]
        row_x = left + 3 + side * 48
        portrait_x = left + 3 + (1 if side else 127)
        frame_x, frame_y = left - 13, 20 - 15
        fill_x, fill_y = frame_x + m_left, frame_y + m_top
        original_colors = read(0x2BE840 + side * 8, 8)
        outer, center = (header_color(original_colors[i:i+4]) for i in (0, 4))
        # These two original side styles disable GS blending for the gradient.
        if (outer >> 24, center >> 24) != (255, 255):
            raise ValueError("the stock side frame gradient must be opaque")
        color = header_color(original_colors[4:], modulation=True)
        decoration = icon(47 + side)
        offset = read(0x2BE9F8 + side, 1)[0]
        decoration_x = fill_x + inside_w // 2 - width(decoration) // 2
        group(f"outer_{side}", (
            quad((fill_x, fill_y, inside_w, half), top=outer, bottom=center),
            quad((fill_x, fill_y + half, inside_w, half), top=center, bottom=outer),
            *frame_parts(59, frame_x, frame_y, 37, 13),
            art(decoration, decoration_x, fill_y - offset),
        ))
        group(f"portrait_border_{side}", frame_parts(95, portrait_x, 24, 3, 6, white))
        group(f"counter_board_{side}", frame_parts(140, row_x + 4, 29, 12, 1, color))
        group(f"badges_{side}", (
            art(icon(185 + 2 * side), portrait_x, 71),
            art(icon(186 + 2 * side), portrait_x, 71),
        ))
        group(f"labels_{side}", (
            art(icon(246), row_x + 8, 35),
            art(icon(215), row_x + 8, 59),
            art(icon(205), row_x + 64, 59),
            art(icon(225), row_x + 8, 75),
            art(icon(226), row_x + 64, 75),
        ))

    glyphs = [sprite(0x290B70 + i * 10) for i in range(26, 37)]
    size, _ = read(0x2BE950, 2)
    ink = header_color(read(0x2BEA00, 4), modulation=True)
    group("small_figures", (
        quad(((size - width(row)) * 0.5, 0, width(row), height(row)), row, ink, uv_bias=8)
        for row in glyphs
    ))
    lines.append(f"enum {{ PANEL_SMALL_FIGURE_STEP = {size} }};")
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    with args.iso.open("rb") as stream:
        disc = Iso(stream)
        elf = disc.read(*disc.find("SLUS_205.15"))
    if digest(elf) != ELF:
        raise ValueError("unexpected NTSC-U player panel layout")
    args.output.write_text(layout(image_reader(elf)))


if __name__ == "__main__":
    main()
