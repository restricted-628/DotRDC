/* Duelist face pictures (ShFace_*). */

#include "common.h"

#ifdef DOTR_DREAMCAST
#include "dreamcast/campaign_face.h"
#include <errno.h>
#endif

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
#ifdef DOTR_DREAMCAST
/* One BSS allocation: eight 0x34-byte slots at retail 0x350fd0. */
Slot_00245BE0 faceSlots[8];
s32 facePacket;
volatile s32 gSh_FaceMode;
_Static_assert(sizeof(faceSlots) == 0x1a0, "face pool");
_Static_assert(__builtin_offsetof(Slot_00245BE0, d) == 0x2c, "face coordinates");
#endif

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

#ifdef DOTR_DREAMCAST
typedef Slot_00245BE0 Entry_00245D80;
#else
typedef struct {
    s32 value;
    u8 padding[0x30];
} Entry_00245D80;

extern Entry_00245D80 faceSlots[]; /* original: gSh_Face */
#endif

/* Closes the face slot of request `req`. */
void ShFace_Close(u8 *req) {
    faceSlots[*req].value = 0;
}

#if !defined(DOTR_DREAMCAST) || defined(DOTR_DC_LEGACY_SCREEN_TEST)
typedef struct {
    u16 count;
    u16 flags;
    u32 padding;
    u64 registers;
} Tag_00245DB0;

typedef struct {
    u64 u : 14;
    u64 pad0 : 2;
    u64 v : 14;
    u64 pad1 : 34;
} UV_00245DB0;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} XYZ_00245DB0;

typedef struct {
    u64 uv;
    XYZ_00245DB0 xyz;
} Vertex_00245DB0;

typedef struct {
    u64 tag[2];
    u8 r, g, b, a;
    f32 q;
    Vertex_00245DB0 vertex[4];
    u64 state[4];
} Packet_00245DB0;

typedef struct {
    u8 pad0[0x2C];
    u16 x;
    u16 y;
    void *texture;
} Object_00245DB0;

/* Draws one part `rectIn` of a face at its position plus (dx, dy). */
void ShFace_Prim(void *face, void *rectIn, s32 dx, s32 dy) {
    extern s32 facePacket;
    Object_00245DB0 *object = face;
    u16 *rect = rectIn;
    u32 shift;
    u16 y;
    Packet_00245DB0 packet __attribute__((aligned(8)));

    ((Tag_00245DB0 *)packet.tag)->flags = 0x24;
    ((Tag_00245DB0 *)packet.tag)->count = 9;
    ((Tag_00245DB0 *)packet.tag)->registers = 0x424242421ULL;
    ((Tag_00245DB0 *)packet.tag)->padding = 0;
    shift = 4;
    packet.r = packet.g = packet.b = packet.a = 0x80;
    packet.q = 1.0f;
    y = object->y + 0x720;
    packet.vertex[2].xyz.x = packet.vertex[0].xyz.x =
        ((object->x + 0x6C0) << 4) + (dx << shift);
    packet.vertex[1].xyz.y = packet.vertex[0].xyz.y = (y << 4) + (dy << shift);
    packet.vertex[3].xyz.x = packet.vertex[1].xyz.x =
        packet.vertex[0].xyz.x + ((rect[3] - rect[1]) << shift);
    packet.vertex[3].xyz.y = packet.vertex[2].xyz.y =
        packet.vertex[0].xyz.y + ((rect[2] - rect[0]) << shift);
    packet.vertex[0].xyz.z = packet.vertex[1].xyz.z = packet.vertex[2].xyz.z =
        packet.vertex[3].xyz.z = 0xFFFFF8;
    packet.vertex[0].xyz.fog = packet.vertex[1].xyz.fog = packet.vertex[2].xyz.fog =
        packet.vertex[3].xyz.fog = 0;
    ((Tag_00245DB0 *)packet.tag)->flags |= 0x800;
    ((UV_00245DB0 *)&packet.vertex[0].uv)->u = rect[1] << 4;
    ((UV_00245DB0 *)&packet.vertex[0].uv)->v = rect[0] << 4;
    ((UV_00245DB0 *)&packet.vertex[1].uv)->u = rect[3] << 4;
    ((UV_00245DB0 *)&packet.vertex[1].uv)->v = rect[0] << 4;
    ((UV_00245DB0 *)&packet.vertex[2].uv)->u = rect[1] << 4;
    ((UV_00245DB0 *)&packet.vertex[2].uv)->v = rect[2] << 4;
    ((UV_00245DB0 *)&packet.vertex[3].uv)->u = rect[3] << 4;
    ((UV_00245DB0 *)&packet.vertex[3].uv)->v = rect[2] << 4;
    ExAssignTexture(packet.tag, object->texture, 1);
    ExAssignClamp(packet.tag, ((u64)rect[1] << 4) | 0xA | ((u64)rect[3] << 14) |
                                  ((u64)rect[0] << 24) | ((u64)rect[2] << 34));
    ExAssignAlpha(packet.tag, 0x44);
    if (facePacket != 0) {
        facePacket = ExSortPrim_Pipe(facePacket, (s32)packet.tag, 0, 0);
    }
}
#endif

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

#ifdef DOTR_DREAMCAST
typedef struct {
    dotr_campaign_face_part_t *next;
    unsigned parts;
} native_face_t;

static void face_part(native_face_t *native, Slot_00245BE0 *face,
                      const u16 rect[4], int dx, int dy) {
#ifdef DOTR_DC_LEGACY_SCREEN_TEST
    if(!native) {
        ShFace_Prim(face, (void *)rect, dx, dy);
        return;
    }
#endif
    *native->next++ = (dotr_campaign_face_part_t){
        .u0 = rect[1], .v0 = rect[0], .u1 = rect[3], .v1 = rect[2],
        .x = (s16)(face->d + dx), .y = (s16)(face->e + dy), .resource = face->a,
    };
}
#endif

/* Draws one face: its parts for the current frame of its animation. */
#ifdef DOTR_DREAMCAST
static void draw_face(void *face, native_face_t *native) {
#else
void ShFace_DrawOne(void *face) {
    extern void ShAnime_GetFixInfo(u8, u8, u8, void *);
    extern void ShAnime_GetPartsRect(u8, u8, void *);
    extern void ShFace_Prim(void *, void *, u16, u16);
#endif
    u8 header[8];
    Buffer_002460F0 entry;
    Frame_002460F0 frame;
#ifdef DOTR_DREAMCAST
    _Alignas(u16)
#endif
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
#if defined(DOTR_DREAMCAST) && !defined(DOTR_DC_LEGACY_SCREEN_TEST)
        header[0] = native->parts;
#else
#ifdef DOTR_DREAMCAST
        if(native)
            header[0] = native->parts;
        else
#endif
        ShAnime_GetPatInfo(state->resource, state->object, header);
#endif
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
#ifdef DOTR_DREAMCAST
                    face_part(native, face, (const u16 *)image, frame.x, frame.y);
#else
                    ShFace_Prim(face, image, frame.x, frame.y);
#endif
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
#ifdef DOTR_DREAMCAST
                face_part(native, face, (const u16 *)image, entry.record.length, entry.record.value);
#else
                ShFace_Prim(face, image, entry.record.length, entry.record.value);
#endif
            }
        }
    }
    }
}

#ifdef DOTR_DREAMCAST
#ifdef DOTR_DC_LEGACY_SCREEN_TEST
void ShFace_DrawOne(void *face) {
    draw_face(face, NULL);
}
#endif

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
#endif

#if !defined(DOTR_DREAMCAST) || defined(DOTR_DC_LEGACY_SCREEN_TEST)
typedef struct {
    s32 value;
    u8 kind;
    u8 pad5[0x2B];
    s32 handle;
} Entry_00246340;

/* Draws every shown face. */
s32 ShFace_Draw_Pipe(s32 packet) {
    extern s32 facePacket;
#ifndef DOTR_DREAMCAST
    extern s32 ShFace_DrawOne();
    extern s32 SzText_InitClutManage();
#endif
    Entry_00246340 *entry;
    s32 i;
    s32 base;

    facePacket = packet;
    for (i = 0; i < 8; i++) {
        if (((Entry_00246340 *)faceSlots)[i].value != 0) {
            ((Entry_00246340 *)faceSlots)[i].handle = SzText_LoadRequest(7, ((Entry_00246340 *)faceSlots)[i].kind);
        }
    }
    base = RhBase_GetUserGsAddress();
    base += SzText_InitClutManage(base, 2);
    facePacket = SzText_DoRequest_Pipe(facePacket, 7, base, NULL);
    facePacket = RhText_SetTextureFlush(facePacket);
    SzText_FreeRequest(7, -1);
    entry = (Entry_00246340 *)faceSlots;
    for (i = 0; i < 8; i++, entry++) {
        if (entry->value != 0 && entry->handle != 0) {
            ShFace_DrawOne(entry);
        }
    }
    return facePacket;
}
#endif

/* Starts the face system for game mode `mode`. */
void ShFace_Init(s32 mode) {
#if !defined(DOTR_DREAMCAST) || defined(DOTR_DC_LEGACY_SCREEN_TEST)
    extern s32 facePacket;
#endif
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
#if !defined(DOTR_DREAMCAST) || defined(DOTR_DC_LEGACY_SCREEN_TEST)
    facePacket = 0;
#endif
}

#if !defined(DOTR_DREAMCAST) || defined(DOTR_DC_LEGACY_SCREEN_TEST)
/* Draws every shown face. */
void ShFace_Draw(void) {
    RhBase_SetVifPacketArea(ShFace_Draw_Pipe(RhBase_GetVifPacketArea()));
}
#endif

/* Advances the faces' animations. */
void ShFace_Act(void) {
    if (gSh_FaceMode) {
        return;
    }
}

/* Ends the face system (nothing to do). */
void ShFace_Term(void) {

}
