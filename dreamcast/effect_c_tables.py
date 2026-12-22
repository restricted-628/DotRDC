"""Verified local data spans in three NTSC-U C overlays (no module contents)."""
import struct


C_TABLE_OWNERS = ("c021", "c059", "c062")


def c_table_spans(name, raw, base):
    """Return (file offset, length) after the caller has verified the MWO identity/header."""
    if name not in C_TABLE_OWNERS:
        return []

    def require(ok, reason):
        if not ok:
            raise ValueError(f"{name}: {reason}")

    def word(pc):
        require(pc + 4 <= len(raw), f"missing word at {pc:#x}")
        return struct.unpack_from("<I", raw, pc)[0]

    def insn(pc, op, rs, rt, imm):
        # EE I-format load, store, or address calculation.
        require(word(pc) == (op << 26 | rs << 21 | rt << 16 | imm & 0xffff),
                f"unexpected data reference at {pc:#x}")

    def ref(hi, lo, reg, dest, offset):
        addr = base + offset
        insn(hi, 15, 0, reg, (addr + 0x8000) >> 16)  # LUI
        insn(lo, 9, reg, dest, addr)                  # ADDIU (signed low)

    def color(hi, lo, offset, load, stack, stack_offset, store):
        ref(hi, lo, 2, 2, offset)
        insn(load, 0x31, 2, 0, 0)                  # LWC1 f0,0(v0)
        insn(stack, 9, 29, 2, stack_offset)        # address of local RGBA
        insn(store, 0x39, 2, 0, 0)                 # SWC1 f0,0(v0)
        return offset, 4

    if name == "c021":
        spans = [color(0x33a8, 0x33b4, 0x4000, 0x33bc, 0x33cc, 0x9c, 0x33d4)]
        # A NULL-ring diagnostic passes this format to the resident printf
        # wrapper. ADDIU writes a0 in the JAL delay slot; no format arguments.
        ref(0x654, 0x65c, 2, 4, 0x4080)
        require(word(0x658) == (3 << 26 | 0x199b50 >> 2), "unexpected diagnostic callee")
        string = raw[0x4080:0x4090]
        require(len(string) == 16 and string.endswith(b"\n\0") and
                all(32 <= c < 127 and c != ord("%") for c in string[:-2]),
                "unexpected diagnostic extent or format")
        spans.append((0x4080, len(string)))
    elif name == "c059":
        spans = [color(0x3628, 0x3634, 0x6f80, 0x363c, 0x364c, 0xcc, 0x3654),
                 color(0x3d84, 0x3d8c, 0x6f88, 0x3d94, 0x3da4, 0xbc, 0x3dac)]
    else:
        # File offsets and lengths are not inferred from the next symbol or
        # alignment. Each source load is paired with its store into a local.
        ref(0x4fc, 0x504, 2, 2, 0x5900)
        ref(0x768, 0x770, 3, 3, 0x5930)
        ref(0x78c, 0x794, 3, 3, 0x5948)
        insn(0x518, 9, 29, 20, 0xe0)    # local 5 x 2 x s32
        insn(0x784, 9, 29, 6, 0x110)    # local 5 x 2 x s16
        insn(0x788, 9, 29, 30, 0x150)   # local 5 x s16
        for ld, st, load, store, src, dst, reg, disp in (
            (0x510, 0x528, 0x1e, 0x1f, 2, 20, 4, 0),   # LQ/SQ
            (0x514, 0x52c, 0x1e, 0x1f, 2, 20, 3, 16),
            (0x524, 0x534, 0x37, 0x3f, 2, 20, 2, 32),  # LD/SD
            (0x77c, 0x790, 0x1e, 0x1f, 3, 6, 5, 0),
            (0x780, 0x798, 0x31, 0x39, 3, 6, 4, 16),   # LWC1/SWC1
            (0x79c, 0x7a4, 0x37, 0x3f, 3, 30, 4, 0),
            (0x7a0, 0x7ac, 0x21, 0x29, 3, 30, 3, 8),   # LH/SH
        ):
            insn(ld, load, src, reg, disp)
            insn(st, store, dst, reg, disp)
        spans = [(0x5900, 40), (0x5930, 20), (0x5948, 10)]
    require(all(off + size <= len(raw) for off, size in spans), "truncated data span")
    if name == "c062":
        for off, fmt in ((0x5900, "<10i"), (0x5930, "<10h")):
            require(all(0 <= i < 5 for i in struct.unpack_from(fmt, raw, off)),
                    "point index outside the five-arm star")
        require(sorted(struct.unpack_from("<5h", raw, 0x5948)) == list(range(5)),
                "invalid star ribbon order")
    return spans
