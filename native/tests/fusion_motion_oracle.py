"""Compare native fusion motion with C600 under bounded card/draw providers."""
import math
from pathlib import Path
import subprocess
import sys

from abbreviated_battle_oracle import BASE, CARD, PINS, STATE, Machine
from math_provider import host_math_flags

PINS['c600'] = '70f31a06bde84511f603868b4161bb05a39d8945'
PINS['c538'] = 'f40b84b0eccd38ef165d0d50515144cf1e209b95'
PINS['c536'] = 'e6e97ce714a899d9acf5a2d44028bd3ade356487'


class Fusion(Machine):
    def hook(self, pc):
        a = self.r[4]
        if pc in (BASE+0x1a0, BASE+0x5240, 0x1032c0, 0x103350, 0x103540, 0x104490):
            return False
        draw = {0x2ea0, 0x750, 0x3b0, 0x4c0, 0xe90, 0x1db0, 0x3610, 0x2560,
                0x2720, 0x11d0, 0x3000, 0x8b0, 0x3860, 0x2070}
        self.r[2] = 0
        if pc == 0x1a22c0:
            self.r[2] = int(self.fp(self.f[12]))
        elif pc in (0x20b480, 0x20b550):
            trig = math.sin if pc == 0x20b480 else math.cos
            self.f[0] = self.bits(trig((a & 65535)*math.tau/65536))
        elif pc-BASE not in draw:
            return super().hook(pc)
        self.calls.add(pc)
        self.pc = self.r[31]
        return True


class RejectedFusion(Fusion):
    def hook(self, pc):
        if pc == BASE+0x80:
            return False
        if pc-BASE in (0x290, 0x3a0):
            self.r[2] = 0
            self.pc = self.r[31]
            return True
        return super().hook(pc)


class Equipment(Fusion):
    def hook(self, pc):
        if pc in (BASE+0x120, 0x103500):
            return False
        if pc in (0x1f53b0, 0x1038d0) or pc-BASE in (0x330, 0x440, 0x6d0, 0xa10, 0x15f0, 0x18b0, 0x1da0, 0x1f00, 0x3400):
            self.r[2] = 0
            self.pc = self.r[31]
            return True
        return super().hook(pc)


def trace(repo, module, mode):
    provider, start, card_offsets, alpha_offset = {
        'c600': (Fusion, 0x3dc0, (0x1d50, 0x1df0), 0x1f6f),
        'c538': (RejectedFusion, 0x630, (0x1c0, 0x260), 0x3d8),
        'c536': (Equipment, 0x2510, (0x1000, 0x10a0), 0x11f4 if mode>=2 else 0x11f8),
    }[module]
    m = provider(repo, module, True)
    entry = BASE+start
    for card in range(2):
        a = CARD+card*0x100
        for offset, value in ((0, 125 if card else -125), (4, -8), (0x30, .46875), (0x34, .48913)):
            m.put(a+offset, m.bits(value))
    assert m.run(mode, entry=entry) == 0
    rows = []
    for tick in range(1, 151):
        result = m.run(-1, entry=entry)
        xy = [m.fp(m.get(STATE+o+k*4)) for o in card_offsets for k in range(2)]
        rows.append((tick, result, m.get(STATE+alpha_offset, 1), xy))
        if result == 8:
            return rows
    raise AssertionError(f'{m.name} did not retire within its original timer')


def main(repo, out):
    native = Path(__file__).resolve().parents[1]
    out.mkdir(parents=True, exist_ok=True)
    source = out/'fusion-motion-test.c'
    source.write_text(r'''#include "fusion_motion.h"
#include <stdio.h>
int main(void) {
    printf("%u %u %u %u %u %u %u %u %u %u %u\n",FUSION_FLASH,FUSION_HAND_END,
        FUSION_FIELD_APPROACH,FUSION_FIELD_RETURN,FUSION_FIELD_END,
        FUSION_REJECTED_CONTACT,FUSION_REJECTED_END,FUSION_REJECTED_FIELD_END,
        FUSION_EQUIP_APPLIED,FUSION_EQUIP_END,FUSION_EQUIP_FIELD_END);
    for(unsigned tick=1;tick<=FUSION_HAND_END;++tick) {
        fusion_screen_point_t a=fusion_screen_point(tick,0),b=fusion_screen_point(tick,1);
        fusion_screen_point_t c=fusion_rejected_point(tick,0),d=fusion_rejected_point(tick,1);
        printf("%u %.8f %.8f %.8f %.8f %.8f %.8f %.8f %.8f %u\n",
            fusion_flash_alpha(tick),a.x,a.y,b.x,b.y,c.x,c.y,d.x,d.y,fusion_equip_alpha(tick));
    }
}
''')
    exe = out/'fusion-motion-test'
    subprocess.run(['cc', *host_math_flags(), '-Wall', '-Wextra', '-Werror', '-std=gnu17',
                    '-I'+str(native/'include'), str(source), '-lm', '-o', str(exe)], check=True)
    limits, *pose = subprocess.check_output([str(exe.resolve())], text=True).splitlines()
    (flash, hand_end, approach, field_return, field_end, contact, fail_end, field_fail_end,
     equip_apply, equip_end, field_equip_end) = map(int, limits.split())
    for mode, delay, retirement in ((0, 0, hand_end), (1, approach, field_end)):
        rows = trace(repo, 'c600', mode)
        assert [(t, r) for t, r, _, _ in rows if r] == [(flash+delay, 2), (retirement, 8)]
        for t, _, alpha, xy in rows[delay:field_return if mode else hand_end]:
            a, *p = map(float, pose[t-delay-1].split())
            assert a == (alpha if t >= flash+delay else 0), (mode, t, a, alpha)
            assert all(abs(x-y) < .002 for x, y in zip(p[:4], xy)), (mode, t, p, xy)
    for mode, delay, retirement in ((0, 0, fail_end), (1, approach, field_fail_end)):
        rows = trace(repo, 'c538', mode)
        assert [(t, r) for t, r, _, _ in rows if r] == [(contact+delay, 2), (retirement, 8)]
        for t, _, _, xy in rows[delay:delay+fail_end]:
            p = list(map(float, pose[t-delay-1].split()))[5:9]
            assert all(abs(x-y) < .002 for x, y in zip(p, xy)), (mode, t, p, xy)
    for mode in range(4):
        delay, retirement = (approach, field_equip_end) if mode in (1, 2) else (0, equip_end)
        rows = trace(repo, 'c536', mode)
        assert [(t, r) for t, r, _, _ in rows if r] == [(equip_apply+delay, 2), (retirement, 8)]
        for t, _, alpha, xy in rows[delay:delay+equip_end]:
            p = pose[t-delay-1].split()
            assert alpha == int(p[-1]), (mode, t, alpha, p[-1])
            assert abs(float(p[7])-xy[2]) < .002, (mode, t, p[7], xy[2])
    print('C600/C538/C536 COMBINATION PASS hand=103/28/43 field=143/68/83 motion_and_fades=1 GPU=0')


if __name__ == '__main__':
    main(*(Path(arg) for arg in sys.argv[1:]))
