#pragma once
#include "game.h"

// Derived from the live sites and jobs. Neither a second inventory nor a
// commitment to buy everything in the bill.
typedef struct {
    int need[ITEM_COUNT],pending[ITEM_COUNT],priority[ITEM_COUNT];
    Id ids[ITEM_COUNT];
    int count,plates,locked_plates,fuel;
    int order_recipe; // Dispatch preview only. One-based, zero for automatic selection.
    bool online[B_COUNT],linked[B_COUNT],manifest,study,yard;
} SupplyBill;

static inline bool supply_automated(const Game *g,const SupplyBill *bill){
    return bill->order_recipe||bill->study||bill->yard||
           (bill->manifest?g->s.p.manifest_auto:g->s.p.auto_supply);
}
void supply_bill(Game *g,SupplyBill *bill);
// Add online stations and net queued outputs to an initialized bill.
void supply_snapshot(Game *g,SupplyBill *bill);
// Check all outputs of an unstarted automatic job, including byproducts.
// If it cannot fit, undo both the order and the shipping charge.
Id check_shipment(Game *g,int jobs,int credit,const SupplyBill *bill);
// Read-only check for a preview, net of products due before it.
Id job_overflow(Game *g,const Job *preview);
static inline int supply_stock(Game *g,const SupplyBill *bill,Id id){
    return bill->manifest||bill->order_recipe?inventory(g,id):automation_stock(g,id);
}
// Construction must refill any missing reserve before it can spend a pack.
// A manual delivery can use held packs. A Dispatch target includes the reserve.
static inline int supply_target(Game *g,const SupplyBill *bill,Id id){
    int need=bill->need[id];
    if(need&&!bill->manifest&&!bill->order_recipe){
        if(id==P_BATTERY)need+=g->s.p.reserve_packs;
        if(id==M_STEAM)need+=g->s.p.reserve_steam;
    }
    return need;
}
static inline int shortfall(Game *g,const SupplyBill *bill,Id id){
    int missing=max_i(0,supply_target(g,bill,id)-inventory(g,id));
    return max_i(0,missing-bill->pending[id]);
}
static inline bool supply_unlocked(const Game *g){
    return !g->s.p.sandbox&&unlocked(g,T_DRONES)&&unlocked(g,T_NETWORK);
}
void tick_supply(Game *g);

// A bench order is a single, prepaid craft chain. Jobs from the same
// queue can run in parallel, the recipes inside one job run in sequence.
typedef struct {
    Job job;
    int stacks, short_stacks, batches;
    int64_t ticks;
    Id blocked;
} BenchOrder;
const char *bench_preview(Game *g,const SupplyBill *bill,BenchOrder *order);
const char *bench_queue(Game *g,const SupplyBill *bill,const Job *approved);

enum { MAN_NONE, MAN_STUDY, MAN_HUB, MAN_MODULE, MAN_CROWN, MAN_SHIP, MAN_DAWN, MAN_HABITAT, MAN_HELIOS, MAN_SITE };
typedef struct { int kind,count,level; bool fuel; } SiteKit;
Stack kit_fuel(int kind);
int kit_target(SiteKit kit);
SiteKit site_kit(int id);
bool manifest_valid(Game *g);
bool manifest_bill(Game *g,int kind,int id,SupplyBill *bill);
bool select_manifest(Game *g,int kind,int id);
enum { MINING_HUB=4, EXTRA_CREW=8 };
void keep_hub_crew(Game *g,bool keep);
void tick_manifest(Game *g);
void yard_parts_tick(Game *g);

// A stock order may borrow drones in one-time batches. Pausing the order
// stops new runs. Drones and paid jobs already in the field finish normally.
const char *mine_order(Game *g,int index,int crew,int moves);
void tick_mine_orders(Game *g);
int returning_drones(const Game *g);
