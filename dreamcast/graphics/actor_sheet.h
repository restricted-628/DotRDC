#ifndef DOTR_ACTOR_SHEET_H
#define DOTR_ACTOR_SHEET_H

#include "practice_actor_assets.h"
#include <errno.h>

/* Copy events become indices, never writes to a live texture. A reflection
 * consumes the same UVs synchronously but advances a private cursor copy. */
static inline int dotr_actor_sheet_sample(dotr_sheet_state_t *state,
    dotr_texture_cursor_t *cursors, unsigned clip, uint32_t frame, bool stopped) {
    const dotr_sheet_program_t *p = state->program;
    int selected[DOTR_SHEET_TRACKS];
    for(unsigned i=0; i<p->tracks_count; ++i) {
        const dotr_texture_track_t *t = p->tracks+i;
        dotr_texture_copy_t copy;
        int rc = dotr_texture_motion_load(t, 1, p->cells, cursors+i, clip, frame, stopped, &copy, 1);
        if(rc < 0) return -errno;
        selected[i] = rc ? cursors[i].cell : -1;
    }
    for(unsigned i=0; i<p->group_count; ++i) {
        const dotr_sheet_group_t *g = p->groups+i;
        unsigned lane[2] = {0};
        for(unsigned j=0; j<g->count; ++j) {
            const dotr_sheet_choice_t *choice = g->choices+j;
            int cell = selected[choice->track];
            if(cell >= 0) lane[choice->lane] = choice->indices[cell];
        }
        const dotr_sheet_shift_t shift = g->shifts[lane[0]*g->stride+lane[1]];
        state->uv[i].du = shift.x * state->uv[i].inv_width;
        state->uv[i].dv = shift.y * state->uv[i].inv_height;
    }
    return 0;
}

static inline int dotr_actor_sheet_init(dotr_sheet_state_t *state,
    dotr_texture_cursor_t *cursors, const dotr_sheet_program_t *p) {
    if(!p || p->tracks_count>DOTR_SHEET_TRACKS || p->group_count>DOTR_SHEET_GROUPS)
        return -EINVAL;
    state->program = p;
    for(unsigned i=0; i<p->tracks_count; ++i)
        cursors[i] = (dotr_texture_cursor_t){.direction = p->tracks[i].kind == 3};
    for(unsigned i=0; i<p->group_count; ++i) {
        const dotr_sheet_group_t *g = p->groups+i;
        if(!g->sheet_width || !g->sheet_height || !g->stride) return -EBADMSG;
        for(unsigned j=0; j<g->count; ++j)
            if(g->choices[j].track >= p->tracks_count || g->choices[j].lane > 1)
                return -EBADMSG;
        state->uv[i].inv_width = 1.0f/g->sheet_width;
        state->uv[i].inv_height = 1.0f/g->sheet_height;
        state->uv[i].u = g->width * state->uv[i].inv_width;
        state->uv[i].v = g->height * state->uv[i].inv_height;
    }
    return dotr_actor_sheet_sample(state,cursors,0,0,true);
}
#endif
