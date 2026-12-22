"""Prepare native sprite coordinates and the loading label's feedback coverage."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from struct import unpack_from

def rectangles(lines):
    """Merge identical horizontal intervals across consecutive scanlines."""
    live, result = {}, []
    for y, row in enumerate([*lines, []]):
        current = set(row)
        for span in list(live):
            if span not in current:
                result.append((*span, live.pop(span), y))
        for span in row:
            live.setdefault(span, y)
    return sorted(result, key=lambda box: (box[2], box[0]))

def spans(row, value):
    start, result = None, []
    for x, pixel in enumerate([*row, None]):
        if pixel == value and start is None:
            start = x
        elif pixel != value and start is not None:
            result.append((start, x))
            start = None
    return result

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('manifest','atlas','output'):
        parser.add_argument(name, type=Path)
    args=parser.parse_args()
    raw_manifest=args.manifest.read_bytes()
    # Storage's admitted package includes the ten label placements as well as
    # texels. A changed layout requires a new host-side admission.
    if sha256(raw_manifest).hexdigest() != 'a701d87a3d3bbd487d5740b687a8602424cc889d8f2394f323735156b0f3b221':
        raise ValueError('loading layout differs from the admitted manifest')
    manifest=json.loads(raw_manifest)
    data=args.atlas.read_bytes()
    if (manifest['width'],manifest['height'],manifest['format'],manifest['layout'],
        len(data), sha256(data).hexdigest()) != (128,64,'ARGB1555','TWIDDLED',16384,manifest['sha256']):
        raise ValueError('loading atlas does not match its manifest')
    def word(x,y):
        index=x//64*4096
        for bit in range(6):
            index |= ((y>>bit)&1)<<(2*bit) | ((x>>bit)&1)<<(2*bit+1)
        return unpack_from('<H',data,index*2)[0]
    output=['/* Generated from the admitted native loading atlas. */']
    pages=manifest['pages']
    if len(pages)!=5: raise ValueError('expected five loading pages')
    for page in pages:
        x,y,w,h=[page[k] for k in ('x','y','width','height')]
        if not (0<=x<=128-w and 0<=y<=64-h and (w,h)==(18,24) and
                all(word(x+i,y+j)&0x8000 for j in range(h) for i in range(w))):
            raise ValueError('source loading tile is not an opaque 18-by-24 rectangle')
    output+=['static const loading_crop_t pages[] = {']
    output += ['    {%d,%d,%d,%d},' % tuple(p[k] for k in ('x','y','width','height')) for p in pages]
    output+=['};','static const loading_glyph_t glyphs[] = {']
    # All glyphs sit in the gap between the two tile fields.
    label=[[False]*640 for _ in range(24)]
    for draw in manifest['label_draws']:
        glyph=manifest['glyphs'][str(draw['ascii'])]
        x,y,w,h=[glyph[k] for k in ('x','y','width','height')]
        left=draw['left']
        if not (draw['top']==212 and 0<=left<=640-w and 0<=x<=128-w and 0<=y<=64-h and h==24):
            raise ValueError('loading label outside admitted strip')
        output.append(f'    {{{left},{{{x},{y},{w},{h}}}}},')
        for j in range(h):
            for i in range(w):
                label[j][left+i] |= bool(word(x+i,y+j)&0x8000)
    output+=['};']
    for name,value in [('ink',True),('paper',False)]:
        boxes=rectangles([spans(line,value) for line in label])
        output.append(f'static const loading_box_t {name}[] = {{')
        for x0,x1,y0,y1 in boxes:
            output.append(f'    {{{x0},{212+y0},{x1},{212+y1}}},')
        output.append('};')
    args.output.write_text('\n'.join(output)+'\n')
if __name__=='__main__':
    main()
