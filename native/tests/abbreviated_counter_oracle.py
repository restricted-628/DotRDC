#!/usr/bin/env python3
"""Compare native LP glyph preparation with the actual C604 helper packets.
Rasterization, GS texture state and PVR blending are outside this check.
"""
from math_provider import host_math_flags
import argparse
import json
import subprocess
from pathlib import Path
from abbreviated_battle_oracle import Machine, BASE, STATE


def check(repo, out):
    native = Path(__file__).resolve().parents[1]
    exe = out.resolve()/'counter-native-test'
    subprocess.run(['cc',*host_math_flags(), '-std=gnu17', '-O2', '-Wall', '-Wextra', '-Werror',
                    '-g', '-fsanitize=address,undefined', '-I'+str(native/'include'),
                    str(native/'tests/abbreviated_counter_test.c'), '-o', str(exe)], check=True)
    m = Machine(repo, 'c604', True)
    cases = []
    for value in (0, 1, 9, 10, 99, 100, 999, 1000, 9999):
        for sign in (-1, 1):
            for center in (170, 470):
                result = subprocess.check_output([str(exe), str(value*sign), str(center)], text=True)
                native_packets = [json.loads(line) for line in result.splitlines()]
                for alpha in (0, 8, 64, 128):
                    m.mem[STATE:STATE+0x80] = bytes(0x80)
                    m.put(STATE+4, 0x40000)
                    for i, c in enumerate((96, 80, 176, alpha)):
                        m.put(STATE+8+i, c, 1)
                    for off, v in [(0x14, 10), (0x16, 16), (0x1a, 8)]:
                        m.put(STATE+off, v, 2)
                    m.put(STATE+0x40, center-320)
                    # Actual digit splitting and quad packing; providers only
                    # intercept ExAssignAlpha/Texture and ExSortPrim.
                    m.run(entry=BASE+0x1b10, args=[STATE, 30, 48, value*sign])
                    m.packets.clear()
                    m.run(entry=BASE+0x1d10, args=[0, STATE, STATE+0x40])
                    assert len(m.packets) == len(native_packets)
                    for original, prepared in zip(m.packets, native_packets):
                        assert original['alpha'] == 0x8000000088
                        assert original['color'] == [176, 80, 96, alpha]
                        assert original['xy'] == prepared['xy']
                        assert original['uv'] == prepared['uv']
                    cases.append(dict(amount=value*sign, center=center, alpha=alpha, quads=native_packets))
    (out/'counter-retail-traces.json').write_text(json.dumps(dict(
        evidence='Original R5900 helper packet coordinates/UV/color/ALPHA compared with native glyph preparation; not rasterized parity',
        cases=cases), indent=2)+'\n')
    print('ABBREVIATED COUNTER PASS cases='+str(len(cases))+' exact_xy_uv=1 source_rgba_alpha=1 rasterization=0')


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('repo', type=Path)
    p.add_argument('out', type=Path)
    a = p.parse_args()
    check(a.repo, a.out)
