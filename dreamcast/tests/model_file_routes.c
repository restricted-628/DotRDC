/* Real SzModel_Load, queue admission and rejected-pack callback. Only the
 * transport, slot cleanup, mesh bind and practice owner are controlled. */
#include "common.h"
#include "dreamcast/file_disc.h"
#include "dreamcast/model_frame.h"
#include "dreamcast/practice_actor_game_bridge.h"
#include "dreamcast/practice_model_groups.h"
#include <errno.h>

extern s32 modelFileOffsets[];
static _Alignas(16) u8 storage[0x210];
static const char *wanted;
static int size, offset, length, requests, refuse, practice, claim, owned, claims;
static dotr_file_owned_complete_t complete;
volatile unsigned cases, failures;
#define CHECK(x) do { ++cases; if (!(x)) ++failures; } while (0)

void *dotr_file_queue_model(const char *path,int owner,void *dst,int cap,int off,
                            int bytes,dotr_file_owned_complete_t cb,int arg) {
    ++requests;
    CHECK(wanted && !__builtin_strcmp(path,wanted) && owner==30 && arg==30 && !dst);
    CHECK(size==cap && offset==off && length==bytes && cb);
    complete=cb;
    return refuse ? NULL : storage;
}
s32 SzFile_DoRequestS(void) { CHECK(0); return 0; }
void SzMem_Free(s32 p) { (void)p; CHECK(0); }
int dotr_practice_mode_active(void) { return practice; }
static bool campaign;
bool dotr_campaign_leader_active(void) { return campaign; }
static int ordinary=-1;
bool dotr_practice_actor_game_owns(int slot) {
    CHECK(slot==30 || (campaign && slot==31) || slot==ordinary);
    return owned;
}
static int actor_status=-EAGAIN;
int dotr_practice_actor_game_status(int slot) { CHECK(slot==30 || slot==22); return actor_status; }
int dotr_practice_actor_game_claim(int slot,int kind,int xax,int physical) {
    ++claims;
    if (ordinary>=0)
        CHECK(slot==ordinary && kind==4 && xax==156 && physical==AlternateCardIds[156]);
    else
        CHECK((slot==30 || (campaign && slot==31)) && kind==5 && xax==737 && physical==671);
    return claim;
}
s32 test_free_model(s32 slot) {
    if (ordinary<0) { CHECK(slot==30); return 1; }
    CHECK(slot==ordinary && owned);
    owned=0;
    return 1;
}
void test_no_bind(void) { CHECK(0); }

static void expect(const char *path,int off,int bytes) {
    storage[0x20c]=0; wanted=path; size=length=bytes; offset=off; requests=0;
}
__attribute__((noinline)) void routes_result(void) { __asm__ volatile(""); }
int main(void) {
    modelSlots[30]=(void *)storage;
    static const char *const loose[]={"duel07/duel07.rh0","glass007/glass007.rh0",
        "ring07/ring07.rh0","stage007/stage007.rh0","m007/m007.rh0","m007/m007.rh0",
        "m007/m007.rh0","event007/event007.rh0","field07/field07.rh0"};
    for (int k=0;k<9;++k) {
        expect(loose[k],0,-1);
        CHECK(SzModel_Load(30,k,7,0)==1 && requests==1 && (storage[0x20c]&8));
    }
    static const char *const pck[]={"duel07/duel07.pck",NULL,"ring07/ring07.pck",
        "stage007/stage007.pck",NULL,NULL,NULL,"event007/event007.pck","field07/field07.pck"};
    for (int k=0;k<9;++k) if (pck[k]) {
        expect(pck[k],0,-1);
        CHECK(SzModel_Load(30,k,7,1)==1 && requests==1);
        u32 r[9]={0}; r[7]=30; /* I/O failure: queue retains original allocation */
        expect(loose[k],0,-1);
        complete(r,0);
        CHECK(requests==1 && (storage[0x20c]&8));
    }
    for (int g=0;g<2;++g) for (int i=0;i<=21;++i) {
        int row=(g?60:39)+i;
        if (i==21) expect(NULL,0,0);
        else expect("DATA/MODEL.MRG",modelFileOffsets[row],modelFileOffsets[row+1]-modelFileOffsets[row]);
        CHECK(SzModel_Load(30,1,100*g+i,1)==(i<21) && requests==(i<21));
    }
    for (int k=4;k<=6;++k) for (int n=0;n<854;++n) {
        unsigned id=AlternateCardIds[n];
        int mapped=n==737 || (id<683 && id!=671);
        if (n==737) id=671;
        expect(mapped?"DATA/MONSTER.MRG":NULL,mapped?(int)(id<<20):0,0x100000);
        CHECK(SzModel_Load(30,k,n,1)==mapped && requests==mapped);
    }
    campaign=true; claim=0; expect(NULL,0,0);
    modelSlots[31]=(void *)storage;
    CHECK(SzModel_Load(31,5,737,1) && !requests && claims==1);
    claim=-ENODATA;
    CHECK(!SzModel_Load(31,-1,737,1) && !requests && claims==2);
    claims=claim=0;
    CHECK(SzModel_Load(30,5,737,1) && !requests && claims==1);
    claim=-EIO;
    CHECK(!SzModel_Load(30,-1,737,1) && !requests && claims==2);
    CHECK(!SzModel_Load(30,5,737,0) && !requests && claims==2);
    campaign=false; claims=0;
    practice=1; claim=-ENOENT; expect(NULL,0,0);
    CHECK(!SzModel_Load(30,5,737,1) && !requests && claims==1);
    CHECK(!SzModel_Load(30,1,1,1) && !requests && claims==1);
    CHECK(!SzModel_Load(30,5,737,0) && !requests && claims==1);
    CHECK(!SzModel_Load(30,6,737,1) && !requests && claims==1);
    claim=0; expect(NULL,0,0);
    CHECK(SzModel_Load(30,5,737,1) && !requests && claims==2);
    storage[0x20c] |= 4;
    claim=-EIO; CHECK(!SzModel_Load(30,-1,-1,1) && !requests && claims==3);
    CHECK(!(storage[0x20c]&4));
    owned=1; CHECK(SzModel_Load(30,-1,-1,1) && !requests && claims==3);
    CHECK(!SzModel_Load(30,4,737,1) && !requests);
    CHECK(dotr_szmodel_battle_actor_ready(30,671)==-EAGAIN);
    CHECK(dotr_szmodel_battle_actor_ready(30,670)==-ESTALE);
    CHECK(dotr_szmodel_battle_actor_ready(32,671)==-EINVAL);
    actor_status=-EIO;
    CHECK(dotr_szmodel_battle_actor_ready(30,671)==-EIO);
    actor_status=0;
    CHECK(dotr_szmodel_battle_actor_ready(30,671)==-ESTALE);
    storage[0x1f2]=30;
    *(u16 *)(storage+0x206)=737;
    CHECK(!dotr_szmodel_battle_actor_ready(30,671));
    modelSlots[22]=(void *)storage;
    CHECK(dotr_szmodel_battle_actor_ready(22,671)==-ESTALE);
    storage[0x1f3]=4;
    storage[0x20c]=4;
    CHECK(dotr_szmodel_battle_actor_ready(22,671)==-EAGAIN);
    storage[0x20c]=0;
    CHECK(dotr_szmodel_battle_actor_ready(22,671)==-ESTALE);
    storage[0x1f2]=22;
    CHECK(!dotr_szmodel_battle_actor_ready(22,671));
    *(u16 *)(storage+0x206)=736;
    CHECK(dotr_szmodel_battle_actor_ready(22,671)==-ESTALE);
    modelSlots[22]=NULL;
    owned=0; practice=0;
    expect("DATA/MONSTER.MRG",671<<20,0x100000);
    CHECK(SzModel_Load(30,5,737,1) && requests==1 && claims==3);
    refuse=1;
    expect(loose[7],0,-1); CHECK(!SzModel_Load(30,7,7,0) && requests==1 && !(storage[0x20c]&8));
    expect(pck[7],0,-1); CHECK(!SzModel_Load(30,7,7,1) && requests==1 && !(storage[0x20c]&8));
    expect(NULL,0,0); CHECK(!SzModel_Load(30,9,1,1) && !requests);
    /* Non-leader additions (including C059) book a free slot, then the
     * main loop consumes its pending flag. A refused Compact claim must
     * neither retry every frame nor enqueue a legacy pack. */
    practice=1; refuse=0;
    modelSlots[30]=modelSlots[31]=NULL;
    for (ordinary=20;ordinary<30;++ordinary) {
        modelSlots[ordinary]=(void *)storage;
        storage[0x1f3]=4;
        for (int rejected=0;rejected<2;++rejected) {
            owned=1; claims=0; claim=rejected ? -ENOENT : 0;
            CHECK(SzModel_Preset(ordinary,-1,156) && !owned);
            CHECK(dotr_szmodel_next_pending(20)==ordinary);
            CHECK(SzModel_Load(ordinary,-1,-1,1)==!rejected);
            CHECK(claims==1 && !requests && !(storage[0x20c]&8));
            CHECK(dotr_szmodel_next_pending(20)==-1);
        }
        modelSlots[ordinary]=NULL;
    }
    routes_result(); return !!failures;
}
