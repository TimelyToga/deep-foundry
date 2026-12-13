#pragma once
#include "game.h"

void tick_freight(Game *g);
bool freight_enabled(Game *g);
int freight_waiting(Game *g,Id item);
const char *freight_status(Game *g);
void set_freight(Game *g,bool enabled);
