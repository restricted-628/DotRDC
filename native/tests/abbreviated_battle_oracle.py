#!/usr/bin/env python3
"""Execute pinned C604/C605 entry instructions for lifecycle evidence.

This deliberately is NOT a PS2 emulator or rendering oracle. Drawing, camera,
random and card interpolation providers are bounded stubs. The retail entry
instructions, branch delay slots, counters and flags execute unchanged. The
three scalar increment/decrement helpers execute from the pinned retail ELF.
Only the card interpolator's remaining-tick contract is supplied by a stub.
Unrecognised instructions/calls fail closed; no external emulator is started.
"""
from math_provider import host_math_flags
import argparse
import hashlib
import json
import struct
import subprocess
from pathlib import Path

MASK = 0xffffffff
BASE = 0x1e00000
STATE = 0x400000
CARD = 0x410000
STACK = 0x500000
STOP = 0x600000
PINS = {'c604': '0a4de3fda8e20d435fbcfd4035c38240955c1dd0',
        'c605': 'd438cbc6ff9c2e82d4a4dd8dd07236483541b362'}


def signed(x, bits=32):
    x &= (1 << bits)-1
    return x-(1 << bits) if x & (1 << (bits-1)) else x


class Machine:
    def __init__(self, repo, name, target):
        self.mem = bytearray(0x2000000)
        elf = (repo/'assets/SLUS_205.15').read_bytes()
        assert hashlib.sha256(elf).hexdigest() == '1df7759b68e6aee73d8deab2efd2e556ec553d952af00fe8bf0f499a57298719'
        ph = struct.unpack_from('<I', elf, 28)[0]
        size, count = struct.unpack_from('<HH', elf, 42)
        for i in range(count):
            typ, off, va, _, length, _, _, _ = struct.unpack_from('<8I', elf, ph+i*size)
            if typ == 1:
                self.mem[va:va+length] = elf[off:off+length]
        data = (repo/f'assets/modules/{name}.mwo').read_bytes()
        assert hashlib.sha1(data).hexdigest() == PINS[name]
        self.mem[BASE:BASE+len(data)] = data
        self.name, self.target = name, target
        self.r = [0]*32
        self.f = [0]*32
        self.cc = False
        self.acc = 0.0
        self.hi = self.lo = 0
        self.hi1 = self.lo1 = 0
        self.pending = None
        self.seed = 1
        self.calls = set()
        self.packets = []
        self.alpha_register = None

    def get(self, a, n=4):
        assert 0 <= a <= len(self.mem)-n, hex(a)
        return int.from_bytes(self.mem[a:a+n], 'little')

    def put(self, a, v, n=4):
        assert 0 <= a <= len(self.mem)-n, hex(a)
        self.mem[a:a+n] = (v & ((1 << (n*8))-1)).to_bytes(n, 'little')

    def fp(self, bits):
        return struct.unpack('<f', struct.pack('<I', bits & MASK))[0]

    def bits(self, f):
        return struct.unpack('<I', struct.pack('<f', f))[0]

    def hook(self, pc):
        a, b = self.r[4:6]
        result = 0
        if pc in (0x1033d0, 0x103470, 0x103540):
            return False  # Execute LkIncrVec / LkDecrBYTE / LkDecrFLOAT.
        if pc == 0x1f53a0:
            result = 1
        elif pc == 0x1f5380:
            result = 2 if self.target else 0
        elif pc == 0x1f5b30:
            result = CARD+(a-1)*0x100 if a else 0
        elif pc == 0x195108:
            self.mem[a:a+b] = bytes(b)
        elif pc == 0x103890:
            for k in range(12):
                self.put(a+k*4, self.bits(1.0 if k < 4 else 0.0))
        elif pc == 0x104520:
            result = (a >> b) & 1
        elif pc == 0x19a5c8:
            self.seed = (self.seed*1103515245+12345) & 0x7fffffff
            result = self.seed
        elif pc == 0x205cb0:
            self.put(a, self.f[12]); self.put(a+4, self.f[13])
            self.put(a+8, 0); self.put(a+12, self.bits(1))
        elif pc == 0x205c40:
            for k in range(4):
                self.put(a+4*k, 0)
        elif pc == 0x1f9a20:
            self.f[0] = self.bits(800.0)  # Admitted default screen distance.
        elif pc == 0x2086d0:
            self.alpha_register = b & ((1 << 64)-1)
        elif pc == 0x208700:
            pass  # Texture binding is inspected separately by asset preparation.
        elif pc == 0x2075f0:
            self.packets.append(dict(alpha=self.alpha_register,
                color=list(self.mem[a+16:a+20]),
                xy=[[(self.get(a+32+16*i,2)/16)-2048+320,
                     (self.get(a+34+16*i,2)/16)-2048+224] for i in range(4)],
                uv=[[(self.get(a+24+16*i,2)&0x3fff)/16,
                     (self.get(a+26+16*i,2)&0x3fff)/16] for i in range(4)]))
        elif pc == (BASE+0x17f0 if self.name == 'c604' else BASE+0x120):
            result = max(0, self.get(b+0x48)-1)
            self.put(b+0x48, result)
        else:
            common = {0x207500, 0x1f59d0, 0x103260, 0x103920,
                      0x207f60, 0x1d99f0, 0x1d9dd0, 0x207fd0}
            draw = ({0x120, 0x460, 0x1040, 0x1300, 0x1a00, 0x1b10,
                     0x1d10, 0x24b0, 0x2a90, 0x2bf0, 0x3200}
                    if self.name == 'c604' else {0x330, 0x440, 0xfd0, 0x28c0, 0x3c10})
            assert pc in common or pc-BASE in draw, ('unmodelled call', hex(pc))
        self.calls.add(pc)
        self.r[2] = result
        self.pc = self.r[31]
        return True

    def run(self, parameter=0, entry=None, args=None):
        if entry is None:
            entry = BASE+(0x37d0 if self.name == 'c604' else 0x2e40)
        self.pc, self.pending = entry, None
        self.is_call = self.call_pending = False
        self.r[4], self.r[5], self.r[29], self.r[31] = STATE, parameter & MASK, STACK, STOP
        if args is not None:
            self.r[4:4+len(args)] = [v&MASK for v in args]
        for _ in range(getattr(self, 'instruction_limit', 200000)):
            if self.pc == STOP:
                return self.r[2]
            pc = self.pc
            if pc != entry and self.pending is None and self.is_call:
                self.is_call = False
                if self.hook(pc):
                    continue
            word = self.get(pc)
            op, rs, rt, rd, sa, fn = word >> 26, (word >> 21)&31, (word >> 16)&31, (word >> 11)&31, (word >> 6)&31, word&63
            imm, si = word&65535, signed(word, 16)
            nextpc, was_pending = pc+4, self.pending
            self.pending = None
            r = self.r
            addr = (r[rs]+si)&MASK
            def branch(taken, likely=False):
                nonlocal nextpc
                if taken:
                    self.pending = pc+4+si*4
                elif likely:
                    nextpc += 4
            if op == 0:
                if fn == 0: r[rd] = (r[rt] << sa)&MASK
                elif fn == 2: r[rd] = (r[rt]&MASK) >> sa
                elif fn == 3: r[rd] = signed(r[rt]) >> sa
                elif fn == 4: r[rd] = r[rt] << (r[rs]&31)
                elif fn == 6: r[rd] = (r[rt]&MASK) >> (r[rs]&31)
                elif fn == 7: r[rd] = signed(r[rt]) >> (r[rs]&31)
                elif fn == 8: self.pending = r[rs]
                elif fn == 0xa:
                    if r[rt] == 0: r[rd] = r[rs]
                elif fn == 0xb:
                    if r[rt] != 0: r[rd] = r[rs]
                elif fn in (0x21, 0x2d): r[rd] = r[rs]+r[rt]
                elif fn in (0x23, 0x2f): r[rd] = r[rs]-r[rt]
                elif fn == 0x24: r[rd] = r[rs]&r[rt]
                elif fn == 0x25: r[rd] = r[rs]|r[rt]
                elif fn == 0x26: r[rd] = r[rs]^r[rt]
                elif fn == 0x2a: r[rd] = int(signed(r[rs]) < signed(r[rt]))
                elif fn == 0x2b: r[rd] = int((r[rs]&MASK) < (r[rt]&MASK))
                elif fn == 0x10: r[rd] = self.hi
                elif fn == 0x12: r[rd] = self.lo
                elif fn == 0x38: r[rd] = (r[rt] << sa)&((1 << 64)-1)
                elif fn == 0x3c: r[rd] = (r[rt] << (sa+32))&((1 << 64)-1)
                elif fn == 0x3e: r[rd] = (r[rt]&((1 << 64)-1)) >> (sa+32)
                elif fn == 0x3f: r[rd] = (signed(r[rt],64) >> (sa+32))&((1 << 64)-1)
                elif fn == 0x18:
                    v = signed(r[rs])*signed(r[rt]); self.lo, self.hi = v&MASK, (v >> 32)&MASK
                    if rd: r[rd] = self.lo
                elif fn == 0x1a:
                    a, b = signed(r[rs]), signed(r[rt]); q = int(a/b)
                    self.lo, self.hi = q&MASK, (a-q*b)&MASK
                else: raise AssertionError((hex(pc), hex(word), 'SPECIAL'))
            elif op == 1:
                assert rt in (0, 1, 2, 3)
                branch(signed(r[rs]) >= 0 if rt&1 else signed(r[rs]) < 0, rt >= 2)
            elif op in (2, 3):
                self.pending = ((pc+4)&0xf0000000)|((word&0x3ffffff)*4)
                if op == 3: r[31] = pc+8; self.call_pending = True
            elif op in (4, 0x14): branch((r[rs]&MASK) == (r[rt]&MASK), op == 0x14)
            elif op in (5, 0x15): branch((r[rs]&MASK) != (r[rt]&MASK), op == 0x15)
            elif op in (6, 0x16): branch(signed(r[rs]) <= 0, op == 0x16)
            elif op in (7, 0x17): branch(signed(r[rs]) > 0, op == 0x17)
            elif op in (9, 0x19): r[rt] = r[rs]+si
            elif op == 0xa: r[rt] = int(signed(r[rs]) < si)
            elif op == 0xb: r[rt] = int((r[rs]&MASK) < (si&MASK))
            elif op == 0xc: r[rt] = r[rs]&imm
            elif op == 0xd: r[rt] = r[rs]|imm
            elif op == 0xe: r[rt] = r[rs]^imm
            elif op == 0xf: r[rt] = imm << 16
            elif op == 0x1c:
                if fn == 0x28 and sa == 0x18:  # PADDUB register move only
                    assert rs == 0 or rt == 0
                    r[rd] = r[rs]|r[rt]
                elif fn == 0x18:
                    v = signed(r[rs])*signed(r[rt]);self.lo1,self.hi1=v&MASK,(v>>32)&MASK
                    if rd:r[rd]=self.lo1
                elif fn == 0x1a:
                    a,b=signed(r[rs]),signed(r[rt]);q=int(a/b)
                    self.lo1,self.hi1=q&MASK,(a-q*b)&MASK
                elif fn == 0x10:r[rd]=self.hi1
                elif fn == 0x12:r[rd]=self.lo1
                else: raise AssertionError((hex(pc), hex(word), 'MMI'))
            elif op in (0x1e, 0x20, 0x21, 0x23, 0x24, 0x25, 0x37):
                n = {0x1e:16, 0x20:1, 0x21:2, 0x23:4, 0x24:1, 0x25:2, 0x37:8}[op]
                r[rt] = self.get(addr, n)
                if op in (0x20, 0x21): r[rt] = signed(r[rt], n*8)
            elif op in (0x1f, 0x28, 0x29, 0x2b, 0x3f): self.put(addr, r[rt], {0x1f:16, 0x28:1, 0x29:2, 0x2b:4, 0x3f:8}[op])
            elif op == 0x31: self.f[rt] = self.get(addr)
            elif op == 0x39: self.put(addr, self.f[rt])
            elif op == 0x11:
                fs, ft, fd = rd, rt, sa
                a, b = self.fp(self.f[fs]), self.fp(self.f[ft])
                if rs == 4: self.f[fs] = r[rt]&MASK
                elif rs == 0: r[rt] = self.f[fs]
                elif rs == 8: branch(self.cc if rt&1 else not self.cc, bool(rt&2))
                elif rs == 20 and fn == 0x20: self.f[fd] = self.bits(signed(self.f[fs]))
                elif rs == 16:
                    if fn == 0: self.f[fd] = self.bits(a+b)
                    elif fn == 1: self.f[fd] = self.bits(a-b)
                    elif fn == 2: self.f[fd] = self.bits(a*b)
                    elif fn == 3: self.f[fd] = self.bits(a/b)
                    elif fn == 6: self.f[fd] = self.f[fs]
                    elif fn == 7: self.f[fd] = self.bits(-a)
                    elif fn == 0x18: self.acc = self.fp(self.bits(a+b))
                    elif fn == 0x1a: self.acc = self.fp(self.bits(a*b))
                    elif fn == 0x1c: self.f[fd] = self.bits(self.acc+a*b)
                    elif fn == 0x1d: self.f[fd] = self.bits(self.acc-a*b)
                    elif fn == 0x32: self.cc = a == b
                    elif fn in (0x34, 0x3c): self.cc = a < b
                    elif fn in (0x36, 0x3e): self.cc = a <= b
                    else: raise AssertionError((hex(pc), hex(word), 'COP1.S'))
                else: raise AssertionError((hex(pc), hex(word), 'COP1'))
            else: raise AssertionError((hex(pc), hex(word), 'opcode'))
            # The exercised integer operands fit 32 bits, except LQ/SQ
            # register copies. Preserve their upper lanes for copied records.
            for k in range(1, 32):
                if r[k] < 0: r[k] &= MASK
            r[0] = 0
            if was_pending is not None:
                assert self.pending is None, 'branch in delay slot'
                nextpc = was_pending
                self.is_call = self.call_pending
                self.call_pending = False
            self.pc = nextpc
        raise AssertionError('instruction budget')

    is_call = False
    call_pending = False


def trace(repo, name, mode, target=True, fast=False):
    m = Machine(repo, name, target)
    for card in range(2 if target else 1):
        assert m.run(entry=0x1cd560, args=[CARD+card*0x100]) == 1
        assert m.get(CARD+card*0x100+0x81, 1)&0x10, 'retail board card must use the large face'
    param = mode << 16 | (0x40000 if fast else 0) | 350 if name == 'c604' else mode
    assert m.run(param) == 0
    rows = []
    for tick in range(1, 62):
        status = m.run(-1)
        if name == 'c604':
            row = dict(tick=tick, status=status, flags=m.get(STATE+0x13f8),
                       scale_bits=m.get(STATE), alpha=m.get(STATE+0x687, 1),
                       counter_alpha=m.get(STATE+0x11ab, 1),
                       remaining=[m.get(STATE+0x1378), m.get(STATE+0x13c8)])
        else:
            row = dict(tick=tick, status=status, flags=m.get(STATE+0x5ae8),
                       height_bits=[m.get(STATE+0x158), m.get(STATE+0x1b78)],
                       remaining=[m.get(STATE+0x39b8), m.get(STATE+0x3a08)])
        rows.append(row)
        if status == 8:
            break
    else:
        raise AssertionError('effect did not retire')
    return dict(module=name, mode=mode, target=target, fast=fast, frames=rows,
                stubbed_calls=[hex(x) for x in sorted(m.calls)])


def check_card_size(repo):
    m = Machine(repo, 'c604', True)
    assert m.run(entry=0x1cd560, args=[CARD]) == 1
    large = (m.get(CARD+0x81, 1) >> 4)&1
    assert large == 1
    for x in (-150, 150):
        m.f[12], m.f[13] = m.bits(x), m.bits(0)
        assert m.run(entry=0x1da5e0, args=[large, STATE, 0]) == 4
        points = [struct.unpack_from('<4f', m.mem, STATE+48*i) for i in range(4)]
        assert points == [(x-128, -184, 800, 1), (x-128, 184, 800, 1),
                          (x+128, 184, 800, 1), (x+128, -184, 800, 1)]
    print('ABBREVIATED RETAIL CARD SIZE PASS default_large_bit=1 width=256 height=368 view_space=1')


def main():
    p = argparse.ArgumentParser()
    p.add_argument('repo', type=Path)
    p.add_argument('out', type=Path)
    args = p.parse_args()
    check_card_size(args.repo)
    traces = [trace(args.repo, 'c604', mode, target, fast)
              for mode in range(4) for target in (True, False) for fast in (False, True)]
    traces += [trace(args.repo, 'c605', mode, target) for mode in range(4) for target in (True, False)]
    args.out.mkdir(parents=True, exist_ok=True)
    (args.out/'lifecycle-retail-traces.json').write_text(json.dumps(dict(
        evidence='Retail entry instructions with explicit provider stubs; lifecycle only, not rendered parity',
        module_sha1=PINS, traces=traces), indent=2)+'\n')
    native = Path(__file__).resolve().parents[1]
    exe = args.out.resolve()/'lifecycle-native-test'
    subprocess.run(['cc',*host_math_flags(), '-std=gnu17', '-O2', '-Wall', '-Wextra', '-Werror', '-ffp-contract=off',
                    '-g', '-fsanitize=address,undefined', '-I'+str(native/'include'),
                    str(native/'tests/abbreviated_battle_test.c'), '-o', str(exe)], check=True)
    for t in traces:
        result = subprocess.check_output([str(exe), t['module'][1:], str(t['mode']),
                                          str(int(t['target'])), str(int(t['fast']))], text=True)
        actual = [json.loads(line) for line in result.splitlines()]
        assert len(actual) == len(t['frames']), (t['module'], t['mode'], len(actual), len(t['frames']))
        for got, expected in zip(actual, t['frames']):
            assert got == expected, (t['module'], t['mode'], t['target'], t['fast'], got, expected)
        print(t['module'], 'mode', t['mode'], 'target', int(t['target']), 'fast', int(t['fast']),
              'status2', [r['tick'] for r in t['frames'] if r['status'] == 2], 'retire', len(t['frames']))
    print('ABBREVIATED RETAIL LIFECYCLE PASS cases=24 native_frames='+str(sum(len(t['frames']) for t in traces))+
          ' exact_float_bits=1 drawing_stubbed=1 runtime=0')


if __name__ == '__main__':
    main()
