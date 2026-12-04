"""Generate the mode-10 prompt palette changes and retained menu rectangles."""
import argparse
from fractions import Fraction
import hashlib
from pathlib import Path
import struct

PACKAGE = "b26c3f03a87a8af445e13bd373137478087fd2997b38d6bcf2c946050ed92aad"


def rect(x, y, w, h, u, v, du, dv):
    # Original XY samples integer positions, PVR samples pixel centers. Preserve
    # floor at exact texel boundaries of stretched and mirrored rectangles.
    def ends(origin, extent, span):
        step = Fraction(extent, span)
        left = origin + Fraction(1,2) - step/2 + Fraction(1,4096)
        return [float(left / 256).hex() + 'f', float((left+extent) / 256).hex() + 'f']
    u0,u1 = ends(u,du,w)
    v0,v1 = ends(v,dv,h)
    if w < 0:
        x,w = x+w,-w
        u0,u1 = u1,u0
    return '{' + ', '.join(map(str,(x,y,w,h,u0,v0,u1,v1))) + '}'


def generate(package):
    if hashlib.sha256(package).hexdigest() != PACKAGE:
        raise ValueError("unexpected mode-10 title package")
    menu = package[288768:]
    def spread(v):
        return sum((v>>k&1)<<(2*k) for k in range(8))
    # These are the exact indices sampled by the unscaled, point-filtered
    # prompt. Its source rectangle is [0,184) x [192,208).
    used = sorted({menu[spread(x)*2+spread(y)] for x in range(184) for y in range(192,208)})
    words = [struct.unpack_from('<I',package,1024+4*i)[0] for i in used]
    out = ['static const uint8_t pulse_indices[] = {'+', '.join(map(str,used))+'};',
           'static const uint16_t pulse_rg[256][sizeof(pulse_indices)] = {']
    for shade in range(256):
        rg = [min(255,((c>>16&255)*shade)>>7)*256 + min(255,((c>>8&255)*shade)>>7) for c in words]
        out.append('    {' + ','.join(f'0x{c:04x}' for c in rg) + '},')
    out.append('};')
    out.append('static const title_rect_t prompt_rect = '+rect(228,356,184,16,0,192,184,16)+';')
    out.append('static const title_rect_t label_rects[] = {')
    for i in range(4):
        out.append('    '+rect(192,32+i*112,256,48,0,i*48,256,48)+',')
    out.extend(['};','static const title_rect_t border_rects[] = {'])
    for y,h,v,dh in [(24,12,208,12),(36,40,220,4),(76,12,224,12)]:
        for x,w,u,dw in [(184,12,0,12),(196,248,12,8),(444,12,20,12)]:
            out.append('    '+rect(x,y,w,h,u,v,dw,dh)+',')
    out.extend(['    '+rect(146,24,38,64,218,192,38,64)+',',
                '    '+rect(494,24,-38,64,217,192,38,64)+',', '};'])
    return '\n'.join(out)+'\n'


if __name__ == '__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('package',type=Path)
    p.add_argument('output',type=Path)
    args=p.parse_args()
    args.output.write_text(generate(args.package.read_bytes()))
