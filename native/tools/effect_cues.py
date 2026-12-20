"""Read the one-shot cue schedules for the native tutorial effects."""
import struct
import sys
from pathlib import Path

MODULES = (34, 59, 500, 509, 513, 544, 555, 557, 601, 602, 603, 612, 613)


def read_cues(path):
    data = path.read_bytes()
    assert len(data) == 1000 * 2048
    cues = []
    for module in MODULES:
        for stamp, sample in struct.iter_unpack('<HH', data[module * 2048:(module + 1) * 2048]):
            phase = stamp & 15
            if phase == 15:
                break
            assert phase == 0
            cues.append((module, stamp >> 4, sample))
        else:
            raise ValueError(f'unterminated C{module:03} cue record')
    return cues


if __name__ == '__main__':
    source, destination = map(Path, sys.argv[1:])
    rows = ''.join(f' {{{module},{tick},{sample}}},\n' for module, tick, sample in read_cues(source))
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_text('/* Generated from retail SECTL.MRG. */\n'
                           'static const struct { unsigned short module,tick,sample; } effect_cues[] = {\n'
                           + rows + '};\n')
