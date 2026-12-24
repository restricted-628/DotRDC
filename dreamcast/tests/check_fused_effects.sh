#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?source the matching SDK first}"
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/fused-effects-XXXXXXXX)
echo "$out"
extra=
cases=133
case "${1:-}" in
    --ftrv) extra="src/sdk/dreamcast/vu0_vectors src/sdk/dreamcast/numeric"; cases=4502 ;;
    "") ;;
    *) echo "usage: $0 [--ftrv]" >&2; exit 2 ;;
esac
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -Os -ffp-contract=off -fwrapv \
    -ffreestanding -fno-strict-aliasing -ffunction-sections -fdata-sections \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DC_FUSED_TRS -DNDEBUG \
    -Iinclude -Isrc -isystem "$KOS_BASE/addons/libsh4zam/upstream/include"
if [ -n "$extra" ]; then set -- "$@" -DDOTR_TEST_FTRV; fi
for f in $extra src/render/dotr_model_placement src/effect_lib/objlib src/effect_lib/lk \
         src/render/rhgeom src/render/rhmath dreamcast/tests/fused_effects; do
    # Keep the reference multiplication in the test scalar. Select the
    # shipping geometry and phase providers in the real callers only.
    math=
    if [ -n "$extra" ]; then
        case "$f" in
            src/render/*|src/sdk/dreamcast/vu0_vectors) math=-DDOTR_DC_SHZ_GEOMETRY ;;
            src/sdk/dreamcast/numeric) math=-DDOTR_DC_SHZ_TRIG ;;
        esac
    fi
    sh-elf-gcc "$@" $math -fstack-usage -c "$f.c" -o "$out/${f##*/}.o"
done
sh-elf-objdump -d "$out/dotr_model_placement.o" >"$out/disasm"
grep -q 'fsca' "$out/disasm"
grep -q 'ftrv' "$out/disasm"
if [ -n "$extra" ]; then
    sh-elf-gcc -ml -m4-single -nostdlib -Wl,-e,ftrv_start,-Ttext,0x1000,--gc-sections \
        "$out"/*.o -lc -lgcc -o "$out/check.elf"
    sh-elf-run "$out/check.elf"
    echo "cases=$cases failures=0"
    exit 0
fi
sh-elf-gcc -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections \
    "$out"/*.o -lc -lgcc -o "$out/check.elf"
sh-elf-gdb -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *effect_result' -ex run \
    -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "cases=%u failures=%u\n", *(unsigned int*)&cases, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -Fx "cases=$cases failures=0" "$out/run.log" || {
    tail -12 "$out/run.log" >&2
    exit 1
}
