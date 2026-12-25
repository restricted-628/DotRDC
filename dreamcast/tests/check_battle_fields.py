"""Test battle and campaign Compact bindings in the SH simulator."""
import argparse
from bisect import bisect_right
from collections import Counter
from hashlib import sha256
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile

from pvr_sources import overlay_dir, pvr_source

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/"dreamcast"))
from storage.tools.bind_afs_recipes import generate
from resident_data import emit
sys.path.insert(0, str(ROOT/"dreamcast/graphics/tools"))
from monster_inventory import Iso


def archive_members(path):
    data = path.read_bytes()
    magic, count = struct.unpack_from("<4sI", data)
    assert magic == b"AFS\0" and count == 837
    pos = (16 + 8*count + 2047) & ~2047
    for offset, size in struct.iter_unpack("<II", data[8:8+8*count]):
        assert pos == offset and size > 0
        pos += (size+2047) & ~2047
        assert pos <= len(data) and not any(data[offset+size:pos])
        yield data[offset:offset+size]
    assert pos == len(data)


def geometry(data, boundaries=()):
    """Decode the final Chunk batches independently of the strip planner."""
    opaque, ordered = Counter(), []
    pos = corners = strips = 0
    while pos < len(data)-2:
        start = pos
        assert data[pos] == 17
        pos += 8
        if data[pos] == 8:
            pos += 4
        kind, flags, words, count = struct.unpack_from("<BBHH", data, pos)
        assert kind in (64, 84) and 0 < count <= 0x3fff
        state = data[start:pos+2]
        end = pos + 4 + 2*words
        pos += 6
        width = 2 if kind == 64 else 10
        for _ in range(count):
            n, = struct.unpack_from("<H", data, pos)
            assert 3 <= n <= 0x7fff
            pos += 2
            refs = [data[j:j+width] for j in range(pos, pos+n*width, width)]
            pos += n*width
            corners += n
            strips += 1
            if flags != 0x90:
                ordered.append((state, refs))
                continue
            for i in range(2, n):
                a,b,c = refs[i-2:i+1]
                if i & 1:
                    a,b = b,a
                domain = bisect_right(boundaries, strips-1)
                opaque[len(ordered), domain, state, min((a,b,c),(b,c,a),(c,a,b))] += 1
        assert pos == end
    assert data[pos:] == b"\xff\x00"
    return opaque, ordered, strips, corners


def compare_models(original, packed, folder):
    pending = {p.name for p in folder.iterdir()} if folder else set()
    saved = removed = changed = caches = 0
    for a,b in zip(archive_members(original), archive_members(packed), strict=True):
        if a[:4] == b"PCC1":
            assert struct.unpack_from("<4sHHIH", b) == (b"CACH", 0, 128, len(b), 1)
            assert a[128:] == b[128:]
            caches += 1
            continue
        if a == b:
            continue
        pending.remove(sha256(a).hexdigest())
        before, after = geometry(a), geometry(b)
        assert before[:2] == after[:2] and len(b) < len(a)
        assert before[2] >= after[2] and before[3]-after[3] == 2*(before[2]-after[2])
        saved += len(a)-len(b)
        removed += before[2]-after[2]
        changed += 1
    assert caches == 15 and not pending
    if folder:
        assert removed and packed.stat().st_size < original.stat().st_size
    else:
        assert not changed and packed.stat().st_size == original.stat().st_size
    print(f"{changed} polygons changed; saved {saved} bytes and {removed} strips", flush=True)


def check_stone_shades(out, archive):
    """Check every cooked lookup against the original slot's Compact rows."""
    recipe = (out/"afs-recipes/campaign_stone_shades.inc").read_text()
    tables = re.findall(r"stone_shade_(\d+)\[\] = \{([^}]+)\}", recipe)
    assert [int(slot) for slot, _ in tables] == [35, 40, 41]
    # Fixed skin range IDs in the sealed opening plan, independent of the
    # cooker's parsing of the per-model stream order.
    ranges = re.findall(r"\{ (\d+), (\d+), \d+, \{", (out/"campaign_stone_scene.inc").read_text())
    hits = []
    with archive.open("rb") as f:
        for (_, body), index in zip(tables, (7, 30, 35)):
            offset, size = map(int, ranges[index])
            f.seek(offset)
            data = f.read(size)
            back = [int(n) for n in re.findall(r"\d+", body)]
            assert 20 * len(back) == len(data) == size
            for i, distance in enumerate(back):
                assert 0 <= distance <= min(i, 255)
                j = i - distance
                # Material, influence count, joint, weight and normal.
                # XYZ is deliberately not part of a lighting match.
                assert data[i*20:i*20+14] == data[j*20:j*20+14]
            hits.append(sum(bool(d) for d in back))
    assert hits == [601, 354, 1514]


def run(sdk, headers, disc, archive, cc, map_only=False, original=False):
    build = ROOT/"build/dreamcast"
    build.mkdir(parents=True, exist_ok=True)
    out = Path(tempfile.mkdtemp(prefix="battle-bind-", dir=build))
    print(out, flush=True)
    for h in ("practice_assets_ranges.inc", "campaign_stone_scene.inc"):
        shutil.copyfile(headers/h, out/h)
    options = [] if original else ["--strip-converter", sdk/"utils/pvr-model-convert/pvr-model-convert"]
    subprocess.run([sys.executable, "-B", "dreamcast/graphics/tools/prepare_battle_fields.py",
                    disc, archive, out/"battle_fields.inc", "--campaign-map", *options], cwd=ROOT, check=True)
    _, stats = generate(ROOT, out, {"DATA/MODEL.AFS": archive},
                        arena_strips=not original, field_sdk=sdk)
    check_stone_shades(out, archive)
    compare_models(archive, out/"files/DATA/MODEL.AFS", None if original else out/"arena-strips")
    archive = out/"files/DATA/MODEL.AFS"
    print(stats, flush=True)
    with disc.open("rb") as f:
        iso = Iso(f)
        (out/"source.elf").write_bytes(iso.read(*iso.find("SLUS_205.15")))
    emit(out/"source.elf", out/"resident.S")
    (out/"samples.S").write_text('.section .rodata\n.balign 32\n.global _samples\n_samples:\n.incbin "MODEL.AFS"\n'
                                 '.global _arena_pack\n_arena_pack:\n.incbin "files/UI/BATPAL.PVR"\n')
    check_prepared(sdk, archive, cc, out, map_only)


def check_prepared(sdk, archive, cc, out, map_only=False):
    game = [cc, "-ml", "-m4-single", "-std=gnu17", "-O0", "-ffreestanding",
            "-ffunction-sections", "-fdata-sections", "-fno-strict-aliasing",
            "-DDOTR_DREAMCAST", "-DDOTR_DREAMCAST_GAME", "-Iinclude", "-Isrc", "-c"]
    subprocess.run([*game, "src/campaign/taku_camp.c", "-o", out/"campaign.obj"], cwd=ROOT, check=True)
    subprocess.run([cc[:-3]+"objcopy", "--weaken-symbol=_Taku_Camp_3D_LeaderModel",
                    out/"campaign.obj", out/"campaign.o"], cwd=ROOT, check=True)
    subprocess.run([*game, "-Dmain=map_control", "-Dchecks=map_checks", "-DDOTR_MAP_BIND_TEST",
                    "dreamcast/tests/campaign_map.c", "-o", out/"map_edges.o"], cwd=ROOT, check=True)
    dc = sdk/"kernel/arch/dreamcast"
    afs = sdk/"addons/libkosdec/libAFS"
    sha = overlay_dir(sdk)
    includes = [out/"afs-recipes", out, "include", "dreamcast/storage", "dreamcast/graphics",
                "dreamcast/math", sdk/"addons/libsh4zam/upstream/include", sdk/"include",
                sdk/"addons/include", dc/"include", afs/"include", sha]
    cmd = [cc, "-ml", "-m4-single", "-std=gnu17", "-Os", "-ffreestanding",
           "-ffunction-sections", "-fdata-sections", "-fno-strict-aliasing",
           "-D_arch_dreamcast", "-DDOTR_DATA_AFS", "-DNDEBUG", "-ffp-contract=off",
           "-DDOTR_SCENE_BANKS", "-DDOTR_SHARED_PACKET_HELPERS",
           f"-DTEST_MODEL_BYTES={archive.stat().st_size}",
           "-Wa,-I"+str(out)+",-I"+str(archive.parent), *["-I"+str(i) for i in includes],
           "-nostdlib", "-Wl,-e,_main,-Ttext,0x1000,--gc-sections",
           "-Wl,--wrap=aligned_alloc,--wrap=malloc,--wrap=calloc,--wrap=free",
           "-Wl,--wrap=dotr_practice_model_prepare,--wrap=dotr_practice_model_project",
           out/"samples.S", out/"resident.S", "dreamcast/tests/battle_fields.c",
           out/"campaign.o", out/"map_edges.o", *(["-DDOTR_TEST_MAP_ONLY"] if map_only else []),
           "-Wl,--wrap=pvr_txr_surface_begin_render",
           "dreamcast/graphics/battle_sea.c", "dreamcast/graphics/battle_sea_pass.c",
           sdk/"addons/lib/dreamcast/libsh4der.a",
           *[f"dreamcast/storage/{x}.c" for x in ("model_range","data_afs","archive_directory")],
           *[f"dreamcast/graphics/{x}.c" for x in ("practice_assets","battle_fields","retained_field","practice_model_draw")],
           "-DDOTR_TEST_ASSET_HASHES", "-Idreamcast/tests/asset_checks", "dreamcast/tests/asset_checks/sha256.c", afs/"src/afs.c",
           *[pvr_source(sdk, x) for x in ("texture","texture_layout","chunk_model",
               "chunk_cache","chunk_render","chunk_binding","chunk_texture_binding","chunk_route",
               "material","prim","frustum")], "-lm", "-lc", "-lgcc", "-o", out/"test.elf"]
    subprocess.run(cmd, cwd=ROOT, check=True)
    # 25 address bits include the entire 20 MiB disc fixture, not a game memory profile.
    summary = (r'printf "checks=%u errors=%u first=%u rc=%d\n",*(unsigned*)&checks,*(unsigned*)&errors,*(unsigned*)&first,*(int*)&status'
               if map_only else
               r'printf "checks=%u errors=%u first=%u stage=%u rc=%d draws=%u strips=%u\n",*(unsigned*)&checks,*(unsigned*)&errors,*(unsigned*)&first,*(unsigned*)&stage,*(int*)&status,*(unsigned*)&draws,*(unsigned*)&strips')
    summary = summary.replace(r'\n"', r' reads=%u bands=%u\n"') + ',*(unsigned*)&reads,*(unsigned*)&bands'
    result = subprocess.run([cc[:-3]+"gdb", "-nx", "-q", "-batch", out/"test.elf",
        "-ex", "set endian little", "-ex", "target sim", "-ex", "sim set-memory-size 25", "-ex", "load",
        "-ex", "break *main", "-ex", "break *field_result", "-ex", "run",
        "-ex", "set $r15=0x1ff0000", "-ex", "continue",
        *[arg for i in range(0 if map_only else 10) for arg in ("-ex",
            f'printf "stage {i}: draws=%u opaque=%u cutout=%u ordered=%u textures=%u\\n",'+
            ",".join(f"((unsigned*)&occupancy)[{5*i+j}]" for j in range(5)))],
        *([] if map_only else ["-ex", r'printf "sea: reference=%u waves=%u\n",*(unsigned*)&sea_reference,*(unsigned*)&sea_waves']),
        "-ex", r'printf "map: placements=%u strips=%u opaque=%u cutout=%u ordered=%u\n",*(unsigned*)&map_placements,*(unsigned*)&map_strips,((unsigned*)&map_peak)[0],((unsigned*)&map_peak)[1],((unsigned*)&map_peak)[2]',
        "-ex", summary],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=True)
    (out/"check.log").write_text(result.stdout)
    print(*result.stdout.splitlines()[-(2 if map_only else 13):], sep="\n")
    expected = "rc=0" if map_only else "stage=10 rc=0 draws=84"
    if "in field_result" not in result.stdout or f" errors=0 first=0 {expected}" not in result.stdout:
        raise SystemExit(1)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    for name in ("sdk","headers","disc","archive"):
        p.add_argument(name, type=Path)
    p.add_argument("cc")
    p.add_argument("--map-only", action="store_true")
    p.add_argument("--original", action="store_true", help="control with unmodified arena strips")
    a = p.parse_args()
    run(a.sdk.resolve(), a.headers.resolve(), a.disc.resolve(), a.archive.resolve(), a.cc, a.map_only, a.original)
