"""Build native battle-effect sampler inputs keyed by attacking monster and slot."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

from cook_practice import ELF, MONSTER
from monster_inventory import Iso, digest, extent, words
from rh2_surface import cook_surface, representation


def extract(path):
    images, bindings = {}, []
    archive = hashlib.sha256()
    stride = 1 << 20
    with path.open('rb') as source:
        iso = Iso(source)
        if digest(iso.read(*iso.find('SLUS_205.15'))) != ELF:
            raise ValueError('unexpected executable')
        lba, length = iso.find('DATA/MONSTER.MRG')
        if length != 683 * stride:
            raise ValueError('unexpected monster archive extent')
        for physical in range(683):
            data = iso.read(lba + physical * (stride // 2048), stride)
            archive.update(data)
            magic, flags, _, pos = words(data, 0, 4)
            if magic != 0x304852 or pos < 112:
                raise ValueError('unexpected model header')
            for clip in range(8):
                if flags & (1 << clip):
                    tag, size = words(data, pos, 2)
                    if tag != 0x1a544f4d or size < 28:
                        raise ValueError('unexpected motion')
                    extent(data, pos, size)
                    pos += size
            for bit in range(8, 19):
                if not flags & (1 << bit):
                    continue
                if bit in (8, 10):
                    extent(data, pos, 32768)
                    pos += 32768
                    continue
                tag, _, size = words(data, pos, 3)
                if tag != 0x324852 or size < 96:
                    raise ValueError('unexpected RH2')
                record = extent(data, pos, size)
                if bit != 9:
                    sha = digest(record)
                    if sha not in images:
                        images[sha] = bytes(record)
                    bindings.append((physical, bit - 11, sha))
                pos += size
    if archive.hexdigest() != MONSTER:
        raise ValueError('unexpected monster archive digest')
    return images, bindings

# Relative bit addresses inside one 8 KiB CT32 upload page, expressed in
# bytes (T8) or nibbles (T4) at the sampling end. Pages themselves are
# traversed using the *source* buffer stride, not the padded PVR width.
AXES = {
    19: ((4,8,16,2,32,64,128),(256,17,528,1024,2048,4096)),
    20: ((8,16,32,2,4,4096,8192),(512,33,1056,2048,64,128,256)),
}


def addresses(basis):
    table = [0]
    for bit in basis:
        table += [value ^ bit for value in table]
    return table


def padded_indices(record, w, h, tex0):
    """Decode the wide/non-power-of-two and four-bit category-5 surfaces."""
    psm = tex0 >> 20 & 63
    ax, ay = map(addresses, AXES[psm])
    ph = len(ay)
    stride = 64 * (tex0 >> 14 & 63)
    pw, height = 1 << (w - 1).bit_length(), 1 << (h - 1).bit_length()
    if not (0 < w <= stride and pw <= 1024 and 0 < h <= height <= 1024):
        raise ValueError('invalid texture extent')
    table, length = words(record, 16, 2)
    if length % 48 or length < 96:
        raise ValueError('invalid transfer table')
    extent(record, table, length)
    pages = []
    direct = None
    for at in range(table + 48, table + length, 48):
        packet, = words(record, at + 4, 1)
        blt, = struct.unpack_from('<Q', record, at + 32)
        shape = words(record, packet + 48, 2)
        mode = (blt >> 56 & 63, blt >> 48 & 63)
        if mode == (0, 1) and shape == (64, 32):
            pages.append(extent(record, packet + 96, 8192))
        elif mode == (19, stride // 64) and shape == (w, h) and length == 96 and psm == 19:
            direct = extent(record, packet + 96, w*h)
        else:
            raise ValueError('unsupported battle upload shape')
    cols = (stride + 127) // 128
    if direct is None and len(pages) != cols * ((h + ph - 1) // ph):
        raise ValueError('page coverage mismatch')
    side = min(pw, height)
    spread = [sum(((i >> k) & 1) << (2*k) for k in range(10)) for i in range(side)]
    pixels = bytearray(pw * height)
    valid_w = w if direct is not None else min(pw, cols * 128)
    valid_h = h if direct is not None else min(height, len(pages)//cols * ph)
    for y in range(valid_h):
        for x in range(valid_w):
            if direct is None:
                page = pages[(y // ph) * cols + x // 128]
                pos = ax[x % 128] ^ ay[y % ph]
                index = page[pos] if psm == 19 else (page[pos//2] >> (4*(pos%2))) & 15
            else:
                index = direct[y*w+x]
            to = (x//side + y//side)*side*side + 2*spread[x%side] + spread[y%side]
            pixels[to] = index
    return pixels, pw, height, valid_w, valid_h


def convert(record):
    tex0, = struct.unpack_from('<Q', record, 0x30)
    w, h = struct.unpack_from('<HH', record, 0x54)
    psm, cpsm = tex0 >> 20 & 63, tex0 >> 51 & 15
    if psm not in AXES or cpsm not in (0, 2) or tex0 >> 55 & 63:
        raise ValueError('unrecognized texture or palette sampling mode')
    if psm == 19 and not (w & (w-1) or h & (h-1)):
        data, layout, _ = cook_surface(record, w, h, False)
        valid = [w, h]
    else:
        pixels, pw, ph, vw, vh = padded_indices(record, w, h, tex0)
        valid = [vw, vh]
        count = 16 if psm == 20 else 256
        unit = 2 if cpsm == 2 else 4
        start, length = words(record, 24, 2)
        if length != 96 + unit*count:
            raise ValueError('incorrect palette extent')
        source = extent(record, start + 96, unit*count)
        colors = []
        for i in range(count):
            j = i if count == 16 else (i & ~24) | ((i & 8) << 1) | ((i & 16) >> 1)
            if cpsm == 2:
                v, = struct.unpack_from('<H', source, j*2)
                colors.append(struct.pack('<H', (v & 0x83e0) | ((v & 31)<<10) | ((v>>10)&31)))
            else:
                r,g,b,a = source[j*4:j*4+4]
                if a > 128:
                    raise ValueError('over-unity source alpha')
                colors.append(bytes((b,g,r,(a*255+64)//128)))
        decoded = b''.join(colors[i] for i in pixels)
        if cpsm == 2:
            data, layout = representation(decoded, pw, ph, False)
        else:
            if len(colors) != 256:
                raise ValueError('unsupported 32-bit small palette')
            data = bytes(pixels) + b''.join(colors)
            layout = dict(format='pal8-argb8888', width=pw, height=ph,
                          upload_bytes=len(pixels), palette_offset=len(pixels),
                          palette_bytes=1024, decoded_sha256=digest(decoded))
    result = {k: layout[k] for k in ('format','width','height','decoded_sha256',
                                       'index_base','sample_address_bias') if k in layout}
    result.update(authored=[w,h], uploaded=valid,
                  sampler=[1 << (tex0 >> 26 & 15), 1 << (tex0 >> 30 & 15)])
    cut = layout.get('palette_offset',len(data))
    return data[:cut], data[cut:], result


def make_pack(images, bindings):
    packed = bytearray()
    lookup, rows = {}, {}
    def store(data):
        sha = digest(data)
        if sha not in lookup:
            pos = len(packed)
            packed.extend(data)
            packed.extend(bytes(-len(packed) % 2048))
            bands = []
            for off in range(0, len(data), 32768):
                band = data[off:off+32768]
                bands.append(dict(offset=pos+off, bytes=len(band),
                                  stored=(len(band)+2047)//2048*2048, sha256=digest(band)))
            lookup[sha] = dict(offset=pos, bytes=len(data), stored=len(packed)-pos,
                               sha256=sha, bands=bands)
        return lookup[sha]
    for sha, record in sorted(images.items()):
        texture, palette, row = convert(record)
        row['texture'] = store(texture)
        if palette:
            row['palette'] = store(palette)
        rows[sha] = row
    return packed, dict(schema='dotrdc-model-effect-textures-v1', source=MONSTER,
        reader='DATA/BATLFX.PVR', bytes=len(packed), sha256=digest(packed),
        images=rows, bindings=bindings)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('iso', type=Path)
    parser.add_argument('output', type=Path, help='new private output directory')
    args = parser.parse_args()
    packed, manifest = make_pack(*extract(args.iso))
    args.output.mkdir(parents=True, exist_ok=False)
    (args.output/'DATA').mkdir()
    (args.output/manifest['reader']).write_bytes(packed)
    (args.output/'ranges.json').write_text(json.dumps(manifest,sort_keys=True,indent=2)+'\n')
    print(f"{len(manifest['bindings'])} model/slot bindings, {len(manifest['images'])} images, "
          f"{len(packed)} stored bytes, {manifest['sha256']}")
