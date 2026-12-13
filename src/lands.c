#include "lands.h"
#include "nursery.h"

const Land lands[LAND_COUNT]={
    [PELAGOS]={"Pelagos",M_PT_ORE,0x58e5f2},
    [NIX]={"Nix",M_OS_ORE,0xb1acff},
    [VIRIDIA]={"Viridia",M_ND_ORE,0xace784},
    [PYRA]={"Pyra",M_TA_ORE,0xff9858}
};

Point land_site(uint32_t seed,int k,Pos system){
    Pos zone=system*LAND_COUNT+k;
    uint32_t h=hash2(zone,47,seed+231);
    return (Point){zone*LAND_STEP+((int)(h%19)-9)*TILE,
        LAND_Y+((int)((h>>12)%27)-13)*TILE};
}
int land_at(uint32_t seed,Pos x,Pos y,Pos *system){
    if(y<LAND_TOP||y>=LAND_BOTTOM||x<=-LIMIT||x>=LIMIT)return -1;
    Pos zone=div_floor(x+LAND_STEP/2,LAND_STEP);
    Pos s=div_floor(zone,LAND_COUNT);
    int k=mod(zone,LAND_COUNT);
    if(s < -LAND_SYSTEMS||s>LAND_SYSTEMS)return -1;
    Point at=land_site(seed,k,s);
    if(llabs(x-at.x)>=LAND_RADIUS||y-at.y< -LAND_UP||y-at.y>=LAND_DOWN)return -1;
    if(system)*system=s;
    return k;
}

void land_generate(World *w,Chunk *c){
    // A 64-cell page fits inside one zone since the zone boundaries are
    // multiples of CH. All other geometry is relative to that zone's pad.
    Pos zone=div_floor(c->x*CH+LAND_STEP/2,LAND_STEP);
    Pos s=div_floor(zone,LAND_COUNT);
    if(s < -LAND_SYSTEMS||s>LAND_SYSTEMS)return;
    int k=mod(zone,LAND_COUNT);
    Point at=land_site(w->seed,k,s);
    int x=(int)(c->x*CH-at.x),y=(int)(c->y*CH-at.y);
    if(x+CH<=-LAND_RADIUS||x>=LAND_RADIUS||y+CH<=-LAND_UP||y>=LAND_DOWN)return;
    LandPatch p={x,y,hash2(zone,k,w->seed+3321),c->c};
    switch(k){
        case PELAGOS:pelagos_generate(&p);break;
        case NIX:nix_generate(&p);break;
        case VIRIDIA:viridia_generate(&p);break;
        case PYRA:pyra_generate(&p);break;
    }
    nursery_generate(&p,k);
    if(land_intersects(&p,50,2,90,3)){
        for(int j=0;j<4;j++)for(int i=-32;i<128;i++)
            land_set(&p,i,j,j==2&&mod(i,16)==0?M_SUNSTONE:j?M_SKYROCK:M_PLATING);
    }
}
