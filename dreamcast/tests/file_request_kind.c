/* The request builder and path normalizer are extracted verbatim by the
 * driver. Supply path storage at the strdup/copy boundary so the SH-4 ISA
 * simulator need not map Dreamcast P1/P2 memory windows. */
#include "szfile_front.inc"
static unsigned failures, cases, copied;
static int map_enabled;
static char duplicate[64];
static void *want;
char D_002D0638[]="map", D_002D063D[]="/PACK.GRP";
const struct dotr_disc_file dotr_disc_files[97]={{"\\CMODULE.MRG",12345,7}};
u8 *dotr_disc_env(const char *name){return map_enabled?(u8 *)"1":NULL;}
static const char *path_for(const void *p) {
    if(p!=want) ++failures;
    return "/Merge/CModule.Mrg";
}
char *SzMem_StrDup(char *p){++copied; return __builtin_strcpy(duplicate,path_for(p));}
char *func_0019BDD8(char *d,const char *p){ ++copied; return __builtin_strcpy(d,path_for(p)); }
s32 func_0019BEF0(const char *p){return __builtin_strlen(p);}
char *func_0019C478(const char *p,s32 ch){return __builtin_strrchr(p,ch);}
s32 SzDuel_Xax2New(s32 n){++failures; return -1;}
void lRhFile_StrUpper(s8 *p){for(;*p;++p) if(*p>='a' && *p<='z') *p-=32;}
static void test(u32 id,int map,int size,int offset,int good,int sector) {
    Record_001FEDA0 r={0}; unsigned old=copied;
    map_enabled=map; want=(void *)id;
    int ok=lSzFile_SetReadRequestParam(&r,0x800,0,(void *)id,0x4400,size,offset,0x800,0x5500,23);
    ++cases;
    failures+=ok!=good;
    if(!ok || !good) return;
    failures+=(r.discFlag!=0)!=sector || r.type!=0x800 || r.mode!=0x4400 ||
              r.arg8!=0x5500 || r.arg9!=23 || r.offset!=(unsigned)offset;
    if(sector) failures+=r.file!=NULL || r.id!=12345;
    else failures+=r.file!=duplicate || __builtin_strcmp(duplicate,"/MERGE/CMODULE.MRG")!=0;
    failures+=copied!=old+(id!=0x80003039u);
}
__attribute__((noinline)) int dotr_file_kind_result(void){return failures!=0;}
int main(void){
    test(0x8c123400,0,2048,0,1,0); test(0xac123400,0,2048,0,1,0);
    test(0x8c123400,1,2048,0,1,1); test(0xac123400,1,2048,0,1,1);
    test(0x8d010000,0,2048,0,1,0); test(0xad010000,1,2048,0,1,1);
    test(0x80003039,0,2048,0,1,1); test(0x80003039,1,2048,0,1,1);
    test(0x80003039,0,2049,0,0,1); test(0x80003039,1,2048,1,0,1);
    test(0,0,2048,0,0,0);
    return dotr_file_kind_result();
}
