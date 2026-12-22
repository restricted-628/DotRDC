"""Cook indexed RH2 surfaces on the host, preserving their source CLUT precision."""
from functools import lru_cache
import struct
from monster_inventory import digest, extent, words


@lru_cache(maxsize=None)
def storage_order(width, height, direct=False):
    if any(n < 16 or n > 1024 or n & (n - 1) for n in (width, height)):
        raise ValueError("unsupported RH2 dimensions")
    paged = width % 128 == 0 and height % 64 == 0
    stride = 128 if paged else width
    side = min(width, height)
    spread = [sum(((i >> bit) & 1) << (2 * bit) for bit in range(10))
              for i in range(side)]
    order = [0] * (width * height)
    for y in range(height):
        for x in range(width):
            u, v = (x % 128, y % 64) if paged else (x, y)
            page = (y // 64 * (width // 128) + x // 128) * 8192 if paged else 0
            block = (v & ~15) * stride + (u & ~15) * 2
            column = (((v & ~3) // 2 + (v & 1)) & 7) * 2 * stride
            column += ((u + (((v + 2) // 4 & 1) * 4)) & 7) * 4
            byte = (v // 2 & 1) + (u // 4 & 2)
            square = (x // side + y // side) * side * side
            order[square + 2 * spread[x % side] + spread[y % side]] = y * width + x if direct else page + block + column + byte
    if sorted(order) != list(range(width * height)):
        raise ValueError("RH2 addressing is not a permutation")
    return order


def indexed_uploads(record, width, height):
    table, table_bytes = words(record, 0x10, 2)
    tex0, = struct.unpack_from('<Q', record, 0x30)
    tex_width = (tex0 >> 14) & 63
    pixels = bytearray()
    direct = None
    for entry in range(table + 48, table + table_bytes, 48):
        packet, = words(record, entry + 4, 1)
        bitblt, = struct.unpack_from('<Q', record, entry + 32)
        dpsm, stride = (bitblt >> 56) & 63, (bitblt >> 48) & 63
        width_in, height_in = words(record, packet + 48, 2)
        if dpsm == 19:
            # A narrow upright picture can occupy one left-hand rectangle in
            # each of several GS pages. The game advances the destination by
            # one page per packet. Padding between pages is never a source row.
            if (width_in != width or not 0 < width <= 128 or not 0 < height_in <= 64
                    or stride * 64 < width or tex_width * 64 < width
                    or (table_bytes > 96 and (height_in != 64 or tex_width // 2 != 1))):
                raise ValueError('unexpected direct indexed rectangle or stride')
            size = width_in * height_in
            direct = True
        elif (dpsm, stride, width_in, height_in) == (0, 1, 64, 32):
            size = 8192
            direct = False
        else:
            raise ValueError('unsupported indexed upload packet')
        pixels.extend(extent(record, packet + 96, size))
    if direct is None or len(pixels) != width * height:
        raise ValueError('upload does not cover the logical image')
    return bytes(pixels), direct


def twiddled_indices(record, width, height):
    pixels, direct = indexed_uploads(record, width, height)
    return bytes(pixels[i] for i in storage_order(width, height, direct))



def cook_surface(record, width, height, point_only):
    tex0, = struct.unpack_from('<Q', record, 0x30)
    psm, cpsm = (tex0 >> 20) & 63, (tex0 >> 51) & 15
    if psm != 19 or (tex0 >> 55) & 63 or cpsm not in (0, 2):
        raise ValueError('unsupported indexed surface or CLUT mode')
    if cpsm == 2:
        raw = raster(record, width, height)
        data, layout = representation(raw, width, height, point_only)
        return data, layout, all(raw[i] & 128 for i in range(1, len(raw), 2))

    # An ARGB8888 PVR palette keeps the authored RGB and every distinct GS
    # alpha step. Its 256 entries live in palette RAM, separately from VRAM.
    palette_at, packet_bytes = words(record, 0x18, 2)
    if packet_bytes != 96 + 1024:
        raise ValueError('invalid 32-bit palette transfer length')
    source = extent(record, palette_at + 96, 1024)
    palette = bytearray()
    for index in range(256):
        slot = (index & ~24) | ((index & 8) << 1) | ((index & 16) >> 1)
        r, g, b, a = source[4*slot:4*slot + 4]
        if a > 128:
            raise ValueError('palette uses over-unity GS alpha')
        palette.extend((b, g, r, (a * 255 + 64) // 128))
    indices = twiddled_indices(record, width, height)
    data = indices + palette
    layout = dict(format='pal8-argb8888', logical_width=width, logical_height=height,
        width=width, height=height, payload_bytes=len(data), upload_bytes=len(indices),
        palette_offset=len(indices), palette_bytes=len(palette), palette_banks=1,
        palette_format='argb8888', sector_bytes=(len(data)+2047)//2048*2048,
        decoded_sha256=digest(b''.join(palette[i*4:i*4+4] for i in indices)))
    return data, layout, all(palette[4*i+3] == 255 for i in set(indices))


def raster(record, width, height):
    palette_at, packet_bytes = words(record, 24, 2)
    if packet_bytes != 608:
        raise ValueError("invalid 16-bit palette transfer length")
    palette = struct.unpack('<256H', extent(record, palette_at + 96, 512))
    native = []
    for index in range(256):
        color = palette[(index & ~24) | ((index & 8) << 1) | ((index & 16) >> 1)]
        native.append(struct.pack('<H', (color & 0x83e0) | (color & 31) << 10 | (color >> 10 & 31)))
    return b''.join(native[i] for i in twiddled_indices(record, width, height))


def representation(raw, width, height, point_only):
    # In twiddle order each consecutive 8 bytes already has the hardware's
    # TL, BL, TR, BR ordering for a single ARGB1555 codebook vector.
    blocks = [raw[n:n+8] for n in range(0, len(raw), 8)]
    colors = sorted(set(struct.iter_unpack('<H', raw)))
    identity = digest(raw)
    options = []
    def add(name, data, entries, bias, w, h):
        options.append((dict(format=name, payload_bytes=len(data), codebook_entries=entries,
                             index_base=bias, sample_address_bias=-bias * 8, width=w, height=h,
                             upload_bytes=(len(data)+31)//32*32,
                             sector_bytes=(len(data)+2047)//2048*2048), data))

    def encode(name, vectors, samples, w, h):
        for entries in dict.fromkeys((256, (len(vectors)+3)//4*4)):
            base = 256 - entries
            ids = {block: base+i for i, block in enumerate(vectors)}
            indices = bytes(ids[block] for block in samples)
            book = b''.join(vectors).ljust(8*entries, b'\0')
            if b''.join(book[8*(i-base):8*(i-base+1)] for i in indices) != b''.join(samples):
                raise ValueError("VQ round trip")
            add(name, book+indices, entries, base, w, h)

    add("twiddled-argb1555", raw, 0, 0, width, height)
    vectors = sorted(set(blocks))
    if len(vectors) <= 256:
        encode("vq-argb1555", vectors, blocks, width, height)
    private_possible = len(colors) <= 256 and max(width, height) <= 512
    if point_only and private_possible:
        samples = [raw[i:i+2]*4 for i in range(0,len(raw),2)]
        encode("private-colour-vq", sorted(set(samples)), samples, width*2, height*2)
    desc, payload = min(options, key=lambda opt: (opt[0]['upload_bytes'], opt[0]['sector_bytes']))
    return payload, dict(**desc, decoded_sha256=identity, exact_vectors=len(vectors),
                         exact_colors=len(colors), private_point_only_eligible=point_only and private_possible,
                         candidates=[o for o,_ in options], logical_width=width, logical_height=height)
