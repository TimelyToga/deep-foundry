#pragma once
#include "draw.h"
#include "belt_world.h"

// Screen in world pixels. Draw before particles, terrain and buildings.
void belt_sky(Canvas *c,Pos left,Pos top,uint32_t seed,double seconds,int completed_mask);
