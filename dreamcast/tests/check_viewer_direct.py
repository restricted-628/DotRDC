"""SH-4 viewer loader test. Embed only the local authenticated member slices."""
from pathlib import Path
import argparse
import shutil
import subprocess
import sys
import tempfile

from pvr_sources import overlay_dir, pvr_source

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "dreamcast"))
from storage.tools.bind_afs_recipes import EXTENT, generate


def run(sdk, practice, cc, disc=None):
    (ROOT / "build/dreamcast").mkdir(parents=True, exist_ok=True)
    out = Path(tempfile.mkdtemp(prefix="viewer-direct-", dir=ROOT / "build/dreamcast"))
    print(out, flush=True)
    archive = practice / "files/DATA/MONSTER.AFS"
    shutil.copyfile(practice / "headers/practice_actor_plan.inc", out / "practice_actor_plan.inc")
    files = {"DATA/MONSTER.AFS": archive}
    if disc:
        files["DATA/MODEL.AFS"] = practice / "files/DATA/MODEL.AFS"
        for header in ("practice_assets_ranges.inc", "practice_field_bounds.inc", "campaign_stone_scene.inc"):
            folder = practice if header.startswith("practice") else practice.parent / "campaign_opening"
            shutil.copyfile(folder / "headers" / header, out / header)
        for scene in ("viewer_room", "duel_leaders"):
            subprocess.run([sys.executable, "-B", f"dreamcast/graphics/tools/prepare_{scene}.py",
                            disc, files["DATA/MODEL.AFS"], out / f"{scene}.inc"], cwd=ROOT, check=True)
    generate(ROOT, out, files)
    table = (ROOT / "dreamcast/storage/monster_viewer_ranges.inc").read_text()
    rows = [(int(m[1]), int(m[3])) for m in EXTENT.finditer(table)]
    if len(rows) != 11:
        raise ValueError("unexpected viewer recipe")
    with archive.open("rb") as stream:
        if stream.read(4) != b"AFS\0":
            raise ValueError("not AFS")
        count = int.from_bytes(stream.read(4), "little")
    rows.insert(0, (0, (16 + 8 * count + 2047) & ~2047))
    asm = [".section .rodata", ".balign 32", ".global _samples", "_samples:"]
    lines = ["static const struct slice { unsigned off, bytes, pos; } slices[] = {"]
    pos = 0
    for off, size in rows:
        asm.append(f'.incbin "DATA/MONSTER.AFS", {off}, {size}')
        lines.append(f"    {{{off}, {size}, {pos}}},")
        pos += size
    if disc:
        lines.append("};\nstatic const struct slice room_slices[] = {")
        with files["DATA/MODEL.AFS"].open("rb") as stream:
            count = int.from_bytes(stream.read(8)[4:], "little")
        rows = [(0, (16 + 8*count + 2047) & ~2047)]
        rows.extend((int(m[1]), int(m[3])) for m in EXTENT.finditer((out / "viewer_room.inc").read_text()))
        rows.extend((int(m[1]), int(m[3])) for m in EXTENT.finditer((out / "practice_assets_ranges.inc").read_text()))
        leaders = list(EXTENT.finditer((out / "duel_leaders.inc").read_text()))
        for i in (20, 41):
            rows.append((int(leaders[i][1]), int(leaders[i][3])))
        for off, size in rows:
            asm.append(f'.incbin "DATA/MODEL.AFS", {off}, {size}')
            lines.append(f"    {{{off}, {size}, {pos}}},")
            pos += size
    (out / "samples.S").write_text("\n".join(asm) + "\n")
    (out / "samples.inc").write_text("\n".join(lines + ["};"]) + "\n")
    dc = sdk / "kernel/arch/dreamcast"
    afs = sdk / "addons/libkosdec/libAFS"
    sha = overlay_dir(sdk)
    subprocess.run([cc, "-ml", "-m4-single", "-std=gnu17", "-O0", "-ffreestanding",
                    "-fno-strict-aliasing", "-ffunction-sections", "-fdata-sections",
                    "-DDOTR_DREAMCAST", "-DDOTR_DREAMCAST_GAME", "-Iinclude", "-Isrc",
                    "-c", "src/duel/szduel_builddeck.c", "-o", out / "viewer.o"], cwd=ROOT, check=True)
    includes = [out / "afs-recipes", out, "include", "dreamcast/storage", "dreamcast/graphics",
                practice / "headers", "dreamcast/math", sdk / "addons/libsh4zam/upstream/include",
                sdk / "include", sdk / "addons/include", dc / "include", afs / "include", sha]
    cmd = [cc, "-ml", "-m4-single", "-std=gnu17", "-Os", "-ffreestanding",
           "-ffunction-sections", "-fdata-sections", "-fno-strict-aliasing",
           "-D_arch_dreamcast", "-DDOTR_DATA_AFS", "-DDOTR_AFS_VIEWER_RECIPE",
           "-DNDEBUG", "-ffp-contract=off",
           *(["-DDOTR_COMPACT_JOINT_SPANS", pvr_source(sdk, "chunk_work")]
             if (dc / "include/dc/pvr_chunk_work.h").is_file() else []),
           "-Wa,-I" + str(practice / "files"), *["-I" + str(d) for d in includes],
           "-nostdlib", "-Wl,-e,_main,-Ttext,0x1000,--gc-sections",
           "-Wl,--wrap=aligned_alloc,--wrap=malloc,--wrap=calloc,--wrap=free",
           "-Wl,--wrap=dotr_practice_model_capture,--wrap=dotr_practice_opaque_append_split",
           "-Wl,--wrap=dotr_practice_model_project",
           out / "viewer.o",
           *(["-DTEST_VIEWER_ROOM", "-DDOTR_AFS_DUEL_LEADERS", "dreamcast/graphics/viewer_room.c",
              "dreamcast/graphics/field_model_bounds.c", pvr_source(sdk, "chunk_cache_asset"),
              "dreamcast/graphics/viewer_world.c",
              "dreamcast/graphics/viewer_draw.c", "dreamcast/math/practice_projection.c",
              pvr_source(sdk, "frustum"),
              "dreamcast/graphics/model_texture_motion.c"] if disc else []),
           out / "samples.S", "dreamcast/tests/viewer_direct.c", "dreamcast/graphics/viewer_slot.c",
           *[f"dreamcast/storage/{x}.c" for x in ("monster_viewer", "model_range",
                                                  "data_afs", "archive_directory")],
           *[f"dreamcast/graphics/{x}.c" for x in ("practice_actor_mesh", "practice_actor_binding",
               "practice_assets", "retained_field", "practice_model_draw")],
           "-DDOTR_TEST_ASSET_HASHES", "-Idreamcast/tests/asset_checks", "dreamcast/tests/asset_checks/sha256.c", afs / "src/afs.c",
           *[pvr_source(sdk, x) for x in ("texture", "texture_layout", "chunk_model",
               "chunk_cache", "chunk_render", "chunk_binding", "chunk_texture_binding", "chunk_route",
               "material", "prim")],
           "-lm", "-lc", "-lgcc", "-o", out / "test.elf"]
    subprocess.run(cmd, cwd=ROOT, check=True)
    result = subprocess.run([cc[:-3]+"gdb", "-nx", "-q", "-batch", out / "test.elf",
        "-ex", "set endian little", "-ex", "target sim", "-ex", "load",
        "-ex", "break *main", "-ex", "break *viewer_result", "-ex", "run",
        "-ex", "set $r15=0x7f0000", "-ex", "continue",
        "-ex", r'printf "checks=%u line=%u errors=%u\n",*(unsigned*)&checks,*(unsigned*)&first_error,*(unsigned*)&errors'],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=True)
    (out / "check.log").write_text(result.stdout)
    print(result.stdout.splitlines()[-1])
    if ("in viewer_result" not in result.stdout or " errors=0\n" not in result.stdout
            or "checks=0 " in result.stdout):
        raise SystemExit("viewer test failed; see check.log")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("practice", type=Path)
    parser.add_argument("cc", nargs="?", default="sh-elf-gcc")
    parser.add_argument("--room-disc", type=Path, help="verify group 4/1 with matched campaign and practice bundles")
    args = parser.parse_args()
    run(args.sdk.resolve(), args.practice.resolve(), args.cc, args.room_disc)
