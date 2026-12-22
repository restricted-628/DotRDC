#ifndef DOTR_PRACTICE_ACTOR_PAGE_H
#define DOTR_PRACTICE_ACTOR_PAGE_H

#include "practice_actor_assets.h"
#include "practice_palette.h"
#include <errno.h>
#include <stddef.h>

/* The resident index authenticates each small recipe. No pointers on disc.
 * Logical MONSTER references are resolved by libAFS, just like inline actors. */
typedef struct {
    dotr_actor_texture_plan_t motion;
    dotr_actor_pair_t pair;
    const dotr_actor_pair_t *second;
} dotr_field_blink_t;

typedef struct {
    uint16_t xax, physical;
    dotr_model_extent_t range;
    const dotr_field_blink_t *blink;
    const dotr_sheet_program_t *program;
} dotr_actor_page_ref_t;

enum { DOTR_PAGE_CLIPS = 7, DOTR_PAGE_IMAGES = 5 + DOTR_PAGE_CLIPS };

typedef struct {
    uint16_t xax, physical, nodes, count;
    struct { uint16_t frames, channels; } clip[DOTR_PAGE_CLIPS];
    dotr_actor_surface_extent_t surface[DOTR_ACTOR_SURFACES];
    uint8_t identifier[DOTR_ACTOR_SURFACES], book_quads[DOTR_ACTOR_SURFACES];
    /* Five bodies, seven clip slots, count textures; then translation and spheres. */
    dotr_model_extent_t extent[];
} dotr_actor_page_t;

_Static_assert(offsetof(dotr_actor_page_t, extent) == 156 &&
               sizeof(dotr_model_extent_t) == 44, "field recipe layout");

/* Only call after successful digest verification. Keep the page through
 * mesh retirement: the bounds are borrowed, not another heap allocation. */
static inline int dotr_actor_page_open(dotr_practice_actor_plan_t *plan,
        const dotr_actor_page_ref_t *ref, const dotr_actor_page_t *page, size_t bytes) {
    if(bytes < sizeof(*page) || bytes > 6144 || bytes != ref->range.logical_bytes ||
       page->xax != ref->xax || page->physical != ref->physical ||
       page->nodes < 2 || page->nodes > DOTR_ACTOR_MAX_NODES ||
       !page->count || page->count > DOTR_ACTOR_SURFACES ||
       bytes != sizeof(*page) + (DOTR_PAGE_IMAGES + page->count)*sizeof(*page->extent) +
                (1u + 4u*page->nodes)*sizeof(float))
        return -EBADMSG;

    dotr_practice_actor_plan_t p = {
        .kind = 4, .xax = page->xax, .physical_id = page->physical,
        .node_count = page->nodes, .surface_count = page->count,
        .inline_bounds = page->extent + DOTR_PAGE_IMAGES + page->count,
        .body = {0, 1, 2, 3, 4, DOTR_ACTOR_NO_EXTENT}
    };
    for(unsigned i = 0; i < DOTR_ACTOR_MOTIONS; ++i)
        p.motion[i].extent = DOTR_ACTOR_NO_EXTENT;
    for(unsigned i = 0; i < DOTR_PAGE_CLIPS; ++i) {
        const unsigned channels = page->clip[i].channels;
        if((i == 1 || i == 3 || (page->physical == 671 && i >= 4)) &&
           !channels && !page->clip[i].frames)
            continue;
        if((channels != 2 && channels != 3) || !page->clip[i].frames)
            return -EBADMSG;
        p.motion[i] = (dotr_actor_motion_extent_t){5+i, page->clip[i].frames, channels};
    }
    p.program = ref->program;
    if(p.program && (ref->blink || p.program->tracks_count > DOTR_SHEET_TRACKS ||
        p.program->group_count > DOTR_SHEET_GROUPS || p.program->image_count > page->count))
        return -EBADMSG;
    for(unsigned i = 0; i < page->count; ++i) {
        const dotr_actor_surface_extent_t *s = page->surface+i;
        const dotr_model_extent_t *e = page->extent + DOTR_PAGE_IMAGES+i;
        const unsigned entries = 4u * page->book_quads[i];
        const unsigned pixels = (unsigned)s->width * s->height;
        bool graded = false;
        for(unsigned j=0; p.program && j<p.program->image_count; ++j) {
            const dotr_sheet_image_t *sheet = p.program->images+j;
            if(sheet->surface >= page->count || !sheet->width || !sheet->height ||
               sheet->image.logical_bytes != 2u*sheet->width*sheet->height ||
               sheet->image.logical_bytes != sheet->image.stored_bytes)
                return -EBADMSG;
            if(sheet->surface == i) graded = sheet->graded;
        }
        if((i && page->identifier[i] <= page->identifier[i-1]) ||
           s->extent != (e->offset >> 16) || s->extent == DOTR_ACTOR_NO_EXTENT ||
           !(s->extent & 0x8000) || !s->width || !s->height ||
           s->width > 1024 || s->height > 1024 || entries > 256 ||
           (entries ? 8u*entries + pixels/4 : graded ? pixels+1024 : 2u*pixels) != e->logical_bytes)
            return -EBADMSG;
        p.surface[i] = *s;
    }
    if(ref->blink) {
        const dotr_actor_texture_plan_t *motion = &ref->blink->motion;
        unsigned i = motion->surface;
        const dotr_actor_cycle_t *cycle = motion->cycle;
        if(i >= page->count || page->book_quads[i])
            return -EBADMSG;
        if(cycle && !cycle->second) {
            if(!cycle->count || cycle->count > 4 || motion->track_count != 1 ||
               cycle->phases != motion->tracks[0].cells || (cycle->phases != 3 && cycle->phases != 6))
                return -EBADMSG;
            if(cycle->phases == 6 && (ref->blink->pair.extent != p.surface[i].extent ||
               ref->blink->pair.images.logical_bytes != page->extent[DOTR_PAGE_IMAGES+i].logical_bytes))
                return -EBADMSG;
        } else {
            if(ref->blink->pair.extent != p.surface[i].extent ||
               ref->blink->pair.images.logical_bytes != 2u*page->extent[DOTR_PAGE_IMAGES+i].logical_bytes)
                return -EBADMSG;
            if(cycle) {
                i = cycle->second;
                if(cycle->phases != 4 || motion->track_count != 2 || !ref->blink->second ||
                   i >= page->count || page->book_quads[i] || ref->blink->second->extent != p.surface[i].extent ||
                   ref->blink->second->images.logical_bytes != 2u*page->extent[DOTR_PAGE_IMAGES+i].logical_bytes)
                    return -EBADMSG;
            }
        }
        p.animation = motion;
    }
    *plan = p;
    return 0;
}
#endif
