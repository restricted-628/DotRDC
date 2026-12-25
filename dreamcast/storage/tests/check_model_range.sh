#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../../.."
: "${ZIG:?Pass the Zig compiler used for 32-bit host fixtures}"
: "${SDK:?Pass the accepted KOS checkout}"
ovl="$SDK/addons/libOVL"
[ -d "$ovl" ] || ovl="$SDK/addons/libkosoverlay"
: "${CROSS:?Pass the SH-4 compiler prefix}"
sample="$(cd "${1:?Pass the Graphics specimen directory}" && pwd)"
mkdir -p "${2:?Pass the private evidence output directory}"
out="$(cd "$2" && pwd)"
case_dir=dreamcast/storage/tests
newlib="$(cd "$(dirname "${CROSS}gcc")/../sh-elf/include" && pwd)"
mkdir -p "$out/host-headers/arch"
cat > "$out/host-headers/arch/timer.h" <<'HEADER'
#include <stdint.h>
uint64_t timer_us_gettime64(void);
HEADER
python3 -B dreamcast/storage/tools/admit_model_ranges.py "$sample/ranges.json" \
    "$sample/MODEL.BIN" "$out/model_ranges_fixture.h"
inc=(-Iinclude -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -D_arch_dreamcast -D_arch_sub_pristine
    -I"$SDK/kernel/arch/dreamcast/include" -I"$SDK/include" -I"$SDK/addons/include"
    -DDOTR_TEST_ASSET_HASHES -Idreamcast/tests/asset_checks -I"$ovl" -I"$out" -DDOTR_MODEL_RANGE_TEST)
wasm=(-target wasm32-freestanding -std=gnu17 -O1 -ffreestanding
    -fno-strict-aliasing -ffunction-sections -fdata-sections -Wno-pointer-integer-compare
    -D__IEEE_LITTLE_ENDIAN -isystem "$newlib")
units=(src/system/szfile.c dreamcast/platform/kos_disc.c dreamcast/storage/model_range.c
    "dreamcast/tests/asset_checks/sha256.c")
objects=()
for file in "${units[@]}" "$case_dir/gallery_queue_test.c" \
    "$case_dir/gallery_queue_transport_test.c" "$case_dir/model_range_test.c"; do
    name="$(basename "$file" .c)"
    "$ZIG" cc "${wasm[@]}" -I"$out/host-headers" "${inc[@]}" -c "$file" -o "$out/$name.wasm.o"
    objects+=("$out/$name.wasm.o")
done
"$ZIG" wasm-ld --no-entry --gc-sections --allow-undefined --export=model_range_test \
    "${objects[@]}" -o "$out/model-range.wasm"
"${NODE:-node}" "$case_dir/gallery_queue_host.cjs" "$out/model-range.wasm" \
    "$sample/MODEL.BIN" 0 "$(wc -c < "$sample/MODEL.BIN")"
objects=()
for file in "${units[@]}"; do
    name="$(basename "$file" .c)"
    "${CROSS}gcc" -m4-single -ml -std=gnu17 -O2 -ffreestanding -fno-strict-aliasing \
        -ffunction-sections -fdata-sections -fstack-usage "${inc[@]}" -c "$file" -o "$out/$name.o"
    objects+=("$out/$name.o")
done
"${CROSS}ld" -EL -r "${objects[@]}" -o "$out/model-range.sh4.o"
"${CROSS}size" "$out/model_range.o" "$out/sha256.o" "$out/model-range.sh4.o"
