"""Verify the C sheet planner against source requests and real upload indices."""
import argparse
from pathlib import Path
import re
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "dreamcast/graphics/tools"))
from cook_c_effect_sheets import ADDITIONAL, SHEETS, pack
from cook_battle_pool import rain_views
from monster_inventory import Iso, digest, words
from rh2_surface import twiddled_indices


def requests(member, native=False):
    source = (ROOT / f"src/mod/c{member:03}.c").read_text()
    # Check each branch separately. Keep the original loop bounds adjacent
    # to the selected assignment so a changed sheet range cannot hide.
    select = rf"#ifdef DOTR_C{member:03}_NATIVE\n([^#]*?)#else\n([^#]*?)#endif\n"
    source = re.sub(select, lambda m: m[1 if native else 2], source)
    if native:
        source = source.replace("dotr_mesh_view(", "func_00202BF0(").replace("dotr_mesh_sheet(", "func_00103260(")
    slots = set()
    for match in re.finditer(r"func_00103260\(&?\w+, (0x[\dA-F]+|\d+)\);", source):
        slots.add(int(match[1], 0))
    for match in re.finditer(r"func_00202BF0\(4, (\w+)\);", source):
        index = match[1]
        if index.isdigit():
            slots.add(int(index))
        else:
            loop = re.search(rf"for \({index} = (\d+); {index} < (\d+);", source[:match.start()].splitlines()[-2])
            assert loop, (member, index)
            slots.update(range(int(loop[1]), int(loop[2])))
    return slots


def check(path):
    with path.open("rb") as stream:
        iso = Iso(stream)
        raw = iso.read(*iso.find("DATA/TEXEFF.MRG"))
    data, plan = pack(raw, SHEETS)
    assert digest(data) == "dbb6bb94f7a866384d1d1868f447b224bd61bcfd19d39d2add32abe1d29b1c3f"
    pos = cursor = total = reads = 0
    for slot in range(16):
        size, = words(raw, pos + 8, 1)
        record = raw[pos:pos + size]
        pos += size
        if slot not in plan["images"]:
            continue
        entry = plan["images"][slot]
        start = cursor
        for band in entry["bands"]:
            n = band["logical_bytes"]
            assert n == band["stored_bytes"] and 0 < n <= 32768 and n % 2048 == 0
            assert cursor == band["offset"] and digest(data[cursor:cursor+n]) == band["sha256"]
            reads += 1
            cursor += n
        assert cursor-start == entry["bytes"]
        clut, = words(record, 24, 1)
        colors = struct.unpack_from("<256H", record, clut + 96)
        indices = twiddled_indices(record, entry["width"], entry["height"])
        assert len(indices)*2 == cursor-start
        for (pixel,), index in zip(struct.iter_unpack("<H", data[start:cursor]), indices, strict=True):
            ref = colors[index ^ (24 if index & 24 in (8, 16) else 0)]
            assert (pixel & 0x83e0, pixel & 31, pixel >> 10 & 31) == (
                ref & 0x83e0, ref >> 10 & 31, ref & 31)
        total += len(indices)
    assert cursor == len(data)
    # Independent Morton walk: check every texel, including the one-row
    # difference between C051 and the quarter-turned C030 panel.
    def address(x, y, side):
        base = (x // side + y // side) * side * side
        mask = 1
        while mask < side:
            base += (2 * (x & mask) + (y & mask)) * mask
            mask <<= 1
        return base * 2

    cells = list(rain_views(path))
    assert digest(b"".join(cells)) == "53496fdcf1bf390aec4df9f9300dc1a0ea10e0bcbbbadf154cc0bdaed5d1b510"
    crops = ((143, 0, 32, 64), (176, 0, 64, 32), (128, 129, 128, 64),
             (10, 0, 64, 128), (128, 128, 128, 64), (0, 0, 128, 64), (240, 0, 16, 128),
             (0, 0, 128, 64), (0, 0, 128, 64))
    for index, (cell, (u, v, w, h)) in enumerate(zip(cells, crops, strict=True)):
        sheet = plan["images"][{5: 9, 7: 2, 8: 6}.get(index, 15)]
        start = sheet["bands"][0]["offset"]
        assert len(cell) == 2*w*h
        for y in range(h):
            for x in range(w):
                a = address(x, y, min(w, h))
                b = start + address(u+x, v+y, min(sheet["width"], sheet["height"]))
                assert cell[a:a+2] == data[b:b+2]
    print("CRAIN: 9 views, 55296 verified pixels")
    for member, slots in SHEETS.items():
        expected = set(range(1, 16)) if member == 59 else set(slots)
        assert requests(member) == expected, member
        if member not in {6, 15, 22, 26, 27, 30, 31, 51}:
            assert requests(member, native=True) == expected, member
        subset, single = pack(raw, (member, member))
        assert set(single["images"]) == set(slots)
        assert len(subset) == sum(plan["images"][n]["bytes"] for n in slots)
    assert set(ADDITIONAL) == {61, 62, 63, 602}
    for bad, ids in ((raw, (400,)), (raw, ()), (raw[:-1], (507,))):
        try:
            pack(bad, ids)
        except ValueError:
            continue
        raise AssertionError("accepted unverified selection")
    print(len(SHEETS), "members;", reads, "bands;", total, "texels")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("disc", type=Path)
    check(parser.parse_args().disc)
