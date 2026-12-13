#pragma once
#include "game.h"

// One operation per active Survey region. Fees are paid only when actual
// drones are commissioned and actual world cells are removed.
enum { W_READY,W_POWER,W_EMPTY,W_STOCK,W_PAUSED,W_FUEL,W_GRID,W_PORT,W_FLY,W_MINING,W_SEARCH,W_FULL };
extern const char *wing_states[];
bool wing_material(const Game *g,Id raw);
int wing_limit(const Game *g); // drones per region
int wing_reach(const Game *g); // depot to mark max distance
int wing_radius(const Game *g,int i); // clamps the saved mark to current tech
int wing_pack(const Game *g); // cells per pack
int wing_watts(int drones); // additional load on depot grid
int wing_depot(Game *g,int i); // nearest non-disabled depot, index or -1
const char *wing_assign(Game *g,int i,Id raw,int drones,int goal); // NULL success, drones = new total, requires an active, non-point mark. May change target when cargo is empty.
const char *wing_recall(Game *g,int i); // returns drones and cargo to pack if space permits
void wing_rescan(Game *g,int i);
bool wings_valid(Game *g);
void power_wings(Game *g);  // after grid demand, before fuel consumption
void tick_wings(Game *g);
