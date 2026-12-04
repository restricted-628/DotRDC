#!/usr/bin/env python3
"""Fixed-link the real campaign pair; emit the resident half of its import ABI."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys

if __package__:
    from .overlay_afs import build as build_afs
else:
    from overlay_afs import build as build_afs

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
PAIR = ("c400", "c401")
# Named SH C-ABI functions only; no libgcc/assembly register ABI assumptions.
COMMON = (
    "ExAssignAlpha", "ExAssignClamp", "ExAssignTexture", "ExGetAlphaVal",
    "ExGetMyOT", "ExSortPrim", "GRot_Matrix", "SzText_LoadRequest",
    "func_00195108", "func_0019A5C8",
)
FUNCS = {
    "c400": (*COMMON, "GCalc_Decrease", "RhGeom_UnitMatrix", "RhMath_SinI",
             "sceVu0AddVector", "sceVu0ApplyMatrix"),
    "c401": (*COMMON, "Ex3d_RotTransPersAutoCalcQ", "GCalc_Increase",
             "GCalc_Trans", "GVec2RotMat_Z", "RhGeom_MulMatrix", "RhMath_CosI",
             "RhView_GetWorldScreenMatrix", "SzView_SetPointLight",
             "func_001A6C48", "func_001A6C60", "sceVu0SubVector",
             "sceVu0TransMatrix"),
}
THUNKS = {
    "sceVu0ApplyMatrix": "dotr_stock_c400_apply_matrix",
    "Ex3d_RotTransPersAutoCalcQ": "dotr_stock_c401_project_quad",
}
DATA = {
    "c400": ("dotr_dco_c400_campaign_phase", "_dotr_campaign_work + 0x62"),
    "c401": ("dotr_dco_c401_projection_state", "_D_0030FF00"),
}


def member_gate(name, index, data=False):
    # Tail call forwarding: preserve all integer/FP arguments and PR. The
    # offset is in a literal instead of depending on the 4-bit mov.l offset.
    label = "_" + name
    tail = (["    mov.b @r0,r0"] if name == DATA["c400"][0] else []) + (
           ["    rts", "     nop"] if data else ["    jmp @r0", "     nop"])
    return "\n".join([
        f".section .text.{name},\"ax\"", ".balign 4", f".global {label}",
        f".type {label},@function", f"{label}:", "    mov.l 1f,r0",
        "    mov.l @r0,r0", "    mov.l 2f,r1", "    mov.l @(r0,r1),r0",
        *tail, f".size {label},.-{label}", ".balign 4",
        "1: .long _dotr_dco_pilot_services", f"2: .long {4*index}", "",
    ])


def compile_pair(build, sdk, out, cc, slot_base, slot_bytes, c400_ftrv_headers=None,
                 c401_ftrv_headers=None):
    run = lambda cmd: subprocess.check_call(list(map(str, cmd)), cwd=ROOT)
    ld = cc.with_name(cc.name.removesuffix("gcc") + "ld")
    tools = sdk / "utils/kos-overlay"
    report_bytes = (build / "report.json").read_bytes()
    report = json.loads(report_bytes)
    inventory = json.loads((build / "entries/inventory.json").read_bytes())
    if subprocess.check_output([cc, "--version"], text=True).splitlines()[0] != report["compiler"]:
        raise ValueError("pilot must use the same compiler as the resident build")
    if not report.get("stock_overlay_pilot"):
        raise ValueError("compile the matching --stock-overlay-pilot resident first")
    # The generated entry includes the current source by path. Keeping the
    # original wrapper and flags preserves the recovered entry and SH-4 ABI.
    units = {row["source"]: row for row in report["units"]}
    out.mkdir()
    manifest = out / "overlays.json"
    project = dict(version=1, slots=[dict(name="campaign_pair", profile="p1",
                   base=slot_base, bytes=slot_bytes)], members=[
                   dict(name=name, slot="campaign_pair", elf=f"{name}.elf") for name in PAIR])
    manifest.write_text(json.dumps(project, indent=2) + "\n")
    run([sys.executable, "-B", tools/"project.py", "layout", manifest, out/"layout"])
    tables = []
    inputs = {}
    ftrv_headers = {"c400": c400_ftrv_headers, "c401": c401_ftrv_headers}
    for headers in set(ftrv_headers.values()) - {None}:
        if not (headers / "sh4zam/shz_xmtrx.h").is_file():
            raise ValueError("supply the accepted SH4ZAM include root for overlay FTRV")
        for path in sorted(headers.rglob("*.h")):
            inputs[str(path)] = hashlib.sha256(path.read_bytes()).hexdigest()
    for name in PAIR:
        source = ROOT/f"src/mod/{name}.c"
        unit = units[f"src/mod/{name}.c"]
        wrapper = build/f"entries/{name}.c"
        if (name not in inventory["generated"] or unit["state"] != "object" or
                unit["entry"] != "dotr_play_" + name or
                hashlib.sha256(source.read_bytes()).hexdigest() != unit["source_sha256"]):
            raise ValueError(f"stale or missing generated entry: {name}")
        for path in (source, wrapper):
            inputs[str(path)] = hashlib.sha256(path.read_bytes()).hexdigest()
        flags = [*unit["flags"], "-DDOTR_DCO_PILOT_MEMBER", "-ffunction-sections",
                 "-fdata-sections", "-fno-unwind-tables", "-fno-asynchronous-unwind-tables"]
        body, entry, gate = (out/f"{name}.{part}.o" for part in ("body", "entry", "gate"))
        extra_math = []
        body_flags = flags
        headers = ftrv_headers[name]
        if headers is not None:
            body_flags = [*flags, f"-DDOTR_{name.upper()}_FTRV"]
            leaf = "c400_ftrv" if name == "c400" else "c401_ribbon_ftrv"
            helper = ROOT / f"dreamcast/math/{leaf}.c"
            for path in (helper, ROOT / f"include/dreamcast/{leaf}.h"):
                inputs[str(path)] = hashlib.sha256(path.read_bytes()).hexdigest()
            compiled = out / f"{name}.ftrv.o"
            run([cc, *flags, "-Os", "-ffp-contract=off", "-isystem", headers,
                 "-c", helper, "-o", compiled])
            extra_math.append(compiled)
        run([cc,*body_flags,"-c",wrapper,"-o",body])
        run([cc,*flags,f"-DDOTR_DCO_CARD={int(name[1:])}",f"-DDOTR_DCO_PLAY=dotr_play_{name}",
             "-Ddotr_effect_dco_entry=overlay_entry","-c",HERE/"stock_member.c","-o",entry])
        glue = out/f"{name}.S"
        glue.write_text("".join(member_gate(s,i) for i,s in enumerate(FUNCS[name])) +
                        member_gate(DATA[name][0],len(FUNCS[name]),data=True))
        run([cc,"-ml","-m4-single","-Wa,--isa=sh4","-c",glue,"-o",gate])
        run([ld,"-m","shlelf","--gc-sections","--fatal-warnings","-T",
             out/"layout"/f"member_{name}.ld","-T",HERE/"pilot_member.ld",
             body,entry,gate,*extra_math,"-o",out/f"{name}.elf"])
        tables.extend([f".section .rodata.pilot_{name},\"a\"", ".balign 4",
                       f".global _dotr_services_{name}", f"_dotr_services_{name}:",
                       *[f".long _{THUNKS.get(s,s)}" for s in FUNCS[name]],
                       f".long {DATA[name][1]}"])
    (out/"pilot_services.S").write_text("\n".join(tables) + "\n")
    run([sys.executable, "-B", tools/"project.py", "package", manifest, out/"package"])
    sys.path.insert(0, str(tools))
    from dco_pack import verify
    build_afs(out/"package/project.json", out/"afs", True, verify)
    for path in (Path(__file__).resolve(), HERE/"stock_member.c", HERE/"pilot_call.h",
                 HERE/"pilot_member.ld", out/"pilot_services.S", manifest, out/"layout/slots.ld",
                 out/"package/dco_project.c", out/"package/dco_project.h",
                 out/"package/project.json", out/"afs/dotr_overlay_afs.generated.c",
                 out/"afs/dotr_overlay_afs.generated.h", out/"afs/overlays-afs.json"):
        inputs[str(path)] = hashlib.sha256(path.read_bytes()).hexdigest()
    (out/"pilot-inputs.json").write_text(json.dumps(dict(
        resident_report=hashlib.sha256(report_bytes).hexdigest(), files=inputs
    ),indent=2) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("sdk", type=Path, help="selected SDK containing project.py")
    parser.add_argument("output", type=Path)
    parser.add_argument("--cc", type=Path, required=True)
    parser.add_argument("--slot-base", type=lambda s:int(s,0), required=True)
    parser.add_argument("--slot-bytes", type=lambda s:int(s,0), required=True)
    parser.add_argument("--c400-ftrv-headers", type=Path,
                        help="opt in to C400's local FTRV kernel with the accepted SH4ZAM include root")
    parser.add_argument("--c401-ftrv-headers", type=Path,
                        help="select C401's ribbon batching with the accepted SH4ZAM include root")
    a = parser.parse_args()
    compile_pair(a.build.resolve(), a.sdk.resolve(), a.output.resolve(),
                 a.cc.resolve(), a.slot_base, a.slot_bytes,
                 a.c400_ftrv_headers.resolve() if a.c400_ftrv_headers else None,
                 a.c401_ftrv_headers.resolve() if a.c401_ftrv_headers else None)
