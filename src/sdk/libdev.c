#include "common.h"

#ifndef DOTR_DREAMCAST /* EE device owner; never run against SH-4 addresses. */
extern s32 D_0028D120;
extern s32 D_0028D8C8;

typedef struct KPatch_00184650 {
    s32 addr;
    s32 val;
} KPatch_00184650;

/* Installs the OSD-settings kernel patch when the console needs it. */
void func_00184650(void) {
    KPatch_00184650 *t;
    u32 i;

    if (func_001845E8() != 0) {
        t = (KPatch_00184650 *)&D_0028D8C8;
        func_00184580(t[0].addr, t[0].val);
        func_00184590(0x80074000, &D_0028D120, 0x7A8);
        FlushCache(0);
        FlushCache(2);
        func_00184580(t[1].addr, t[1].val);
        for (i = 2; i < 3; i++) {
            func_00184580(t[i].addr, func_001845D8(t[i].addr));
        }
    }
}

/* Sets up the TLB before leaving the program. */
void func_00184700(void) {
    func_00183E10();
}

/* Runs a loaded program (ExecPS2) after setting up the TLB. */
s32 func_00184708(s32 arg0, s32 arg1, s32 arg2, s32 arg3) {
    func_00184700();
    return ExecPS2(arg0, arg1, arg2, arg3);
}

/* Loads and runs a program (LoadExecPS2) after setting up the TLB. */
void func_00184768(s32 arg0, s32 arg1, s32 arg2) {
    func_00184700();
    LoadExecPS2(arg0, arg1, arg2);
}

/* Ends the program (Exit with `arg0`) after setting up the TLB. */
void func_001847B0(s32 arg0) {
    func_00184700();
    Exit(arg0);
}

/* Returns to the console's browser (ExecOSD) after setting up the TLB. */
void func_001847D8(s32 arg0, s32 arg1) {
    func_00184700();
    ExecOSD(arg0, arg1);
}

/* Resets the GS (sceGsResetGraph): `arg0` 0 = full reset with video mode `arg1` (interlace), `arg2` (mode), `arg3`
   (field). */
void func_00184810(s16 arg0, s16 arg1, s16 arg2, s16 arg3) {
    s16 *p;

    switch (arg0) {
    case 0:
        p = (s16 *)sceGsGetGParam();
        *(volatile u64 *)GS_CSR_ADDR = 0x200;
        p[0] = arg1;
        p[1] = arg2;
        p[3] = (*(volatile u64 *)GS_CSR_ADDR >> 16) & 0xFF;
        GsPutIMR(0xFF00);
        p[2] = arg3 != 0;
        if (((s32 *)p)[2] != 0) {
            func_0017C3C0(2);
            RemoveIntcHandler(2, ((s32 *)p)[3]);
            ((s32 *)p)[2] = 0;
            ((s32 *)p)[3] = 0;
        }
        SetGsCrt(arg1 & 1, arg2 & 0xFF, arg3 & 1);
        break;
    case 1:
        *(volatile u64 *)GS_CSR_ADDR = 0x100;
        break;
    case 5:
        p = (s16 *)sceGsGetGParam();
        p[2] = arg3 != 0;
        p[0] = arg1;
        p[1] = arg2;
        p[3] = (*(volatile u64 *)GS_CSR_ADDR >> 16) & 0xFF;
        SetGsCrt(arg1 & 1, arg2 & 0xFF, arg3 & 1);
        break;
    }
}

#endif

/* The GS settings record (interlace, mode, field). */
s32 *sceGsGetGParam(void) {
#ifdef DOTR_DREAMCAST
    static s32 logical_params[6];
    return logical_params;
#else
    return &D_0028D8F0;
#endif
}

#ifndef DOTR_DREAMCAST /* EE device owner; never run against SH-4 addresses. */
/* sceGsResetPath (libgraph): reset VIF1, VU1 and GIF; the VIF1 packet is D_0028D900 (see kfiv-decomp (MIT) graph002, THIRD_PARTY_NOTICES.md) */

extern dk_int128 D_0028D900[2];

/* Resets the GIF paths and the VIF1 unit. */
void sceGsResetPath(void) {
    register u32 s __asm__("$4");

    *(volatile u32 *)VIF1_FBRST_ADDR = 1;
    *(volatile u32 *)VIF1_ERR_ADDR = 2;
    s = 0;
    __asm__ __volatile__("sync");
    __asm__ __volatile__("cfc2.ni %0, $vi28" : "=r"(s) : "0"(s));
    s |= 0x200;
    __asm__ __volatile__("ctc2.ni %0, $vi28" : : "r"(s));
    __asm__ __volatile__("sync.p");
    *(volatile dk_int128 *)VIF1_FIFO_ADDR = D_0028D900[0];
    *(volatile dk_int128 *)VIF1_FIFO_ADDR = D_0028D900[1];
    *(volatile u32 *)GIF_CTRL_ADDR = 1;
}

#endif

typedef struct {
    s16 inter;
    s16 omode;
    s16 ffmd;
    s16 version;
} GsGParam_00184A18;

typedef struct {
    s64 pmode;
    s64 smode2;
    s64 dispfb;
    s64 display;
    s64 bgcolor;
} GsDispEnv_00184A18;

extern char D_002BC2A0[];

/* sceGsSetDefDispEnv: adapted from the ICO decompilation via kfiv-decomp (MIT), see THIRD_PARTY_NOTICES.md */

void sceGsSetDefDispEnv(void *arg0, s16 psm, s16 w, s16 h, s16 dx, s16 dy) {
    GsDispEnv_00184A18 *disp = arg0;
    GsGParam_00184A18 *gp = (GsGParam_00184A18 *)sceGsGetGParam();

    disp->pmode = 0x66;
    if (gp->inter != 0) {
        if (gp->ffmd != 0) {
            disp->smode2 = 3;
        } else {
            disp->smode2 = 1;
        }
    } else {
        disp->smode2 = 2;
    }
    disp->dispfb = ((s64)(psm & 0xF) << 15) | ((s64)(((w + 0x3F) >> 6) & 0x3F) << 9);

    if (gp->omode == 2) {
        if (gp->inter == 1) {
            s64 ddy = (s64)(({
                                s32 e = dy + 0x32;
                                __asm__("" : "+r"(e));
                                e;
                            }) &
                            0xFFF)
                      << 12;
            s32 q = (w + 0x9FF) / w;
            s64 magh = (s64)(q - 1) << 23;
            s64 ddx = ((s64)(dx * q) + 0x27C) & 0xFFF;
            s64 dw = (s64)(q * w - 1) << 32;
            s64 display;

            if (gp->ffmd) {
                display = magh | dw | (ddx | (s64)(h * 2 - 1) << 44) | ddy;
            } else {
                display = magh | dw | (ddx | (s64)(h - 1) << 44) | ddy;
            }
            disp->display = display;
        } else {
            s32 q = (w + 0x9FF) / w;
            s64 dh = (s64)(h - 1) << 44;

            disp->display = (s64)(q - 1) << 23 | (s64)(q * w - 1) << 32 |
                            ((((s64)(dx * q) + 0x27C) & 0xFFF) | dh) |
                            (s64)((dy + 0x19) & 0xFFF) << 12;
        }
    } else if (gp->omode == 3) {
        if (gp->inter == 1) {
            s64 ddy = (s64)(({
                                s32 e = dy + 0x48;
                                __asm__("" : "+r"(e));
                                e;
                            }) &
                            0xFFF)
                      << 12;
            s32 q = (w + 0x9FF) / w;
            s64 magh = (s64)(q - 1) << 23;
            s64 ddx = ((s64)(dx * q) + 0x290) & 0xFFF;
            s64 dw = (s64)(q * w - 1) << 32;
            s64 display;

            if (gp->ffmd) {
                display = magh | dw | (ddx | (s64)(h * 2 - 1) << 44) | ddy;
            } else {
                display = magh | dw | (ddx | (s64)(h - 1) << 44) | ddy;
            }
            disp->display = display;
        } else {
            s32 q = (w + 0x9FF) / w;
            s64 dh = (s64)(h - 1) << 44;

            disp->display = (s64)(q - 1) << 23 | (s64)(q * w - 1) << 32 |
                            ((((s64)(dx * q) + 0x290) & 0xFFF) | dh) |
                            (s64)((dy + 0x24) & 0xFFF) << 12;
        }
    } else {
        func_00199B50(D_002BC2A0, gp->omode);
    }
    disp->bgcolor = 0;
}

#ifndef DOTR_DREAMCAST /* EE device owner; never run against SH-4 addresses. */
/* Sends display environment `dispIn` to the GS. */
s32 sceGsPutDispEnv(void *dispIn) {
    u64 *disp;

    disp = dispIn;
    if (((s16 *)sceGsGetGParam())[3] == 1) {
        *(volatile u64 *)GS_PMODE_ADDR = disp[0];
        *(volatile u64 *)GS_DISPFB1_ADDR = disp[2];
        *(volatile u64 *)GS_DISPLAY1_ADDR = disp[3];
        *(volatile u64 *)GS_EXTDATA_ADDR = disp[4];
    } else {
        *(volatile u64 *)GS_PMODE_ADDR = disp[0];
        *(volatile u64 *)GS_SMODE2_ADDR = disp[1];
        *(volatile u64 *)GS_DISPFB2_ADDR = disp[2];
        *(volatile u64 *)GS_DISPLAY2_ADDR = disp[3];
        *(volatile u64 *)GS_BGCOLOR_ADDR = disp[4];
    }
}

#endif

typedef struct GsGParam_00184D48 {
    s16 inter;
    s16 omode;
    s16 ffmode;
    s16 version;
    s32 sema;
    s32 unkC;
    u64 unk10;
} GsGParam_00184D48;

/* The GS address of the Z buffer for a `w` x `h` screen of format `psm`. */
s32 sceGszbufaddr(s16 psm, s16 w, s16 h) {
    GsGParam_00184D48 *p;
    s32 bw;
    s32 bh;

    p = (GsGParam_00184D48 *)sceGsGetGParam();
    bw = (w + 63) / 64;
    if (psm & 2) {
        bh = (h + 63) / 64;
    } else {
        bh = (h + 31) / 32;
    }
    if (p->inter == 1 && p->ffmode == 0) {
        return (s16)(bw * bh);
    }
    return (s16)(bw * bh * 2);
}

typedef struct {
    u64 AC : 1;
    u64 pad : 63;
} sceGsPrmodecontE10;

typedef struct {
    u64 CLAMP : 1;
    u64 pad : 63;
} sceGsColclampE10;

typedef struct {
    u64 DTHE : 1;
    u64 pad : 63;
} sceGsDtheE10;

typedef struct {
    u64 frame1;
    u64 frame1addr;
    u64 zbuf1;
    u64 zbuf1addr;
    u64 xyoffset1;
    u64 xyoffset1addr;
    u64 scissor1;
    u64 scissor1addr;
    sceGsPrmodecontE10 prmodecont;
    u64 prmodecontaddr;
    sceGsColclampE10 colclamp;
    u64 colclampaddr;
    sceGsDtheE10 dthe;
    u64 dtheaddr;
    u64 test1;
    u64 test1addr;
} sceGsDrawEnv1E10;

/* Fills draw environment `draw` for a `w` x `h` screen (format `psm`, Z test `ztest`, Z format `zpsm`). */
s32 sceGsSetDefDrawEnv(void *draw, s16 psm, s16 w, s16 h, s16 ztest, s16 zpsm) {
    sceGsDrawEnv1E10 *dp = draw;

    dp->frame1addr = 0x4C;
    dp->frame1 = ((u64)(((w + 63) >> 6) & 0x3F) << 16) | ((u64)(psm & 0xF) << 24);
    dp->zbuf1addr = 0x4E;
    if (ztest == 0) {
        dp->zbuf1 = (u64)(s16)sceGszbufaddr(psm, w, h) | ((u64)(zpsm & 0xF) << 24) | ((u64)1 << 32);
    } else {
        dp->zbuf1 = (u64)(s16)sceGszbufaddr(psm, w, h) | ((u64)(zpsm & 0xF) << 24);
    }
    dp->xyoffset1addr = 0x18;
    dp->xyoffset1 = (((u64)2048 - (s16)(w >> 1)) << 4) | ((((u64)2048 - (s16)(h >> 1)) << 4) << 32);
    dp->scissor1addr = 0x40;
    dp->scissor1 = ((u64)(w - 1) << 16) | ((u64)(h - 1) << 48);
    dp->prmodecontaddr = 0x1A;
    dp->prmodecont.AC = 1;
    dp->colclampaddr = 0x46;
    dp->colclamp.CLAMP = 1;
    dp->dtheaddr = 0x45;
    if (psm & 2) {
        dp->dthe.DTHE = 1;
    } else {
        dp->dthe.DTHE = 0;
    }
    dp->test1addr = 0x47;
    if (ztest) {
        dp->test1 = 0x10000 | ((u64)(ztest & 3) << 17);
    } else {
        dp->test1 = 0x30000;
    }
#ifndef DOTR_DREAMCAST
    __asm__ volatile("sync");
#endif
    return 8;
}

typedef struct {
    u64 testa;
    u64 testaaddr;
    u64 prim;
    u64 primaddr;
    u64 rgbaq;
    u64 rgbaqaddr;
    u64 xyz2a;
    u64 xyz2aaddr;
    u64 xyz2b;
    u64 xyz2baddr;
    u64 testb;
    u64 testbaddr;
} sceGsClear;

/* Fills clear packet `clear` (Z test, area, colour, depth). */
s32 sceGsSetDefClear(void *clear, s16 ztest, s16 x, s16 y, s16 w, s16 h, u8 r, u8 g, u8 b, u8 a, u32 z) {
    sceGsClear *cp = clear;

    cp->testaaddr = 0x47;
    cp->testa = 0x30000;
    cp->prim = 6;
    cp->primaddr = 0;
    cp->rgbaqaddr = 1;
    cp->rgbaq = (u64)r | ((u64)g << 8) | ((u64)b << 16) | ((u64)a << 24) | ((u64)0x3F800000 << 32);
    cp->xyz2a = (u64)(x << 4) | ((u64)(y << 4) << 16) | ((u64)z << 32);
    cp->xyz2aaddr = 5;
    cp->xyz2baddr = 5;
    cp->xyz2b = (u64)((x + w) << 4) | ((u64)((y + h) << 4) << 16) | ((u64)z << 32);
    cp->testbaddr = 0x47;
    if (ztest) {
        cp->testb = ((u64)1 << 16) | ((u64)(ztest & 3) << 17);
    } else {
        cp->testb = 0x30000;
    }
#ifndef DOTR_DREAMCAST
    __asm__ volatile("sync");
#endif
    return 6;
}

#ifndef DOTR_DREAMCAST /* EE device owner; never run against SH-4 addresses. */
/* Sends draw environment `giftag` to the GS. */
s32 sceGsPutDrawEnv(void *giftag) {
    u32 i;

    i = 0;
    while (*(volatile s32 *)D2_CHCR_ADDR & 0x100) {
        if (i++ > 0x1000000) {
            func_00199B50(&D_002BC2D8);
            return -1;
        }
    }
    *(volatile s32 *)D2_QWC_ADDR = (s32)(*(u64 *)giftag & 0x7FFF) + 1;
    if (((u32)giftag & 0x70000000) == 0x70000000) {
        *(volatile s32 *)D2_MADR_ADDR = ((u32)giftag & 0x0FFFFFFF) | 0x80000000;
    } else {
        *(volatile s32 *)D2_MADR_ADDR = (u32)giftag & 0x0FFFFFFF;
    }
    *(volatile s32 *)D2_CHCR_ADDR = 0x101;
    return 0;
}

#endif

typedef struct {
    s16 inter;
    s16 omode;
    s16 ffmd;
    s16 version;
    s64 intc;
} GParam_001851E8;

typedef struct {
    u64 FBP : 9;
    u64 FBW : 6;
    u64 PSM : 5;
    u64 pad20 : 12;
    u64 DBX : 11;
    u64 DBY : 11;
    u64 pad54 : 10;
} GsDispFb_001851E8;

typedef struct {
    u64 FBP : 9;
    u64 FBW : 6;
    u64 PSM : 6;
    u64 pad21 : 11;
    u64 FBMSK : 32;
} GsFrame_001851E8;

typedef struct {
    u64 NLOOP : 15;
    u64 EOP : 1;
    u64 pad16 : 16;
    u64 id : 14;
    u64 PRE : 1;
    u64 PRIM : 11;
    u64 FLG : 2;
    u64 NREG : 4;
    u64 REGS0 : 4;
    u64 REGS1 : 60;
} GifTag_001851E8;

typedef struct {
    s64 pmode;
    s64 smode2;
    GsDispFb_001851E8 dispfb;
    s64 display;
    s64 bgcolor;
} GsDispEnv_001851E8;

typedef struct {
    GsFrame_001851E8 frame;
    s64 frame_addr;
    char rest[0x70];
} GsDrawEnv_001851E8;

typedef struct {
    char c[0x60];
} GsClear_001851E8;

typedef struct {
    GsDispEnv_001851E8 disp0;
    GsDispEnv_001851E8 disp1;
    GifTag_001851E8 giftag0;
    GsDrawEnv_001851E8 draw0;
    GsClear_001851E8 clear0;
    GifTag_001851E8 giftag1;
    GsDrawEnv_001851E8 draw1;
    GsClear_001851E8 clear1;
} GsDBuff_001851E8;

/* Fills double-buffer record `dbIn` for a `w` x `h` screen. */
void sceGsSetDefDBuff(void *dbIn, s16 psm, s16 w, s16 h, s16 ztst, s16 zpsm, s16 flag) {
    GsDBuff_001851E8 *db = dbIn;
    GParam_001851E8 *gp = (GParam_001851E8 *)sceGsGetGParam();
    s32 zb;
    s16 fbp;

    sceGsSetDefDispEnv(&db->disp0, psm, w, h, 0, 0);
    sceGsSetDefDispEnv(&db->disp1, psm, w, h, 0, 0);
    sceGsSetDefDrawEnv(&db->draw0, psm, w, h, ztst, zpsm);
    sceGsSetDefDrawEnv(&db->draw1, psm, w, h, ztst, zpsm);
    if (flag) {
        sceGsSetDefClear(&db->clear0, ztst, 0x800 - (w >> 1), 0x800 - (h >> 1), w, h, 0, 0, 0, 0, 0);
        sceGsSetDefClear(&db->clear1, ztst, 0x800 - (w >> 1), 0x800 - (h >> 1), w, h, 0, 0, 0, 0, 0);
    }

#ifdef DOTR_DREAMCAST
    db->giftag0 = db->giftag1 = (GifTag_001851E8){0};
#else
    *(__int128 *)&db->giftag0 = 0;
    *(__int128 *)&db->giftag1 = 0;
#endif
    db->giftag0.NLOOP = flag ? 0xE : 8;
    db->giftag0.EOP = 1;
    db->giftag0.NREG = 1;
    db->giftag0.REGS0 = 0xE;
    db->giftag1.NLOOP = flag ? 0xE : 8;
    db->giftag1.EOP = 1;
    db->giftag1.NREG = 1;
    db->giftag1.REGS0 = 0xE;

    zb = sceGszbufaddr(psm, w, h);
    if ((gp->inter == 1 && gp->ffmd == 1) || gp->inter == 0) {
        fbp = zb >> 1;
        db->disp1.dispfb.FBP = fbp;
        db->draw0.frame.FBP = zb >> 1;
    }
}

#ifndef DOTR_DREAMCAST /* EE device owner; never run against SH-4 addresses. */
/* Shows buffer `field` of double-buffer record `db` and draws into the other. */
s32 sceGsSwapDBuff(u8 *db, s32 field) {
    s32 odd;
    s32 ret;

    odd = field & 1;
    sceGsPutDispEnv(db + odd * 0x28);
    if (odd != 0) {
        ret = sceGsPutDrawEnv(db + 0x140);
    } else {
        ret = sceGsPutDrawEnv(db + 0x50);
    }
    return ret;
}

/* Waits for the next vertical blank; returns the field (`mode`). */
s32 sceGsSyncV(s32 mode) {
    s32 *p;
    s64 v;

    p = sceGsGetGParam();
    if (p[2] == 0) {
        func_0017BD70();
        if (*(s16 *)p == 1) {
            return (*(volatile u64 *)GS_CSR_ADDR >> 13) & 1;
        }
        return 1;
    } else {
    }
    v = (func_0017BE00() >> 13) & 1;
    if (*(s16 *)p == 1) {
        return v;
    }
    return 1;
}

extern char D_002BC308[];
extern char D_002BC338[];
extern char D_002BC348[];
extern char D_002BC358[];
extern char D_002BC368[];
extern char D_002BC378[];
extern char D_002BC388[];
extern char D_002BC398[];
extern char D_002BC3A8[];
extern char D_002BC3B8[];
extern char D_002BC3D0[];
extern char D_002BC3E8[];
extern char D_002BC418[];
extern char D_002BC448[];
extern char D_002BC470[];

#define REG_00185578(a) (*(volatile u32 *)(a))
#define PRINTF_00185578 ((s32 (*)(const char *, ...))func_00199B50)
#define DUMP_00185578()                                                                            \
    PRINTF_00185578(D_002BC338, REG_00185578(0x10009000));                                           \
    PRINTF_00185578(D_002BC348, REG_00185578(0x10009030));                                           \
    PRINTF_00185578(D_002BC358, REG_00185578(0x10009010));                                           \
    PRINTF_00185578(D_002BC368, REG_00185578(0x10009020));                                           \
    PRINTF_00185578(D_002BC378, REG_00185578(0x1000A000));                                           \
    PRINTF_00185578(D_002BC388, REG_00185578(0x1000A030));                                           \
    PRINTF_00185578(D_002BC398, REG_00185578(0x1000A010));                                           \
    PRINTF_00185578(D_002BC3A8, REG_00185578(0x1000A020));                                           \
    PRINTF_00185578(D_002BC3B8, REG_00185578(0x10003C00));                                           \
    PRINTF_00185578(D_002BC3D0, REG_00185578(0x10003020));                                           \
    return -1

/* sceGsSyncPath: adapted from the ICO decompilation via kfiv-decomp (MIT), see THIRD_PARTY_NOTICES.md */

s32 sceGsSyncPath(s32 mode, s32 timeout) {
    u32 i = 0;
    s32 r;
    s32 v;

    if (mode == 0) {
        while (REG_00185578(0x10009000) & 0x100) {
            if (i++ > 0x1000000) {
                PRINTF_00185578(D_002BC308);
                DUMP_00185578();
            }
        }
        while (REG_00185578(0x1000A000) & 0x100) {
            if (i++ > 0x1000000) {
                PRINTF_00185578(D_002BC3E8);
                DUMP_00185578();
            }
        }
        while (REG_00185578(0x10003C00) & 0x1F000003) {
            if (i++ > 0x1000000) {
                PRINTF_00185578(D_002BC418);
                DUMP_00185578();
            }
        }
        __asm__ __volatile__("cfc2.ni %0, $vi29" : "=r"(v));
        while (v & 0x100) {
            if (i++ > 0x1000000) {
                PRINTF_00185578(D_002BC448);
                DUMP_00185578();
            }
            __asm__ __volatile__("cfc2.ni %0, $vi29" : "=r"(v));
        }
        while (REG_00185578(0x10003020) & 0xC00) {
            if (i++ > 0x1000000) {
                PRINTF_00185578(D_002BC470);
                DUMP_00185578();
            }
        }
        return 0;
    }
    r = 0;
    if (REG_00185578(0x10009000) & 0x100) {
        r |= 1;
    }
    if (REG_00185578(0x1000A000) & 0x100) {
        r |= 2;
    }
    if (REG_00185578(0x10003C00) & 0x1F000003) {
        r |= 4;
    }
    __asm__ __volatile__("cfc2.ni %0, $vi29" : "=r"(v));
    if (v & 0x100) {
        r |= 8;
    }
    if (REG_00185578(0x10003020) & 0xC00) {
        r |= 0x10;
    }
    return r;
}

typedef struct {
    u64 nloop : 15;
    u64 eop : 1;
    u64 pad1 : 30;
    u64 pre : 1;
    u64 prim : 11;
    u64 flg : 2;
    u64 nreg : 4;
    u64 regs0 : 4;
    u64 regs1 : 60;
} GifTag_00185890;

typedef struct {
    u32 h0;
    u32 h1;
    u32 h2;
    u32 h3;
    GifTag_00185890 gif;
    s64 bitbltbuf;
    s64 abitbltbuf;
    s64 trxpos;
    s64 atrxpos;
    s64 trxreg;
    s64 atrxreg;
    s64 finish;
    s64 afinish;
    s64 trxdir;
    s64 atrxdir;
} StoreImage_00185890;

/* sceGsSetDefStoreImage: adapted from the ICO decompilation via kfiv-decomp (MIT), see THIRD_PARTY_NOTICES.md */

s32 sceGsSetDefStoreImage(void *arg0, s16 sbp, s16 sbw, s16 spsm, s16 ssax, s16 ssay, s16 rrw, s16 rrh) {
    StoreImage_00185890 *di = arg0;

    di->h0 = 0;
    di->h1 = 0x06008000;
    di->h2 = 0x13000000;
    di->h3 = 0x50000006;
    *(__int128 *)&di->gif = 0;
    di->gif.nloop = 5;
    di->gif.eop = 1;
    di->gif.nreg = 1;
    di->gif.regs0 = 0xE;
    di->bitbltbuf = (s64)sbp | ((s64)sbw << 16) | ((s64)spsm << 24);
    di->abitbltbuf = 0x50;
    di->trxpos = (s64)ssax | ((s64)ssay << 16);
    di->atrxpos = 0x51;
    di->trxreg = (s64)rrw | ((s64)rrh << 32);
    di->atrxreg = 0x52;
    di->finish = 0;
    di->afinish = 0x61;
    di->trxdir = 1;
    di->atrxdir = 0x53;
    __asm__ __volatile__("sync" : : : "memory");
    return 7;
}

typedef struct {
    u64 SBP : 14;
    u64 pad14 : 2;
    u64 SBW : 6;
    u64 pad22 : 2;
    u64 SPSM : 6;
    u64 pad30 : 2;
    u64 DBP : 14;
    u64 pad46 : 2;
    u64 DBW : 6;
    u64 pad54 : 2;
    u64 DPSM : 6;
    u64 pad62 : 2;
} Bitbltbuf_59D0;

typedef struct {
    u64 RRW : 12;
    u64 pad12 : 20;
    u64 RRH : 12;
    u64 pad44 : 20;
} Trxreg_59D0;

typedef struct {
    u32 vifcode[4];
    u64 giftag[2];
    Bitbltbuf_59D0 bitbltbuf;
    s64 bitbltbufaddr;
    u64 trxpos;
    s64 trxposaddr;
    Trxreg_59D0 trxreg;
    s64 trxregaddr;
    u64 finish;
    s64 finishaddr;
    u64 trxdir;
    s64 trxdiraddr;
} StoreImage_59D0;

extern __int128 D_0028D920;
extern char D_002BC4A0[];
extern char D_002BC4D8[];
extern char D_002BC508[];
extern char D_002BC548[];

#define D1_CHCR ((volatile u32 *)D1_CHCR_ADDR)
#define D1_MADR ((volatile u32 *)D1_MADR_ADDR)
#define D1_QWC ((volatile u32 *)D1_QWC_ADDR)
#define GS_CSR ((volatile u64 *)GS_CSR_ADDR)
#define GS_BUSDIR ((volatile u64 *)GS_BUSDIR_ADDR)
#define VIF1_STAT ((volatile u32 *)VIF1_STAT_ADDR)
#define VIF1_FBRST ((volatile u32 *)VIF1_FBRST_ADDR)
#define GIF_CTRL ((volatile u32 *)GIF_CTRL_ADDR)
#define PRINTF ((s32 (*)(const char *, ...))func_00199B50)
#define VIF1_FIFO ((volatile __int128 *)VIF1_FIFO_ADDR)
#define SET_MADR(a) if (((u32)(a) & 0x70000000) == 0x70000000) *D1_MADR = ((u32)(a) & 0x0FFFFFFF) | 0x80000000; else *D1_MADR = (u32)(a) & 0x0FFFFFFF

#define sp ((StoreImage_59D0 *)arg0)
#define dstaddr ((__int128 *)arg1)

/* Copies an image from GS memory (record `arg0`) into main memory at `arg1` (the names stay: a macro uses them). */
s32 sceGsExecStoreImage(void *arg0, void *arg1) {
    u32 timeout = 0;
    s32 dummy = 0;
    s32 rest = 0;
    s32 qwc1 = 0;
    s32 qwc8 = 0;
    s32 w, h, h2, bytes, size, i;
    u64 imr;
    union { __int128 q; u8 b[16]; } buf;

    w = sp->trxreg.RRW;
    h = sp->trxreg.RRH;
    h2 = 0;
    switch (sp->bitbltbuf.SPSM) {
    case 0:
    case 48:
        bytes = w * h * 4;
        rest = bytes & 15;
        qwc1 = (bytes >> 4) & 7;
        qwc8 = (bytes >> 4) & 0xFFFFFFF8;
        if (rest == 0) {
            h2 = h;
            dummy = 0;
        } else {
            h2 = (h + 3) & 0xFFFFFFFC;
            size = ((w * h2) >> 2);
            dummy = size - qwc8 - qwc1 - 1;
        }
        break;
    case 1:
    case 49:
        bytes = w * h * 3;
        rest = bytes & 15;
        qwc1 = (bytes >> 4) & 7;
        qwc8 = (bytes >> 4) & 0xFFFFFFF8;
        if (rest == 0) {
            h2 = h;
            dummy = 0;
        } else {
            h2 = (h + 15) & 0xFFFFFFF0;
            size = ((w * h2 * 3) >> 4);
            dummy = size - qwc8 - qwc1 - 1;
        }
        break;
    case 2:
    case 10:
    case 50:
    case 58:
        bytes = w * h * 2;
        rest = bytes & 15;
        qwc1 = (bytes >> 4) & 7;
        qwc8 = (bytes >> 4) & 0xFFFFFFF8;
        if (rest == 0) {
            h2 = h;
            dummy = 0;
        } else {
            h2 = (h + 7) & 0xFFFFFFF8;
            size = ((w * h2) >> 3);
            dummy = size - qwc8 - qwc1 - 1;
        }
        break;
    case 19:
    case 27:
        bytes = w * h;
        rest = bytes & 15;
        qwc1 = (bytes >> 4) & 7;
        qwc8 = (bytes >> 4) & 0xFFFFFFF8;
        if (rest == 0) {
            h2 = h;
            dummy = 0;
        } else {
            h2 = (h + 7) & 0xFFFFFFF8;
            size = ((w * h2) >> 4);
            dummy = size - qwc8 - qwc1 - 1;
        }
        break;
    case 20:
    case 36:
    case 44:
        bytes = (w * h) >> 1;
        rest = bytes & 15;
        qwc1 = (bytes >> 4) & 7;
        qwc8 = (bytes >> 4) & 0xFFFFFFF8;
        if (rest == 0) {
            h2 = h;
            dummy = 0;
        } else {
            h2 = (h + 7) & 0xFFFFFFF8;
            size = ((w * h2) >> 5);
            dummy = size - qwc8 - qwc1 - 1;
        }
        break;
    }

    if (rest) {
        *(volatile u64 *)((u32)&sp->trxreg | 0x20000000) = (u64)(s32)sp->trxreg.RRW | ((u64)h2 << 32);
    }

    while (*D1_CHCR & 0x100) {
        if (timeout++ > 0x1000000) {
            PRINTF(D_002BC4A0);
            return -1;
        }
    }

    imr = GsPutIMR(GsGetIMR() | 0x200);
    *GS_CSR = 2;
    *D1_QWC = 7;
    SET_MADR(sp);
    *D1_CHCR = 0x101;

    while (*D1_CHCR & 0x100) {
        if (timeout++ > 0x1000000) {
            PRINTF(D_002BC4A0);
            return -1;
        }
    }

    while (!(*GS_CSR & 2)) {
        if (timeout++ > 0x1000000) {
            PRINTF(D_002BC4D8);
            *VIF1_FIFO = D_0028D920;
            return -1;
        }
    }

    *VIF1_STAT = 0x800000;
    *GS_BUSDIR = 1;

    if (qwc8) {
        *D1_QWC = qwc8;
        SET_MADR(dstaddr);
        *D1_CHCR = 0x100;
        while (*D1_CHCR & 0x100) {
            if (timeout++ > 0x1000000) {
                PRINTF(D_002BC508);
                *GS_CSR = 0x100;
                *GS_BUSDIR = 0;
                *GIF_CTRL = 1;
                *VIF1_FBRST = 1;
                return -1;
            }
        }
    }

    for (i = 0; i < qwc1; i++) {
        while (!(*VIF1_STAT & 0x1F000000)) {
            if (timeout++ > 0x1000000) {
                PRINTF(D_002BC548);
                *GS_CSR = 0x100;
                *GS_BUSDIR = 0;
                *GIF_CTRL = 1;
                *VIF1_FBRST = 1;
                return -1;
            }
        }
        dstaddr[qwc8 + i] = *VIF1_FIFO;
    }

    if (rest) {
        while (!(*VIF1_STAT & 0x1F000000)) {
            if (timeout++ > 0x1000000) {
                PRINTF(D_002BC548);
                *GS_CSR = 0x100;
                *GS_BUSDIR = 0;
                *GIF_CTRL = 1;
                *VIF1_FBRST = 1;
                return -1;
            }
        }
        buf.q = *VIF1_FIFO;
        for (i = 0; i < rest; i++) {
            ((u8 *)(dstaddr + (qwc8 + qwc1)))[i] = buf.b[i];
        }
        for (i = 0; i < dummy; i++) {
            while (!(*VIF1_STAT & 0x1F000000)) {
                if (timeout++ > 0x1000000) {
                    PRINTF(D_002BC548);
                    *GS_CSR = 0x100;
                    *GS_BUSDIR = 0;
                    *GIF_CTRL = 1;
                    *VIF1_FBRST = 1;
                    return -1;
                }
            }
            buf.q = *VIF1_FIFO;
        }
    }

    *VIF1_STAT = 0;
    *GS_BUSDIR = 0;
    GsPutIMR(imr);
    {
        __int128 code = D_0028D920;
        *GS_CSR = 2;
        *VIF1_FIFO = code;
    }
    return 0;
}

#endif

typedef struct GsScissor_00186060 {
    u64 SCAX0 : 11;
    u64 pad11 : 5;
    u64 SCAX1 : 11;
    u64 pad27 : 5;
    u64 SCAY0 : 11;
    u64 pad43 : 5;
    u64 SCAY1 : 11;
    u64 pad59 : 5;
} GsScissor_00186060;

/* Sets the half-pixel offset of draw environment `draw` (`centerX`, `centerY`, `halfOff`). */
void sceGsSetHalfOffset(u8 *draw, s16 centerX, s16 centerY, s16 halfOff) {
    GsScissor_00186060 *sc;
    u64 x;
    u64 y;

    sc = (GsScissor_00186060 *)((u8 *)draw + 0x30);
    y = (centerY - ((u64)(sc->SCAY1 + 1) >> 1)) << 4;
    x = (centerX - ((u64)(sc->SCAX1 + 1) >> 1)) << 4;
    *(u64 *)((u8 *)draw + 0x20) = x | ((halfOff ? y + 8 : y) << 32);
}

/* Clears `size` bytes at `ptr`. */
void memclr(s8 *ptr, s32 size) {
    s32 var_v0;
    s8 *var_a0;

    var_a0 = ptr;
    var_v0 = size - 1;
    if (size != 0) {
        do {
            *var_a0 = 0;
            var_v0 -= 1;
            var_a0 += 1;
        } while (var_v0 != -1);
    }
}

#ifndef DOTR_DREAMCAST /* EE device owner; never run against SH-4 addresses. */
/* The register block of DMA channel `id`. */
s32 sceDmaGetChan(s32 id) {
    if ((u32) id < 0xAU) {
        return ((s32 *)&dch)[id];
    }
    return 0;
}

/* Resets the DMA controller (`mode` 1) and clears its settings. */
s32 sceDmaReset(s32 mode) {
    s32 sp0[8];
    s32 prev;
    s32 i;
    volatile s32 *ch;

    prev = *(volatile s32 *)D_CTRL_ADDR & 1;
    for (i = 0; i < 10; i++) {
        if ((&isclr)[i] != 0) {
            ch = (volatile s32 *)(&dch)[i];
            ch[0x20] = 0;
            ch[0] = 0;
            ch[0xC] = 0;
            ch[4] = 0;
            ch[0x14] = 0;
            ch[0x10] = 0;
        }
    }
    *(volatile s32 *)D_STAT_ADDR = 0xFF1F;
    *(volatile s32 *)D_STAT_ADDR &= 0xFF1F0000;
    memclr((s8 *)sp0, 0x14);
    sceDmaPutEnv(sp0);
    if (mode == 1) {
        *(volatile s32 *)D_CTRL_ADDR = *(volatile s32 *)D_CTRL_ADDR | 1;
    }
    return prev;
}

/* Turns DMA debug checks on or off (`mode`). */
s32 sceDmaDebug(s32 mode) {
    s32 temp_v0;

    temp_v0 = sceDmaDebugMode;
    sceDmaDebugMode = mode;
    return temp_v0;
}

typedef struct GsDef_00186410 {
    s32 v[5];
} GsDef_00186410;

extern GsDef_00186410 sceDmaCurrentEnv;

typedef struct {
    u8 mfd;
    u8 sts;
    u8 std;
    u8 rcyc;
    u16 cde;
    u16 cpc;
    u16 sqwc;
    u16 tqwc;
    void *rbadr;
    s32 rbsize;
} DmaEnv_00186238;

extern u8 ststbl[16];
extern u8 stdtbl[16];
extern u8 mfdtbl[16];

/* sceDmaPutEnv: adapted from the ICO decompilation via kfiv-decomp (MIT), see THIRD_PARTY_NOTICES.md */

s32 sceDmaPutEnv(void *arg0) {
    DmaEnv_00186238 *env = arg0;
    s32 ctrl = *(volatile s32 *)D_CTRL_ADDR;
    s32 pcr = *(volatile s32 *)D_PCR_ADDR;
    s32 sqwc = *(volatile s32 *)D_SQWC_ADDR;
    s32 rbor = *(volatile s32 *)D_RBOR_ADDR;
    s32 rbsr = *(volatile s32 *)D_RBSR_ADDR;

    if (env->mfd >= 10) {
        return -1;
    }
    if (env->sts >= 10) {
        return -2;
    }
    if (env->std >= 10) {
        return -3;
    }
    if (env->rcyc >= 7) {
        return -4;
    }
    ctrl = (ctrl & 0xFFFFFFCF) | (ststbl[env->mfd] << 4);
    ctrl = (ctrl & 0xFFFFFF3F) | (stdtbl[env->sts] << 6);
    ctrl = (ctrl & 0xFFFFFFF3) | (mfdtbl[env->std] << 2);
    if (env->rcyc != 0) {
        ctrl |= 2;
        ctrl = (ctrl & 0xFFFFFCFF) | ((env->rcyc - 1) << 8);
    } else {
        ctrl &= 0xFFFFFFFD;
    }
    pcr = (env->cde << 16) | env->cpc;
    sqwc = (env->tqwc << 16) | env->sqwc;
    rbor = (s32)env->rbadr;
    rbsr = env->rbsize;
    *(volatile s32 *)D_CTRL_ADDR = ctrl;
    *(volatile s32 *)D_PCR_ADDR = pcr;
    *(volatile s32 *)D_SQWC_ADDR = sqwc;
    *(volatile s32 *)D_RBOR_ADDR = rbor;
    *(volatile s32 *)D_RBSR_ADDR = rbsr;
    sceDmaCurrentEnv = *(GsDef_00186410 *)env;
    return 0;
}

/* The DMA controller settings into `env`. */
void *sceDmaGetEnv(void *env) {
    *(GsDef_00186410 *)env = sceDmaCurrentEnv;
    return env;
}

/* Sets the DMA stall address `addr`. */
s32 sceDmaPutStallAddr(u32 addr) {
    s32 old = *(volatile s32 *)D_STADR_ADDR;
    if (addr != 0xFFFFFFFF) {
        *(volatile s32 *)D_STADR_ADDR = addr;
    }
    return old;
}

/* Sends DMA chain `tag` on channel `dIn`. */
void sceDmaSend(void *dIn, void *tag) {
    sceDmaChan *d = dIn;
    s32 i = 0x1000000;

    if ((*(volatile u32 *)&d->chcr & 0x100)) {
        do {
            if (--i < 0) {
                ((s32 (*)(const char *, ...))func_00199B50)(D_002BC670);
                while (d->chcr.STR) {
                    d->chcr.STR = 0;
                }
            }
        } while ((*(volatile u32 *)&d->chcr & 0x100));
    }
    if ((u32)d->tadr != 0xFFFFFFFF) {
        d->tadr = tag;
    }
    d->qwc = 0;
    d->chcr.MOD = 1;
    d->chcr.DIR = 1;
    d->chcr.STR = 1;
}

/* Sends `size` quadwords from `addr` on channel `dIn` (normal mode). */
void sceDmaSendN(void *dIn, void *addr, s32 size) {
    sceDmaChan *d = dIn;
    s32 i = 0x1000000;

    if ((*(volatile u32 *)&d->chcr & 0x100)) {
        do {
            if (--i < 0) {
                ((s32 (*)(const char *, ...))func_00199B50)(D_002BC670);
                while (d->chcr.STR) {
                    d->chcr.STR = 0;
                }
            }
        } while ((*(volatile u32 *)&d->chcr & 0x100));
    }
    if ((u32)d->madr != 0xFFFFFFFF) {
        d->madr = addr;
    }
    d->qwc = size;
    d->chcr.MOD = 0;
    d->chcr.DIR = 1;
    d->chcr.STR = 1;
}

/* Sends `size` quadwords from `addr` on channel `dIn` (interleave). */
void sceDmaSendI(void *dIn, void *addr, s32 size) {
    sceDmaChan *d = dIn;
    s32 i = 0x1000000;

    if ((*(volatile u32 *)&d->chcr & 0x100)) {
        do {
            if (--i < 0) {
                ((s32 (*)(const char *, ...))func_00199B50)(D_002BC670);
                while (d->chcr.STR) {
                    d->chcr.STR = 0;
                }
            }
        } while ((*(volatile u32 *)&d->chcr & 0x100));
    }
    if ((u32)d->madr != 0xFFFFFFFF) {
        d->madr = addr;
    }
    d->qwc = size;
    d->chcr.MOD = 2;
    d->chcr.DIR = 1;
    d->chcr.STR = 1;
}

/* Receives by DMA chain on channel `dIn`. */
void sceDmaRecv(void *dIn) {
    sceDmaChan *d = dIn;
    s32 i = 0x1000000;

    if ((*(volatile u32 *)&d->chcr & 0x100)) {
        do {
            if (--i < 0) {
                ((s32 (*)(const char *, ...))func_00199B50)(D_002BC670);
                while (d->chcr.STR) {
                    d->chcr.STR = 0;
                }
            }
        } while ((*(volatile u32 *)&d->chcr & 0x100));
    }
    d->qwc = 0;
    d->chcr.MOD = 1;
    d->chcr.DIR = 0;
    d->chcr.STR = 1;
}

/* Receives `size` quadwords to `addr` on channel `dIn` (normal mode). */
void sceDmaRecvN(void *dIn, void *addr, s32 size) {
    sceDmaChan *d = dIn;
    s32 i = 0x1000000;

    if ((*(volatile u32 *)&d->chcr & 0x100)) {
        do {
            if (--i < 0) {
                ((s32 (*)(const char *, ...))func_00199B50)(D_002BC670);
                while (d->chcr.STR) {
                    d->chcr.STR = 0;
                }
            }
        } while ((*(volatile u32 *)&d->chcr & 0x100));
    }
    if ((u32)d->madr != 0xFFFFFFFF) {
        d->madr = addr;
    }
    d->qwc = size;
    d->chcr.MOD = 0;
    d->chcr.DIR = 0;
    d->chcr.STR = 1;
}

/* Receives `size` quadwords to `addr` on channel `dIn` (interleave). */
void sceDmaRecvI(void *dIn, void *addr, s32 size) {
    sceDmaChan *d = dIn;
    s32 i = 0x1000000;

    if ((*(volatile u32 *)&d->chcr & 0x100)) {
        do {
            if (--i < 0) {
                ((s32 (*)(const char *, ...))func_00199B50)(D_002BC670);
                while (d->chcr.STR) {
                    d->chcr.STR = 0;
                }
            }
        } while ((*(volatile u32 *)&d->chcr & 0x100));
    }
    if ((u32)d->madr != 0xFFFFFFFF) {
        d->madr = addr;
    }
    d->qwc = size;
    d->chcr.MOD = 2;
    d->chcr.DIR = 0;
    d->chcr.STR = 1;
}

/* Waits for channel `dIn` to finish (`mode`: 0 wait, 1 poll; `timeout`). */
s32 sceDmaSync(void *dIn, s32 mode, s32 timeout) {
    sceDmaChan *d = dIn;

    if (mode == 1) {
        return d->chcr.STR;
    }
    if (timeout == 0) {
        timeout = 0x1000000;
    }
    if ((*(volatile u32 *)&d->chcr & 0x100)) {
        do {
            if (--timeout < 0) {
                ((s32 (*)(const char *, ...))func_00199B50)(D_002BC670);
                while (d->chcr.STR) {
                    d->chcr.STR = 0;
                }
            }
        } while ((*(volatile u32 *)&d->chcr & 0x100));
    }
    return 0;
}

/* Waits for channel `dIn` to reach `addr` (`mode`, `timeout`). */
s32 sceDmaWatch(void *dIn, void *addr, s32 mode, s32 timeout) {
    sceDmaChan *d = dIn;

    if (mode == 1) {
        return *(volatile u32 *)&d->madr < (u32)addr;
    }
    if (timeout == 0) {
        timeout = 0x1000000;
    }
    if (*(volatile u32 *)&d->madr < (u32)addr) {
        do {
            if (--timeout < 0) {
                ((s32 (*)(const char *, ...))func_00199B50)(D_002BC670);
                while (d->chcr.STR) {
                    d->chcr.STR = 0;
                }
            }
        } while (*(volatile u32 *)&d->madr < (u32)addr);
    }
    return 0;
}

/* Clears bit 8 of DMA register `arg0` with the DMA held (DMA enable register). */
void func_00186B58(volatile u32 *arg0) {
    if (*(volatile s32 *)D_ENABLER_ADDR == 0) {
        *(volatile s32 *)D_ENABLEW_ADDR = 0x1000;
    }
    {
        u32 m = 0xFFFFFEFF;
        m &= *arg0;
        *arg0 = m;
    }
    *(volatile s32 *)D_ENABLEW_ADDR = 0;
}

/* Sets DMA register `arg0` to `arg1`; returns its old bit 8. */
s32 func_00186BA0(u32 *arg0, u32 arg1) {
    u32 temp_v0;

    temp_v0 = *arg0;
    *arg0 = arg1;
    return (temp_v0 >> 8) & 1;
}

/* sceDevVu0IsRunning: adapted from kfiv-decomp (MIT), see THIRD_PARTY_NOTICES.md */

s32 sceDevVu0CheckBusy(void) {
    u32 s;

    __asm__ __volatile__("cfc2.ni %0, $vi29" : "=r"(s));
    return (s & 0xF) == 1;
}

/* sceDevVu0Pause: adapted from kfiv-decomp (MIT), see THIRD_PARTY_NOTICES.md */

void sceDevVu0Reset(void) {
    u32 s;

    __asm__ __volatile__("cfc2.ni %0, $vi28" : "=r"(s));
    s |= 0x2;
    __asm__ __volatile__("ctc2.ni %0, $vi28" : : "r"(s));
}

/* Stops VU0's micro program. */
s32 sceDevVu0Pause(void) {
    s32 ret;

    ret = 0;
    switch (sceDevVu0Sync()) {
    case 4:
        __asm__ volatile(".set noreorder\n\tcfc2.ni $2, $vi28\n\tori $2, $2, 1\n\tctc2.ni $2, $vi28\n\t.set reorder" : : : "$2");
    case 0:
    case 3:
        ret = 1;
        break;
    case 1:
    case 2:
        break;
    }
    return ret;
}

/* Restarts VU0's micro program where it stopped. */
s32 sceDevVu0Continue(void) {
    s32 sceDevVu0Sync2;
    s32 var_v0;

    var_v0 = 0;
    sceDevVu0Sync2 = sceDevVu0Sync();
    if (sceDevVu0Sync2 < 4) {
        if (sceDevVu0Sync2 > 0) {
            sceDevVu0Exec(sceDevVu0GetTpc());
            var_v0 = 1;
        }
    }
    return var_v0;
}

/* sceDevVu0PutStop: adapted from kfiv-decomp (MIT), see THIRD_PARTY_NOTICES.md */

void sceDevVu0PutDBit(s32 on) {
    u32 s;

    __asm__ __volatile__("cfc2.ni %0, $vi28" : "=r"(s));
    if (on == 1) {
        s |= 0x4;
    } else {
        s &= ~0x4;
    }
    __asm__ __volatile__("ctc2.ni %0, $vi28" : : "r"(s));
}

/* sceDevVu0PutDbf: adapted from kfiv-decomp (MIT), see THIRD_PARTY_NOTICES.md */

void sceDevVu0PutTBit(s32 on) {
    u32 s;

    __asm__ __volatile__("cfc2.ni %0, $vi28" : "=r"(s));
    if (on == 1) {
        s |= 0x8;
    } else {
        s &= ~0x8;
    }
    __asm__ __volatile__("ctc2.ni %0, $vi28" : : "r"(s));
}

/* sceDevVu0GetStop: adapted from kfiv-decomp (MIT), see THIRD_PARTY_NOTICES.md */

s32 sceDevVu0GetDBit(void) {
    u32 s;

    __asm__ __volatile__("cfc2.ni %0, $vi28" : "=r"(s));
    return (s >> 2) & 1;
}

/* sceDevVu0GetDbf: adapted from kfiv-decomp (MIT), see THIRD_PARTY_NOTICES.md */

s32 sceDevVu0GetTBit(void) {
    u32 s;

    __asm__ __volatile__("cfc2.ni %0, $vi28" : "=r"(s));
    return (s >> 3) & 1;
}

/* sceDevVu0GetStat: adapted from kfiv-decomp (MIT), see THIRD_PARTY_NOTICES.md */

s32 sceDevVu0Sync(void) {
    u32 s;

    __asm__ __volatile__("cfc2.ni %0, $vi29" : "=r"(s));
    if (s & 0x2) {
        return 1;
    }
    if (s & 0x4) {
        return 2;
    }
    if (s & 0x8) {
        return 3;
    }
    return (s & 0x1) ? 4 : 0;
}

/* sceDevVu0Start (libdev): start VU0 microcode at addr. ctc2.ni is a raw word so the assembler adds no
   hazard nop; vcallmsr then lands in the return's delay slot, as in the original */

void sceDevVu0Exec(s32 addr) {
    __asm__ __volatile__("andi\t$4,$4,0xFFFF\n"
                         "\t.word 0x48C4D800 # ctc2.ni $4, $vi27\n"
                         "\tvcallmsr\t$vi27");
}

/* sceDevVu0GetTpc: adapted from kfiv-decomp (MIT), see THIRD_PARTY_NOTICES.md */

u32 sceDevVu0GetTpc(void) {
    u32 t;

    __asm__ __volatile__("cfc2.ni %0, $vi26" : "=r"(t));
    return t & 0xFFFF;
}
#endif
