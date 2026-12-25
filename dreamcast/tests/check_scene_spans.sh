#!/bin/sh
# Run with the selected SDK/simulator, opening bundle and map-enabled compile directory.
set -eu
cd "$(dirname "$0")/../.."
: "${KOS_BASE:?select KOS SDK}"
bundle=$1
build=$2
out=$(mktemp -d build/dreamcast/scene-spans-XXXXXXXX)
echo "$out"
for section in b c campaign; do
    case "$section" in
        b) set -- -DTEST_MESH -DTEST_B; expected='226 bands=252' ;;
        c) set -- -DTEST_MESH; expected='23 bands=44' ;;
        campaign) set -- dreamcast/graphics/campaign_narration.c; expected='25 bands=100' ;; # includes bad hash
    esac
    sh-elf-gcc -ml -m4-single -ffreestanding -fno-strict-aliasing -std=gnu17 -fdata-sections -ffunction-sections \
      -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DREAMCAST_CAMPAIGN_OPENING -DDOTR_SCENE_BANKS \
      -DDOTR_DREAMCAST_CAMPAIGN_STARTER -DDOTR_DREAMCAST_CAMPAIGN_MAP -DDOTR_DREAMCAST_BATTLE_POOL \
      -Os -Wall -Wextra -Werror -D_arch_dreamcast -Iinclude -Idreamcast/graphics -Idreamcast/math \
      -Idreamcast/storage -I"$build" -I"$KOS_BASE/include" -I"$KOS_BASE/addons/include" \
      -I"$KOS_BASE/kernel/arch/dreamcast/include" -I"$KOS_BASE/addons/libOVL" \
      -isystem "$KOS_BASE/addons/libsh4zam/upstream/include" -Wa,-I"$build" -Wa,-I"$bundle/files" \
      -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$@" dreamcast/tests/scene_spans.c \
      -DDOTR_TEST_ASSET_HASHES -Idreamcast/tests/asset_checks dreamcast/tests/asset_checks/sha256.c \
      "$KOS_BASE/addons/lib/dreamcast/libOVL.a" -lc -lgcc -o "$out/$section.elf"
    sh-elf-gdb -nx -q -batch "$out/$section.elf" -ex 'set endian little' -ex 'target sim' -ex load \
      -ex 'break *main' -ex 'break *span_result' -ex run -ex 'set $r15=0x700000' -ex continue \
      -ex 'printf "checks=%u failures=%u first=%u requests=%u bands=%u bytes=%u\n",*(unsigned*)&checks,*(unsigned*)&failures,*(unsigned*)&first,*(unsigned*)&requests,*(unsigned*)&verified,*(unsigned*)&bytes' >"$out/$section.log" 2>&1
    grep -E "^checks=[1-9][0-9]* failures=0 first=0 requests=$expected " "$out/$section.log"
done
