#pragma once
#include "game.h"

enum { SOLAR_DEPTH=32, SOLAR_STRIPS=4, SOLAR_FILM=3 };
typedef struct {
    Id shade[SOLAR_STRIPS]; // first opaque material, zero when clear
    int height[SOLAR_STRIPS];
    int clear,covered;
} SolarScan;

float solar_light(const Game *g);
const char *solar_condition(const Game *g,const Building *b);
SolarScan solar_scan(World *w,const Building *b);
int solar_clear(World *w,const Building *b);
void solar_cache(Chunk *c);
int solar_output(const Building *b,float light,int clear);
// A cover is a row of real glass cells. Repairing gaps spends glass only
// for those positions. Payment and displaced rain are committed together.
int solar_glass(World *w,const Building *b);
const char *cover_array(Game *g,Building *b,int quoted);
