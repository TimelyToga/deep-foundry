#pragma once
#include "procure.h"

enum { SRC_MINE, SRC_STATION, SRC_TECH, SRC_HAND, SRC_UNKNOWN };
typedef struct {
    Id id;
    int missing, incoming; // Additional units and units covered by crews or depots.
    int kind, machine, tech, recipe; // -1 when no recipe applies.
    Point site; // Selected mine or original planet landmark, only for SRC_MINE.
    bool drone; // Material and drill grade permit drones. Check research separately.
} SourceRow;

typedef struct {
    SourceRow rows[ITEM_COUNT];
    int count;
    // Links are separate from materials. A local station must not hide
    // the ore forecast or appear as a stock shortage.
    int link_machine,links;
    bool partial; // A cycle, unknown source or estimate limit was reached.
} Sourcing;

// Preview one absolute stock target, even for a locked or offline station.
bool order_bill(Game *g,int recipe,int target,SupplyBill *out);
// Read-only shopping estimate. The actual production planner chooses and pays for jobs.
void sourcing(Game *g,const SupplyBill *bill,Sourcing *out);

// Guide workshop suggestions and a read-only forecast through this Hub delivery.
// Only natural materials are listed. Future ages are never used for recipes.
extern const int guide_stations[TIERS][4];
void age_sourcing(Game *g,Sourcing *out);
