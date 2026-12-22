"""Check overlay-to-resident call targets in the owner's extracted NTSC-U MWOs."""
import argparse
import csv
import hashlib
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[2]
FUNCTION = re.compile(r"^(?:static )?\w+ \**func_([0-9A-F]{8})_\w+\([^;]*?\)\s*\{.*?^\}", re.M | re.S)


def audit(directory):
    with (ROOT / "config/modules.tsv").open() as f:
        registry = {row["name"]: row for row in csv.DictReader(f, delimiter="\t")}
    with (ROOT / "config/module_names.tsv").open() as f:
        bounds = {}
        for row in csv.DictReader(f, delimiter="\t"):
            bounds.setdefault(row["module"], set()).add(int(row["address"], 16))
    keys = {
        "draw-list": "ExGetMyOT();",
        "halfword": "DOTR_PS2_IMPORT(extern s16 func_001A22C0",
        "depth24": "DOTR_PS2_IMPORT(extern u64 func_00205D10",
        "direction": "DOTR_PS2_IMPORT(extern void func_00103C40",
        "blend": "DOTR_PS2_IMPORT(extern void func_002086D0(void *, s32);)",
        "clamp": "DOTR_PS2_IMPORT(extern void func_00208CB0(void *, s32);)",
        "ring-angle": "DOTR_PS2_IMPORT(extern f32 func_00108030(s32, s16, s32);)",
        "quad-color": "DOTR_OVERLAY_QUAD_COLOR(",
        "flat-quad": "func_00108F90(",
        "textured-quad": "func_00108FF0(",
        "packet-cursor": "func_00207650(",
        "line-depth": "func_00109050(",
        "card-setup": "func_001DA7A0(",
        "card-draw": "func_001DBCF0(",
        "matrix-dst": "func_0020BC00((s32)m",
        "matrix-reverse": "func_0020BCF0(m, cam + 0x30)",
        "model-animation": "func_001F72C0(",
    }
    totals = {k: [0, 0] for k in keys}
    for p in sorted((ROOT / "src/mod").glob("*.c")):
        src = p.read_text()
        if not any(key in src for key in keys.values()):
            continue
        module = p.stem
        row = registry[module]
        data = (directory / (module + ".mwo")).read_bytes()
        if hashlib.sha1(data).hexdigest() != row["sha1"]:
            raise ValueError(f"{module}: not the registered module")
        base = int(row["entry"], 0)
        edges = bounds.get(module, set()) | {base + 0x80 + int(row["text"], 0)}
        functions = list(FUNCTION.finditer(src))
        edges.update(int(m[1], 16) for m in functions)
        edges.update(int(a, 16) for a in re.findall(r"^INCLUDE_ASM\([^\n]*?, func_([0-9A-F]{8})_", src, re.M))
        for m in functions:
            start = int(m[1], 16)
            body = m[0]
            checks = []
            for kind, target in (("flat-quad",0x108f90), ("textured-quad",0x108ff0),
                                 ("packet-cursor",0x207650), ("line-depth",0x109050),
                                 ("card-setup",0x1da7a0), ("card-draw",0x1dbcf0),
                                 ("model-animation",0x1f72c0)):
                token = keys[kind]
                n = sum(line.count(token) for line in body.splitlines()
                        if "extern " not in line and not line.lstrip().startswith(("/*","*","//")))
                if n:
                    checks.append((kind,target,n))
            if "ExGetMyOT();" in body:
                checks.append(("draw-list", 0x207500, body.count("ExGetMyOT();")))
            if keys["matrix-dst"] in body:
                # The source preserves the explicit EE cast in the alternate
                # branch; each native/EE pair corresponds to one retail JAL.
                calls = [l for l in body.splitlines() if "func_0020BC00(" in l and "extern " not in l]
                checks.append(("matrix-dst", 0x20bc00, len(calls)-body.count(keys["matrix-dst"])))
            if keys["matrix-reverse"] in body:
                checks.append(("matrix-reverse", 0x20bcf0, body.count(keys["matrix-reverse"])))
            if "DOTR_PS2_IMPORT(extern s16 func_001A22C0" in body:
                checks.append(("halfword", 0x1a22c0, body.count("(s16)func_001A22C0(")))
            if "DOTR_PS2_IMPORT(extern u64 func_00205D10" in body:
                checks.append(("depth24", 0x205d10, body.count("= func_00205D10(")))
            for kind, target, use in [
                ("direction", 0x103c40, "func_00103C40(o->rot, m)"),
                ("blend", 0x2086d0, "func_002086D0(&pkt, 0x48)"),
                ("clamp", 0x208cb0, "func_00208CB0(&pkt, 0)"),
                ("ring-angle", 0x108030, "func_00108030((s32)(self + 0xD8), (s16)k,"),
            ]:
                if keys[kind] in body:
                    checks.append((kind, target, body.count(use)))
            if keys["quad-color"] in body:
                aliases = re.findall(r"DOTR_OVERLAY_QUAD_COLOR\((\w+), (\w+),", body)
                choices = set(aliases)
                if len(choices) != 1:
                    raise ValueError(f"{module}:{start:08X}: ambiguous private color target")
                alias, native = choices.pop()
                address = (native[5:13] if alias == native
                           else alias.removeprefix(module + "_"))
                if not re.fullmatch("[0-9A-F]{8}", address) or native != f"func_{address}_{module}":
                    raise ValueError(f"{module}:{start:08X}: cross-module or mismatched binding")
                target = int(address, 16)
                offset = target - base
                # 38 instructions: four 24-byte vertices, BGRA -> RGBA, Q=1.
                digest = hashlib.sha256(data[offset:offset+152]).hexdigest()
                if digest != "51afe8f9aa0c9473323aea519683c376df6dadf6cc6fdeeec47e2ecb9e215014":
                    raise ValueError(f"{module}:{address}: not the reviewed quad writer")
                checks.append(("quad-color", target, len(aliases) + body.count(native + "(")))
            for kind, target, expected in checks:
                stop = min(x for x in edges if x > start)
                code = data[start-base:stop-base]
                jump = (3 << 26) | (target >> 2)
                words = [w for w, in struct.iter_unpack("<I", code)]
                sites = [i for i,w in enumerate(words) if w == jump]
                actual = len(sites)
                if kind == "depth24":
                    # After the JAL delay slot, DSLL32 and DSRL32 by 8
                    # isolate exactly bits 0..23 of v0 in every packet writer.
                    if any(words[i+2:i+4] != [0x0002123c, 0x0002123e] for i in sites):
                        raise ValueError(f"{module}:{start:08X}: unexpected depth conversion")
                if kind == "ring-angle":
                    # First lookup of each angle: DSLL32 a1,src,16; JAL;
                    # DSRA32 a1,a1,16 in its delay slot. Each sin/cos pair
                    # uses the same signed halfword for an endpoint.
                    if len(sites) != 4 or any(
                        (words[i-1] & 0xffe0ffff) != 0x2c3c or words[i+1] != 0x00052c3f
                        for i in sites[::2]
                    ):
                        raise ValueError(f"{module}:{start:08X}: unexpected ring angle conversion")
                if expected == 0 or expected != actual:
                    raise ValueError(f"{module}:{start:08X} {kind}: {expected} source vs {actual} original calls")
                totals[kind][0] += 1
                totals[kind][1] += actual
    return totals


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("modules", type=Path, help="directory with local .mwo files")
    result = audit(ap.parse_args().modules)
    print(result)
    if result != {"draw-list": [77, 77], "halfword": [73, 196], "depth24": [20, 20],
                  "direction": [11, 11], "blend": [9, 9], "clamp": [8, 8], "ring-angle": [27, 108],
                  "quad-color": [144, 144], "flat-quad": [67, 68],
                  "textured-quad": [8, 9], "packet-cursor": [35, 61], "line-depth": [2, 2],
                  "card-setup": [27, 54], "card-draw": [22, 31],
                  "matrix-dst": [23, 23], "matrix-reverse": [6, 6], "model-animation": [6, 12]}:
        raise SystemExit("coverage differs from the reviewed source inventory")
