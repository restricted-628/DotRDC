#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
elf=${1:?retail NTSC-U executable}; cc=$(command -v "${2:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/slot-mode-XXXXXX); echo "$out"
python3 -B dreamcast/resident_data.py "$elf" "$out/resident.S"
"$cc" -ml -m4-single -c "$out/resident.S" -o "$out/resident.o"
# Independent expected order from the original 20-byte records, not the
# generated native table or C bitfields. Choose a seed for every ordered index.
python3 -B - "$elf" <<'PY' > "$out/fever_cases.h"
import hashlib, struct, sys
from pathlib import Path
sys.path.insert(0, 'dreamcast')
from effect_entries import image_reader
raw = image_reader(Path(sys.argv[1]).read_bytes())(0x2bf080, 854 * 20)
fixed = {87, 83, 699, 715, 702, 700, 733, 811}
eligible = [i for i in range(854) if i != 0x29f and i not in fixed and raw[20*i + 11] & 0x40]
if hashlib.sha256(struct.pack('<22H', *eligible)).hexdigest() != 'bac24faf6dba7033629c33c613b3c2f87c09881489e1ffad4b1e18eff2b22b0b':
    raise ValueError('unexpected retail fever award order')
def step(state):
    return (state * 0x5851f42d4c957f2d + 1) % (1 << 64)
seeds = {}
for seed in range(1000):
    state = step(seed)
    index = ((state >> 32) & 0x7fffffff) % len(eligible)
    seeds.setdefault(index, (seed, eligible[index], (step(state) >> 32) & 0x7fffffff))
    if len(seeds) == len(eligible):
        break
print('static const unsigned fever_cases[][3] = {')
for i in range(len(eligible)):
    print('{%u,%u,%u},' % seeds[i])
print('};')
PY
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -fkeep-static-functions -fdiagnostics-color=never -Werror=return-local-addr -Werror=overflow \
    -DDOTR_DREAMCAST -Iinclude -Isrc -ffunction-sections -fdata-sections
for f in src/battle/szeffect.c src/effect_lib/shfx.c src/rules/ta_util.c src/duel/szduel_board.c src/render/exprim.c \
    src/sdk/dreamcast/numeric.c src/sdk/dreamcast/game_runtime.c; do
    case $f in src/sdk/*) game=;; *) game=-DDOTR_DREAMCAST_GAME;; esac
    "$cc" "$@" $game -I"$out" -c "$f" -o "$out/$(basename "$f").o"
done
for variant in native legacy; do
    extra=
    if [ "$variant" = legacy ]; then extra=-DDOTR_TEST_REELS_REFERENCE; fi
    for f in src/game/shslot.c dreamcast/tests/slot_mode.c; do
        "$cc" "$@" -DDOTR_DREAMCAST_GAME $extra -I"$out" -c "$f" -o "$out/$(basename "$f").o"
    done
    if [ "$variant" = native ]; then
        "${cc%gcc}nm" "$out/shslot.c.o" >"$out/native.symbols"
        grep -q ' T _dotr_slot_capture$' "$out/native.symbols"
        if grep -E ' _(ShSlot_Draw|ExAssign|ExSort|SzText_|RhBase_|RhText_|slotPacket)' "$out/native.symbols"; then exit 1; fi
    fi
    "$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections,--wrap=ExSortPrim_Pipe \
        "$out"/*.o -lm -lc -lgcc -o "$out/$variant.elf"
    "${cc%gcc}gdb" -nx -q -batch "$out/$variant.elf" -ex 'set endian little' -ex 'target sim' -ex load \
        -ex 'break *main' -ex 'break *slot_mode_result' -ex run -ex 'set $r15=0x3f0000' -ex continue \
        -ex 'printf "checks=%u failures=%u first_bad=%u frames=%u packets=%u trace=%u\n", *(unsigned int*)&checks, *(unsigned int*)&failures, *(unsigned int*)&first_bad, *(unsigned int*)&frames, *(unsigned int*)&packets, *(unsigned int*)&trace' >"$out/$variant.log" 2>&1
    grep -Ex 'checks=[1-9][0-9]* failures=0 first_bad=0 frames=[1-9][0-9]* packets=[0-9]+ trace=[0-9]+' "$out/$variant.log"
done
test "$(grep '^checks=' "$out/native.log" | cut -d' ' -f4,6)" = "$(grep '^checks=' "$out/legacy.log" | cut -d' ' -f4,6)"
