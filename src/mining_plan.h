#pragma once
#include "port.h"
#include "drones.h"

typedef struct {
    Pos sector;
    int lane,mark,depot,quota,drones,cells;
    bool established;
} MiningRun;
typedef struct {
    int type,crews,size,step; // requested ship, maximum crews and size, next sector direction
    int count,assigned,watts,cells,first_cells;
    int shortfall[2],scheduled[2],incoming[2]; // after, in this plan, already ordered
    MiningRun runs[MAX_MARKS];
    const char *blocked;
} MiningPlan;

// Fresh one-time deliveries for a single ship. Previewing touches no world
// cell, waypoint, cargo, credit or crew. Sending costs one coordination pack.
// The normal mining and sector movement charges apply when work takes place.
void mining_plan(Game *g,int type,int crews,int size,int step,MiningPlan *out);
const char *send_mining_plan(Game *g,const MiningPlan *approved);
