#pragma once
#include "game.h"

// One operation per active Survey region. Fees are paid only when actual
// drones are commissioned and actual world cells are removed.
enum { W_READY,W_POWER,W_EMPTY,W_STOCK,W_PAUSED,W_FUEL,W_GRID,W_PORT,W_FLY,W_MINING,W_SEARCH,W_FULL,W_RANGE };
extern const char *wing_states[];
// The refinery needs one charge to mine and one to ship.
enum { REFINERY_PACKS=2 };
int refinery_order(const Game *g);
int surplus_packs(const Game *g); // after personal and active refinery reserves
static inline bool wing_fuel(const Game *g,int i){
    int keep=(g->s.p.refinery_guard&(1<<i))?REFINERY_PACKS:0;
    return automation_stock(g,P_BATTERY)>keep;
}
bool wing_material(const Game *g,Id raw);
int wing_limit(const Game *g); // drones per region
int wing_reach(const Game *g); // depot to mark max distance
int wing_radius(const Game *g,int i); // clamps the saved mark to current tech
int wing_pack(const Game *g); // cells per pack
int wing_watts(int drones); // additional load on depot grid
static inline bool depot_powered(const Game *g,const Building *b){
    return !b->disabled&&!b->ghost&&b->status!=PAUSED&&b->network>0&&
        (b->fraction>0||(b->network<=g->network_count&&g->networks[b->network].energized));
}
int depot_for_site(Game *g,Point site);
int wing_depot(Game *g,int i); // assigned belt depot, otherwise nearest powered or enabled
void restore_wing_depots(Game *g,const int docks[MAX_MARKS]);
const char *wing_assign(Game *g,int i,Id raw,int drones,int goal); // NULL success, drones = new total, requires an active, non-point mark. May change target when cargo is empty.
const char *wing_order(Game *g,int i,Id raw,int drones,int goal,bool once);
int guide_mine(Game *g,Point site,Id raw,bool create);
// With guide_only, leave idle player pins alone even at an exact site match.
int guide_pin(Game *g,Point site,Id raw,bool create,bool guide_only);
enum { MAX_GROUND_MOVES=64 };
Point ground_origin(const Game *g,Id raw,Point fallback);
bool ground_region(const Game *g,int i);
bool ground_next(const Game *g,int i,int moves,Point *out);
const char *wing_roam(Game *g,int i,int steps); // signed remaining moves, east positive
int wing_belt(const Game *g,int i,Id raw,Pos *sector);
int wing_destination(const Game *g,int i,Pos *sector); // next free mine, even if out of range
const char *wing_recall(Game *g,int i); // returns drones and cargo to pack if space permits
void wing_rescan(Game *g,int i);
bool wings_valid(Game *g);
void power_wings(Game *g);  // after grid demand, before fuel consumption
void tick_wings(Game *g);
