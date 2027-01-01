#ifndef DOTR_MODEL_GAIN_H
#define DOTR_MODEL_GAIN_H

/* Update all live slots of the indicated model kinds in one pass. */
enum {
    DOTR_STAGE_KINDS = (1u << 0) | (1u << 1) | (1u << 8),
    DOTR_ACTOR_KINDS = (1u << 4) | (1u << 5)
};
void dotr_szmodel_set_group_gain(unsigned kinds, float gain);

#endif
