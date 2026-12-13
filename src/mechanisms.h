#pragma once
#include "game.h"
#include "circuit.h"

enum { MECHANISM_COUNT = 10 };
extern const char *piston_names[4], *piston_hints[4];
extern const Id piston_materials[4];
void piston_lab(Game *g, int index);
extern const char *sorter_names[3], *sorter_hints[3];
extern const Id sorter_materials[3];
void sorter_lab(Game *g, int index);
extern const char *loom_names[3], *loom_hints[3];
extern const Id loom_materials[3];
void loom_lab(Game *g, int index);
