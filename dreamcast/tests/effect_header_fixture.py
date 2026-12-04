"""Package only original headers for the resident-dispatch SH-4 fixture."""
import csv
import hashlib
from pathlib import Path
import sys

assets, dest = map(Path,sys.argv[1:3])
with Path("config/modules.tsv").open() as f:
    rows = {r["name"]:r for r in csv.DictReader(f,delimiter="\t")}
lines=[]
for key in sys.argv[3:]:
    blob=(assets/(key+".mwo")).read_bytes()
    if hashlib.sha1(blob).hexdigest()!=rows[key]["sha1"]: raise ValueError(key)
    lines.append(f"const unsigned char header_{key}[128]={{"+",".join(map(str,blob[:128]))+"};")
with dest.open("x") as f: f.write("\n".join(lines)+"\n")
