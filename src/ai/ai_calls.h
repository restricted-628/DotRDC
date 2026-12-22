#ifndef DOTR_AI_CALLS_H
#define DOTR_AI_CALLS_H
/* Each read-only walk gets its own bound. Building a new list (even in
 * the same array) must always take a fresh count of occupied slots. */
#ifdef DOTR_DREAMCAST
#define AI_SNAPSHOT_UNITS(list) const s32 unitLimit = TaLogic_GetUnitCtlLstLen(list)
s32 dotr_ai_spell_play(s32 side, u8 *combo, void *info, s32 mode);
s32 dotr_ai_open_move(s32 side, s32 id, s32 x, s32 z, s32 gx, s32 gz);
s32 dotr_ai_special_combo(s32 side, void *combo, void *info, s32 score);
#define AI_UNIT_LIMIT(list) unitLimit
#define AI_FOR_UNITS(i, first, list) \
    for (s32 unitLimit = ((i) = (first), TaLogic_GetUnitCtlLstLen(list)); (i) < unitLimit; ++(i))
#else
#define AI_SNAPSHOT_UNITS(list)
#define AI_UNIT_LIMIT(list) TaLogic_GetUnitCtlLstLen(list)
#define AI_FOR_UNITS(i, first, list) for (i = first; i < TaLogic_GetUnitCtlLstLen(list); i++)
#endif

/* Recovered local declarations are for the original MW caller. On SH-4
 * use the resident definition's signature; these adapters describe cases
 * where an incoming EE argument register was not read by the callee. */
#ifdef DOTR_DREAMCAST
_Static_assert(sizeof(void *) == sizeof(s32), "AI address carriers require 32-bit pointers");
#define AI_WORD(address) ((s32)(address))
#define AI_PTR(word) ((void *)(u32)(word))
#define AI_CARD_NO(side,id) SzDuel_GetUnitCardNo((side),(id))
#define AI_PLAYER(tasks,ctl) (ctl)
#define AI_BYTES(object) ((u8 *)(object))
#define AI_DEF_STYLE(s,id,goal,def,view) TaLogic_IsDefStyleUnit((s),(id),(goal),(u8)(def),(view))
#define AI_RUN_PASS(s,id,x,z,gx,gz,record,foot) TaLogic_IsRunPassRoot((s),(id),(x),(z),(gx),(gz),(record),(u8)(foot))
#define ai_cap GetCap
#define ai_field SzDuel_GetField
#define AI_OPEN_TWO(fn,side,id,unused) ((void)(unused), fn((side),(id)))
#define AI_ONE_INPUT(fn,arg,unused) ((void)(unused), fn(arg))
#define AI_RECORD_VIEW(view,original) (original)
_Static_assert(sizeof(UnitTask)==16 && __builtin_offsetof(UnitTask,ownerId)==0 &&
               __builtin_offsetof(UnitTask,goal)==8 && __alignof__(UnitTask)>=4,
               "controller task layout");
#define AI_TASK_ID(task) (&(task)->ownerId)
#define AI_TASK_WORDS(task) ((u32 *)(task))
#define AI_TASK_VIEW(task) ((UnitTask *)(void *)(task))
#define AI_ENCHANT_SCORE(side,node) TaLogic_GetEnchantQue2((side),(node))
#define ai_queue_from_task TaLogic_GetInputQueFromMinimumTask
#define AI_RETURN_RESULT(call) return (call)
#define AI_PS2_DECL(decl)
#define ai_init_ignore(scratch) ((void)(scratch), TaLogic_InitIgnoreLst())
#define ai_manawyddan_warning(side) ((void)(side), TaLogic_Manawyddan_GetWarnHideLvl())
#define ai_manawyddan2_warning(side) ((void)(side), TaLogic_Manawyddan2_GetWarnHideLvl())
#else
#define AI_WORD(address) (address)
#define AI_PTR(word) (word)
#define AI_CARD_NO(side,id) SzDuel_GetUnitCardNo()
#define AI_PLAYER(tasks,ctl) (tasks)
#define AI_BYTES(object) (object)
#define AI_DEF_STYLE TaLogic_IsDefStyleUnit
#define AI_RUN_PASS TaLogic_IsRunPassRoot
#define ai_cap func_00250860
#define ai_field func_001E22B0
#define AI_OPEN_TWO(fn,side,id,extra) fn((side),(id),(extra))
#define AI_ONE_INPUT(fn,arg,extra) fn((arg),(extra))
#define AI_RECORD_VIEW(view,original) (view)
#define AI_TASK_ID(task) (task)
#define AI_TASK_WORDS(task) (task)
#define AI_TASK_VIEW(task) (task)
#define AI_ENCHANT_SCORE(side,node) TaLogic_GetEnchantQue2((side),(node),0,0)
#define ai_queue_from_task TaLogic_GetInputQueFromMinimumTask_b
#define AI_RETURN_RESULT(call) do { call; return; } while (0)
#define AI_PS2_DECL(decl) decl
#define ai_init_ignore TaLogic_InitIgnoreLst
#define ai_manawyddan_warning TaLogic_Manawyddan_GetWarnHideLvl
#define ai_manawyddan2_warning TaLogic_Manawyddan2_GetWarnHideLvl
#endif
#endif
