"""Read-only C/M overlay records. Offsets refer to the manifest-checked NTSC-U MWO."""
import struct


# Each use copies a typed numeric record to a stack local. Instruction indexes
# below are relative to the ADDIU low half of the record address. The first
# two indexes locate its LUI and the ADDIU of the stack destination; the two
# sequences pair each source load with the store of that same register.
COPIES = {
    "rgba15": (-2, 5, (1,), (7,)),
    "rgba20": (-2, 6, (2,), (8,)),
    "rgba56": (-1, 7, (2,), (9,)),
    "six": (-1, 12, (8,9,10,11,19,20), (15,16,17,18,21,22)),
    "six_board": (-1, 1, (5,6,7,8,16,17), (12,13,14,15,18,19)),
    "quad": (-1, 5, (2,3,4,8), (9,10,11,12)),
    "eight": (-2, 1, (7,8), (10,11)),
    "eight555": (-1, 1, (4,5), (7,8)),
    "bytes_a": (-1, 5, (1,2,3,4,12), (8,9,10,11,14)),
    "bytes_b": (-1, 6, (8,9,10,11,16), (12,13,14,15,18)),
    "grid_x": (-2, 5, (2,3,4), (10,11,13)),
    "grid_y": (-3, -4, (2,5), (6,7)),
    "ribbon": (-2, 6, (2,3,4,8), (9,10,11,12)),
    "triangles": (-1, 5, (1,2,3,4,10,11), (6,7,8,9,12,14)),
    "quad610": (-2, 18, (14,15,16,17), (22,23,24,25)),
    "quad611": (-2, 6, (2,3,4,5), (9,10,11,13)),
    "quad620": (-1, 6, (2,3,4,5), (7,8,10,12)),
}

# (data offset, address calculation PC, stack-copy schedule). Extents come
# from the transfers, not space up to the next symbol or section boundary.
SITES = {
    "c015": ((0xa00, 0x638, "rgba15"),),
    "c020": ((0x1200, 0xaa0, "rgba20"), (0x1208, 0xe70, "rgba20")),
    "c056": ((0x5400, 0x27b8, "rgba56"),),
    "c500": ((0x3200, 0x3d4, "six"),),
    "c501": ((0xc00, 0x9ac, "quad"),),
    "c505": ((0x4280, 0x39a8, "six_board"), (0x42e0, 0x884, "six"),
             (0x4340, 0x37c4, "eight")),
    "c512": ((0x1f80, 0x124, "six"), (0x1fe0, 0x1980, "eight")),
    "c516": ((0x3f40, 0x3174, "bytes_a"), (0x3f70, 0x3190, "bytes_b")),
    "c518": ((0x3900, 0x124, "six"), (0x3aa0, 0x2940, "grid_x"),
             (0x3ad0, 0x2970, "grid_y")),
    "c529": ((0x2380, 0x1ebc, "six_board"),),
    "c533": ((0x3980, 0x124, "six"), (0x3ae0, 0x21d0, "grid_x"),
             (0x3b10, 0x2200, "grid_y")),
    "c555": ((0x3380, 0x2d80, "eight555"),),
    "c602": ((0x2a00, 0xec8, "ribbon"),),
    "c606": ((0x380, 0xb0, "triangles"),),
    "c607": ((0x380, 0xb0, "triangles"),),
    "c608": ((0x380, 0xb0, "triangles"),),
    "c610": ((0x1a80, 0x1408, "quad610"),),
    "c611": ((0x1400, 0x1110, "quad611"),),
    "c620": ((0x4f80, 0x4328, "quad620"),),
    "m000": ((0x300, 0xa8, "triangles"),),
}
OWNERS = tuple(SITES)


def spans(name, raw, base):
    """Return (MWO offset, size), or reject an unrecognized copy instruction."""
    result = []
    for offset, pc, kind in SITES.get(name, ()):
        def require(ok, message):
            if not ok:
                raise ValueError(f"{name} at {pc:#x}: {message}")

        def insn(i):
            at = pc + i * 4
            require(128 <= at <= len(raw)-4, "truncated copy")
            w, = struct.unpack_from("<I", raw, at)
            return w >> 26, w >> 21 & 31, w >> 16 & 31, w & 0xffff

        h, stack, loads, stores = COPIES[kind]
        lo_op, hi_reg, src, lo_bits = insn(0)
        addr = base + offset
        require(lo_op == 9 and lo_bits == addr & 0xffff and
                insn(h) == (15, 0, hi_reg, (addr + 0x8000) >> 16), "source address")
        op, rs, dst, disp = insn(stack)
        require(op == 9 and rs == 29 and 0 <= disp < 0x8000, "destination is not local")
        if kind.startswith("rgba"):
            widths = (4,)
        elif kind.startswith("bytes"):
            widths = (16,16,8,4,1)  # signed animation offsets, exactly 45 bytes
        elif kind == "grid_x":
            widths = (16,16,8)  # ten scalar floats
        elif kind == "grid_y":
            widths = (16,8)     # six scalar floats
        else:
            widths = (16,) * len(loads)  # four-float vectors
        size = 0
        for width, li, si in zip(widths, loads, stores):
            ld, st = {1:(36,40), 4:(49,57), 8:(55,63), 16:(30,31)}[width]
            op, rs, rt, disp = insn(li)
            require(op == ld and rs == src and disp == size and
                    insn(si) == (st,dst,rt,size), "unmatched local copy")
            size += width
        if kind.startswith("eight"):
            # Four iterations of two Vec4s. Both read and write cursors advance
            # 32; the destination advance is the BGTZ delay instruction.
            i = loads[0]
            op, rs, count, trips = insn(2)
            require((op,rs,trips) == (9,0,4) and
                    insn(i+2) == (9,count,count,0xffff) and
                    insn(i+5) == (9,src,src,size) and
                    insn(i+6) == (7,count,0,0xfff9) and
                    insn(i+7) == (9,dst,dst,size), "unrecognized copy loop")
            size *= trips
        require(offset + size <= len(raw), "truncated source")
        result.append((offset, size))
    return result
