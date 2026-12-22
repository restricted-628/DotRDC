"""Check the real (not a test main) Dreamcast ELF and report its stock-RAM fit."""
import argparse
import json
from pathlib import Path
import re
import struct
import subprocess


def audit(elf, nm):
    data = elf.read_bytes()
    if data[:7] != b'\x7fELF\x01\x01\x01' or struct.unpack_from('<HH', data, 16) != (2, 42):
        raise ValueError('expected a little-endian SuperH executable')
    entry, phoff = struct.unpack_from('<II', data, 24)
    stride, n = struct.unpack_from('<HH', data, 42)
    segments = [struct.unpack_from('<8I', data, phoff + i * stride) for i in range(n)]
    segments = [p for p in segments if p[0] == 1]
    if not any(p[6] & 1 and p[2] <= entry < p[2] + p[4] for p in segments):
        raise ValueError('entry not in file-backed executable segment')
    if subprocess.check_output([nm, '-u', elf]).strip():
        raise ValueError('unresolved symbols')
    names = {line.split()[-1] for line in subprocess.check_output(
        [nm, '-g', '--defined-only', elf], text=True).splitlines() if line.strip()}
    required = {'_main', '_Main_Init', '_Main_Loop', '_SzGame_PlayMovieNo', '_dotr_movie_play_id',
                '_dotr_display_movie_open', '_kosdec_tm2x_open_disc_async',
                '_kosdec_tm2x_poll', '_kosdec_tm2x_close', '_kosdec_tm2x_disc_close',
                '_kosdec_dk4_decode'}
    if not names & {'_kosdec_tm2x_create', '_kosdec_tm2x_create_strided'}:
        raise ValueError('missing TM2X constructor')
    if any(n.startswith('_kosdec_sfd_') for n in names):
        raise ValueError('SFD unexpectedly linked')
    if required - names:
        raise ValueError(f'missing game/movie path: {sorted(required - names)}')
    if {'_movie_play', '_RhBase_ResetGsEnv'} & names:
        raise ValueError('PS2 movie path unexpectedly linked')
    overlays = sum(bool(re.fullmatch(r'_dotr_play_[bcm]\d{3}', s)) for s in names)
    if overlays != 762:
        raise ValueError(f'expected 762 overlay entries, got {overlays}')
    # Include BSS and linker alignment gaps, not non-loadable debug sections.
    lo = min(p[2] for p in segments)
    hi = max(p[2] + p[5] for p in segments)
    result = dict(entry=hex(entry), undefined=0, overlay_entries=overlays,
                first_load=hex(lo), end_exclusive=hex(hi), load_span_bytes=hi-lo,
                fits_stock_ram=lo >= 0x8c000000 and hi <= 0x8d000000)
    link_map = elf.with_suffix('.map')
    if link_map.is_file():
        # Only count placed input sections inside output .text. The map also
        # has a discarded section list with many of the same object names.
        in_text = False
        overlay_text = 0
        for line in link_map.read_text().splitlines():
            if line.startswith('.'):
                in_text = line.split()[0] == '.text'
            if in_text:
                row = re.search(r'0x[0-9a-f]+\s+0x([0-9a-f]+)\s+\S*/src/mod/[bcm]\d{3}\.o$', line)
                if row:
                    overlay_text += int(row[1], 16)
        result['resident_overlay_text_bytes'] = overlay_text
    return result


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('elf', type=Path)
    p.add_argument('--nm', default='sh-elf-nm')
    args = p.parse_args()
    print(json.dumps(audit(args.elf, args.nm), indent=2))
