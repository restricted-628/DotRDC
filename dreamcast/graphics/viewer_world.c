#include "viewer_world.h"
#include "replay_copy.h"
#include "native_world.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

extern int8_t SzModel_GetAnim(int slot);
extern int SzModel_GetPauseFlag(int slot);
extern int SzModel_GetStoneFlag(int slot);

enum { BANKS = 3 };

typedef struct {
    dotr_viewer_bank_t bank;
    void *snapshot;
} replay_t;

/* One display owner, driven only by the game thread. */
static struct {
    dotr_viewer_mode_t *mode;
    dotr_viewer_host_t *host;
    unsigned xax;
    uint32_t epoch;
    uint32_t (*medium)(void);
    dotr_field_packet_buffer_t lists[3];
    dotr_practice_model_work_t *work;
    replay_t frames[BANKS], *pending, *previous;
    int fault;
    bool draining;
} world;

static bool accepts(int mode) {
    return mode == 7 && world.mode && world.mode->published && !world.draining && !world.mode->closing;
}

static int before_view(int mode) {
    if(!accepts(mode))
        return -ENOTSUP;
    if(world.fault)
        return world.fault;
    if(world.pending)
        return -EBUSY;
    dotr_viewer_mode_t *m = world.mode;
    const uint32_t medium = world.medium();
    if(medium != m->medium)
        return -ESTALE;
    for(unsigned i = 0; i < BANKS; ++i) {
        replay_t *next = &world.frames[i];
        if(next->bank.view.lease)
            continue;
        const unsigned cells[2] = {0};
        int rc = dotr_viewer_bank_begin(&next->bank, m->room, m->monster, m->xax,
                                        medium, cells, world.previous ? &world.previous->bank : NULL);
        if(rc)
            return rc;
        world.pending = next;
        return 0;
    }
    return -EBUSY;
}

/* Keep the projection workspace reusable even with both display banks live. */
static int retain(replay_t *next) {
    dotr_viewer_frame_t *f = &next->bank.frame;
    dotr_field_packet_buffer_t *lists[] = {&f->opaque, &f->cutout, &f->translucent};
    size_t bytes = 0;
    for(unsigned i = 0; i < 3; ++i) {
        if((lists[i]->bytes & 31) || lists[i]->bytes > DOTR_VIEWER_PACKET_LIMIT - bytes)
            return -EOVERFLOW;
        bytes += lists[i]->bytes;
    }
    if(!bytes)
        return -ENODATA;
    uint8_t *p = aligned_alloc(32, bytes);
    if(!p)
        return -ENOMEM;
    next->snapshot = p;
    for(unsigned i = 0; i < 3; ++i) {
        dotr_field_packet_buffer_t *list = lists[i];
        if(list->bytes)
            dotr_replay_copy(p, list->packets, list->bytes);
        list->packets = list->bytes ? p : NULL;
        list->capacity = list->bytes;
        p += list->bytes;
    }
    return 0;
}

static int capture(int mode, const void **frame) {
    if(!accepts(mode) || !frame || !world.pending)
        return -EINVAL;
    *frame = NULL;
    if(world.fault)
        return world.fault;
    const uint32_t medium = world.medium();
    if(medium != world.mode->medium)
        return world.fault = -ESTALE;
    replay_t *next = world.pending;
    dotr_practice_draw_view_t view;
    int rc = dotr_practice_draw_capture_view(&view);
    /* Two model switches, not one texture tick per placement. */
    for(int id = 36; !rc && id <= 37; ++id)
        rc = dotr_viewer_room_texture_load(world.mode->room, id, SzModel_GetAnim(id),
                SzModel_GetPauseFlag(id) || SzModel_GetStoneFlag(id), &next->bank.cells[id - 36]);
    if(!rc)
        rc = dotr_viewer_bank_record(&next->bank, medium, world.lists, &view, world.work);
    if(!rc)
        rc = retain(next);
    if(rc)
        return world.fault = rc; /* close owns this unsubmitted pair */
    world.pending = NULL;
    world.previous = next;
    *frame = &next->bank;
    return 0;
}

static replay_t *lookup(const void *frame) {
    for(unsigned i = 0; i < BANKS; ++i)
        if(frame == &world.frames[i].bank && world.frames[i].snapshot)
            return &world.frames[i];
    return NULL;
}

static int submit(const void *frame, const dotr_fade_color_t *fades, size_t count,
                  pvr_render_ticket_t *ticket) {
    if(!lookup(frame) || world.medium() != world.mode->medium)
        return -ESTALE;
    return dotr_viewer_bank_submit(frame, fades, count, ticket);
}

static void release(const void *frame) {
    replay_t *live = lookup(frame);
    if(!live || dotr_viewer_bank_release(&live->bank)) {
        world.fault = -ESTALE;
        return;
    }
    if(world.previous == live)
        world.previous = NULL;
    free(live->snapshot);
    live->snapshot = NULL;
}

static int close_world(void) {
    if(!world.mode)
        return 0;
    world.draining = true;
    if(world.pending) {
        int rc = dotr_viewer_bank_release(&world.pending->bank);
        if(rc)
            return rc;
        world.pending = NULL;
    }
    for(unsigned i = 0; i < BANKS; ++i)
        if(world.frames[i].snapshot)
            return -EAGAIN;
    int rc = dotr_viewer_mode_close(world.mode);
    if(!rc && world.host && world.host->retired)
        rc=world.host->retired();
    if(!rc)
        memset(&world, 0, sizeof(world));
    return rc;
}

static int attach(dotr_viewer_mode_t *mode, uint32_t (*medium)(void),
                  const dotr_field_packet_buffer_t lists[3],
                  dotr_practice_model_work_t *work) {
    static const dotr_native_world_renderer_t renderer = {
        .accepts=accepts, .before_view=before_view, .capture=capture, .submit=submit,
        .release=release, .close=close_world, .tile_major=true,
        .vertex_buffer_bytes=DOTR_VIEWER_TA_BYTES,
    };
    if(world.mode)
        return -EBUSY;
    if(!mode || mode->closing || mode->failure || !medium || !lists || !work)
        return -EINVAL;
    for(unsigned i = 0; i < 3; ++i) {
        uintptr_t p = (uintptr_t)lists[i].packets;
        if(!p || (p & 31) || lists[i].bytes || !lists[i].capacity || lists[i].capacity > UINTPTR_MAX-p)
            return -EINVAL;
        for(unsigned j = 0; j < i; ++j) {
            uintptr_t q = (uintptr_t)lists[j].packets;
            if(p < q + lists[j].capacity && q < p + lists[i].capacity)
                return -EINVAL;
        }
    }
    int rc = dotr_native_world_switch(&renderer);
    if(!rc) {
        world.mode = mode;
        world.medium = medium;
        world.work = work;
        memcpy(world.lists, lists, sizeof(world.lists));
    }
    return rc;
}

int dotr_viewer_world_switch(dotr_viewer_mode_t *mode, uint32_t (*medium)(void),
                             const dotr_field_packet_buffer_t lists[3],
                             dotr_practice_model_work_t *work) {
    if(!mode || !mode->published || !medium)
        return -EINVAL;
    if(medium() != mode->medium)
        return -ESTALE;
    return attach(mode, medium, lists, work);
}

/* Install before loading: display shutdown must also own a partially
 * constructed viewer. No packet capture until both archives publish. */
int dotr_viewer_enter(dotr_viewer_host_t *host, unsigned xax) {
    if(!host || !host->verify || !host->resume || !host->medium ||
       !host->mode || !host->room || !host->slot ||
       host->mode->monster || host->room->state || xax >= 0x356)
        return -EINVAL;
    const uint32_t epoch = host->medium();
    if(!epoch)
        return -ESTALE;
    int rc = attach(host->mode, host->medium, host->lists, host->work);
    if(!rc) {
        world.host = host;
        world.epoch = epoch;
        world.xax = xax;
    }
    return rc;
}

int dotr_viewer_poll(void) {
    dotr_viewer_host_t *host = world.host;
    if(!host || world.draining)
        return -EINVAL;
    if(world.medium() != world.epoch)
        return -ESTALE;
    if(!host->mode->monster) {
        int rc = dotr_viewer_mode_begin(host->mode, host->room, host->slot,
                                        world.xax, world.epoch, host->verify);
        if(rc)
            return rc;
    }
    return dotr_viewer_mode_poll(host->mode, world.epoch);
}

int dotr_viewer_leave(void) {
    return world.host ? dotr_native_world_switch(NULL) : -EINVAL;
}

int dotr_viewer_restore(dotr_viewer_host_t *host) {
    if(!host || !host->resume || world.mode)
        return -EINVAL;
    return host->resume();
}
