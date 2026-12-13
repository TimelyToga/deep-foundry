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
    bool guard,helios,automatic;
    int stalled; // first inactive depot holding needed cargo, slot + 1
    int refinery_target,guide_mark,spare_drones;
    int crews_for[2],min_ticks;
} MiningPlan;

// Fresh one-time deliveries for a single ship. Previewing touches no world
// cell, waypoint, cargo, credit or crew. Sending costs one coordination pack.
// The normal mining and sector movement charges apply when work takes place.
void mining_plan(Game *g,int type,int crews,int size,int step,MiningPlan *out);
void fleet_plan(Game *g,int type,int crews,int size,int step,bool guard,MiningPlan *out);
void project_plan(Game *g,int type,int crews,int size,int step,bool guard,bool helios,MiningPlan *out);
void yard_plan(Game *g,int type,int crews,int size,int step,bool guard,bool helios,MiningPlan *out);
const char *send_mining_plan(Game *g,const MiningPlan *approved);
