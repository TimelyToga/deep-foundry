#pragma once
#include "draw.h"

// Draw inside the current clip. Time in seconds, progress in [0, 1].
void globe_art(Canvas *c, Rect r, int k, Pos system, double time, int completed, double progress);
