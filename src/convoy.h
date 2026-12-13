#pragma once
#include "port.h"
#include "lift.h"

enum { CONVOY_MAX=8, YARD_OUTPOSTS=32 };
bool yard_allow_outposts(Game *g,int count);
int yard_stranded(const Game *g);
int convoy_limit(const Game *g,int t);
bool convoy_set(Game *g,int t,int n);
int convoy_total(const Game *g); // ships and accepted relays
int convoy_ships(const Game *g);
int convoy_eligible(const Game *g); // bit mask of available and future rank-two ships
bool convoy_relays(Game *g,int mask);
int convoy_relay(const Game *g);
void convoy_installed(Game *g,int t);
const char *convoy_block(const Game *g);
bool convoy_start(Game *g);
void convoy_pause(Game *g);
const char *convoy_status(Game *g);
int convoy_lift(const Game *g);
void convoy_bill(const Game *g,int t,int count,Stack bill[4],int cuts[2]);
void convoy_tick(Game *g);
bool convoy_valid(const Game *g);
int yard_crews(const Game *g);
int yard_size(const Game *g);
const char *yard_block(const Game *g);
bool yard_configure(Game *g,int mode,int crews,int size,bool west);
void yard_tick(Game *g);
