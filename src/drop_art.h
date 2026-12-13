#pragma once
#include "draw.h"

// Time is in seconds. Reduced motion holds the load above the landing pad.
void draw_drop(Canvas *c, Rect r, int site, bool fusion, double time, bool reduced);
