#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../../.."
: "${ZIG:?Pass the Zig compiler used for 32-bit host fixtures}"
: "${SDK:?Pass the accepted KOS checkout}"
: "${CROSS:?Pass the SH-4 compiler prefix}"
original_iso="${1:?Pass the original ISO or campaign gallery asset directory}"
out="${2:?Pass the private evidence output folder}"
mkdir -p "$out/host-headers/arch"
# The fixture supplies device/VFS observations. Omit only the SH-4 timer
# header's target-only register and IRQ definitions from the host build.
cat > "$out/host-headers/arch/timer.h" <<'HEADER'
#include <stdint.h>
uint64_t timer_us_gettime64(void);
HEADER
newlib="$(cd "$(dirname "${CROSS}gcc")/../sh-elf/include" && pwd)"
case_dir=dreamcast/storage/tests
entry=gallery_queue_test
units=(src/system/szfile.c dreamcast/platform/kos_disc.c dreamcast/storage/gallery_window.c
    dreamcast/storage/gallery_queue.c "$case_dir/gallery_queue_test.c" "$case_dir/gallery_queue_transport_test.c")
if [[ ${3:-} == --native || ${3:-} == --join ]]; then
    entry=gallery_native_queue_test
    units+=("$case_dir/gallery_native_queue_test.c")
    python3 -B dreamcast/storage/tools/admit_gallery_rows.py "$original_iso/ranges.json" \
        "$original_iso/PICTURE.VQ" "$out/gallery_native_fixture.h"
    if [[ $3 == --join ]]; then
        entry=gallery_texture_join_test
        hardware="$SDK/kernel/arch/dreamcast/hardware/pvr"
        graphics="$hardware"
        if [[ -d "$SDK/addons/libPVR/src" ]]; then graphics="$SDK/addons/libPVR/src"; fi
        units+=(dreamcast/graphics/gallery_texture.c dreamcast/storage/gallery_texture_source.c
            "$case_dir/gallery_texture_join_test.c" "$hardware/pvr_mem_reservation.c"
            "$hardware/pvr_texture_layout.c" "$hardware/pvr_texture_reservation.c"
            "$graphics/pvr_texture_residency.c")
    fi
fi
inc=(-Iinclude -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -D_arch_dreamcast -D_arch_sub_pristine
    -I"$SDK/kernel/arch/dreamcast/include" -I"$SDK/include" -I"$SDK/addons/include")
if [[ $entry != gallery_queue_test ]]; then
    inc+=(-I"$out" -DDOTR_GALLERY_NATIVE_TEST -DDOTR_TEST_ASSET_HASHES)
fi
wasm=(-target wasm32-freestanding -std=gnu17 -O1 -ffreestanding
    -fno-strict-aliasing -ffunction-sections -fdata-sections -Wno-pointer-integer-compare
    -D__IEEE_LITTLE_ENDIAN -isystem "$newlib")
objects=()
for file in "${units[@]}"; do
    name="$(basename "$file" .c)"
    "$ZIG" cc "${wasm[@]}" -I"$out/host-headers" "${inc[@]}" -c "$file" -o "$out/$name.wasm.o"
    objects+=("$out/$name.wasm.o")
    "${CROSS}gcc" -m4-single -ml -std=gnu17 -O2 -ffreestanding -fno-strict-aliasing \
        -ffunction-sections -fdata-sections "${inc[@]}" -c "$file" -o "$out/$name.o"
done
"$ZIG" wasm-ld --no-entry --gc-sections --allow-undefined --export="$entry" \
    "${objects[@]}" -o "$out/gallery-queue.wasm"
if [[ $entry != gallery_queue_test ]]; then
    asset="$original_iso/PICTURE.VQ"
    "${NODE:-node}" "$case_dir/gallery_queue_host.cjs" "$out/gallery-queue.wasm" \
        "$asset" 0 "$(wc -c < "$asset")" "$entry"
else
lba="$(python3 -B - "$original_iso" <<'PY'
from pathlib import Path
import hashlib, sys
sys.path.insert(0, str(Path('dreamcast').resolve()))
from disc_map import Iso
with open(sys.argv[1], 'rb') as f:
    iso = Iso(f)
    elf = iso.find('SLUS_205.15')
    assert hashlib.sha1(iso.read(*elf)).hexdigest() == 'bee9fc13d12ab2818822d905d820320fc6427f23'
    lba, size = iso.find('DATA/PICTURE.MRG')
    assert size == 16054272
    print(lba)
PY
)"
"${NODE:-node}" "$case_dir/gallery_queue_host.cjs" "$out/gallery-queue.wasm" "$original_iso" "$lba"
fi
target=("$out/szfile.o" "$out/kos_disc.o" "$out/gallery_window.o" "$out/gallery_queue.o")
if [[ $entry == gallery_texture_join_test ]]; then
    target+=("$out/gallery_texture_source.o" "$out/gallery_texture.o" "$out/pvr_mem_reservation.o"
        "$out/pvr_texture_layout.o" "$out/pvr_texture_reservation.o" "$out/pvr_texture_residency.o")
fi
"${CROSS}ld" -EL -r "${target[@]}" -o "$out/gallery-queue.sh4.o"
"${CROSS}size" "$out/gallery-queue.sh4.o"
