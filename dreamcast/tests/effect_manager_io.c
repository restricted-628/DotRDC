/* The resident manager, catalogue, effect and card-number conversion are real.
 * Disc delivery is stepped explicitly, including late callbacks across Clear. */
#include "common.h"
#include "dreamcast/effect_entry.h"
extern const u8 header_c000[], header_c572[], header_b737[];
static unsigned failures, issued, freed, ended, pushes, pops;
static int model_present;
static u8 cue[0x800];
static struct Req { u32 unused[2],size,off,span; u8 *buf;
    void (*done)(void *,s32); s32 slot; s32 pad; } q[16];
#define C(x) do { if (!(x)) ++failures; } while (0)
#ifndef DOTR_TEST_REAL_DISC
u8 *SzFile_GetEnv(s32 key) { C(!__builtin_strcmp((char *)key,"HOME")); return (u8 *)"root"; }
s32 func_0019B648(char *out,const char *fmt,...) {
    /* Formatter boundary only; verify original format and HOME delivery. */
    __builtin_va_list ap; __builtin_va_start(ap,fmt);
    C(!__builtin_strcmp(__builtin_va_arg(ap,char *),"root"));
    if(!__builtin_strcmp(fmt,"%s/Merge/%cModule.Mrg")){
        int letter=__builtin_va_arg(ap,int); C(letter=='C'||letter=='B');
        __builtin_strcpy(out,"root/Merge/CModule.Mrg"); out[11]=letter;
    } else { C(!__builtin_strcmp(fmt,"%s/SOUND/CARD/SECTL.Mrg")); __builtin_strcpy(out,"root/SOUND/CARD/SECTL.Mrg"); }
    __builtin_va_end(ap); return (s32)__builtin_strlen(out);
}
s32 SzFile_ReadRequestParam(s32 owner,s32 type,s32 path,s32 address,s32 bytes,s32 offset,s32 len,s32 cb,s64 arg) {
    C(issued<16 && !type && len==bytes && cb && (u32)arg<32);
    if(issued>=16) return 0;
    if(bytes==0x8000) {
        C(owner==0x800 && address && !(address&31));
        C(!__builtin_strcmp((char *)path,"root/Merge/CModule.Mrg") ||
          !__builtin_strcmp((char *)path,"root/Merge/BModule.Mrg"));
    } else C(bytes==0x800 && owner==0xc00 && !address && !__builtin_strcmp((char *)path,"root/SOUND/CARD/SECTL.Mrg"));
    struct Req *r=q+issued++;
    r->size=bytes; r->off=offset; r->buf=(void *)address; r->done=(void (*)(void *,s32))cb; r->slot=arg;
    return (s32)r;
}
static void deliver(unsigned i,const u8 *header,int ok) {
    struct Req *r=q+i; if(i>=issued) { ++failures; return; }
    if(header) __builtin_memcpy(r->buf,header,128);
    else if(r->size==0x800 && ok) r->buf=cue;
    r->done(r,ok);
}
void SzMem_Free(s32 p){ C(p==(s32)cue); ++freed; }
s8 *RhMem_FillMemory(s8 *p,s8 val,s32 n){return __builtin_memset(p,val,n);}
#endif
void RhGeom_PushMatrix(s32 m){ C(!m); ++pushes; }
void RhGeom_PopMatrix(void){ ++pops; }
s64 SzGame_GetMode(s32 n){ C(n==1); return 0; }
s32 SzModel_GetOverlayB(s32 model){
#ifdef DOTR_TEST_REAL_DISC
    ++failures; return 0;
#else
    C(model==17); return model_present==2 ? (s32)header_c000 : model_present?(s32)header_b737:0;
#endif
}
s32 SzModel_GetOverlayM(s32 model){ ++failures; return 0; }
s32 SzModel_InqRefID(s32 i,s32 r){return -1;}
s32 SzModel_SetRefID_RefNo(s32 i,s32 ref,s32 n){++failures; return 0;}
static void finished(s32 arg){ C(arg==77); ++ended; }
/* Never used for common effects or an immediately finishing battle effect.
 * Fail the test if a supposedly dormant model/camera path is executed. */
#define UNEXPECTED(name,ret,args) ret name args { ++failures; return 0; }
UNEXPECTED(SzModel_GetAnim,s8,(s32 i))
UNEXPECTED(SzBattle_InqEntry,s32,(s32 i))
#ifdef DOTR_TEST_REAL_DISC
/* The complete duel unit is linked. Guard the dormant model-motion call
 * from the manager without replacing the unit's real card lookup. */
UNEXPECTED(__wrap_SzDuel_GetPlayMotion,s32,(s32 a,s32 b,s32 c,s32 d,s32 e,s32 f,s32 g))
#else
UNEXPECTED(SzDuel_GetPlayMotion,s32,(s32 a,s32 b,s32 c,s32 d,s32 e,s32 f,s32 g))
#endif
UNEXPECTED(SzModel_GetAnimDir,s64,(s32 i))
UNEXPECTED(SzModel_GetAnimParam,s8,(s32 i,s32 n))
UNEXPECTED(SzModel_GetAnimFrame,f32,(s32 i))
UNEXPECTED(SzModel_GetAnimFrameMax,s32,(s32 i,s32 n))
UNEXPECTED(SzModel_SetStoneFlag,s32,(s32 i,s64 n))
UNEXPECTED(SzModel_SetMotionDelay,s32,(s32 i,s8 n))
UNEXPECTED(SzModel_SetAnimFrame,s32,(s32 i,f32 n))
UNEXPECTED(SzModel_SetAnimSpeed,s32,(s32 i,f32 n))
UNEXPECTED(SzModel_SetAnimIntrReverse,s32,(s32 i))
UNEXPECTED(SzModel_SetAnimIntrParam,s32,(s32 i,s32 n,s32 k))
UNEXPECTED(SzModel_SetAnimIntr,s32,(s32 i,s32 n))
UNEXPECTED(SzView_FreeRequest,s32,(s32 a,s32 b))
UNEXPECTED(SzView_ReqCamera,s32,(s32 a,s32 b,s32 c,s32 d,s32 e,void *p))

unsigned run_manager_io(void) {
#ifdef DOTR_TEST_REAL_DISC
    extern int printf(const char *,...);
    extern void thd_pass(void);
    extern unsigned dotr_disc_time_us(void);
    extern unsigned verify_disc_queue(void), verify_cue(const u8 *);
    extern void dotr_game_start_environment(void);
    SzMem_Init(); dotr_game_start_environment(); SzFile_Init(); SzEffect_Init();
    C(!__builtin_strcmp((char *)SzFile_GetEnv((s32)"MOVIE"),"cdrom0:/MOVIE"));
    C(RhFile_Init());
    failures+=verify_disc_queue();
    C(SzEffect_LoadModule(0,572,0,NULL)!=0);
    unsigned begin=dotr_disc_time_us(), polls=0;
    while(SzFile_InqRequest(-1) && dotr_disc_time_us()-begin < 15000000u){
        ++polls; SzFile_DoRequest(); thd_pass();
    }
    C(!SzFile_InqRequest(-1) && SzEffect_LoadModule(0,572,1,NULL));
    C(verify_cue(SzEffect_GetModuleInfo(0,572)));
    C(SzEffect_EntryCallback(0,572,0x507,0x20a,0x100,(s32)finished,77)==0);
    for(int i=1;i<=32;++i) {
        SzEffect_Draw(0);
        C(*(s32 *)(dotr_slot_work+0x48)==i && SzEffect_IsUse(0)==(i!=32));
    }
    C(ended==1 && pushes==pops && RhFile_Term());
    printf("DOTR disc manager polls=%u completed=%u failures=%u\n",polls,ended,failures);
    SzEffect_Clear();
#else
    SzEffect_Init();
    C(!dotr_effect_valid_selector(0,-1) && !dotr_effect_valid_selector(1,854));
    C(!dotr_effect_for_image(0,0,header_c572,0) && !dotr_effect_for_image(0,572,header_b737,1));
    C(!SzEffect_LoadModule(1,737,0,NULL) && issued==0); /* cache conversion sentinel */
    C(SzEffect_LoadModule(0,572,0,NULL)!=0 && issued==1 && q[0].off==572*0x8000);
    SzEffect_Clear();
    C(SzEffect_LoadModule(0,572,0,NULL)!=0 && issued==2 && q[0].buf!=q[1].buf);
    deliver(0,header_c572,1); C(issued==2); /* old module data cannot publish */
    deliver(1,header_c000,1); C(issued==2 && !SzEffect_LoadModule(0,572,1,NULL));
    C(SzEffect_LoadModule(0,572,0,NULL)!=0); deliver(2,header_c572,1);
    C(issued==4 && q[3].off==572*0x800 && !SzEffect_LoadModule(0,572,1,NULL));
    SzEffect_Clear(); deliver(3,NULL,1); C(freed==1);
    C(SzEffect_LoadModule(0,572,0,NULL)!=0); deliver(4,header_c572,1); deliver(5,NULL,1);
    C(SzEffect_EntryCallback(0,572,0x507,0x20a,0x100,(s32)finished,77)==0);
    C(*(s32 *)(dotr_slot_work+0x44)==32 && SzEffect_IsUse(0)==1);
    C(SzEffect_LoadModule(0,0,0,NULL)!=0); deliver(6,header_c000,1); deliver(7,NULL,0);
    C(SzEffect_EntryCallback(0,0,0,0x20a,0x100,(s32)finished,77)==-1 && ended==1);
    for(int i=1;i<=32;++i){
        SzEffect_Draw(0);
        C(*(s32 *)(dotr_slot_work+0x48)==i && SzEffect_IsUse(0)==(i!=32));
    }
    C(ended==2 && pushes==pops && pushes==34);
    model_present=1;
    C(SzEffect_EntryCallback(1,737,0,0x20a,0x20a,(s32)finished,77)==-1 && ended==3);
    model_present=2;
    C(SzEffect_EntryCallback(1,737,0,0x20a,0x20a,(s32)finished,77)==-1 && ended==4);
    C(issued==8); SzEffect_Clear(); C(freed==2);
    C(SzEffect_EntryCallback(1,737,0,0x20a,0x20a,(s32)finished,77)==-1 && ended==4);
#endif
    return failures;
}
