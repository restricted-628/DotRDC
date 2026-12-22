"""Generate a strong-link native catalogue from an effect_entries build.

Pending entries are intentionally referenced as well. A full link must
fail until they are implemented; a missing implementation is not a no-op.
"""
import argparse
import json
from pathlib import Path
import re


def emit(inventory, dest, *, metadata_only=False):
    rows = json.loads(inventory.read_text())
    names = sorted([*rows["generated"], *rows["pending"]])
    if len(names) != len(set(names)) or not all(re.fullmatch("[cbm][0-9]{3}", n) for n in names):
        raise ValueError("ambiguous or invalid module name")
    code = ['#include "dreamcast/effect_entry.h"']
    code.append("u16 AlternateCardIds[] = {")
    alternate = rows["alternate"]
    if len(alternate)!=854: raise ValueError("missing native card translation")
    code.extend(",".join(map(str,alternate[i:i+32])) + "," for i in range(0,len(alternate),32))
    code.append("};")
    for name in ("D_002CFBB0","D_002CFBC6","D_002CFBCF"):
        ty = "u8" if name=="D_002CFBCF" else "char"
        code.append(f"{ty} {name}[] = {{" + ",".join(map(str,rows["file_keys"][name]))+"};")
    if metadata_only:
        groups = rows["classes"]
        for i, group in enumerate(groups):
            code.append(f"static const u16 selector_{i}[] = {{")
            code.extend(",".join(map(str, group[j:j+32])) + "," for j in range(0,len(group),32))
            code.append("};")
        code.append("int dotr_effect_valid_selector(s32 group, s32 card) { switch (group) {")
        for i, group in enumerate(groups):
            code.append(f"case {i}: return (u32)card < {len(group)} && selector_{i}[card] != 0;")
        code.extend(["default: return 0;", "} }"])
        with dest.open("x") as f:
            f.write("\n".join(code) + "\n")
        return
    for name in names:
        code.append(f"extern s32 dotr_play_{name}(void *, s32);")
    for prefix in "cbm":
        # Sparse, named manifests only. Do not manufacture a default
        # function for unnamed ids or shorten the list to compiled entries.
        code.append(f"static const DotrEffectEntry entries_{prefix}[] = {{")
        code.append("    [0] = NULL," if prefix+"000" not in names else "")
        code.extend(f"    [{int(n[1:])}] = dotr_play_{n}," for n in names if n[0] == prefix)
        code.append("};")
    code.extend(["DotrEffectEntry dotr_find_named_effect(s32 group, s32 card) {",
                 "    switch (group) {"])
    for i, prefix in enumerate("cbm"):
        a = "entries_" + prefix
        code.append(f"    case {i}: return (u32)card < sizeof({a})/sizeof({a}[0]) ? {a}[card] : NULL;")
    code.extend(["    default: return NULL;", "    }", "}"])
    groups = rows["classes"]
    for i,prefix in enumerate("cbm"):
        code.append(f"static const u16 selector_{prefix}[] = {{")
        code.extend(",".join(map(str, groups[i][j:j+32])) + "," for j in range(0,len(groups[i]),32))
        code.append("};")
        code.append(f"static const u32 headers_{prefix}[][7] = {{")
        code.append("[0]={0}," if prefix+"000" not in names else "")
        for name in names:
            if name[0]==prefix:
                header=rows["headers"][name]
                if len(header)!=7 or not all(type(x) is int and 0<=x<=0xffffffff for x in header):
                    raise ValueError(f"invalid header for {name}")
                code.append(f"[{int(name[1:])}]={{" + ",".join(map(str,header)) + "},")
        code.append("};")
    code.append("static u16 selector(s32 group,s32 card) { switch(group) {")
    for i,prefix in enumerate("cbm"):
        code.append(f"case {i}: return (u32)card < {len(groups[i])} ? selector_{prefix}[card] : 0;")
    code.extend(["default: return 0; }}",
                 "int dotr_effect_valid_selector(s32 group,s32 card) { return selector(group,card)!=0; }",
                 "DotrEffectEntry dotr_effect_for_image(s32 group,s32 card,const void *image,int model) {",
                 "    const u8 *b=image; const u32 *expected; const char *letters=\"cbm\";",
                 "    if(!b || (u32)group>=3 || !selector(group,card)) return NULL;",
                 "    if(__builtin_memcmp(b,\"MWo3\",4) || b[32]!=letters[group] ||",
                 "       __builtin_memcmp(b+36,\".bin\",5)) return NULL;",
                 "    unsigned id=0; for(unsigned i=33;i<36;++i) {",
                 "        if((unsigned)(b[i]-'0')>=10) return NULL; id=id*10+b[i]-'0'; }",
                 "    DotrEffectEntry fn=dotr_find_named_effect(group,id);",
                 "    if(!fn || (!model && id!=(u32)card) || selector(group,id)!=selector(group,card)) return NULL;",
                 "    expected=group==0?headers_c[id]:group==1?headers_b[id]:headers_m[id];",
                 "    return __builtin_memcmp(b+4,expected,28)==0 ? fn : NULL;", "}"])
    with dest.open("x") as f:
        f.write("\n".join(code) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("inventory", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    emit(args.inventory, args.output)
