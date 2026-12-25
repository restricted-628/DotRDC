"""Verify cooked board materials, then exercise the selected SH-4 texture paths."""
import argparse
import ctypes as c
from hashlib import sha256
import json
import math
import os
from pathlib import Path
from pvr_sources import overlay_dir
import re
import subprocess
import sys
import tempfile

GAME = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(GAME))
from dreamcast.storage.tools import board_vq as board
from dreamcast.effects.practice_profile import RESIDENT_FLAGS


def verify(work, sdk, pack, recipes, headers):
    selected, budgets = board.select(board.sources(work, recipes, headers))
    record = json.loads((pack/"board-vq.json").read_text())
    assert budgets == {int(k): v for k,v in record["budgets"].items()}
    images = {int(k): v for k,v in record["records"].items()}
    assert selected.keys() == images.keys()
    data = (pack/"files"/board.PATH).read_bytes()
    board.write_index(work, images, budgets, len(data))
    assert (work/"board_vq.inc").read_bytes() == (pack/"board_vq.inc").read_bytes()
    lib = work/"checks.so"
    subprocess.run(["cc","-O2","-std=c11","-shared","-fPIC","-Idreamcast/storage",
                    "-Idreamcast/graphics","-I",sdk/"addons/include",
                    "dreamcast/tests/actor_block.c",sdk/"addons/libLZ4/upstream/lib/lz4.c",
                    "-o",lib], check=True)
    decoder = c.CDLL(str(lib))
    texels = total_error = peak = 0
    spans = set()
    for key, (_,w,h,frames,_,source,at,n,digest) in selected.items():
        offset, length, encoded_hash, error, maximum = images[key]
        with source.open("rb") as stream:
            stream.seek(at)
            raw = stream.read(n)
        assert len(raw)==n and sha256(raw).hexdigest()==digest
        encoded = data[offset:offset+length]
        assert len(encoded)==length and sha256(encoded).hexdigest()==encoded_hash
        assert not any(data[offset+length:offset+board.sector(length)])
        spans.add((offset,board.sector(length)))
        step = 2048+w*h//4
        assert length==frames*step and n==frames*w*h*2
        sse = high = 0
        for j in range(frames):
            e, p = c.c_uint(), c.c_uint()
            assert decoder.measure_texture(raw[j*w*h*2:],w*h*2,encoded[j*step:],step,
                                           c.byref(e),c.byref(p)) == 0, key
            sse += e.value
            high = max(high,p.value)
        assert (sse,high)==(error,maximum)
        total_error += sse
        peak = max(peak,high)
        texels += n//2
    end = 0
    for offset,size in sorted(spans):
        assert offset==end
        end += size
    assert end==len(data)
    rms = math.sqrt(total_error/(3*texels))
    print(f"{len(images)} bindings, {len(spans)} stored images, {texels} texels, "
          f"alpha exact, RGB5 peak {peak}, RMS {rms:.3f}",flush=True)
    limits = ",".join(str(budgets[i]) for i in range(len(budgets)))
    stage = (headers/"practice_assets_ranges.inc").read_text()
    sizes = re.findall(r"\{\{\d+,\s*\d+,\s*(\d+),.*PRACTICE_SURFACE",stage)
    assert sizes and sum(map(int,sizes))==632832
    (work/"board_limits.inc").write_text("static const unsigned limits[] = {"+limits+"};\n"
                                         "static const unsigned field_sizes[] = {"+",".join(sizes)+"};\n")


def simulate(work, sdk, pack, recipes, headers):
    pvr = sdk/"kernel/arch/dreamcast/hardware/pvr"
    # A combined build also contains the pre-AFS actor plan at its root.
    # Match the paged plan used by board.sources() and the game.
    paths = [work,recipes/"afs-recipes",pack,headers,sdk/"include",sdk/"addons/include",
             sdk/"kernel/arch/dreamcast/include",overlay_dir(sdk),
             sdk/"addons/libsh4zam/upstream/include"]
    exe = work/"check.elf"
    # GNU SH has no PVR bus. Relocate only the address window; keep the
    # retail size, alignment, layout rules and SDK allocator implementation.
    aperture = work/"aperture.h"
    aperture.write_text("#include <dc/pvr.h>\n#undef PVR_RAM_INT_BASE\n"
                        "#define PVR_RAM_INT_BASE 0x00400000u\n")
    subprocess.run(["sh-elf-gcc","-ml","-m4-single","-std=gnu17","-Os","-ffreestanding",
                    "-ffunction-sections","-fdata-sections","-fno-strict-aliasing","-D_arch_dreamcast",
                    *(["-DDOTR_COMPACT_INDEX","-I"+str(pack/"compact-index")]
                      if (pack/"compact-index").is_dir() else []),
                    "-DDOTR_BOARD_VQ","-DDOTR_BOARD_BUDGET_TEST","-DDOTR_DREAMCAST",
                    "-DDOTR_DREAMCAST_FIRST_PRACTICE",*RESIDENT_FLAGS,
                    "-Iinclude","-Idreamcast/storage","-Idreamcast/math","-Idreamcast/graphics",
                    *["-I"+str(p) for p in paths],'-DACTOR_FILE="'+str(recipes/'files/DATA/ACTORS.BIN')+'"',
                    "-nostdlib",
                    "-include",aperture,"-DNDEBUG",
                    "-Wl,-e,_main,-Ttext,0x1001000,--gc-sections,--wrap=calloc,--wrap=free",
                    "-Wl,--wrap=pvr_mem_malloc",pvr/"pvr_mem.c",pvr/"pvr_mem_core.c",
                    "dreamcast/tests/full_board.c","dreamcast/storage/model_range.c",
                    sdk/"addons/lib/dreamcast/libLZ4.a",
                    "dreamcast/tests/overlay_sim_assert.c",sdk/"addons/lib/dreamcast/libsh4zam.a",
                    pvr/"pvr_texture.c",pvr/"pvr_texture_layout.c","-lc","-lgcc","-o",exe],check=True)
    names = ["checks","errors","first","actors","hud","total","reads","failing_id","image","status",
             "actual","predicted","max_over","available","largest","after_swap","after_exodia_stress"]
    report = "printf \"" + " ".join(n+"=%u" for n in names) + "\\n\"," + ",".join(
        "*(unsigned*)&"+n for n in names)
    # Keep the fixture and its embedded pages above the simulated aperture.
    commands = ["set endian little","target sim","sim set-memory-size 25","load",
                "break *main","break *result","run","set $r15=0x1ff0000","continue",report]
    log = subprocess.check_output(["sh-elf-gdb","-nx","-q","-batch",exe,
                                   *[x for cmd in commands for x in ("-ex",cmd)]],
                                  text=True, stderr=subprocess.STDOUT, timeout=120)
    print(log.splitlines()[-1])
    if not re.search(r"^checks=[1-9]\d* errors=0 first=0 actors=[1-9]",log,re.M):
        raise SystemExit(log)


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("run with Python assertions enabled")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pack", type=Path)
    parser.add_argument("--headers", type=Path)
    parser.add_argument("--recipes", type=Path)
    args = parser.parse_args()
    inputs = (Path(os.environ["KOS_BASE"]).resolve(), args.pack.resolve(),
              (args.recipes or args.pack).resolve(), (args.headers or args.pack).resolve())
    os.chdir(GAME)
    with tempfile.TemporaryDirectory() as folder:
        verify(Path(folder), *inputs)
        simulate(Path(folder), *inputs)
