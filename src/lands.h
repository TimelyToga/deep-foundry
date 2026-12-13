#pragma once
#include "world.h"

// Four inhabited orbits per star. The landing site's coordinates are
// multiples of TILE. All generation is local to the nearest landing site.
enum { PELAGOS, NIX, VIRIDIA, PYRA, LAND_COUNT };
enum { LAND_STEP=4096, LAND_SYSTEM=LAND_STEP*LAND_COUNT,
       LAND_Y=-65536, LAND_TOP=LAND_Y-2048, LAND_BOTTOM=LAND_Y+2048,
       LAND_RADIUS=1600, LAND_UP=896, LAND_DOWN=1216 };
#define LAND_SYSTEMS (LIMIT/LAND_SYSTEM-2)
typedef struct {
    const char *name;
    Id ore;
    Color tint;
} Land;
extern const Land lands[LAND_COUNT];

typedef struct {
    int x,y;     // Chunk's top left relative to the landing site
    uint32_t seed; // Per planet, common to all chunks
    Cell *cells;   // AREA cells initialized to air, row major
} LandPatch;

static inline Cell *land_cell(LandPatch *p,int x,int y){
    if((unsigned)(x-p->x)>=CH||(unsigned)(y-p->y)>=CH)return NULL;
    return &p->cells[(y-p->y)*CH+(x-p->x)];
}
static inline void land_set(LandPatch *p,int x,int y,Id id){
    Cell *c=land_cell(p,x,y);
    if(c)*c=cell(id);
}
static inline bool land_intersects(const LandPatch *p,int x,int y,int rx,int ry){
    return x+rx>=p->x&&x-rx<p->x+CH&&y+ry>=p->y&&y-ry<p->y+CH;
}
void pelagos_generate(LandPatch *p);
void nix_generate(LandPatch *p);
void viridia_generate(LandPatch *p);
void pyra_generate(LandPatch *p);

Point land_site(uint32_t seed,int k,Pos system);
int land_at(uint32_t seed,Pos x,Pos y,Pos *system); // -1 outside the new worlds
void land_generate(World *w,Chunk *c);
