"""Validate C/M effects' linked read-only objects against their SH-4 consumers."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "dreamcast"))
from effect_cm_tables import OWNERS, spans


def reject(name, raw, pc):
    changed = bytearray(raw)
    changed[pc] ^= 1
    try:
        spans(name, changed, 0x1e00000)
    except ValueError:
        return
    raise AssertionError(f"{name}: accepted changed copy at {pc:#x}")


def main(modules, obj, catalogue, cc):
    got, sources = {}, {}
    with (ROOT / "config/modules.tsv").open() as f:
        manifest = {r["name"]: r for r in csv.DictReader(f, delimiter="\t")}
    for name in OWNERS:
        raw = (modules / (name + ".mwo")).read_bytes()
        assert hashlib.sha1(raw).hexdigest() == manifest[name]["sha1"]
        base = int(manifest[name]["entry"], 0)
        src = (ROOT / "src/mod" / (name + ".c")).read_text()
        checks = []
        for off, n in spans(name, raw, base):
            sym = f"D_{base+off:08X}_{name}"
            # Some labels are arrays in an interior block scope; take their
            # complete declared type rather than declaring a new sized symbol.
            m = re.search(r"extern (\w+) " + sym + r"(\[\d+\])?;", src)
            assert m, sym
            ty = m[1] + (m[2] or "")
            checks.append(f'_Static_assert(sizeof({ty}) == {n}, "{sym}");')
            got[".rodata._" + sym] = raw[off:off+n]
        sources[name] = checks
    assert len(got) == 29 and sum(map(len, got.values())) == 1994
    assert spans("unknown", b"", 0) == []
    # Wrong loop count, target or source step; wrong 1-byte tail store; wrong
    # 8-byte grid source; wrong address; changed second triangle store.
    for name, pc in (("c505",0x37cc),("c512",0x19b4),("c555",0x2da4),
                     ("c516",0x31d8),("c518",0x2950),("c020",0xe70),("m000",0xe0)):
        reject(name, (modules / (name + ".mwo")).read_bytes(), pc)
    if obj:
        data = obj.read_bytes()
        assert data[:7] == b"\x7fELF\x01\x01\x01" and struct.unpack_from("<H", data, 18)[0] == 42
        shoff, = struct.unpack_from("<I", data, 32)
        stride, count, names = struct.unpack_from("<3H", data, 46)
        sec = [struct.unpack_from("<10I",data,shoff+i*stride) for i in range(count)]
        strings = data[sec[names][4]:sec[names][4]+sec[names][5]]
        for no,typ,flags,_,off,n,_,_,align,_ in sec:
            name = strings[no:strings.index(0,no)].decode()
            if name in got:
                assert typ == 1 and flags == 2 and align >= 16, name
                assert data[off:off+n] == got.pop(name), name
        assert not got, sorted(got)
    if catalogue:
        units = {u["source"]: u for u in json.loads((catalogue/"report.json").read_text())["units"]}
        with TemporaryDirectory() as tmp:
            for name, checks in sources.items():
                entry = catalogue / "entries" / (name+".c")
                # Some non-overlay units use their original file directly.
                source = f"src/mod/{name}.c"
                probe = Path(tmp) / (name+".c")
                probe.write_text((entry.read_text() if entry.exists() else
                                  f'#include "{(ROOT/source).as_posix()}"\n') +
                                 "\n" + "\n".join(checks))
                subprocess.run([cc,*units[source]["flags"],"-fsyntax-only",probe], cwd=ROOT, check=True)
    print(f"29 numeric records, 20 owners, 1994 bytes, 7 rejection controls PASS"
          + ("; all emitted sections match" if obj else "")
          + ("; all target C sizes match" if catalogue else ""))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("modules", type=Path)
    p.add_argument("--object", type=Path)
    p.add_argument("--catalogue", type=Path)
    p.add_argument("--cc", default="sh-elf-gcc")
    args = p.parse_args()
    main(args.modules, args.object, args.catalogue, args.cc)
