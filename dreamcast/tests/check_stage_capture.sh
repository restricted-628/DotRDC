#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?original NTSC-U ELF}
cc=$(command -v "${2:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/stage-capture-XXXXXXXX)
echo "$out"
python3 -B dreamcast/resident_data.py "$elf" "$out/resident.S"
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
"$cc" -ml -m4-single -c "$out/resident.S" -o "$out/data.o"
set -- -ml -m4-single -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc -I"$out" -ffunction-sections -fdata-sections
for mode in native legacy; do
    if [ "$mode" = legacy ]; then set -- "$@" -DDOTR_DC_LEGACY_SCREEN_TEST; fi
    "$cc" "$@" -c src/battle/szbattle.c -o "$out/$mode.o"
    "${cc%gcc}objcopy" --weaken-symbol=_lSzBattle_DrawFakeShadow \
        --weaken-symbol=_lSzBattle_DrawFakeMirror "$out/$mode.o" "$out/$mode-test.o"
    "$cc" "$@" -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
        dreamcast/tests/stage_capture.c "$out/$mode-test.o" "$out/data.o" -lc -lgcc -o "$out/$mode.elf"
    "${cc%gcc}gdb" -nx -q -batch "$out/$mode.elf" -ex 'set endian little' -ex 'target sim' -ex load \
        -ex 'break *main' -ex 'break *stage_result' -ex run -ex 'set $r15=0x3f0000' -ex continue \
        -ex 'printf "checks=%u errors=%u draws=%u digest=%u\n", *(unsigned*)&checks, *(unsigned*)&errors, *(unsigned*)&draws, *(unsigned*)&digest' >"$out/$mode.log" 2>&1
    grep -E '^checks=[1-9][0-9]* errors=0 draws=[1-9][0-9]* digest=' "$out/$mode.log"
done
test "$(sed -n 's/^checks=.* draws=//p' "$out/native.log")" = "$(sed -n 's/^checks=.* draws=//p' "$out/legacy.log")"
# Keep just the original water routine visible beside its native counterpart.
"${cc%gcc}objcopy" -G _lSzBattle_DrawFakeMirror "$out/legacy.o" "$out/sea.o"
"$cc" "$@" -UDOTR_DC_LEGACY_SCREEN_TEST -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    dreamcast/tests/battle_mirror.c src/render/ex3d_clip.c "$out/native.o" "$out/sea.o" "$out/data.o" \
    -lc -lgcc -o "$out/mirror.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/mirror.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *mirror_result' -ex run -ex 'set $r15=0x3f0000' -ex continue \
    -ex 'printf "mirror: checks=%u errors=%u first=%u visible=%u\n", *(unsigned*)&checks, *(unsigned*)&errors, *(unsigned*)&first, *(unsigned*)&visible' >"$out/mirror.log" 2>&1
grep -E '^mirror: checks=[1-9][0-9]* errors=0 first=0 visible=232$' "$out/mirror.log"
