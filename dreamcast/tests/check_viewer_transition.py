"""SH-4 Practice, deck and viewer dispatcher with controlled device endpoints."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "dreamcast"))
import screen_data
import resident_data
from effect_entries import image_reader


def run(elf, compiler, effects, startup=False):
    cc = shutil.which(compiler)
    prefix = cc[:-3]
    dest = ROOT / "build/dreamcast"
    dest.mkdir(exist_ok=True, parents=True)
    out = Path(tempfile.mkdtemp(prefix="viewer-transition-", dir=dest))
    print(out, flush=True)
    screen_data.emit(elf, out / "screen.S")
    resident_data.emit(elf, out / "resident.S")
    ids = image_reader(elf.read_bytes())(0x2cd8a0, 854 * 2)
    (out / "ids.S").write_text(".data\n.balign 2\n.global _AlternateCardIds\n_AlternateCardIds:\n" +
        "".join(".byte " + ",".join(map(str, ids[i:i+16])) + "\n" for i in range(0, len(ids), 16)))

    def call(args):
        return subprocess.check_output(args, cwd=ROOT, text=True, timeout=45)

    objects = []
    scene = ["src/campaign/tkcamp.c", "dreamcast/tests/native_ui_modes.c"] if startup else [
        "src/duel/szduel_builddeck.c", "src/duel/szduel_state.c", "dreamcast/tests/viewer_transition.c"]
    if "-DDOTR_DREAMCAST_BATTLE_WORLD" in effects:
        scene.append("src/campaign/taku_camp_cinema.c")
    for src in [out / "screen.S", out / "resident.S", out / "ids.S", "src/game/szgame.c", *scene]:
        obj = out / (Path(src).stem + ".o")
        call([cc, "-ml", "-m4-single", "-O0", "-std=gnu17", "-ffreestanding",
              "-ffunction-sections", "-fdata-sections", "-fno-strict-aliasing",
              "-DDOTR_DREAMCAST", "-DDOTR_DREAMCAST_GAME", "-DDOTR_DREAMCAST_FIRST_PRACTICE",
              "-DDOTR_DREAMCAST_DECK_EDIT", *effects,
              "-Iinclude", "-Isrc", "-c", src, "-o", obj])
        if src == "src/campaign/tkcamp.c":
            # Run the real campaign entry, but isolate unrelated map/camera setup.
            call([prefix+"objcopy", "--weaken-symbol=_Taku_Camp_Data_Init",
                  "--weaken-symbol=_Taku_Screen_Init", obj])
        objects.append(obj)
    core = out / "path.o"
    call([prefix+"ld", "-EL", "-r", "--gc-sections", "-u", "_main", "-u", "_unexpected",
          "-u", "_ignore", *objects, "-o", core])
    # Other game modes share the dispatch switch. A call outside the named
    # reset/device endpoints below must trip the test, never silently pass.
    harmless = set("""
        thd_pass SzDuel_InitMapColor SzDuel_InitFieldRate
        SzView_SetRoll SzView_SetScreenDistance SzView_SetCamera SzView_RollCamera
        SzView_SetFogParamZ SzView_SetFogParamY SzView_SetStraightLight SzView_SetPointLight
        SzView_SetCP SzModel_SetDeform SzModel_SetDeformRatio SzModel_SetScale SzModel_SetRotC
        SzModel_SetAnimDirect SzModel_SetAnimDir SzModel_SetAnimSpeed SzModel_SetRgba
        SzModel_SetFilter SzModel_SetIntensity SzModel_SetRot SzModel_SetPos
        SzEffect_SetBlackOutForMonster SzEffect_SetBlackOutForDuel SzEffect_SetBlackOutForBattle
    """.split())
    if startup:
        harmless.update("""
            SzModel_SetDrawFlag SzModel_LoadMerge SzSound_TransferSEGrp SzData_SetRoseFlag
            SzDuel_Initialize SzDuel_AddUnit SzDuel_SetUnitStatus SzDuel_SetUnitOpenRate
            SzDuel_SetUnitCtlRateM SzEvent_Init ShFace_Init SzDuel_Term
            Taku_spline_init Taku_Camp_3D_Poly_Init Taku_Camp_CINEMA_Init
        """.split())
    options = []
    for line in call([prefix+"nm", "-u", core]).splitlines():
        name = line.split()[-1]
        if name.startswith("__") or name[1:] in {"memcmp", "memcpy", "memset", "longjmp", "setjmp", "strcmp"}:
            continue
        target = "_ignore" if name[1:] in harmless else "_unexpected"
        options.append(f"-Wl,--defsym,{name}={target}")
    guest = out / "test.elf"
    call([cc, "-ml", "-m4-single", "-nostdlib", "-Wl,-e,_main,-Ttext,0x1000,--gc-sections",
          *options, core, "-lc", "-lgcc", "-o", guest])
    log = call([prefix+"gdb", "-nx", "-q", "-batch", guest, "-ex", "set endian little",
        "-ex", "target sim", "-ex", "load", "-ex", "break *main", "-ex", "break *viewer_transition_result",
        "-ex", "run", "-ex", "set $r15=0x7f0000", "-ex", "continue",
        "-ex", r'printf "checks=%u line=%u failures=%u\n",*(unsigned*)&checks,*(unsigned*)&first_line,*(unsigned*)&failures'])
    (out / "check.log").write_text(log)
    print(log.splitlines()[-1])
    if "in viewer_transition_result" not in log or " failures=0\n" not in log or "checks=0 " in log:
        raise SystemExit(1)


if __name__ == "__main__":
    from effects.practice_profile import RESIDENT_FLAGS
    image = Path(sys.argv[1]).resolve()
    compiler = sys.argv[2] if len(sys.argv)>2 else "sh-elf-gcc"
    run(image, compiler, ["-DDOTR_DREAMCAST_CAMPAIGN_OPENING",
                          "-DDOTR_DREAMCAST_CAMPAIGN_STARTER"], startup=True)
    run(image, compiler, ["-DDOTR_DREAMCAST_CAMPAIGN_OPENING",
                          "-DDOTR_DREAMCAST_CAMPAIGN_STARTER", "-DDOTR_DREAMCAST_CAMPAIGN_MAP",
                          "-DDOTR_NATIVE_TEXTURES"], startup=True)
    battle = [*RESIDENT_FLAGS, "-DDOTR_DREAMCAST_BATTLE_WORLD"]
    for flags in ((), battle, [*battle, "-DDOTR_DREAMCAST_CAMPAIGN_OPENING", "-DDOTR_NATIVE_TEXTURES"]):
        run(image, compiler, flags)
