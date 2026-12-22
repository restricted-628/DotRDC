"""Resident VU1 lighting and fog cache (NTSC-U). No initial data in PT_LOAD."""


def _lanes(base, offsets):
    return tuple((f"D_{base+off:08X}", off) for off in offsets)


# RhVu1Mac_SetStraightLightToVu1_Ex clears two complete 0x40-byte
# matrices at 0x2090d4/e8. Colors are columns, directions are rows;
# both whole-matrix users must observe the same storage as the lane setters.
_LIGHT_LANES = (4, 8, 16, 20, 24, 32, 36, 40)
BSS = (
    (0x325d50, "vu1LightDirs", 64, _lanes(0x325d50, _LIGHT_LANES)),
    (0x325d90, "vu1LightColors", 64, _lanes(0x325d90, _LIGHT_LANES)),
    # Separate word in RhVu1Mac_ChangeDrawMethod's return delay slot.
    (0x325dd0, "vu1DrawMethod", 4, ()),
    # Four derived fog coefficients followed by four supplied parameters.
    # RhVu1Mac_SetFogOnOff rereads the coefficients independently of packets.
    (0x325de0, "D_00325DE0", 32, _lanes(0x325de0, range(4, 32, 4))),
)
