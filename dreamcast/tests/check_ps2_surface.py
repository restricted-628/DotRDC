"""Audit the selected resident game objects and rooted SH-4 overlay members."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "dreamcast"))
from core_sources import PS2_LIBC_SOURCES, ps2_sources, verify_core_providers
from effects.render_sites import SUBMIT

# Reject the recovered compiler runtime even when an overlay supplies its
# own prototype. Shared scalar kernels are private to numeric.c on SH-4.
NUMERIC = {"dotr_depth_float", "dotr_s64_div", "dotr_sinf", "dotr_cosf",
           "dotr_tanf", "dotr_powf", "dotr_asinf", "dotr_atan2f", "dotr_fmodf",
           "dotr_sqrtf", "dotr_fabsf", "dotr_f2i_sat", "dotr_f2u_sat"}
DEFINITION = re.compile(r"^(?!static\b)[\w \t*]+?\b(\w+)\s*\([^;{}]*\)\s*\{", re.M)
# libgcc double helpers can bypass both SH-4 conversion instructions.
# Match C names after removing the target's leading underscore.
DOUBLE_HELPER = re.compile(
    r"__(?:(?:add|sub|mul|div|neg|cmp|unord|eq|ne|ge|gt|le|lt)df[23]"
    r"|fix(?:uns)?df(?:si|di)|float(?:un)?(?:si|di)df|extendsfdf2|truncdfsf2)")


LIBM = re.compile(r"(?:sin|cos|tan|asin|acos|atan2?|sqrt|pow|fmod|log2?|exp2?|fabs|floor|ceil|round|trunc|fmin|fmax)f?")


def check_math_import(obj, name, numeric):
    # Keep slow range reduction in one place, never in fixed members.
    if LIBM.fullmatch(name) and not (obj == numeric and name in {"sinf", "cosf", "tanf"}):
        raise SystemExit(f"direct libm import: {obj}: {name}")


def check_math_backend(objdump, numeric, vectors):
    # Standalone simulator fixtures select their own providers. Verify the
    # game's objects too: reference kernels export the same public names.
    for obj, required in ((numeric, {"fsca"}), (vectors, {"fsca", "fipr", "ftrv"})):
        listing = subprocess.check_output([objdump, "-d", obj], text=True)
        missing = required - set(re.findall(r"\t(fsca|fipr|ftrv)\s", listing))
        if missing:
            raise SystemExit(f"missing native math in {obj}: {sorted(missing)}")


def definitions(path):
    text = path.read_text(errors="replace")
    for leaf in re.findall(r'#include "([\w.]+\.inc)"', text):
        if (path.parent / leaf).is_file():
            text += "\n" + (path.parent / leaf).read_text()
    return set(DEFINITION.findall(text)) | set(re.findall(r"INCLUDE_ASM\([^,]+,\s*(\w+)\s*\)", text))


def packed_sections(objdump, objects):
    """Count rooted text sections, not relocation entries or dynamic draws."""
    sites = set()
    for offset in range(0, len(objects), 64):
        listing = subprocess.check_output(
            [objdump, "-r", *objects[offset:offset+64]], text=True)
        member = section = None
        for line in listing.splitlines():
            if header := re.fullmatch(r"(.+?):\s+file format elf32-shl\s*", line):
                member = Path(header[1]).stem
                section = None
            elif line.startswith("RELOCATION RECORDS FOR ["):
                section = line.partition("[")[2].partition("]")[0]
            elif section and section.startswith(".text") and re.search(
                    r"\b_dotr_(?:b_mesh|c_scene)_emit\b", line):
                sites.add((member, section))
    if {m for m, _ in sites} != {p.stem for p in objects}:
        raise SystemExit("packed imports and rooted text relocations disagree")
    return sites


def precision_sites(objdump, objects, group):
    """Static leads, not dynamic counts. FCNVDS alone can be GCC's u32 cast."""
    counts = {}
    for offset in range(0, len(objects), 32):
        listing = subprocess.check_output(
            [objdump, "-d", *objects[offset:offset+32]], text=True)
        obj = None
        for line in listing.splitlines():
            if "file format" in line:
                obj = Path(line.split(":")[0])
            elif "\tfcnv" in line:
                op = line.split("\t")[2].strip()
                if op in ("fcnvds", "fcnvsd"):
                    counts.setdefault(obj, Counter())[op] += 1
    for path, sites in counts.items():
        print(group, path.name, dict(sites))
    print(f"{group}: {len(counts)}/{len(objects)} objects with conversion sites; "
          f"{sum(bool(c['fcnvsd']) for c in counts.values())} with single-to-double")
    return len(counts)


def check_resident(args, report):
    # Objects also contain reference sections discarded by --gc-sections.
    # Check the final resident, not a grep of the map's discarded inputs.
    receipt = json.loads(args.elf.with_name("shared-overlay-link.json").read_bytes())
    for key, path in (("resident_sha256", args.elf),
                      ("build_report_sha256", args.build / "report.json"),
                      ("import_audit_sha256", args.members / "source-imports.json")):
        if hashlib.sha256(path.read_bytes()).hexdigest() != receipt[key]:
            raise SystemExit(f"unmatched resident input: {path}")
    if not receipt["matched_packages"]:
        raise SystemExit("resident is not paired with fixed overlays")
    retired = {"GSUserAddress", "VifPacketArea", "zSortList", "abTmpBuf",
               "RhBase_GetVifPacketArea", "RhBase_SetVifPacketArea", "dotr_voice_pitch"}
    if any("-DDOTR_NATIVE_PATHS" in u["flags"] for u in report["units"]):
        retired.add("dotr_disc_files")
    # Asset digests are for cook/package checks and diagnostic fixtures.
    # Do not confuse those with the checksum required by the VMU save format.
    retired.update({"dotr_model_sha256", "dotr_gallery_vram_crc32",
                    "ovl_sha256_update", "dotr_ram_sha256_update",
                    "isfinite", "isfinitef", "shz_isfinitef"})
    table = subprocess.check_output([args.nm, "-P", args.elf], text=True)
    names = {line.split()[0].removeprefix("_") for line in table.splitlines() if line.strip()}
    if "main" not in names or retired & names:
        raise SystemExit(f"missing main or retired resident symbols: {sorted(retired & names)}")
    print(f"matched resident: {len(retired)} retired symbols absent")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("members", type=Path, help="rooted objects beside source-imports.json")
    parser.add_argument("--nm", default="sh-elf-nm")
    parser.add_argument("--elf", type=Path, help="check the matched final resident for retired storage and adapters")
    parser.add_argument("--precision", action="store_true",
                        help="also list possible SH-4 precision conversions in object code")
    parser.add_argument("--reject-conversions", action="store_true",
                        help="reject FCNVDS/FCNVSD and double helper imports (implies --precision)")
    parser.add_argument("--objdump", default="sh-elf-objdump")
    parser.add_argument("--packed-sections", action="store_true",
                        help="count text sections importing a packed-coordinate adapter")
    parser.add_argument("--ci", action="store_true",
                        help="require strict precision and run the SH-4 effects/FTRV regression")
    args = parser.parse_args()
    if args.ci:
        args.reject_conversions = True
    sources = {p.relative_to(ROOT) for p in (ROOT / "src").rglob("*.c")}
    providers = ps2_sources(sources)
    banned = set()
    for path in providers - PS2_LIBC_SOURCES:
        banned.update(definitions(ROOT / path))
    for header in (ROOT / "include/sce").glob("*.h"):
        if header.name != "libc.h":
            banned.update(re.findall(r"\b([A-Za-z_]\w*)\s*\(", header.read_text()))
    banned.add("_f_ulltof")
    definitions_seen = Counter()
    report = json.loads((args.build / "report.json").read_bytes())
    verify_core_providers(report)
    if args.elf:
        check_resident(args, report)
    if re.search(r"-DDOTR_TEST_\w+_REFERENCE\b", json.dumps(report)):
        raise SystemExit("reference-only renderer selected in resident build")
    native_audio = report["native_scene"].get("audio_profile") == "full"
    if native_audio:
        banned.update({"SDRPC_Init", "SD_vDoFsCommandQueue", "SDFS_ReadToEE", "SDFS_ReadToEEBlock"})
    for name, digest in report["input_sha256"].items():
        if hashlib.sha256((ROOT / name).read_bytes()).hexdigest() != digest:
            raise SystemExit(f"stale build input: {name}")
    if {Path(u["source"]) for u in report["units"]} != {
            path for path in sources - providers if path.parent != Path("src/mod")}:
        raise SystemExit("expected a complete shared-window resident build")
    rows = json.loads((args.members / "source-imports.json").read_bytes())
    expected = {p.stem for p in sources if p.parent == Path("src/mod")}
    if {r["member"] for r in rows} != expected or len(rows) != len(expected):
        raise SystemExit("incomplete or duplicate overlay set")
    objects = []
    for unit in report["units"]:
        src = Path(unit["source"])
        if unit["state"] != "object" or hashlib.sha256((ROOT / src).read_bytes()).hexdigest() != unit["source_sha256"]:
            raise SystemExit(f"missing or stale unit: {src}")
        objects.append(args.build / src.with_suffix(".o"))
    # Native renderers and platform adapters are compiled outside units[].
    # Their .inc files can call a retired helper without including common.h.
    extras = set(args.build.glob("*.o"))
    required = {args.build / name for name in report["native_scene"]["objects"]}
    if not required or not required <= extras:
        raise SystemExit("missing selected native objects")
    objects.extend(sorted(extras))
    members = set()
    for row in rows:
        obj = args.members / (row["member"] + ".o")
        src = ROOT / "src/mod" / (row["member"] + ".c")
        if (hashlib.sha256(obj.read_bytes()).hexdigest() != row["object_sha256"] or
                hashlib.sha256(src.read_bytes()).hexdigest() != row["source_sha256"]):
            raise SystemExit(f"stale member: {obj}")
        members.add(obj)
    objects.extend(sorted(members))
    refs, errors, seen = Counter(), Counter(), set()
    packed = set()
    double_helpers = []
    for offset in range(0, len(objects), 128):
        text = subprocess.check_output([args.nm, "-A", "-g", "-P", *objects[offset:offset+128]], text=True)
        for line in text.splitlines():
            path, symbols = line.rsplit(": ", 1)
            obj = Path(path)
            seen.add(obj)
            raw, kind, *_ = symbols.split()
            name = raw.removeprefix("_")
            if args.ci and kind == "U":
                check_math_import(obj, name, args.build / "src/sdk/dreamcast/numeric.o")
            if kind == "U" and obj in members and raw in SUBMIT:
                raise SystemExit(f"legacy draw submission: {obj.name}: {name}")
            if kind == "U" and obj in members and name in {"dotr_b_mesh_emit", "dotr_c_scene_emit"}:
                packed.add(obj.stem)
            if kind == "U" and DOUBLE_HELPER.fullmatch(name):
                double_helpers.append((obj.name, name))
            if name in NUMERIC:
                if kind == "U":
                    refs[name] += 1
                    if obj in members and name in {"dotr_sinf", "dotr_cosf"}:
                        errors[name] += 1
                elif kind == "T" and obj == args.build / "src/sdk/dreamcast/numeric.o":
                    definitions_seen[name] += 1
                else:
                    errors[name] += 1
            elif name in banned or re.match(r"(?:i?_?sce|SCE)[A-Z_]", name):
                errors[name] += 1
    # With native audio the legacy file service has an empty translation
    # unit. Require no symbols at all there, not a general missing-nm waiver.
    expected_objects = set(objects)
    if native_audio:
        retired = args.build / "src/sound/sdfs.o"
        if retired in seen or not retired.is_file():
            raise SystemExit("expected an empty legacy sound file provider")
        expected_objects.remove(retired)
    if seen != expected_objects:
        raise SystemExit("missing nm output; check SH-ELF tools")
    if definitions_seen != Counter(NUMERIC):
        raise SystemExit(f"unexpected native runtime providers: {definitions_seen}")
    print(f"{len(objects)} objects; {len(members)} members; runtime imports: {dict(sorted(refs.items()))}")
    print(f"packed-coordinate adapter imports: {len(packed)}/{len(members)} members "
          f"{dict(sorted(Counter(m[0].upper() for m in packed).items()))}")
    if errors:
        raise SystemExit(f"unexpected platform symbols: {dict(errors)}")
    if args.packed_sections:
        sites = packed_sections(args.objdump, sorted(o for o in members if o.stem in packed))
        print(f"packed-coordinate text sections: {len(sites)} "
              f"{dict(sorted(Counter(m[0].upper() for m, _ in sites).items()))}")
    if args.precision or args.reject_conversions:
        for obj, name in double_helpers:
            print(f"double helper: {obj}: {name}")
        game_count = precision_sites(args.objdump, sorted(set(objects) - members), "game")
        member_count = precision_sites(args.objdump, sorted(members), "overlay")
        if args.reject_conversions and (game_count or member_count or double_helpers):
            raise SystemExit("unexpected precision conversions; inspect sites for literal pools")
    if packed:
        raise SystemExit(f"retired packed-coordinate renderer: {sorted(packed)}")
    if args.ci:
        sdk_objects = args.build / "src/sdk/dreamcast"
        check_math_backend(args.objdump, sdk_objects / "numeric.o", sdk_objects / "vu0_vectors.o")
        subprocess.run([sys.executable, "-B", "dreamcast/tests/check_title_layout.py"],
                       cwd=ROOT, check=True)
        subprocess.run(["sh", "dreamcast/tests/check_draw_math.sh"], cwd=ROOT, check=True)
        for option in ([], ["--ftrv"]):
            subprocess.run(["sh", "dreamcast/tests/check_fused_effects.sh", *option],
                           cwd=ROOT, check=True)


if __name__ == "__main__":
    main()
