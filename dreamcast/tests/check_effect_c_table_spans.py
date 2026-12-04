"""Check the seven original C-overlay data dependencies and optional emitted SH-4 sections."""
import argparse
import csv
import hashlib
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/"dreamcast"))
from effect_c_tables import c_table_spans

# Independent C-consumer extents. The last byte of the diagnostic belongs to
# the string; the padding between records in the MWO does not belong to them.
EXPECTED = {"c021": ((0x4000, 4), (0x4080, 16)),
            "c059": ((0x6f80, 4), (0x6f88, 4)),
            "c062": ((0x5900, 5*2*4), (0x5930, 5*2*2), (0x5948, 5*2))}


def rejected(name, raw, offset, value):
    changed = bytearray(raw)
    changed[offset] = value
    try:
        c_table_spans(name, changed, 0x1e00000)
    except ValueError:
        return
    raise AssertionError(f"{name}: accepted mutation at {offset:#x}")


def check(modules, obj=None):
    with (ROOT/"config/modules.tsv").open() as fp:
        manifest = {r["name"]: r for r in csv.DictReader(fp, delimiter="\t")}
    expected = {}
    for name, spans in EXPECTED.items():
        raw = (modules/(name+".mwo")).read_bytes()
        assert hashlib.sha1(raw).hexdigest() == manifest[name]["sha1"]
        base = int(manifest[name]["entry"], 0)
        assert tuple(c_table_spans(name, raw, base)) == spans
        for off, size in spans:
            expected[f".rodata._D_{base+off:08X}_{name}"] = raw[off:off+size]
        if name == "c021":
            rejected(name, raw, 0x658, raw[0x658] ^ 1)   # wrong JAL
            rejected(name, raw, 0x408f, 1)              # missing terminal NUL
        elif name == "c059":
            rejected(name, raw, 0x3654, 4)              # store to a different offset
        else:
            rejected(name, raw, 0x7a3, raw[0x7a3] ^ 0x10)  # changed tail-load width
            rejected(name, raw, 0x5900, 5)              # out-of-bounds point
            rejected(name, raw, 0x5948, raw[0x594a])    # duplicate order entry
    assert c_table_spans("unknown", b"", 0) == []
    if obj:
        binary = obj.read_bytes()
        assert binary[:7] == b"\x7fELF\x01\x01\x01" and struct.unpack_from("<H", binary, 18)[0] == 42
        shoff, = struct.unpack_from("<I", binary, 32)
        stride, count, names = struct.unpack_from("<3H", binary, 46)
        headers = [struct.unpack_from("<10I", binary, shoff + i*stride) for i in range(count)]
        shstr = headers[names]
        strings = binary[shstr[4]:shstr[4]+shstr[5]]
        found = set()
        for no, typ, flags, _, off, size, _, _, align, _ in headers:
            name = strings[no:strings.index(0, no)].decode()
            if name in expected:
                assert name not in found and typ == 1 and flags == 2 and align >= 16
                assert binary[off:off+size] == expected[name], name
                found.add(name)
        assert found == expected.keys(), sorted(expected.keys()-found)
    print("7 original data spans and 6 negative controls pass" +
          ("; all 7 emitted SH-4 sections match" if obj else ""))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("modules", type=Path)
    parser.add_argument("--object", type=Path)
    args = parser.parse_args()
    check(args.modules, args.object)
