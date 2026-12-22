#ifndef COMMON_H
#define COMMON_H

typedef signed char s8;
typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;
typedef signed long long s64;
typedef unsigned long long u64;
typedef float f32;

#ifndef NULL
#define NULL 0
#endif

/* Sony's SDK libraries (config/gcc_files.txt) build with an EE GCC 2.9, which has no
 * __int128; its 128-bit integer is the TI machine mode. */
#if defined(DOTR_DREAMCAST)
/* The EE's quadword loads/stores also carry packets and vector storage.
 * Use a storage type, not a truncated integer. Integer operations on this
 * type must be ported explicitly; PS2 MMIO is not implied by a C copy. */
typedef struct __attribute__((aligned(16), may_alias)) {
    u32 words[4];
} dotr_quadword;
_Static_assert(sizeof(u32) == 4 && sizeof(void *) == 4 && sizeof(long) == 4,
               "Dreamcast data model required");
_Static_assert(sizeof(dotr_quadword) == 16 && _Alignof(dotr_quadword) == 16,
               "EE storage layout required");
#define __int128 dotr_quadword
#elif defined(__GNUC__) && !defined(__MWERKS__) && !defined(M2CTX) && !defined(PERMUTER)
typedef int dk_int128 __attribute__((mode(TI)));
#define __int128 dk_int128
#endif

/* MW_ALIGN(n): an aligned home for a spilled Metrowerks parameter (OVERLAYS-COMPILER.md, "parameter home
 * slots"). The prototype dk writes into functions.h keeps it, and GCC rejects alignment on a parameter, so it
 * is empty outside Metrowerks. */
#if defined(__MWERKS__)
#define MW_ALIGN(n) __attribute__((aligned(n)))
#else
#define MW_ALIGN(n)
#endif

/* The campaign work area (its layout: include/campaign.h). Other screens borrow the same memory as scratch
 * while the campaign map is not running: deck building, trade, the duel, effects, the AI's search tree, the
 * slot machine. */
#ifdef DOTR_DREAMCAST
extern u8 dotr_campaign_work[0x10000];
extern u8 dotr_slot_work[];
#define CAMPAIGN_WORK_ADDR ((u32)dotr_campaign_work)
#define SLOT_WORK_ADDR ((u32)dotr_slot_work)
#else
#define CAMPAIGN_WORK_ADDR 0x01ED0000
#define SLOT_WORK_ADDR 0x01E10000
#endif

/* The custom-duel settings, fixed memory past the program (duel/szduel_customduel, duel/szduel_act). Per side (+ 0 or 1): +0x2 the
 * side's menu state (high nibble) and an index (low nibble; + 0x81 it picks the side's message and colour), +0x6 a number shown in digits, +0x8, +0xA, +0xC,
 * +0xE on/off options; +0x10 the two sides' life points (s16 each); +0x18 a list of u16 entries. +0x88: 0 when
 * side 1 has a menu of its own (two players); +0x89/+0x8A and +0x8C/+0x8D the top and length of two lists;
 * +0x8F/+0x90 the map editor's cursor (column, row), +0x91 its key-repeat timer, +0x92 flags. */
#ifdef DOTR_DREAMCAST
extern u8 dotr_custom_duel[0xa0];
#define CUSTOM_DUEL_ADDR ((u32)dotr_custom_duel)
#else
#define CUSTOM_DUEL_ADDR 0xA9C000
#endif

/* Where the duel effects' code overlays are copied and linked (mwOverlayInit); +0x1C holds the overlay's end. */
#ifndef DOTR_DREAMCAST
#define OVERLAY_ADDR 0x01E00000
#endif

/* A copy of the game data (SzData_GetData(0)): the save file is read into it (game/szgame), and the campaign's
 * help screen keeps the data there while it runs (campaign/taku_camp_act, campaign/tkcamp). */
#ifdef DOTR_DREAMCAST
/* Immediately after both 0x100f0-byte card slots, within the shared arena. */
#define GAME_DATA_COPY_ADDR (SLOT_WORK_ADDR + 2u * 0x100f0u)
#else
#define GAME_DATA_COPY_ADDR 0x01E301E0
#endif

#ifdef DOTR_DREAMCAST
#include "dreamcast/effect_work.h"
#include "dreamcast/fp32.h"
/* Preserve literal types and packed depth locals in the reference build. */
#define DOTR_REAL(value) value##f
#define DOTR_MESH_DEPTH u32
#else
#include "ee_regs.h"
#define DOTR_REAL(value) value
#define DOTR_MESH_DEPTH f32
#define dotr_u32_float(value) ((f32)(u32)(value))
#endif
#include "dk_asm.h"
#include "structs.h"
#include "game.h"
#ifdef DOTR_DREAMCAST
#include "dreamcast/native_math.h"
/* These anonymous calls also occur in resident files without module imports. */
#define func_001A22C0 dotr_f2i_sat
#define func_001A23B0 dotr_f2u_sat
#define func_001A6970 dotr_fabsf
#define func_001A6C60 dotr_sqrtf
#define func_001A0660 dotr_s64_div
#define func_001A6C00 dotr_asinf
#define func_001A6C18 dotr_atan2f
#define func_001A6C30 dotr_fmodf
#define func_001A6C48 dotr_powf
#define func_001A6B70 dotr_tanf
/* Fixed effects retain their own ABI. Both use FSCA for bounded angles
 * in the native build, with full argument reduction outside one turn. */
#ifdef DOTR_DREAMCAST_MODULE
#define func_001A6A88 dotr_fx_sin
#define func_001A6898 dotr_fx_cos
#else
#define func_001A6A88 dotr_sinf
#define func_001A6898 dotr_cosf
#endif
#endif
#include "functions.h"
#include "inlines.h"
#ifdef DOTR_DREAMCAST_MODULE
#include "dreamcast/effect_cell.h"
#include "dreamcast/module_imports.h"
/* The native alias uses the resident prototype above. A recovered local
 * prototype marked here is needed only by the original module compiler. */
#define DOTR_PS2_IMPORT(declaration)
/* Private overlay functions name the same work-record storage differently.
 * An array view must keep its element stride and alignment on SH-4. */
#define DOTR_SLOT_VIEW(T, p) ((void)sizeof(char[(sizeof(*(p)) == sizeof(T) && \
    __alignof__(*(p)) >= __alignof__(T)) ? 1 : -1]), (T *)(p))
/* The resident colour setter takes an address word; SzDuel_SetCardRgba
 * dereferences four bytes. Do not pack the bytes into the argument. */
#define DOTR_CARD_RGBA_ARG(bytes) ((s32)(bytes))
/* CP is the live vector at view state + 0x30. Keep its word form for
 * overlay fields that store addresses, and its pointer form at typed uses. */
#define DOTR_VIEW_CP(type, view) ((type *)SzView_GetCP(view))
#define DOTR_REF_DEST(vector) ((void *)(vector))
/* Per-overlay records describe the same scene storage from different
 * functions. These private steps consume the scene, not the extra EE zero. */
#define DOTR_SCENE_STEP(step, scene) (step)((void *)(scene))
/* Private update routines view the same scene/element storage through their
 * local record types. Keep the verified EE element address on SH-4. */
#define DOTR_SCENE_CHILD(step, scene, member, index, base, stride) do { \
    _Static_assert(__builtin_offsetof(__typeof__(*(scene)), member) == (base), "child base"); \
    _Static_assert(sizeof((scene)->member[0]) == (stride), "child stride"); \
    (step)((void *)(scene), (void *)&(scene)->member[index]); \
} while (0)
/* These packet and BGRA records use overlay-specific C tags. The verified
 * callee is private to the current overlay, not a resident import. */
#define DOTR_OVERLAY_QUAD_COLOR(ee, local, packet, bgra) \
    (local)((void *)(packet), (void *)(bgra))
/* The jitter sprite renderers take pointers to shared scene/slot storage
 * and to one signed byte table, not three separately allocated arrays. */
#define DOTR_JITTER_PARAMS(O, A, T) void *scene_bytes, void *slot_bytes, s32 mode, const void *table_bytes
#define DOTR_JITTER_VIEWS(O, A) O *o = scene_bytes; A *an = slot_bytes; const s8 *tbl = table_bytes;
#define DOTR_JITTER_AT(table, i) ((table) + (i))
#define DOTR_JITTER_UV(ee, local, packet, rect, selector) do { \
    _Static_assert(__builtin_offsetof(__typeof__(*(packet)), v) == 24, "sprite UV base"); \
    _Static_assert(sizeof((packet)->v[0]) == 16, "sprite vertex stride"); \
    (local)((void *)(packet), (void *)(rect), (selector)); \
} while (0)
#else
#define DOTR_PS2_IMPORT(declaration) declaration
#define DOTR_SLOT_VIEW(T, p) (p)
#define DOTR_CARD_RGBA_ARG(bytes) (bytes)
#define DOTR_VIEW_CP(type, view) func_001F9D30(view)
#define DOTR_REF_DEST(vector) ((s32)(vector))
#define DOTR_SCENE_STEP(step, scene) (step)((scene), 0)
#define DOTR_SCENE_CHILD(step, scene, member, index, base, stride) (step)((scene), &(scene)->member[index])
#define DOTR_OVERLAY_QUAD_COLOR(ee, local, packet, bgra) (ee)((packet), (bgra))
#define DOTR_JITTER_PARAMS(O, A, T) O *o, A *an, s32 mode, T *tbl
#define DOTR_JITTER_VIEWS(O, A)
#define DOTR_JITTER_AT(table, i) (&(table)->x[i])
#define DOTR_JITTER_UV(ee, local, packet, rect, selector) (ee)((packet), (rect), (selector))
#endif
#include "effect_imports.h"

#endif
