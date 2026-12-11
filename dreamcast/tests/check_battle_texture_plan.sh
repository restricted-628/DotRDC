#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
pack=$(cd "${1:?use the verified private battle texture pack directory}" && pwd)
cc=$(command -v "${2:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/battle-plan-XXXXXX)
for mode in all subset; do
    mkdir "$out/$mode"
    set --
    if [ "$mode" = subset ]; then set -- --model 0 --model 272 --model 682; fi
    python3 -B dreamcast/graphics/tools/battle_texture_plan.py "$pack" "$out/$mode/battle_texture_plan.inc" "$@"
    "$cc" -ml -m4-single -std=gnu17 -Os -ffreestanding -nostdlib -Wl,-e,_main,-Ttext,0x1000 \
        -I"$out/$mode" -Idreamcast/storage -Idreamcast/graphics dreamcast/tests/battle_texture_plan.c \
        -lgcc -o "$out/$mode/plan.elf"
    "${cc%gcc}gdb" -nx -q -batch "$out/$mode/plan.elf" -ex 'set endian little' -ex 'target sim' \
        -ex load -ex 'break *main' -ex 'break *plan_result' -ex run -ex 'set $r15=0xf0000' \
        -ex continue -ex 'printf "checks=%u errors=%u bindings=%u hash=%08x\n",*(unsigned*)&checks,*(unsigned*)&errors,*(unsigned*)&bindings,*(unsigned*)&lookup_hash' >"$out/$mode/check.log" 2>&1
    expected=$(python3 -B - "$pack/ranges.json" "$mode" <<'PY'
import json, sys
m = json.load(open(sys.argv[1]))
slots = {(p,s):m['images'][sha] for p,s,sha in m['bindings']
         if sys.argv[2]=='all' or p in (0,272,682)}
h = 2166136261
for p in range(683):
    for s in range(8):
        row = slots.get((p,s))
        values = [int(row is not None)]
        if row:
            values += [p,s,row['width'],row['height'],*row['authored'],*row['uploaded'],*row['sampler'],
                ['twiddled-argb1555','vq-argb1555','pal8-argb8888'].index(row['format']),row.get('index_base',0)]
            for b in row['texture']['bands']:
                values += [b['offset'],b['bytes'],b['stored']]
            if 'palette' in row: values += [row['palette']['offset']]
        for v in values: h = ((h ^ v)*16777619) & 0xffffffff
print(f"errors=0 bindings={len(slots)} hash={h:08x}")
PY
)
    grep -F "$expected" "$out/$mode/check.log"
done
