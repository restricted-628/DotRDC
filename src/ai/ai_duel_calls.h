#ifndef DOTR_AI_DUEL_CALLS_H
#define DOTR_AI_DUEL_CALLS_H
/* The matching build links alternate caller-local declarations by retail
 * address. Native calls use the definition's ABI, never the EE address. */
#ifdef DOTR_DREAMCAST
#define AI_BIND(ee,native) native
static inline void *ai_unit_address(s32 side, s32 id) {
    return AI_PTR(SzDuel_GetUnit(side,id));
}
static inline s32 ai_enc_score_word(s32 card) {
    return (s32)TaEnc_GetEncScore(card);
}
static inline s32 ai_seto_open(s32 side, s32 id, s32 unused) {
    (void)unused; return TaLogicCom_Seto_IsOpenUnit(side,id);
}
static inline u8 ai_mai_active(s32 side, s32 x, s32 z) {
    (void)side; (void)x; (void)z; return (u8)TaLogic013_IsActiveMode();
}
static inline s32 ai_empty_exodia(s32 side) {
    (void)side; return TaLogic017_GetEmptyExzPiece();
}
static inline s32 ai_empty_trap(s32 side) {
    (void)side; return TaLogic017_GetEmptyTrapPiece();
}
static inline s32 ai_joey_next(void *player, s32 side, void *task) {
    return TaLogic_Joey_GetNextActiveUnit(player,side,AI_WORD(task));
}
static inline s32 ai_joey_summon(s32 pos, s32 side, void *task) {
    return TaLogic_Joey_GetMinimumTask_Summon(pos,side,AI_WORD(task));
}
static inline s32 ai_joey_run(void *unit, s32 side, void *task, u8 first) {
    return TaLogic_Joey_GetMinimumTask_RunMission(unit,side,task,first);
}
static inline s32 ai_joey_attack(void *unit, s32 side, void *task, u8 first) {
    return TaLogic_Joey_GetMinimumTask_AtkMission(unit,side,task,first);
}
static inline s32 ai_joey_search(void *order, s32 tree, s32 info, s32 x, s32 z,
        s32 side, s32 dist, s32 warn, void *cells, u16 count, u16 *size,
        u16 *nodes, u8 chase, void *ignore) {
    return TaLogic015_GetNearUnit(AI_WORD(order),tree,info,x,z,side,dist,warn,
        AI_WORD(cells),count,AI_WORD(size),AI_WORD(nodes),chase,AI_WORD(ignore));
}
static inline void *ai_near_tree(void *tree, void *info, s32 x, s32 z,
        s32 side, u8 chase, s32 view, s32 warn, void *list, u16 *count,
        u16 *size, u16 *nodes, u16 *ignore) {
    return AI_PTR(TaLogic_GetNearUnitL2(AI_WORD(tree),AI_WORD(info),x,z,side,
        chase,view,warn,AI_WORD(list),AI_WORD(count),AI_WORD(size),AI_WORD(nodes),AI_WORD(ignore)));
}
static inline s32 ai_can_win(void *info, s32 id, s32 warn, s32 x, s32 z, s32 view) {
    return TaLogic_IsUnitWin4(AI_WORD(info),id,warn,x,z,view);
}
static inline s32 ai_route_cost(s32 info, void *cells, s32 x, s32 z,
        s32 gx, s32 gz, s16 id, u8 abort) {
    return TaLogic_GetRoot2(info,AI_WORD(cells),x,z,gx,gz,id,abort);
}
static inline s32 ai_route_from_unit(void *info, void *cells, s32 x, s32 z,
        s32 gx, s32 gz, u16 id, s32 abort) {
    return ai_route_cost(AI_WORD(info),cells,x,z,gx,gz,(s16)id,(u8)abort);
}
static inline s32 ai_invade_cost(void *info, void *cells, s32 x, s32 z,
        s32 gx, s32 gz, s32 id, s32 view, u8 abort, u16 warn) {
    return TaLogic_GetInvadeRoot2(AI_WORD(info),AI_WORD(cells),x,z,gx,gz,id,view,abort,warn);
}
#else
#define AI_BIND(ee,native) ee
#endif
#endif
