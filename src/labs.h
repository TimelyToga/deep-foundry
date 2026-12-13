#pragma once
#include "annex.h"
#include "workshop.h"
#include "mechanisms.h"
enum { LAB_COUNT = 10 + ANNEX_COUNT + WORKSHOP_COUNT + MECHANISM_COUNT };
const char *lab_title(int index);
const char *lab_note(int index);
int lab_terrain(int index);
Id lab_brush(int index);
extern const char *lab_names[8];
extern const Id lab_materials[8];
extern const char *lab_hints[8];
void lab(Game *g,int index);
