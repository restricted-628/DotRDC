"""Match each SH-4 private renderer binding to that overlay's retail MIPS code."""
import argparse
from collections import Counter
import csv
import hashlib
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[2]


def check(modules):
    with (ROOT / 'config/modules.tsv').open() as f:
        rows = {r['name']: r for r in csv.DictReader(f, delimiter='\t')}
    counts = Counter()
    for p in sorted((ROOT / 'src/mod').glob('*.c')):
        source = p.read_text()
        for m in re.finditer(r'^static void func_([0-9A-F]{8})_(\w+)\(DOTR_JITTER_PARAMS\(Obj_(b020|b038)_01E00920,', source, re.M):
            name = p.stem
            assert m[2] == name, name
            body = source[m.end():source.index('\n}', m.end())]
            uv, = re.findall(r'DOTR_JITTER_UV\((\w+)_([0-9A-F]{8}), func_([0-9A-F]{8})_(\w+), p, o->b94, o->hC0\);', body)
            assert uv[0] == uv[3] == name and uv[1] == uv[2], name
            is_four = name in ('c061', 'c063')
            layout = 'b034_01E00110' if is_four else 'b003_01E00080'
            assert f'func_{uv[1]}_{name}(Pk_{layout} *p, Rect_{layout} *r, s32 mode)' in source[:m.start()], name
            raw = (modules / (name + '.mwo')).read_bytes()
            row = rows[name]
            assert raw[:4] == b'MWo3' and hashlib.sha1(raw).hexdigest() == row['sha1'], name
            pc = int(m[1], 16) - int(row['entry'], 0)
            assert 0x80 <= pc < 0x80 + int(row['text'], 0) - 844, name
            word = lambda delta: struct.unpack_from('<I', raw, pc + delta)[0]
            # lh a2,0xc0(s1); addiu a1,s1,0x94; jal private writer; por a0,s3,zero.
            call = 452 if m[3] == 'b020' else 460
            assert [word(call+j) for j in (-8,-4,0,4)] == [
                0x862600c0, 0x26250094, 0x0c000000 | int(uv[1],16) >> 2, 0x72602628], name
            dx = 556 if m[3] == 'b020' else 584
            # Signed loads off the indexed byte base, not unsigned colour data.
            assert [word(dx+j) for j in (0,72,256)] == [0x80630000,0x80630064,0x808400b4], name
            counts[m[3]] += 1
            counts['four' if is_four else 'eight'] += 1
    assert counts == {'b020':19,'b038':21,'four':2,'eight':38}, counts
    print('40 retail sprite bindings: 19/21 renderer variants, 38 eight-mode and 2 four-mode UV writers')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('modules', type=Path)
    check(parser.parse_args().modules)
