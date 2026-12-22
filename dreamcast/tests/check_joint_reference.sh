#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
cc=$(command -v "${1:-sh-elf-gcc}")
mkdir -p build/dreamcast
out=$(mktemp -d build/dreamcast/joint-ref-XXXXXX)
python3 -B - "$out" <<'PY'
from pathlib import Path
import sys
sys.path.insert(0,"dreamcast")
from resident_names import emit
out = Path(sys.argv[1])
emit(Path.cwd(),out / "dotr_resident_aliases.generated.h")
model = Path("src/battle/szmodel.c").read_text()
effect = Path("src/battle/szeffect.c").read_text()
def body(s, start, fn):
    finish = s.index("\n}",s.index(fn,start)) + 2
    return s[start:finish]+"\n"
code = body(model,model.index("static inline s32 lSzModel_IsModelStandby(s32 index) {"),"lSzModel_IsModelStandby(")
code += body(model,model.rindex("typedef struct {",0,model.index("} Flags_001F2EC0;")), "s32 SzModel_GetRef(")
code += body(effect,effect.rindex("#ifdef DOTR_DREAMCAST",0,effect.index("s32 SzEffect_GetRef2(")), "s32 SzEffect_GetRef2(")
code += body(effect,effect.index("s32 SzEffect_GetModelPos2("),"s32 SzEffect_GetModelPos2(")
for name in ("SzEffect_GetFrom", "SzEffect_GetTarget"):
    start = effect.rindex("#ifdef DOTR_DREAMCAST",0,effect.index("s32 "+name+"("))
    code += body(effect,start,"s32 "+name+"(")
shfx = Path("src/effect_lib/shfx.c").read_text()
start = shfx.rindex("#ifdef DOTR_DREAMCAST",0,shfx.index("void ShFx_AdjustPoint("))
code += body(shfx,start,"void ShFx_AdjustPoint(")
scene = Path("src/mod/b537.c").read_text()
code += body(scene,scene.index("/* shape b537:01E013B0,"),"static void func_01E013B0_b537(")
code += scene[scene.index("/* shape b537:01E01BA0,"):scene.index("static s32 func_01E01BA0_b537(")]
code += scene[scene.index("/* shape b537:01E014C0,"):scene.index("/* shape b537:01E01BA0,")]
# Isolate the manager's actual update loop from the subsequent draw loop.
start = scene.index("    for (i = 0;",scene.index("    DOTR_SCENE_STEP(func_01E013B0_b537"))
end = scene.index("    func_001F5F90(",start)
code += "static void update_children(Scene_b537_01E01BA0 *g) { int i;\n"+scene[start:end]+"}\n"
(out / "reference_bodies.inc").write_text(code)
PY
"$cc" -ml -m4-single -Wa,--isa=sh4 -std=gnu17 -O0 -ffreestanding -fno-strict-aliasing \
    -DDOTR_DREAMCAST -DDOTR_DREAMCAST_GAME -DDOTR_DREAMCAST_MODULE -Iinclude -I"$out" \
    -nostdlib -Wl,-e,_main,-Ttext,0x1000 dreamcast/tests/joint_reference.c -lc -lgcc -o "$out/check.elf"
"${cc%gcc}gdb" -nx -q -batch "$out/check.elf" -ex 'set endian little' -ex 'target sim' \
    -ex load -ex 'break *main' -ex 'break *dotr_ref_result' -ex run -ex 'set $r15=0xf0000' \
    -ex continue -ex 'printf "checks=%u failures=%u\n", *(unsigned int*)&checks, *(unsigned int*)&failures' >"$out/run.log" 2>&1
grep -E '^checks=[1-9][0-9]+ failures=0$' "$out/run.log"
