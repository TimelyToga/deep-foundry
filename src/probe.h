#pragma once
#include "drones.h"

enum { PROBE_RANGE=2048 };
typedef struct {
    int mark;
    Id raw;
    Point pin,origin,depot,generator; // Machine coordinates are top left.
    bool located,routed;
    int distance,packs,oil,cooldown,cells; // Cells recovered, cooldown in ticks.
    int cost[ITEM_COUNT]; // Full invoice including delivery, site work and oil.
    int recovered[MAT_COUNT];
    Id missing;
    const char *blocked;
} ProbePlan;

// A quote can load terrain. Only a successful dispatch edits it.
void probe_plan(Game *g,int mark,Id raw,ProbePlan *out);
const char *send_probe(Game *g,const ProbePlan *review);
