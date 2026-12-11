"""Emit a private immutable SH-4 range table; public source contains no game bytes."""
import argparse
import json
from pathlib import Path

FORMATS = {'twiddled-argb1555':'DOTR_BTX_1555','vq-argb1555':'DOTR_BTX_VQ1555',
           'pal8-argb8888':'DOTR_BTX_PAL8'}
PACK = '8784b40f477248a220e13cd55ea0126556df228f691a495dd770072846b669d8'


def emit(manifest, packed, models=None):
    from monster_inventory import digest
    # The pack digest alone does not authenticate (model, slot) or its sampler.
    identity = digest(json.dumps(manifest,sort_keys=True,separators=(',',':')).encode())
    if (identity != '0c2810f6dab138c700a92cf8c7bec596083bb21b6ae0bc9f7186ca5da8720caf'
            or manifest['schema'] != 'dotrdc-model-effect-textures-v1' or manifest['sha256'] != PACK
            or digest(packed) != PACK or len(packed) != manifest['bytes']):
        raise ValueError('unmatched battle texture file')
    slots = [{} for _ in range(683)]
    for m,s,sha in manifest['bindings']:
        if not 0<=m<683 or not 0<=s<8 or s in slots[m]:
            raise ValueError('invalid or duplicate battle model slot')
        slots[m][s] = sha
    if models is not None:
        selected = set(models)
        if not selected or any(not 0<=m<683 for m in selected):
            raise ValueError('invalid model selection')
        slots = [row if i in selected else {} for i,row in enumerate(slots)]
    images = sorted({sha for row in slots for sha in row.values()})
    if not 0 < len(images) <= 256:
        raise ValueError('empty or unrepresentable image selection')
    lines = ['/* Private generated input. Include in one scene owner only. */',
             '#include "battle_texture_plan.h"',
             'static const dotr_model_extent_t battle_extents[] = {']
    extent_count = 0
    shared = {}
    def extent_group(span):
        nonlocal extent_count
        start, end = span['offset'], span['offset']+span['stored']
        if not 0 <= start < end <= len(packed) or start%2048 or span['bytes']<=0:
            raise ValueError('extent outside pack')
        if (end-start != (span['bytes']+2047)//2048*2048 or
                digest(packed[start:start+span['bytes']]) != span['sha256']):
            raise ValueError('invalid logical span')
        if start not in shared:
            first = extent_count
            pos = start
            for b in span['bands']:
                n = min(32768,start+span['bytes']-pos)
                stored = (n+2047)//2048*2048
                if (b['offset']!=pos or b['bytes']!=n or n<=0 or n%32 or
                        b['stored']!=stored or pos+stored>end or
                        digest(packed[pos:pos+n])!=b['sha256'] or any(packed[pos+n:pos+stored])):
                    raise ValueError('invalid direct transfer band')
                sh = ','.join(str(i) for i in bytes.fromhex(b['sha256']))
                lines.append('    {%d,%d,%d,{%s}},' % (pos,n,stored,sh))
                extent_count += 1
                pos += stored
            if pos != end:
                raise ValueError('incomplete direct transfer group')
            shared[start] = first, extent_count-first
        return shared[start]
    resources = []
    for sha in images:
        row = manifest['images'][sha]
        first, bands = extent_group(row['texture'])
        pal = 65535
        if row['format'] == 'pal8-argb8888':
            pal, count = extent_group(row['palette'])
            if count!=1 or row['palette']['bytes']!=1024:
                raise ValueError('invalid palette')
        resources.append([row['width'],row['height'],*row['authored'],*row['uploaded'],
            *row['sampler'],first,pal,bands,FORMATS[row['format']],row.get('index_base',0)])
    if extent_count>=65535: raise ValueError('extent table overflow')
    lines.extend(['};','static const dotr_battle_image_t battle_images[] = {'])
    lines.extend('    {'+','.join(map(str,row))+'},' for row in resources)
    lines.extend(['};','static const dotr_battle_slots_t battle_models[683] = {'])
    bindings = []
    for m, row in enumerate(slots):
        if not row: continue
        lines.append('    [%d]={%d,%d},' % (m,len(bindings),sum(1 << s for s in row)))
        bindings.extend(images.index(row[s]) for s in sorted(row))
    lines.extend(['};','static const uint8_t battle_bindings[] = {'])
    for i in range(0,len(bindings),32):
        lines.append('    '+','.join(map(str,bindings[i:i+32]))+',')
    lines.extend(['};','static const dotr_battle_texture_plan_t battle_texture_plan = {',
        '    battle_extents, battle_images, battle_models, battle_bindings,',
        '    %d,%d,%d,683,%d' % (len(packed),extent_count,len(images),len(bindings)),'};'])
    return '\n'.join(lines)+'\n'


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('pack', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--model', type=int, action='append')
    args = parser.parse_args()
    manifest = json.loads((args.pack/'ranges.json').read_bytes())
    result = emit(manifest, (args.pack/'DATA'/'BATLFX.PVR').read_bytes(), args.model)
    with args.output.open('x') as f:
        f.write(result)
