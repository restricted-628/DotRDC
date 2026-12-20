#!/usr/bin/env python3
"""Compile the native impact/destruction renderers against real SDK declarations.
This is an SH-4 object check, not a PVR execution or application-link test.
Host geometry and blend-model checks live in preview_abbreviated_counter.py.
"""
import argparse
import os
import re
import subprocess
from pathlib import Path


def function(text, name):
    m = re.search(r'^(?:static )?[^\n(]*\b'+name+r'\([^;]*?\)\s*\{', text, re.M)
    assert m, name
    end = text.index('{', m.start())+1
    depth = 1
    while depth:
        depth += (text[end] == '{')-(text[end] == '}')
        end += 1
    return text[m.start():end]+'\n'


p = argparse.ArgumentParser()
p.add_argument('sdk', type=Path)
p.add_argument('out', type=Path)
p.add_argument('--target', action='store_true', help='Compatibility flag; this test always compiles for SH-4')
a = p.parse_args()
sdk, out = a.sdk.resolve(), a.out.resolve()
assert Path(os.environ['KOS_BASE']).resolve() == sdk, 'Select the matching SDK environment first'
native = Path(__file__).resolve().parents[1]
code = r'''
#include <dc/pvr.h>
#include <dc/sh4zam.h>
#include <dc/pvr_geometry.h>
#include <assert.h>
#include <string.h>
#include "abbreviated_battle.h"
#include "abbreviated_card.h"
static float layer;
'''
code += '#include "'+str(native/'src/renderer/card_projection_video.inc')+'"\n'
code += function((native/'src/renderer.c').read_text(), 'quad')
code += '#include "'+str(native/'src/renderer/abbreviated_video.inc')+'"\n'
code += '#include "'+str(native/'src/renderer/abbreviated_impact_video.inc')+'"\n'
code += '#include "'+str(native/'src/renderer/abbreviated_destruction_video.inc')+'"\n'
code += r'''
void dotr_abbreviated_target_probe(pvr_ptr_t texture,unsigned alpha,unsigned mode) {
    abbreviated_counter_headers_init(texture);
    abbreviated_draw_counter(-350,470,alpha);
    abbreviated_draw_counter(-1400,170,alpha);
    abbreviated_impact_t impact=abbreviated_impact_begin(mode,true,false);
    abbreviated_return_t ret=abbreviated_return_begin(mode,true);
    assert(abbreviated_impact_step(&impact)==0&&abbreviated_return_step(&ret)==0);
    abbreviated_card_pose_t pose={0},target={.scale={1,1}};
    assert(abbreviated_card_step(&pose,&target,20)==19);
    abbreviated_card_quad_t q={0,0,256,368,0,0,1,1};
    assert(abbreviated_card_clip(&q,184)&&q.h==184);
    matrix_t projection __attribute__((aligned(32)))={{0}};
    projection[0][0]=1;projection[1][1]=-1;projection[3][3]=1;
    if(card_projection_begin(&projection,184)) {
        quad(&abbreviated_counter_header,0,0,256,368,0,0,1,1,0xffffffff);
        card_projection_end();
    }
    pvr_ptr_t textures[5]={texture,texture,texture,texture,texture};
    abbreviated_impact_headers_init(textures);
    abbreviated_particles_t particles={.seed=1};impact.flags=3;
    abbreviated_impact_frame_t frame=abbreviated_impact_prepare(&particles,&impact);
    (void)abbreviated_draw_impact(&particles,&frame,350);
    pvr_ptr_t flame_textures[18];for(unsigned i=0;i<18;++i)flame_textures[i]=texture;
    abbreviated_destruction_headers_init(flame_textures);
    abbreviated_destruction_t destruction;abbreviated_destruction_frame_t destruction_frame;
    abbreviated_destruction_begin(&destruction,1);
    abbreviated_destruction_prepare(&destruction,&ret,&destruction_frame);
    (void)abbreviated_draw_destruction(&destruction_frame);
}
'''
source = out/'abbreviated-pvr-test.c'
source.write_text(code)
subprocess.run(['kos-cc', '-std=gnu17', '-O2', '-Wall', '-Wextra', '-Werror',
                '-I'+str(native/'include'), '-I'+str(out/'prepared-battle'), '-c', str(source),
                '-o', str(out/'abbreviated-pvr-sh4.o')], check=True)
print('ABBREVIATED SH4 COMPILE PASS target_object_only=1 live_renderer=0')
