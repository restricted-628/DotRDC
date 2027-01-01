"""Bind each named overlay to its own native C entry, not the shared EE address.

Generated translation units replace (do not accompany) their src/mod/*.c unit.
No executable bytes, asset bytes or original pointer table are emitted.
"""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[1]
US_SHA1 = "bee9fc13d12ab2818822d905d820320fc6427f23"
GROUPS = {"c": ("CMODULE.MRG", 0), "b": ("BMODULE.MRG", 1), "m": ("MMODULE.MRG", 2)}


def image_reader(image):
    if hashlib.sha1(image).hexdigest() != US_SHA1:
        raise ValueError("expected original NTSC-U SLUS_205.15")
    phoff, = struct.unpack_from("<I", image, 28)
    stride, count = struct.unpack_from("<HH", image, 42)
    loads = [struct.unpack_from("<8I", image, phoff + i * stride) for i in range(count)]

    def span(address, length):
        for tag, off, base, _, size, _, _, _ in loads:
            if tag == 1 and base <= address <= base + size - length:
                return image[off+address-base:off+address-base+length]
        raise ValueError(f"unmapped dispatch data {address:x}")
    return span


def read_tables(image):
    span = image_reader(image)
    def word(address):
        return struct.unpack("<I",span(address,4))[0]

    tables = []
    for group in range(3):
        start = word(0x292FF0 + 12 * group)
        entries = []
        while (address := word(start + len(entries) * 4)) != 0:
            entries.append(address)
        tables.append(entries)
    # SzDuel_Xax2New uses the 854 halfwords at AlternateCardIds before
    # SzEffect_LoadModule selects a 32 KiB B/M archive sector group.
    alternate = []
    for i in range(0, 854, 2):
        pair = word(0x2CD8A0 + 2 * i)
        alternate.extend((pair & 0xffff, pair >> 16))
    return tables, alternate


def bridge(name, address, source):
    # These four native bodies replace the old entry at the indicated PC.
    # Keep validating the disc dispatch address, not just the member name.
    native = {
        ("c501", 0x01E00910): "dotr_c501_scene_step",
        **{(m, 0x01E00080): f"dotr_{m}_step" for m in ("c606", "c607", "c608")},
    }
    symbol = native.get((name, address), f"func_{address:08X}_{name}")
    prefix = "s32 " if (name, address) in native else "static s32 "
    match = re.search("^" + prefix + symbol + r"\(([^\n;{}]*)\) \{", source, re.M)
    if not match:
        return None, "assembly entry" if re.search(r"INCLUDE_ASM\([^\n]+, " + symbol +
                                                    r"\);", source) else "no verified C entry"
    args = match[1]
    if args == "void":
        call = ""
    elif re.fullmatch(r"s32 \w+, s32 \w+", args):
        call = "(s32)work, mode"
    elif re.fullmatch(r"\w+ \*\w+, s32 \w+", args):
        call = "work, mode"
    else:
        return None, f"unverified entry ABI: {args}"
    return (f'#include "mod/{name}.c"\n'
            f's32 dotr_play_{name}(void *work, s32 mode) {{\n'
            f'    return {symbol}({call});\n}}\n'), None


def generate(elf, output, requested):
    image = elf.read_bytes()
    tables, alternate = read_tables(image)
    span = image_reader(image)
    strings = {}
    for pc,n in ((0x2cfbb0,22),(0x2cfbc6,5),(0x2cfbcf,24)):
        s=span(pc,n).split(b"\0",1)[0]
        if not s or len(s)==n: raise ValueError(f"unterminated file key {pc:x}")
        strings[f"D_{pc:08X}"]=list(s+b"\0")
    with (ROOT / "config/modules.tsv").open() as f:
        modules = {row["name"]: row for row in csv.DictReader(f, delimiter="\t")}
    if set(requested) - modules.keys():
        raise ValueError("module not in the game manifest")
    # Native compatibility classes, not executable addresses. A model can
    # supply an image: its named entry must match the requested table offset.
    classes = {v: i+1 for i,v in enumerate(sorted(set().union(*map(set,tables))))}
    headers = {}
    product = {}
    pending = {}
    for name in sorted(set(requested) or modules.keys()):
        row = modules[name]
        if not re.fullmatch(r"[bcm][0-9]{3}", name):
            raise ValueError(f"invalid module name: {name}")
        archive, group = GROUPS[name[0]]
        index = int(name[1:])
        if row["mrg"] != archive or index >= len(tables[group]):
            raise ValueError(f"{name}: bad group or dispatch index")
        block = index if group == 0 else alternate[index]
        # A named physical module can exist even if normal cache admission
        # declines its number (b737 at sentinel 0x29f). Do not change that
        # runtime policy to generate an entry for the physical module.
        if int(row["offset"], 0) != block * 0x8000:
            raise ValueError(f"{name}: dispatch card and archive block disagree")
        pc = tables[group][index]
        text_start = int(row["entry"], 0) + 0x80
        if not text_start <= pc < text_start + int(row["text"], 0) or pc % 4:
            raise ValueError(f"{name}: entry outside module text")
        headers[name] = [int(row[k], 0) for k in ("slot", "entry", "text", "data", "bss", "cb_start", "cb_end")]
        unit, reason = bridge(name, pc, (ROOT / f"src/mod/{name}.c").read_text())
        if unit is None:
            pending[name] = reason
        else:
            product[name] = unit
    # Do not leave a previously successful wrapper in place for a rejected entry.
    output.mkdir(parents=True, exist_ok=False)
    for name, unit in product.items():
        (output / f"{name}.c").write_text(unit)
    (output / "inventory.json").write_text(json.dumps({"generated": sorted(product),
                                                       "pending": pending, "headers": headers,
                                                       "alternate":alternate, "file_keys":strings,
                                                       "classes": [[classes[v] for v in table] for table in tables]},
                                                      indent=2) + "\n")
    print(f"{len(product)} native entry wrappers; {len(pending)} unresolved")
    return bool(pending)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("elf", type=Path)
    parser.add_argument("output", type=Path, help="new, private build directory")
    parser.add_argument("modules", nargs="*", help="manifest names, e.g. c000 b249; default all")
    args = parser.parse_args()
    raise SystemExit(generate(args.elf, args.output, args.modules))
