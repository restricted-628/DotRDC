"""Bind numeric overlay constants from the owner's NTSC-U modules, not EE code."""
import argparse
from collections import defaultdict
import csv
import hashlib
from pathlib import Path
import struct
from effect_c_tables import C_TABLE_OWNERS, c_table_spans
import effect_cm_tables
import effect_high_tables
import effect_low_tables

FAMILIES = (effect_low_tables,effect_high_tables,effect_cm_tables)
TABLE_SOURCES = tuple("dreamcast/"+n+".py" for n in
                      ("effect_tables","effect_c_tables",*(m.__name__ for m in FAMILIES)))

MANIFEST = Path(__file__).resolve().parents[1] / "config/modules.tsv"
# File offsets from the original load base. Explicit object lengths exclude
# padding, pointers, and callbacks. Some numeric constants precede .data.
SPANS = {
    "b032": ((0x5f00, 72), (0x5f50, 24), (0x5f70, 24), (0x5f90, 96),
             (0x5ff0, 24), (0x6010, 24), (0x6030, 96), (0x6090, 10), (0x60a0, 8)),
    "c560": ((0x2f80, 8),),
    # Four-float vectors copied by the terrain, model and card-quad effects.
    "c502": ((0xd80, 4*16),),
    "c601": ((0x3280, 4*16),),
    "c604": ((0x4600, 4*16), (0x4640, 4*16)),
    "c605": ((0x3e00, 4*16),),
}


# These routines copy numeric texture/UV or geometry records to stack locals. Match
# the actual loads AND stores, not just a function name or the distance to the
# next data label. Other compiler schedules are left unbound.
RECORD_SIZES = {"ShFx_Blade": (72, 24), "ShFx_Ndl": (24,),
                "ShFx_Flear01": (24,), "ShFx_Core01": (24,),
                "ShFx_Mptc": (96,), "ShFx_Swave01": (96,), "LkSetLight": (64,),
                "ShFx_Vlt01": (48,), "ShFx_Vlt02": (48,),
                "LkPrim_SortEye": (128,), "LkSortMarker": (128,)}
QUAD_BLOCK = (0x78e50000, 0x78e40010, 0x78e30020, 0x78e20030,
              0x7cc50000, 0x7cc40010, 0x7cc30020, 0x7cc20030)
COPY = {24: (0x78430000, 0xdc420010, 0x7c830000, 0xfc820010),
        72: QUAD_BLOCK + (0xdce20040, 0xfcc20040),
        96: QUAD_BLOCK + (0x78e30040, 0x78e20050, 0x7cc30040, 0x7cc20050)}


def address(hi, lo):
    return ((hi & 0xffff) << 16) + ((lo & 0xffff) ^ 0x8000) - 0x8000


# Other instruction schedules of those same copies. A four-digit word means
# match the opcode and registers, not the relocated address or stack offset.
# The triples locate LUI, ADDIU and the verified copied byte extent.
SCHEDULES = (
    (("ShFx_Vlt01","ShFx_Vlt02"), "3c02 2442 27a5 78440000 78430010 78420020 "
     "7ca40000 7ca30010 7ca20020", ((0,1,48),)),
    # Four iterations, two 16-byte vectors per iteration, advancing the
    # source and local destination by 0x20 (last increment in delay slot).
    (("LkPrim_SortEye",), "3c02 2446 27a5 24040004 7fb00000 78c30000 78c20010 "
     "2484ffff 7ca30000 7ca20010 24c60020 1c80fff9 24a50020", ((0,1,128),)),
    (("LkSortMarker",), "3c02 2446 c4a20024 84a30016 00041043 44820000 70a0b628 "
     "46800020 24040004 00031043 27a5 46001042 44820000 00000000 46800020 46001082 "
     "78c30000 78c20010 2484ffff 7ca30000 7ca20010 24c60020 1c80fff9 24a50020", ((0,1,128),)),
    (("LkSetLight",), "3c02 e7b40000 2442 46006506 78470000 78460010 78430020 "
     "70a08628 27a8 70808e28 78420030 7d070000 7d060010 7d030020 7d020030", ((0,2,64),)),
    (("ShFx_Flear01",), "3c02 e7b50004 2442 e7b40000 78430000 70808628 27a4 "
     "70a0b628 dc420010 7c830000 fc820010", ((0,2,24),)),
    (("ShFx_Core01",), "3c02 e7b50004 2442 e7b40000 78430000 70808e28 27a4 "
     "70a08628 dc420010 7c830000 fc820010", ((0,2,24),)),
    (("ShFx_Ndl",), "3c02 e7b50004 2442 e7b40000 78430000 70808628 27a4 "
     "afa6 afa5 dc420010 7c830000 fc820010", ((0,2,24),)),
    (("ShFx_Mptc","ShFx_Swave01"), "3c02 e7b50004 2447 e7b40000 afa5 70808628 afa6 "
     "78e50000 78e40010 78e30020 78e20030 27a6 7cc50000 7cc40010 7cc30020 "
     "7cc20030 78e30040 78e20050 7cc30040 7cc20050", ((0,2,96),)),
    (("ShFx_Blade",), "3c02 244a 70a0f628 70809628 79480000 79470010 79450020 79440030 "
     "27a9 3c02 2443 7d280000 7d270010 7d250020 7d240030 dd450040 afa6 3c02 27a6 "
     "2442 fd250040 78650000 27a4 dc630010 7cc50000 fcc30010 78430000 dc420010 "
     "7c830000 fc820010", ((0,1,72),(9,10,24),(17,19,24))),
)
SCHEDULES = [(families, [(int(s,16),16 if len(s)==4 else 0) for s in pattern.split()], refs)
             for families,pattern,refs in SCHEDULES]


def records(words, routine, base):
    for i in range(len(words)-2):
        hi, lo, sp = words[i:i+3]
        if hi >> 16 != 0x3c02:  # lui v0
            continue
        for families, pattern, refs in SCHEDULES:
            if routine in families and i+len(pattern) <= len(words) and all(
                    words[i+j] >> shift == val for j,(val,shift) in enumerate(pattern)):
                for h,l,size in refs:
                    yield address(words[i+h], words[i+l])-base, size
        for size in RECORD_SIZES[routine]:
            if size not in COPY:
                continue
            # addiu v0/a3,v0,lo; addiu destination,sp,local
            args = (0x2442, 0x27a4) if size == 24 else (0x2447, 0x27a6)
            if (lo >> 16, sp >> 16) == args and words[i+3:i+3+len(COPY[size])] == COPY[size]:
                yield address(hi, lo)-base, size


# A complete small callback: two four-byte color copies to separate locals,
# followed by the call using a2/a3 as pointers. Do not include the alignment
# gap between colors, and do not treat arbitrary LUI/load pairs as data.
COLOR_CALL = (0x27bdffe0, 0x3c020000, 0x24420000, 0x7fbf0000, 0xc4400000,
              0x27a60018, 0x27a7001c, 0x24040002, 0x3c020000, 0x24420000,
              0xe4c00000, 0xc4400000, 0x70002e28, 0x70004628, 0x0c07dc5c,
              0xe4e00000, 0x7bbf0000, 0x70001628, 0x03e00008, 0x27bd0020)


def colors(words, base):
    if len(words) < len(COLOR_CALL):
        return
    masked = list(words[:len(COLOR_CALL)])
    for i in (1, 2, 8, 9):
        masked[i] &= 0xffff0000
    if tuple(masked) == COLOR_CALL:
        for i in (1, 8):
            yield address(words[i], words[i+1])-base, 4


# File offset of the first frame-list assignment in each walk initializer.
# Decimal shape is a run of LUI/ADDIU/SW; cN stores the same pointer N
# times in reverse slot order; d loads both pointers before the stores.
WALK_SITES = {
    "b"+owner: (int(pc,16),shape) for owner,pc,shape in
    (spec.split(":") for spec in """
    002:617c:2 010:5df4:4 011:51e4:2 024:4e10:2 029:602c:d 032:56c4:2
    040:6f34:d 042:6300:2 050:4e40:2 063:4e7c:2 075:537c:2 076:4cb0:2
    077:59ec:2 078:5df4:c4 085:458c:2 090:5a2c:4 095:3d74:2 104:3f98:2
    106:56ec:4 109:5f84:2 114:5534:2 126:510c:3 131:660c:d 132:6bc4:d
    137:6490:d 155:6300:2 160:6330:2 176:4f04:4 200:68ac:2 239:53a8:2
    240:4cd4:2 245:59ec:2 255:6834:2 265:4f7c:2 375:4fcc:3 381:5114:d
    404:3e84:d 437:5d58:c2 449:53c8:4 455:5be0:d 468:62f4:2 473:6330:2
    478:5da4:2 480:6314:2 508:5f0c:4 510:4d9c:d 526:5f80:d 553:5e18:2
    596:3e84:d 843:6a0c:4""".split())
}


def walk_lists(name, raw, base, floor, limit):
    """Yield (scene slot index, file offset, byte length) including the s16 sentinel."""
    pc, shape = WALK_SITES[name]
    if pc < 128 or pc+13*4 > floor:
        raise ValueError(f"{name}: walk initializer outside code")
    words = struct.unpack_from("<13I", raw, pc)
    if shape == "d":
        # The intervening instructions touch only v0/v1/a0/a3 or scene
        # byte fields, never the staged a2/a1 pointer registers.
        extra = int(words[5] >> 26 == 40)
        middle = words[4:10+extra]
        ops = [40]+[40]*extra+[36,9,9,9,40]
        if any(w >> 26 != op or ((w >> 16) & 31) in (5,6)
               for w,op in zip(middle,ops)):
            raise ValueError(f"{name}: unknown delayed walk pointer stores")
        refs = [(0,1,10+extra,6),(2,3,11+extra,5)]
    elif shape.startswith("c"):
        refs = [(0,1,2+i,2) for i in reversed(range(int(shape[1:])))]
    else:
        refs = [(3*i,3*i+1,3*i+2,2) for i in range(int(shape))]
    first = words[refs[0][2]]
    scene, field = (first >> 21) & 31, first & 65535
    if not 16 <= scene <= 20 or field not in (168,172):
        raise ValueError(f"{name}: unknown walk scene layout")
    for i,(h,l,s,r) in enumerate(refs):
        if (words[h] >> 16 != 0x3c02 or words[l] >> 16 != 0x2440+r or
            words[s] != (0xac000000 | scene << 21 | r << 16 | (field+4*i))):
            raise ValueError(f"{name}: frame pointer not installed in slot {i}")
        offset = address(words[h], words[l])-base
        if offset % 2 or not floor <= offset < limit:
            raise ValueError(f"{name}: frame list outside numeric data")
        # Walk consumers scan signed halfwords while positive. Verify a real
        # zero terminator rather than padding to the next aligned label.
        for n in range(1,17):
            if offset+2*n > limit:
                raise ValueError(f"{name}: truncated walk frame list")
            frame, = struct.unpack_from("<h", raw, offset+2*n-2)
            if frame <= 0:
                if frame or n == 1:
                    raise ValueError(f"{name}: unexpected walk frame sentinel")
                yield i,offset,2*n
                break
        else:
            raise ValueError(f"{name}: unterminated walk frame list")


def emit_tables(modules, output):
    with MANIFEST.open() as f:
        manifest = {r["name"]: r for r in csv.DictReader(f, delimiter="\t")}
    lines, identities = [], {}
    with MANIFEST.with_name("module_names.tsv").open() as f:
        funcs = defaultdict(list)
        for row in csv.DictReader(f, delimiter="\t"):
            funcs[row["module"]].append((int(row["address"], 16), row["name"]))
    selected = {m for m, fs in funcs.items() if any(n == "LkSetQuadrAnimeBoard"
                or n in RECORD_SIZES or "_OBJ_MOVE_" in n for _, n in fs)}
    additional = sorted({name for family in FAMILIES for name in family.OWNERS})
    for name in dict.fromkeys((*SPANS, *C_TABLE_OWNERS, *WALK_SITES, *additional, *sorted(selected))):
        raw = (modules / (name + ".mwo")).read_bytes()
        r = manifest[name]
        if hashlib.sha1(raw).hexdigest() != r["sha1"]:
            raise ValueError(f"{name}: module does not match NTSC-U manifest")
        magic, slot, base, text, data, bss, cb0, cb1, label = struct.unpack_from("<4s7I32s", raw)
        fields = ("slot", "entry", "text", "data", "bss", "cb_start", "cb_end")
        if (magic != b"MWo3" or label.rstrip(b"\0") != (name + ".bin").encode() or
                (slot, base, text, data, bss, cb0, cb1) != tuple(int(r[k], 0) for k in fields)
                or len(raw) != 128 + text + data):
            raise ValueError(f"{name}: unexpected module layout")
        spans = list(SPANS.get(name, ()))
        spans.extend(c_table_spans(name,raw,base))
        writable = set()
        for family in FAMILIES:
            if name in family.OWNERS:
                spans.extend(family.spans(name,raw,base))
                if hasattr(family,"writable_spans"):
                    writable.update(family.writable_spans(name,raw,base))
        # CodeWarrior can put constants at the tail of .text, before .data.
        # Use the module splitter's last-return + delay-slot boundary, without
        # searching outside the aligned instruction stream.
        code = struct.unpack_from(f"<{text//4}I", raw, 128)
        last_return = max((j for j, w in enumerate(code) if w == 0x03e00008), default=None)
        data_floor = 128 + (text if last_return is None else min(text, ((last_return+2)*4+7)&~7))
        if name in WALK_SITES:
            spans.extend((offset,size) for _,offset,size in
                         walk_lists(name,raw,base,data_floor,min(len(raw),cb0-base)))
        fs = sorted(funcs[name])
        for i, (pc, routine) in enumerate(fs):
            start = pc - base
            if routine in RECORD_SIZES or "_OBJ_MOVE_" in routine:
                end = min(start+0x100, fs[i+1][0]-base if i+1<len(fs) else 128+text)
                if not 128 <= start < end <= 128+text:
                    raise ValueError(f"{name}: invalid effect function extent")
                words = struct.unpack_from(f"<{(end-start)//4}I", raw, start)
                recovered = (records(words, routine, base)
                             if routine in RECORD_SIZES else colors(words, base))
                for offset, size in recovered:
                    if offset < data_floor or offset % 4:
                        raise ValueError(f"{name}: numeric record not in aligned module data")
                    spans.append((offset, size))
            if routine != "LkSetQuadrAnimeBoard":
                continue
            for delta in (0x180, 0x210):
                pc = start + delta
                if not 128 <= start <= pc <= 128+text-8:
                    raise ValueError(f"{name}: outline outside text")
                hi, lo = struct.unpack_from("<II", raw, pc)
                # lui v0,hi; addiu a2,v0,lo : source of the eight-Vec4 copy.
                if hi >> 16 != 0x3c02 or lo >> 16 != 0x2446:
                    raise ValueError(f"{name}: unrecognized outline table load")
                addr = ((hi & 65535) << 16) + ((lo & 65535) ^ 32768) - 32768
                spans.append((addr-base, 8*16))
        end = 128
        if writable.intersection(spans):
            raise ValueError(f"{name}: conflicting storage classes for table")
        for offset, size in sorted(set(spans) | writable):
            if not end <= offset < offset + size <= min(len(raw), cb0 - base):
                raise ValueError(f"{name}: invalid or overlapping table")
            end = offset + size
            obj = raw[offset:end]
            if name == "b032" and offset in (0x6090, 0x60a0):
                frames = struct.unpack("<" + "h" * (size // 2), obj)
                if frames[-1] or min(frames[:-1]) <= 0:
                    raise ValueError(f"{name}: invalid frame list")
            sym = f"_D_{base + offset:08X}_{name}"
            seg,flags = ("data","aw") if (offset,size) in writable else ("rodata","a")
            lines.extend([f'.section .{seg}.{sym},"{flags}"', ".balign 16",
                          f".global {sym}", f".type {sym},@object", sym + ":"])
            for i in range(0, size, 16):
                lines.append(".byte " + ",".join(hex(x) for x in obj[i:i+16]))
            lines.append(f".size {sym},.-{sym}")
        if spans or writable:
            identities[name] = r["sha1"]
    with output.open("x") as f:
        f.write("\n".join(lines) + "\n")
    return identities


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("modules", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    emit_tables(args.modules, args.output)
