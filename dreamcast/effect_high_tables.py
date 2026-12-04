"""Numeric records used by upper battle overlays in the owner's NTSC-U module set.

The caller verifies the module hash and header. Sites are original file offsets
of address-forming ADDIUs; record sizes come from the recovered copies of
typed locals, not the gap to the next symbol. No module contents are stored.
"""
import struct


# source address instruction (hex) / complete object size (bytes):
# packed colors, UV descriptors, point/axis/rotation vectors, frame indices.
_COPIES = {
    name: tuple((int(pc, 16), int(size)) for pc, size in
                (field.split("/") for field in fields.split(",")))
    for name, fields in (line.split() for line in """
b402 2c60/4,2c78/4
b403 16e4/4,1700/4
b405 346c/48
b408 2718/48
b419 21d0/64
b423 247c/16
b439 3c40/68
b443 40c0/4,40d4/4
b444 3c4c/48
b449 5260/68
b455 5ad0/68
b457 2718/24,641c/68
b458 2c08/24
b467 2a50/64
b473 5100/48
b490 1168/4,1180/4
b491 32f0/4,3308/4
b495 2c44/4,2c60/4
b499 2b14/4,2b30/4
b500 3920/4,3938/4
b501 3814/4,3830/4
b504 1888/4,18a0/4
b508 524c/48
b509 2e50/4,2e68/4
b526 36b8/48
b551 24ac/16
b553 5cc0/68
b556 3ea4/96
b558 1908/48
b570 2fd8/4,2ff4/4
b572 2488/4,24a4/4
b576 248c/16
b581 1188/64,18f4/96
b582 47dc/4,4b34/4
b583 2718/48
b589 2994/4,29b0/4
b598 1908/48,2398/24
b613 3630/64
b617 3e0/40,4b58/24,5388/24,6244/192
b621 248c/16
b625 d8/4,e8/4
b628 22d0/64,3f48/64
b638 2c68/64,34d0/64
b644 3ea4/96
b649 1d90/48
b706 c38/48,16c8/24
b710 43c4/48
b714 3244/4,3260/4
b715 2e3c/48
b716 284c/48
b728 4288/50
b729 d4/4,e4/4
b730 d4/4,e4/4
b732 4670/4,4688/4
b742 1964/96
b756 4340/4,4358/4
b758 4d40/68
b762 3868/48
b767 1908/48,2398/24
b771 31c0/4,31d8/4
b773 17e4/144,2f60/64,3978/16
b774 2174/4,2190/4
b848 1df8/64
b853 39d8/48
""".strip().splitlines())
}
_CUES = {"b407": 0x5a10, "b463": 0x4aa4, "b715": 0x5820, "b761": 0x7994}
_DIAGNOSTICS = {"b421": (0x345c, 6), "b570": (0x2260, 7)}
OWNERS = tuple(sorted(_COPIES.keys() | _CUES.keys() | _DIAGNOSTICS.keys() | {"b712"}))


def _object(name, raw, base, pc, size):
    """Resolve the real reference, excluding header, executable and loader BSS."""
    text, = struct.unpack_from("<I", raw, 12)
    cb, = struct.unpack_from("<I", raw, 28)
    if not 128 <= pc < 128 + text <= len(raw):
        raise ValueError(f"{name}: reference outside module text")
    words = struct.unpack_from("<4I", raw, pc - 12)
    addiu = words[-1]
    hi = 0x3c000000 | (addiu >> 21 & 31) << 16 | ((base + 0x8000) >> 16)
    if addiu >> 26 != 9 or hi not in words[:3]:
        raise ValueError(f"{name}: missing overlay address at {pc:#x}")
    offset = ((hi & 65535) << 16) + ((addiu & 65535) ^ 32768) - 32768 - base
    code = struct.unpack_from(f"<{text // 4}I", raw, 128)
    # Constants may precede the padded text boundary. Exclude the last JR RA
    # and its delay slot as well as the BSS overlaid on the module's file tail.
    last_return = max((i for i, w in enumerate(code) if w == 0x03e00008), default=-1)
    if last_return < 0 or not 128 + (last_return + 2)*4 <= offset < offset + size <= min(len(raw), cb - base):
        raise ValueError(f"{name}: reference does not select initialized data")
    return offset, size


def spans(name, raw, base):
    """Read-only surfaces; never includes the two b848 camera/sprite BSS users."""
    for pc, size in _COPIES.get(name, ()):
        yield _object(name, raw, base, pc, size)
    if name in _DIAGNOSTICS:
        pc, size = _DIAGNOSTICS[name]
        offset, _ = _object(name, raw, base, pc, size)
        fmt = raw[offset:offset + size]
        # The first call has a single integer argument; the second has none.
        call = pc + 4 if name == "b421" else pc - 4
        if (struct.unpack_from("<I", raw, call)[0] != (3 << 26 | 0x199b50 >> 2) or
                not fmt.endswith(b"\n\0") or not all(32 <= c < 127 for c in fmt[:-2]) or
                fmt.count(b"%") != int(name == "b421") or
                (name == "b421" and (b"%x" not in fmt or
                 struct.unpack_from("<I", raw, call + 4)[0] != 0x24051720))):
            raise ValueError(f"{name}: invalid diagnostic or argument")
        yield offset, size
    if name == "b712":
        # Two 24-byte texture records per effect. The first consumer also
        # passes complete records to ShFx_SetTexFT4. The second's caller
        # selects index 1. Do not include the following jump-table words.
        for pc in (0x1068, 0x1628):
            off, size = _object(name, raw, base, pc, 48)
            words = struct.unpack_from("<13I", raw, pc)
            if (words[1:7] != (0x00432021, 0x92030008, 0x00031040, 0x00431021,
                               0x000218c0, 0x3c0201e0) or
                    words[7] != words[0] + 4 or
                    words[8:12] != (0x00431021, 0x90450000, 0x8c840000, 0x0c080afc)):
                raise ValueError(f"{name}: unexpected indexed texture descriptor")
            for i in (0, 24):
                bank, frame, flags, pad, u, u_end, v, v_end = struct.unpack_from("<iBBH4i", raw, off+i)
                if not (bank == 4 and frame <= 15 and flags in (1, 2) and not pad and
                        0 <= u < u_end <= 256 and 0 <= v < v_end <= 256):
                    raise ValueError(f"{name}: invalid texture rectangle")
            yield off, size


def writable_spans(name, raw, base):
    """The cue scan admits two alpha stores; these are initialized data, not BSS."""
    if name not in _CUES:
        return
    pc = _CUES[name]
    off, size = _object(name, raw, base, pc, 40)
    words = struct.unpack_from("<56I", raw, pc)
    stores = (0xa2430013, 0xa243000f)
    if (not any(words[i:i+2] == stores for i in range(len(words)-1)) or
            0x30630040 not in words or 0x26520014 not in words or 0x96420000 not in words):
        raise ValueError(f"{name}: unexpected cue scan or alpha stores")
    start, end, _, flags = struct.unpack_from("<HHBB", raw, off)
    # These four arrays each contain one numeric, non-ramping cue plus a
    # full zero sentinel. Flags are never changed. A ramping cue would
    # overwrite both alpha bytes before submission, not read the old ramp.
    if not (0 < start <= end and flags == 0 and raw[off+20:off+40] == bytes(20)):
        raise ValueError(f"{name}: unexpected initial cue or sentinel")
    yield off, size
