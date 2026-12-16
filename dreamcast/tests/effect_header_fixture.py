"""Package only original headers for the resident-dispatch SH-4 fixture."""
import csv
import hashlib
from pathlib import Path
import sys

assets, dest = map(Path,sys.argv[1:3])
with Path("config/modules.tsv").open() as f:
    rows = {r["name"]:r for r in csv.DictReader(f,delimiter="\t")}
lines=[]
def module(key):
    if assets.is_dir():
        return (assets/(key+".mwo")).read_bytes()
    # Also accept the original image. Read only the requested member,
    # retaining the same inventory hash gate as the extracted fixture.
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
    from disc_map import Iso
    row = rows[key]
    offset = int(row["offset"], 0)
    size = 128 + int(row["text"], 0) + int(row["data"], 0)
    with assets.open("rb") as f:
        iso = Iso(f)
        base, length = iso.find("DATA/" + row["mrg"])
        if offset % 2048 or offset + size > length:
            raise ValueError(key)
        return iso.read(base + offset // 2048, size)


for key in sys.argv[3:]:
    blob=module(key)
    if hashlib.sha1(blob).hexdigest()!=rows[key]["sha1"]: raise ValueError(key)
    lines.append(f"const unsigned char header_{key}[128]={{"+",".join(map(str,blob[:128]))+"};")
with dest.open("x") as f: f.write("\n".join(lines)+"\n")
