#pragma once
#include "game.h"

enum { WORKSHOP_COUNT=10 };
extern const char *workshop_names[WORKSHOP_COUNT], *workshop_hints[WORKSHOP_COUNT];
extern const Id workshop_materials[WORKSHOP_COUNT];
void workshop(Game *g,int index);
