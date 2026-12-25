#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select the KOS SDK}"
ovl="$KOS_BASE/addons/libOVL"
[ -d "$ovl" ] || ovl="$KOS_BASE/addons/libkosoverlay"
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/battle-transfer-XXXXXX)
set -- -ml -m4-single -std=gnu23 -Os -DNDEBUG -ffreestanding -D_arch_dreamcast \
    -ffunction-sections -fdata-sections -Iinclude -Idreamcast/storage -Idreamcast/graphics \
    -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" -I"$KOS_BASE/kernel/arch/dreamcast/include" -DDOTR_TEST_ASSET_HASHES -Idreamcast/tests/asset_checks -I"$ovl"
for f in dreamcast/tests/battle_texture_transfer.c dreamcast/graphics/battle_texture_transfer.c \
    dreamcast/storage/model_range.c "dreamcast/tests/asset_checks/sha256.c" \
    "$KOS_BASE/kernel/arch/dreamcast/hardware/pvr/pvr_texture.c" \
    "$KOS_BASE/kernel/arch/dreamcast/hardware/pvr/pvr_texture_layout.c"; do
    obj=$(basename "$(dirname "$f")")-$(basename "$f" .c)
    "$cc" "$@" -c "$f" -o "$out/$obj.o"
done
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/test.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/test.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *transfer_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "checks=%u errors=%u direct=%u palette=%u\n",*(unsigned*)&checks,*(unsigned*)&errors,*(unsigned*)&reads,*(unsigned*)&palette_reads' >"$out/check.log" 2>&1
grep -E '^checks=[1-9][0-9]* errors=0 direct=[1-9][0-9]* palette=[1-9][0-9]*$' "$out/check.log"
