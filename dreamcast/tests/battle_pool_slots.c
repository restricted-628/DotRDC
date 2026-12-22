/* Synthetic slot words, production registry and preparation query. */
#include "common.h"
#include "dreamcast/campaign_effect_draw.h"

volatile unsigned cases, failures;
#define CHECK(expr) do { ++cases; if (!(expr)) ++failures; } while (0)

__attribute__((noinline)) int pool_slots_result(void) { return failures!=0; }

int main(void) {
    const unsigned ids[] = {8,38,86,96,276,278,350,356,515,517,538,548,595,618,
                            48,204,226,243,253,474,578,604,619,622,639,197,227,514,272,636,
                            100,141,261,587,599,643,425,428,520,760,547,615,236,396,549,606,631,
                            269,447,489,496,57,416,545,47,102,600,103,244,274,419,
                            35,77,90,208,230,245,254,288,478,525,772,843,
                            75,76,171,42,155,160,473,24,50,239,251,368,480,109,240,95,213,534,
                            110,459,460,469,164,586,609,210,536,559,410,497,190};
    CHECK(!dotr_battle_pool_needed());
    int large = -1;
    CHECK(!dotr_battle_packet_needs(&large) && !large);
    /* Compare capture against the former independent group-0 slot queries.
     * Include ending entries and colliding group-1 IDs. */
    const unsigned expanded[] = {20,34,612,500,523,509,547,518,533};
    for(unsigned id=0;id<1024;++id) {
        u32 *slot=dotrEffectState.slots[id%24];
        for(unsigned group=0;group<3;group++) {
            for(unsigned state=1;state<=2;state++) {
                *slot=(id<<19)|(group<<16)|state;
                unsigned expected=dotr_battle_pool_needed();
                int borrow=!!expected;
                for(unsigned k=0;k<sizeof(expanded)/sizeof(*expanded);k++)
                    borrow |= SzEffect_IsUse2(0, expanded[k]) & 1;
                CHECK(dotr_battle_packet_needs(&large)==expected && large==borrow);
            }
        }
        *slot=0;
    }
    dotrEffectState.slots[0][0]=(20u<<19)|1;
    dotrEffectState.slots[23][0]=(351u<<19)|(1u<<16)|1;
    CHECK(dotr_battle_packet_needs(&large)==DOTR_POOL_RECIPE(351u) && large);
    dotrEffectState.slots[0][0]=dotrEffectState.slots[23][0]=0;
    for(unsigned i=0;i<sizeof(ids)/sizeof(ids[0]);++i) {
        const unsigned card=ids[i]<<19;
        /* Seven IDs in this B sample also select a native C scene.
         * Check the independent C recipe, never the B texture mask. */
        unsigned scene=0;
        switch(ids[i]) {
            case 24: scene=853; break;
            case 35: scene=854; break;
            case 525: scene=865; break;
            case 534: scene=867; break;
            case 536: scene=868; break;
            case 548: scene=875; break;
            case 600: scene=878; break;
        }
        const unsigned expected=(ids[i]==164 || ids[i]==210 || ids[i]==609) ? 0 :
            i>=36 ? ((1023u-ids[i])<<22)|(ids[i]<<12) :
            (ids[i]==100 || ids[i]==141) ? 1024 :
            (ids[i]==261 || ids[i]==643) ? 256 : ids[i]==587 ? 512 : ids[i]==599 ? 2048 :
            ids[i]==636 ? 128 : ids[i]==272 ? 64 : ids[i]==197 ? 16 :
            (ids[i]==227 || ids[i]==514) ? 33 :
            i>=14 ? 4 : ids[i]==350 ? 9 : (ids[i]==38 || ids[i]==356 ? 3 : 1);
        for(unsigned j=0;j<24;++j) {
            u32 *word=dotrEffectState.slots[j];
            *word=card|1;
            CHECK(dotr_battle_pool_needed()==(scene ? ((1023u-scene)<<22)|(scene<<12) : 0));
            *word=card|(2u<<16)|1;
            CHECK(!dotr_battle_pool_needed());
            *word=card|(1u<<16)|2; /* ending, no body */
            CHECK(!dotr_battle_pool_needed());
            *word=card|(1u<<16)|1;
            CHECK(dotr_battle_pool_needed()==expected);
            CHECK(*word==(card|(1u<<16)|1));
            *word=0;
        }
    }
    dotrEffectState.slots[0][0]=(351u<<19)|(1u<<16)|1;
    CHECK(dotr_battle_pool_needed()==(((1023u-351)<<22)|(351u<<12)));
    dotrEffectState.slots[0][0]=(737u<<19)|(1u<<16)|1;
    CHECK(!dotr_battle_pool_needed());
    for(unsigned id=0;id<1024;++id) {
        unsigned recipe=dotr_battle_orbit_mask(65536u+id);
        unsigned other=dotr_battle_fountain_mask(65536u+id);
        CHECK(!!other==(id==57 || id==269 || id==416 || id==447 || id==489 || id==496 || id==545 || id==47 || id==102 || id==600 ||
                         id==103 || id==244 || id==274 || id==419));
        CHECK(!recipe || !other);
        unsigned arc=dotr_battle_arc_mask(65536u+id);
        CHECK(!arc || (!recipe && !other));
        CHECK(!dotr_battle_arc_mask(id) && !dotr_battle_arc_mask(131072u+id));
        recipe|=other|arc;
        unsigned found=0;
        for(unsigned i=36;i<sizeof(ids)/sizeof(*ids);++i)
            if(ids[i]==id) found=1;
        CHECK(!!recipe==found);
        if(found) {
            CHECK(!(recipe&4095u));
            CHECK(((recipe>>12)&1023u)==id);
            CHECK((recipe>>22)==1023u-id);
        }
    }
    return pool_slots_result();
}
