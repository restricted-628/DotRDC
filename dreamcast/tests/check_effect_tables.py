"""Check assembler output byte extents and reject wrong owner inputs before writing."""
import argparse
import re
from pathlib import Path
import subprocess
import struct
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from effect_tables import SPANS, WALK_SITES, walk_lists, emit_tables

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("cc")
parser.add_argument("modules", type=Path)
args = parser.parse_args()
assets = args.modules.resolve()
with TemporaryDirectory() as temp:
    tmp = Path(temp)
    asm, obj = tmp/"tables.S", tmp/"tables.o"
    emit_tables(assets, asm)
    subprocess.run([args.cc, "-ml", "-m4-single", "-c", asm, "-o", obj], check=True)
    # Independent of the MIPS operand decoder: use each C consumer's actual
    # labels, not names constructed from the production emitter's addresses.
    requested = {n:list(s) for n,s in SPANS.items()}
    requested.update(c021=[(0x4000,4),(0x4080,16)],c059=[(0x6f80,4),(0x6f88,4)],
                     c062=[(0x5900,40),(0x5930,20),(0x5948,10)])
    outline_count = 0
    walk_owners, walk_symbols = set(), set()
    geometry = {}
    for src in (Path(__file__).resolve().parents[2]/"src/mod").glob("*.c"):
        text = src.read_text()
        for shape,addr,owner in re.findall(
                r'extern (Wtmpl_\w+|Quad8_\w+) D_([0-9A-F]{8})_(\w+);',text):
            assert owner==src.stem
            geometry[owner,int(addr,16)-0x1e00000]=48 if shape.startswith("Wtmpl_") else 128
        slots = {}
        for stores,addr,owner in re.findall(
                r'((?:g->(?:walk|obj)\.(?:frames|lists)\[\d+\]\s*=\s*)+)'
                r'D_([0-9A-F]{8})_(\w+);', text):
            assert owner == src.stem and re.search(
                rf'extern\s+s16\s+D_{addr}_{owner}\[\];', text)
            off = int(addr,16)-0x1e00000
            for i in re.findall(r'\[(\d+)\]', stores):
                assert slots.setdefault(int(i),off) == off
        if slots:
            owner=src.stem
            walk_owners.add(owner)
            raw=(assets/(owner+".mwo")).read_bytes()
            actual = {i:pos for i,pos,_ in walk_lists(owner,raw,0x1e00000,
                      min(slots.values()),len(raw))}
            assert actual == slots, (owner, actual, slots)
            for pos in set(slots.values()):
                end = pos
                while struct.unpack_from("<h",raw,end)[0] > 0:
                    end += 2
                assert end > pos and raw[end:end+2] == b"\0\0"
                requested.setdefault(owner,[]).append((pos,end+2-pos))
                walk_symbols.add((owner,pos))
        m = re.search(r'^static s32 func_[0-9A-F]+_\w+\(Model_b013_01E001A0 \*m, Fx_b013_01E001A0 \*o, s32 kind, f32 scale\) \{',text,re.M)
        if not m: continue
        body = text[m.end():text.index('\n}',m.end())]
        refs = re.findall(r'extern (\w+) D_([0-9A-F]{8})_(\w+);',body)
        assert len(refs)==2
        for ty,addr,owner in refs:
            assert owner==src.stem and re.search(r'Vec4f v\[8\];\s*\} '+ty+';',text[:m.start()])
            requested.setdefault(owner,[]).append((int(addr,16)-0x1e00000,8*16))
        outline_count += 1
    assert outline_count==40
    assert walk_owners == set(WALK_SITES) and len(walk_symbols)==109
    # Fault the address store, event terminator and data boundary separately.
    # b040 stages its two pointers before the stores; clobbering a2 in that
    # gap must not quietly bind the numeric record it used to point to.
    def reject_walk(owner,change,limit=None):
        raw=bytearray((assets/(owner+".mwo")).read_bytes())
        pc=WALK_SITES[owner][0]
        change(raw,pc)
        try:
            list(walk_lists(owner,raw,0x1e00000,pc+52,len(raw) if limit is None else limit))
        except ValueError:
            return
        raise AssertionError("accepted malformed frame list: "+owner)
    reject_walk("b040",lambda b,p:struct.pack_into("<I",b,p+20,0x92060014))
    reject_walk("b245",lambda b,p:struct.pack_into("<I",b,p+8,0xae8200b0))
    reject_walk("b245",lambda b,p:struct.pack_into("<h",b,0x630e,-1))
    reject_walk("b245",lambda b,p:None,0x630e)
    # Inspect every ELF section, including duplicates of source shapes in
    # different overlays. Infer sizes independently from the C declarations
    # and have the target compiler check the actual aggregate types.
    root = Path(__file__).resolve().parents[2]
    declared = (root/"include/game.h").read_text()
    binary = obj.read_bytes()
    assert binary[:7] == b"\x7fELF\x01\x01\x01" and struct.unpack_from("<H",binary,18)==(42,)
    shoff, = struct.unpack_from("<I", binary, 32)
    stride,count,names = struct.unpack_from("<3H",binary,46)
    sections = [struct.unpack_from("<10I",binary,shoff+i*stride) for i in range(count)]
    strings = binary[sections[names][4]:sections[names][4]+sections[names][5]]
    expected = {(m,off):size for m,spans in requested.items() for off,size in spans}
    emitted, inputs, ctext, types, checks = {}, {}, {}, {}, set()
    def add_type(ty, source, owner):
        if ty in ("f32","s32","u32","u16","s16","s8","u8"):
            return ty
        key = owner + "_" + ty
        if key in types:
            return key
        match = re.search(r'typedef struct(?: \w+)?\s*\{([^{}]*)\}\s*'+ty+r'\s*;',source,re.S)
        assert match is not None, ty
        body = match[1]
        # Only plain numeric fields and aggregates (no pointers or bitfields).
        for fields in body.strip().split(";"):
            if fields.strip():
                assert re.fullmatch(r'\s*\w+\s+[\w\s,\[\]]+',fields), fields
                dep = fields.split()[0]
                body = re.sub(r'\b'+dep+r'\b',add_type(dep,source,owner),body)
        types[key]=body
        return key
    for no,_,_,_,off,size,*_ in sections:
        sec = strings[no:strings.index(0,no)].decode()
        m = re.fullmatch(r'\.rodata\._(D_([0-9A-F]{8})_(\w+))',sec)
        if not m:
            continue
        symbol,addr,owner = m.groups()
        if owner not in inputs:
            inputs[owner]=(assets/(owner+".mwo")).read_bytes()
            ctext[owner]=(root/f"src/mod/{owner}.c").read_text()
        pos=int(addr,16)-0x1e00000
        assert (owner,pos) not in emitted
        assert inputs[owner][pos:pos+size]==binary[off:off+size], symbol
        emitted[owner,pos]=size
        if (owner,pos) not in expected:
            source=ctext[owner]
            assert re.search(r'\b'+symbol+r'\b',source),symbol
            decl = r'\bextern\s+(\w+)\s+'+symbol+r'\s*;'
            ty=(re.search(decl,source) or re.search(decl,declared))
            assert ty is not None, symbol
            ty=ty[1]
            checks.add((add_type(ty,source,owner),size))
    assert all(emitted.get(k)==v for k,v in expected.items())
    assert len(geometry)==36 and all(emitted.get(k)==v for k,v in geometry.items())
    assert len(emitted)==1001 and len(emitted.keys()-expected.keys())==792
    unit = '#include "common.h"\n' + ''.join(
        'typedef struct {'+body+'} '+ty+';\n' for ty,body in types.items())
    unit += ''.join(f'_Static_assert(sizeof({ty})=={size},"{ty}");\n' for ty,size in sorted(checks))
    subprocess.run([args.cc,"-std=gnu17","-ml","-m4-single","-ffreestanding","-DDOTR_DREAMCAST",
                    "-I"+str(root/"include"),"-x","c","-fsyntax-only","-"],input=unit,text=True,check=True)
    original = asm.read_bytes()
    try:
        emit_tables(assets, asm)
    except FileExistsError:
        assert asm.read_bytes() == original
    else:
        raise AssertionError("overwrote output")
    (tmp/"b032.mwo").symlink_to(assets/"b032.mwo")
    (tmp/"c560.mwo").write_bytes(b"not a module")
    try:
        emit_tables(tmp, tmp/"bad.S")
    except ValueError:
        assert not (tmp/"bad.S").exists()
    else:
        raise AssertionError("accepted a foreign module")
print(f"All {len(emitted)} SH-4 sections match original bytes and extents; "
      f"{len(checks)} C type/size checks; input, overwrite and four walk rejection cases pass.")
