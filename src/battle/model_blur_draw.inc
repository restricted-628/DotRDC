/* Draws the motion blur trails of model `index` (-1: all) from their saved poses. */
s32 SzModel_DrawMotionBlur_Pipe(s32 packet, s32 modelIndex) {
#ifndef DOTR_DREAMCAST
    extern Slot_001EDFD0 motionBlurs_2;
    extern Slot_001EDFD0 D_0031BA90;
#endif
    extern s32 motionBlurMode;
#ifndef DOTR_DREAMCAST
    extern s32 SzModel_ExSort_Pipe();
#endif
    Slot_001EDFD0 *scratch;
    s32 ready;
    s32 remaining;
    View_001EDFD0 *obj;
    Slot_001EDFD0 *slot;
    s32 i;

#ifdef DOTR_DREAMCAST
    scratch = &motionBlurs[0];
#else
    scratch = &motionBlurs_2;
#endif
    ready = 0;
    motionBlurMode = (modelIndex < 0) ? 2 : 1;
    remaining = 31;
#ifdef DOTR_DREAMCAST
    slot = &motionBlurs[31];
#else
    slot = &D_0031BA90;
#endif
    do {
        if (slot->index >= 0 && (modelIndex < 0 || slot->index == modelIndex)) {
            if (SzModel_IsModelDisp(slot->index) == 0) {
                slot->index = -1;
            } else {
                obj = (View_001EDFD0 *)modelSlots[slot->index];
                if (obj == NULL) {
                    goto next;
                }
                if (modelIndex < 0) {
                    if (!slot->alternate) {
                        goto next;
                    }
                } else if (slot->alternate) {
                    goto next;
                }
                {
                    if (!ready) {
                        SzModel_SetDrawCache(0);
                        ready = 1;
                    }
                    for (i = 0; i < 2; i++) {
                        scratch->pos[i] = obj->pos[i];
                        scratch->level[i] = obj->level[i];
                    }
                    RhMem_CopyMemory16(scratch, obj, 4);
                    scratch->color = obj->color;
                    scratch->style = obj->style;
                    for (i = 0; i < 2; i++) {
                        obj->pos[i] = slot->pos[i];
                        obj->level[i] = slot->level[i];
                    }
                    RhMem_CopyMemory16(obj, slot, 4);
#ifdef DOTR_DREAMCAST
                    obj->color.b = model_blur_component(slot->color.b, slot->target.b, slot->duration, slot->timer);
                    obj->color.g = model_blur_component(slot->color.g, slot->target.g, slot->duration, slot->timer);
                    obj->color.r = model_blur_component(slot->color.r, slot->target.r, slot->duration, slot->timer);
                    obj->color.a = model_blur_component(slot->color.a, slot->target.a, slot->duration, slot->timer);
#else
                    obj->color.b = (slot->color.b * (slot->duration - slot->timer) + slot->target.b * slot->timer) /
                                   slot->duration;
                    obj->color.g = (slot->color.g * (slot->duration - slot->timer) + slot->target.g * slot->timer) /
                                   slot->duration;
                    obj->color.r = (slot->color.r * (slot->duration - slot->timer) + slot->target.r * slot->timer) /
                                   slot->duration;
                    obj->color.a = (slot->color.a * (slot->duration - slot->timer) + slot->target.a * slot->timer) /
                                   slot->duration;
#endif
                    obj->style = slot->style;
                    if (slot->alternate) {
                        packet = SzModel_ExSort_Pipe(packet, slot->index, 0, 0, 0, 0, 0x80FFFFF5);
                    } else {
                        packet = SzModel_Draw_Pipe(packet, slot->index, 0, 0, 0, 0, 0x80FFFFF5);
                    }
                    for (i = 0; i < 2; i++) {
                        obj->pos[i] = scratch->pos[i];
                        obj->level[i] = scratch->level[i];
                    }
                    RhMem_CopyMemory16(obj, scratch, 4);
                    obj->color = scratch->color;
                    obj->style = scratch->style;
                    if (++slot->timer >= slot->duration) {
                        slot->index = -1;
                    }
                }
            }
        }
    next:
        remaining--;
        slot--;
    } while (remaining > 0);
    if (ready) {
        SzModel_SetDrawCache(0);
    }
    motionBlurMode = 0;
    return packet;
}
