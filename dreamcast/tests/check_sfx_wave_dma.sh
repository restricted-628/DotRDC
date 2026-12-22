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
full=${3:-}
shared=${4:-}
set -- -std=gnu17 -ml -m4-single -Os -ffreestanding -fno-strict-aliasing -ffunction-sections -fdata-sections \
    -D_arch_dreamcast -D_arch_sub_pristine -Iinclude -I"$sdk/include" -I"$sdk/kernel/arch/dreamcast/include" \
    -I"$sdk/kernel/arch/dreamcast/sound" -I"$sdk/kernel/arch/dreamcast/sound/arm" \
    -DDOTR_DC_FLYCAST_CLOUD_SFX -DDOTR_DC_FLYCAST_BANK_REUSE -DDOTR_DC_FLYCAST_MONSTER_SFX \
    -DDOTR_DC_FLYCAST_MONSTER_SOURCE_CACHE -DDOTR_DC_FLYCAST_MONSTER_POOL
if [ "$shared" = --shared ]; then
    test "$full" = --full
    python3 -B dreamcast/tests/check_monster_sfx.py "$banks" "$out"
    set -- "$@" -DDOTR_DC_SHARED_MONSTER_SFX
fi
if [ "$full" = --full ]; then
    python3 -B - "$banks" "$out/catalog.bin" "$shared" <<'PY'
from pathlib import Path
import struct
import sys
sys.path.insert(0, "dreamcast")
from audio_inputs import sound_banks

root = Path(sys.argv[1])
sound_banks(root)
with Path(sys.argv[2]).open("xb") as out:
    for name in ["SYSTEM0", "CARD00", *(f"M{i:03}" for i in range(683))]:
        if name == "M000" and sys.argv[3] == "--shared":
            with (Path(sys.argv[2]).parent/"SFX/MONSTER.SFA").open("rb") as f:
                out.write(f.read(683*2048))
            break
        with (root / (name + ".SFB")).open("rb") as f:
            header = f.read(32)
            cues, samples = struct.unpack_from("<II", header, 8)
            out.write(header)
            out.write(f.read(8*cues + 16*samples))
PY
    "$cc" "$@" dreamcast/tests/sfx_catalog.c src/sdk/dreamcast/sfx_bank.c \
        src/sdk/dreamcast/sfx_voice.c -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections -lc -lgcc -o "$out/catalog.elf"
    "${cc%gcc}gdb" -nx -q -batch "$out/catalog.elf" -ex 'set endian little' -ex 'target sim' -ex load \
        -ex 'break *main' -ex 'break *catalogue_result' -ex run -ex 'set $r15=0x3ff000' \
        -ex "restore $out/catalog.bin binary 0x500000" -ex continue \
        -ex 'printf "banks=%u cues=%u samples=%u long=%u peak=%u failures=%u\n",*(unsigned*)&banks,*(unsigned*)&cues,*(unsigned*)&samples,*(unsigned*)&long_samples,*(unsigned*)&peak,*(unsigned*)&failures' >"$out/catalog.log" 2>&1
    grep -E '^banks=685 cues=8106 samples=7696 long=179 peak=[1-9][0-9]* failures=0$' "$out/catalog.log"
fi
"$cc" "$@" dreamcast/tests/sfx_wave_payload.c src/sdk/dreamcast/sfx_read.c src/sdk/dreamcast/sfx_bank.c \
    src/sdk/dreamcast/sfx_voice.c -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections -lc -lgcc -o "$out/test.elf"
cases="SYSTEM0 CARD00 M013 M035 M505"
if [ "$shared" = --shared ]; then cases="$cases M000 M682"; fi
for bank in $cases; do
    member=0
    case "$bank" in
        SYSTEM0) slot=0;;
        CARD00) slot=1;;
        *) member=${bank#M}; member=${member#0}; member=${member#0}; slot=$((2+member%2));;
    esac
    # restore takes an unquoted filename in this GDB; use a local fixed name.
    if [ ! -f "$out/$bank.bin" ]; then ln -s "$banks/$bank.SFB" "$out/$bank.bin"; fi
    "${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load \
        -ex 'break *main' -ex 'break *wave_payload_result' -ex run -ex 'set $r15=0x3ff000' \
        -ex "set *(unsigned *)&probe_slot=$slot" -ex "set *(unsigned *)&probe_member=$member" \
        -ex "restore $out/$bank.bin binary 0x500000" -ex continue \
        -ex 'printf "checks=%u failures=%u\n",*(unsigned*)&checks,*(unsigned*)&failures' >"$out/$bank.log" 2>&1
    printf '%s: ' "$bank"
    grep -E '^checks=[1-9][0-9]* failures=0$' "$out/$bank.log"
done
