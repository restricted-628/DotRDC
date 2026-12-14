/* Native counterpart of the stage's model placements. The game owns the
 * stage clock and lighting. No packet addresses cross into the renderer. */
typedef struct {
    dotr_stage_visit_t visit;
    void *context;
} StageSink;

static int stage_emit(StageSink sink, dotr_stage_draw_t draw) {
    int rc = sink.visit(sink.context, &draw);
    return rc > 0 ? -EIO : rc;
}

int dotr_battle_actor_slots(int slots[2]) {
    if(!slots) return -EINVAL;
    int visible[2] = {-1,-1};
    for(int side=0; side<2; ++side) {
        int unit = battleStateWords[side];
        if(unit < 0) continue;
        const Unit *card = (const Unit *)SzDuel_GetUnit(unit >> 8, unit & 255);
        if(!card) continue;
        int slot = card->modelId;
        if(!SzModel_IsModelDisp(slot)) continue;
        if(slot < 20 || slot > 31) return -ESTALE;
        if(side && visible[0] == slot) return -ESTALE;
        visible[side] = slot;
    }
    slots[0] = visible[0];
    slots[1] = visible[1];
    return 0;
}

static int stage_shadows(StageSink sink, float plane, float distance) {
    dotr_stage_draw_t shadow = {.kind=DOTR_STAGE_SHADOW, .slot=7,
                                .plane=plane, .distance=distance};
    int rc = stage_emit(sink, shadow);
    for(int side=0; !rc && side<2; ++side) {
        int unit = battleStateWords[side];
        if(unit < 0) continue;
        const u8 *card = (const u8 *)SzDuel_GetUnit(unit >> 8, unit & 255);
        if(!card) continue;
        shadow.slot = card[0x46];
        rc = stage_emit(sink, shadow);
    }
    return rc;
}

static int stage_sea(StageSink sink, int slot, int kind) {
    typedef struct {
        float position[4], x, y;
        int phase, reserved;
    } WaterPart;
    extern const WaterPart *apLocData[];
    extern u8 abLocDataMax[];
    extern int D_002922A0[4];
    dotr_stage_draw_t draw = {.slot=slot};
    if(kind < 5 || kind > 8) {
        int rc = stage_emit(sink, draw);
        if(rc || kind) return rc;
        return stage_emit(sink, (dotr_stage_draw_t){.kind=DOTR_STAGE_MIRROR,.slot=15});
    }
    int count = SzModel_GetAnimFrameMax(slot, -1);
    if(count <= 0) return -ENODATA;
    int base = (int)SzModel_GetAnimFrame(slot);
    int index = kind-5, rc = 0;
    for(int i=0; !rc && i<abLocDataMax[index]; ++i) {
        const WaterPart *part = &apLocData[index][i];
        int rot[3] = {(int)(32768.0f*part->x/180.0f), (int)(32768.0f*part->y/180.0f),
                      D_002922A0[2]};
        draw.position = part->position;
        draw.rotation = rot;
        if(!SzModel_SetAnimFrame(slot, (float)((base+part->phase)%count))) {
            rc = -ENODATA;
            break;
        }
        rc = stage_emit(sink, draw);
    }
    /* The source restores the integral base, including after the last part. */
    if(!SzModel_SetAnimFrame(slot, (float)base)) return -ENODATA;
    return rc;
}

static int stage_arena(StageSink sink, int slot, int kind) {
    extern float D_002922B0[4];
    extern int D_002922C0[4], D_002922D0[4], D_002922E0[4], D_002922F0[4], D_00292300[4];
    const float *scale = D_002922B0;
    dotr_stage_draw_t draw = {.slot=slot, .scale=scale};
    if(kind==1 || kind==3) {
        const int *start = kind==1 ? D_002922C0 : D_002922D0;
        int rot[3] = {start[0],start[1],start[2]};
        draw.rotation = rot;
        int count = kind==1 ? 4 : 2;
        for(int i=0; i<count; ++i) {
            int rc = stage_emit(sink, draw);
            if(rc) return rc;
            rot[1] += 65536/count;
        }
        return 0;
    }
    if(kind==5 || kind==6) {
        float p[4];
        SzModel_GetPos(slot,p);
        draw.position = p;
        const float radius = kind==5 ? 275.0f : 425.0f;
        for(int corner=0; corner<4; ++corner) {
            float sx = corner&1 ? 1.0f : -1.0f, sz = corner&2 ? 1.0f : -1.0f;
            float x = radius*sx, z = radius*sz;
            draw.rotation = kind==5 ? D_002922E0 : D_002922F0;
            p[0] = x*scale[0];
            p[2] = z*scale[2];
            int rc = stage_emit(sink,draw);
            if(rc) return rc;
            if(kind==6) draw.rotation = NULL;
            for(int j=1; j<=(kind==5 ? 1 : 3); ++j) {
                p[0] = (x-100.0f*j*sx)*scale[0];
                p[2] = z*scale[2];
                if((rc=stage_emit(sink,draw))) return rc;
                p[0] = x*scale[0];
                p[2] = (z-100.0f*j*sz)*scale[2];
                if((rc=stage_emit(sink,draw))) return rc;
            }
        }
        return 0;
    }
    draw.rotation = D_00292300;
    int rc = stage_emit(sink,draw);
    return !rc && !kind ? stage_shadows(sink,-13.5f,400.0f) : rc;
}

int dotr_battle_capture_stage(dotr_stage_visit_t visit, void *context) {
    extern s32 battleLoadedStage;
    StageSink sink = {visit,context};
    if(!visit) return -EINVAL;
    if(!SzModel_GetDrawFlag(8)) return 0;
    if((unsigned)battleLoadedStage>=10) return -ERANGE;
    advance_stage();
    for(int slot=8; slot<20; ++slot) {
        int kind = SzModel_GetModelNo(slot)%100;
        if(!SzModel_IsModelDisp(slot)) continue;
        dotr_stage_draw_t draw = {.slot=slot};
        int rc;
        switch(battleLoadedStage) {
        case 4:
            rc = stage_sea(sink,slot,kind);
            break;
        case 7:
            rc = stage_arena(sink,slot,kind);
            break;
        default:
            rc = stage_emit(sink,draw);
            if(!rc && battleLoadedStage==1 && kind<9) {
                int rot[4];
                SzModel_GetRot(slot,rot);
                rot[1] = 0x8000;
                draw.rotation = rot;
                rc = stage_emit(sink,draw);
            }
            if(!rc && battleLoadedStage==3 && !kind)
                rc = stage_shadows(sink,-25.0f,800.0f);
            break;
        }
        if(rc) return rc;
    }
    return SzModel_IsModelDisp(7) ? stage_emit(sink,(dotr_stage_draw_t){.slot=7}) : 0;
}
