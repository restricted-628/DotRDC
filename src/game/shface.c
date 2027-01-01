/* Duelist face pictures (ShFace_*). */

#include "common.h"

#include "dreamcast/campaign_face.h"
#include <errno.h>

typedef struct Request_00245BE0 {
    u8 slot;
    u8 a;
    u8 b;
    u8 c;
    u16 d;
    u16 e;
} Request_00245BE0;

typedef struct Slot_00245BE0 {
    s32 value;
    u8 a;
    u8 b;
    u8 c;
    u8 pad7[4];
    u8 x[16];
    u8 y[16];
    u8 pad2B;
    u16 d;
    u16 e;
    u8 pad30[4];
} Slot_00245BE0;
/* One BSS allocation: eight 0x34-byte slots at retail 0x350fd0. */
Slot_00245BE0 faceSlots[8];
s32 facePacket;
volatile s32 gSh_FaceMode;
_Static_assert(sizeof(faceSlots) == 0x1a0, "face pool");
_Static_assert(__builtin_offsetof(Slot_00245BE0, d) == 0x2c, "face coordinates");

/* Shows (or updates) a duelist face from request `reqIn` in one of the 8 face slots. Returns 0 if none is free. */
s32 ShFace_Request(void *reqIn) {
    Request_00245BE0 *req = reqIn;
    Slot_00245BE0 *entry;
    s32 i;
    extern Slot_00245BE0 faceSlots[];

    if (req->slot == 0xFF) {
        for (i = 0; i < 8; i++) {
            if (faceSlots[i].value == 0) {
                break;
            }
        }
        if (i == 8) {
            return 0;
        }
        req->slot = i;
        faceSlots[req->slot].value = 1;
        faceSlots[req->slot].b = 0xFF;
    }
    entry = &faceSlots[req->slot];
    if (entry->value == 0) {
        return 0;
    }
    if (entry->b != req->b) {
        for (i = 0; i < 16; i++) {
            faceSlots[req->slot].y[i] = 0;
            faceSlots[req->slot].x[i] = 0;
        }
    }
    entry->a = req->a;
    entry->b = req->b;
    entry->c = req->c;
    entry->d = req->d;
    entry->e = req->e;
    return 1;
}

typedef Slot_00245BE0 Entry_00245D80;

/* Closes the face slot of request `req`. */
void ShFace_Close(u8 *req) {
    faceSlots[*req].value = 0;
}


typedef struct {
    u8 kind;
    u8 flags;
    u16 mode;
    u16 length;
    u16 value;
} Entry_002460F0;

typedef union {
    u64 raw;
    Entry_002460F0 record;
} Buffer_002460F0;

typedef struct {
    u8 kind;
    u8 delay;
    u16 image;
    u16 x;
    u16 y;
} Frame_002460F0;

typedef struct {
    s32 value;
    u8 resource;
    u8 object;
    u8 mask;
    u8 padding7[4];
    u8 delay[16];
    u8 frame[16];
} State_002460F0;

typedef struct {
    dotr_campaign_face_part_t *next;
    unsigned parts;
} native_face_t;

static void face_part(native_face_t *native, Slot_00245BE0 *face,
                      const u16 rect[4], int dx, int dy) {
    *native->next++ = (dotr_campaign_face_part_t){
        .u0 = rect[1], .v0 = rect[0], .u1 = rect[3], .v1 = rect[2],
        .x = (s16)(face->d + dx), .y = (s16)(face->e + dy), .resource = face->a,
    };
}

/* Draws one face: its parts for the current frame of its animation. */
static void draw_face(void *face, native_face_t *native) {
    u8 header[8];
    Buffer_002460F0 entry;
    Frame_002460F0 frame;
    _Alignas(u16)
    u8 image[8];
    State_002460F0 *state = (State_002460F0 *)face;
    s32 randomSum;

    randomSum = ((func_0019A5C8() >> 4) & 0x3F) + ((func_0019A5C8() >> 4) & 0x3F);
    {
    Entry_002460F0 *data;
    s32 slot;
    s32 part;
    s32 randomSmall;

    randomSmall = (func_0019A5C8() >> 4) & 7;
    if (face != NULL) {
        header[0] = native->parts;
        slot = 0;
        for (part = 0; part < header[0]; part++) {
            ShAnime_GetFixInfo(state->resource, state->object, (u8)part, &entry);
            if (entry.record.flags & 0x80) {
                data = (Entry_002460F0 *)&entry.raw;
                if (state->mask & (1 << data->mode)) {
                    if (state->delay[slot] != 0) {
                        state->delay[slot]--;
                    }
                    if (state->delay[slot] == 0) {
                        state->frame[slot]++;
                    }
                    if (state->frame[slot] >= data->length) {
                        state->frame[slot] = 0;
                    }
                } else {
                    state->frame[slot] = 0;
                }
                if (data->length != 0) {
                    ShAnime_GetAnmDat(state->resource, state->object, (u8)part, state->frame[slot], &frame);
                    ShAnime_GetPartsRect(state->resource, (u8)frame.image, image);
                    face_part(native, face, (const u16 *)image, frame.x, frame.y);
                    if (state->delay[slot] == 0) {
                        switch (data->mode) {
                        case 0:
                            if (state->frame[slot] == 0) {
                                state->delay[slot] = frame.delay + randomSum;
                            } else {
                                state->delay[slot] = frame.delay;
                            }
                            break;
                        case 1:
                            state->delay[slot] = frame.delay + randomSmall;
                            break;
                        default:
                            state->delay[slot] = frame.delay;
                            break;
                        }
                    }
                }
                slot++;
            } else {
                ShAnime_GetPartsRect(state->resource, (u8)entry.record.mode, image);
                face_part(native, face, (const u16 *)image, entry.record.length, entry.record.value);
            }
        }
    }
    }
}


int dotr_campaign_face_capture(dotr_campaign_face_part_t *parts, size_t capacity,
    size_t *count, dotr_campaign_face_ready_t ready, void *context) {
    if(!parts || !count || !ready)
        return -EINVAL;
    if(gSh_FaceMode != 0)
        return -ENOTSUP;

    u8 part_counts[8] = {0};
    size_t total = 0;
    for(unsigned slot = 0; slot < 8; ++slot) {
        const Slot_00245BE0 *face = &faceSlots[slot];
        if(!face->value)
            continue;
        const int status = ready(context, face->a);
        if(status != 0)
            return status < 0 ? status : -EIO;
        u8 header[8];
        ShAnime_GetPatInfo(face->a, face->b, header);
        part_counts[slot] = header[0];
        total += header[0];
    }
    if(total > capacity)
        return -ENOSPC;

    native_face_t capture = {.next = parts};
    for(unsigned slot = 0; slot < 8; ++slot) {
        if(faceSlots[slot].value) {
            capture.parts = part_counts[slot];
            draw_face(&faceSlots[slot], &capture);
        }
    }
    *count = capture.next - parts;
    return 0;
}


/* Starts the face system for game mode `mode`. */
void ShFace_Init(s32 mode) {
    s32 i;
    Entry_00245D80 *entry;

    gSh_FaceMode = mode;
    entry = faceSlots;
    i = 0;
    do {
        i += 1;
        entry->value = 0;
        entry++;
    } while (i < 8);
}


/* Advances the faces' animations. */
void ShFace_Act(void) {
    if (gSh_FaceMode) {
        return;
    }
}

/* Ends the face system (nothing to do). */
void ShFace_Term(void) {

}
