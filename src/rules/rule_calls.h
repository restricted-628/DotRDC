#ifndef DOTR_RULE_CALLS_H
#define DOTR_RULE_CALLS_H
/* Keep matching-only caller declarations on the EE build. */
#ifdef DOTR_DREAMCAST
#define RULE_PS2_DECL(decl)
#define RULE_ADDRESS(ptr) ((s32)(ptr))
#define RULE_STORAGE(ptr) ((void *)(ptr))
#define rule_destroy_done(request,state,unused) ((void)(unused),Ta_IsFinishDestEfc(request,state))
#define rule_object_side(unused) ((void)(unused),TaUtil_GetObjSideNum())
#else
#define RULE_PS2_DECL(decl) decl
#define RULE_ADDRESS(ptr) (ptr)
#define RULE_STORAGE(ptr) (ptr)
#define rule_destroy_done Ta_IsFinishDestEfc
#define rule_object_side TaUtil_GetObjSideNum
#endif
#endif
