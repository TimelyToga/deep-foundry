#pragma once
#include "game.h"
#include "belt_world.h"

enum { C_FREIGHT, C_RECYCLE, C_VAULT, C_HEAT, C_CORRIDOR, C_SUN, C_YARD, C_SWARM };
#define BELT_SECTORS ((LIMIT-BELT_SECTOR)/BELT_SECTOR)

typedef struct {
    const char *name,*feature,*benefit;
    int modules,ore,watts,seconds;
    Stack parts[3];
} Crown;
extern const Crown crown[BELT_COUNT];
static inline bool installed(const Game *g,int section){
    return !!(g->s.p.crown_mask&(1<<section));
}
int satellites(const Game *g);
int crown_count(const Game *g);
bool belt_unlocked(const Game *g);
bool crown_valid(Game *g);
void crown_extract(Game *g,Pos x,Pos y,Cell raw);
void crown_power(Game *g);
void crown_tick(Game *g);
int crown_depot(const Game *g,int site,Pos sector);
const char *crown_block(Game *g,int i);
bool crown_start(Game *g,int i);
void crown_bill(int i,Stack bill[4]);
int belt_mark(Game *g,int site,bool add);
bool belt_land(Game *g,int i);
