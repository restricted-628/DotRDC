"""Emit storage for shared game state and its verified field aliases."""
from pathlib import Path
import re
import sys
from effect_entries import ROOT


def emit(out):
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
    if symbols["vecX"] - symbols["abTmpBuf"] != 2048:
        raise ValueError("unexpected temporary buffer layout")
    lines = []
    for owner, size in (("abTmpBuf",2048), ("gameState",0x231), ("soundState",12)):
        lines.append(f'.section .bss.dotr_screen.{owner},"aw",@nobits')
        addr = symbols[owner]
        lines.extend((".balign 16", f".global _{owner}", f"_{owner}:", f".space {size}"))
        names = {name: value for name,value in symbols.items() if addr <= value < addr+size}
        for value in (0x32f784,0x32f788,0x32f78c):
            if addr <= value < addr + size:
                names[f"D_{value:08X}"] = value
        if owner == "gameState":
            names.update({n:v for n,v in aliases.items() if addr <= v < addr+size})
            for value in game_views | {addr,addr+4}:
                if addr <= value < addr+size:
                    names[f"D_{value:08X}"] = value
        if owner == "soundState":
            if symbols["soundOutRelated"] != addr+8:
                raise ValueError("unexpected sound flags layout")
            names.update(soundState_2=addr,D_0034F6E8_2=addr+8)
        for name, value in sorted(names.items()):
            if name != owner:
                lines.extend((f".global _{name}",f".set _{name},_{owner}+{value-addr}"))
    out.write_text("\n".join(lines)+"\n")


if __name__ == "__main__":
    emit(Path(sys.argv[1]))
