#pragma once
#include "crown.h"

// A ship can establish both of its mines in one order. For a single mine
// set second to -1. "count" is the number of pads, not the number of pairs.
typedef struct {
    Pos first;
    int site,second,count,stride;
    bool fusion,mark,reuse;
    bool land; // A single Dawn world. first is the system reviewed by the player.
} DropOrder;
typedef struct {
    int site,mark; // -1 if the player did not ask for a mining pin
    Pos sector;
    Point origin;
    Mark previous;
    const char *blocked;
} DropPad;
typedef struct {
    DropOrder order;
    DropPad pads[MAX_MARKS];
    int cost[ITEM_COUNT]; // machines and upgrades only, excluding dispatch
    int machines,packs,drones,cooldown; // immediate freight and drive cooldown
    int supply,demand; // clear night capacity and machinery load per pad, in W
    int missing,reusable,moving; // idle mining pins require an explicit review
    const char *blocked;
} DropPlan;

// Quotes may page in landing terrain. They never edit it, pay a bill, assign
// a pin or issue a building order. Sending rechecks every pad and fee.
// Stock for one fully upgraded solar outpost, including its delivery drone.
void solar_outpost_parts(int cost[ITEM_COUNT]);
void drop_plan(Game *g,DropOrder order,DropPlan *out);
const char *send_drop(Game *g,const DropPlan *review);
