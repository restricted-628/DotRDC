/* DotRDC Renderer: PVR scene lifecycle, list submission and shared resources.
 * Scene implementations live in renderer/. This translation unit owns their
 * shared state; gameplay and asset preparation are separate consumers.
 * Public API: include/dotrdc_renderer.h.
 * Submission/resources: renderer/render_passes.inc and texture_io.inc.
 * Scenes: campaign_video.inc, dialogue_video.inc, map_video.inc,
 *         practice_video.inc (compact models, field and duel UI).
 * Independently compiled effects: renderer/effects.c.
 * Math policy: use SH4ZAM for new/reworked transforms and FPU kernels. KOS
 * owns graphics submission/resources; its matrix_t is storage at those API
 * boundaries, not a reason to compute a second matrix or copy between types.
 * The .inc scene files intentionally share this translation unit's private
 * resources. They are implementation sections, not separately linked APIs. */
#include <kos.h>
#include <dc/fs_iso9660.h>
#include <dc/gdrom_direct.h>
#include <dc/biosfont.h>
#include <dc/sh4zam.h>
#include <dc/pvr_frustum.h>
#include <dc/pvr_lighting.h>
#include <dc/pvr_chunk_render.h>
#include "practice.h"
#include "practice_assets.h"
#include "practice_view.h"
#include "tutorial.h"
#include "tutorial_assets.h"
#include "duel_ui.h"
#include "duel_ui_assets.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dotrdc_math.h"
#include "dotrdc_renderer.h"
#include "dotrdc_prefetch.h"
#include "loading_screen.h"
#include "loading_assets.h"
#include "title_assets.h"
#include "title_ornaments.h"
#include "title_presentation.h"
#include "opening.h"
#include "opening_assets.h"
#include "campaign_assets.h"
#include "campaign_scene.h"
#include "campaign_map.h"
#include "campaign_deck.h"
#include "custom_duel.h"
#include "campaign_deck_assets.h"
#include "map_assets.h"
#include "map_data.h"
#include "dialogue.h"
#include "dialogue_assets.h"
#include "profile.h"

#define FONT_SURFACE_INDEX GAME_TEXTURE_COUNT
#define SURFACE_COUNT (GAME_TEXTURE_COUNT + 1)
static pvr_mem_reservation_t texture_reservation;
static pvr_txr_surface_t surfaces[SURFACE_COUNT];
static pvr_poly_hdr_t title_headers[TITLE_TILE_COUNT], menu_header, menu_add_header, solid_header, font_header;
static pvr_txr_surface_t title_ornament_surfaces[2];
static pvr_poly_hdr_t title_ornament_headers[2];
static uint32_t title_palette[256];
static unsigned title_palette_shade, title_animation_frame;
static pvr_mem_reservation_t opening_reservation;
static pvr_txr_surface_t opening_surfaces[OPENING_TEXTURE_COUNT];
static pvr_poly_hdr_t opening_headers[OPENING_TEXTURE_COUNT];
static bool opening_renderer_init(void);
static void opening_draw(void);
static bool campaign_renderer_init(void);
static void campaign_renderer_release(void);
static bool dialogue_renderer_init(bool font_only);
static void dialogue_renderer_release(void);
static bool dialogue_cards_init(void);
static void dialogue_cards_release(void);
static bool dialogue_kaiba_init(void);
static void dialogue_kaiba_release(void);
static void dialogue_draw(void);
static void c401_draw(void);
static bool title_resident, opening_resident, campaign_resident, dialogue_resident, dialogue_ui_palette_resident, dialogue_cards_resident;
static bool dialogue_kaiba_resident,dialogue_font_only,map_resident,map_brest_resident,practice_resident;
static bool deck_model_resident;
static unsigned deck_model_card=CARD_NONE;
static bool map_leader_model_resident;
static unsigned map_leader_model_card=CARD_NONE;
static pvr_poly_hdr_t map_panel_headers[2];
static bool deck_model_open(unsigned card);
static void deck_model_draw(unsigned pass);
static void map_leader_model_draw(unsigned pass);
static void practice_geometry_close(void);
static unsigned practice_frame_drawn;
static bool practice_renderer_init(void);
static void practice_renderer_release(void);
static void practice_draw_world(unsigned pass);
static void practice_draw_shadows(void);
static bool practice_textures_prepare(void);
static void practice_draw_world_effects(void);
static void practice_field_draw(void);
static void practice_draw_overlay(void);
static void practice_report_frame(uint64_t elapsed_us,uint64_t wait_us);
static uint64_t map_frame_drawn;
static bool map_renderer_init(void);
static bool map_restore_palettes(void);
static void map_brest_prepare(bool wanted);
static bool map_prepare_leader(void);
static bool map_prepare_opponent(unsigned stage);
static unsigned map_opponent_stage(void);
static bool map_story_prepare(unsigned scene);
static bool map_math_selftest(void);
static void map_renderer_release(void);
static void map_brest_release(void);
static void map_draw_world(bool alpha);
static void map_draw_overlay(void);
static pvr_render_ticket_t last_render;
static unsigned practice_rendered_lesson;
static unsigned settled_frames;
static uint64_t renderer_frame_started,renderer_wait_us,renderer_prepared_at,renderer_prepared_wait;
static uint64_t campaign_models_us,campaign_effect_us,campaign_report_time;
static void campaign_draw_models(void);
static void campaign_draw_effect(void);
static float layer;
static uint32_t maple_confirm_pulse(unsigned frame) {
    unsigned phase=frame%32;
    unsigned alpha=phase<8?phase*32:phase<20?255:(32-phase)*21;
    return (alpha<<24)|0xffffffu;
}
static pvr_txr_surface_t loading_surface;
static pvr_poly_hdr_t loading_header,screen_cover_header;
static bool loading_ready,loading_allowed,loading_work,loading_hidden;
static uint64_t loading_last_present,loading_elapsed_us;
static bool loading_renderer_init(void);
#include "renderer/render_passes.inc"

static uint32_t crc32_vram_update(uint32_t crc,const void *memory,size_t size) {
    static const uint32_t table[16] = {
        0x00000000,0x1db71064,0x3b6e20c8,0x26d930ac,
        0x76dc4190,0x6b6b51f4,0x4db26158,0x5005713c,
        0xedb88320,0xf00f9344,0xd6d6a3e8,0xcb61b38c,
        0x9b64c2b0,0x86d3d2d4,0xa00ae278,0xbdbdf21c
    };
    const volatile uint8_t *p = memory;
    while(size--) {
        crc ^= *p++;
        crc = (crc >> 4) ^ table[crc & 15];
        crc = (crc >> 4) ^ table[crc & 15];
    }
    return crc;
}
static uint32_t crc32_vram(const void *memory,size_t size) {
    return ~crc32_vram_update(0xffffffff,memory,size);
}

static void renderer_loading_begin(void);
static void renderer_loading_checkpoint(void);
#define TEXTURE_IO_BEGIN() renderer_loading_begin()
#define TEXTURE_IO_CHECKPOINT() renderer_loading_checkpoint()
#include "renderer/texture_io.inc"
/* Ordinary file reads are bounded so the root thread can present loading
 * frames between reads. A filesystem call itself can still block. */
static bool renderer_read(FILE *file,void *memory,size_t bytes) {
    renderer_loading_begin();
    for(size_t offset=0;offset<bytes;) {
        size_t count=bytes-offset;if(count>16384)count=16384;
        if(fread((uint8_t *)memory+offset,1,count,file)!=count)return false;
        offset+=count;renderer_loading_checkpoint();
    }
    return fgetc(file)==EOF;
}
static uint32_t crc32_ram(const void *memory,size_t bytes) {
    uint32_t crc=0xffffffff;
    for(size_t offset=0;offset<bytes;) {
        size_t count=bytes-offset;if(count>64)count=64;
        dotrdc_prefetch(memory,bytes,offset+128);
        crc=crc32_vram_update(crc,(const uint8_t *)memory+offset,count);
        offset+=count;
        if(!(offset&16383))renderer_loading_checkpoint();
    }
    return ~crc;
}

static void texture_header(pvr_poly_hdr_t *header, int list, pvr_ptr_t texture,
                           int format, int width, int height) {
    pvr_poly_cxt_t context;
    pvr_poly_cxt_txr(&context, list, format | PVR_TXRFMT_TWIDDLED, width, height, texture, PVR_FILTER_NONE);
    context.gen.culling = PVR_CULLING_NONE;
    if(list==PVR_LIST_TR_POLY)context.depth.write=PVR_DEPTHWRITE_DISABLE;
    pvr_poly_compile(header, &context);
}

static bool title_assets_load(void) {
    size_t offsets[SURFACE_COUNT], bytes;
    for(unsigned i = 0; i < GAME_TEXTURE_COUNT; ++i) {
        const title_asset_t *asset = &title_assets[i];
        if(pvr_txr_surface_init(&surfaces[i], asset->width, asset->height,
             PVR_TXR_SURFACE_PAL8BPP, PVR_TXR_SURFACE_TWIDDLED, false) < 0
           || surfaces[i].byte_size != asset->bytes) return false;
    }
    if(pvr_txr_surface_plan_reservation(surfaces, GAME_TEXTURE_COUNT, 32, offsets, &bytes) < 0
       || pvr_mem_reservation_alloc(&texture_reservation, bytes) < 0) return false;
    for(unsigned i = 0; i < GAME_TEXTURE_COUNT; ++i) {
        if(pvr_txr_surface_bind_reservation(&surfaces[i], &texture_reservation, offsets[i]) < 0) return false;
    }
    for(unsigned i = 0; i < GAME_TEXTURE_COUNT; ++i) {
        const title_asset_t *asset = &title_assets[i];
        if(!load_direct(asset->path, asset->bytes, asset->crc, surfaces[i].vram)) return false;
        uint32_t format = pvr_txr_surface_pvr_format(&surfaces[i]) | PVR_TXRFMT_8BPP_PAL(asset->bank);
        if(i==MENU_TEXTURE_INDEX) {
            /* Ordered screen UI must not compete with the title's opaque
             * depth. In particular its first quad and the first background
             * tile both use z=1; KOS's default GREATER would reject the menu. */
            pvr_poly_cxt_t menu;
            pvr_poly_cxt_txr(&menu,PVR_LIST_TR_POLY,format|PVR_TXRFMT_TWIDDLED,
                            asset->width,asset->height,surfaces[i].vram,PVR_FILTER_NONE);
            menu.gen.culling=PVR_CULLING_NONE;
            menu.depth.comparison=PVR_DEPTHCMP_ALWAYS;
            menu.depth.write=PVR_DEPTHWRITE_DISABLE;
            pvr_poly_compile(&menu_header,&menu);
            menu.blend.dst=PVR_BLEND_ONE;
            pvr_poly_compile(&menu_add_header,&menu);
        } else texture_header(&title_headers[i],PVR_LIST_OP_POLY,
                              surfaces[i].vram,format,asset->width,asset->height);
    }
    /* Palette RAM is a register table, separate from texture VRAM. Only this
     * 2 KiB table is staged in main RAM; every texture's indices DMA directly. */
    uint32_t palette[512];
    FILE *file = fopen("/cd/ASSETS/COLORS.PAL", "rb");
    if(!file) return false;
    size_t read = fread(palette, 1, sizeof(palette), file);
    int extra = fgetc(file);
    fclose(file);
    if(read != sizeof(palette) || extra != EOF || crc32_vram(palette, sizeof(palette)) != GAME_PALETTE_CRC) return false;
    pvr_set_pal_format(PVR_PAL_ARGB8888);
    if(pvr_set_pal_entries(0, palette, 512) < 0) return false;
    const uint32_t font_palette[] = {0, 0xffffffff};
    if(pvr_set_pal_entries(512, font_palette, 2) < 0) return false;
    printf("DOTR PALETTE PASS bytes=%u crc=%08lx entries=512+2 format=ARGB8888\n",
           GAME_PALETTE_BYTES, (unsigned long)GAME_PALETTE_CRC);

    memcpy(title_palette,palette,sizeof(title_palette));title_palette_shade=0;
    title_animation_frame=0;
    for(unsigned i=0;i<2;++i) {
        const title_ornament_asset_t *a=&title_ornament_assets[i];
        if(pvr_txr_surface_alloc(&title_ornament_surfaces[i],a->width,a->height,
            PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_TWIDDLED,false)<0)return false;
        if(!load_direct(a->path,a->bytes,a->crc,title_ornament_surfaces[i].vram))return false;
        pvr_poly_cxt_t c;
        pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,pvr_txr_surface_pvr_format(&title_ornament_surfaces[i]),
                        a->width,a->height,title_ornament_surfaces[i].vram,PVR_FILTER_BILINEAR);
        c.gen.culling=PVR_CULLING_NONE;c.depth.comparison=PVR_DEPTHCMP_ALWAYS;
        c.depth.write=PVR_DEPTHWRITE_DISABLE;c.blend.dst=PVR_BLEND_ONE;
        pvr_poly_compile(&title_ornament_headers[i],&c);
    }
    title_resident=true;
    printf("DOTR TITLE ASSETS LOADED bytes=%lu free_vram=%lu\n", (unsigned long)bytes,(unsigned long)pvr_mem_available());
    return true;
}

static void title_prepare_palette(dotr_status_t status) {
    /* GS title mode subtracts up to 96 from the background's RGB. Palette
     * preparation reproduces this exactly without a fullscreen blend pass.
     * Palette registers are global: retire the prior render before changing. */
    unsigned shade=status.mode==DOTR_TITLE?status.menu_alpha*96/128:0;
    if(title_resident&&shade!=title_palette_shade) {
        if(last_render.id!=PVR_RENDER_ID_INVALID)
            assert(!pvr_render_ticket_wait(&last_render,PVR_RENDER_STAGE_COMPLETE,5000));
        uint32_t colors[256];
        for(unsigned i=0;i<256;++i) {
            uint32_t c=title_palette[i],d=c&0xff000000;
            for(unsigned shift=0;shift<24;shift+=8) {
                unsigned v=(c>>shift)&255;d|=(v>shade?v-shade:0)<<shift;
            }
            colors[i]=d;
        }
        assert(!pvr_set_pal_entries(0,colors,256));title_palette_shade=shade;
    }
}

bool dotrdc_renderer_init(void) {
    vid_set_mode(DM_640x480, PM_RGB565);
    if(!renderer_passes_init())return false;
    /* Match the framebuffer raster to the authored screen coordinates. */
    if(pvr_set_vertical_scale(1.0f)<0)return false;
    pvr_set_bg_color(0,0,0);
    if(pvr_txr_surface_alloc(&surfaces[FONT_SURFACE_INDEX],256,256,PVR_TXR_SURFACE_PAL4BPP,PVR_TXR_SURFACE_TWIDDLED,false)<0)return false;
    pvr_poly_cxt_t context;
    pvr_poly_cxt_col(&context, PVR_LIST_TR_POLY);
    context.gen.culling = PVR_CULLING_NONE;
    context.depth.write = PVR_DEPTHWRITE_DISABLE;
    pvr_poly_compile(&solid_header, &context);
    /* Printable ASCII in the same 32 KiB atlas; map HUD reuses it. */
    uint16_t *pixels=calloc(256*32,sizeof(*pixels));uint8_t *packed=calloc(256*32/2,1);
    if(!pixels||!packed) {free(pixels);free(packed);return false;}
    bfont_set_encoding(BFONT_CODE_ISO8859_1);
    for(unsigned row=0;row<6;++row) {
        char text[17];for(unsigned i=0;i<16;++i)text[i]=(char)(32+row*16+i);text[16]=0;
        memset(pixels,0,256*32*sizeof(*pixels));bfont_draw_str_ex(pixels,256,0xffff,0,16,false,text);
        for(unsigned j=0;j<256*32;j+=2)packed[j/2]=(pixels[j]!=0)|((pixels[j+1]!=0)<<4);
        if(pvr_txr_surface_upload_rect(&surfaces[FONT_SURFACE_INDEX],0,0,row*32,256,32,packed,128)<0) {free(pixels);free(packed);return false;}
    }
    free(pixels); free(packed);
    texture_header(&font_header, PVR_LIST_TR_POLY, surfaces[FONT_SURFACE_INDEX].vram,
                   pvr_txr_surface_pvr_format(&surfaces[FONT_SURFACE_INDEX]) | PVR_TXRFMT_4BPP_PAL(32), 256, 256);
    printf("DOTR SHARED FONT bytes=32768\n");
    return loading_renderer_init() && map_math_selftest() && title_assets_load();
}

/* This presenter is the sole scene producer. The last submitted ticket retires
 * every preceding sample before descriptors or VRAM can be released/reused. */
static void renderer_stats(const char *phase) {
    pvr_stats_t stats;
    pvr_pipeline_status_t pipeline;
    if(pvr_get_stats(&stats)==0)
        printf("DOTR PVR STATS phase=%s vertex_last=%lu vertex_peak=%lu vertex_capacity=%u free_vram=%lu\n",
               phase,(unsigned long)stats.vtx_buffer_used,(unsigned long)stats.vtx_buffer_used_max,
               1536u*1024,(unsigned long)pvr_mem_available());
    if(pvr_get_pipeline_status(&pipeline)==0)
        printf("DOTR PVR PIPELINE faults=%lx fault_count=%lu completed=%llu displayed=%llu\n",
            (unsigned long)pipeline.faults.mask,(unsigned long)pipeline.faults.sequence,
            (unsigned long long)pipeline.completed_render_id,(unsigned long long)pipeline.displayed_render_id);
    fflush(stdout);
}
static void release_surfaces(const char *name,pvr_txr_surface_t *items,unsigned count,pvr_mem_reservation_t *reservation) {
    size_t bytes=reservation->capacity;
    for(unsigned i=0;i<count;++i)pvr_txr_surface_release(&items[i]);
    pvr_mem_reservation_release(reservation);
    printf("DOTR ASSETS RELEASED group=%s bytes=%lu free_vram=%lu\n",name,(unsigned long)bytes,(unsigned long)pvr_mem_available());
}
static bool renderer_assets_prepare(int mode) {
    bool campaign=mode==DOTR_CAMPAIGN;
    bool want_practice=mode==DOTR_DUEL&&practice_state()->active;
    bool want_title=!campaign&&!want_practice&&mode!=DOTR_CUSTOM;
    bool want_map=campaign&&campaign_map_state()->active;
    bool deck_open=(want_map&&campaign_map_state()->panel==MAP_DECK)||
        (mode==DOTR_CUSTOM&&custom_duel_state()->editing);
    unsigned want_deck_card=deck_open?campaign_deck_state()->view_card:CARD_NONE;
    bool change_deck_view=want_deck_card!=deck_model_card;
    unsigned want_leader_card=want_map&&want_deck_card==CARD_NONE?campaign_deck_leader():CARD_NONE;
    bool change_map_leader=want_leader_card!=map_leader_model_card;
    const campaign_flow_t *flow=&campaign_map_state()->flow;
    bool want_brest=want_map&&!campaign_map_state()->faction&&
        flow->phase>=CAMPAIGN_FLOW_ARRIVAL_REVEAL&&flow->phase<=CAMPAIGN_FLOW_BREST_EXIT&&
        (flow->scene==100||flow->scene==11020);
    bool want_stone=campaign&&!want_map;
    bool want_opening=campaign&&!opening_state()->complete;
    /* C401 and Simon share the opening's mode, not a second load boundary.
     * Stage their textures while New Game's original loading gate is active.
     * Palette bank 3 still belongs to C400 until the dialogue UI appears. */
    bool want_map_font=want_map||(want_practice&&tutorial_state()->live);
    bool want_dialogue=want_stone||want_map_font;
    bool change_dialogue=dialogue_resident&&want_dialogue&&dialogue_font_only!=want_map_font;
    bool want_ui=want_stone&&dialogue_state()->phase!=DIALOGUE_WAIT;
    bool want_cards=want_stone&&dialogue_wants_cards();
    bool want_kaiba=want_stone&&dialogue_wants_kaiba();
    bool new_lesson=want_practice&&practice_resident&&practice_rendered_lesson!=practice_state()->lesson;
    if(!change_deck_view&&!change_map_leader&&!new_lesson&&!change_dialogue&&practice_resident==want_practice && map_resident==want_map && title_resident==want_title && opening_resident==want_opening && campaign_resident==want_stone && dialogue_resident==want_dialogue && dialogue_ui_palette_resident==want_ui && dialogue_cards_resident==want_cards && dialogue_kaiba_resident==want_kaiba) {
        map_brest_prepare(want_brest);return true;
    }
    if(last_render.id!=PVR_RENDER_ID_INVALID) {
        if(pvr_render_ticket_wait(&last_render,PVR_RENDER_STAGE_COMPLETE,5000)<0)return false;
        pvr_render_stage_t stage;
        if(pvr_render_ticket_get_stage(&last_render,&stage)<0 || stage<PVR_RENDER_STAGE_COMPLETE)return false;
        printf("DOTR ASSETS RETIRED ticket=%llu stage=%d\n",(unsigned long long)last_render.id,stage);
    }
    renderer_stats("transition");
    if(change_deck_view&&deck_model_resident) {
        practice_geometry_close();deck_model_resident=false;
    }
    if(change_map_leader&&map_leader_model_resident) {
        practice_geometry_close();map_leader_model_resident=false;
    }
    if(title_resident&&!want_title) {
        release_surfaces("title",surfaces,GAME_TEXTURE_COUNT,&texture_reservation);
        for(unsigned i=0;i<2;++i)pvr_txr_surface_release(&title_ornament_surfaces[i]);
        memset(title_headers,0,sizeof(title_headers));memset(&menu_header,0,sizeof(menu_header));title_resident=false;
    }
    if(opening_resident&&!want_opening) {
        release_surfaces("narration",opening_surfaces,OPENING_TEXTURE_COUNT,&opening_reservation);
        memset(opening_headers,0,sizeof(opening_headers));opening_resident=false;
    }
    if(dialogue_cards_resident&&!want_cards)dialogue_cards_release();
    if(dialogue_kaiba_resident&&!want_kaiba)dialogue_kaiba_release();
    if(dialogue_resident&&(!want_dialogue||change_dialogue))dialogue_renderer_release();
    if(campaign_resident&&!want_stone)campaign_renderer_release();
    if(!want_brest)map_brest_prepare(false);
    if(map_resident&&!want_map)map_renderer_release();
    if(practice_resident&&(!want_practice||new_lesson))practice_renderer_release();
    if(!practice_resident&&want_practice) {
        if(!practice_renderer_init())return false;
        practice_rendered_lesson=practice_state()->lesson;
    }
    if(!title_resident&&want_title&&!title_assets_load())return false;
    if(!opening_resident&&want_opening&&!opening_renderer_init())return false;
    if(!campaign_resident&&want_stone&&!campaign_renderer_init())return false;
    if(!dialogue_resident&&want_dialogue&&!dialogue_renderer_init(want_map_font))return false;
    if(!map_resident&&want_map&&!map_renderer_init())return false;
    if(want_brest)map_brest_prepare(true);
    if(want_ui&&!dialogue_ui_palette_resident) {
        /* C400 has retired before dialogue; replace bank 3 after the same
         * render-ticket fence that protects texture residency changes. */
        if(pvr_set_pal_entries(768,dialogue_ui_palette,256)<0)return false;
        dialogue_ui_palette_resident=true;
    }
    if(!want_ui)dialogue_ui_palette_resident=false;
    if(want_cards&&!dialogue_cards_resident&&!dialogue_cards_init())return false;
    if(want_kaiba&&!dialogue_kaiba_resident&&!dialogue_kaiba_init())return false;
    if(change_deck_view) {
        deck_model_card=want_deck_card;
        if(deck_model_card!=CARD_NONE) {
            deck_model_resident=deck_model_open(deck_model_card);
        }
    }
    if(change_map_leader) {
        map_leader_model_card=want_leader_card;
        if(want_leader_card!=CARD_NONE)map_leader_model_resident=deck_model_open(want_leader_card);
    }
    settled_frames=0;
    renderer_stats(campaign?(want_opening?"narration":want_stone?"stone":"map"):"title");
    return true;
}

#include "renderer/card_projection_video.inc"
static void quad(const pvr_poly_hdr_t *header, float x, float y, float w, float h,
                 float u0, float v0, float u1, float v1, uint32_t color) {
    if(card_projection_quad(header,x,y,w,h,u0,v0,u1,v1,color))return;
    float z = layer++;
    const pvr_vertex_t vertices[4] __attribute__((aligned(32))) = {
        {.flags=PVR_CMD_VERTEX,.x=x,.y=y,.z=z,.u=u0,.v=v0,.argb=color},
        {.flags=PVR_CMD_VERTEX,.x=x+w,.y=y,.z=z,.u=u1,.v=v0,.argb=color},
        {.flags=PVR_CMD_VERTEX,.x=x,.y=y+h,.z=z,.u=u0,.v=v1,.argb=color},
        {.flags=PVR_CMD_VERTEX_EOL,.x=x+w,.y=y+h,.z=z,.u=u1,.v=v1,.argb=color},
    };
    assert(pvr_prim(header, sizeof(*header)) == 0);
    assert(pvr_prim(vertices, sizeof(vertices)) == 0);
}
static void rect(float x, float y, float w, float h, uint32_t color) {
    quad(&solid_header, x,y,w,h,0,0,0,0,color);
}
static void font_text_scaled(const char *text,float x,float y,float scale,uint32_t color) {
    for(;*text;++text,x+=BFONT_THIN_WIDTH*scale) {
        unsigned c=(unsigned char)*text;if(c<32||c>127)c='?';c-=32;
        float u=(c%16)*BFONT_THIN_WIDTH,v=(c/16)*32;
        quad(&font_header,x,y,BFONT_THIN_WIDTH*scale,24*scale,u/256,v/256,(u+BFONT_THIN_WIDTH)/256,(v+24)/256,color);
    }
}
static void font_text(const char *text,float x,float y,uint32_t color) {
    font_text_scaled(text,x,y,1,color);
}
#include "renderer/lancaster_ending_video.inc"
#include "renderer/loading_video.inc"
#include "renderer/title_video.inc"
static void map_draw_deck(unsigned step);
static void custom_duel_draw(void) {
    const custom_duel_t *c=custom_duel_state();
    if(c->editing) {map_draw_deck(8);return;}
    static const char *const labels[]={"Opponent","Deck","Field","Starting LP","Summon charge","Your leader abilities","Save to VMU"};
    char values[CUSTOM_ROWS][24];
    snprintf(values[0],sizeof(values[0]),"%s",custom_duel_master_name(c->master));
    snprintf(values[1],sizeof(values[1]),"Deck %d",(int)SzData_GetCurrentDeck(0)+1);
    snprintf(values[2],sizeof(values[2]),"Field %u",c->field+1);
    snprintf(values[3],sizeof(values[3]),"%u",c->life);
    snprintf(values[4],sizeof(values[4]),"%u",c->charge);
    snprintf(values[5],sizeof(values[5]),"%s",c->abilities?"On":"Off");
    values[CUSTOM_SAVE][0]='\0';
    rect(0,0,640,480,0xff131d2c);
    rect(22,26,596,2,0xffd8b052);
    font_text("CUSTOM DUEL",32,44,0xfff6dfa5);
    for(unsigned i=0;i<CUSTOM_ROWS;++i) {
        float y=96+i*36;
        rect(32,y,576,34,i==c->row?0xff56607b:0xff1d2e42);
        font_text(labels[i],45,y+7,0xffffffff);
        font_text(values[i],340,y+7,0xfff6dfa5);
    }
    if(c->notice)font_text_scaled(c->notice,34,360,.8f,0xfff6dfa5);
    font_text_scaled("Left/Right Change   A Select   Start Duel   B Return",34,416,.8f,0xffffffff);
}
void dotrdc_renderer_begin(dotr_status_t status, bool title_seen) {
    (void)title_seen;
    uint64_t waiting=timer_us_gettime64();
    renderer_frame_started=renderer_prepared_at?renderer_prepared_at:waiting;
    renderer_prepared_at=0;
    campaign_models_us=campaign_effect_us=0;
    assert(pvr_wait_ready() == 0);
    renderer_wait_us=renderer_prepared_wait+timer_us_gettime64()-waiting;
    title_prepare_palette(status);
    loading_hidden=dotr_loading_active()&&gameState.field_22c.field_4>=3;
    if(loading_hidden) {
        map_frame_drawn=0;practice_frame_drawn=0;
        loading_scene_begin();return;
    }
    bool practice_world=practice_resident&&tutorial_state()->entry_fade<TUTORIAL_ENTRY_FADE_MAX;
    bool map_world=map_resident&&deck_model_card==CARD_NONE&&campaign_map_state()->flow.phase!=CAMPAIGN_FLOW_END_MOVIE;
    map_frame_drawn=map_resident?campaign_map_frame_token():0;
    if(status.mode==DOTR_CAMPAIGN && campaign_scene()->step==11 && ++settled_frames==120)renderer_stats("stone-stable");
    pvr_set_bg_color(0,0,0);
    pvr_scene_begin();
    layer = 1;
    assert(pvr_list_begin(PVR_LIST_OP_POLY) == 0);
    if(practice_world)practice_draw_world(0);
    if(map_world)map_leader_model_draw(0);
    if(deck_model_resident)deck_model_draw(0);
    for(unsigned i = 0; title_resident && status.mode==DOTR_TITLE && i < TITLE_TILE_COUNT; ++i) {
        const title_asset_t *asset = &title_assets[i];
        quad(&title_headers[i], asset->x,asset->y*(480.0f/448),asset->width,asset->height*(480.0f/448),0,0,1,1,0xffffffff);
    }
    assert(pvr_list_finish() == 0);
    assert(pvr_list_begin(PVR_LIST_OP_MOD) == 0);
    if(practice_world)practice_draw_shadows();
    assert(pvr_list_finish() == 0);
    assert(pvr_list_begin(PVR_LIST_PT_POLY) == 0);
    if(campaign_resident) {
        uint64_t began=timer_us_gettime64();
        campaign_draw_models();
        campaign_models_us=timer_us_gettime64()-began;
    }
    if(map_world)map_draw_world(false);
    if(map_world)map_leader_model_draw(1);
    if(practice_world)practice_draw_world(1);
    if(deck_model_resident)deck_model_draw(1);
    renderer_translucent_pass_begin();
    if(practice_world)practice_field_draw();
    renderer_translucent_pass_begin();
    if(practice_world) {practice_draw_world(2);practice_draw_world_effects();}
    if(deck_model_resident)deck_model_draw(2);
    if(map_world)map_draw_world(true);
    if(map_world)map_leader_model_draw(2);
    renderer_overlay_begin();
    if(practice_resident) {practice_draw_overlay();return;}
    if(deck_model_card!=CARD_NONE) {map_draw_deck(8);return;}
    if(status.mode == DOTR_CAMPAIGN) { opening_draw(); return; }
    if(status.mode == DOTR_CUSTOM) {custom_duel_draw();return;}
    if(status.mode==DOTR_TITLE)title_draw_menu(status);
    if(status.unavailable) {
        rect(48,192,544,96,0xff000000);
        const char *message=status.memory_job==0?campaign_save_message(campaign_save_load_status()):
            status.memory_job==3?"CUSTOM DUEL NEEDS A SAVED DECK":"MENU UNAVAILABLE";
        const char *action="PRESS B TO RETURN";
        font_text(message,(640-strlen(message)*BFONT_THIN_WIDTH)/2,208,0xffffffff);
        font_text(action,(640-strlen(action)*BFONT_THIN_WIDTH)/2,248,0xffffffff);
    }
}
void dotrdc_renderer_fade(const u8 color[4]) {
    if(!color[3]) return;
    unsigned a = color[3] > 128 ? 255 : color[3] * 255u / 128u;
    /* Resident fades cover the final UI too, independent of card projection
     * and any depth left by screen-space packets. */
    assert(pvr_prim(&screen_cover_header,sizeof(screen_cover_header))==0);
    loading_quad(0,0,640,480,0,0,0,0,(a<<24)|(color[2]<<16)|(color[1]<<8)|color[0]);
}
void dotrdc_renderer_finish(void) {
    assert(pvr_list_finish() == 0);
    assert(pvr_scene_finish_tracked(&last_render) == 0);
    if(map_frame_drawn)campaign_map_frame_submitted(map_frame_drawn);
    if(practice_frame_drawn) {tutorial_frame_submitted(practice_frame_drawn);practice_frame_drawn=0;}
    if(practice_resident&&!loading_hidden)
        practice_report_frame(timer_us_gettime64()-renderer_frame_started,renderer_wait_us);
    if(campaign_resident&&!loading_hidden) {
        uint64_t now=timer_us_gettime64();
        if(!campaign_report_time||now-campaign_report_time>=10000000) {
            campaign_report_time=now;
            const campaign_scene_t *s=campaign_scene();
            printf("DOTR CAMPAIGN FRAME us=%llu wait=%llu models=%llu clouds=%llu step=%d camera=%d opening_done=%d\n",
                (unsigned long long)(now-renderer_frame_started),(unsigned long long)renderer_wait_us,
                (unsigned long long)campaign_models_us,(unsigned long long)campaign_effect_us,
                s->step,s->camera_mode,opening_state()->complete);
        }
    }
}


static bool opening_renderer_init(void) {
    size_t offsets[OPENING_TEXTURE_COUNT], bytes;
    for(unsigned i=0;i<OPENING_TEXTURE_COUNT;++i) {
        const opening_asset_t *a = &opening_assets[i];
        if(pvr_txr_surface_init(&opening_surfaces[i], a->width, a->height,
           i == OPENING_FONT_INDEX ? PVR_TXR_SURFACE_PAL4BPP : PVR_TXR_SURFACE_ARGB1555,
           PVR_TXR_SURFACE_TWIDDLED, false) < 0 || opening_surfaces[i].byte_size != a->bytes) return false;
    }
    if(pvr_txr_surface_plan_reservation(opening_surfaces, OPENING_TEXTURE_COUNT, 32, offsets, &bytes) < 0
       || pvr_mem_reservation_alloc(&opening_reservation, bytes) < 0) return false;
    for(unsigned i=0;i<OPENING_TEXTURE_COUNT;++i) {
        const opening_asset_t *a = &opening_assets[i];
        if(pvr_txr_surface_bind_reservation(&opening_surfaces[i], &opening_reservation, offsets[i]) < 0
           || !load_direct(a->path, a->bytes, a->crc, opening_surfaces[i].vram)) return false;
        unsigned format = pvr_txr_surface_pvr_format(&opening_surfaces[i]);
        if(i == OPENING_FONT_INDEX) format |= PVR_TXRFMT_4BPP_PAL(33);
        texture_header(&opening_headers[i], PVR_LIST_TR_POLY, opening_surfaces[i].vram, format, a->width, a->height);
    }
    if(pvr_set_pal_entries(528, opening_palette, 16) < 0) return false;
    opening_resident=true;
    printf("DOTR OPENING PVR READY bytes=%lu staging_bytes=0 free_vram=%lu\n", (unsigned long)bytes, (unsigned long)pvr_mem_available());
    return true;
}

static uint32_t white_alpha(float alpha) {
    if(alpha < 0) alpha = 0;
    if(alpha > 128) alpha = 128;
    return ((unsigned)(alpha * (255.0f/128)) << 24) | 0xffffff;
}
static void gradient_quad(const pvr_poly_hdr_t *header, float x, float y, float w, float h,
                          float u0, float v0, float u1, float v1, const float alpha[4]) {
    float z = layer++;
    const float scale = 480.0f/448;
    const pvr_vertex_t vertices[4] __attribute__((aligned(32))) = {
        {.flags=PVR_CMD_VERTEX,.x=x,.y=y*scale,.z=z,.u=u0,.v=v0,.argb=white_alpha(alpha[0])},
        {.flags=PVR_CMD_VERTEX,.x=x+w,.y=y*scale,.z=z,.u=u1,.v=v0,.argb=white_alpha(alpha[1])},
        {.flags=PVR_CMD_VERTEX,.x=x,.y=(y+h)*scale,.z=z,.u=u0,.v=v1,.argb=white_alpha(alpha[2])},
        {.flags=PVR_CMD_VERTEX_EOL,.x=x+w,.y=(y+h)*scale,.z=z,.u=u1,.v=v1,.argb=white_alpha(alpha[3])},
    };
    assert(pvr_prim(header, sizeof(*header)) == 0);
    assert(pvr_prim(vertices, sizeof(vertices)) == 0);
}
static float text_alpha(const s16 a[4], float x, float y) {
    /* Same two-triangle interpolation as the original four-corner packet. */
    if(x+y <= 1) return a[0]+x*(a[1]-a[0])+y*(a[2]-a[0]);
    return a[3]+(1-x)*(a[2]-a[3])+(1-y)*(a[1]-a[3]);
}
static void opening_draw(void) {
    if(map_resident) {map_draw_overlay();return;}
    const opening_state_t *s = opening_state();
    if(s->complete)c401_draw();
    unsigned cover=campaign_scene()->cloud*255u/4096;
    /* Taku_Camp_Clouds suppresses its cover in 10040 after event step 1. */
    if(campaign_scene()->step>=8)cover=0;
    unsigned color=campaign_scene()->camera_mode==1?0x000020:0;
    if(cover)rect(0,0,640,480,(cover<<24)|color);
    uint64_t cloud_started=timer_us_gettime64();
    campaign_draw_effect();
    campaign_effect_us=timer_us_gettime64()-cloud_started;
    if(s->talkPage >= 3 && !s->complete) {
        for(unsigned i=0;i<OPENING_FONT_INDEX;++i) {
            const opening_asset_t *a = &opening_assets[i];
            int image = a->image, t = s->unk542C[image];
            int x=0,y=0,width=256;
            switch(image) {
            case 0: x=640-t*512/100; y=t*300/100-200; width=384; break;
            case 1: x=t*448/100-256; y=t*200/100-100; break;
            case 2: x=640-t*448/100; y=300-t*200/100; break;
            case 3: x=64; y=100; width=512; break;
            case 4: x=t*448/100-256; y=300-t*200/100; break;
            }
            for(int strip=0;strip<2;++strip) {
                int v0=strip ? 184 : 0, v1=strip ? 256 : 184;
                float left=x+a->x, top=y+v0, w=a->width, h=v1-v0;
                float opacity=64;
                if(image == 3) {
                    int l=256-t*256/100, r=256+t*256/100;
                    int upper=t*(v0-128)/100+128, lower=t*(v1-128)/100+128;
                    left=x+l+a->x*(r-l)/(float)width;
                    w=a->width*(r-l)/(float)width; top=y+upper; h=lower-upper;
                    if(t > 100) opacity=64-(t-100)*64/100;
                }
                if(w <= 0 || h <= 0) continue;
                const float alpha[4] = {opacity,opacity,strip ? 0 : opacity,strip ? 0 : opacity};
                gradient_quad(&opening_headers[i],left,top,w,h,0,v0/256.0f,1,v1/256.0f,alpha);
            }
        }
    }
    unsigned flash=c401_flash_alpha();
    if(flash)rect(0,0,640,480,(flash<<24)|0xc8dcff);
    float bar=s->complete?(float)dialogue_state()->bar:(float)opening_bar_height(s);
    rect(0,0,640,bar*(480.0f/448),0xff000000);
    rect(0,(448-bar)*(480.0f/448),640,bar*(480.0f/448),0xff000000);
    if(s->complete) {
        dialogue_draw();
        if(dialogue_state()->phase==DIALOGUE_DEPART)
            rect(0,0,640,480,(dialogue_state()->departure_cover*255u/4096)<<24);
        return;
    }
    const opening_message_t *message = NULL;
    for(unsigned i=0;i<OPENING_PAGE_COUNT;++i)
        if(opening_messages[i].page == s->talkPage) message = &opening_messages[i];
    if(!message) return;
    for(unsigned i=0;i<message->count;++i) {
        const opening_glyph_t *g=&opening_glyphs[message->start+i];
        float x0=g->x/(float)message->width, x1=(g->x+g->w)/(float)message->width;
        float y0=g->y/(float)message->height, y1=(g->y+22)/(float)message->height;
        const s16 *a=s->unk5380[0];
        const float alpha[4]={text_alpha(a,x0,y0),text_alpha(a,x1,y0),text_alpha(a,x0,y1),text_alpha(a,x1,y1)};
        gradient_quad(&opening_headers[OPENING_FONT_INDEX],89+g->x,336+g->y,g->w,22,
                      g->u/256.0f,g->v/256.0f,(g->u+g->w)/256.0f,(g->v+22)/256.0f,alpha);
    }
}

#include "renderer/campaign_video.inc"

#include "renderer_effects.h"
#include "renderer/dialogue_video.inc"

#include "renderer/map_video.inc"

#include "renderer/practice_video.inc"

bool dotrdc_renderer_cache_check(void) {
    /* Admit and verify the real lighting workspace before music or the
     * opening begins. Static translations and backing live until shutdown. */
    if(!practice_light_workspace_open())return false;
    practice_light_workspace_close();
    puts("DOTR RENDER WORKSPACE BOOT PASS");
    return true;
}
