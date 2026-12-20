#!/usr/bin/env python3
"""Select pinned recovered resident functions without editing the matching tree."""
import argparse
import hashlib
import json
from pathlib import Path
import re

PIN = "c20968253eb58f46d85cb59c9ce6047bf54dfeba"
HASHES = {
    "src/core/main.c": "25cac1aa5a83a7bf3f0e4be297927a8fc56a104d7ab21a26df0d14dcfb2d1076",
    "src/game/szgame.c": "ce123e6e62f88f2d96836f073dffa04e37e3cac1809fa6bae3b8111f1a7cf9f1",
    "src/game/szfade.c": "4044d1f6abceb0bc858015db0a920069e71b714fe713d003145ef5571a2f37fc",
    "include/structs.h": "d55a5e3f76cc703fe2a13de2c14e7ebe0186bcfef9f91bac9f9f6edb3c094273",
}


def write_if_changed(path, text):
    if not path.exists() or path.read_text() != text:
        path.write_text(text)


def function(text, name):
    match = re.search(r"^(?:static inline )?(?:void|s32|s64|u8) " + name + r"\([^;]*?\)\s*\{", text, re.M)
    if not match:
        raise ValueError("missing function " + name)
    start = text.index("{", match.start())
    depth = 1
    end = start + 1
    while depth:
        depth += (text[end] == "{") - (text[end] == "}")
        end += 1
    return text[match.start():end]


def typedef(text, name):
    end = text.index("} " + name + ";") + len("} " + name + ";")
    return text[text.rfind("typedef struct", 0, end):end]


def generate(repo, out):
    sources = {}
    for path, digest in HASHES.items():
        raw = (repo / path).read_bytes()
        if hashlib.sha256(raw).hexdigest() != digest:
            raise ValueError("pinned source changed: " + path)
        sources[path] = raw.decode()
    game = sources["src/game/szgame.c"]
    fade = sources["src/game/szfade.c"]
    # These complete declarations retain the recovered offset layout.
    types = []
    for begin, end in [
        ("typedef struct Block_001AC560 {", "} Block_001AC560;"),
        ("typedef struct State_001AC610 {", "} State_001AC610;"),
        ("struct DotrMovieOperationsStatePrefix_1ac700 {", "\n};"),
    ]:
        a = game.index(begin)
        b = game.index(end, a) + len(end)
        types.append(game[a:b])
    for name in ["Flags2C_001A6C80", "Flags2D_001A6C80", "Flags2E_001A6C80",
                 "Flags_001A86D0", "State_001A87C0", "Tail_001A87C0",
                 "State_001A8870", "State_001A8920", "State_001AAF60", "Table_001A82E0", "State_001A8320"]:
        types.append(typedef(game, name))
    types.append(typedef(sources["include/structs.h"], "Entry_0031C050"))
    for name in ["Color_001FCC70", "Value_001FCC70", "Flags_001FCC70", "Flags_001FCDE0", "Flags_001FD130"]:
        types.append(typedef(fade, name))
    names = ["SzGame_GetFrameCount", "SzGame_AddFrameCount", "SzGame_SetFrameSpeed",
             "SzGame_GetFrameSpeed", "lSzGame_InitMemCheck", "lSzGame_ActMemCheck",
             "lSzGame_TermMemCheck", "lSzGame_InitTitle", "lSzGame_TermTitle",
             "SzGame_Push_inline", "lSzGame_ActTitle", "SzGame_Init", "SzGame_SetMode",
             "SzGame_GetMode", "SzGame_Goto", "SzGame_Push", "SzGame_Pop",
             "SzGame_SetStabilizer", "SzGame_GetStabilizer", "SzGame_GetMenuNum", "SzGame_SetMenuNum"]
    # Explicit address-width/view adaptations only; each match is pinned and counted.
    adaptations = {
        "SzGame_Init": [("gameState = 0;", "*(s32 *)&gameState = 0;")],
        "SzGame_Goto": [("(s32)state", "(uintptr_t)state")],
        "SzGame_Push": [("(u32)state", "(uintptr_t)state")],
        "SzFade_Disp": [("(s32)color", "(uintptr_t)color")],
    }
    def adapted(text, name):
        body = function(text, name)
        for before, after in adaptations.get(name, []):
            if body.count(before) != 1:
                raise ValueError("adaptation no longer unique: " + name)
            body = body.replace(before, after)
        return body
    bodies = [adapted(game, name) for name in names]
    fade_names = ["SzFade_Init", "SzFade_Entry", "SzFade_Destroy", "SzFade_DispAll",
                  "SzFade_Disp", "SzFade_SetKillFlag", "SzFade_SetPauseFlag",
                  "SzFade_GetRestCount", "calc_001FD220", "SzFade_IsDoing"]
    bodies += [adapted(fade, name) for name in fade_names]
    bodies.append(function(sources["src/core/main.c"], "Main_LoopProc"))
    banner = "/* Generated from kira-502/dotr-decomp " + PIN + "; upstream CC0-1.0. */\n"
    out.mkdir(parents=True, exist_ok=True)
    write_if_changed(out / "recovered_types.h", banner + "#pragma once\n" + "\n\n".join(types) + "\n")
    write_if_changed(out / "recovered.c", banner + '#include "resident.h"\n\n' + "\n\n".join(bodies) + "\n")
    write_if_changed(out / "provenance.json", json.dumps({
        "repository": "https://github.com/kira-502/dotr-decomp", "revision": PIN,
        "source_sha256": HASHES, "functions": names + fade_names + ["Main_LoopProc"],
        "function_body_adaptations": adaptations,
        "otherwise_function_bodies_modified": False,
        "abi_adaptations": ["DotrMovieAddress is uintptr_t for host tests; 32 bits on SH-4",
                            "resident header binds recovered data aliases to one state object"],
        "omitted": ["PS2 crt0", "full Main_Init", "full ModeAct/ModeInit/ModeTerm/ComInit (native admitted-mode subset)", "GS rendering", "IOP and memory-card implementations"],
    }, indent=2) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("repository", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    generate(args.repository, args.output)
