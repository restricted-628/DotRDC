"""SH-4 tutorial budgets: count resident models, emit all corners of shown models."""
from pathlib import Path
import ctypes
import json
from hashlib import sha256
import sys
import tempfile

from check_starter_mesh import EXTENT, ROOT, run_mesh
from check_compact_monsters import directory
from storage.tools.compact_monsters import host_codec

# Inline plan indices, not card numbers: 0 and 21 have two roles.
CASES = {
    "1:38": [0,1,2,3],
    "1:42": [0,1,2,4],
    "1:49": [0,1,2,5],
    "1:50": [0,1,2,6],
    "1:57": [0,1,2,7],
    "1:5e": [0,1,2,8],
    "1:93": [0,1,14,11,12,13],
    "2:21": [15,1,10,18,19,8,3],
    "2:25": [15,1],
    "2:29": [15,1,10,18,19],
    "2:36": [15,1,20,21,22,23],
    "3:03": [0,16,2,4,12,24,19],
    "3:43": [0,16,10,10],
    "3:43-stress": [0,16,10,10,10],
    "3:ad": [0,16,26,28],
    "3:ba": [0,16,2,26],
}
# Lessons 1/2 source: 0x25 hides five without deleting them; 0x29 restores
# only the first three. Lesson 3 0x43 books three but opens two.
BOOKED = {"2:25": CASES["2:21"], "2:29": CASES["2:21"], "3:43": CASES["3:43-stress"]}


def check(sdk, practice, packed, cc):
    archive = practice/"files/DATA/MONSTER.AFS"
    with archive.open("rb") as f:
        _, catalog = directory(f)
    cooked = packed/"files/DATA/MONSTER.AFS"
    with cooked.open("rb") as f:
        _, extents = directory(f)
    changes = json.loads((packed/"compact-monsters.json").read_text())
    ordinals = {offset:i for i,(offset,_) in enumerate(catalog)}
    raw = (packed/"duel_actor_plan.inc").read_text()
    rows = list(EXTENT.finditer(raw.split("dotr_actor_extents[] = {")[1].split("};")[0]))
    models = raw.split("dotr_actor_plans[] = {")[1].split(".physical_id = ")[1:]
    wanted = sorted(set(i for case in CASES.values() for i in case))
    root = Path(tempfile.mkdtemp(prefix="board-lod-",dir=ROOT/"build/dreamcast"))
    print(root,flush=True)
    codec = host_codec(sdk, root)
    (root/"practice_actor_plan.inc").write_bytes((packed/"afs-recipes/practice_actor_plan.inc").read_bytes())
    receipts = {}
    for base in range(0,len(wanted),10):
        batch = wanted[base:base+10]
        out = root/str(base)
        out.mkdir()
        parts = ["#define BOARD_LOD_PROBE 1",
                 "static const unsigned model_indices[] = {" + ",".join(map(str,batch))+"};",
                 "static const unsigned body_offsets[][6] = {"]
        asm = [".section .data", ".balign 32", ".global _bodies", "_bodies:"]
        pos = 0
        for index in batch:
            offsets = []
            fields = models[index].split(".body = {")[1].split("}")[0].split(",")
            for j, field in enumerate(fields):
                if not field.strip().isdigit():
                    assert j == 5
                    continue
                off, _, stored = map(int, rows[int(field)].groups()[:3])
                offsets.append(pos)
                if j == 1 and str(ordinals[off]) in changes:
                    key = ordinals[off]
                    item = changes[str(key)]
                    addr, size = extents[key]
                    with cooked.open("rb") as f:
                        f.seek(addr)
                        data = f.read(size)
                    assert sha256(data).hexdigest() == item["sha256"]
                    buf = ctypes.create_string_buffer(item.get("decoded",item["original"]))
                    assert codec.LZ4_decompress_safe(data,buf,size,len(buf)) == len(buf)
                    poly = buf.raw
                    assert poly.endswith(b"BLOD") == ("lod" in item)
                    path = out/f"poly-{index}.bin"
                    path.write_bytes(poly)
                    asm.extend([f'.incbin "{path}"', ".balign 32"])
                    pos += (len(poly)+31)&~31
                else:
                    asm.append(f'.incbin "DATA/MONSTER.AFS", {off}, {stored}')
                    pos += stored
            parts.append("{"+",".join(map(str,offsets))+"},")
        parts.append("};")
        values = run_mesh(sdk,practice,cc,out,parts,asm,0,len(batch))
        for i,row in zip(batch,values,strict=True):
            assert row[0] == int(models[i].split(",")[0])
            receipts[i] = row[1:]
    summarize(receipts)


def frame_margin(actor_op, terrain_pt, histories):
    """Cross stage_packet_budget.c with the selected four-pass layout.

    These tutorial bindings emit opaque actor packets only. Reserve every
    byte of sorted (walls), ordered field (cards/FX) and UI. A negative
    margin describes an artificial overlap, not an observed game frame.
    """
    stage_op = 342528
    actor_room = 768*1024 - stage_op - max(0, terrain_pt - 32*1024)
    extra = 4096 + histories*(32 + 320*4*32) + 2*160
    total = stage_op + terrain_pt + actor_op + (112+80+32)*1024 + extra
    return actor_room - actor_op, 1052672 - total


def summarize(receipts):
    for label, indices in CASES.items():
        full,op,pt,tr,_ = map(sum,zip(*(receipts[i] for i in indices)))
        ram = sum(receipts[i][4] for i in BOOKED.get(label, indices))
        delta = max(receipts[i][0]-sum(receipts[i][1:4]) for i in indices)
        print(label, "full",full,"board",op+pt+tr,"op/pt/tr",op,pt,tr,
              "one near",op+pt+tr+delta,"extra RAM",ram)
        assert op+delta <= 768*1024 and pt <= 32*1024 and tr <= 112*1024
        assert not pt and not tr, "include new actor lists in frame_margin"
        margins = [frame_margin(op, n, 0) for n in (0, 32768, 32800, 156416, 183680)]
        assert min(margins[1]) >= 0
        print("  spare opaque / total:", margins, "two histories at 32K",
              frame_margin(op, 32768, 2), "one near at 32K", frame_margin(op+delta, 32768, 0))


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("enable assertions")
    check(*(Path(p).resolve() for p in sys.argv[1:4]),sys.argv[4])
