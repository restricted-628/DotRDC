"""Check the retail local UV bindings, and exercise their packet writes on SH-4.

Usage: check_duel_overlay_batch.py ORIGINAL_MODULES REFRESH_BUILD SH_ELF_GCC
"""
import csv
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
# Module-local writer, corner-order family, (calling routine, JAL, selector).
# Addresses are offsets from the load address. Selector is zero or an LH offset.
SITES = {
    'b034': (0x110, 4, [(0x8b0, 0x9a0, 0), (0x8b0, 0xab4, 0xc0)]),
    'b041': (0x80, 4, [(0x740, 0x830, 0), (0x740, 0x944, 0xc0)]),
    'b119': (0x80, 8, [(0x1050, 0x1218, 0xc0)]),
    'b148': (0x80, 8, [(0x920, 0x9e4, 0)]),
    'b218': (0x1d0, -4, [(0x1f40, 0x2028, 0xbe)]),
    'b383': (0x150, -4, [(0x1f20, 0x20ac, 0xc0)]),
    'b417': (0x80, 8, [(0x920, 0x9e4, 0)]),
    'b476': (0x150, 8, [(0x12b0, 0x1384, 0xbe), (0x1bb0, 0x1c84, 0)]),
    'b707': (0x80, 4, [(0x1220, 0x1320, 0xbe)]),
    'b721': (0x110, 4, [(0xa90, 0xb80, 0), (0xa90, 0xc94, 0xc0)]),
}
# Corner at each physical index (0=xy, 1=x+w/y, 2=x/y+h, 3=x+w/y+h).
# The third family uses its last permutation for every selector outside 0..2.
ORDERS = {8: ['0123', '3210', '1032', '2301', '2031', '1302', '3120', '0213'],
          4: ['0123', '3210', '1032', '2301'], -4: ['0123', '2031', '1302', '1032']}
TAG = {8: 'b003_01E00080', 4: 'b034_01E00110', -4: 'b008_01E00080'}

# Caller-side views: packet and first UV storage, scene and rect, selector.
def layout(name, caller):
    if name in ('b034', 'b041', 'b721'):
        return 'Pk_b016_01E00920', 'pad18', 'Obj_b016_01E00920', 'rect', 'fC0'
    if name in ('b148', 'b417'):
        return 'Pk_b018_01E00920', 'pad18', None, None, None  # u8 *self + 0x94
    if name == 'b218':
        return 'Pkt_b046_01E00BB0', 'v[0].tc', 'Obj_b046_01E00BB0', 'rect', 'mode'
    if name == 'b383':
        return 'Pkt_b383_01E01F20', 'v[0].tc', 'Obj_b383_01E01F20', 'rect', 'ids'
    shape = 'b016_01E00ED0' if name == 'b707' else f'{name}_{0x1e00000+caller:08X}'
    return 'Pk_'+shape, 'pad18', 'Obj_'+shape, 'f94', 'fC0' if name == 'b119' else 'fBE'


def run(*args, **kw):
    return subprocess.run(args, cwd=ROOT, text=True, check=True, **kw)


def main(modules, build, cc):
    out = Path(tempfile.mkdtemp(prefix='overlay-uv-', dir=ROOT/'build/dreamcast'))
    with (ROOT/'config/modules.tsv').open() as f:
        registry = {r['name']: r for r in csv.DictReader(f, delimiter='\t')}
    units = {Path(u['source']).stem: u for u in json.loads((build/'report.json').read_text())['units']}
    objs = []
    for name, (offset, family, sites) in SITES.items():
        raw = (modules/(name+'.mwo')).read_bytes()
        row = registry[name]
        assert raw[:4] == b'MWo3' and hashlib.sha1(raw).hexdigest() == row['sha1'], name
        base = int(row['entry'], 0)
        target = base + offset
        writer = f'func_{target:08X}_{name}'
        for caller, site, selector in sites:
            window = struct.unpack_from('<6I', raw, site - 16)
            assert window[4] == (0x0c000000 | (target >> 2)), (name, site)
            # ADDIU a1,scene,0x94; POR a0,packet,zero; POR a2,zero,zero or LH a2,...
            assert any(w & 0xfc1fffff == 0x24050094 for w in window)
            assert any(w & 0xfc1fffff == 0x70002628 for w in window)
            assert (any(w & 0xfc1fffff == 0x84060000 | selector for w in window)
                    if selector else 0x70003628 in window)
        unit = units[name]
        original_wrapper = build/'entries'/(name+'.c')
        obj = out/(name+'.o')
        run(cc, *unit['flags'], '-c', original_wrapper, '-o', obj)
        relocs = run(cc.with_name('sh-elf-objdump'), '-r', obj, capture_output=True).stdout
        for caller, _, _ in sites:
            section = f'RELOCATION RECORDS FOR [.text.func_{base+caller:08X}_{name}]:'
            assert '.text.' + writer in relocs.split(section+'\n', 1)[1].split('\n\n', 1)[0]
        checks = set()
        for caller, _, selector in sites:
            packet, uv, scene, rect, select = layout(name, caller)
            checks.update((f'__builtin_offsetof({packet}, {uv}) == 24', f'sizeof({packet}) >= 0x4c'))
            if scene:
                checks.add(f'__builtin_offsetof({scene}, {rect}) == 0x94')
                checks.add(f'sizeof((({scene} *)0)->{rect}) >= 8')
            if selector:
                checks.add(f'__builtin_offsetof({scene}, {select}) == {selector}')
        assertions = '\n'.join(f'_Static_assert({c}, "caller layout");' for c in sorted(checks))
        tag = TAG[family]
        orders = ','.join('"'+s+'"' for s in ORDERS[family])
        # Compare every byte (including untouched halves/high bits and XYZ),
        # measure valid selectors and both sides of the legal selector range.
        source = f'''
#include "mod/{name}.c"
{assertions}
int probe_{name}(void) {{
    static const char order[][5] = {{{orders}}};
    Rect_{tag} rect = {{1001, 29, 78, 49}};
    Pk_{tag} packet;
    _Static_assert(__builtin_offsetof(Pk_{tag}, c) == 24 && sizeof(packet.c[0]) == 16,
                   "FT4 UV layout");
    int bad = 0;
    for(int mode = -1; mode <= 8; ++mode) {{
        unsigned char expected[sizeof(packet)];
        __builtin_memset(&packet, 0xaa, sizeof(packet));
        __builtin_memset(expected, 0xaa, sizeof(expected));
        int k = mode;
        if({family} == -4 && (k < 0 || k > 2)) k = 3;
        if(k >= 0 && k < {abs(family)}) for(int i=0; i<4; ++i) {{
            int corner = order[k][i] - '0';
            u16 xy[2] = {{0x8000 | (((1001 + (corner & 1)*78)*16) & 0x3fff),
                         0x8000 | ((29 + (corner >> 1)*49)*16)}};
            __builtin_memcpy(expected + 24 + i*16, xy, sizeof(xy));
        }}
        {writer}(&packet, &rect, mode);
        bad += __builtin_memcmp(expected, &packet, sizeof(packet)) != 0;
    }}
    return bad;
}}'''
        probe = out/('probe-'+name+'.o')
        run(cc, *unit['flags'], '-xc', '-', '-c', '-o', probe, input=source)
        objs.append(probe)
    harness = ('\n'.join(f'int probe_{n}(void);' for n in SITES) +
               '\nvolatile int failures; void finish(void) {}\nint main(void){failures=' +
               '+'.join(f'probe_{n}()' for n in SITES) + '; finish(); return failures;}')
    elf = out/'test.elf'
    run(cc, '-ml', '-m4-single', '-ffreestanding', '-nostdlib', '-Wl,-e,_main,-Ttext,0x1000,--gc-sections',
        '-xc', '-', '-xnone', *objs, '-lc', '-lgcc', '-o', elf, input=harness)
    args = ['set endian little', 'target sim', 'load', 'break *main', 'break *finish',
            'run', 'set $r15=0xf0000', 'continue', 'printf "uv_failures=%d\\n", *(int*)&failures']
    log = run(cc.with_name('sh-elf-gdb'), '-nx', '-q', '-batch', elf,
              *(a for cmd in args for a in ('-ex', cmd)), capture_output=True).stdout
    assert re.search(r'^uv_failures=0$', log, re.M), log
    print(f'10 generated entry objects; 14 retail JALs and native bindings; 100 SH-4 packet cases. {out}')


if __name__ == '__main__':
    main(*(Path(arg).resolve() for arg in sys.argv[1:]))
