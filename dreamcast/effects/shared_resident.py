"""Two-pass link for the full DotRDC shared execution window."""
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import re
import subprocess
import sys

from .shared_window_layout import WINDOW, emit, resident_config, validate
from . import overlay_sdk, practice_profile
from . import render_sites


OPENING_DRAW_IMPORTS = {
    "c400": {"_dotr_campaign_c400_append_quad"},
    "c401": {"_dotr_campaign_c401_flash", "_dotr_campaign_c401_ribbon", "_dotr_c401_project_ribbon"},
}
C400_FTRV = "_dotr_c400_transform_quad"
C400_DIRECT_XY = "_dotr_c400_pack_xy"
# A shared helper can pull the packet writer into the resident without
# exposing it in any fixed member's direct imports (the old B117 path).
RETIRED_PACKET_ABI = render_sites.SUBMIT | render_sites.AUTO | {
    "_RhBase_GetVifPacketArea", "_RhBase_SetVifPacketArea",
    "_dotr_overlay_projection_work", "_dotr_effect_scratchpad",
    "_dotr_b_mesh_emit", "_dotr_c_scene_emit",
    "_dotr_mesh_project", "_dotr_b_mesh_corners", "_dotr_b_mesh_point", "_dotr_b_mesh_points",
}
LEGACY_DRAW_IMPORTS = render_sites.SUBMIT | {
    "_ExAssignTexture", "_ExAssignAlpha",
    "_ExAssignClamp", "_ExGetAlphaVal", "_ExGetMyOT", "_ExSetAnchor",
    "_ExSortAnchor", "_ExSortDispBlur", "_ExAssignFrameBuffer", "_ExFlushTexture",
    "_ExFrameBuffer2Texture", "_ExFrameBuffer2Texture_Pipe", "_RhBase_GetUserGsAddress",
}


def check_native_symbols(names, *, resident=False):
    """Check actual SH-ELF spellings after all generated aliases expand."""
    stale = sorted(n for n in names if
                   n in RETIRED_PACKET_ABI or
                   re.match(r"^_(?:i?_?sce|SCE)[A-Z_]", n) or
                   n == "__f_ulltof" or
                   re.fullmatch(r"_func_001A[0-6][0-9A-F]{3}", n) or
                   (not resident and n in {"_dotr_sinf", "_dotr_cosf"}))
    if stale:
        raise ValueError("non-native bindings; rebuild resident and members: " + ", ".join(stale))


def render_contracts(rows):
    """Direct imports of fixed members, not runtime coverage or a transitive call graph."""
    families = {
        "submit": render_sites.SUBMIT,
        "framebuffer": {"_ExAssignFrameBuffer", "_ExFrameBuffer2Texture",
                        "_ExFrameBuffer2Texture_Pipe", "_RhBase_GetUserGsAddress"},
        "ordering": {"_ExSortAnchor", "_ExSortDispBlur", "_ExGetMyOT", "_ExSetAnchor"},
        "material": {"_ExAssignAlpha", "_ExAssignClamp", "_ExAssignTexture",
                     "_ExFlushTexture", "_ExGetAlphaVal"},
        "scratch_abi": {"_dotr_effect_scratchpad"},
        "native_projection_work": {"_dotr_overlay_projection_work"},
        "native_map_effects": {"_dotr_map_" + m + "_" + leaf
                               for m, leaf in practice_profile.MAP_EFFECTS.items()},
        "native_b_mesh": {"_dotr_b_mesh_group_begin", "_dotr_b_mesh_group_end", "_dotr_b_mesh_group_back",
                          "_dotr_b_mesh_group_at", "_dotr_b_mesh_shot", "_dotr_b_mesh_post", "_dotr_b_mesh_depth",
                          "_dotr_b_mesh_samples", "_dotr_b_mesh_visible", "_dotr_b_mesh_strip", "_dotr_b_mesh_anchor",
                          "_dotr_b_mesh_cover", "_dotr_b_mesh_fade",
                          "_dotr_b_mesh_gradient", "_dotr_b_mesh_feedback", "_dotr_b_previous_frame",
                          "_dotr_b_mesh_halo", "_dotr_b_mesh_ray", "_dotr_b_mesh_billboard", "_dotr_b_mesh_center",
                          "_dotr_b_mesh_submit", "_dotr_b_mesh_prepare_corners",
                          "_dotr_b_mesh_spot", "_dotr_b_mesh_annulus",
                          "_dotr_b_mesh_square", "_dotr_b_mesh_trail", "_dotr_b_mesh_beam",
                          "_dotr_b_mesh_endpoint",
                          "_dotr_b_mesh_sword", "_dotr_b_mesh_outline", "_dotr_b_mesh_laser",
                          "_dotr_b_mesh_ribbon", "_dotr_b_mesh_cross", "_dotr_b_mesh_bolt", "_dotr_b_mesh_star",
                          "_dotr_b_mesh_facing", "_dotr_b_mesh_window",
                          "_dotr_b_mesh_frame", "_dotr_b_mesh_tile", "_dotr_b_mesh_wave"},
        "native_c_scene": {"_dotr_mesh_prepare", "_dotr_c_scene_submit", "_dotr_mesh_paint", "_dotr_mesh_rect",
                           "_dotr_c_scene_spot", "_dotr_c_scene_annulus", "_dotr_c_scene_outline",
                           "_dotr_b_mesh_draw", "_dotr_c_scene_draw", "_dotr_b_mesh_draw_corners",
                           "_dotr_mesh_half", "_dotr_mesh_cell", "_dotr_mesh_particle",
                           "_dotr_c_scene_bind", "_dotr_c_scene_pose", "_dotr_mesh_span_project", "_dotr_effect_project_xy",
                           "_dotr_c_scene_card", "_dotr_practice_c602_scatter", "_dotr_practice_c610_frame",
                           "_dotr_practice_c610_raster"},
        "native_weather": {"_dotr_practice_c020_drop", "_dotr_practice_c020_wave",
                           "_dotr_practice_c034_light", "_dotr_practice_c022_band",
                           "_dotr_practice_c026_ring", "_dotr_practice_c027_glow",
                           "_dotr_practice_c030_column", "_dotr_practice_c031_flash",
                           "_dotr_practice_c051_sheet", "_dotr_practice_c006_box",
                           "_dotr_practice_c006_mote", "_dotr_practice_c015_icon",
                           "_dotr_practice_c015_halo"},
        "native_model_flare": {"_dotr_battle_flare_draw"},
        "native_battle_pool": {"_dotr_battle_particle_record", "_dotr_battle_jitter_emit",
                               "_dotr_ripple_grid", "_dotr_ripple_sprite", "_dotr_battle_emitter",
                               "_dotr_battle_orbit_quad", "_dotr_battle_orbit_cloud",
                               "_dotr_arc_spiral", "_dotr_arc_column", "_dotr_arc_bolt", "_dotr_arc_spark",
                               "_dotr_arc_ring", "_dotr_arc_needle", "_dotr_arc_fade", "_dotr_arc_pool",
                               "_dotr_arc_smoke", "_dotr_arc_blade", "_dotr_arc_core", "_dotr_arc_ribbon",
                               "_dotr_fountain_lines", "_dotr_fountain_sparks", "_dotr_fountain_spot",
                               "_dotr_fountain_drift", "_dotr_fountain_history", "_dotr_fountain_beam",
                               "_dotr_fountain_band", "_dotr_fountain_flash", "_dotr_fountain_trail",
                               "_dotr_battle_burst",
                               "_dotr_battle_sprite_record"},
        "model_shot": render_sites.SHOT,
        "texture_registry": render_sites.SAMPLER,
        "packet_setup": render_sites.PACKET,
        "packet_projection": render_sites.AUTO,
        "native_vector_math": {"_dotr_vec4_add", "_dotr_mat4_apply",
                                  "_dotr_vec4_scale", "_dotr_vec4_sub", "_dotr_mat4_translate_copy"},
    }
    counts = dict.fromkeys(families, 0)
    members = {}
    for row in rows:
        names = {item["name"] for item in row["imports"]}
        used = {key: sorted(names & symbols) for key, symbols in families.items() if names & symbols}
        for key in used:
            counts[key] += 1
        members[row["member"]] = used
    return {"members": members, "member_counts": counts}


def validate_opening_imports(rows, *, compare_c400_direct_xy=False):
    c400_math = C400_DIRECT_XY if compare_c400_direct_xy else C400_FTRV
    for row in rows:
        required = OPENING_DRAW_IMPORTS.get(row["member"])
        if required is None:
            continue
        actual = {item["name"] for item in row["imports"]}
        if not required <= actual or actual & LEGACY_DRAW_IMPORTS:
            raise ValueError("campaign opening needs the native draw body for " + row["member"])
        if row["member"] == "c400" and actual & {C400_FTRV, C400_DIRECT_XY} != {c400_math}:
            raise ValueError("campaign C400 member must import exactly " + c400_math)


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def prepare(root, build, report, out, cc, shared, imports_file, bindings_file, sdk, env,
            *, compare_c400_direct_xy=False):
    shared = shared.resolve(strict=True)
    sdk = sdk.resolve(strict=True)
    run = lambda cmd: subprocess.check_output(cmd, cwd=root, text=True)
    if run(["git", "-C", sdk, "rev-parse", "HEAD"]).strip() != report["kos_head"]:
        raise ValueError("shared window loader must use the resident's SDK pin")
    sdk_overlay = overlay_sdk.checked_addon(sdk)

    package, afs = shared / "package", shared / "afs"
    project_file = package / "project.json"
    project = json.loads(project_file.read_bytes())
    base = validate(project)
    receipt = json.loads((afs / "overlays-afs.json").read_bytes())
    if (not receipt["complete"] or receipt["missing_members"] or
            digest(project_file) != receipt["project_sha256"]):
        raise ValueError("shared-window AFS did not come from the selected complete project")
    archives = {"BMODULE.AFS": 683, "CMODULE.AFS": 78, "MMODULE.AFS": 1}
    for archive in receipt["archives"]:
        name = Path(archive["path"]).name
        file = afs / "DATA" / name
        if (archive["path"] != "/cd/DATA/" + name or
                len(archive["members"]) != archives.pop(name, -1) or
                file.stat().st_size != archive["bytes"] or digest(file) != archive["sha256"]):
            raise ValueError("wrong exact overlay archive: " + name)
    if archives:
        raise ValueError("missing shared-window archive")

    import_rows = json.loads(imports_file.read_bytes())
    names = {row["member"] for row in import_rows}
    if len(import_rows) != 762 or names != {row["name"] for row in project["members"]}:
        raise ValueError("direct imports do not cover the exact 762-member project")
    opening = report["native_scene"].get("campaign_opening")
    audit_digest = digest(imports_file)
    if opening:
        validate_opening_imports(import_rows, compare_c400_direct_xy=compare_c400_direct_xy)
    if report["native_scene"].get("practice_effects"):
        if report["native_scene"]["practice_effects"] != practice_profile.NAME:
            raise ValueError("unknown Practice effect profile")
        practice_profile.validate_imports(import_rows)
    if report["native_scene"].get("campaign_map_models"):
        practice_profile.validate_map_imports(import_rows)
    roots = sorted({item["name"] for row in import_rows for item in row["imports"]})
    check_native_symbols(roots)
    if not roots or any(not re.fullmatch(r"_[A-Za-z0-9_]+", name) for name in roots):
        raise ValueError("unsupported native overlay import spelling")

    if bindings_file:
        binding = json.loads(bindings_file.read_bytes())
        if ((base, WINDOW) != (binding["window"], binding["window_bytes"]) or
                not project["resident_link_checked"] or
                project["resident_link"]["resident_sha256"] != binding["resident_sha256"] or
                set(roots) != set(binding["symbol_bindings"]) or
                binding["build_report_sha256"] != digest(build / "report.json") or
                (opening and binding["import_audit_sha256"] != audit_digest)):
            raise ValueError("fixed package set was not produced by a probe of this resident build")

    selected = [
        root / "dreamcast/effects/resident_effect_owner.c",
        root / "dreamcast/effects/shared_effect_window.c",
        root / "dreamcast/effects/stock_scheduler.c",
        sdk_overlay / "package.c",
        package / "dco_project.c",
        afs / "dotr_overlay_afs.generated.c",
    ]
    if "dotr_native_sha256.o" not in report["native_scene"]["objects"]:
        raise ValueError("shared window requires the selected native SHA provider")
    # Same object/section shapes in probe and production. Only the constant
    # table bytes can change when canonical member identities are regenerated.
    flags = ["-ml", "-m4-single", "-Wa,--isa=sh4", "-std=gnu17", "-O2",
             "-ffunction-sections", "-fdata-sections", "-D_arch_dreamcast",
             "-DDOTR_DCO_STOCK_PILOT", "-DDOTR_DCO_SHARED_WINDOW",
             f"-DDOTR_SHARED_WINDOW_BYTES={WINDOW}",
             *("-I" + str(p) for p in (root / "include", package, afs, sdk / "include",
                                      sdk / "addons/include", sdk / "kernel/arch/dreamcast/include",
                                      sdk_overlay, sdk / "addons/libkosdec/libAFS/include"))]
    objects = []
    for source in selected:
        obj = out / (source.stem + ".o")
        run([cc, *flags, "-c", source, "-o", obj])
        objects.append(obj)

    original = sdk / "utils/ldscripts/shlelf.xc"
    old = "-T" + str(original)
    if env.get("KOS_LD_SCRIPT") != old or env["KOS_LDFLAGS"].split().count(old) != 1:
        raise ValueError("wrong selected KOS linker script")
    marker = "  _end = .; PROVIDE (end = .);"
    script = original.read_text()
    if script.count(marker) != 1:
        raise ValueError("cannot install the shared reservation before the resident heap")
    reservation = emit(base)
    if not bindings_file:
        reservation = reservation.replace(f"0x{base:08x}", "ALIGN(4096)", 1)
    output = out / "shared-resident.ld"
    output.write_text(script.replace(marker, reservation + marker))
    env["KOS_LDFLAGS"] = env["KOS_LDFLAGS"].replace(old, "-T" + str(output))
    return dict(objects=objects, roots=roots, project=project, render_contracts=render_contracts(import_rows),
                project_sha256=digest(project_file), build_report_sha256=digest(build / "report.json"),
                import_audit_sha256=audit_digest,
                sources={str(f): digest(f) for f in selected})


def finish(plan, image, out, nm, sdk, bindings_file):
    sys.path.insert(0, str(sdk.resolve() / "utils/kos-overlay"))
    from project import resident_check

    if subprocess.check_output([nm, "-u", image], text=True).strip():
        raise ValueError("shared-window resident has undefined symbols")
    values = {}
    for line in subprocess.check_output([nm, "-g", "-P", "--defined-only", image],
                                        text=True).splitlines():
        name, kind, address, *_ = line.split()
        values.setdefault(name, []).append((kind, int(address, 16)))
    # The resident still owns full argument reduction for the camera and
    # out-of-range inputs. Fixed members must use the selected FX entries.
    check_native_symbols(values, resident=True)

    def defined(name):
        rows = values.get(name, [])
        if len(rows) != 1:
            raise ValueError("missing or non-unique resident symbol " + name)
        kind, addr = rows[0]
        return dict(kind=kind, address=addr)

    base = defined("_dotr_shared_exec_start")["address"]
    if (base & 0xfff or defined("_dotr_shared_exec_end")["address"] != base + WINDOW or
            defined("_dotr_shared_effect_call")["kind"] != "T"):
        raise ValueError("wrong shared execution boundary")
    config = resident_config(plan["project"], base)
    resident_check(config, image.read_bytes(), 0x8d000000, 0x20000, "_end")
    roots = {name: defined(name) for name in plan["roots"]}
    if any(row["kind"].upper() not in {"T", "B", "D", "R", "S", "G", "V", "W"} or
           not 0x8c010000 <= row["address"] < base for row in roots.values()):
        raise ValueError("an imported provider escapes the resident allocation")
    linked = dict(resident_sha256=digest(image), window=base, window_bytes=WINDOW,
                  symbol_bindings=roots, retained_roots=len(roots),
                  build_report_sha256=plan["build_report_sha256"],
                  import_audit_sha256=plan["import_audit_sha256"])
    (out / "bindings.json").write_text(json.dumps(linked, indent=2) + "\n")
    verified = False
    if bindings_file:
        binding = json.loads(bindings_file.read_bytes())
        if binding["window"] != base or binding["symbol_bindings"] != roots:
            raise ValueError("providers shifted on final link; reissue packages before staging")
        verified = True
    receipt = dict(**linked, project_sha256=plan["project_sha256"],
                   sources=plan["sources"], matched_packages=verified)
    (out / "shared-overlay-link.json").write_text(json.dumps(receipt, indent=2) + "\n")
    if verified:
        audit = dict(**plan["render_contracts"], resident_sha256=linked["resident_sha256"],
                     project_sha256=plan["project_sha256"], import_audit_sha256=plan["import_audit_sha256"])
        (out / "overlay-render-contracts.json").write_text(json.dumps(audit, indent=2, sort_keys=True) + "\n")
    print(f"{len(roots)} resolved import anchors and {WINDOW // 1024} KiB at 0x{base:08x}; "
          + ("same-link packages verified" if verified else "address probe only; do not boot"))
