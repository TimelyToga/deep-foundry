#pragma once
#include "draw.h"

// back selects the far half. The star is drawn between halves.
void helios_band(Canvas *c,int x,int y,int radius,double time,int installed,int highlight,bool online,bool back);
void helios_star(Canvas *c,Rect r,double time,int installed,int highlight,float progress);
