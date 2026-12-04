"""Numeric records used by the low B overlays of the NTSC-U game.

Called only after the enclosing generator authenticates the complete module.
Offsets below are private to each module: owner : file offset : ADDIU site(s).
Sizes of copied objects also match the native C declarations. Never emit a
function, pointer, BSS, or an alignment gap as a numeric table.
"""
import struct


_LAYOUT = {
    'fmt': """
        001:5100:44f0 129:5880:4bc0""",
    '48': """
        002:6d30:5424 024:5500:2f20 042:6e30:5100 050:5600:2f20 070:55c0:3c48 097:71b0:25ec
        099:6bc0:2adc 106:64e0:23a0 123:70f0:4f3c 131:7010:249c 155:6ab0:5100 160:6c30:5100
        200:7950:5b84 238:7040:1908 239:5c70:3620 299:6600:1d90 370:75c0:2718 379:7240:4cb8""",
    '4': """
        003:3100:23f8,29f8 003:3108:2414,2a10 004:1f80:4e4,e80 034:6e00:4060 034:6e08:4078
        045:4780:3514,3a68 045:4788:3530,3a80 064:4880:42c0 089:4c80:4118 112:4880:2678,2a10
        112:4888:2694,2a28 116:6a00:4098,4778 116:6a08:40b4,4790 117:2e00:1d14,20b8
        117:2e08:1d30,20d0 119:5980:41d0,4730 119:5988:41e8,4748 124:2a80:1b08 124:2a88:1b20
        130:2c00:2900 134:3f80:2760,3210 134:3f88:2774,3224 136:2600:1964,1b70 136:2608:1980,1b88
        194:2f00:1ae8,1e10 194:2f08:1b04,1e28 205:3200:1f24,26e8 205:3208:1f40,2700 212:2680:d8
        212:2688:e8 233:4e00:3910,4250 233:4e08:3928,4268 286:2500:14d8,1738 286:2508:14f4,1750
        355:4880:42c0 361:2880:1048 361:2888:1060""",
    '64': """
        013:5200:2c10 025:5400:2000 025:5440:2ba0 026:57c0:3e40 028:4800:2b90 033:66d0:4070
        037:6180:4640 067:3f80:2120 079:4f80:3860 087:4dc0:3b48 103:3500:21d0 184:5e00:2a80
        184:5e80:46f8 185:4740:3338 186:5680:3ee0 187:4d40:3b68 244:3680:21d0 274:3980:21d0
        360:6840:46e0 385:3400:1a98""",
    '30': """
        021:6040:5d18""",
    'cue': """
        023:1100:f60 035:2a40:280c 077:6490:61a8 164:6dd0:6aa4 181:3f20:3cd4 213:5bf0:58c8
        230:5b30:581c 265:5950:56cc""",
    '96': """
        025:54c0:3d04 067:3fc0:2b14 176:5a90:2868 289:4480:2aa4 298:4f00:37f4 385:3440:2204""",
    '68': """
        051:66a0:4ee0 070:55f0:46e0 173:5ec0:4c30 224:79b0:6be0""",
    '24': """
        083:61b0:3f68 104:4a00:2f10 132:76c0:26d0 162:5120:2790 299:66c0:3b70""",
    '16': """
        105:3700:21bc 273:3680:247c 275:3f80:2bec""",
    'tex': """
        133:5380:464,5fc 133:53b0:bfc,e20 241:5400:3648""",
    '80': """
        351:7ab0:6938""",
}
_RECORDS = {}
for _kind, _entries in _LAYOUT.items():
    for _entry in _entries.split():
        _owner, _offset, _sites = _entry.split(":")
        _RECORDS.setdefault("b" + _owner, []).append(
            (_kind, int(_offset, 16), tuple(int(s, 16) for s in _sites.split(","))))
OWNERS = tuple(sorted(_RECORDS))


def _copied_bytes(raw, pc):
    """Track a straight-line retail source-to-destination copy after the ADDIU."""
    w = struct.unpack_from("<I", raw, pc)[0]
    pointers = {(w >> 16) & 31: 0}
    registers = {}
    copied = set()
    branch = None
    loads = {30: 16, 32: 1, 33: 2, 35: 4, 36: 1, 37: 2, 49: 4, 55: 8}
    stores = {31: 16, 40: 1, 41: 2, 43: 4, 57: 4, 63: 8}
    for at in range(pc + 4, min(pc + 4 * 66, len(raw)), 4):
        x = struct.unpack_from("<I", raw, at)[0]
        op, rs, rt = x >> 26, (x >> 21) & 31, (x >> 16) & 31
        imm = (x & 65535) - (65536 if x & 32768 else 0)
        if op in loads:
            dest = (op == 49, rt)
            registers.pop(dest, None)
            if rs in pointers:
                registers[dest] = pointers[rs] + imm, loads[op]
            if op != 49:
                pointers.pop(rt, None)
        elif op in stores:
            if rs in pointers:
                raise ValueError("store through an input table")
            value = registers.get((op == 57, rt))
            if value and value[1] == stores[op]:
                copied.update(range(value[0], value[0] + value[1]))
        elif op in (8, 9, 10, 11, 12, 13, 14, 15):
            offset = pointers.get(rs)
            pointers.pop(rt, None)
            registers.pop((False, rt), None)
            if op == 9 and offset is not None:
                pointers[rt] = offset + imm
        elif op in (0, 28):
            rd = (x >> 11) & 31
            pointers.pop(rd, None)
            registers.pop((False, rd), None)
        elif op == 17:
            if rs == 4:              # MTC1
                registers.pop((True, (x >> 11) & 31), None)
            elif rs >= 16:
                registers.pop((True, (x >> 6) & 31), None)
        elif op in (1, 2, 3, 4, 5, 6, 7):
            if branch is None:
                branch = at
        if (branch is not None and at >= branch + 4) or (not pointers and not registers):
            break
    return copied

def _word(raw, pc):
    return struct.unpack_from("<I", raw, pc)[0]


def _reference(raw, base, pc, offset):
    word = _word(raw, pc)
    source = word >> 21 & 31
    address = base + offset
    if (word >> 26 != 9 or word & 65535 != address & 65535 or
            not any(_word(raw, h) == (0x3c000000 | source << 16 | (address + 32768) >> 16)
                    for h in range(max(128, pc-96*4), pc, 4))):
        raise ValueError(f"missing module address formation at {pc:#x}")
    return word >> 16 & 31


def _special(name, kind, offset, sites, raw, base, limit):
    pc = sites[0]
    if kind == "fmt":
        # Diagnostic print: a0 = format, a1 = one unsigned word.
        if (_word(raw, pc) >> 16 != 0x2444 or _word(raw, pc+4) != (0x0c000000 | 0x199b50 >> 2)
                or _word(raw, pc+8) >> 16 != 0x2405 or raw[offset:offset+6] != b"0x%x\n\0"):
            raise ValueError(f"{name}: unexpected diagnostic format or arguments")
        return 6
    if kind == "tex":
        # SLTI < 2 in both Qprim drawers, two 24-byte id/kind/UV records.
        # The packet builder reads the rectangle through byte 23.
        if name == "b133":
            second = sites[1]
            if not (_word(raw, pc-8) == 0x000220c0 and _word(raw, pc+28) == 0x0c080afc
                    and _word(raw, pc+92) == 0x28410002 and _word(raw, second-8) == 0x000218c0
                    and _word(raw, second+12) == (0x0c000000 | 0x101ee0 >> 2)):
                raise ValueError(f"{name}: unexpected two-row texture lookup")
            return 48
        # B241's nine objects all install tex=0. Its ordinary path uses the
        # direct texture; the alternate table lookup reads only id and kind.
        if (name != "b241" or _word(raw, 0x4670) != 0x24030002 or
                _word(raw, 0x468c) != 0xa0430250 or _word(raw, 0x46a8) != 0xa0400254 or
                _word(raw, pc-8) != 0x000218c0 or
                _word(raw, pc+36) != 0x90450000 or _word(raw, pc+40) != 0x8c840000 or
                _word(raw, pc+44) != 0x0c080afc):
            raise ValueError(f"{name}: unexpected texture id/kind lookup")
        return 5
    # Writable cue lists: each 20-byte record can update both inline colors.
    # The terminal record only contributes its two-byte zero start member.
    if kind != "cue":
        raise ValueError(f"{name}: unknown numeric table")
    reg = _reference(raw, base, pc, offset)
    words = struct.unpack_from("<50I", raw, pc)
    if (not all((0xa0000000 | reg << 21 | 3 << 16 | disp) in words for disp in (15,19)) or
            (0x24000014 | reg << 21 | reg << 16) not in words or
            (0x94020000 | reg << 21) not in words or 0x30630040 not in words):
        raise ValueError(f"{name}: unexpected mutable cue loop")
    at = offset
    for _ in range(3):
        if at+2 > limit:
            break
        start, = struct.unpack_from("<H", raw, at)
        if not start:
            if at == offset:
                break
            return at + 2 - offset
        if at+20 > limit or start > struct.unpack_from("<H", raw, at+2)[0]:
            break
        at += 20
    raise ValueError(f"{name}: invalid or unterminated cue list")


def _spans(name, raw, base, mutable):
    if name not in _RECORDS:
        return
    text, = struct.unpack_from("<I", raw, 12)
    cb0, = struct.unpack_from("<I", raw, 24)
    code = struct.unpack_from(f"<{text//4}I", raw, 128)
    last = max(i for i, w in enumerate(code) if w == 0x03e00008)
    floor = min(128+text, 128+((last*4+8+7) & ~7))
    limit = min(len(raw), cb0-base)
    for kind, offset, sites in _RECORDS[name]:
        if mutable != (kind == "cue"):
            continue
        if not floor <= offset < limit or not all(128 <= pc < floor for pc in sites):
            raise ValueError(f"{name}: invalid table or instruction bounds")
        for pc in sites:
            _reference(raw, base, pc, offset)
        if kind.isdigit():
            size = int(kind)
            # Includes the 30-byte reference list (16+8+4+2), movement/color
            # words, 17-int tables, texture templates and four/five/six vectors.
            if any(_copied_bytes(raw, pc) != set(range(size)) for pc in sites):
                raise ValueError(f"{name}: incomplete {size}-byte copy from {offset:#x}")
        else:
            size = _special(name, kind, offset, sites, raw, base, limit)
        if offset + size > limit:
            raise ValueError(f"{name}: table extends into another storage class")
        yield offset, size


def spans(name, raw, base):
    """Read-only native object spans."""
    yield from _spans(name, raw, base, False)


def writable_spans(name, raw, base):
    """Initialized .data; never pool mutable cue lists across owners."""
    yield from _spans(name, raw, base, True)

