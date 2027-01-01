#include "common.h"
#include "dreamcast/c_mesh.h"

typedef struct {
    f32 x, y, z, w;
} Vec_b005_01E00080;

typedef struct {
    u8 count;
    u8 pad01;
    u8 length;
    u8 mask;
    u8 mode;
    u8 pad05[0xB];
    u8 light[0x10];
    Vec_b005_01E00080 pos;
    u8 pad30[8];
    f32 value;
    u8 pad3C[4];
    Vec_b005_01E00080 vel;
    f32 base;
} Fx_b005_01E00080;

static void func_01E00080_b706(Fx_b005_01E00080 *o) {
    u8 phase;
    u8 mask;
    u8 rest;
    u8 count;
    f32 step;
    u8 length;
    s32 on;

    if (func_00101AF0(o) == 0) {
        return;
    }
    o->pos.x += o->vel.x;
    o->pos.y += o->vel.y;
    o->pos.z += o->vel.z;
    func_00101BA0(o, (void *)&o->pos);
    count = o->count;
    mask = o->mask;
    length = o->length;
    phase = count & mask;
    rest = length - count;
    if (mask == 0xFF) {
        step = o->base / length;
    } else {
        step = o->base / (mask + 1);
    }
    on = 1;
    switch (o->mode & 0xF) {
    case 1:
        o->value = step * phase;
        break;
    case 2:
        if (mask == 0xFF) {
            if (rest < length >> 1) {
                o->value = 2.0f * step * rest;
            } else {
                o->value = 2.0f * step * count;
            }
        } else {
            if (phase < mask >> 1) {
                o->value = 2.0f * step * (mask - phase);
            } else {
                o->value = 2.0f * step * phase;
            }
        }
        break;
    case 4:
        o->value = o->base;
        if (o->count & 1) {
            o->value *= 0.5f;
        }
        break;
    case 8:
        if (count & 1) {
            on = 0;
        }
    default:
        o->value = o->base;
        break;
    }
    if (on == 0 || o->count == 0) {
        func_001F6C10(0);
    } else {
        func_001F6C10((s32)o->light);
    }
}

/* OVL_WARM: compile warm (DK_WARM=1, after a runtime-helper call as in the original many-files-per-run build).
   Its float -> int casts are MWCC runtime calls: fptosi = 0x001A22C0, fptoui = 0x001A23B0 (link names). */

/* shape b029:01E026A0, 310 insns, 35 copies: full-screen fade quad (4 vertices); its alpha follows the emitter's counter */

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
} Hdr_b029_01E026A0;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Vtx_b029_01E026A0;

typedef struct {
    Hdr_b029_01E026A0 h;
    Vtx_b029_01E026A0 v[4];
    u8 tail[8];
} Pkt_b029_01E026A0;

typedef struct {
    u8 cur;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
} Obj_b029_01E026A0;

#define DOTR_LOCAL_FADE func_01E003A0_b706
#include "dreamcast/fade_310.inc"
#undef DOTR_LOCAL_FADE

/* OVL_WARM */

/* shape b457:01E03790, 221 insns, 4 copies: draws a full-screen black fade quad: alpha by mode (1 fade out over the
   life, 2 fade in, else half-white 0x80), optional loop (restart life, flip mode), halved by flag 8; flags 0x20 /
   0x40 clear the alpha of the bottom / top edge. */

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Vtx_b457_01E03790;

typedef struct {
    s16 tag;
    u16 count;
    s32 pad;
    u64 regs;
    Vtx_b457_01E03790 v[4];
    u8 tail[8];
} Pkt_b457_01E03790;

typedef struct {
    u8 life;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
} Fade_b457_01E03790;

static s32 func_01E00880_b706(Fade_b457_01E03790 *f, s32 ot) {
    dotr_mesh_span_t view_pkt;
    extern s32 func_00101AF0(void *);
    extern void func_002075F0(void *, s32, s32);
    Pkt_b457_01E03790 pkt __attribute__((aligned(8)));
    u8 flags;
    u8 a;

    if (func_00101AF0(f) == 0) {
        return 0;
    }
    dotr_mesh_begin(&pkt, DOTR_MESH_COLOR);
    flags = f->flags;
    switch (flags & 7) {
    case 1:
        a = 128.0f / f->max * f->life;
        break;
    case 2:
        a = ((f->max - f->life) << 7) / f->max;
        break;
    case 4:
    default:
        a = 0x80;
        break;
    }
    if (f->life == 1 && (flags & 0x80)) {
        f->life = f->max;
        if (f->flags & 1) {
            f->flags = 2;
        } else {
            f->flags = 1;
        }
    }
    if (f->flags & 8) {
        a >>= 1;
    }
    pkt.v[0].b = pkt.v[1].b = pkt.v[2].b = pkt.v[3].b = 0;
    pkt.v[0].g = pkt.v[1].g = pkt.v[2].g = pkt.v[3].g = 0;
    pkt.v[0].r = pkt.v[1].r = pkt.v[2].r = pkt.v[3].r = 0;
    pkt.v[0].q = pkt.v[1].q = pkt.v[2].q = pkt.v[3].q = 1.0f;
    view_pkt.v[0][2] = view_pkt.v[1][2] = view_pkt.v[2][2] = view_pkt.v[3][2] = 0x1.fffffep-1f;
    dotr_mesh_blend(&pkt, DOTR_MESH_OVER);
    pkt.v[0].a = pkt.v[1].a = pkt.v[2].a = pkt.v[3].a = a;
    if (f->flags & 0x20) {
        pkt.v[2].a = pkt.v[3].a = 0;
    }
    if (f->flags & 0x40) {
        pkt.v[0].a = pkt.v[1].a = 0;
    }
    view_pkt.v[0][0] = view_pkt.v[2][0] = 1728.0f;
    view_pkt.v[1][0] = view_pkt.v[3][0] = 2368.0f;
    view_pkt.v[0][1] = view_pkt.v[1][1] = 1824.0f;
    view_pkt.v[2][1] = view_pkt.v[3][1] = 2272.0f;
    dotr_b_mesh_submit(&view_pkt, &pkt, 0);
    return 1;
}

/* OVL_WARM */

/* shape b070:01E03C10, 676 insns, 13 copies: draws n lightning bolts (0x40-byte emitters): func_00102A50 builds the zigzag
   points between two ends (from func_00101BA0 or the emitter's moving ends); each projected segment becomes
   (life & 3) + 1 quads, widened across the shorter screen axis; the corner order rotates with age */

typedef struct {
    f32 x, y, z;
} Vec3_b070_01E03C10;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b070_01E03C10;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b070_01E03C10 xyz;
} Vtx_b070_01E03C10;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b070_01E03C10 v[4];
    u8 tail[0x20];
} Pkt_b070_01E03C10;

typedef struct {
    s32 k0, k1;
    s32 u, w, v, h;
} Tex_b070_01E03C10;

typedef struct {
    s32 n;
    f32 jitter;
    Vec3_b070_01E03C10 a;
    Vec3_b070_01E03C10 b;
    Vec3_b070_01E03C10 *pts;
} Bolt_b070_01E03C10;

typedef struct {
    u8 life;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
    u8 mode;
    u8 sel;
    u8 pad7;
    u8 nseg;
    u8 sel0;
    u8 sel1;
    u8 texid;
    u8 texsel;
    u8 wdiv;
    u8 padE[2];
    f32 jitter;
    f32 grow;
    u8 b, g, r, a;
    Vec3_b070_01E03C10 p0;
    Vec3_b070_01E03C10 p1;
    Vec3_b070_01E03C10 vel;
} Emit_b070_01E03C10;

typedef struct W_tmpl_func_01E00C00_b706 {
    Tex_b070_01E03C10 v[2];
} W_tmpl_func_01E00C00_b706;

static s32 func_01E00C00_b706(void *arg0, s32 ot, s32 n) {
    extern void func_00101BA0(void *, void *);
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern void func_00102A50(void *);

    Emit_b070_01E03C10 *e = arg0;
    f32 mat[16];
    Bolt_b070_01E03C10 bolt;
    Vec3_b070_01E03C10 pts[17];
    Xyz_b070_01E03C10 s[3];
    Vec4f v;
    Vec3_b070_01E03C10 ab[2];
    extern W_tmpl_func_01E00C00_b706 D_01E07280_b706;
    W_tmpl_func_01E00C00_b706 tmpl_w = D_01E07280_b706;
    Pkt_b070_01E03C10 pkt __attribute__((aligned(8)));
    f32 depth[2];
    s32 i;
    void *tex;
    s32 j;
    s32 end;
    s32 k;
    s32 dx;
    s32 dy;
    f32 fdx;
    f32 fdy;
    f32 w;
    u32 c0;
    u32 c1;
    f32 z;

    for (i = 0; i < n; i++) {
        if (i != 0) {
            e++;
        }
        if (func_00101AF0(e) == 0) {
            continue;
        }
        tex = (void *)dotr_b_sheet(5, e->texid);
        if (e->mode != 0) {
            e->sel = e->sel0;
            func_00101BA0(e, &v);
            ab[0].x = v.x;
            ab[0].y = v.y;
            ab[0].z = v.z;
            if (e->flags & 2) {
                ab[1].x = ab[0].x + e->p0.x;
                ab[1].y = ab[0].y + e->p0.y;
                ab[1].z = ab[0].z + e->p0.z;
            } else {
                e->sel = e->sel1;
                func_00101BA0(e, &v);
                ab[1].x = v.x;
                ab[1].y = v.y;
                ab[1].z = v.z;
            }
        } else {
            e->p0.x += e->vel.x;
            e->p0.y += e->vel.y;
            e->p0.z += e->vel.z;
            e->p1.x += e->vel.x;
            e->p1.y += e->vel.y;
            e->p1.z += e->vel.z;
            ab[0] = e->p0;
            ab[1] = e->p1;
        }
        func_0020EB40(mat);
        bolt.n = e->nseg;
        bolt.jitter = e->jitter;
        bolt.pts = pts;
        bolt.a = ab[0];
        bolt.b = ab[1];
        func_00102A50(&bolt);
        dotr_mesh_begin(&pkt, DOTR_MESH_LIT);
        pkt.v[0].r = pkt.v[1].r = pkt.v[2].r = pkt.v[3].r = e->r;
        pkt.v[0].g = pkt.v[1].g = pkt.v[2].g = pkt.v[3].g = e->g;
        pkt.v[0].b = pkt.v[1].b = pkt.v[2].b = pkt.v[3].b = e->b;
        pkt.v[0].q = pkt.v[1].q = pkt.v[2].q = pkt.v[3].q = 1.0f;
        pkt.v[0].a = pkt.v[1].a = pkt.v[2].a = pkt.v[3].a = e->a;
        dotr_b_mesh_tile(&pkt, &tmpl_w.v[e->texsel], (unsigned)tex);
        if (!(e->flags & 4) && e->life < bolt.n) {
            j = bolt.n - e->life;
        } else {
            j = 0;
        }
        if ((e->flags & 1) && e->max - e->life < bolt.n) {
            end = e->max - e->life;
        } else {
            end = bolt.n;
        }
        for (; j < end; j++) {
            dotr_mesh_center_t edge[2];
            if (!dotr_b_mesh_center(&pts[j], mat, edge) ||
                !dotr_b_mesh_center(&pts[j + 1], mat, edge + 1)) continue;
            float scale = 1.f / e->wdiv;
            for (k = 0; k < (e->life & 3) + 1; k++) {
                scale += k * (scale * e->grow);
                dotr_b_mesh_bolt(edge, scale, (e->life + j) & 3, e->flags, &pkt);
            }
        }
    }
    return 1;
}

/* OVL_WARM */

/* shape b457:01E026E0, 756 insns: draws n lightning strips (0x20-byte emitters) along each emitter's point list:
   texture either a fixed atlas cell with its own blend (flag 1) or the emitter's animated cell; every projected
   segment becomes 2 or (life & 3) + 1 quads widened across the shorter screen axis, ends faded when flag 0xF.1;
   the corner order rotates with the segment (flag 4) or with age. Sibling of b070:01E03C10. */

typedef struct {
    f32 x, y, z;
} Vec3_b457_01E026E0;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b457_01E026E0;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b457_01E026E0 xyz;
} Vtx_b457_01E026E0;

typedef struct {
    u64 u : 14;
    u64 pad0 : 2;
    u64 v : 14;
    u64 pad1 : 34;
} UV_b457_01E026E0;

typedef struct {
    s16 tag;
    u16 count;
    s32 pad;
    u64 regs;
    Vtx_b457_01E026E0 v[4];
    u8 tail[0x20];
} Pkt_b457_01E026E0;

typedef struct {
    s32 k0, k1;
    s32 u, w, v, h;
} Tex_b457_01E026E0;

typedef struct {
    u8 b5[5];
    u8 b5x;
    u8 pad6[0x12];
} Uvs_b457_01E026E0;

typedef struct {
    u8 life;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
    u8 pad5[3];
    u8 n;
    u8 texid;
    u8 frame;
    u8 bB;
    u8 anim;
    u8 wdiv;
    u8 step;
    u8 flags2;
    u8 pad10[4];
    f32 grow;
    u8 b, g, r, a;
    Vec3_b457_01E026E0 *pts;
} Strip_b457_01E026E0;

extern Tex_b457_01E026E0 D_01E072B0_b706;

static s32 func_01E01690_b706(void *arg0, s32 ot, s32 n) {
    dotr_mesh_span_t view_pkt;
    extern s32 func_00205440(void *, void *, void *, f32 *);

    extern void func_001020B0(void *, s32, u32);
    extern void func_00101C80(void *, void *);
    Strip_b457_01E026E0 *e = arg0;
    f32 mat[16];
    Xyz_b457_01E026E0 s[3];
    Vec4f v;
    Uvs_b457_01E026E0 uvs;
    Tex_b457_01E026E0 tmpl;
    Pkt_b457_01E026E0 pkt __attribute__((aligned(8)));
    f32 depth[2];
    u8 bl[4];
    Vec3_b457_01E026E0 *pts;
    s32 i;
    void *tex;
    s32 j;
    s32 start;
    s32 end;
    s32 cnt;
    s32 rot;
    s32 k;
    s32 dx;
    s32 dy;
    f32 fdx;
    f32 fdy;
    f32 w;
    u32 c0;
    u32 c1;
    f32 z;

    tmpl = D_01E072B0_b706;
    for (i = 0; i < n; i++) {
        if (i != 0) {
            e++;
        }
        if (func_00101AF0(e) == 0) {
            continue;
        }
        func_0020EB40(mat);
        dotr_mesh_begin(&pkt, DOTR_MESH_LIT);
        pkt.v[0].r = pkt.v[1].r = pkt.v[2].r = pkt.v[3].r = e->r;
        pkt.v[0].g = pkt.v[1].g = pkt.v[2].g = pkt.v[3].g = e->g;
        pkt.v[0].b = pkt.v[1].b = pkt.v[2].b = pkt.v[3].b = e->b;
        pkt.v[0].q = pkt.v[1].q = pkt.v[2].q = pkt.v[3].q = 1.0f;
        if (e->flags & 1) {
            tex = (void *)dotr_b_sheet(4, 0xF);
            dotr_mesh_texels(&pkt);
            ((UV_b457_01E026E0 *)(s32)&pkt.v[0].st)->u = tmpl.u * 16;
            ((UV_b457_01E026E0 *)(s32)&pkt.v[0].st)->v = tmpl.h * 16;
            ((UV_b457_01E026E0 *)(s32)&pkt.v[1].st)->u = tmpl.u * 16;
            ((UV_b457_01E026E0 *)(s32)&pkt.v[1].st)->v = tmpl.v * 16;
            ((UV_b457_01E026E0 *)(s32)&pkt.v[2].st)->u = tmpl.w * 16;
            ((UV_b457_01E026E0 *)(s32)&pkt.v[2].st)->v = tmpl.h * 16;
            ((UV_b457_01E026E0 *)(s32)&pkt.v[3].st)->u = tmpl.w * 16;
            ((UV_b457_01E026E0 *)(s32)&pkt.v[3].st)->v = tmpl.v * 16;
            dotr_b_bounds(&pkt, &tmpl);
            dotr_mesh_surface(&pkt, (unsigned)tex, 1);
            dotr_mesh_blend(&pkt, dotr_b_blend(&tmpl));
        } else {
            tex = (void *)dotr_b_sheet(5, e->texid);
            uvs.b5x = e->bB;
            dotr_b_mesh_frame(&uvs, e->frame, e->anim);
            dotr_b_mesh_tile(&pkt, &uvs, (unsigned)tex);
        }
        if (!(e->flags & 2) && e->life < e->n) {
            start = e->n - e->life;
        } else {
            start = 0;
        }
        if (e->step > 0 && e->max - e->life < e->n / e->step) {
            end = e->step * (e->max - e->life);
        } else {
            end = e->n;
        }
        pts = e->pts;
        for (j = start; j < end; j++) {
            pkt.v[0].a = pkt.v[1].a = pkt.v[2].a = pkt.v[3].a = e->a;
            if (e->flags2 & 1) {
                if (j == start) {
                    pkt.v[0].a = pkt.v[1].a = 0;
                }
                if (j == end - 1) {
                    pkt.v[2].a = pkt.v[3].a = 0;
                }
            }
            v.x = pts[j].x;
            v.y = pts[j].y;
            v.z = pts[j].z;
            if (dotr_b_mesh_visible(&v, mat, &s[0], &depth[0]) == 0) {
                continue;
            }
            v.x = pts[j + 1].x;
            v.y = pts[j + 1].y;
            v.z = pts[j + 1].z;
            if (dotr_b_mesh_visible(&v, mat, &s[1], &depth[1]) == 0) {
                continue;
            }
            dx = s[0].x - s[1].x;
            fdx = (dx >= 0) ? dx : -dx;
            dy = s[0].y - s[1].y;
            fdy = (dy >= 0) ? dy : -dy;
            w = func_001A6C60(fdx * fdx + fdy * fdy) / e->wdiv;
            if (e->flags & 8) {
                cnt = 2;
            } else {
                cnt = (e->life & 3) + 1;
            }
            for (k = 0; k < cnt; k++) {
                rot = j & 3;
                w += k * (w * e->grow);
                if (fdx > fdy) {
                    c0 = s[0].y;
                    view_pkt.v[0][1] = (c0 - w) * 0.0625f;
                    c1 = s[1].y;
                    view_pkt.v[1][1] = (c1 - w) * 0.0625f;
                    view_pkt.v[2][1] = (c0 + w) * 0.0625f;
                    view_pkt.v[3][1] = (c1 + w) * 0.0625f;
                    view_pkt.v[0][0] = view_pkt.v[2][0] = (s[0].x) * 0.0625f;
                    view_pkt.v[1][0] = view_pkt.v[3][0] = (s[1].x) * 0.0625f;
                } else {
                    c0 = s[0].x;
                    view_pkt.v[0][0] = (c0 - w) * 0.0625f;
                    c1 = s[1].x;
                    view_pkt.v[1][0] = (c1 - w) * 0.0625f;
                    view_pkt.v[2][0] = (c0 + w) * 0.0625f;
                    view_pkt.v[3][0] = (c1 + w) * 0.0625f;
                    view_pkt.v[0][1] = view_pkt.v[2][1] = (s[0].y) * 0.0625f;
                    view_pkt.v[1][1] = view_pkt.v[3][1] = (s[1].y) * 0.0625f;
                }
                if (e->flags & 0x80) {
                    view_pkt.v[0][2] = view_pkt.v[1][2] = view_pkt.v[2][2] = view_pkt.v[3][2] = 0x1.fffffcp-1f;
                    z = 0.0f;
                } else {
                    view_pkt.v[0][2] = view_pkt.v[1][2] = (s[0].z) * 0x1p-24f;
                    view_pkt.v[2][2] = view_pkt.v[3][2] = (s[1].z) * 0x1p-24f;
                    if (depth[0] < depth[1]) {
                        z = depth[0];
                    } else {
                        z = depth[1];
                    }
                }
                switch ((e->flags & 4) ? rot : (e->life + j) & 3) {
                case 1:
                    dotr_mesh_span_swap(&view_pkt, 0, 3);
                    dotr_mesh_span_swap(&view_pkt, 1, 2);
                    break;
                case 2:
                    dotr_mesh_span_swap(&view_pkt, 0, 1);
                    dotr_mesh_span_swap(&view_pkt, 2, 3);
                    break;
                case 3:
                    dotr_mesh_span_swap(&view_pkt, 0, 2);
                    dotr_mesh_span_swap(&view_pkt, 1, 3);
                    break;
                }
                dotr_b_mesh_submit(&view_pkt, &pkt, (u32)z);
            }
        }
    }
    return 1;
}

/* shape b051:01E003A0 (ShFx_Flear01), 660 insns, 39 copies (-O3,p): draws each emitter of a list as a glowing ring: a
   fan of segs*4 triangles from the centre colour out to the edge colour, and unless flag 1 a textured band along the
   edge (two quads per slice); the radius grows each frame; the source of shape b035:01E00410, built here at -O3 */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b051_01E003A0;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
} Hdr_b051_01E003A0;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    Xyz_b051_01E003A0 xyz;
} Vtx1_b051_01E003A0;

typedef struct {
    Hdr_b051_01E003A0 h;
    Vtx1_b051_01E003A0 v[3];
    u8 tail[8];
} Pkt1_b051_01E003A0;

typedef struct {
    u64 st;
    Xyz_b051_01E003A0 xyz;
} Vtx2_b051_01E003A0;

typedef struct {
    Hdr_b051_01E003A0 h;
    u8 r, g, b, a;
    f32 q;
    Vtx2_b051_01E003A0 v[4];
    u8 tail[0x20];
} Pkt2_b051_01E003A0;

typedef struct {
    f32 x, y, z, w;
} V4_b051_01E003A0;

typedef struct {
    s32 id;
    u8 kind;
    u8 pad05[3];
    s32 w[4];
} Tex_b051_01E003A0;

typedef struct {
    u8 cur;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
    u8 pad5[2];
    u8 segs;
    u8 b, g, r;
    u8 padB;
    u8 ib, ig, ir;
    u8 alpha;
    f32 radius;
    f32 grow;
    f32 width;
    V4_b051_01E003A0 pos;
    V4_b051_01E003A0 vel;
    V4_b051_01E003A0 org;
} Obj_b051_01E003A0;

#pragma optimization_level 3

static s32 func_01E02260_b706(Obj_b051_01E003A0 *obj, s32 tex, s32 n) {
    extern Tex_b051_01E003A0 D_01E072D0_b706;
    extern s32 func_00202BF0(s32, s32);
    extern s32 func_00101AF0(void *);
    extern void func_00101BA0(void *, void *);
    extern void func_0020EB40(void *);
    extern void func_0020C940(void *, void *, void *, void *);
    extern void func_0020BC00(void *, void *);
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern s32 func_00101600(void *);
    extern f32 func_001018E0(f32, f32);
    extern s32 func_002086D0(void *, s64);

    extern f32 func_001A6898(f32);
    extern f32 func_001A6A88(f32);
    extern void func_002075F0(void *, s32, s32);
    Obj_b051_01E003A0 *o; /* a copy of obj: needed for the match (register order) */
    s32 k;
    s32 h __attribute__((aligned(16))); /* aligned: its spill slot, needed for the match */
    f32 m0[16];
    f32 m1[16];
    V4_b051_01E003A0 org;
    Tex_b051_01E003A0 t;
    Xyz_b051_01E003A0 scr;
    Pkt1_b051_01E003A0 p1 __attribute__((aligned(8)));
    Pkt2_b051_01E003A0 p2 __attribute__((aligned(8)));
    f32 depth;
    s32 i;
    s32 segs;
    f32 zf;
    f32 px;
    f32 py;
    f32 x;
    f32 y;
    f32 step;
    f32 r;
    f32 w;
    f32 v;
    f32 a;
    u8 d;

    o = obj;
    t = D_01E072D0_b706;
    h = dotr_b_sheet(t.id, t.kind);
    for (k = 0; k < n; k++) {
        if (k != 0) {
            o++;
        }
        if (func_00101AF0(o) == 0) {
            continue;
        }
        o->pos.x += o->vel.x;
        o->pos.y += o->vel.y;
        o->pos.z += o->vel.z;
        o->radius += o->grow;
        org = o->org;
        segs = o->segs;
        segs = segs > 9 ? 9 : segs; /* this form for the match */
        func_00101BA0(o, &o->pos);
        func_0020EB40(m1);
        func_0020C940(m0, NULL, NULL, &o->pos);
        func_0020BC00(m1, m0);
        dotr_mesh_center_t center;
        if (!dotr_b_mesh_center(&org, m1, &center)) continue;
        r = func_001018E0(o->radius, center.w) * (1.0f / 16);
        w = func_001018E0(o->width, center.w) * (1.0f / 16);
        dotr_mesh_begin(&p1, DOTR_MESH_TRI);
        p1.v[0].r = o->ir;
        p1.v[1].r = p1.v[2].r = o->r;
        p1.v[0].g = o->ig;
        p1.v[1].g = p1.v[2].g = o->g;
        p1.v[0].b = o->ib;
        p1.v[1].b = p1.v[2].b = o->b;
        p1.v[0].q = p1.v[1].q = p1.v[2].q = 1.0f;
        if (o->flags & 8) {
            dotr_mesh_blend(&p1, DOTR_MESH_DARK);
        } else {
            dotr_mesh_blend(&p1, DOTR_MESH_ADD);
        }
        dotr_mesh_begin(&p2, DOTR_MESH_SHEET);
        p2.r = o->r;
        p2.g = o->g;
        p2.b = o->b;
        p2.q = 1.0f;
        dotr_b_mesh_tile(&p2, &t, (unsigned)h);
        p1.v[0].a = o->alpha;
        p2.a = o->alpha >> 1;
        p1.v[1].a = p1.v[2].a = 0;
        if (!(o->flags & 0x40)) {
            if (o->cur < 8) {
                p1.v[0].a = (o->alpha >> 3) * o->cur;
                p2.a = (o->alpha >> 4) * o->cur;
            } else {
                d = o->max - o->cur;
                if (d < 8) {
                    p1.v[0].a = (o->alpha >> 3) * d;
                    p2.a = (o->alpha >> 4) * d;
                }
            }
        }
        if (o->cur & 1) {
            if (o->flags & 2) {
                if (p1.v[0].a > 0x10) {
                    p1.v[0].a -= 0x10;
                }
            }
            if (o->flags & 4) {
                if (p1.v[0].a > 0) {
                    p1.v[0].a >>= 1;
                }
            }
        }
        dotr_b_mesh_halo(&center, r, w, segs, o->flags, &p1, &p2);
    }
    return 1;
}

/* OVL_WARM */

/* shape b029:01E02B80, 696 insns, 37 copies: update and draw ribbon emitters (0x68 bytes each, may turn toward a
   target object); each segment is projected and drawn as a quad from the emitter's origin, widened on screen */

typedef struct Uvs_b029_01E02B80 {
    s32 kind;
    u8 tex;
    u8 b5;
    u16 pad6;
    s32 u0, v0, u1, v1;
} Uvs_b029_01E02B80;

typedef struct Rib_b029_01E02B80 {
    u8 age;
    u8 b1;
    u8 life;
    u8 b3;
    u8 flags;
    u8 b5[3];
    u8 count;
    u8 k;
    u8 idx;
    u8 b5c;
    u8 frame;
    u8 hold;
    u8 target;
    u8 padF;
    u8 *pts;
    f32 scale;
    f32 f18;
    f32 width;
    u8 b0, g0, r0, a0;
    u8 b1c, g1, r1, a1;
    f32 pos[3];
    u8 pad34[4];
    f32 vel[3];
    u8 pad44[4];
    s32 rot[3];
    u8 pad54[4];
    s32 drot[3];
    u8 pad64[4];
} Rib_b029_01E02B80;

typedef struct Xyz_b029_01E02B80 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Xyz_b029_01E02B80;

typedef struct Vtx_b029_01E02B80 {
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b029_01E02B80 xyz;
} Vtx_b029_01E02B80;

typedef struct Pk_b029_01E02B80 {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Vtx_b029_01E02B80 v[4];
    u8 pad70[0x20];
} Pk_b029_01E02B80;


static s32 func_01E02CB0_b706(Rib_b029_01E02B80 *arg0, s32 id, s32 n) {
    extern s32 func_00205440(void *point, void *matrix, void *out, f32 *outW);
    extern void func_00101BA0(void *, void *);
    extern void func_001020B0(void *, s32, u32);

    extern void func_0020C940(void *dst, void *p1, void *p2, void *p3);
    extern void func_0020BC00(void *dst, void *src);

    extern s32 func_001F53A0(void);
    extern s32 func_001F5620(s32, s32, void *);
    Rib_b029_01E02B80 *p = arg0;
    s32 i __attribute__((aligned(16)));
    s32 life __attribute__((aligned(16)));
    s32 j __attribute__((aligned(16)));
    s32 tex;
    u8 k;
    s32 dx;
    s32 dy;
    f32 h;
    f32 ang;
    f32 zf;
    f32 x;
    f32 lf;
    f32 half;
    f32 y;
    f32 z;
    f32 b;
    f32 rad;

    f32 m2[4][4];
    f32 m[4][4];
    Xyz_b029_01E02B80 s[2];
    f32 v[4];
    Vec4f d;
    Vec4f tgt;
    extern Uvs_b029_01E02B80 D_01E072F0_b706;
    Uvs_b029_01E02B80 tbl = D_01E072F0_b706;
    Uvs_b029_01E02B80 uvs;
    Pk_b029_01E02B80 pk __attribute__((aligned(8)));
    f32 depth[2];

    for (i = 0; i < n; i++) {
        if (i != 0) {
            p++;
        }
        if (func_00101AF0(p) == 0) {
            continue;
        }
        if (p->flags & 4) {
            tex = dotr_b_sheet(5, p->idx);
            uvs.b5 = p->b5c;
            dotr_b_mesh_frame(&uvs, p->frame, 0);
        } else {
            tex = dotr_b_sheet(tbl.kind, tbl.tex);
            uvs = tbl;
        }
        if (!(p->flags & 2)) {
            uvs.v0 -= 0x10;
            uvs.v1 -= 0x10;
        }
        ang = 0.0f;
        k = p->k;
        if (p->age < p->hold) {
            life = p->life - p->hold;
        } else {
            life = p->life - p->age;
        }
        p->pos[0] += p->vel[0];
        p->pos[1] += p->vel[1];
        p->pos[2] += p->vel[2];
        p->rot[0] += p->drot[0];
        p->rot[1] += p->drot[1];
        p->rot[2] += p->drot[2];
        func_00101BA0(p, p->pos);
        if (p->flags & 8) {
            func_001F5620(func_001F53A0(), p->target, &tgt);
            d.x = tgt.x - p->pos[0];
            d.y = tgt.y - p->pos[1];
            d.z = tgt.z - p->pos[2];
            func_00101940(&d, p->rot);
        }
        func_0020EB40(m);
        func_0020C940(m2, 0, p->rot, p->pos);
        func_0020BC00(m, m2);
        dotr_mesh_begin(&pk, DOTR_MESH_LIT);
        pk.v[0].r = pk.v[1].r = p->r0;
        pk.v[2].r = pk.v[3].r = p->r1;
        pk.v[0].g = pk.v[1].g = p->g0;
        pk.v[2].g = pk.v[3].g = p->g1;
        pk.v[0].b = pk.v[1].b = p->b0;
        pk.v[2].b = pk.v[3].b = p->b1c;
        pk.v[0].q = pk.v[1].q = pk.v[2].q = pk.v[3].q = 1.0f;
        if (p->age < 8 && !(p->flags & 0x40)) {
            pk.v[0].a = pk.v[1].a = pk.v[2].a = (p->a0 >> 3) * p->age;
            pk.v[3].a = (p->a1 >> 3) * p->age;
        } else {
            pk.v[0].a = pk.v[1].a = pk.v[2].a = p->a0;
            pk.v[3].a = p->a1;
        }
        dotr_b_mesh_tile(&pk, &uvs, (unsigned)(tex));
        v[0] = v[1] = v[2] = 0.0f;
        dotr_mesh_center_t edge[2];
        if (!dotr_b_mesh_center(v, m, &edge[1])) continue;
        for (j = 0; j < p->count; j++) {
            if (p->flags & 1) {
                x = p->scale * (f32)(p->pts[k] - p->pts[k + 1]) / 255.0f;
                y = p->scale * (f32)(p->pts[k + 2] - p->pts[k + 3]) / 255.0f;
                z = p->scale * (f32)(p->pts[k + 4] - p->pts[k + 5]) / 255.0f;
                k += 6;
            } else {
                ang += 17.0f;
                if (!(ang <= 360.0f)) {
                    ang -= 360.0f;
                }
                b = p->f18 * (f32)(u32)p->pts[k++] / 255.0f;
                rad = 3.1415927f * ang / 180.0f;
                x = b * func_001A6898(rad);
                z = b * func_001A6A88(rad);
                half = p->scale / 2.0f;
                y = half + half * ((f32)(u32)p->pts[k++] / 255.0f);
            }
            lf = (f32)life;
            v[0] = x * lf;
            v[1] = y * lf;
            v[2] = z * lf;
            if (!dotr_b_mesh_center(v, m, edge)) continue;
            h = func_001018E0(p->width, edge[0].w) * (1.0f / 16);
            dotr_b_mesh_ray(edge, h, p->flags, &pk);
        }
    }
    return 1;
}

/* shape b601:01E003A0 (ShFx_Gus2), 579 insns, 30 copies (-O3,p): moves and draws n spark emitters (0x44 bytes each):
   velocity, gravity, floor bounce, size growth, optional follow; each live one is one camera-facing square of its
   size around its projected point, with one of four texture corner orders picked by flags & 0x30.; the source of
   shape b061:01E01170, built here at -O3 */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b601_01E003A0;

typedef struct {
    u64 uv;
    Xyz_b601_01E003A0 xyz;
} Vtx_b601_01E003A0;

typedef struct {
    s16 tag;
    u16 count;
    s32 pad;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    Vtx_b601_01E003A0 v[4];
    u8 tail[0x20];
} Pkt_b601_01E003A0;

typedef struct {
    s32 id;
    u8 kind;
    u8 page;
    u8 pad06[0x12];
} Tex_b601_01E003A0;

typedef struct {
    u8 life;
    u8 pad01;
    u8 max;
    u8 pad03;
    u8 flags;
    u8 follow;
    u8 pad06[2];
    u8 texkind;
    u8 mode;
    u8 texmode;
    u8 page;
    u8 b, g, r, a;
    f32 size;
    f32 grow;
    f32 gravity;
    f32 floor;
    f32 px, py, pz;
    f32 vx, vy, vz;
    f32 ax, ay, az;
} Spark_b601_01E003A0;

#pragma optimization_level 3

/* ot aligned: its spill slot, needed for the match */

static s32 func_01E03790_b706(void *arg0, s32 ot, s32 n) {
    extern s32 func_00202BF0(s32, s32);
    extern s32 func_00101AF0(void *);
    extern void func_00101BA0(void *, void *);
    extern void func_0020EB40(void *);
    extern s32 func_001022D0(u32 kind, s32 frame);
    extern void func_001020B0(void *, s32, u32);

    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern s32 func_00101600(void *);
    extern f32 func_001018E0(f32, f32);
    extern void func_002075F0(void *, s32, s32);
    f32 mat[16];
    Vec4f pt;
    Vec4f tmp;
    Tex_b601_01E003A0 td;
    Pkt_b601_01E003A0 pkt __attribute__((aligned(8)));
    Xyz_b601_01E003A0 scr;
    f32 depth;
    Spark_b601_01E003A0 *e;
    s32 i;
    s32 tex;
    s32 mode;
    s32 d;
    f32 s;
    f32 zf;

    e = arg0;
    for (i = 0; i < n; i++) {
        if (i != 0) {
            e = (Spark_b601_01E003A0 *)((u8 *)e + 0x44);
        }
        if (func_00101AF0(e) == 0) {
            continue;
        }
        tex = dotr_b_sheet(5, e->texkind);
        e->vx += e->ax;
        e->vy += e->ay + e->gravity;
        e->vz += e->az;
        e->px += e->vx;
        e->py += e->vy;
        e->pz += e->vz;
        e->size += e->grow;
        if (e->py < e->floor) {
            e->py = e->floor;
            if (e->flags & 2) {
                e->vy = -(0.7f * e->vy);
            }
        }
        if (e->follow != 0) {
            func_00101BA0(e, &tmp);
            e->px = tmp.x;
            e->py = tmp.y;
            e->pz = tmp.z;
        }
        pt.x = e->px;
        pt.y = e->py;
        pt.z = e->pz;
        func_0020EB40(mat);
        dotr_mesh_begin(&pkt, DOTR_MESH_SHEET);
        pkt.r = e->r;
        pkt.g = e->g;
        pkt.b = e->b;
        pkt.q = 1.0f;
        d = e->max - e->life;
        mode = e->mode;
        if (e->flags & 1) {
            mode = (u8)func_001022D0(e->texmode, d);
            if (e->flags & 4) {
                e->flags &= 0xCF;
                e->flags |= ((func_0019A5C8() >> 4) & 3) << 4;
            }
        }
        td.page = e->page;
        dotr_b_mesh_frame(&td, mode, e->texmode);
        dotr_b_mesh_tile(&pkt, &td, (unsigned)tex);
        pkt.a = e->a;
        if (!(e->flags & 0x40) && e->life < 16) {
            pkt.a = (e->a >> 4) * e->life;
        }
        dotr_mesh_center_t center;
        if (dotr_b_mesh_center(&pt, mat, &center)) {
            s = func_001018E0(e->size, center.w) * (1.0f / 16);
            dotr_b_mesh_square(&center, s, e->flags, &pkt);
        }
    }
    return 1;
}
#pragma optimization_level reset

/* shape b029:01E05AA0 (ShFx_ReqBlur), 286 insns, 10 copies: a flat textured screen quad shown between frames
   start..end, fading in over the first fade frames and out over the last 2 x fade; corners from the object (x16,
   offset to the screen centre). The original's far-depth chain writes corner 1 twice and never corner 2 */

typedef struct {
    u16 start;
    u16 end;
    u8 pad4;
    u8 fade;
    u8 tex;
    u8 pad7;
    f32 level;
    s32 x[4];
    s32 y[4];
    u8 b, g, r;
} Obj_b029_01E05AA0;

typedef struct {
    s16 n;
    u16 nreg;
    s32 pad4;
    u64 regs;
} Hdr_b029_01E05AA0;

typedef struct {
    u16 u : 14;
    u16 pu : 2;
    u16 v : 14;
    u16 pv : 2;
    u32 pad4;
} Uv_b029_01E05AA0;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b029_01E05AA0;

typedef struct {
    Hdr_b029_01E05AA0 h;
    struct {
        u8 r, g, b, a;
        f32 q;
        Uv_b029_01E05AA0 uv;
        Xyz_b029_01E05AA0 xyz;
    } v[4];
    u8 tail[0x20];
} Pk_b029_01E05AA0;

typedef struct {
    u8 pad0[5];
    u8 tex;
    u8 pad6[0x12];
} Tex_b029_01E05AA0;

static s32 func_01E040A0_b706(Obj_b029_01E05AA0 *obj, s32 dst, u16 frame) {
    Tex_b029_01E05AA0 tex;
    Pk_b029_01E05AA0 pk __attribute__((aligned(8)));
    u8 o[4];
    u8 a;
    s32 d;

    if (frame >= obj->start && frame <= obj->end) {
        dotr_mesh_begin(&pk, DOTR_MESH_LIT);
        dotr_mesh_surface(&pk, DOTR_MESH_DISPLAY, 1);
        pk.v[0].r = pk.v[1].r = pk.v[2].r = pk.v[3].r = obj->r;
        pk.v[0].g = pk.v[1].g = pk.v[2].g = pk.v[3].g = obj->g;
        pk.v[0].b = pk.v[1].b = pk.v[2].b = pk.v[3].b = obj->b;
        pk.v[0].q = pk.v[1].q = pk.v[2].q = pk.v[3].q = 1.0f;
        d = frame - obj->start;
        a = obj->fade * 16;
        if (d < obj->fade) {
            a = d * 16;
        }
        if (obj->end - frame < obj->fade * 2) {
            a = (obj->end - frame) * 8;
        }
        pk.v[0].a = pk.v[1].a = pk.v[2].a = pk.v[3].a = a;
        tex.tex = obj->tex;
        dotr_mesh_blend(&pk, dotr_b_blend(&tex));
        dotr_b_mesh_feedback(&pk, obj->x, obj->y, (unsigned)obj->level);
    }
    return 1;
}

/* shape b379:01E020F0, 95 insns: if the value lies in [lo, hi] draw a full-screen flat quad (0x6BF8,0x71F8 -
   0x93F8,0x8DF8) in the source colour at the source depth, into a fresh draw buffer and close it */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b379_01E020F0;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    Xyz_b379_01E020F0 v[2];
    u64 tail;
} Flat_b379_01E020F0;

typedef struct {
    u16 lo;
    u16 hi;
    u8 pad4[4];
    f32 depth;
    u8 b, g, r, a;
} Src_b379_01E020F0;

static s32 func_01E04520_b706(Src_b379_01E020F0 *src, s32 arg1, s32 v) {
    dotr_mesh_span_t view_flat;
    extern s32 func_00207F60(void);
    extern s64 func_00208D00(s32 mode);
    extern void func_00207FD0(s32, s32, s32);
    Flat_b379_01E020F0 flat __attribute__((aligned(8)));
    s32 buf;

    buf = dotr_b_mesh_group_begin();
    if ((u16)v >= src->lo && (u16)v <= src->hi) {
        dotr_mesh_begin(&flat, DOTR_MESH_RECT);
        flat.r = src->r;
        flat.g = src->g;
        flat.b = src->b;
        flat.a = src->a;
        flat.q = 1.0f;
        view_flat.v[0][0] = 1727.5f;
        view_flat.v[0][1] = 1823.5f;
        view_flat.v[0][2] = 0x1.fffffep-1f;
        view_flat.v[1][0] = 2367.5f;
        view_flat.v[1][1] = 2271.5f;
        view_flat.v[1][2] = 0x1.fffffcp-1f;
        dotr_mesh_blend(&flat, DOTR_MESH_DIFFERENCE);
        dotr_b_mesh_submit(&view_flat, &flat, (u32)src->depth);
        dotr_b_mesh_group_end(buf);
    }
    return 1;
}

/* shape b005:01E012D0 (ShFx_Lbb), 655 insns, 8 copies (-O3,p): draws n ball emitters (0x50 bytes each): a half
   circle of 2*seg+1 points (seg up to 9, radius r grown by dr) turned round y in 4*seg steps as textured quads, with
   optional backface cull, s/t flips by life, blink and end fades */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b005_01E012D0;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    f32 s, t;
    Xyz_b005_01E012D0 xyz;
} Vtx_b005_01E012D0;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b005_01E012D0 v[4];
    u8 tail[0x20];
} Pkt_b005_01E012D0;

typedef struct {
    u8 b, g, r, a;
} Col_b005_01E012D0;

typedef struct {
    u8 life;
    u8 pad1;
    u8 end;
    u8 pad3;
    u8 flags;
    u8 pad5[2];
    u8 seg;
    u8 tex;
    u8 pad9;
    u8 mode;
    u8 padB;
    f32 usize;
    f32 vscale;
    f32 r;
    f32 dr;
    Col_b005_01E012D0 c;
    Vec4f pos;
    s32 rot[4];
    s32 drot[4];
} Lbb_b005_01E012D0;

#pragma optimization_level 3
/* ot aligned: its spill slot, needed for the match */
static s32 func_01E046A0_b706(Lbb_b005_01E012D0 *arg0, s32 ot, s32 n) {
    dotr_mesh_span_t view_pkt = {0};
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern void func_0020BC00(void *, void *);
    extern void func_00101BA0(void *, void *);
    f32 mat2[16];
    f32 mat[16];
    Vec4f v[4];
    Vec4f pts[20];
    _Alignas(16) float row[20][4] = {0};
    s32 vis[20];
    f32 dep[20];
    f32 rm[16];
    s32 rot[4];
    Pkt_b005_01E012D0 pkt;
    _Alignas(16) float prev[4] = {0};
    f32 depth;
    Lbb_b005_01E012D0 *e;
    s32 j;
    s32 m;
    s32 on;
    s32 nseg;
    s32 pon;
    s32 i;
    s32 tex __attribute__((aligned(16)));
    s32 k;
    s32 dang;
    s32 ang;
    f32 step;
    f32 a;
    f32 ustep;
    f32 vstep;
    f32 v0;
    f32 pdep;
    f32 cross;
    DOTR_MESH_DEPTH z;
    u8 al;

    e = arg0;
    for (i = 0; i < n; i++) {
        if (i != 0) {
            e++;
        }
        if (func_00101AF0(e) == 0) {
            continue;
        }
        tex = dotr_b_sheet(5, e->tex);
        e->r += e->dr;
        e->rot[0] += e->drot[0];
        e->rot[1] += e->drot[1];
        e->rot[2] += e->drot[2];
        nseg = e->seg;
        if (nseg > 9) {
            nseg = 9;
        }
        step = 90.0f / nseg;
        func_00101BA0(e, &e->pos);
        func_0020EB40(mat);
        func_0020C940(mat2, NULL, e->rot, &e->pos);
        func_0020BC00(mat, mat2);
        for (m = 1; m < nseg + 1; m++) {
            a = 3.1415927f * (step * m) / 180.0f;
            pts[nseg + m].x = pts[nseg - m].x = e->r * func_001A6898(a);
            pts[nseg + m].y = e->r * func_001A6A88(a);
            pts[nseg - m].y = -pts[nseg + m].y;
            pts[nseg - m].z = 0.0f;
            pts[nseg + m].z = 0.0f;
        }
        pts[nseg].x = e->r;
        pts[nseg].z = 0.0f;
        pts[nseg].y = 0.0f;
        rot[2] = 0;
        rot[0] = 0;
        dang = 0x10000 / (nseg * 4);
        ustep = e->usize / (nseg * 4);
        m = nseg * 2;
        vstep = e->usize / m;
        v0 = e->vscale * (e->end - e->life);
        if (e->mode & 4) {
            m = nseg;
        }
        for (k = 0, ang = 0; k < nseg * 4 + 1; k++) {
            if (k == (nseg * 4)) {
                rot[1] = 0;
            } else {
                rot[1] = ang;
            }
            func_0020C630(rm, rot);
            for (j = 0; j < m + 1; j++) {
                dotr_mesh_begin(&pkt, DOTR_MESH_LIT);
                func_0020CDD0(v, rm, &pts[j]);
                on = dotr_mesh_span_project(&view_pkt.v[0], v, mat, &depth, 1);
                __builtin_memcpy(view_pkt.v[1], row[j], sizeof view_pkt.v[1]);
                __builtin_memcpy(view_pkt.v[2], prev, sizeof view_pkt.v[2]);
                if (j) __builtin_memcpy(view_pkt.v[3], row[j - 1], sizeof view_pkt.v[3]);
                while (k != 0 && j != 0) {
                    if (on == 0 || pon == 0 || vis[j] == 0 || vis[j - 1] == 0) {
                        break;
                    }
                    if (e->mode & 1) {
                        if (j == 1) {
                            cross = (view_pkt.v[1][0] - view_pkt.v[0][0]) * (view_pkt.v[2][1] - view_pkt.v[0][1]) -
                                    (view_pkt.v[2][0] - view_pkt.v[0][0]) * (view_pkt.v[1][1] - view_pkt.v[0][1]);
                        } else {
                            cross = (view_pkt.v[0][0] - view_pkt.v[2][0]) * (view_pkt.v[3][1] - view_pkt.v[2][1]) -
                                    (view_pkt.v[3][0] - view_pkt.v[2][0]) * (view_pkt.v[0][1] - view_pkt.v[2][1]);
                        }
                        if (!(cross <= 0.0f)) {
                            goto next;
                        }
                    }
                    pkt.v[0].q = 1.0f / depth;
                    pkt.v[1].q = 1.0f / dep[j];
                    pkt.v[2].q = 1.0f / pdep;
                    pkt.v[3].q = 1.0f / dep[j - 1];
                    pkt.v[0].s = ustep * k / depth;
                    pkt.v[0].t = (v0 + vstep * j) / depth;
                    pkt.v[1].s = ustep * (k - 1) / dep[j];
                    pkt.v[1].t = (v0 + vstep * j) / dep[j];
                    pkt.v[2].s = ustep * k / pdep;
                    pkt.v[2].t = (v0 + vstep * (j - 1)) / pdep;
                    pkt.v[3].s = ustep * (k - 1) / dep[j - 1];
                    pkt.v[3].t = (v0 + vstep * (j - 1)) / dep[j - 1];
                    if (e->mode & 8) {
                        switch (e->life & 3) {
                        case 3:
                            pkt.v[0].s = (1.0f - pkt.v[0].s * depth) / depth;
                            pkt.v[1].s = (1.0f - pkt.v[1].s * dep[j]) / dep[j];
                            pkt.v[2].s = (1.0f - pkt.v[2].s * pdep) / pdep;
                            pkt.v[3].s = (1.0f - pkt.v[3].s * dep[j - 1]) / dep[j - 1];
                            break;
                        case 1:
                            pkt.v[0].t = (1.0f - pkt.v[0].t * depth) / depth;
                            pkt.v[1].t = (1.0f - pkt.v[1].t * dep[j]) / dep[j];
                            pkt.v[2].t = (1.0f - pkt.v[2].t * pdep) / pdep;
                            pkt.v[3].t = (1.0f - pkt.v[3].t * dep[j - 1]) / dep[j - 1];
                            break;
                        case 2:
                            pkt.v[0].s = (1.0f - pkt.v[0].s * depth) / depth;
                            pkt.v[1].s = (1.0f - pkt.v[1].s * dep[j]) / dep[j];
                            pkt.v[2].s = (1.0f - pkt.v[2].s * pdep) / pdep;
                            pkt.v[3].s = (1.0f - pkt.v[3].s * dep[j - 1]) / dep[j - 1];
                            pkt.v[0].t = (1.0f - pkt.v[0].t * depth) / depth;
                            pkt.v[1].t = (1.0f - pkt.v[1].t * dep[j]) / dep[j];
                            pkt.v[2].t = (1.0f - pkt.v[2].t * pdep) / pdep;
                            pkt.v[3].t = (1.0f - pkt.v[3].t * dep[j - 1]) / dep[j - 1];
                            break;
                        }
                    }
                    dotr_b_mesh_wrap(&pkt,1);
                    dotr_mesh_blend(&pkt, DOTR_MESH_ADD);
                    if (!(e->flags & 0x40) && e->life < 8) {
                        al = (e->c.a >> 3) * e->life;
                    } else {
                        al = e->c.a;
                    }
                    if ((e->mode & 2) && (e->life & 1)) {
                        pkt.v[0].a = pkt.v[1].a = pkt.v[2].a = pkt.v[3].a = 0;
                    } else {
                        pkt.v[0].a = pkt.v[1].a = pkt.v[2].a = pkt.v[3].a = al;
                    }
                    if (e->mode & 4) {
                        if (j == nseg - 1) {
                            pkt.v[0].a = pkt.v[1].a = al >> 1;
                        }
                        if (j == nseg) {
                            pkt.v[0].a = pkt.v[1].a = 0;
                            pkt.v[2].a = pkt.v[3].a = al >> 1;
                        }
                    }
                    pkt.v[0].r = pkt.v[1].r = pkt.v[2].r = pkt.v[3].r = e->c.r;
                    pkt.v[0].g = pkt.v[1].g = pkt.v[2].g = pkt.v[3].g = e->c.g;
                    pkt.v[0].b = pkt.v[1].b = pkt.v[2].b = pkt.v[3].b = e->c.b;
                    dotr_mesh_surface(&pkt, (unsigned)tex, 1);
                    if (e->flags & 0x80) {
                        z = 0.0f;
                    } else {
                        z = (u32)((depth + pdep + dep[j] + dep[j - 1]) / 4.0f);
                    }
                    dotr_b_mesh_submit(&view_pkt, &pkt, (u32)z);
                    break;
                }
            next:
                if (j != 0) {
                    __builtin_memcpy(row[j - 1], prev, sizeof prev);
                    dep[j - 1] = pdep;
                    vis[j - 1] = pon;
                }
                __builtin_memcpy(prev, view_pkt.v[0], sizeof prev);
                pdep = depth;
                pon = on;
            }
            __builtin_memcpy(row[j - 1], view_pkt.v[0], sizeof prev);
            vis[j - 1] = on;
            dep[j - 1] = depth;
            ang += dang;
        }
    }
    return 1;
}
#pragma optimization_level reset

/* shape b706:01E050E0 (ShFx_Lap4p), 318 insns, 1 copy: n four-point laps (0x50 bytes each): project the four corners,
   scroll the texture by age * f14 / f18 (wrapped to 0..1), draw one perspective-correct textured quad (texture 5:b8)
   in the lap's colour, alpha faded in over the first 8 frames unless flag 0x40; flag 0x80 puts it on the far plane,
   else it sorts by the mean depth. The s coordinate uses the corner loop's final counter (4 and 5); the packet has the
   0x20 tail, the projected xyz are bitfield structs copied whole, the spilled ot is aligned(8) */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b706_01E050E0;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    f32 s;
    f32 t;
    Xyz_b706_01E050E0 p;
} Vtx_b706_01E050E0;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b706_01E050E0 v[4];
    u8 tail[0x20];
} Pkt_b706_01E050E0;

typedef struct {
    f32 x, y, z;
} P3_b706_01E050E0;

typedef struct {
    u8 life;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
    u8 pad5[3];
    u8 tex;
    u8 pad9[3];
    f32 tw;
    u8 pad10[4];
    f32 su;
    f32 sv;
    u8 b, g, r, a;
    P3_b706_01E050E0 pts[4];
} Lap_b706_01E050E0;

static s32 func_01E050E0_b706(void *arg0, s32 ot, s32 n) {
    dotr_mesh_span_t view_pk;
    extern s32 func_00101AF0(void *);

    extern void func_0020EB40(void *);
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern void func_002075F0(void *, s32, s32);
    f32 m[16];
    Vec4f v;
    Xyz_b706_01E050E0 xyz[4];
    f32 depth[4];
    Pkt_b706_01E050E0 pk;
    Lap_b706_01E050E0 *e;
    s32 i;
    void *tex;
    s32 k;
    s32 age;
    s32 a;
    f32 tw;
    f32 v0;
    f32 u0;
    DOTR_MESH_DEPTH z;

    e = arg0;
    for (i = 0; i < n; i++) {
        if (i != 0) {
            e = (Lap_b706_01E050E0 *)((u8 *)e + 0x50);
        }
        if (func_00101AF0(e) == 0) {
            continue;
        }
        tex = (void *)dotr_b_sheet(5, e->tex);
        func_0020EB40(m);
        for (k = 0; k < 4; k++) {
            v.x = e->pts[k].x;
            v.y = e->pts[k].y;
            v.z = e->pts[k].z;
            dotr_b_mesh_samples(&v, m, &xyz[k], &depth[k], 1, 0);
        }
        age = e->max - e->life;
        u0 = e->su * age;
        tw = e->tw;
        if (u0 > 1.0f) {
            u0 -= (s32)u0;
        }
        v0 = e->sv * age;
        if (v0 > 1.0f) {
            v0 -= (s32)v0;
        }
        dotr_mesh_begin(&pk, DOTR_MESH_LIT);
        pk.v[0].q = 1.0f / depth[0];
        pk.v[1].q = 1.0f / depth[1];
        pk.v[2].q = 1.0f / depth[2];
        pk.v[3].q = 1.0f / depth[3];
        pk.v[0].s = (u0 + tw * k) / depth[0];
        pk.v[0].t = (1.0f + v0) / depth[0];
        pk.v[1].s = (u0 + tw * (k + 1)) / depth[1];
        pk.v[1].t = (1.0f + v0) / depth[1];
        pk.v[2].s = (u0 + tw * k) / depth[2];
        pk.v[2].t = v0 / depth[2];
        pk.v[3].s = (u0 + tw * (k + 1)) / depth[3];
        pk.v[3].t = v0 / depth[3];
        view_pk.v[0][0] = xyz[0].x * 0.0625f;
        view_pk.v[0][1] = xyz[0].y * 0.0625f;
        view_pk.v[0][2] = xyz[0].z * 0x1p-24f;
        view_pk.v[1][0] = xyz[1].x * 0.0625f;
        view_pk.v[1][1] = xyz[1].y * 0.0625f;
        view_pk.v[1][2] = xyz[1].z * 0x1p-24f;
        view_pk.v[2][0] = xyz[2].x * 0.0625f;
        view_pk.v[2][1] = xyz[2].y * 0.0625f;
        view_pk.v[2][2] = xyz[2].z * 0x1p-24f;
        view_pk.v[3][0] = xyz[3].x * 0.0625f;
        view_pk.v[3][1] = xyz[3].y * 0.0625f;
        view_pk.v[3][2] = xyz[3].z * 0x1p-24f;
        dotr_mesh_blend(&pk, DOTR_MESH_ADD);
        if (!(e->flags & 0x40) && e->life < 8) {
            a = (e->a >> 3) * e->life;
        } else {
            a = e->a;
        }
        pk.v[0].r = pk.v[1].r = pk.v[2].r = pk.v[3].r = e->r;
        pk.v[0].g = pk.v[1].g = pk.v[2].g = pk.v[3].g = e->g;
        pk.v[0].b = pk.v[1].b = pk.v[2].b = pk.v[3].b = e->b;
        pk.v[0].a = pk.v[1].a = pk.v[2].a = pk.v[3].a = a;
        dotr_mesh_surface(&pk, (unsigned)tex, 1);
        if (e->flags & 0x80) {
            view_pk.v[0][2] = view_pk.v[1][2] = view_pk.v[2][2] = view_pk.v[3][2] = 0x1.fffffcp-1f;
            z = 0.0f;
        } else {
            z = (u32)((depth[0] + depth[1] + depth[2] + depth[3]) / 4.0f);
        }
        dotr_b_mesh_submit(&view_pk, &pk, (u32)z);
    }
    return 1;
}

/* shape b706:01E055E0 (b706), 1820 insns, 1 copy: b706 scene director: -3/-2 end, code >= 0 clears the scene, takes
   both units, the camera and five joints; else counts frames: the blur, fades, three lightning strikes between joints
   1 and 2 with rings, sparks and the emitter, the laps, the ray and flear on joint 2, gust columns, then the reversal
   flash, two rays, a flear, the ball and 300 sparks at the target on frame 360; per-frame bolt columns, lap corners,
   a strike every odd frame in 112..140; steps every effect; returns 6 in 360..396, 1/2 on frames 350/357 */

typedef struct {
    f32 x, y, z;
} V3_b706_01E055E0;

typedef struct {
    u8 pad0[4];
    u8 on;
    u8 b5;
    u8 b6;
    u8 pad7[0xD];
    f32 f14;
    f32 f18;
    f32 f1C;
    Vec4f pos;
    f32 f30;
    f32 f34;
    u8 pad38[0x18];
    f32 f50;
    u8 pad54[0xC];
} Emit_b706_01E055E0;

typedef struct {
    u16 a;
    u16 b;
} Wv_b706_01E055E0;

typedef struct {
    u8 pad0[4];
    u8 flags;
    u8 b5;
    u8 pad6;
    u8 segs;
    u8 b, g, r;
    u8 padB;
    u8 ib, ig, ir;
    u8 alpha;
    f32 radius;
    f32 grow;
    f32 width;
    Vec4f pos;
    u8 pad2C[0x20];
} Flear_b706_01E055E0;

typedef struct {
    u8 life;
    u8 pad1[3];
    u8 flags;
    u8 b5;
    u8 pad6[2];
    u8 b8;
    u8 b9;
    u8 bA;
    u8 bB;
    u8 bC;
    u8 bD;
    u8 padE[2];
    s8 *tbl;
    f32 f14;
    f32 f18;
    f32 f1C;
    u8 c20[4];
    u8 c24[4];
    Vec4f pos;
    u8 pad38[0x20];
    s32 w58;
    s32 w5C;
    s32 w60;
    u8 pad64[4];
} Ray_b706_01E055E0;

typedef struct {
    u8 pad0[4];
    u8 b4;
    u8 pad5[3];
    u8 b8;
    u8 b9;
    u8 bA;
    u8 bB;
    u8 c[4];
    f32 f10;
    f32 f14;
    f32 f18;
    f32 f1C;
    f32 x;
    f32 y;
    f32 z;
    f32 f2C;
    f32 f30;
    f32 f34;
    f32 f38;
    f32 f3C;
    f32 f40;
} Part_b706_01E055E0;

typedef struct {
    u8 pad0[4];
    u8 on;
    u8 pad5[3];
} Fade_b706_01E055E0;

typedef struct {
    u8 life;
    u8 pad1[3];
    u8 b4;
    u8 b5;
    u8 pad6[2];
    u8 b8;
    u8 pad9[2];
    u8 bB;
    u8 bC;
    u8 bD;
    u8 padE[2];
    f32 f10;
    f32 f14;
    u8 c[4];
    V3_b706_01E055E0 p;
    V3_b706_01E055E0 q;
    u8 pad34[0xC];
} Bolt_b706_01E055E0;

typedef struct {
    u16 start;
    u16 end;
    u8 pad4;
    u8 fade;
    u8 tex;
    u8 pad7;
    f32 level;
    s32 x[4];
    s32 y[4];
    u8 b, g, r;
    u8 pad2F;
} Blur_b706_01E055E0;

typedef struct {
    u16 lo;
    u16 hi;
    u8 pad4[4];
    f32 depth;
    u8 b, g, r, a;
} Rev_b706_01E055E0;

typedef struct {
    u8 life;
    u8 pad1[6];
    u8 b7;
    u8 b8;
    u8 b9;
    u8 bA;
    u8 padB;
    f32 fC;
    f32 f10;
    f32 f14;
    f32 f18;
    u8 c[4];
    Vec4f pos;
    s32 w30;
    u8 pad34[0x1C];
} Lbb_b706_01E055E0;

typedef struct {
    u8 life;
    u8 pad1[3];
    u8 b4;
    u8 pad5[3];
    u8 b8;
    u8 b9;
    u8 bA;
    u8 padB;
    f32 fC;
    f32 f10;
    f32 f14;
    f32 f18;
    u8 c[4];
    V3_b706_01E055E0 p[4];
} Lap_b706_01E055E0;

typedef struct {
    u8 pad0[4];
    u8 b4;
    u8 pad5[3];
    u8 b8;
    u8 b9;
    u8 bA;
    u8 bB;
    u8 bC;
    u8 bD;
    u8 bE;
    u8 bF;
    u8 pad10[4];
    f32 f14;
    u8 c[4];
    void *pool;
} Strip_b706_01E055E0;

typedef struct {
    s32 cnt;
    f32 scale;
    V3_b706_01E055E0 from;
    V3_b706_01E055E0 to;
    void *pool;
} Light_b706_01E055E0;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m[5];
    u8 pad20[0xC];
    s32 cam[5];
    Emit_b706_01E055E0 emit;
    Wv_b706_01E055E0 wv;
    Flear_b706_01E055E0 flear[20];
    Ray_b706_01E055E0 rib[20];
    Part_b706_01E055E0 gus[300];
    Fade_b706_01E055E0 wfade;
    Fade_b706_01E055E0 bfade;
    u8 pad5E74[0x1900];
    Bolt_b706_01E055E0 bolt[30];
    Blur_b706_01E055E0 blur;
    Rev_b706_01E055E0 rev;
    Lbb_b706_01E055E0 lbb[2];
    Lap_b706_01E055E0 lap[4];
    Strip_b706_01E055E0 strip[30];
    u8 pool[30][0x168];
    s8 tbl[0x100];
    u8 padB004[0xC];
} Scene_b706_01E055E0;
/* Registration's scene fields are also the draw helpers' input records. */
typedef union {
    Scene_b706_01E055E0 scene;
    struct { u8 pad[0x40]; Fx_b005_01E00080 value; } emit;
    struct { u8 pad[0x5e6c]; Fade_b457_01E03790 value; } bfade;
    struct { u8 pad[0xa4]; Obj_b051_01E003A0 value[20]; } flear;
    struct { u8 pad[0x694]; Rib_b029_01E02B80 value[20]; } rib;
    struct { u8 pad[0x7ef4]; Obj_b029_01E05AA0 value; } blur;
    struct { u8 pad[0x7f24]; Src_b379_01E020F0 value; } rev;
    struct { u8 pad[0x7f34]; Lbb_b005_01E012D0 value[2]; } lbb;
} SceneDraw_b706;
_Static_assert(__builtin_offsetof(Scene_b706_01E055E0, emit) == 0x40 &&
               sizeof(((Scene_b706_01E055E0 *)0)->emit) >= sizeof(Fx_b005_01E00080), "emit draw layout");
_Static_assert(__builtin_offsetof(Scene_b706_01E055E0, bfade) == 0x5e6c &&
               sizeof(((Scene_b706_01E055E0 *)0)->bfade) >= sizeof(Fade_b457_01E03790), "bfade draw layout");
_Static_assert(__builtin_offsetof(Scene_b706_01E055E0, flear) == 0xa4 &&
               sizeof(((Scene_b706_01E055E0 *)0)->flear[0]) == sizeof(Obj_b051_01E003A0), "flear draw layout");
_Static_assert(__builtin_offsetof(Scene_b706_01E055E0, rib) == 0x694 &&
               sizeof(((Scene_b706_01E055E0 *)0)->rib[0]) == sizeof(Rib_b029_01E02B80), "rib draw layout");
_Static_assert(__builtin_offsetof(Scene_b706_01E055E0, blur) == 0x7ef4 &&
               sizeof(((Scene_b706_01E055E0 *)0)->blur) >= sizeof(Obj_b029_01E05AA0), "blur draw layout");
_Static_assert(__builtin_offsetof(Scene_b706_01E055E0, rev) == 0x7f24 &&
               sizeof(((Scene_b706_01E055E0 *)0)->rev) >= sizeof(Src_b379_01E020F0), "rev draw layout");
_Static_assert(__builtin_offsetof(Scene_b706_01E055E0, lbb) == 0x7f34 &&
               sizeof(((Scene_b706_01E055E0 *)0)->lbb[0]) == sizeof(Lbb_b005_01E012D0), "lbb draw layout");

static s32 func_01E055E0_b706(Scene_b706_01E055E0 *g, s32 code) {
    SceneDraw_b706 *view = (void *)g;
    extern u8 *func_00207500(void);
    extern void * func_00198948(void *dst, s32 c, u32 n);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    extern s32 func_001F6160(s32 id, void *out);
    extern s32 func_00202BF0(s32, s32);
    extern s32 func_001F5560(s32, s32, s32);
    extern void func_00102330(s8 *out, s32 count);
    extern s32 func_001F5F90(s32, void *);

    extern s32 func_00101C30(void *, s32, s32);
    extern s32 func_001F5620(s32, s32, void *);
    extern s32 func_0019A5C8(void);
    extern void func_00102A50(void *);


    extern s32 func_01E00C00_b706();
    extern s32 func_01E01690_b706();
    extern s32 func_01E03790_b706();
    extern s32 func_01E050E0_b706();
    s32 ot __attribute__((aligned(8)));
    s32 i;
    s32 j;
    s32 k;
    s32 len;
    s32 n;
    f32 f;
    f32 u;
    Vec4f v;
    Vec4f w[4];
    Light_b706_01E055E0 lt;

    ot = 0;
    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0xB010);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, g->cam);
        for (i = 0; i < 6; i++) {
        }
        g->m[0] = func_001F5560(g->unitA, 1, 1);
        g->m[1] = func_001F5560(g->unitA, 0x3A, 0);
        g->m[2] = func_001F5560(g->unitA, 0x39, 0);
        g->m[3] = func_001F5560(g->unitA, 0x3B, 0);
        g->m[4] = func_001F5560(g->unitA, 0x3C, 0);
        g->wv.a = 2;
        g->wv.b = 0x1BA;
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    switch (g->t) {
    case 2:
        g->blur.start = 2;
        g->blur.end = 0x30;
        g->blur.fade = 6;
        g->blur.tex = 1;
        g->blur.level = 0.0f;
        g->blur.b = 0x80;
        g->blur.g = 0x80;
        g->blur.r = 0x80;
        g->blur.x[0] = g->blur.x[2] = -1;
        g->blur.x[1] = g->blur.x[3] = 1;
        g->blur.y[0] = g->blur.y[1] = -1;
        g->blur.y[2] = g->blur.y[3] = 1;
        break;
    case 0x3E:
        func_00101AD0(&g->bfade, 4, 0, 0xFF);
        g->bfade.on = 2;
        break;
    case 0x4E:
    case 0x68:
        func_00101AD0(&g->bfade, 8, 0, 0xFF);
        g->bfade.on = 2;
        break;
    case 0x32:
    case 0x42:
    case 0x56:
        k = func_00101C30(g->strip, 0x20, 0x1E);
        if (k < 0) {
            break;
        }
        func_001F5620(g->unitA, g->m[1], &w[0]);
        func_001F5620(g->unitA, g->m[2], &w[1]);
        switch (g->t) {
        case 0x32:
            w[2] = w[3] = w[1];
            f = -40.0f;
            len = 0xC;
            break;
        case 0x42:
            len = 0xC;
            w[2] = w[3] = w[0];
            f = 40.0f;
            break;
        case 0x56:
            len = 0x12;
            f = 0.0f;
            w[2].x = w[3].x = w[1].x + 0.5f * (w[0].x - w[1].x);
            w[2].y = w[3].y = w[1].y + 0.5f * (w[0].y - w[1].y);
            w[2].z = w[3].z = w[1].z + 0.5f * (w[0].z - w[1].z);
            break;
        }
        if (g->cam[1] == 0x8000) {
            w[2].x += f;
        } else {
            w[2].x -= f;
        }
        w[2].y += 40.0f;
        func_00101AD0(&g->wfade, len, 0, 0xFF);
        g->wfade.on = 1;
        lt.cnt = 0x14;
        lt.scale = 1.0f;
        lt.pool = g->pool[k];
        lt.from.x = w[2].x;
        lt.from.y = w[2].y;
        lt.from.z = w[2].z;
        lt.to.x = w[3].x;
        lt.to.y = w[3].y;
        lt.to.z = w[3].z;
        func_00102A50(&lt);
        func_00101AD0(&g->strip[k], 0x14, 0, 0xFF);
        g->strip[k].b4 = 0x86;
        g->strip[k].b8 = lt.cnt;
        g->strip[k].f14 = 0.2f;
        g->strip[k].bF = 0;
        g->strip[k].b9 = 5;
        g->strip[k].bA = 0;
        g->strip[k].bB = 2;
        g->strip[k].bC = 7;
        g->strip[k].bD = 3;
        g->strip[k].bE = 3;
        g->strip[k].c[0] = 0x60;
        g->strip[k].c[1] = 0x60;
        g->strip[k].c[2] = 0x60;
        g->strip[k].c[3] = 0x20;
        g->strip[k].pool = g->pool[k];
        k = func_00101C30(g->flear, 0x4C, 0x14);
        if (k >= 0) {
            func_00101AD0(&g->flear[k], 0xC, 8, 0xFF);
            g->flear[k].b5 = 0;
            g->flear[k].flags = 0x80;
            g->flear[k].segs = 9;
            g->flear[k].alpha = 0xF0;
            g->flear[k].ib = 0xF0;
            g->flear[k].ig = 0xF0;
            g->flear[k].ir = 0xF0;
            g->flear[k].r = 0;
            g->flear[k].g = 0;
            g->flear[k].b = 0x80;
            g->flear[k].grow = 0.0f;
            g->flear[k].radius = 50.0f;
            g->flear[k].grow = 40.0f;
            g->flear[k].width = 10.0f;
            g->flear[k].pos = w[3];
        }
        for (i = 0; i < 0x32; i++) {
            k = func_00101C30(g->gus, 0x44, 0x12C);
            if (k >= 0) {
                func_00101AD0(&g->gus[k], 0x18, func_0019A5C8() >> 4 & 7, 0xFF);
                g->gus[k].b4 = 0x40;
                g->gus[k].b8 = 4;
                g->gus[k].bB = 2;
                g->gus[k].bA = 0;
                g->gus[k].b9 = (func_0019A5C8() >> 4 & 3) + 2;
                g->gus[k].c[3] = 0x80;
                g->gus[k].c[0] = 0x80;
                g->gus[k].c[1] = 0x80;
                g->gus[k].c[2] = 0x80;
                g->gus[k].f10 = 30.0f;
                g->gus[k].f14 = -0.4f;
                g->gus[k].f18 = -0.06f;
                g->gus[k].f1C = 0.0f;
                g->gus[k].x = w[3].x;
                g->gus[k].y = w[3].y;
                g->gus[k].z = w[3].z;
                g->gus[k].f2C = (f32)((func_0019A5C8() >> 4) % 150 - 75) / 100.0f;
                g->gus[k].f30 = 0.7f + (f32)((func_0019A5C8() >> 4) % 100 - 50) / 100.0f;
                g->gus[k].f34 = (f32)((func_0019A5C8() >> 4) % 150 - 75) / 100.0f;
            }
        }
        func_00101AD0(&g->emit, 0xE, 0, 0xFF);
        g->emit.b5 = 1;
        g->emit.b6 = g->m[1];
        g->emit.on = 2;
        g->emit.f14 = 1.9f;
        g->emit.f18 = 1.9f;
        g->emit.f1C = 1.9f;
        g->emit.f30 = 0.0f;
        g->emit.f34 = 40.0f;
        g->emit.f50 = 8.0f;
        break;
    case 0x70:
        func_00101AD0(&g->wfade, 0x12, 0, 0xFF);
        g->wfade.on = 1;
        func_00101AD0(&g->emit, 0xF8, 0, 0xFF);
        g->emit.b5 = 1;
        g->emit.b6 = g->m[1];
        g->emit.on = 8;
        g->emit.f14 = 1.9f;
        g->emit.f18 = 1.9f;
        g->emit.f1C = 1.9f;
        g->emit.f30 = 0.0f;
        g->emit.f34 = 40.0f;
        g->emit.f50 = 6.0f;
        break;
    case 0x8C:
        for (i = 0; i < 1; i++) {
            func_00101AD0(&g->lap[i], 0xFF, 0, 0xFF);
            g->lap[i].b4 = 0x80;
            g->lap[i].b8 = 1;
            g->lap[i].b9 = 8;
            g->lap[i].bA = 2;
            g->lap[i].fC = 1.0f;
            g->lap[i].f10 = 2.0f;
            g->lap[i].f14 = 0.0f;
            g->lap[i].f18 = -0.04f;
            g->lap[i].c[3] = 0x80;
            g->lap[i].c[0] = 0x80;
            g->lap[i].c[1] = 0x80;
            g->lap[i].c[2] = 0x80;
        }
        break;
    case 0xF0:
        func_00101AD0(&g->rib[0], 0x37, 0, 0xFF);
        g->rib[0].flags = 5;
        g->rib[0].bD = 0;
        g->rib[0].bA = 0;
        g->rib[0].bC = 3;
        g->rib[0].f14 = 0.8f;
        g->rib[0].f1C = 35.0f;
        g->rib[0].c20[3] = 0;
        g->rib[0].c24[3] = 0x40;
        g->rib[0].b8 = 0x78;
        g->rib[0].w58 = 0x40;
        g->rib[0].w5C = 0x80;
        g->rib[0].w60 = 0x100;
        g->rib[0].b5 = 0;
        g->rib[0].bB = 2;
        g->rib[0].b9 = func_0019A5C8() >> 4;
        g->rib[0].tbl = g->tbl;
        g->rib[0].c24[0] = 0x80;
        g->rib[0].c24[1] = 0x80;
        g->rib[0].c24[2] = 0x80;
        g->rib[0].c20[0] = 0x80;
        g->rib[0].c20[1] = 0x80;
        g->rib[0].c20[2] = 0x80;
        func_00101AD0(&g->flear[0], 0x37, 0, 0xFF);
        g->flear[0].b5 = 0;
        g->flear[0].flags = 0x81;
        g->flear[0].segs = 9;
        g->flear[0].alpha = 0xF0;
        g->flear[0].ib = 0xF0;
        g->flear[0].ig = 0xF0;
        g->flear[0].ir = 0xF0;
        g->flear[0].r = 0x80;
        g->flear[0].g = 0x10;
        g->flear[0].b = 0x40;
        g->flear[0].grow = 0.0f;
        g->flear[0].radius = 0.0f;
        g->flear[0].grow = 10.0f;
        break;
    case 0x118:
        g->flear[0].grow = 300.0f;
        break;
    case 0x120:
        for (i = 0; i < 10; i++) {
            func_00101AD0(&g->gus[i], 0x50, 0, 0xFF);
            g->gus[i].b4 = 0x81;
            g->gus[i].b8 = 3;
            g->gus[i].bB = 2;
            g->gus[i].b9 = func_0019A5C8() >> 4 & 7;
            g->gus[i].bA = 5;
            g->gus[i].c[0] = 0x80;
            g->gus[i].c[1] = 0x80;
            g->gus[i].c[2] = 0x80;
            g->gus[i].c[3] = 0x40;
            g->gus[i].f10 = 220.0f - 10.0f * i;
            g->gus[i].f14 = 0.0f;
            g->gus[i].f18 = g->gus[i].f1C = 0.0f;
            g->gus[i].f2C = g->gus[i].f30 = g->gus[i].f34 = g->gus[i].f38 = g->gus[i].f3C = g->gus[i].f40 = 0.0f;
        }
        break;
    case 0x168:
        func_00101AD0(&g->wfade, 4, 0, 0xFF);
        g->wfade.on = 1;
        g->rev.lo = 0x168;
        g->rev.hi = 0x17E;
        g->rev.depth = 1.0f;
        g->rev.r = 0x80;
        g->rev.g = 0x60;
        g->rev.b = 0x60;
        g->rev.a = 0x80;
        g->blur.start = 0x168;
        g->blur.end = 0x190;
        g->blur.fade = 6;
        g->blur.tex = 2;
        g->blur.level = 0.0f;
        g->blur.x[0] = g->blur.x[2] = -8;
        g->blur.x[1] = g->blur.x[3] = 8;
        g->blur.y[0] = g->blur.y[1] = -8;
        g->blur.y[2] = g->blur.y[3] = 8;
        g->blur.b = g->blur.g = g->blur.r = 0x50;
        for (j = 0; j < 2; j++) {
            k = func_00101C30(g->rib, 0x68, 0x14);
            func_00101AD0(&g->rib[k], 0x18, 0, 0xFF);
            g->rib[k].flags = 5;
            g->rib[k].bA = 0;
            g->rib[k].bC = 3;
            g->rib[k].f14 = 5.0f;
            g->rib[k].f1C = 30.0f;
            g->rib[k].c20[3] = 0;
            g->rib[k].c24[3] = 0x20;
            g->rib[k].b8 = 0xA0;
            g->rib[k].w58 = 0x40;
            g->rib[k].w5C = 0x80;
            g->rib[k].w60 = 0x100;
            g->rib[k].b5 = 0;
            g->rib[k].bB = 2;
            g->rib[k].b9 = func_0019A5C8() >> 4;
            g->rib[k].tbl = g->tbl;
            g->rib[k].c24[0] = 0x80;
            g->rib[k].c24[1] = 0x80;
            g->rib[k].c24[2] = 0x80;
            g->rib[k].c20[0] = 0x80;
            g->rib[k].c20[1] = 0x80;
            g->rib[k].c20[2] = 0x80;
            g->rib[k].pos = v;
        }
        k = func_00101C30(g->flear, 0x4C, 0x14);
        func_00101AD0(&g->flear[k], 0x20, 0, 0xFF);
        g->flear[k].b5 = 0;
        g->flear[k].flags = 0x80;
        g->flear[k].segs = 9;
        g->flear[k].alpha = 0xC0;
        g->flear[k].ib = 0xC0;
        g->flear[k].ig = 0xC0;
        g->flear[k].ir = 0xC0;
        g->flear[k].r = 0x80;
        g->flear[k].g = 0x10;
        g->flear[k].b = 0x40;
        g->flear[k].grow = 0.0f;
        g->flear[k].radius = 0.0f;
        g->flear[k].grow = 100.0f;
        g->flear[k].width = 20.0f;
        g->flear[k].pos = v;
        func_00101AD0(&g->lbb[0], 0x18, 0, 0xFF);
        g->lbb[0].bA = 0xD;
        g->lbb[0].b7 = 9;
        g->lbb[0].b8 = 1;
        g->lbb[0].b9 = 2;
        g->lbb[0].fC = 5.0f;
        g->lbb[0].f10 = -0.04f;
        g->lbb[0].f14 = 0.0f;
        g->lbb[0].f18 = 8.0f;
        g->lbb[0].pos = v;
        g->lbb[0].c[0] = 0x80;
        g->lbb[0].c[1] = 0x80;
        g->lbb[0].c[2] = 0x80;
        g->lbb[0].c[3] = 0x80;
        g->lbb[0].pos = v;
        if (g->cam[1] == 0x8000) {
            g->lbb[0].w30 = -0x4000;
            g->lbb[0].pos.z -= g->lbb[0].f14;
        } else {
            g->lbb[0].w30 = 0x4000;
            g->lbb[0].pos.z += g->lbb[0].f14;
        }
        for (i = 0; i < 0x12C; i++) {
            k = func_00101C30(g->gus, 0x44, 0x12C);
            if (k >= 0) {
                func_00101AD0(&g->gus[k], 0x24, func_0019A5C8() >> 4 & 0xF, 0xFF);
                g->gus[k].b4 = 0x40;
                g->gus[k].b8 = 0;
                g->gus[k].bB = 2;
                g->gus[k].bA = 0;
                g->gus[k].b9 = (func_0019A5C8() >> 4 & 3) + 2;
                g->gus[k].c[3] = 0x80;
                g->gus[k].c[0] = 0x80;
                g->gus[k].c[1] = 0x80;
                g->gus[k].c[2] = 0x80;
                g->gus[k].f10 = 100.0f;
                g->gus[k].f14 = -1.0f;
                g->gus[k].f18 = -0.06f;
                g->gus[k].f1C = 0.0f;
                g->gus[k].x = v.x;
                g->gus[k].y = v.y;
                g->gus[k].z = v.z;
                g->gus[k].f2C = (f32)((func_0019A5C8() >> 4) % 320 - 160) / 100.0f;
                g->gus[k].f30 = 1.0f + (f32)((func_0019A5C8() >> 4) % 280 - 140) / 100.0f;
                g->gus[k].f34 = (f32)((func_0019A5C8() >> 4) % 320 - 160) / 100.0f;
            }
        }
        break;
    case 0x1C0:
        return 8;
    }
    if (g->t >= 0xF0 && g->t < 0x12D) {
        f = (f32)(g->t - 0xF0) / 60.0f;
        func_001F5620(g->unitA, g->m[1], &w[1]);
        func_001F5620(g->unitA, g->m[2], &w[2]);
        g->rib[0].pos.x = w[2].x + f * (w[1].x - w[2].x);
        g->rib[0].pos.y = w[2].y + f * (w[1].y - w[2].y);
        g->rib[0].pos.z = w[2].z + f * (w[1].z - w[2].z);
        g->flear[0].pos = g->rib[0].pos;
    }
    for (i = 0; i < 4; i++) {
        if (g->lap[i].life > 0) {
            func_001F5620(g->unitA, g->m[3], &w[0]);
            func_001F5620(g->unitA, g->m[2], &w[1]);
            func_001F5620(g->unitA, g->m[1], &w[2]);
            func_001F5620(g->unitA, g->m[4], &w[3]);
            g->lap[i].p[0].x = w[0].x;
            g->lap[i].p[0].y = w[0].y;
            g->lap[i].p[0].z = w[0].z;
            g->lap[i].p[1].x = w[0].x + 2.4f * (w[2].x - w[0].x);
            g->lap[i].p[1].y = w[0].y + 2.4f * (w[2].y - w[0].y);
            g->lap[i].p[1].z = w[0].z + 2.4f * (w[2].z - w[0].z);
            g->lap[i].p[2].x = w[0].x + 0.85f * (w[1].x - w[0].x);
            g->lap[i].p[2].y = w[0].y + 0.85f * (w[1].y - w[0].y);
            g->lap[i].p[2].z = w[0].z + 0.85f * (w[1].z - w[0].z);
            g->lap[i].p[3].x = w[3].x;
            g->lap[i].p[3].y = w[3].y;
            g->lap[i].p[3].z = w[3].z;
            g->lap[i].p[1].x = w[3].x + 0.8f * (g->lap[i].p[1].x - w[3].x);
            g->lap[i].p[1].y = w[3].y + 0.8f * (g->lap[i].p[1].y - w[3].y);
            g->lap[i].p[1].z = w[3].z + 0.8f * (g->lap[i].p[1].z - w[3].z);
        }
    }
    if (g->lbb[0].life > 0) {
        g->lbb[0].pos = v;
        if (g->cam[1] == 0x8000) {
            g->lbb[0].pos.z -= g->lbb[0].f14;
        } else {
            g->lbb[0].pos.z += g->lbb[0].f14;
        }
    }
    if (g->t >= 0x70 && g->t < 0x8C && (g->t & 1)) {
        f = 0.5f + (f32)((func_0019A5C8() >> 4) % 100 - 50) / 100.0f;
        k = func_00101C30(g->strip, 0x20, 0x1E);
        if (k >= 0) {
            func_001F5620(g->unitA, g->m[1], &w[0]);
            func_001F5620(g->unitA, g->m[2], &w[1]);
            w[2].x = w[3].x = w[1].x + f * (w[0].x - w[1].x);
            w[2].y = w[3].y = w[1].y + f * (w[0].y - w[1].y);
            w[2].z = w[3].z = w[1].z + f * (w[0].z - w[1].z);
            w[2].x = (f32)((func_0019A5C8() >> 4) % 60 * 200 - 6000) / 100.0f;
            w[2].y += 40.0f;
            lt.cnt = 0x14;
            lt.scale = 1.0f;
            lt.pool = g->pool[k];
            lt.from.x = w[2].x;
            lt.from.y = w[2].y;
            lt.from.z = w[2].z;
            lt.to.x = w[3].x;
            lt.to.y = w[3].y;
            lt.to.z = w[3].z;
            func_00102A50(&lt);
            func_00101AD0(&g->strip[k], 0x14, 0, 0xFF);
            g->strip[k].b4 = 0x86;
            g->strip[k].b8 = lt.cnt;
            g->strip[k].f14 = 0.2f;
            g->strip[k].bF = 0;
            g->strip[k].b9 = 5;
            g->strip[k].bA = 0;
            g->strip[k].bB = 2;
            g->strip[k].bC = 7;
            g->strip[k].bD = 3;
            g->strip[k].bE = 3;
            g->strip[k].c[0] = 0x60;
            g->strip[k].c[1] = 0x60;
            g->strip[k].c[2] = 0x60;
            g->strip[k].c[3] = 0x20;
            g->strip[k].pool = g->pool[k];
            k = func_00101C30(g->flear, 0x4C, 0x50);
            if (k >= 0) {
                func_00101AD0(&g->flear[k], 0xC, 8, 0xFF);
                g->flear[k].b5 = 0;
                g->flear[k].flags = 0x83;
                g->flear[k].segs = 9;
                g->flear[k].alpha = 0xF0;
                g->flear[k].ib = 0xF0;
                g->flear[k].ig = 0xF0;
                g->flear[k].ir = 0xF0;
                g->flear[k].r = 0;
                g->flear[k].g = 0;
                g->flear[k].b = 0x80;
                g->flear[k].grow = 0.0f;
                g->flear[k].radius = 50.0f;
                g->flear[k].grow = 30.0f;
                g->flear[k].pos = w[3];
            }
        }
    }
    if (g->t >= 0x8C && g->t < 0x168) {
        func_001F5620(g->unitA, g->m[1], &w[0]);
        func_001F5620(g->unitA, g->m[2], &w[1]);
        for (i = 0; i < 10; i++) {
            for (j = 0; j < 3; j++) {
                w[2].x = w[1].x + 0.1f * i * (w[0].x - w[1].x);
                w[2].y = w[1].y + 0.1f * i * (w[0].y - w[1].y);
                w[2].z = w[1].z + 0.1f * i * (w[0].z - w[1].z);
                if (g->bolt[j * 10 + i].life == 0) {
                    func_00101AD0(&g->bolt[j * 10 + i], 2, i & 1, 0xFF);
                    g->bolt[j * 10 + i].b5 = 0;
                    g->bolt[j * 10 + i].b4 = 0xC4;
                    if (g->t <= 0x120) {
                        n = (func_0019A5C8() >> 4 & 3) + 1;
                        g->bolt[j * 10 + i].bB = 5;
                        g->bolt[j * 10 + i].f10 = 1.0f;
                        g->bolt[j * 10 + i].f14 = 0.3f;
                        g->bolt[j * 10 + i].b8 = 6;
                    } else {
                        n = (func_0019A5C8() >> 4 & 7) + 6;
                        g->bolt[j * 10 + i].bB = 2;
                        g->bolt[j * 10 + i].f10 = 1.0f;
                        g->bolt[j * 10 + i].f14 = 0.4f;
                        g->bolt[j * 10 + i].b8 = 8;
                    }
                    g->bolt[j * 10 + i].q.x = w[2].x + (f32)((func_0019A5C8() >> 4) % n * 200 - (n * 200 >> 1)) / 100.0f;
                    g->bolt[j * 10 + i].q.y = w[2].y + (f32)((func_0019A5C8() >> 4) % n * 200 - (n * 200 >> 1)) / 100.0f;
                    g->bolt[j * 10 + i].q.z = w[2].z + (f32)((func_0019A5C8() >> 4) % n * 200 - (n * 200 >> 1)) / 100.0f;
                    g->bolt[j * 10 + i].bD = 3;
                    g->bolt[j * 10 + i].bC = 0;
                    g->bolt[j * 10 + i].c[0] = 0x80;
                    g->bolt[j * 10 + i].c[1] = 0x80;
                    g->bolt[j * 10 + i].c[2] = 0x80;
                    g->bolt[j * 10 + i].c[3] = 0x30;
                }
                g->bolt[j * 10 + i].p.x = w[2].x;
                g->bolt[j * 10 + i].p.y = w[2].y;
                g->bolt[j * 10 + i].p.z = w[2].z;
            }
        }
    }
    if (g->t >= 0x118 && g->t < 0x168) {
        func_001F5620(g->unitA, g->m[1], &w[0]);
        func_001F5620(g->unitA, g->m[2], &w[1]);
        for (i = 0; i < 10; i++) {
            u = 0.1f * i;
            g->gus[i].x = w[1].x + u * (w[0].x - w[1].x);
            g->gus[i].y = w[1].y + u * (w[0].y - w[1].y);
            g->gus[i].z = w[1].z + u * (w[0].z - w[1].z);
        }
    }
    func_01E00080_b706(&view->emit.value);
    dotr_blackout_frame16(&g->wv, g->t);
    func_01E003A0_b706(&g->wfade, ot);
    func_01E00880_b706(&view->bfade.value, ot);
    func_01E02260_b706(view->flear.value, ot, 0x14);
    func_01E02CB0_b706(view->rib.value, ot, 0x14);
    func_01E03790_b706(g->gus, ot, 0x12C);
    func_01E00C00_b706(g->bolt, ot, 0x1E);
    func_01E01690_b706(g->strip, ot, 0x1E);
    func_01E040A0_b706(&view->blur.value, ot, g->t);
    func_01E04520_b706(&view->rev.value, ot, g->t);
    func_01E046A0_b706(view->lbb.value, ot, 2);
    func_01E050E0_b706(g->lap, ot, 4);
    if (g->t >= 0x168 && g->t < 0x18D) {
        return 6;
    }
    switch (g->t) {
    case 0x15E:
        return 1;
    case 0x165:
        return 2;
    }
    return 0;
}
