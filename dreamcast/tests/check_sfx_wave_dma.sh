#!/bin/sh
# Pass a private SFB1/SFB2 directory; no disc, device or media playback.
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select the game SDK}"
banks=${1:?pass the absolute path of the cooked bank directory}
cc=$(command -v "${2:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/sfx-wave-XXXXXXXX)
sdk=$KOS_BASE
"$cc" -std=gnu17 -ml -m4-single -Os -ffreestanding -fno-strict-aliasing -ffunction-sections -fdata-sections \
    -D_arch_dreamcast -D_arch_sub_pristine -Iinclude -I"$sdk/include" -I"$sdk/kernel/arch/dreamcast/include" \
    -I"$sdk/kernel/arch/dreamcast/sound" -I"$sdk/kernel/arch/dreamcast/sound/arm" \
    -DDOTR_DC_FLYCAST_CLOUD_SFX -DDOTR_DC_FLYCAST_BANK_REUSE -DDOTR_DC_FLYCAST_MONSTER_SFX \
    -DDOTR_DC_FLYCAST_MONSTER_SOURCE_CACHE -DDOTR_DC_FLYCAST_MONSTER_POOL \
    dreamcast/tests/sfx_wave_payload.c src/sdk/dreamcast/sfx_read.c src/sdk/dreamcast/sfx_bank.c \
    src/sdk/dreamcast/sfx_voice.c -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections -lc -lgcc -o "$out/test.elf"
for bank in SYSTEM0 CARD00 M013 M035 M505; do
    case "$bank" in SYSTEM0) slot=0;; CARD00) slot=1;; *) slot=2;; esac
    # restore takes an unquoted filename in this GDB; use a local fixed name.
    ln -s "$banks/$bank.SFB" "$out/$bank.bin"
    "${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load \
        -ex 'break *main' -ex 'break *wave_payload_result' -ex run -ex 'set $r15=0x3ff000' \
        -ex "set *(unsigned *)&probe_slot=$slot" -ex "restore $out/$bank.bin binary 0x500000" -ex continue \
        -ex 'printf "checks=%u failures=%u\n",*(unsigned*)&checks,*(unsigned*)&failures' >"$out/$bank.log" 2>&1
    printf '%s: ' "$bank"
    grep -E '^checks=[1-9][0-9]* failures=0$' "$out/$bank.log"
done
