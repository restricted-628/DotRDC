/* Host-only: visit resolved texture sources, not just the base AFS records.
 * Budget a raw fallback for each profile-dependent indexed replacement. */
#include <stdio.h>
#include <stdlib.h>
#include "dreamcast/model_pose.h"
#include "practice_actor_plan.inc"
#include "practice_palette.inc"

#define COUNT(a) (sizeof(a)/sizeof(*(a)))

static void visit(const dotr_practice_actor_plan_t *p, const dotr_actor_page_t *page,
                  const dotr_field_blink_t *blink) {
    for(unsigned i = 0; i < p->surface_count; ++i) {
        const dotr_actor_surface_extent_t *s = p->surface + i;
        const dotr_model_extent_t *e = page ? page->extent+DOTR_PAGE_IMAGES+i : dotr_actor_extents+s->extent;
        unsigned width = s->width, height = s->height, frames = 1;
        const char *file = "monster";
        int graded = 0;
        const dotr_actor_texture_plan_t *m = p->animation;
        if(p->secondary && p->secondary->surface == i) m = p->secondary;
        if(p->tertiary && p->tertiary->surface == i) m = p->tertiary;
        const dotr_actor_cycle_t *c = m ? m->cycle : NULL;
        for(unsigned j=0; p->program && j<p->program->image_count; ++j) {
            const dotr_sheet_image_t *sheet = p->program->images+j;
            if(sheet->surface != i) continue;
            file = "actors";
            e = &sheet->image;
            width = sheet->width;
            height = sheet->height;
            graded = sheet->graded;
            m = NULL;
            break;
        }
        if(m && (m->surface == i || (c && c->second && c->second == i))) {
            if(m->atlas) {
                file = "palette";
                e = &m->atlas->image;
                width = height = m->atlas->side;
            } else if(blink && (!c || c->second || c->phases == 6)) {
                file = "actors";
                e = i == m->surface ? &blink->pair.images : &blink->second->images;
                frames = c && !c->second ? 1 : 2;
            } else if(!c) {
                size_t j = 0;
                while(j<COUNT(actor_pairs) && actor_pairs[j].extent != s->extent) ++j;
                if(j == COUNT(actor_pairs)) exit(2);
                file = "palette";
                frames = 2;
                e = &actor_pairs[j].images;
            }
        }
        printf("%u %u %u %u %u %d %s %u %u %u ", p->physical_id, i, width, height, frames,
               graded, file, e->offset, e->logical_bytes, e->stored_bytes);
        for(unsigned j=0; j<32; ++j) printf("%02x", e->sha256[j]);
        puts("");
    }
}

int main(int argc, char **argv) {
    if(argc != 2) return 1;
    FILE *f = fopen(argv[1], "rb");
    if(!f) return 1;
    for(size_t i=0; i<COUNT(dotr_actor_plans); ++i)
        visit(dotr_actor_plans+i, NULL, NULL);
    for(size_t i=0; i<COUNT(field_pages); ++i) {
        const dotr_actor_page_ref_t *ref = field_pages+i;
        dotr_practice_actor_plan_t plan;
        size_t n = ref->range.logical_bytes;
        dotr_actor_page_t *page = malloc(n);
        if(!page || fseek(f, ref->range.offset, SEEK_SET) || fread(page,1,n,f)!=n ||
           dotr_actor_page_open(&plan, ref, page, n)) return 1;
        visit(&plan, page, ref->blink);
        free(page);
    }
    return fclose(f) != 0;
}
