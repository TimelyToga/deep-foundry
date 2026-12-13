#pragma once
#include "draw.h"
#include "lands.h"

// Draw into the cell canvas, before placing terrain and structures.
void land_sky(Canvas *c, Pos left, Pos top, uint32_t seed, int k, Point site, double time,
              bool restored);
