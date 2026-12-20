#!/usr/bin/env python3
"""Lesson-one residency replay and actual SDK VRAM layout, without Flycast.

Compile an instrumented copy of the existing lesson test outside native/.
Tracks resident texture payloads, not allocator fragmentation or GPU execution.
"""
from math_provider import host_math_flags
from pathlib import Path
import json,subprocess,shlex,sys,re,hashlib
sdk,out=(Path(v).resolve() for v in sys.argv[1:]);native=Path(__file__).resolve().parents[1]
layout=sdk/'kernel/arch/dreamcast/hardware/pvr'
render=(native/'src/renderer/render_passes.inc').read_text();defaults=(sdk/'kernel/arch/dreamcast/include/dc/pvr.h').read_text()
assert 'params.vertex_buf_size=1536*1024;' in render
assert '.opb_sizes={PVR_BINSIZE_16,PVR_BINSIZE_16,0,0,PVR_BINSIZE_16}' in render
assert '.opb_sizes={0,0,PVR_BINSIZE_16,0,0}' in render
assert re.search(r'\.opb_overflow_count\s*=\s*3',defaults)
c='''#include "pvr_multipass_layout.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
 pvr_ta_pass_layout_t passes[4]={{{64,64,0,0,64},0,1},{{0,0,64,0,0},1,0},{{0,0,64,0,0},0,0},{{0,0,64,0,0},1,1}};
 pvr_ta_layout_t l;pvr_ta_frame_layout_t f;
 assert(!pvr_ta_layout_calculate(&l,20,15,passes,4));
 assert(!pvr_ta_frame_layout_calculate(&f,0,4194304,1572864,l.total_opb_size,3,l.region_words,640*480*2));
 printf("%u %u\\n",f.bank_end*2,8388608-f.bank_end*2);
}
'''
p=out/'vram-layout.c';p.write_text(c)
subprocess.run(['cc',*host_math_flags(),'-std=c17','-I'+str(layout),str(p),str(layout/'pvr_multipass_layout.c'),'-o',str(out/'vram-layout')],check=True)
reserved,pool=map(int,subprocess.check_output([str(out/'vram-layout')],text=True).split())
ui=sum(a['bytes'] for a in json.loads((out/'duel-ui-provenance.json').read_text())['assets'])
assert '#define PRACTICE_PICTURE_SLOTS 6u' in (native/'src/renderer/practice_picture.inc').read_text()
assert '256,256,PVR_TXR_SURFACE_PAL4BPP' in (native/'src/renderer.c').read_text()
pictures=json.loads((out/'tutorial-text-provenance.json').read_text())['pictures']
picture_sizes={a.get('bytes',32768) for a in pictures};assert len(picture_sizes)==1
picture_slot_bytes=picture_sizes.pop()
# The battle asset list stays explicit so a future asset change fails here.
cat=(out/'generated/abbreviated_catalog.h').read_text()
assert sum(int(a[2]) for a in re.findall(r'\{"[^"\n]+",(\d+),(\d+),(\d+),',cat))==73728
abbreviated_bytes=sum((int(a[2])+2047)&~2047 for a in re.findall(r'\{"[^"\n]+",(\d+),(\d+),(\d+),',cat))
assert abbreviated_bytes==75776
loading_bytes=(out/'disc/ASSETS/LOADING.PVR').stat().st_size
assert loading_bytes==32768
fixed=ui+6*picture_slot_bytes+32768+abbreviated_bytes+32768+loading_bytes
source=(native/'tests/duel_test.c').read_text().replace('#include "tutorial.h"','#include "tutorial.h"\n#include "practice_assets.h"\n#include "practice_catalog.h"\n#include "duel_ui_assets.h"')
shadow_assets=json.loads((out/'shadow-assets.json').read_text())['models']
trace='static const unsigned shadow_peak_rects[]={'+','.join(str(a['peak_rectangles']) if a else '0' for a in shadow_assets)+'};\n'
trace+='static const unsigned shadow_asset_bytes[]={'+','.join(str(a['bytes']) if a else '0' for a in shadow_assets)+'};\n'
trace+='''static void vram_trace(const tutorial_state_t *s) {
 static FILE *shadow_scenes;static unsigned shadow_step=~0u;
 if(!shadow_scenes){shadow_scenes=fopen(SHADOW_SCENE_FILE,"wb");assert(shadow_scenes);}
 if(shadow_step!=tutorial_step()) {
  assert(fwrite(s,sizeof(*s),1,shadow_scenes)==1);fflush(shadow_scenes);shadow_step=tutorial_step();
 }
 unsigned bind_rects=0;
 for(unsigned side=0;side<2;++side)for(unsigned slot=1;slot<11;++slot) {
  const tutorial_unit_t *u=&s->units[side][slot];if(!u->active||!u->visible||!u->curse)continue;
  unsigned mask=2+side;
  if(u->flags&4){if(u->card>=683)continue;mask=SzDuel_GetCardConstInfo(u->card)->effectId!=0xffff;}
  bind_rects+=duel_card_mask_ranges[mask][1];
 }
 static unsigned bind_peak;
 if(bind_rects>bind_peak){bind_peak=bind_rects;printf("BIND_RECTS_PEAK %u %u\\n",tutorial_step(),bind_peak);}
 bool models[PRACTICE_MODEL_COUNT]={0},textures[PRACTICE_TEXTURE_COUNT]={0};models[2]=true;
 for(unsigned m=PRACTICE_STAGE_FIRST;m<PRACTICE_STAGE_FIRST+PRACTICE_STAGE_COUNT;++m)models[m]=true;
 for(unsigned i=0;i<49;++i)if(s->terrain[i]==8)models[PRACTICE_WALL_MODEL]=true;
 unsigned cards[10],count=0,shadow_rects=0,shadow_ram=0;
 for(unsigned side=0;side<2;++side)for(unsigned slot=0;slot<6;++slot) {
  const tutorial_unit_t *u=&s->units[side][slot];if(!u->active||!u->visible)continue;
  for(unsigned m=0;m<PRACTICE_MODEL_COUNT;++m)if(practice_cards[m]==u->card){models[m]=true;shadow_rects+=shadow_peak_rects[m];}
  if(slot){unsigned n=0;while(n<count&&cards[n]!=u->card)++n;if(n==count){assert(count<10);cards[count++]=u->card;}}
 }
 for(unsigned m=0;m<PRACTICE_MODEL_COUNT;++m)if(models[m])for(unsigned i=0;i<PRACTICE_TEXTURE_COUNT;++i)textures[i]|=practice_model_textures[m][i]!=0;
 for(unsigned m=0;m<PRACTICE_MODEL_COUNT;++m)if(models[m])shadow_ram+=shadow_asset_bytes[m];
 static unsigned shadow_rect_peak,shadow_ram_peak;
 if(shadow_rects>shadow_rect_peak){shadow_rect_peak=shadow_rects;printf("SHADOW_RECTS_PEAK %u %u\\n",tutorial_step(),shadow_rects);}
 if(shadow_ram>shadow_ram_peak){shadow_ram_peak=shadow_ram;printf("SHADOW_RAM_PEAK %u %u\\n",tutorial_step(),shadow_ram);}
 unsigned long long mask=0;for(unsigned m=0;m<PRACTICE_MODEL_COUNT;++m)if(models[m])mask|=1ULL<<m;
 static unsigned long long previous=~0ULL;
 if(mask!=previous){printf("RAM_MODELS %u %llx\\n",tutorial_step(),mask);previous=mask;}
 unsigned bytes=0;
#ifdef PRACTICE_COMPACT_VQ
 bool bundles[PRACTICE_TEXTURE_COUNT]={0};
 for(unsigned i=0;i<PRACTICE_TEXTURE_COUNT;++i)if(textures[i]) {
  if(practice_vq_owner[i])bundles[practice_vq_owner[i]-1]=true;
  else bytes+=practice_textures[i].bytes;
 }
 for(unsigned i=0;i<PRACTICE_TEXTURE_COUNT;++i)if(bundles[i])bytes+=practice_vq_bundles[i].bytes;
#else
 for(unsigned i=0;i<PRACTICE_TEXTURE_COUNT;++i)if(textures[i])bytes+=practice_textures[i].bytes;
#endif
 static unsigned capacity,peak;
 if(count>capacity)capacity=count;
 unsigned total=FIXED_BYTES+capacity*65536+bytes;
 if(total>peak){peak=total;printf("VRAM_PEAK %u %u %u %u\\n",tutorial_step(),bytes,capacity,total);}
}
'''.replace('FIXED_BYTES',str(fixed)).replace('SHADOW_SCENE_FILE',json.dumps(str(out/'shadow-lesson-states.bin')))
source=source.replace('static void camera_trace(',trace+'static void camera_trace(').replace('  camera_trace(s);','  vram_trace(s);camera_trace(s);')
p=out/'vram-duel-test.c';p.write_text(source)
build_log=next(out/name for name in ('host-build.log','renderer-build.log','compact-build.log','shadow-build.log','build-field-shading.log','build-ram-fit.log','build-world-vq.log','build-vram-fit.log') if (out/name).exists())
line=next(l for l in build_log.read_text().splitlines() if l.startswith('cc ') and 'tests/duel_test.c' in l and 'resident-host-test' in l)
args=shlex.split(line);output=args.index('-o')+1;prior_out=str(Path(args[output]).parent)
args=[a.replace(prior_out,str(out)) for a in args]
args=[str(p) if a=='tests/duel_test.c' else a for a in args];args[output]=str(out/'vram-lesson-host')
assert args[output]==str(out/'vram-lesson-host')
subprocess.run(args,cwd=native,check=True)
with (out/'vram-lesson-trace.log').open('w') as f:subprocess.run([str(out/'vram-lesson-host')],cwd=native,stdout=f,stderr=subprocess.STDOUT,check=True)
log=(out/'vram-lesson-trace.log').read_text();assert 'lesson_one_complete=1' in log
bind_rows=[list(map(int,l.split()[1:])) for l in log.splitlines() if l.startswith('BIND_RECTS_PEAK ')]
(out/'bind-lesson-budget.json').write_text(json.dumps({'mask_rectangles_peak':max((r[1] for r in bind_rows),default=0),'trace':bind_rows,'limits':['Lesson selftest states, not a runtime high-water measurement']},indent=2)+'\n')
rows=[list(map(int,l.split()[1:])) for l in log.splitlines() if l.startswith('VRAM_PEAK ')]
step,models,capacity,total=rows[-1];assert pool-total>=128*1024
report={'pvr_reserved_bytes':reserved,'texture_pool_bytes':pool,'ui_texture_bytes':ui,'loading_texture_bytes':loading_bytes,'picture_cache_bytes':5*picture_slot_bytes,'fixed_texture_bytes_excluding_field_cache':fixed,'field_card_capacity_peak':capacity,'field_card_reserved_peak_bytes':capacity*65536,'model_texture_bytes_at_peak':models,'lesson_texture_peak_bytes':total,'peak_step':hex(step),'texture_headroom_before_allocator_bytes':pool-total,'total_vram_payload_bytes':reserved+total,'geometry_capacity_unchanged_bytes':1572864,'trace':rows,'selection_sources':{str(p.relative_to(native)):hashlib.sha256(p.read_bytes()).hexdigest() for p in (native/'src/renderer/practice_video.inc',native/'src/renderer/practice_field_cards.inc')},'limits':['Host simulation of existing lesson-one selftest, not emulator or hardware execution','Texture sums exclude allocator overhead and fragmentation; main RAM and audio RAM peaks not measured','Other lessons and denser boards need separate residency budgets']}
report['shadow_rectangles_peak']=max(int(l.split()[2]) for l in log.splitlines() if l.startswith('SHADOW_RECTS_PEAK '))
report['shadow_resident_bytes_peak']=max(int(l.split()[2]) for l in log.splitlines() if l.startswith('SHADOW_RAM_PEAK '))
(out/'vram-budget.json').write_text(json.dumps(report,indent=2)+'\n')
print(f'PRACTICE VRAM BUDGET PASS lesson1=complete field_slots={capacity} UI_bytes={ui} textures_peak={total} texture_pool={pool} headroom={pool-total} total_vram={reserved+total} GPU=0')
