#pragma once
#include "world.h"

// One cluster of eight ore bodies in each 49,152-cell section of the high sky.
// The site coordinate is the top of a level shelf at the landing point.
enum { BELT_COUNT=8, BELT_STRIDE=6144, BELT_SECTOR=BELT_COUNT*BELT_STRIDE,
       BELT_TOP=-8704, BELT_BOTTOM=-5120, BELT_RX=512, BELT_UP=192, BELT_DOWN=512 };
typedef struct {
    const char *name;
    Id ore,secondary;
    Color tint;
} Asteroid;
extern const Asteroid asteroids[BELT_COUNT];
Point belt_site(uint32_t seed,int index,Pos sector);
int belt_at(uint32_t seed,Pos x,Pos y,Pos *sector); // -1 outside a mining region
void belt_generate(World *w,Chunk *c); // replaces ordinary islands in the local sky
