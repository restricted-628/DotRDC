"""Preflight the NTSC-U monster source for a native cooker. Writes metadata only."""
import argparse
from collections import Counter, defaultdict
import hashlib
import json
import math
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from disc_map import Iso
from effect_entries import image_reader


def digest(data):
    return hashlib.sha256(data).hexdigest()


def extent(data, start, length):
    if not 0 <= start <= len(data) - length or length < 0:
        raise ValueError(f"span {start:#x}+{length:#x} exceeds {len(data):#x}")
    return memoryview(data)[start:start + length]


def words(data, offset, count):
    return struct.unpack('<' + 'I' * count, extent(data, offset, count * 4))


def texture_table(body, h):
    table = extent(body, h[14], h[15])
    count, binding_offset = words(table, 0, 2)
    extent(table, 16, count*16)
    extent(table, binding_offset, count*8)
    textures = []
    bindings = set()
    for i in range(count):
        address, second, third, fourth = words(table, 16+i*16, 4)
        size, offsets = words(table, binding_offset+i*8, 2)
        if not address and not size:
            continue
        record = extent(body, address, words(body, address+8, 1)[0])
        if bytes(record[:4]) != b'RH2\0':
            raise ValueError(f"texture {i} identity")
        palette, _, pixels = words(record, 24, 3)
        width,height = struct.unpack('<HH',extent(record,0x54,4))
        extent(record, palette+0x60, 512)
        pixel_bytes = width*height
        if not pixel_bytes or not (width <= 2048 and height <= 2048):
            raise ValueError(f"texture {i} dimensions")
        extent(record, pixels, pixel_bytes + ((pixel_bytes+8191)//8192)*0x60)
        fields = words(table, offsets, size)
        if bindings.intersection(fields) or len(fields)!=len(set(fields)):
            raise ValueError(f"texture {i} duplicate binding")
        bindings.update(fields)
        textures.append(dict(index=i, bytes=len(record), sha256=digest(record),
                             width=width,height=height,aux=[second,third,fourth],
                             bindings=list(fields)))
    return textures,bindings


def geometry(body, h, index, bindings):
    section = index // 2 - 1
    cmds = extent(body, h[index], h[index+1])
    refs = extent(body, h[index+2], h[index+3])
    if not cmds:
        return {}
    cursor = (words(cmds, 4, 1)[0] & 0xfffffff) if index == 6 else 0
    if cursor > len(cmds) or cursor % 16:
        raise ValueError("stream start")
    types = Counter()
    while cursor < len(cmds):
        tag, ref, _, vif = words(cmds, cursor, 4)
        size = 16
        if tag == 0x10000008 and ((section<<28) | (cursor+0x70)) not in bindings:
            raise ValueError(f"unbound material at {cursor:#x}")
        if tag in (0x10000008, 0x10000003, 0x10000000):
            size += (tag & 65535) * 16
            extent(cmds, cursor, size)
            if tag == 0x10000003:
                alpha = struct.unpack_from('<f',cmds,cursor+16+7*4)[0]
                if not math.isfinite(alpha) or not 0 <= alpha <= 128:
                    raise ValueError(f"material alpha at {cursor:#x}")
            types[f"inline_{tag & 65535}"] += 1
        elif tag >> 28 == 3:
            if vif:
                if ref >> 28 != section or vif >> 24 != 0x6c or ref & 15:
                    raise ValueError(f"joint ref {ref:#x}/{vif:#x} at {cursor:#x}")
                types["joint_ref"] += 1
            else:
                if ref >> 28 != section + 1:
                    raise ValueError(f"geometry ref section {ref >> 28}")
                data = extent(refs, ref & 0xfffffff, (tag & 65535)*16)
                at = 0
                while at < len(data):
                    if words(data, at, 1)[0] == 0:
                        at += 4
                        continue
                    _, flags, prim, regs = words(data, at, 4)
                    count = flags & 32767
                    forms = (0x301e4000,0x30164000) if index == 6 else (0x303e4000,0x30364000)
                    if prim | 0x40000 not in forms or not 3 <= count <= 256:
                        raise ValueError(f"strip {prim:#x} count {count} at {cursor:#x}/{at:#x}")
                    weighted = bool(regs & 32768)
                    types["weighted_strip" if weighted else "rigid_strip"] += 1
                    at += 20 if weighted else 24
                    if weighted:
                        for _ in range(count):
                            weights, = struct.unpack('<H', extent(data, at+4, 2))
                            if not 1 <= weights <= 16:
                                raise ValueError(f"influences {weights}")
                            at += 6 + 18*weights
                    else:
                        at += count*18
                    at = (at+3) & ~3
                    if flags & 32768:
                        at += 4
                    if at > len(data):
                        raise ValueError("strip exceeds referenced span")
        else:
            raise ValueError(f"DMA tag {tag:#010x} at {cursor:#x}")
        cursor += size
    return dict(types)


def motions(slot, h):
    offset = h[3]
    records = []
    for i in range(8):
        if not h[1] & (1 << i):
            continue
        magic, size, _, _, nodes, data, extra = words(slot, offset, 7)
        if magic != 0x1a544f4d or size < 28:
            raise ValueError(f"motion {i} magic {magic:#x}, size {size}")
        payload = extent(slot, offset, size)
        table, frames, kind = words(payload, data, 3)
        record = dict(index=i, offset=offset, size=size, sha256=digest(payload),
                      nodes=nodes, frames=frames, kind=kind)
        records.append(record)
        if kind & 63 not in (3, 7) or frames < 2 or extra >= size:
            record['issue'] = "motion header variant"
        else:
            channels = 3 if kind & 4 else 2
            try:
                extent(payload, table, nodes * channels * 8)
                for node in range(nodes):
                    fields = words(payload, table + node*channels*8, channels*2)
                    for ch in range(channels):
                        ptr, count = fields[ch], fields[ch+channels]
                        if ptr:
                            extent(payload, ptr, count*16)
                            if not count:
                                raise ValueError("empty present channel")
            except ValueError as exc:
                record['issue'] = str(exc)
        offset += size
    return records


def inspect(iso_path, manifest):
    rows = []
    with iso_path.open('rb') as source:
        iso = Iso(source)
        exe = iso.read(*iso.find('SLUS_205.15'))
        if digest(exe) != manifest['exe_sha256']:
            raise ValueError("executable identity")
        lookup = struct.unpack('<854H', image_reader(exe)(0x2cd8a0,854*2))
        ids = defaultdict(list)
        unmapped = []
        for card, value in enumerate(lookup):
            selected = 0x29f if card == 0x2e1 else value
            if selected >= 683 or (value == 0x29f and card != 0x2e1):
                unmapped.append(dict(card=card, table_value=value))
            else:
                ids[selected].append(card)
        lba, length = iso.find('DATA/MONSTER.MRG')
        stride = 1 << 20
        if length != 683*stride or len(manifest['slots']) != 683:
            raise ValueError("archive extent or manifest count")
        for slot, expected in enumerate(manifest['slots']):
            data = iso.read(lba + slot*(stride//2048),stride)
            h = words(data,0,28)
            body = extent(data,0,h[3])
            if (h[0] != 0x304852 or h[3] < 112 or slot != expected['source_slot']
                    or digest(body) != expected['declared_payload_sha256']):
                raise ValueError(f"slot {slot} identity")
            row = dict(slot=slot, cards=ids[slot], model_hash=digest(body),
                       model_bytes=len(body), slot_hash=digest(data), issues=[], streams={})
            try:
                row['textures'],bindings = texture_table(body,h)
                if any(any(t['aux']) for t in row['textures']):
                    row['issues'].append("auxiliary texture descriptor requires native binding")
            except ValueError as exc:
                row['issues'].append(str(exc))
                bindings=set()
            for idx in (6,10):
                try:
                    row['streams'][str(idx)] = geometry(body,h,idx,bindings)
                except ValueError as exc:
                    row['issues'].append(f"stream {idx}: {exc}")
            try:
                row['motions'] = motions(data,h)
                for m in row['motions']:
                    if 'issue' in m:
                        row['issues'].append(f"motion {m['index']}: {m['issue']}")
            except ValueError as exc:
                row['issues'].append(str(exc))
            rows.append(row)
    return dict(slots=rows, unmapped_cards=unmapped, cooked=0,
                scope="Source identity, two geometry stream grammars and motion extents. Material bindings, skeleton/normal semantics, textures and output parity remain separate cooker gates.")


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('iso','manifest','out'):
        parser.add_argument(name, type=Path)
    parser.add_argument('--require-cooked', action='store_true')
    args = parser.parse_args()
    result=inspect(args.iso,json.loads(args.manifest.read_text()))
    args.out.write_text(json.dumps(result,separators=(',',':'))+'\n')
    rows=result['slots']
    print(f"{len(rows)} source slots; {sum(bool(r['issues']) for r in rows)} with unresolved bindings or stream/motion issues; "
          f"{sum(len(r['cards']) for r in rows)} mapped selector inputs; cooked {result['cooked']}")
    if args.require_cooked and result['cooked'] != sum(bool(r['cards']) for r in rows):
        sys.exit("native model inventory incomplete")
