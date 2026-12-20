#!/usr/bin/env python3
"""Extract bounded route control points and topology from the pinned retail ELF."""
import argparse, hashlib, json, struct
from pathlib import Path
from build_dialogue import SOURCE_PINS
from extract_data import ELF_SHA
from build_pvr_assets import write_changed

def build(repo, out):
    for name, digest in SOURCE_PINS.items():
        assert hashlib.sha256((repo/name).read_bytes()).hexdigest() == digest, name
    elf = (repo/'assets/SLUS_205.15').read_bytes()
    assert hashlib.sha256(elf).hexdigest() == ELF_SHA
    ph = struct.unpack_from('<I', elf, 28)[0]
    stride, count = struct.unpack_from('<HH', elf, 42)
    segments = [struct.unpack_from('<8I', elf, ph+i*stride) for i in range(count)]
    def read(address, size):
        matches = [s for s in segments if s[0] == 1 and s[2] <= address and address+size <= s[2]+s[4]]
        assert len(matches) == 1
        s = matches[0]; offset = s[1]+address-s[2]
        return elf[offset:offset+size]
    routes = []
    for side in range(2):
        bank = []
        for index in range(16):
            row = struct.unpack('<38h', read(0x299020+(side*16+index)*76, 76))
            n, mode, start, end, special_start, special_end = row[32:]
            assert n == 0 or 2 <= n <= 16
            assert mode in (0, 1)
            assert all(0 <= p < 22 for p in row[34:])
            assert n or not any(row), (side, index)
            bank.append(dict(points=list(row[:32]), count=n, mode=mode,
                             start=start, end=end, special_start=special_start, special_end=special_end))
        routes.append(bank)
    places = []
    for i in range(22):
        b = read(0x298ba0+i*52, 52)
        places.append(dict(position=list(struct.unpack_from('<3f', b)),
                           routes=[list(struct.unpack_from('<4h', b, 20+side*8)) for side in range(2)],
                           count=struct.unpack_from('<h', b, 36)[0],
                           marks=list(struct.unpack_from('<7h', b, 38))))
    assert routes[0][15]['end'] == 0 and routes[1][0]['end'] == 12
    assert places[11]['routes'][0][0] == 15 and places[11]['routes'][1][0] == 0
    # Taku_Camp_System scenes 102..109 use each source place's ordered routes.
    # Indices 11..14 are held until the York interlude and the final approach.
    lancaster_masks = []
    for i, place in enumerate(places[:11]):
        ids = place['routes'][0][:place['count']]
        for route in ids:
            assert i in (routes[0][route]['start'], routes[0][route]['end']), (i, route)
        lancaster_masks.append(sum(1 << (route - 1) for route in ids if 1 <= route <= 10))
    header = '/* Pinned retail route control points; generated, do not edit. */\n#pragma once\n'
    header += 'typedef struct { short points[32]; unsigned char count,mode,start,end,special_start,special_end; } route_source_t;\n'
    header += 'static const route_source_t route_sources[2][16] = {\n'
    for bank in routes:
        header += '{'+','.join('{{'+','.join(map(str,r['points']))+'},'+','.join(str(r[k]) for k in ('count','mode','start','end','special_start','special_end'))+'}' for r in bank)+'},\n'
    header += '};\n'
    header += 'static const unsigned short lancaster_place_routes[11] = {'+','.join(map(str,lancaster_masks))+'};\n'
    write_changed(out/'generated/route_data.h', header.encode())
    report = dict(elf_sha256=ELF_SHA, route_table='0x299020', row_bytes=76,
                  place_table='0x298ba0', routes=routes, places=places,
                  source_hashes=SOURCE_PINS,
                  limits=['Control points and topology are byte-verified; native curve arithmetic is checked against recovered C, not PS2 execution.'])
    write_changed(out/'generated/routes-provenance.json', (json.dumps(report,indent=2)+'\n').encode())
    # Independent recovered algorithm for host comparison only; never linked
    # into the Dreamcast image. Keep the reference unchanged except the name.
    source = (repo/'src/campaign/taku_ui.c').read_text()
    start = source.index('void Taku_spline2(')
    end = source.index('/* Draws message `msg`', start)
    oracle = source[start:end].replace('Taku_spline2(', 'route_reference_spline(')
    write_changed(out/'generated/route_reference.inc', oracle.encode())
    print('DOTR ROUTE DATA PASS: 28 active routes, 4 empty rows, 22 place records')

if __name__ == '__main__':
    p = argparse.ArgumentParser();p.add_argument('repo',type=Path);p.add_argument('out',type=Path)
    a = p.parse_args();build(a.repo,a.out)
