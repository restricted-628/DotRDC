#ifndef DOTR_MODEL_FRAME_H
#define DOTR_MODEL_FRAME_H

/* Resume after each load: it can change the bookings of later slots. */
int dotr_szmodel_next_pending(int first);

/* Ordinary face-down placements keep their original Preset until needed.
 * Only tutorial waits and battle callers request actors before the flip. */
struct Unit;
int dotr_szmodel_board_wanted(int slot, const struct Unit *unit);
void dotr_szmodel_request_board_actor(int slot);

/* Run once at the existing ModeAct motion boundary, never during replay. */
void dotr_szmodel_advance_all(void);

/* Only effects that set a model order hint need it reset for a new draw. */
void dotr_szmodel_clear_order_hints(void);

#endif
