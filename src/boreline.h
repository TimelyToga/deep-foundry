#pragma once
#include "procure.h"

enum { BORE_FREIGHT=64, BORE_CUTS=8, BORE_RADIUS=320 };
typedef struct {
    Id item; // Pack material. Coal includes coal seams.
    Pos x,y; // Top left of the bore. The belt and crate go behind it.
    int dir,depth,ore,fuel,dig,stone,discard;
    int level; // 0 for a basic bore, 1 for the two-plate upgrade
    bool packs; // Use construction credits instead of steam for ground
    int sites,cells,credit; // Occupied tiles, cell packs charged, credits left
    Point first; // First reachable matching cell
    Id full; // First material that would overflow and cannot be discarded
    Stack parts[6]; // Machines, upgrade and any cell packs, excluding steam
    const char *blocked;
} BorePlan;

bool bore_item(Id item);
void bore_plan(Game *g,Id item,BorePlan *out);
void bore_plan_options(Game *g,Id item,int level,bool packs,BorePlan *out);
void bore_bill(Game *g,const BorePlan *plan,SupplyBill *out);
const char *bore_build(Game *g,const BorePlan *plan);

typedef struct {
    Id item; // Zero includes every connected line.
    int lines,ore,fuel,stored;
    int collect,shipping,refill; // Affordable units, freight steam, independent top-up steam
    int room,need; // Collectible with unlimited steam, steam to fill all shortfalls
    int start,next; // Quote order and first unfinished shaft for the next scan.
    bool partial; // Refuel includes verified cuts only. Freight covers every line.
} BoreFleet;

int bore_remaining(Game *g,Building *bore,Point *first);
Building *bore_crate(Game *g,Building *bore);
bool bore_first_feed(Game *g,Building *bore,Building *box);
void bore_fleet(Game *g,Id item,int start,BoreFleet *out);
const char *bore_collect(Game *g,const BoreFleet *plan);
const char *bore_refill(Game *g,const BoreFleet *plan);
