"""Native storage for the NTSC-U resident event, camera, text and GS inputs."""
import struct


# The resident emitter supplies one initialized object and any listed views.
# The event variable is changed by SzEvent_Init. The others are inputs, not
# additional space for the adjacent packet/atlas or camera structures.
TABLES = (
    (0x28ff20, "D_0028FF20", 4, ()),   # SzGame_ModeDrawLast, one packed colour
    (0x28ff28, "D_0028FF28", 8, ()),   # lSzGame_DrawTitle_Pipe, eight row edges
    # SzDuel_SetupCard_Pipe: small/large frame atlas, ten 10-byte entries each.
    (0x28ff30, "D_0028FF30", 2 * 10 * 10, ()),
    (0x292468, "eventLoadedScene", 4, ()),
    (0x292470, "D_00292470", 16, ()),  # event placement, four floats
    (0x293020, "defaultCameraSpherical", 16, ()),
    (0x293030, "defaultCameraPos", 16, ()),
    (0x293050, "D_00293050", 16, ()),  # camera reset (one quadword)
    (0x293060, "D_00293060", 16, ()),  # look-with-roll translation
    (0x293cc0, "anOfs_TEXETC", 4 * 4, (
        ("D_00293CC4", 4), ("D_00293CC8", 8), ("D_00293CCC", 12))),
    (0x293d28, "D_00293D28", 3 * 4, ()),  # decimal digits, not a 16-byte vector
    (0x293d38, "D_00293D38", 3 * 4, ()),
    (0x293d48, "D_00293D48", 3 * 4, ()),
    (0x293ed8, "D_00293ED8", 4, ()),  # packed soft-focus color
    (0x293ee0, "ditherMatrices", 4 * 8, ()),  # ExDitherMatrixEz_Pipe bounds index < 4
    (0x293f00, "D_00293F00", 4, ()),  # default render-target clear color
    # The same card drawer addresses its layout as a struct or by fields.
    # Eight XY pairs per size, 32-byte stride also for each halfword view.
    (0x2bed50, "D_002BED50", 2 * 32,
     tuple((f"D_{0x2bed50+off:08X}", off) for off in (2,4,6,12,14,16,18,24,26))),
    # SzView_InitCamera and the SzText loaders pass these as C strings;
    # include the terminator, not padding or adjacent unrelated strings.
    (0x2cfc50, "D_002CFC50", 23, ()),
    (0x2cfc67, "D_002CFC67", 6, ()),
    (0x2d074b, "D_002D074B", 5, ()),
    (0x2d0750, "D_002D0750", 16, ()),
    (0x2d0760, "D_002D0760", 6, ()),
)


# (literal address, size including NUL). Emit only the authenticated image's
# strings; never use EE pointer words as SH-4 addresses. These two ranges
# end just before the separately named 0x2d074b and 0x2d07f4 literals.
_MERGE_NAMES = (
    (0x2d0710, 8), (0x2d0718, 8), (0x2d0720, 8), (0x2d0728, 7),
    (0x2d072f, 7), (0x2d0736, 7), (0x2d073d, 7), (0x2d0744, 7),
)
_BASE_NAMES = (
    (0x2d07c0, 5), (0x2d07c5, 6), (0x2d07cb, 5), (0x2d07d0, 6),
    (0x2d07d6, 6), (0x2d07dc, 5), (0x2d07e1, 7), (0x2d07e8, 6),
    (0x2d07ee, 6),
)


def emit_pointer_tables(lines, span):
    """Emit the two native pointer planes and their read-only literal targets."""
    merge = tuple(addr for addr, _ in _MERGE_NAMES)
    base = tuple(addr for addr, _ in _BASE_NAMES)
    # The final three merge slots intentionally share the same suffix.
    groups = (("gSzText_apchMerge", 0x293cd0, merge + (merge[-1],) * 2),
              ("gBaseStr", 0x293d00, base))
    for name, source, targets in groups:
        if struct.unpack(f"<{len(targets)}I", span(source, 4*len(targets))) != targets:
            raise ValueError(f"{name}: unexpected source pointer layout")

    for objects in (_MERGE_NAMES, _BASE_NAMES):
        lines.append(f'.section .rodata.resident_names_{objects[0][0]:x},"a",@progbits')
        for addr, size in objects:
            data = span(addr, size)
            if (len(data) != size or data[-1] or not data[:-1] or
                    not all(32 <= b < 127 for b in data[:-1])):
                raise ValueError(f"unexpected literal extent at {addr:#x}")
            sym = f"_D_{addr:08X}"
            lines.extend((f".global {sym}", f".type {sym},@object", f"{sym}:",
                          ".byte " + ",".join(str(b) for b in data), f".size {sym},.-{sym}"))

    for name, source, targets in groups:
        lines.extend((f'.section .rodata.{name},"a",@progbits', ".balign 4",
                      f".global _{name}", f".type _{name},@object", f"_{name}:"))
        for index, target in enumerate(targets):
            if name == "gSzText_apchMerge" and index:
                # The C loader names these as individual char * fields.
                view = f"_D_{source+4*index:08X}"
                lines.extend((f".global {view}", f".type {view},@object", f"{view}:", f".size {view},4"))
            lines.append(f".long _D_{target:08X}")
        lines.append(f".size _{name},.-_{name}")
