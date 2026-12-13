#pragma once
#include "nursery.h"
#include "port.h"

enum { DAWN_ALL=15, DAWN_LIMIT=1000000, DAWN_REACH=320 };
typedef struct {
    const char *place,*story,*reward;
    int ore,watts,seconds;
    Stack parts[3];
} DawnSite;
extern const DawnSite dawn_sites[LAND_COUNT];
static inline int dawn_stars(const Game *g){
    return g->s.p.dawn.system+(g->s.p.dawn.restored==DAWN_ALL);
}
static inline float dawn_solar(const Game *g){
    int stars=dawn_stars(g);
    float light=stars?1.5f+.0625f*min_i(8,stars-1):1.f;
    return helios_on(g)?light*(1+ship_rank(g,SAILSHIP)*.125f):light;
}
static inline bool dawn_reward(const Game *g,int k){
    return g->s.p.dawn.system>0||!!(g->s.p.dawn.restored&(1<<k));
}
static inline bool dawn_restored(const Game *g,int k,Pos system){
    const Dawn *p=&g->s.p.dawn;
    return system>=0&&(system<p->system||(system==p->system&&(p->restored&(1<<k))));
}
bool dawn_valid(const Game *g);
bool dawn_open(const Game *g,int k);
bool dawn_near(const Game *g,int k);
bool dawn_land(Game *g,int k);
bool dawn_return(Game *g,int k,int system);
const char *dawn_feed(Game *g,int k,int r);
int dawn_seconds(const Game *g,int k);
int dawn_watts(const Game *g,int k);
void dawn_extract(Game *g,Pos x,Pos y,Cell raw);
void dawn_bill(const Game *g,int k,Stack bill[4]);
int dawn_depot(const Game *g,int k);
const char *dawn_block(Game *g,int k);
bool dawn_start(Game *g,int k);
void dawn_pause(Game *g);
bool dawn_next(Game *g);
void dawn_power(Game *g);
void dawn_tick(Game *g);
