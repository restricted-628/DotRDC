"""Prepare VQ HUDs, lesson palettes and immutable actor animation pairs."""
from hashlib import sha256
import re
import struct

from storage.tools.bind_afs_recipes import EXTENT


PATH = "UI/PRACPAL.PVR"
# Only static surface ordinals from this exact, pre-AFS-rewrite plan.
# The order of extent 127 keeps its index bytes identical across lessons.
PLAN = "ec7634beeb9ab85a25c1c3ae9e869a9d63d0e641595489e35126baad8a47d4bb"
HUD = "1b391c954edaa092b3a83dd7a3519dac3134dc1b94f95f65cc173ed2d9d96c74"
LESSONS = (
    ((60, 0), ((127, 14, 198), (163, 164, 165))),
    ((58, 0), ((127, 30), (233,))),
    ((60, 21), ((57,), (243,))),
)


def expand(word):
    r, g, b = (((word >> s) & 31) * 255 // 31 for s in (10, 5, 0))
    return (0xff000000 if word & 0x8000 else 0) | r << 16 | g << 8 | b


def private_hud(hud, slot):
    # The logical twiddled 256x256 index stream is unchanged. Each index
    # now addresses four identical 1555 samples in a 512x512 VQ surface.
    book = bytearray()
    for c in struct.unpack_from("<256I", hud, slot * 1024):
        w = (c >> 31) << 15 | (c >> 9 & 0x7c00) | (c >> 6 & 0x3e0) | (c >> 3 & 31)
        if expand(w) != c:
            raise ValueError("HUD color is not exactly reversible")
        book.extend(struct.pack("<H", w) * 4)
    start = 2048 + slot * 65536
    return book + hud[start:start + 65536]


def actor_image(stream, extents, ordinal):
    row = extents[ordinal]
    start, length, stored = map(int, row.groups()[:3])
    stream.seek(start)
    data = stream.read(length)
    digest = bytes(int(v, 16) for v in row[4].split(","))
    if (len(data) != length or stored != length or length % 4096 or
            sha256(data).digest() != digest):
        raise ValueError(f"wrong actor extent {ordinal}")
    return data


def animation_pairs(stream, extents, source):
    # The pinned plan uses a single alternate per moving surface. Read from
    # the original Morton bytes even for the sub-cell runs of physical 368.
    for physical, ordinal in ((60, 12), (156, 46), (157, 192), (368, 303)):
        base = actor_image(stream, extents, ordinal)
        alternate = bytearray(base)
        rows = source.split(f"dotr_actor_runs_{physical}[] = {{")[1].split("};")[0]
        end = 0
        for row in rows.strip().splitlines():
            dst, src, size = map(int, re.findall(r"\d+", row))
            if not size or dst < end or max(dst, src) + size > len(base):
                raise ValueError(f"invalid actor {physical} texture run")
            alternate[dst:dst+size] = base[src:src+size]
            end = dst + size
        if alternate == base:
            raise ValueError(f"missing actor {physical} alternate")
        yield ordinal, base + alternate


def actor_bank(stream, extents, group):
    colors = {}
    images = {}
    for ordinal in group:
        data = actor_image(stream, extents, ordinal)
        length = len(data)
        pixels = struct.unpack(f"<{length // 2}H", data)
        for w in sorted(set(pixels)):
            colors.setdefault(w, len(colors))
        if len(colors) > 256:
            raise ValueError("shared actor palette overflow")
        images[ordinal] = bytes(colors[w] for w in pixels)
    return b"".join(struct.pack("<I", expand(w)) for w in colors).ljust(1024, b"\0"), images


def cook(plan, monster, hud_path, dest, *, extra_pairs=(), atlases=()):
    source = plan.read_bytes()
    hud = hud_path.read_bytes()
    if sha256(source).hexdigest() != PLAN or sha256(hud).hexdigest() != HUD:
        raise ValueError("unapproved practice palette inputs")
    extents = list(EXTENT.finditer(source.decode().split("dotr_actor_extents[] = {")[1].split("};")[0]))
    pack = bytearray()

    def append(data):
        if not data or len(data) % 2048:
            raise ValueError("unaligned practice range")
        off = len(pack)
        pack.extend(data)
        digest = ",".join(f"0x{x:02x}" for x in sha256(data).digest())
        return f"{{{off}, {len(data)}, {len(data)}, {{{digest}}}}}"

    lines = ["static const dotr_duel_hud_chunk_t practice_vq_hud[] = {"]
    for slot in range(2):
        image = private_hud(hud, slot)
        for offset, chunk in ((0, image[:34816]), (34816, image[34816:])):
            lines.append(f"    {{{append(chunk)}, {slot+1}, {offset}}},")
    lines.append("};")
    profiles = []
    shared = {}
    with monster.open("rb") as stream:
        for lesson, ((left, right), groups) in enumerate(LESSONS):
            entries = f"lesson_{lesson}_surfaces"
            lines.append(f"static const dotr_indexed_actor_t {entries}[] = {{")
            colors = bytearray()
            for bank, group in enumerate(groups):
                palette, images = actor_bank(stream, extents, group)
                colors.extend(palette)
                for ordinal, image in images.items():
                    if ordinal not in shared:
                        shared[ordinal] = (image, append(image))
                    original, descriptor = shared[ordinal]
                    if original != image:
                        raise ValueError("inconsistent shared surface mapping")
                    lines.append(f"    {{{ordinal}, {bank}, {descriptor}}},")
            lines.append("};")
            profiles.append(f"    {{{{{left}, {right}}}, PRACTICE_PACK_BYTES, {append(colors)}, "
                            f"practice_vq_hud, {entries}, sizeof({entries})/sizeof(*{entries}), "
                            "actor_pairs, sizeof(actor_pairs)/sizeof(*actor_pairs)},")
        lines.append("static const dotr_actor_pair_t actor_pairs[] = {")
        seen = set()
        for ordinal, pair in (*animation_pairs(stream, extents, source.decode()), *extra_pairs):
            if ordinal in seen or len(pair) not in (32768, 65536, 262144):
                raise ValueError("duplicate or invalid actor pair")
            seen.add(ordinal)
            lines.append(f"    {{{ordinal}, {append(pair)}}},")
        lines.append("};")
    for atlas in atlases:
        atlas.offset = len(pack)
        append(atlas.payload)
    lines += [f"enum {{ PRACTICE_PACK_BYTES = {len(pack)} }};",
              "static const dotr_practice_palette_t practice_profiles[] = {", *profiles, "};"]
    output = dest / "files" / PATH
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(pack)
    header = dest / "practice_palette.inc"
    header.write_text("\n".join(lines) + "\n")
    return output, header
