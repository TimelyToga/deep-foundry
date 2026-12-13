#pragma once
#include "port.h"
#include "lift.h"

enum { CONVOY_MAX=8 };
int convoy_limit(const Game *g,int t);
bool convoy_set(Game *g,int t,int n);
int convoy_total(const Game *g);
const char *convoy_block(const Game *g);
bool convoy_start(Game *g);
void convoy_pause(Game *g);
const char *convoy_status(Game *g);
int convoy_lift(const Game *g);
void convoy_bill(const Game *g,int t,int count,Stack bill[4],int cuts[2]);
void convoy_tick(Game *g);
bool convoy_valid(const Game *g);
