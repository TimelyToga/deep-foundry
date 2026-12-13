#pragma once
#include "draw.h"

// Progress fills the hull from stern to bow. Flight runs from release to jump.
void draw_drydock(Canvas *c, Rect r, int type, int hull, int serial, double time, double progress, double flight);
