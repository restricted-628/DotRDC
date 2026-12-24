#!/bin/sh
# Pass production main.o and szfile.o from the shared-window, SECTL.AFS build.
set -eu
: "${1:?pass main.o}" "${2:?pass szfile.o}"
cc=$(command -v "${3:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/world-resume-XXXXXXXX)
echo "$out"
"$cc" -ml -m4-single -Os -std=gnu17 -ffreestanding -ffunction-sections -fdata-sections \
    -Iinclude -DDOTR_SECTL_AFS dreamcast/tests/world_resume.c "$1" "$2" -nostdlib \
    -Wl,--wrap=SzFile_DoRequest,-e,_check_loop,-Ttext,0x1000,--gc-sections \
    -lc -lgcc -lnosys -o "$out/loop.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/loop.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *check_loop' -ex 'break *resume_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "checks=%u failures=%u first=%u\n",*(unsigned*)&checks,*(unsigned*)&failures,*(unsigned*)&first' \
    >"$out/check.log" 2>&1
grep -q 'in resume_result' "$out/check.log"
grep -E '^checks=[1-9][0-9]* failures=0 first=0$' "$out/check.log"
