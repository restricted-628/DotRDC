#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?original ELF}; cc=$(command -v "${2:-sh-elf-gcc}"); mkdc=${3:-}
out=$(mktemp -d build/dreamcast/duel-startup-XXXXXX); echo "$out"
python3 -B - "$elf" "$out" <<'PY'
import sys
from pathlib import Path
sys.path.insert(0,'dreamcast')
from resident_data import emit
from resident_names import emit as names
elf,out=map(Path,sys.argv[1:]);emit(elf,out/'resident.S');names(Path.cwd(),out/'dotr_resident_aliases.generated.h')
PY
set -- -ml -m4-single -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc -I"$out"
objs=""
for f in "$out/resident.S" src/duel/szduel_main.c src/duel/szduel_act.c src/battle/szbattle.c \
    src/duel/szduel_map.c src/duel/szduel_board.c src/duel/szduel_unit.c src/duel/szduel_state.c \
    src/ai/talogic.c src/tutorial/tatuto.c src/battle/szmodel.c src/render/rhmem.c src/render/ex3d.c; do
    o="$out/$(basename "$f").o"; "$cc" "$@" -c "$f" -o "$o"; objs="$objs $o"
done
"$cc" "$@" -c dreamcast/tests/duel_startup.c -o "$out/test.o"
# The cold call passes newDuel=0. Calls belonging to new-duel setup and
# the tutorial path are not providers in this test: any call fails it.
wrap=""
for fn in SzData_GetCurrentDeck SzData_GetLeader SzDuel_DelUnit SzDuel_InitMapColor \
    SzDuel_AddUnit SzDuel_SetUnitCtlRateM SzDuel_SetUnitCtlModeM SzData_GetCardNo \
    SzGame_GetMenuNum SzDuel_AddDeck SzDuel_SetDeck SzData_SetOption \
    SzSound_TransferSEGrp SzData_GetData SzMem_Free TaTuto_InitTutorial \
    SzEffect_SetFogColorForMonster SzEffect_SetFogColorForDuel SzEffect_SetFogParamZForMonster \
    SzEffect_SetFogParamZForDuel SzEffect_SetFogParamYForMonster SzEffect_SetFogParamYForDuel \
    SzEffect_SetStraightLightForMonster SzEffect_SetStraightLightForDuel SzEffect_SetPointLightForMonster \
    SzEffect_SetPointLightForDuel SzEffect_SetIntensityForMonster SzEffect_SetIntensityForDuel \
    SzEffect_SetBlackOutForMonster SzEffect_SetBlackOutForDuel; do
    wrap="$wrap -Wl,--wrap,$fn,--defsym,___wrap_$fn=_unexpected"
done
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections,--wrap,printf $wrap "$out/test.o" $objs -lc -lgcc -o "$out/sim.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/sim.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *duel_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/sim.log" 2>&1
grep -Ex 'cases=[1-9][0-9]+ failures=0' "$out/sim.log"
if [ -n "$mkdc" ]; then
    "$cc" "$@" -DDOTR_DUEL_DISC -c dreamcast/tests/duel_startup.c -o "$out/disc.o"
    kos-cc -Wl,--gc-sections $wrap "$out/disc.o" $objs -o "$out/guest.elf"
    "$mkdc" -N -n "DotRDC duel startup" -e "$out/guest.elf" -o "$out/guest.cdi"
fi
