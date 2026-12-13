#pragma once
#include "game.h"

// Stored as hundredths of one powered tick. Both ends must recharge after a ride.
#define LIFT_CHARGE 36000
bool lift_in_range(const Game *g,int i);
bool lift_linked(const Game *g,int i);
int lift_nearest(const Game *g);
int lift_capacity(const Building *b);
const char *lift_block(Game *g,int from,int to);
bool lift_ride(Game *g,int from,int to);
