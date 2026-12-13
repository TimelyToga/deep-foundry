#pragma once
#include "game.h"

// At 30 ticks/s a cycle is six minutes, including three minutes of darkness.
// The budget tests a full night at today's load, starting with current stock.
// It excludes future deliveries and vent heat. Fuel dispatch and charging may
// still leave a grid short even when the total energy would cover demand.
enum { GRID_CYCLE=10800, GRID_NIGHT=5400 };
typedef struct {
    int network, focus; // first useful building index
    int demand, generated, percent, deficit; // last tick, W after bank discharge
    int arrays, shaded, solar, night_solar; // active panels and output in W
    int generators, vents, fuel_watts; // includes arrays in count, excludes vents from fuel W
    int turbines, steam, remote; // remote turbines need closer access or drones
    int banks;
    int64_t charged, capacity; // charge and capacity in watt-ticks
    int night_deficit; // mean W missing, rounded up
    int extra_turbines, extra_steam, extra_banks; // base turbines + steam OR full banks
    int load; // affordable and reachable part of extra_steam, paid from pack
    // Per-grid scratch. Preserve per-panel rounding for arbitrary light levels.
    int panels[4][4], priority;
    int64_t energy, missing;
} GridWatch;

bool grid_ready(const Game *g);
void grid_watch(Game *g,GridWatch *out); // caller supplies MAX_BUILDINGS+1, indexed by network
int grid_solar(const Game *g,const GridWatch *q,uint32_t tick);
int grid_refuel(Game *g,int network,int quoted); // exact steam moved, zero if quote changed
