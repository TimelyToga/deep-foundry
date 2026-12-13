#pragma once
#include "game.h"

// The chamber is measured in world cells, relative to the centre of the pad.
enum { PORT_X=15, PORT_Y=-15, PORT_W=16, PORT_H=15, SECTOR=4096 };
typedef struct {
    const char *name, *task, *record;
    Id sample, tool;
    int threshold, tech;
    Stack cost[2], fare;
} Relay;
extern const Relay relays[TIERS];
static inline bool linked(const Game *g,int k){return !!(g->s.p.beacon_mask & (1<<k));}
static inline bool calibrated(const Game *g,int k){return !!(g->s.p.tuned_mask & (1<<k));}
int link_count(const Game *g);
Point relay_site(uint32_t seed,int k,Pos sector);
Point relay_target(const Game *g,int k);
bool at_relay(const Game *g,Point q);
bool at_terminal(const Game *g);
void track_relay(Game *g,int k);
int relay_sample(Game *g,int k);
void tick_relays(Game *g);
bool link_relay(Game *g,int k);
bool ride(Game *g,int k);
