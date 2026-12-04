"""Cross-check the upper-overlay spans against original copy sites and an emitted SH-4 object."""
import argparse
import csv
import hashlib
from pathlib import Path
import re
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "dreamcast"))
import effect_high_tables as tables


def copied_bytes(raw, pc, size):
    """Follow the register/width pairs for the stock copies to stack locals."""
    w = struct.unpack_from(f"<{len(raw)//4}I", raw)
    pc //= 4
    if size == 192:
        # 6 iterations of LQ/LQ, SQ/SQ, cursor increments 32 each.
        assert w[pc+2:pc+11] == (0x24040006, 0x78c30000, 0x78c20010, 0x2484ffff,
                                  0x7ca30000, 0x7ca20010, 0x24c60020, 0x1c80fff9, 0x24a50020)
        return 6*32
    if size == 144:
        # 9 iterations of one 16-byte transfer; advance both cursors.
        assert w[pc+2:pc+12] == (0x24030009, 0x7fb00000, 0x70c0a628, 0x78a20000, 0x2463ffff,
                                  0x7c820000, 0x24a50010, 0x24840010, 0x1c60fffa, 0)
        return 9*16

    loads = {30: 16, 55: 8, 49: 4, 35: 4, 33: 2, 37: 2, 36: 1}
    stores = {31: 16, 63: 8, 57: 4, 43: 4, 41: 2, 40: 1}
    gpr, fpr = {29: ("stack", 0)}, {}
    transferred = set()
    anchor = None
    for j in range(max(32, pc-13), pc+75):
        x = w[j]
        op, rs, rt, imm = x >> 26, x >> 21 & 31, x >> 16 & 31, x & 65535
        if j == pc:
            gpr[rt] = "source", 0
        elif op == 9:
            r = gpr.get(rs)
            if r and r[0] in ("stack", "source"):
                gpr[rt] = r[0], r[1] + imm
            else:
                gpr.pop(rt, None)
        elif op == 15:
            gpr.pop(rt, None)
        elif op in loads:
            regs = fpr if op == 49 else gpr
            r = gpr.get(rs)
            if r and r[0] == "source":
                regs[rt] = "loaded", r[1] + imm, loads[op]
            else:
                regs.pop(rt, None)
        elif op in stores:
            item = (fpr if op == 57 else gpr).get(rt)
            dst = gpr.get(rs)
            if item and dst and item[0] == "loaded" and dst[0] == "stack" and stores[op] == item[2]:
                diff = dst[1] + imm - item[1]
                if anchor is None:
                    anchor = diff
                if diff == anchor:
                    transferred.update(range(item[1], item[1] + item[2]))
            if transferred == set(range(size)):
                return len(transferred)
    raise AssertionError((hex(pc*4), size, sorted(transferred)))


def sections(obj):
    data = obj.read_bytes()
    assert data[:7] == b"\x7fELF\x01\x01\x01" and struct.unpack_from("<H", data, 18)[0] == 42
    offset, = struct.unpack_from("<I", data, 32)
    stride, count, names = struct.unpack_from("<3H", data, 46)
    hdr = [struct.unpack_from("<10I", data, offset+i*stride) for i in range(count)]
    strings = data[hdr[names][4]:hdr[names][4]+hdr[names][5]]
    return {strings[h[0]:strings.index(0, h[0])].decode(): (h, data[h[4]:h[4]+h[5]]) for h in hdr}


def check(modules, obj, log):
    with (ROOT / "config/modules.tsv").open() as f:
        manifest = {r["name"]: r for r in csv.DictReader(f, delimiter="\t")}
    expected = {}
    counts = [0, 0]
    for name in tables.OWNERS:
        raw = (modules / (name + ".mwo")).read_bytes()
        assert hashlib.sha1(raw).hexdigest() == manifest[name]["sha1"]
        base = int(manifest[name]["entry"], 0)
        for pc, size in tables._COPIES.get(name, ()):
            assert copied_bytes(raw, pc, size) == size, (name, pc)
        for i, spans in enumerate((tables.spans, tables.writable_spans)):
            for off, size in spans(name, raw, base):
                symbol = f"D_{base+off:08X}_{name}"
                assert symbol not in expected
                expected[symbol] = i, raw[off:off+size]
                counts[i] += 1
        if name == "b848":
            ww = struct.unpack_from(f"<{len(raw)//4}I", raw)
            assert ww[5:8] == (0x100, base+0x4480, base+0x4480)  # both inside loader BSS
            assert [ww[i//4] for i in (0x1ee8, 0x1ef4, 0x21dc)] == [0xac224510, 0xac224510, 0xc4204510]
            assert [ww[i//4] for i in (0x21a4, 0x21a8, 0x2254, 0x2258)] == [
                0x0c0837bc, 0x24444480, 0x0c0838d8, 0x24444480]
    assert counts == [103, 4] and len(tables.OWNERS) == 69
    if log:
        old = {s for s in re.findall(r"D_[0-9A-F]{8}_b\d{3}\b", log.read_text())
               if 400 <= int(s[-3:]) <= 853}
        assert old == expected.keys() | {"D_01E04480_b848", "D_01E04510_b848"}
    if obj:
        sh = sections(obj)
        for sym, (writable, image) in expected.items():
            h, content = sh[(".data." if writable else ".rodata.") + "_" + sym]
            assert (h[1], h[2], h[8] >= 16) == (1, 3 if writable else 2, True) and content == image, sym
    print("103 read-only spans, 4 initialized cue arrays and 2 native BSS references verified" +
          ("; all 107 emitted sections match" if obj else ""))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("modules", type=Path)
    parser.add_argument("--object", type=Path)
    parser.add_argument("--link-log", type=Path)
    args = parser.parse_args()
    check(args.modules, args.object, args.link_log)
