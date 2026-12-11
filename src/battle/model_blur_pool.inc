/* Slot zero is scratch during drawing. Entries 1..31 own copies of the
 * model pose and colours; neither caller colour address survives admission. */
_Alignas(16) Slot_001EDFD0 motionBlurs[32];

static void reset_model_blurs(void) {
    for (unsigned i = 0; i < 32; ++i)
        motionBlurs[i].index = -1;
}

s32 SzModel_ReqMotionBlur(s32 index, s16 duration, s32 mode, void *first, void *last, s32 alternate) {
    if ((unsigned)index >= 84)
        return 0;
    View_001EDFD0 *model = (void *)modelSlots[index];
    if (!model || (model->kind != 4 && model->kind != 5))
        return 0;
    for (unsigned i = 1; i < 32; ++i) {
        Slot_001EDFD0 *slot = &motionBlurs[i];
        if (slot->index >= 0)
            continue;
        for (unsigned j = 0; j < 2; ++j) {
            slot->pos[j] = model->pos[j];
            slot->level[j] = model->level[j];
        }
        RhMem_CopyMemory16(slot, model, 4);
        if (first)
            __builtin_memcpy(&slot->color, first, sizeof(slot->color));
        else {
            slot->color = model->color;
            slot->target.a = 0x80;
        }
        if (last)
            __builtin_memcpy(&slot->target, last, sizeof(slot->target));
        else {
            slot->target = model->color;
            slot->target.a = 0;
        }
        slot->style = mode < 0 ? model->style : mode;
        slot->duration = (u16)duration;
        slot->timer = 0;
        slot->alternate = alternate & 1;
        slot->index = index;
        return 1;
    }
    return 0;
}

void SzModel_CancelMotionBlur(s32 index) {
    for (unsigned i = 1; i < 32; ++i) {
        Slot_001EDFD0 *slot = &motionBlurs[i];
        if (slot->index >= 0 && (index < 0 || slot->index == index))
            slot->index = -1;
    }
}

static u8 model_blur_component(u8 start, u8 end, u16 duration, u16 timer) {
    s32 sum = start * ((s32)duration - timer) + end * timer;
    /* All four original signed DIVs are unchecked. EE LO for division
     * by zero is -1 for a nonnegative dividend, +1 for a negative one. */
    return duration ? sum / duration : (sum < 0 ? 1 : 255);
}
