#ifndef DOTR_BATTLE_ARC_H
#define DOTR_BATTLE_ARC_H

/* Synchronous: work belongs to the member, tables to its current image. */
void dotr_arc_pool(void *work,int count);
void dotr_arc_smoke(void *work,int count);
int dotr_arc_fade(void *work);
void dotr_arc_bolt(void *work,int count,const void *table);
void dotr_arc_spark(void *work,int count);
void dotr_arc_column(void *work,int count);
void dotr_arc_spiral(void *work,int count,const void *table);
void dotr_arc_ring(void *work,int count,const void *table);
void dotr_arc_core(void *work,int count,const void *table);
void dotr_arc_needle(void *work,int count,const void *table);
void dotr_arc_ribbon(void *work,int count,const void *table);
void dotr_arc_blade(void *work,int count,const void *table,const void *line,const void *tip);

#endif
