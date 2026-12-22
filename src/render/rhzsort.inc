/* Starts a depth-sorted polygon list at `list` with room for `count`. */
void RhZSort_Start(s32 list, s32 count) {
    zSortList = list;
    D_0032F784 = count;
    D_0032F78C = count;
    D_0032F788 = 1;
}

/* Sorts and sends the depth-sorted polygon list. */
void RhZSort_Finish(void) {
    RhBase_SetVifPacketArea(RhZSort_Finish_Pipe(RhBase_GetVifPacketArea()));
}

typedef struct {
    s32 key;
    s32 value;
} Record_00213FC0;

typedef struct {
    s32 *output;
    Record_00213FC0 *end;
    s32 ready;
    Record_00213FC0 *begin;
} State_00213FC0;

/* Sorts the depth-sorted polygon list and writes it into the packet. */
#ifdef DOTR_DREAMCAST
static s32 dotr_z_compare(u8 *a,u8 *b) { return lRhZSort_ZCompare((s32 *)a,(s32 *)b); }
#endif
s32 RhZSort_Finish_Pipe(s32 packet) {
    State_00213FC0 *state = (State_00213FC0 *)&zSortList;
    s32 *output = (s32 *)packet;
    Record_00213FC0 *record;

    if (D_0032F78C == D_0032F784) {
        return packet;
    }

#ifdef DOTR_DREAMCAST
    RhMath_HeapSortStruct((u8 *)state->begin,state->end-state->begin,8,dotr_z_compare);
#else
    RhMath_HeapSortStruct(state->begin, state->end - state->begin, 8, lRhZSort_ZCompare);
#endif
    for (record = state->begin; record < state->end; record++) {
        output[0] = 0x50000000;
        output[1] = record->value;
        output[2] = 0;
        output[3] = 0;
        output += 4;
    }

    state->output = output;
    state->begin = state->end;
    state->ready = 1;
    return (s32)output;
}

/* Compares two polygons by depth. */
s32 lRhZSort_ZCompare(s32 *a, s32 *b) {
    return *a - *b;
}
