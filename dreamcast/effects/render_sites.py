"""Inventory direct render relocations by retained overlay function (not game coverage)."""
import argparse
from collections import Counter
import csv
import hashlib
import json
from pathlib import Path
import re
import subprocess


# These resident projectors also submit through ExSortPrim on success.
SUBMIT = {"_ExSortPrim", "_ExSortPrim_Pipe",
          "_PAINT_PIRM_G4", "_PAINT_PIRM_GT4", "_PAINT_PIRM_LG2"}
MATERIAL = {"_ExAssignAlpha", "_ExAssignClamp", "_ExAssignTexture", "_ExGetAlphaVal", "_ExFlushTexture"}
ORDER = {"_ExGetMyOT", "_ExSetAnchor", "_ExSortAnchor"}
FEEDBACK = {"_ExAssignFrameBuffer", "_ExFrameBuffer2Texture", "_ExFrameBuffer2Texture_Pipe", "_ExSortDispBlur", "_RhBase_GetUserGsAddress"}
SAMPLER = {"_LkInitTex2", "_LkInitTexBtl", "_SzText_LoadRequest", "_RhText_SetTextureFlush"}
PACKET = {"_ShFx_SetTexFT4", "_ShFx_SetTexGT4", "_ShFx_SetUV", "_LkAssignUV", "_LkAssignUV2",
          "_LkAssignUVST", "_LkAssignUVST3", "_LkAssignFrameST", "_OBJ_GsRGB_RGB_IN",
          "_OBJ_GsRGB_RGB_IN2", "_OBJ_GsRGB_RGB_IN_DATA", "_ExZBufferMode", "_RhBase_MaskFBuffer"}
AUTO = {"_Ex3d_RotTransPersAuto", "_Ex3d_RotTransPersAutoCalcQ"}
SHOT = {"_SzEffect_ModelShotTexture2", "_SzEffect_ModelShotTextureWithFunc",
        "_SzEffect_ModelShotTextureWithFunc2"}
LEGACY = SUBMIT | MATERIAL | ORDER | FEEDBACK | SAMPLER | PACKET | AUTO | SHOT | {"_dotr_effect_scratchpad"}
TRACK = LEGACY | {"_dotr_overlay_projection_work", "_dotr_battle_jitter_emit", "_dotr_battle_particle_record",
                  "_dotr_ripple_grid", "_dotr_ripple_sprite", "_dotr_battle_emitter", "_dotr_battle_sprite_record",
                  "_dotr_battle_orbit_quad", "_dotr_battle_orbit_cloud",
                  "_dotr_arc_spiral", "_dotr_arc_column", "_dotr_arc_bolt", "_dotr_arc_spark",
                  "_dotr_arc_ring", "_dotr_arc_needle", "_dotr_arc_fade", "_dotr_arc_pool",
                  "_dotr_arc_smoke", "_dotr_arc_blade", "_dotr_arc_core", "_dotr_arc_ribbon",
                  "_dotr_fountain_lines", "_dotr_fountain_sparks", "_dotr_fountain_spot",
                  "_dotr_fountain_drift", "_dotr_fountain_history", "_dotr_fountain_beam",
                  "_dotr_fountain_band", "_dotr_fountain_flash", "_dotr_fountain_trail",
                  "_dotr_battle_burst", "_dotr_b_mesh_prepare_corners",
                  "_dotr_b_mesh_cover", "_dotr_b_mesh_fade",
                  "_dotr_b_mesh_gradient", "_dotr_b_mesh_feedback", "_dotr_b_previous_frame",
                  "_dotr_b_mesh_halo", "_dotr_b_mesh_ray", "_dotr_b_mesh_billboard",
                  "_dotr_b_mesh_square", "_dotr_b_mesh_trail", "_dotr_b_mesh_beam",
                  "_dotr_b_mesh_sword", "_dotr_b_mesh_outline", "_dotr_b_mesh_laser",
                  "_dotr_b_mesh_ribbon", "_dotr_b_mesh_cross", "_dotr_b_mesh_bolt", "_dotr_b_mesh_star",
                  "_dotr_b_mesh_submit", "_dotr_c_scene_submit", "_dotr_c_scene_beam_row",
                  "_dotr_c_scene_outline",
                  "_dotr_b_mesh_spot", "_dotr_b_mesh_annulus", "_dotr_c_scene_spot", "_dotr_c_scene_annulus",
                  "_dotr_b_mesh_draw", "_dotr_c_scene_draw", "_dotr_b_mesh_draw_corners",
                  "_dotr_effect_step_cell", "_dotr_effect_step_particle"}

def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def sections(listing):
    current = None
    for line in listing.splitlines():
        header = re.fullmatch(r"RELOCATION RECORDS FOR \[(.+?)\]:", line)
        if header:
            current = header[1]
        else:
            reloc = re.fullmatch(r"\s*[0-9a-fA-F]+\s+R_SH_\w+\s+(\w+)(?:[+-]0x[0-9a-fA-F]+)?\s*", line)
            if current and reloc and reloc[1] in TRACK:
                yield current, reloc[1]

def shape_index(source):
    # Only map an actual definition in the documented shape's own block.
    result = {}
    chunks = re.split(r"(?m)^/\* shape ([bcm]\d{3}:[0-9a-fA-F]+)\b", source)
    for shape, body in zip(chunks[1::2], chunks[2::2]):
        matches = re.search(r"(?m)^(?:static\s+)?(?:s32|int|void|f32|u32)\s+(\w+)\s*\([^;{}]*?\)\s*\{", body.split("*/",1)[-1])
        if matches:
            fn = matches[1]
            if fn in result and result[fn] != shape:
                raise ValueError("ambiguous function: " + fn)
            result[fn] = shape
    return result

def inventory(root, audit, objects, objdump):
    rows = json.loads(audit.read_bytes())
    with (root/"config/modules.tsv").open() as f:
        names = {r["name"] for r in csv.DictReader(f,delimiter="\t")}
    if len(rows) != len(names) or {r["member"] for r in rows} != names:
        raise ValueError("audit does not match module inventory")
    entries = {}
    for start in range(0,len(rows),64):
        batch = rows[start:start+64]
        paths = [objects/(r["member"]+".o") for r in batch]
        for r,obj in zip(batch,paths):
            if digest(obj) != r["object_sha256"]: raise ValueError("wrong object: "+str(obj))
        listing = subprocess.check_output([objdump,"-r",*map(str,paths)],text=True)
        split = re.split(r"(?m)^(.+?):\s+file format elf32-shl\s*$",listing)
        if split[1::2] != list(map(str,paths)): raise ValueError("unexpected SH object listing")
        for r,body in zip(batch,split[2::2]):
            name = r["member"]
            file = root/"src/mod"/(name+".c")
            if digest(file) != r["source_sha256"]: raise ValueError("wrong source: "+name)
            by_fn = {}
            shapes = shape_index(file.read_text())
            for sec,symbol in sections(body):
                fn = sec.removeprefix(".text.")
                rec = by_fn.setdefault(sec, {"shape":shapes.get(fn), "relocations":Counter()})
                rec["relocations"][symbol] += 1
            entries[name] = by_fn
    return entries


def batches(entries):
    """Group whole members by retained direct draw sites, never by a single shared helper."""
    groups = {}
    for name, sites in entries.items():
        signature = []
        for section, site in sites.items():
            symbols = sorted(LEGACY.intersection(site["relocations"]))
            if symbols:
                # Unknown shapes are unique. An import match alone cannot establish
                # that two animation controllers use the same material or layout.
                shape = site["shape"] or name + ":" + section
                signature.append((shape, tuple(symbols)))
        # Keep supporting sites in the per-member inventory. Unique controller
        # names would fragment identical draw sets; retain indirect-only sets.
        direct = [pair for pair in signature if SUBMIT.intersection(pair[1])]
        if direct:
            signature = direct
        if signature:
            groups.setdefault(tuple(sorted(signature)), []).append(name)
    return [{"members": sorted(members), "draw_signature": key}
            for key, members in sorted(groups.items(), key=lambda pair: (-len(pair[1]), pair[0]))]

def families(entries):
    """Plan disjoint whole-member batches, not evidence of conversion.

    Seed from a real controller. Include only controllers whose entire
    submission signature fits that seed; do not infer layout from imports.
    Surface supporting dependencies even if they occur outside a draw site.
    """
    groups = batches(entries)
    # Preserve multiplicity when distinct retained functions share a shape.
    keys = [Counter(g["draw_signature"]) for g in groups]
    coverage = [{j for j, other in enumerate(keys) if other <= key} for key in keys]
    remaining = set(range(len(groups)))
    plans = []
    while remaining:
        def rank(i):
            total = sum(len(groups[j]["members"]) for j in coverage[i] & remaining)
            return -total, len(groups[i]["draw_signature"]), i
        seed = min(remaining, key=rank)
        taken = coverage[seed] & remaining
        remaining -= taken
        members = sorted(m for j in taken for m in groups[j]["members"])
        requirements = {}
        for m in members:
            imports = {s for site in entries[m].values() for s in site["relocations"]}
            requirements[m] = sorted(imports & (FEEDBACK | SHOT | SAMPLER))
        plans.append({"members": members, "seed": groups[seed]["members"][0],
                      "draw_signature": groups[seed]["draw_signature"],
                      "media_and_capture": requirements})
    return plans

def check_progress(entries, states):
    """Cross-check the selected build; never promote a member based on imports alone."""
    if entries.keys() != states.keys():
        raise ValueError("source and render inventories differ")
    legacy = {name for group in batches(entries) for name in group["members"]}
    expected = {name for name, state in states.items() if state == "open"}
    if legacy != expected:
        raise ValueError(f"unexpected legacy sites: {sorted(legacy-expected)}; "
                         f"review members without direct legacy sites: {sorted(expected-legacy)}")


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    for arg in ("audit","objects","output"): parser.add_argument(arg,type=Path)
    parser.add_argument("--objdump",default="sh-elf-objdump")
    parser.add_argument("--check-progress", action="store_true",
                        help="require the selected objects to agree with reviewed source progress")
    parser.add_argument("--batches", type=Path, help="group remaining direct legacy sites for whole-member review")
    parser.add_argument("--families", type=Path, help="also group subsets under a complete controller signature")
    args=parser.parse_args()
    result=inventory(Path(__file__).resolve().parents[2],args.audit,args.objects,args.objdump)
    if args.check_progress:
        if __package__:
            from .render_source_progress import inventory as source_inventory
        else:
            from render_source_progress import inventory as source_inventory
        check_progress(result, source_inventory())
    args.output.write_text(json.dumps(result,indent=2,sort_keys=True)+"\n")
    if args.families:
        args.families.write_text(json.dumps(families(result), indent=2)+"\n")
    if args.batches:
        groups = batches(result)
        args.batches.write_text(json.dumps(groups, indent=2)+"\n")
        print(sum(len(g["members"]) for g in groups), "members with legacy sites in", len(groups), "groups")
