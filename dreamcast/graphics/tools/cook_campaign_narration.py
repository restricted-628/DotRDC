"""Cook the five retail campaign narration illustrations for native PVR sampling."""
import argparse
import json
from pathlib import Path
import struct

from monster_inventory import digest, extent, words
from rh2_surface import indexed_uploads, storage_order

SOURCE_SHA256 = 'dff07c9e66f0665e2b451c816a43bfab74d77f5427ce76af947e26c14825b20e'
DISC_PATH = 'UI/CAMNARR.PVR'
HEIGHT = 256
BAND_BYTES = 32768
# In the original Taku_Camp_2D draw order.
PLATES = (
    (20, 4341424, 100784, 384, 0x2010000625318000),
    (22, 4509648, 67440, 256, 0x2010000621310000),
    (19, 4273984, 67440, 256, 0x2010000621310000),
    (18, 4139856, 134128, 512, 0x2010000625320000),
    (21, 4442208, 67440, 256, 0x2010000621310000),
)


def decode_image(record, width):
    palette_at, packet_bytes = words(record, 24, 2)
    if packet_bytes != 608:
        raise ValueError('unexpected PSMCT16 palette transfer')
    source = struct.unpack('<256H', extent(record, palette_at + 96, 512))
    palette = []
    for i in range(256):
        color = source[(i & ~24) | ((i & 8) << 1) | ((i & 16) >> 1)]
        palette.append((color & 0x83e0) | (color & 31) << 10 | (color >> 10 & 31))

    packed, direct = indexed_uploads(record, width, HEIGHT)
    if direct:
        raise ValueError('unexpected direct plate upload')
    gs_page = storage_order(128, 64)
    linear_page = storage_order(128, 64, True)
    image = [0] * (width * HEIGHT)
    for page_y in range(0, HEIGHT, 64):
        for page_x in range(0, width, 128):
            source_base = (page_y // 64 * (width // 128) + page_x // 128) * 8192
            for gs, linear in zip(gs_page, linear_page):
                x = page_x + linear % 128
                y = page_y + linear // 128
                image[y * width + x] = palette[packed[source_base + gs]]
    return image


def cook(source):
    if digest(source) != SOURCE_SHA256:
        raise ValueError('unexpected TEXEVE archive')
    package = bytearray()
    plates = []
    for source_id, offset, length, width, tex0 in PLATES:
        record = extent(source, offset, length)
        runtime_tex0, _, tex1 = struct.unpack_from('<3Q', record, 0x30)
        if (runtime_tex0, tex1) != (tex0, 0x60):
            raise ValueError(f'unexpected narration sampler for category 8 ID {source_id}')
        image = decode_image(record, width)
        surfaces = []
        # Taku_Prim_Set_GT4 overrides the archived TEX1 to point sampling.
        # The 384-wide plate can use two exact power-of-two surfaces.
        for x, texture_width in ((0, 256), (256, 128)) if width == 384 else ((0, width),):
            order = storage_order(texture_width, HEIGHT, True)
            pixels = (image[(i // texture_width) * width + x + i % texture_width]
                      for i in order)
            payload = struct.pack(f'<{texture_width * HEIGHT}H', *pixels)
            bands = []
            for start in range(0, len(payload), BAND_BYTES):
                band = payload[start:start + BAND_BYTES]
                bands.append(dict(offset=len(package), destination_offset=start,
                                  bytes=len(band), sha256=digest(band)))
                package.extend(band)
            surfaces.append(dict(x=x, width=texture_width, bytes=len(payload),
                                 sha256=digest(payload), bands=bands))
        plates.append(dict(source_id=source_id, source_offset=offset, source_bytes=length,
                           source_sha256=digest(record), source_width=width,
                           height=HEIGHT, surfaces=surfaces))
    return package, dict(path='/cd/' + DISC_PATH, bytes=len(package), sha256=digest(package),
                         source_sha256=SOURCE_SHA256, format='twiddled-argb1555',
                         filter='point', plates=plates)


def ranges_header(info):
    surfaces = []
    reads = []
    for plate, row in enumerate(info['plates']):
        for surface in row['surfaces']:
            index = len(surfaces)
            surfaces.append(f'    {{{surface["width"]}, {surface["x"]}, {plate}}},')
            for band in surface['bands']:
                sha = ', '.join(f'0x{byte:02x}' for byte in bytes.fromhex(band['sha256']))
                reads.append(f'    {{{{{band["offset"]}, {band["bytes"]}, {band["bytes"]}, '
                             f'{{{sha}}}}}, {band["destination_offset"]}, {index}}},')
    return '\n'.join([f'enum {{ NARRATION_PACKAGE_BYTES = {info["bytes"]} }};',
                      'static const narration_surface_plan_t surfaces[] = {', *surfaces, '};',
                      'static const narration_read_plan_t reads[] = {', *reads, '};', ''])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('texeve', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    package, info = cook(args.texeve.read_bytes())
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / Path(DISC_PATH).name).write_bytes(package)
    (args.output / 'narration-ranges.json').write_text(json.dumps(info, indent=2) + '\n')
    (args.output / 'campaign_narration_ranges.inc').write_text(ranges_header(info))
    print(f'{info["sha256"]}  {info["path"]} ({info["bytes"]} bytes)')


if __name__ == '__main__':
    main()
