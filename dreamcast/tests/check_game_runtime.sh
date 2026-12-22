#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/game-runtime-XXXXXX)
python3 -B - "$out" <<'PY'
from pathlib import Path
import os, sys
sys.path.insert(0,"dreamcast")
from resident_names import emit
out=Path(sys.argv[1])
emit(Path.cwd(),out/"dotr_resident_aliases.generated.h")
for mod,addr,xs,ys in (("c518","02910","03AA0","03AD0"),("c533","021A0","03AE0","03B10")):
    scope=os.environ.get("DOTR_GRID_SCOPE","entry")
    if scope=="module":
        pre="#include \"mod/"+mod+".c\"\n"
    elif scope=="entry":
        source=Path("src/mod/"+mod+".c").read_text()
        name="func_01E"+addr+"_"+mod
        start=source.rindex("/* shape ",0,source.index("} Xs_c518_01E02910;"))
        end=source.index("\n}",source.index("static s32 "+name+"(",start))+2
        pre='#include "common.h"\n'+source[start:end]+"\n"
    else:
        raise ValueError("DOTR_GRID_SCOPE must be entry or module")
    pre+=f"Xs_c518_01E02910 D_01E{xs}_{mod} = {{{{1,2,3,4,5,6,7,8,9,10}}}};\n"
    pre+=f"Ys_c518_01E02910 D_01E{ys}_{mod} = {{{{-1,-2,-3,-4,-5,-6}}}};\n"
    pre+=f"int test_{mod}(void *g,s32 flip,f32 scale) {{return func_01E{addr}_{mod}(g,flip,scale);}}\n"
    (out/(mod+".c")).write_text(pre)
PY
set -- -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -ffunction-sections -fdata-sections -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -Iinclude -Isrc
for mod in c518 c533; do
    "$cc" "$@" -DDOTR_DREAMCAST_MODULE -I"$out" -c "$out/$mod.c" -o "$out/$mod.o"
done
"$cc" "$@" -c src/sdk/dreamcast/game_runtime.c -o "$out/runtime.o"
"$cc" "$@" -c dreamcast/tests/game_runtime.c -o "$out/test.o"
"$cc" -ml -m4-single -nostdlib -Wl,-e,_main,-Ttext,0x1000,--gc-sections "$out"/*.o -lc -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' -ex load \
    -ex 'break *main' -ex 'break *dotr_runtime_result' -ex run -ex 'set $r15=0xf0000' -ex continue \
    -ex 'printf "checks=%u failures=%u\n", *(unsigned int*)&checks, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -Fx 'checks=913 failures=0' "$out/run.log"
