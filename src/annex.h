#pragma once
#include "game.h"

enum { ANNEX_COUNT=10 };
extern const char *annex_names[ANNEX_COUNT], *annex_hints[ANNEX_COUNT];
extern const Id annex_materials[ANNEX_COUNT];
void annex(Game *g,int n);
