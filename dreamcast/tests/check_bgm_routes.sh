#!/bin/sh
# Pass a compile directory containing the full bgm_volumes.generated.h.
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select the game SDK}"
index=${1:?full ACX index directory}
cc=$(command -v "${2:-sh-elf-gcc}")
out=$(mktemp -d build/dreamcast/bgm-routes-XXXXXXXX)
set -- -ml -m4-single -Os -std=gnu17 -ffreestanding -ffunction-sections -fdata-sections \
    -fno-strict-aliasing -D_arch_dreamcast -D_arch_sub_pristine -D__DREAMCAST__ \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DC_ADX_BGM \
    -DDOTR_DC_BGM_CHECKED_RESTART -DDOTR_DC_SHARED_MEDIA_EXECUTOR \
    -DDOTR_DC_SFX_BANKS -DDOTR_DC_SFX_VOICES -Iinclude -Iinclude/dreamcast -Isrc -matomic-model=soft-gusa -I"$index" \
    -I"$KOS_BASE/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" \
    -I"$KOS_BASE/addons/libkosdec/libADX/include" -I"$KOS_BASE/addons/libkosdec/libACX/include" \
    -I"$KOS_BASE/addons/include"
"$cc" "$@" -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    -Wl,--defsym,_D_0034F6E8_2=_soundOutRelated,--wrap=dotr_bgm_fade,--wrap=dotr_bgm_stop \
    dreamcast/tests/bgm_routes.c src/game/szgame.c src/sound/szsound.c src/sound/sd.c \
    src/sound/sd_stream.c dreamcast/platform/kos_bgm.c -lgcc -o "$out/music.elf"
"$cc" "$@" -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    dreamcast/tests/bgm_refill.c -lgcc -o "$out/refill.elf"
"$cc" "$@" -DDOTR_BGM_LOOKAHEAD -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    dreamcast/tests/bgm_refill.c -lgcc -o "$out/lookahead.elf"
simulate() {
    "${cc%gcc}gdb" -nx -q -batch "$out/$1.elf" -ex 'set endian little' -ex 'target sim' -ex load \
        -ex 'break *main' -ex "break *$2" -ex run -ex 'set $r15=0xf0000' -ex continue \
        -ex 'printf "checks=%u failures=%u\n",*(unsigned*)&checks,*(unsigned*)&failures' >"$out/$1.log" 2>&1
    grep -Fx "checks=$3 failures=0" "$out/$1.log"
}
simulate music route_result 370
simulate refill refill_result 35
simulate lookahead refill_result 35
