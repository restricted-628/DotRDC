#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?original ELF}; cc=$(command -v "${2:-sh-elf-gcc}"); mkdc=${3:-}
disc=${4:-}
out=$(mktemp -d build/dreamcast/model-startup-XXXXXX)
echo "$out"
python3 -B - "$elf" "$out" <<'PY'
from pathlib import Path
import sys
sys.path.insert(0,'dreamcast')
from resident_data import emit
from resident_names import emit as names
from effect_entries import image_reader
elf,out=map(Path,sys.argv[1:])
emit(elf,out/'resident.S'); names(Path.cwd(),out/'dotr_resident_aliases.generated.h')
span=image_reader(elf.read_bytes())
# Same verified resident table as the full effect catalogue; no 762 entry
# declarations needed for this standalone guest.
with (out/'ids.S').open('x') as f:
    print('.data\n.balign 2\n.global _AlternateCardIds\n_AlternateCardIds:',file=f)
    data=span(0x2cd8a0,854*2)
    for off in range(0,len(data),16): print('.byte '+','.join(map(str,data[off:off+16])),file=f)
PY
set -- -ml -m4-single -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing -ffunction-sections -fdata-sections \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DC_LEGACY_SCREEN_TEST -Iinclude -Isrc -I"$out"
for f in "$out/resident.S" "$out/ids.S" src/battle/szmodel.c src/duel/szduel_state.c src/render/rhmem.c; do
    "$cc" "$@" -c "$f" -o "$out/$(basename "$f").o"
done
extra=
bind_control=-Wl,--defsym,_lSzModel_BindModelByAddr=_unexpected_legacy_bind
if [ -n "$disc" ]; then
    bind_control=
    # Optional real packed pair. The source bytes remain in the ignored build.
    python3 -B - "$disc" "$out" <<'PY'
from pathlib import Path
import sys,struct
sys.path.insert(0,'dreamcast')
from disc_map import Iso
from effect_entries import image_reader
out=Path(sys.argv[2])
with open(sys.argv[1],'rb') as f:
    iso=Iso(f); span=image_reader(iso.read(*iso.find('SLUS_205.15')))
    start,end=struct.unpack('<II',span(0x292a50+4*36,8))
    lba,size=iso.find('DATA/MODEL.MRG')
    if end-start!=28672 or end>size: raise ValueError('unexpected model pair')
    f.seek(2048*lba+start); pair=f.read(end-start)
    if len(pair)!=28672 or pair[:4]!=pair[14016:14020] or pair[:4]!=b'RH0\0':
        raise ValueError('missing packed pair')
(out/'pair.bin').write_bytes(pair)
(out/'pair.S').write_text('.section .rodata\n.balign 16\n.global _dotr_pair\n_dotr_pair:\n.incbin "'+str(out/'pair.bin')+'"\n')
PY
    for f in "$out/pair.S" src/render/rhmodel.c src/render/njareloc.c src/render/rhtext.c; do
        obj="$out/$(basename "$f").o"
        # The non-disc packet test supplies a flush observer, not a texture binder.
        "$cc" "$@" -DRhText_SetTextureFlush=dotr_full_texture_flush -c "$f" -o "$obj"
        extra="$extra $obj"
    done
    set -- "$@" -DDOTR_MODEL_RETAIL
fi
"$cc" "$@" -Dmain=dotr_game_main -c src/core/main.c -o "$out/game.o"
"$cc" "$@" -c dreamcast/tests/model_startup.c -o "$out/test.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections $bind_control "$out"/*.o -lc -lgcc -o "$out/sim.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/sim.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *dotr_model_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/sim.log" 2>&1
grep -Ex 'cases=[1-9][0-9]+ failures=0' "$out/sim.log"
# Route the actual game loader into a recording queue. Keep its packed
# completion body; replace only mesh cleanup/bind and the loose callback.
mkdir "$out/routes"
"$cc" "$@" -DDOTR_DREAMCAST_PRACTICE_ACTORS -c src/battle/szmodel.c -o "$out/routes/szmodel.o"
"$cc" "$@" -c dreamcast/tests/model_file_routes.c -o "$out/routes/test.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    -Wl,--defsym,_lSzModel_FreeModel=_test_free_model,--defsym,_lSzModel_Clean=_test_no_bind \
    -Wl,--defsym,_lSzModel_BindModelByAddr=_test_no_bind,--defsym,_lSzModel_LoadModelCB=_test_no_bind \
    "$out/routes/test.o" "$out/routes/szmodel.o" "$out/resident.S.o" "$out/ids.S.o" \
    "$out/szduel_state.c.o" -lc -lgcc -lnosys -o "$out/routes/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/routes/test.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *routes_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "model routes: cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/routes/sim.log" 2>&1
grep -Ex 'model routes: cases=[1-9][0-9]+ failures=0' "$out/routes/sim.log"
"$cc" "$@" -c dreamcast/tests/model_sidecars.c -o "$out/routes/sidecars.o"
"$cc" "$@" -c src/render/njareloc.c -o "$out/routes/njareloc.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    -Wl,--defsym,_lSzModel_Clean=_model_clean,--defsym,_lSzModel_FreeMotion=_model_free_motion \
    -Wl,--defsym,_lSzModel_LoadCB=_model_noop \
    -Wl,--defsym,_lSzModel_LoadTexAnimFileCB=_model_noop \
    "$out/routes/sidecars.o" "$out/routes/njareloc.o" "$out/szmodel.c.o" "$out/resident.S.o" \
    -lc -lgcc -lnosys -o "$out/routes/sidecars.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/routes/sidecars.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *sidecars_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "sidecars: cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/routes/sidecars.log" 2>&1
grep -Ex 'sidecars: cases=[1-9][0-9]+ failures=0' "$out/routes/sidecars.log"
for name in board map act; do
    "$cc" "$@" -UDOTR_DC_LEGACY_SCREEN_TEST -c "src/duel/szduel_$name.c" -o "$out/routes/$name.o"
done
"$cc" "$@" -UDOTR_DC_LEGACY_SCREEN_TEST -c dreamcast/tests/battle_transition.c -o "$out/routes/turn.o"
"${cc%gcc}ld" -EL -r --gc-sections -u _main "$out/routes/turn.o" "$out/routes/act.o" \
    "$out/routes/map.o" "$out/routes/board.o" -o "$out/routes/duel.rel"
# SzDuel_Act also contains the rest of the turn. Trap any call outside
# these states, rather than allowing an accidental no-op or a null jump.
"${cc%gcc}nm" -u "$out/routes/duel.rel" | awk '$2 !~ /^__/ {print "--defsym=" $2 "=_dotr_native_unsupported"}' >"$out/routes/unvisited"
"$cc" "$@" -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    "$out/routes/duel.rel" -Wl,@"$out/routes/unvisited" -lc -lgcc -lnosys -o "$out/routes/battle.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/routes/battle.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *battle_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "battle: cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/routes/battle.log" 2>&1
grep -Ex 'battle: cases=[1-9][0-9]+ failures=0' "$out/routes/battle.log"
if [ -n "$mkdc" ]; then
    "$cc" "$@" -DDOTR_MODEL_DISC -c dreamcast/tests/model_startup.c -o "$out/disc.o"
    "$cc" "$@" -c src/system/szmem.c -o "$out/szmem.o"
    kos-cc -Wl,--gc-sections "$out/disc.o" "$out/game.o" "$out/szmem.o" "$out/resident.S.o" \
        "$out/ids.S.o" "$out/szmodel.c.o" "$out/szduel_state.c.o" "$out/rhmem.c.o" $extra -o "$out/guest.elf"
    "$mkdc" -N -n "DotRDC model startup" -e "$out/guest.elf" -o "$out/guest.cdi"
fi
