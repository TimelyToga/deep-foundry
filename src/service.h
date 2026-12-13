#pragma once
#include "drones.h"

// A service drone stays installed when paused. No loose drones are held in
// transit. Crude and a cell pack are charged together when the load arrives.
enum { NO_TENDER, TENDER_ON, TENDER_OFF };
enum { TENDER_OIL=32, TENDER_LOW=4, TENDER_SECONDS=3 };
typedef struct {
    int depot, generator, crews, cargo, oil;
    int64_t energy; // usable generator fuel in watt-ticks, including the current burn
    bool demand, low;
    const char *blocked;
} FuelSite;
bool fuel_site(Game *g,int depot,FuelSite *site);
const char *set_tender(Game *g,int depot,bool enabled);
void service_depots(Game *g); // once a second, after the factory and drone turns

enum { FUEL_NACRE, FUEL_BELT, FUEL_COLONIES, FUEL_GROUPS };
enum { FLEET_FIT, FLEET_RESUME, FLEET_PAUSE };
typedef struct {
    int group,sites,manual,running,paused,low,active,stopped;
    int64_t waiting;
} FuelFleet;
int fuel_group(const Building *b);
void fuel_fleet(Game *g,int group,FuelFleet *out);
const char *order_fuel_fleet(Game *g,const FuelFleet *review,int action);
