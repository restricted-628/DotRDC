"""Verify the native probe's slot/offset fingerprint against the owner's disc."""
import argparse
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from disc_map import Iso
from effect_entries import image_reader


def check(disc):
    iso = Iso(disc)
    span = image_reader(iso.read(*iso.find('SLUS_205.15')))
    lba, size = iso.find('DATA/MODEL.MRG')
    def words(addr, n):
        return struct.unpack(f'<{n}I', span(addr, n * 4))
    starts = words(0x292a50, 40)
    members, fingerprint = 0, 2166136261
    for i, (p, first, n) in enumerate(zip(words(0x292e80,39), words(0x292ca0,39),
                                           words(0x292de0,39))):
        for j, off in enumerate(words(p, n)):
            pos = starts[i] + off
            if not starts[i] <= pos <= starts[i+1]-4 or starts[i+1] > size:
                raise ValueError(f'member outside request {i}:{j}')
            disc.seek(2048*lba + pos)
            if disc.read(4) != b'RH0\0':
                raise ValueError(f'missing model at {i}:{j}')
            for value in (first+j, pos):
                fingerprint = ((fingerprint ^ value) * 16777619) & 0xffffffff
            members += 1
    if (members, fingerprint) != (255, 0xae0b5203):
        raise ValueError(f'unexpected model manifest: {members}, {fingerprint:08x}')
    print(f'39 merged model requests, {members} RH0 headers, fingerprint {fingerprint:08x}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('disc', type=Path)
    with parser.parse_args().disc.open('rb') as f:
        check(f)
