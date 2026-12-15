#pragma once
#include "game.h"

// One list drives both the playable experiments and the paid schematics.
// The schematics contain the hardware and recipe pins only.
enum ProcessLab { ASH_LIGHT, AMBER_SPILL, CORAL_NURSERY, WET_LOGIC, LIVING_MEMORY, PROCESS_COUNT };
typedef struct {int x,y,kind,dir;Id filter,product,first;} ProcessSite;
typedef struct {
    const char *name,*task,*plan;
    Id brush,product;
    int goal,icon;
    const ProcessSite *sites;
    int count;
    int x,y; // sandbox offset in tiles
} ProcessLab;
extern const ProcessLab processes[PROCESS_COUNT];
int process_recipe(const ProcessSite *s);
void process_lab(Game *g,int n);
int process_output(Game *g,int n);
