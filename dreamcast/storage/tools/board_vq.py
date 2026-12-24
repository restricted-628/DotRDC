"""Cook board-only VQ wherever an eligible surface saves at least one sector."""
import ctypes as c
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

PATH = "DATA/BOARDVQ.BIN"
TOOLS = Path(__file__).resolve().parent
GAME = TOOLS.parents[2]


def sector(n):
    return (n+2047) & ~2047


def sources(work, recipes, headers):
    folder = recipes/"afs-recipes"
    actors = recipes/"files/DATA/ACTORS.BIN"
    exe = work/"list"
    subprocess.run(["cc", "-std=c11", "-I", folder, "-I", headers,
                    "-I", GAME/"include", "-I", GAME/"dreamcast/storage",
                    "-I", GAME/"dreamcast/graphics", TOOLS/"board_surfaces.c", "-o", exe], check=True)
    catalog = (folder/"data_afs.generated.h").read_text()
    table = re.search(r'"DATA/MONSTER.AFS".*?, ids(\d+),', catalog)[1]
    ids = list(map(int, catalog.split(f"ids{table}[] = {{")[1].split("};")[0].split(",")))
    files = {"actors": actors, "palette": headers/"files/UI/PRACPAL.PVR",
             "monster": recipes/"files/DATA/MONSTER.AFS"}
    rows = defaultdict(dict)
    for line in subprocess.check_output([exe, actors], text=True).splitlines():
        p,i,w,h,frames,graded,kind,offset,n,stored,digest = line.split()
        p,i,w,h,frames,graded,offset,n,stored = map(int,(p,i,w,h,frames,graded,offset,n,stored))
        if kind == "monster":
            with files[kind].open("rb") as stream:
                stream.seek(8+8*ids[(offset>>16)&32767])
                start, length = struct.unpack("<II", stream.read(8))
                offset = (offset & 65535)*2048
                if offset+n > length:
                    raise ValueError("board texture outside AFS member")
                offset += start
        row = (stored, w, h, frames, graded, files[kind], offset, n, digest)
        if rows[p].setdefault(i,row) != row or not 0 <= i < 15:
            raise ValueError(f"conflicting actor identity {p}:{i}")
    if set(rows) != set(range(683)):
        raise ValueError("incomplete board catalog")
    return rows


def select(rows):
    selected, budgets = {}, {}
    for p, images in sorted(rows.items()):
        total = sum(r[0] for r in images.values())
        # The reservation is per surface, not a fixed allocation per monster.
        # Count both frames and sector padding. Never recompress an existing
        # book, quantize graded alpha, or change a close-up's source.
        for i, (stored,w,h,frames,graded,_,_,n,_) in images.items():
            if not graded and n == w*h*frames*2:
                saved = stored-sector(frames*(2048+w*h//4))
                if saved > 0:
                    total -= saved
                    selected[p*16+i] = images[i]
        budgets[p] = total
    return selected, budgets


def encode(lib, row):
    _,w,h,frames,_,file,offset,n,digest = row
    with file.open("rb") as stream:
        stream.seek(offset)
        raw = stream.read(n)
    if len(raw) != n or sha256(raw).hexdigest() != digest:
        raise ValueError(f"invalid board source at {file.name}:{offset}")
    size = 2048+w*h//4
    payload = c.create_string_buffer(frames*size)
    error = peak = 0
    for j in range(frames):
        sse, high = c.c_uint(), c.c_uint()
        if lib.board_vq(raw[j*w*h*2:], w*h//4, c.byref(payload,j*size), c.byref(sse), c.byref(high)):
            raise ValueError("board VQ failed")
        error += sse.value
        peak = max(peak, high.value)
    return payload.raw, error, peak


def write_index(dest, receipt, budgets, size):
    # Distinct actors are the worst case: repeated bookings share immutable
    # surfaces. Do not discount any sharing between different physical IDs.
    largest = sorted(budgets, key=lambda k: (-budgets[k], k))[:12]
    worst = sum(budgets[p] for p in largest)
    if worst > 1120*1024:
        raise ValueError(f"twelve board actors exceed texture budget: {worst}")
    lines = [f"enum {{ BOARD_VQ_BYTES = {size}, BOARD_WORST_BYTES = {worst} }};",
             "#ifdef DOTR_BOARD_BUDGET_TEST",
             "static const uint16_t board_largest[] = {" + ",".join(map(str,largest)) + "};",
             "#endif", "static const uint16_t board_keys[] = {"]
    keys = sorted(receipt)
    for i in range(0,len(keys),16):
        lines.append(",".join(map(str,keys[i:i+16]))+",")
    lines.extend(["};","static const dotr_model_extent_t board_images[] = {"])
    for key in keys:
        offset,n,digest,_,_ = receipt[key]
        values = ",".join(map(str,bytes.fromhex(digest)))
        lines.append(f"    {{{offset},{n},{sector(n)},{{{values}}}}},")
    lines.append("};")
    (dest/"board_vq.inc").write_text("\n".join(lines)+"\n")


def cook(sdk, recipes, headers, dest):
    if sys.byteorder != "little":
        raise ValueError("board VQ requires little-endian host")
    target = dest/"files"/PATH
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        selected, budgets = select(sources(work, recipes, headers))
        vq = sdk/"addons/libVQ"
        subprocess.run(["cc", "-O3", "-std=c11", "-shared", "-fPIC", "-I", vq,
                        TOOLS/"board_vq.c", vq/"vq.c", "-lm", "-o", work/"vq.so"], check=True)
        lib = c.CDLL(str(work/"vq.so"))
        lib.board_vq.argtypes = [c.c_char_p,c.c_uint,c.c_void_p,c.POINTER(c.c_uint),c.POINTER(c.c_uint)]
        receipt = {}
        with target.open("xb") as out, ThreadPoolExecutor(max_workers=4) as pool:
            jobs = {}
            for key,row in sorted(selected.items()):
                identity = (row[-1], row[3])
                if identity not in jobs:
                    jobs[identity] = pool.submit(encode,lib,row)
            seen = {}
            for key,row in sorted(selected.items()):
                identity = (row[-1], row[3])
                if identity not in seen:
                    data,sse,peak = jobs[identity].result()
                    seen[identity] = (out.tell(),len(data),sha256(data).hexdigest(),sse,peak)
                    out.write(data)
                    out.write(bytes(sector(len(data))-len(data)))
                receipt[key] = seen[identity]
            size = out.tell()
    (dest/"board-vq.json").write_text(json.dumps(dict(budgets=budgets,records=receipt))+"\n")
    write_index(dest,receipt,budgets,size)
    return target
