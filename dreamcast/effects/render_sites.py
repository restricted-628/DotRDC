"""Inventory direct render relocations by retained overlay function (not game coverage)."""
import argparse
from collections import Counter
import csv
import hashlib
import json
from pathlib import Path
import re
import subprocess


SUBMIT = {"_ExSortPrim", "_ExSortPrim_Pipe"}
MATERIAL = {"_ExAssignAlpha", "_ExAssignClamp", "_ExAssignTexture", "_ExGetAlphaVal", "_ExFlushTexture"}
ORDER = {"_ExGetMyOT", "_ExSetAnchor", "_ExSortAnchor"}
FEEDBACK = {"_ExAssignFrameBuffer", "_ExFrameBuffer2Texture", "_ExFrameBuffer2Texture_Pipe", "_ExSortDispBlur", "_RhBase_GetUserGsAddress"}
TRACK = SUBMIT | MATERIAL | ORDER | FEEDBACK | {"_dotr_effect_scratchpad", "_dotr_overlay_projection_work"}

def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def sections(listing):
    current = None
    for line in listing.splitlines():
        header = re.fullmatch(r"RELOCATION RECORDS FOR \[(.+?)\]:", line)
        if header:
            current = header[1]
        else:
            reloc = re.fullmatch(r"\s*[0-9a-fA-F]+\s+R_SH_\w+\s+(\w+)(?:[+-]0x[0-9a-fA-F]+)?\s*", line)
            if current and reloc and reloc[1] in TRACK:
                yield current, reloc[1]

def shape_index(source):
    # Only map an actual definition in the documented shape's own block.
    result = {}
    chunks = re.split(r"(?m)^/\* shape ([bcm]\d{3}:[0-9a-fA-F]+)\b", source)
    for shape, body in zip(chunks[1::2], chunks[2::2]):
        matches = re.search(r"(?m)^(?:static\s+)?(?:s32|int|void|f32|u32)\s+(\w+)\s*\([^;{}]*?\)\s*\{", body.split("*/",1)[-1])
        if matches:
            fn = matches[1]
            if fn in result and result[fn] != shape:
                raise ValueError("ambiguous function: " + fn)
            result[fn] = shape
    return result

def inventory(root, audit, objects, objdump):
    rows = json.loads(audit.read_bytes())
    with (root/"config/modules.tsv").open() as f:
        names = {r["name"] for r in csv.DictReader(f,delimiter="\t")}
    if len(rows) != len(names) or {r["member"] for r in rows} != names:
        raise ValueError("audit does not match module inventory")
    entries = {}
    for start in range(0,len(rows),64):
        batch = rows[start:start+64]
        paths = [objects/(r["member"]+".o") for r in batch]
        for r,obj in zip(batch,paths):
            if digest(obj) != r["object_sha256"]: raise ValueError("wrong object: "+str(obj))
        listing = subprocess.check_output([objdump,"-r",*map(str,paths)],text=True)
        split = re.split(r"(?m)^(.+?):\s+file format elf32-shl\s*$",listing)
        if split[1::2] != list(map(str,paths)): raise ValueError("unexpected SH object listing")
        for r,body in zip(batch,split[2::2]):
            name = r["member"]
            file = root/"src/mod"/(name+".c")
            if digest(file) != r["source_sha256"]: raise ValueError("wrong source: "+name)
            by_fn = {}
            shapes = shape_index(file.read_text())
            for sec,symbol in sections(body):
                fn = sec.removeprefix(".text.")
                rec = by_fn.setdefault(sec, {"shape":shapes.get(fn), "relocations":Counter()})
                rec["relocations"][symbol] += 1
            entries[name] = by_fn
    return entries

if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    for arg in ("audit","objects","output"): parser.add_argument(arg,type=Path)
    parser.add_argument("--objdump",default="sh-elf-objdump")
    args=parser.parse_args()
    result=inventory(Path(__file__).resolve().parents[2],args.audit,args.objects,args.objdump)
    args.output.write_text(json.dumps(result,indent=2,sort_keys=True)+"\n")
