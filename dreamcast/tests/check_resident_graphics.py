"""Compare assembled SH-4 storage and pointer relocations with the US executable."""
import re
import struct
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from effect_entries import image_reader
from resident_graphics_data import TABLES
from resident_scratch_data import BSS

def check(elf, obj, readelf):
    retail = elf.read_bytes()
    span = image_reader(retail)
    sh = obj.read_bytes()
    assert struct.unpack_from("<HH", sh, 16) == (1, 42)  # SH relocatable
    shoff, = struct.unpack_from("<I", sh, 32)
    stride, count, strings = struct.unpack_from("<3H", sh, 46)
    headers = [struct.unpack_from("<10I", sh, shoff+i*stride) for i in range(count)]
    names = sh[headers[strings][4]:headers[strings][4]+headers[strings][5]]
    sections = {names[h[0]:names.index(0,h[0])].decode(): h for h in headers}
    # Read the actual symbol table: copies of an interior field with the
    # same initial value must not pass for storage shared with its owner.
    symtab = sections[".symtab"]
    strings = headers[symtab[6]]
    ident = sh[strings[4]:strings[4]+strings[5]]
    syms = {}
    for pos in range(symtab[4],symtab[4]+symtab[5],symtab[9]):
        n, value, _, _, _, sec = struct.unpack_from("<IIIBBH",sh,pos)
        syms[ident[n:ident.index(0,n)].decode()] = sec,value
    for addr, name, size, aliases in (*TABLES,*BSS):
        sec, value = syms["_"+name]
        for alias, off in aliases:
            assert syms["_"+alias] == (sec,value+off), alias
    for addr, name, size, _ in TABLES:
        h = sections[".data."+name]
        assert h[1] == 1 and h[5] == size and sh[h[4]:h[4]+size] == span(addr,size), name
        if addr in (0x2cfc50,0x2cfc67,0x2d074b,0x2d0750,0x2d0760):
            assert span(addr,size).index(0) == size-1, name

    # Selected duel fields are accessed both via an owning object and via
    # literal-address relocations. Neither access path may get its own copy.
    for base, addr, fields in (("duelState",0x317490,(0x318110,0x3181de,0x3181e4)),
                               ("cardTestState",0x318200,(0x31825c,0x318270))):
        sec, value = syms["_"+base]
        for field in fields:
            assert syms[f"_D_{field:08X}"] == (sec,value+field-addr)

    phoff, = struct.unpack_from("<I", retail, 28)
    stride, count = struct.unpack_from("<HH", retail, 42)
    loads = [struct.unpack_from("<8I", retail, phoff+i*stride) for i in range(count)]
    for addr, name, size, _ in BSS:
        h = sections[".bss."+name]
        assert h[1] == 8 and h[5] == size and h[8] >= 16, name
        assert any(tag == 1 and base+filesz <= addr and addr+size <= base+memsz
                   for tag, _, base, _, filesz, memsz, _, _ in loads), name

    rel = subprocess.check_output([readelf, "-rW", str(obj)], text=True)
    for name, addr, count in (("gSzText_apchMerge",0x293cd0,10), ("gBaseStr",0x293d00,9)):
        block = rel.split("'.rela.rodata."+name+"'",1)[1].split("\n\n",1)[0]
        fixups = re.findall(r"^(\w+)\s+\w+\s+R_SH_DIR32\s+\w+\s+_D_([0-9A-F]{8}) \+ 0$",block,re.M)
        expected = struct.unpack(f"<{count}I",span(addr,count*4))
        assert [(int(off,16),int(target,16)) for off,target in fixups] == list(zip(range(0,count*4,4),expected)), name
        for target in expected:
            first = min(expected)
            h = sections[f".rodata.resident_names_{first:x}"]
            start = h[4]+target-first
            end = sh.index(0,start,h[4]+h[5])+1
            assert sh[start:end] == span(target,end-start)
    print(f"{len(TABLES)} initialized objects, {len(BSS)} zero-fill blocks and 19 native pointer relocations match")

if __name__ == "__main__":
    check(Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3])
