#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/model-post-XXXXXX)
python3 -B -c 'from pathlib import Path; import sys; sys.path.insert(0,"dreamcast"); from resident_names import emit; emit(Path.cwd(),Path(sys.argv[1]))' "$out/dotr_resident_aliases.generated.h"
awk '/^\/\* shape b066:01E03BE0,/{take=1} take{print} take && /^}/{if ($0=="}") exit}' src/mod/b066.c > "$out/b066_gray.inc"
awk '/^\/\* shape b848:01E02190,/{take=1} /^\/\* shape b848:01E02240 /{last=1} take{print} last && /^#endif$/{exit}' src/mod/b848.c > "$out/b848_camera.inc"
"$cc" -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DREAMCAST_MODULE -Iinclude -I"$out" \
    -Isrc -ffunction-sections -fdata-sections -nostdlib -Wl,--gc-sections,-e,_main,-Ttext,0x1000 \
    dreamcast/tests/model_post_shot.c dreamcast/tests/model_post_b705.c -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *dotr_model_post_result' -ex run \
    -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "registrations=%u failures=%u\n", *(unsigned int*)&registrations, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -Fx 'registrations=5 failures=0' "$out/run.log"
