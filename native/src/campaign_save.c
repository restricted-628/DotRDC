#include "campaign_save.h"
#include "campaign_deck.h"
#include "campaign_map.h"
#include "dialogue.h"
#include "opening.h"
#include "profile.h"
#include <string.h>

const char *campaign_save_message(campaign_save_status_t status) {
    switch(status) {
    case CAMPAIGN_SAVE_PENDING:return "SAVING TO VMU";
    case CAMPAIGN_SAVE_OK:return "GAME SAVED";
    case CAMPAIGN_SAVE_NO_VMU:return "CONNECT A VMU";
    case CAMPAIGN_SAVE_NO_SPACE:return "NOT ENOUGH VMU SPACE";
    case CAMPAIGN_SAVE_NO_FILE:return "NO DOTRDC SAVE FOUND";
    case CAMPAIGN_SAVE_INVALID:return "INVALID DOTRDC SAVE";
    case CAMPAIGN_SAVE_IO_ERROR:return "VMU READ OR WRITE FAILED";
    default:return "";
    }
}

/* Version 1 is the first stable route checkpoint. Persist player data and
 * menu state separately from animation state. */
typedef struct {
    u8 faction,starter_deck,focus,zoom_steps;
    u16 name[18];
    u8 profile[sizeof(dotr_profiles[0])];
} checkpoint_t;
_Static_assert(offsetof(checkpoint_t,profile)==40 && sizeof(checkpoint_t)==40+sizeof(dotr_profiles[0]),
               "VMU checkpoint version 1 layout");
enum { SAVE_VERSION=7,SAVE_LEGACY_HEADER_BYTES=16,SAVE_HEADER_BYTES=20,SAVE_BOTH_FACTIONS=3 };
typedef struct {unsigned defeated,leader,completed_factions,duels_since_reincarnation,wins,losses;} save_progress_t;

static bool decode_progress(const u8 header[SAVE_HEADER_BYTES],save_progress_t *out) {
    unsigned version=header[8];
    if(memcmp(header,"DOTRSAVE",8)||version<1||version>SAVE_VERSION||header[9]>1)return false;
    if(version<3) {
        if(header[10]>(version==1?0:3)||memcmp(header+11,"\0\0\0\0\0",5))return false;
        unsigned defeated=((header[10]&1u)<<2)|((header[10]&2u)<<7);
        *out=(save_progress_t){.defeated=defeated,.wins=__builtin_popcount(defeated)};
        return true;
    }
    if(header[13]>(version>=5?SAVE_BOTH_FACTIONS:0)||header[14]>(version>=6?5:0)||header[15])return false;
    unsigned defeated=header[10]|((unsigned)header[11]<<8);
    if(version<4&&(defeated&~CAMPAIGN_LANCASTER_REGULAR))return false;
    unsigned completed=version>=5?header[13]:!!(defeated&CAMPAIGN_LANCASTER_CLEARED);
    unsigned wins=version>=7?header[16]|(unsigned)header[17]<<8:__builtin_popcount(defeated);
    unsigned losses=version>=7?header[18]|(unsigned)header[19]<<8:0;
    if(wins>9999||losses>9999)return false;
    *out=(save_progress_t){defeated,header[12],completed,header[14],wins,losses};
    return true;
}

static bool valid(const checkpoint_t *c,save_progress_t progress) {
    unsigned defeated=progress.defeated,leader=progress.leader;
    if(progress.completed_factions>SAVE_BOTH_FACTIONS)return false;
    if(c->faction>1||c->starter_deck>=17||c->zoom_steps>8)return false;
    if(c->faction) {
        if((defeated&~CAMPAIGN_YORK_DUELS)||(defeated&(defeated+1)))return false;
        unsigned next=campaign_york_destination(defeated);
        bool after_mai=defeated==CAMPAIGN_YORK_BRITAIN_WON;
        bool crossing_checkpoint=after_mai&&(c->focus==CAMPAIGN_YORK_MAI||c->focus==CAMPAIGN_YORK_MAKO)&&leader==c->focus;
        if(!crossing_checkpoint&&(c->focus!=next||(leader!=next&&leader!=next-1)))return false;
    } else {
        if(!campaign_lancaster_progress_valid(defeated)||c->focus>=22||leader>=22)return false;
        if(!!(progress.completed_factions&1u)!=!!(defeated&CAMPAIGN_LANCASTER_CLEARED))return false;
        unsigned unlocked=campaign_lancaster_places(defeated);
        if(!(unlocked&(1u<<c->focus))||(leader!=1&&!(unlocked&(1u<<leader))))return false;
    }
    if(!campaign_deck_ready(c->profile,campaign_deck_active(c->profile)))return false;
    for(unsigned i=2;i<14;++i)if(c->name[i]&0x8000)return i>2||c->name[i]!=0x8000;
    return false;
}

static save_progress_t current_progress(const campaign_map_t *map,unsigned completed_factions) {
    if(map->flow.phase==CAMPAIGN_FLOW_END_SAVE||
       (!map->faction&&(map->flow.defeated&CAMPAIGN_LANCASTER_CLEARED)))
        completed_factions|=1u<<map->faction;
    return (save_progress_t){map->flow.defeated,map->flow.leader_place,completed_factions,
        campaign_deck_reincarnation_count(),map->wins,map->losses};
}

static void restore_profile(const checkpoint_t *state,save_progress_t progress) {
    SzData_SetRoseFlag(0);
    memcpy(dotr_profiles[0],state->profile,sizeof(state->profile));
    memcpy(StringBlob,state->name,sizeof(state->name));
    campaign_deck_set_reincarnation_count(progress.duels_since_reincarnation);
}

static void apply_checkpoint(const checkpoint_t *state,save_progress_t progress) {
    restore_profile(state,progress);
    if(progress.completed_factions!=SAVE_BOTH_FACTIONS&&
       (progress.completed_factions&(1u<<state->faction))) {
        opening_resume_allegiance(state->starter_deck,progress.completed_factions);
        platform_event("VMU_CONTINUE_ALLEGIANCE",progress.completed_factions);
        return;
    }
    opening_resume_map(state->faction,state->starter_deck,progress.completed_factions);
    unsigned focus=state->focus;
    if(state->faction&&progress.defeated==CAMPAIGN_YORK_BRITAIN_WON&&focus==CAMPAIGN_YORK_MAI)
        focus=CAMPAIGN_YORK_DOCK;
    campaign_map_restore(state->faction,focus,state->zoom_steps*32);
    campaign_map_restore_progress(progress.defeated,progress.leader);
    campaign_map_restore_record(progress.wins,progress.losses);
    platform_event(state->faction?"VMU_CONTINUE_YORK":"VMU_CONTINUE_LANCASTER",focus);
}

#ifdef __DREAMCAST__
#include <dc/maple.h>
#include <dc/vmu_pkg.h>
#include <dc/vmufs.h>
#include <lz4hc.h>
#include <stdio.h>
#include <stdlib.h>

static const char filename[]="DOTRDC_SAVE";
static checkpoint_t *pending;
static save_progress_t pending_progress;
static bool enabled;
void campaign_save_enable(void) {enabled=true;}

static void make_icon(uint8_t data[512]) {
    memset(data,0,512);
    for(unsigned y=3;y<29;++y)for(unsigned x=8;x<24;++x) {
        unsigned color=1;
        if(x>=10&&x<22&&y>=6&&y<16)color=2;
        if((x>=11&&x<17&&y>=22&&y<24)||(x>=13&&x<15&&y>=20&&y<26)||
           (x>=19&&x<22&&y>=21&&y<25))color=3;
        data[y*16+x/2]|=(uint8_t)(color<<(x&1?0:4));
    }
}
static campaign_save_status_t write_checkpoint(const checkpoint_t *state,save_progress_t progress) {
    if(!valid(state,progress))return CAMPAIGN_SAVE_INVALID;
    if(!enabled)return CAMPAIGN_SAVE_NO_VMU;
    maple_device_t *dev=maple_enum_type(0,MAPLE_FUNC_MEMCARD);
    if(!dev)return CAMPAIGN_SAVE_NO_VMU;
    uint8_t *payload=malloc(SAVE_HEADER_BYTES+LZ4_compressBound(sizeof(*state)));
    if(!payload)return CAMPAIGN_SAVE_IO_ERROR;
    campaign_save_status_t result=CAMPAIGN_SAVE_IO_ERROR;
    int bytes=LZ4_compress_HC((const char *)state,(char *)payload+SAVE_HEADER_BYTES,sizeof(*state),
                              LZ4_compressBound(sizeof(*state)),LZ4HC_CLEVEL_MAX);
    unsigned compressed=bytes>0&&(size_t)bytes<sizeof(*state);
    if(!compressed) {memcpy(payload+SAVE_HEADER_BYTES,state,sizeof(*state));bytes=sizeof(*state);}
    memcpy(payload,"DOTRSAVE",8);payload[8]=SAVE_VERSION;payload[9]=compressed;
    memset(payload+10,0,SAVE_HEADER_BYTES-10);
    payload[10]=progress.defeated&255;payload[11]=progress.defeated>>8;
    payload[12]=progress.leader;payload[13]=progress.completed_factions;
    payload[14]=progress.duels_since_reincarnation;
    payload[16]=progress.wins&255;payload[17]=progress.wins>>8;
    payload[18]=progress.losses&255;payload[19]=progress.losses>>8;
    uint8_t icon[512];make_icon(icon);
    vmu_pkg_t package={.desc_short="DotRDC",.app_id="DOTRDC",
        .icon_cnt=1,.icon_pal={0,0xfeed,0xfaCA,0xf566},.icon_data=icon,
        .data_len=SAVE_HEADER_BYTES+bytes,.data=payload};
    strcpy(package.desc_long,state->faction?"York Campaign":"Lancaster Campaign");
    uint8_t *media=NULL;int media_size=0;
    if(vmu_pkg_build(&package,&media,&media_size)==0) {
        int write=vmufs_write(dev,filename,media,media_size,VMUFS_OVERWRITE);
        if(write==0||write==-8) {
            printf("DOTR VMU SAVE bytes=%d blocks=%d compressed=%u\n",media_size,(media_size+511)/512,compressed);
            result=CAMPAIGN_SAVE_OK;
        } else if(write==-7)result=CAMPAIGN_SAVE_NO_SPACE;
    }
    free(media);free(payload);return result;
}

campaign_save_status_t campaign_save_write(void) {
    if(!enabled)return CAMPAIGN_SAVE_NO_VMU;
    const campaign_map_t *map=campaign_map_state();
    const dialogue_state_t *dialogue=dialogue_state();
    if(!map->active||(map->flow.phase!=CAMPAIGN_FLOW_ROUTE_READY&&map->flow.phase!=CAMPAIGN_FLOW_END_SAVE)||
       !dialogue->deck_applied||profileZeroSide!=0)return CAMPAIGN_SAVE_INVALID;
    checkpoint_t *state=malloc(sizeof(*state));
    if(!state)return CAMPAIGN_SAVE_IO_ERROR;
    state->faction=map->faction;state->starter_deck=dialogue->selected_deck;
    state->focus=map->focus;state->zoom_steps=map->zoom/32;
    memcpy(state->name,StringBlob,sizeof(state->name));
    memcpy(state->profile,dotr_profiles[0],sizeof(state->profile));
    campaign_save_status_t result=write_checkpoint(state,current_progress(map,dialogue->completed_factions));
    free(state);return result;
}

campaign_save_status_t campaign_save_read(void) {
    free(pending);pending=NULL;
    if(!enabled)return CAMPAIGN_SAVE_NO_VMU;
    maple_device_t *dev=maple_enum_type(0,MAPLE_FUNC_MEMCARD);
    if(!dev)return CAMPAIGN_SAVE_NO_VMU;
    void *data=NULL;int bytes=0;
    int read=vmufs_read(dev,filename,&data,&bytes);
    if(read<0)return read==-2?CAMPAIGN_SAVE_NO_FILE:CAMPAIGN_SAVE_IO_ERROR;
    campaign_save_status_t result=CAMPAIGN_SAVE_INVALID;
    vmu_pkg_t package;
    if(vmu_pkg_parse(data,bytes,&package)<0||strcmp(package.app_id,"DOTRDC")||
       package.data_len<=SAVE_LEGACY_HEADER_BYTES)goto done;
    const u8 *in=package.data;
    unsigned header_bytes=in[8]>=7?SAVE_HEADER_BYTES:SAVE_LEGACY_HEADER_BYTES;
    if(package.data_len<=(int)header_bytes)goto done;
    save_progress_t progress;
    if(!decode_progress(in,&progress))goto done;
    const int length=package.data_len-header_bytes;
    checkpoint_t *candidate=malloc(sizeof(*candidate));
    if(!candidate) {result=CAMPAIGN_SAVE_IO_ERROR;goto done;}
    bool decoded=false;
    if(in[9])decoded=LZ4_decompress_safe((const char *)in+header_bytes,(char *)candidate,length,sizeof(*candidate))==sizeof(*candidate);
    else if(length==sizeof(*candidate)) {memcpy(candidate,in+header_bytes,sizeof(*candidate));decoded=true;}
    if(decoded&&in[8]<3)progress.leader=candidate->faction?11:1;
    if(decoded&&valid(candidate,progress)) {
        pending=candidate;pending_progress=progress;
        result=CAMPAIGN_SAVE_OK;
    }
    else free(candidate);
done:
    free(data);return result;
}
bool campaign_save_resume(void) {
    if(!pending)return false;
    apply_checkpoint(pending,pending_progress);
    free(pending);pending=NULL;return true;
}
bool campaign_save_restore_profile(void) {
    if(!pending)return false;
    restore_profile(pending,pending_progress);
    free(pending);pending=NULL;return true;
}
campaign_save_status_t campaign_save_write_profile(void) {
    campaign_save_status_t result=campaign_save_read();
    if(result!=CAMPAIGN_SAVE_OK)return result;
    /* 0xff98 is the recovered profile's trunk owner/serial identity. */
    if(profileZeroSide!=0||memcmp(pending->name,StringBlob,sizeof(pending->name))||
       memcmp(pending->profile+0xff98,dotr_profiles[0]+0xff98,sizeof(u32)))result=CAMPAIGN_SAVE_INVALID;
    else {
        memcpy(pending->profile,dotr_profiles[0],sizeof(pending->profile));
        pending_progress.duels_since_reincarnation=campaign_deck_reincarnation_count();
        result=write_checkpoint(pending,pending_progress);
    }
    free(pending);pending=NULL;return result;
}
#else
#include "campaign_scene.h"
#include <stdio.h>

void campaign_save_enable(void) {}
campaign_save_status_t campaign_save_write(void) {return CAMPAIGN_SAVE_NO_VMU;}
campaign_save_status_t campaign_save_write_profile(void) {return CAMPAIGN_SAVE_NO_VMU;}
campaign_save_status_t campaign_save_read(void) {return CAMPAIGN_SAVE_NO_VMU;}
bool campaign_save_resume(void) {return false;}
bool campaign_save_restore_profile(void) {return false;}

#define CHECK(x) do {if(!(x)){printf("DOTR CAMPAIGN SAVE TEST FAIL line=%d: %s\n",__LINE__,#x);return 1;}}while(0)
int campaign_save_selftest(void) {
    const u16 name[]={0x123,0x8456};
    dotr_profile_init(1);
    CHECK(dotr_profile_set_name(name,2));
    SzData_SetupFromConstDeck(0,6);
    checkpoint_t state={.starter_deck=6,.zoom_steps=2};
    memcpy(state.name,StringBlob,sizeof(state.name));
    memcpy(state.profile,dotr_profiles[0],sizeof(state.profile));

    u8 header[SAVE_HEADER_BYTES]="DOTRSAVE";
    save_progress_t progress;
    header[8]=1;
    CHECK(decode_progress(header,&progress)&&!progress.defeated&&!progress.completed_factions);
    header[8]=2;header[10]=3;
    CHECK(decode_progress(header,&progress)&&progress.defeated==((1u<<2)|(1u<<8))&&!progress.completed_factions);
    header[8]=3;header[10]=1u<<2;header[12]=2;
    CHECK(decode_progress(header,&progress)&&progress.defeated==(1u<<2)&&progress.leader==2&&!progress.completed_factions);

    const dialogue_state_t *w=dialogue_state();
    const campaign_map_t *map=campaign_map_state();
    for(unsigned faction=0;faction<2;++faction) {
        unsigned defeated=faction?0:CAMPAIGN_LANCASTER_PROGRESS;
        state.faction=faction;state.focus=faction?12:11;
        header[8]=faction?5:4;header[10]=defeated&255;header[11]=defeated>>8;
        header[12]=11;header[13]=faction?2:0;
        CHECK(decode_progress(header,&progress)&&valid(&state,progress));
        CHECK(progress.completed_factions==(1u<<faction));

        /* Seed the prior map and different player data to exercise full restoration. */
        campaign_map_restore(faction,state.focus,0);
        dotr_profile_init(2);
        apply_checkpoint(&state,progress);
        CHECK(opening_state()->complete&&!map->active&&campaign_scene()->camera_mode==3);
        CHECK(w->phase==DIALOGUE_TALK&&w->scene==10090&&w->talkPage==1);
        for(unsigned frame=0;frame<2000&&w->phase==DIALOGUE_TALK;++frame)
            opening_act(w->talkStep==4?DOTR_CONFIRM:0,w->talkStep==4?DOTR_CONFIRM:0);
        CHECK(w->phase==DIALOGUE_FACTION&&w->choice==faction&&!w->route_selected);
        opening_act(DOTR_UP|DOTR_START,DOTR_UP|DOTR_START);opening_act(DOTR_DOWN|DOTR_START,DOTR_DOWN|DOTR_START);
        CHECK(w->phase==DIALOGUE_FACTION&&w->choice==faction&&!w->route_selected);
        opening_act(DOTR_START,DOTR_START);
        CHECK(w->route_selected&&w->faction==(faction^1)&&w->scene==(faction?11000:12000));
        CHECK(w->deck_applied&&w->selected_deck==6&&w->length==2&&w->name[0]==0x123&&w->name[1]==0x456);
        CHECK(!memcmp(StringBlob,state.name,sizeof(state.name)));
        CHECK(!memcmp(dotr_profiles[0],state.profile,sizeof(state.profile)));

        /* A new checkpoint on the second route keeps the earlier clear. */
        state.faction=w->faction;state.focus=faction?2:12;
        campaign_map_restore(state.faction,state.focus,64);
        progress=current_progress(map,w->completed_factions);
        CHECK(valid(&state,progress)&&progress.completed_factions==(1u<<faction));
        apply_checkpoint(&state,progress);
        CHECK(map->active&&map->faction==state.faction&&map->focus==state.focus&&map->zoom==64);
        CHECK(w->phase==DIALOGUE_NEXT&&w->completed_factions==(1u<<faction));
    }
    CHECK(!valid(&state,(save_progress_t){.leader=1,.completed_factions=1}));
    header[13]=4;
    CHECK(!decode_progress(header,&progress));
    state.focus=11;
    progress=(save_progress_t){CAMPAIGN_LANCASTER_PROGRESS,11,SAVE_BOTH_FACTIONS,4,12,3};
    CHECK(valid(&state,progress));
    apply_checkpoint(&state,progress);
    CHECK(map->active&&w->phase==DIALOGUE_NEXT&&w->completed_factions==SAVE_BOTH_FACTIONS);
    CHECK(campaign_deck_reincarnation_count()==4);
    CHECK(map->wins==12&&map->losses==3);
    state.faction=1;
    header[8]=SAVE_VERSION;header[9]=1;header[11]=0;header[13]=1;
    for(unsigned victories=0;victories<=3;++victories) {
        state.focus=CAMPAIGN_YORK_FIRST+(victories<3?victories:2);
        header[10]=(1u<<victories)-1;
        header[12]=CAMPAIGN_STONEHENGE+victories;
        CHECK(decode_progress(header,&progress)&&valid(&state,progress));
        apply_checkpoint(&state,progress);
        if(victories==3)state.focus=CAMPAIGN_YORK_DOCK;
        CHECK(map->active&&map->faction==1&&map->focus==state.focus&&map->flow.to==state.focus);
        CHECK(map->flow.selectable==(1u<<state.focus)&&map->flow.defeated==header[10]);
        CHECK(map->flow.leader_place==header[12]&&w->completed_factions==1);
    }
    static const uint8_t york_checkpoints[][3]={
        {7,CAMPAIGN_YORK_DOCK,CAMPAIGN_YORK_MAI},
        {7,CAMPAIGN_YORK_MAKO,CAMPAIGN_YORK_MAKO},
        {15,CAMPAIGN_YORK_JOEY,CAMPAIGN_YORK_BOULOGNE},
        {15,CAMPAIGN_YORK_JOEY,CAMPAIGN_YORK_JOEY},
        {31,CAMPAIGN_YORK_JOEY,CAMPAIGN_YORK_JOEY}
    };
    for(unsigned i=0;i<sizeof(york_checkpoints)/sizeof(*york_checkpoints);++i) {
        header[10]=york_checkpoints[i][0];
        state.focus=york_checkpoints[i][1];header[12]=york_checkpoints[i][2];
        CHECK(decode_progress(header,&progress)&&valid(&state,progress));
        apply_checkpoint(&state,progress);
        CHECK(map->focus==state.focus&&map->flow.to==state.focus);
        CHECK(map->flow.selectable==(1u<<state.focus)&&map->flow.defeated==header[10]);
        CHECK(map->flow.leader_place==header[12]);
    }
    state.focus=CAMPAIGN_YORK_MAKO;header[10]=3;header[12]=CAMPAIGN_YORK_MAKO;
    CHECK(decode_progress(header,&progress)&&!valid(&state,progress));
    header[10]=5;
    CHECK(decode_progress(header,&progress)&&!valid(&state,progress));
    header[16]=12;header[18]=3;
    CHECK(decode_progress(header,&progress)&&progress.wins==12&&progress.losses==3);
    dialogue_init();
    CHECK(!w->completed_factions);
    puts("DOTR CAMPAIGN SAVE PASS: legacy headers, both allegiance locks, profile carryover, second-route and both-cleared checkpoints");
    return 0;
}
#endif
