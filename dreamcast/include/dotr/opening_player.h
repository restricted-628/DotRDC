#ifndef DOTR_OPENING_PLAYER_H
#define DOTR_OPENING_PLAYER_H

#include <stdbool.h>

bool opening_player_init(const char *path);
bool opening_player_tick(void);
void opening_player_shutdown(void);

#endif
