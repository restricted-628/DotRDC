"""Bind logical screen data from the user's NTSC-U ELF; never copy an EE pointer."""
from pathlib import Path
import re
import sys
from effect_entries import ROOT, image_reader


def emit(elf, out):
    span = image_reader(elf.read_bytes())
    symbols = dict((name, int(addr, 16)) for name, addr in re.findall(
        r"^(\w+) = 0x([0-9a-fA-F]+);", (ROOT/"config/symbol_addrs.txt").read_text(), re.M))
    aliases = {name:int(addr,16) for name,addr in re.findall(
        r"^(\w+) = 0x([0-9a-fA-F]+);", (ROOT/"config/linker_syms.txt").read_text(), re.M)}
    game = symbols["gameState"]
    if symbols["bIndex"] != game+0x230 or symbols["duelState"] <= game+0x230:
        raise ValueError("unexpected title selector boundary")
    # Only numeric views of the same verified owner, not unrelated module imports.
    game_views = {int(a,16) for a in re.findall(r"\bD_(00[0-9A-F]{6})\b",
                                               (ROOT/"src/game/szgame.c").read_text())}
    # Map only the named screen objects and their known interior views.
    start = symbols["screenModes"]
    size = symbols["gRhMath_adwSinTable"] - start
    if size != 8 * 40 or symbols["abTmpBuf"] - symbols["screenState"] != 0x2a0:
        raise ValueError("unexpected screen owner layout")
    rows = span(start, size)
    lines = [".section .rodata.dotr_modes,\"a\"", ".balign 16", ".global _screenModes", "_screenModes:"]
    for i in range(0, len(rows), 40):
        lines.append(".byte " + ",".join(map(str, rows[i:i+40])))
    for offset in range(4, 40, 4):
        name = f"_D_{start+offset:08X}"
        lines.extend((f".global {name}", f".set {name},_screenModes+{offset}"))
    lines.append('.section .bss.dotr_screen,"aw",@nobits')
    screen_source = (ROOT/"src/render/rhbase.c").read_text()
    screen_views = {int(a,16) for a in re.findall(r"\bD_(00[0-9A-F]{6})\b",screen_source)}
    if symbols["saveProfiles"]-symbols["zSortList"]!=16 or symbols["vecX"]-symbols["abTmpBuf"]!=2048:
        raise ValueError("unexpected sort owner layout")
    screen_views.update((0x32f784,0x32f788,0x32f78c))
    if symbols["debugState"]-symbols["padStates"]!=0x2c0 or symbols["controllerTwoBuffer"]-symbols["padStates"]!=0x100:
        raise ValueError("unexpected pad state layout")
    screen_views.update((0x325c75,0x325c19))
    for owner, size in (("renderFrameState",0x30),("screenState",0x2a0),
                        ("zSortList",16),("abTmpBuf",2048),("frameSkipCounter",4),
                        ("gameState",0x231),("padStates",0x2c0),("soundState",12)):
        addr = symbols[owner]
        lines.extend((".balign 16", f".global _{owner}", f"_{owner}:", f".space {size}"))
        names = {name: value for name,value in symbols.items() if addr <= value < addr+size}
        for value in screen_views:
            if addr <= value < addr + size:
                names[f"D_{value:08X}"] = value
        if owner == "gameState":
            names.update({n:v for n,v in aliases.items() if addr <= v < addr+size})
            for value in game_views | {addr,addr+4}:
                if addr <= value < addr+size:
                    names[f"D_{value:08X}"] = value
        if owner == "renderFrameState":
            names["dotr_frame_work"] = addr
        if owner == "soundState":
            if symbols["soundOutRelated"] != addr+8:
                raise ValueError("unexpected sound flags layout")
            names.update(soundState_2=addr,D_0034F6E8_2=addr+8)
        for name, value in sorted(names.items()):
            if name != owner:
                lines.extend((f".global _{name}",f".set _{name},_{owner}+{value-addr}"))
    out.write_text("\n".join(lines)+"\n")


if __name__ == "__main__":
    emit(Path(sys.argv[1]), Path(sys.argv[2]))
