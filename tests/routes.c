#define _POSIX_C_SOURCE 200809L
#include "drones.h"
#include "port.h"
#include <inttypes.h>
#include <unistd.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"Belt routes line %d, tick %u: %s\n",__LINE__,g->w.tick,#x);return false;}}while(0)

static Building *station(Game *g,Point site,int kind,int dx){
    for(int j=0;j<3;j++){
        Stack s=machines[kind].cost[j];
        if(s.n)gain(g,s.id,s.n);
    }
    Building *b=place(g,kind,site.x+dx*TILE,site.y-TILE,0,false);
    gain(g,P_PLATE,12);
    for(int j=0;j<3;j++)if(!b||!upgrade_machine(g,b))return NULL;
    return b;
}
static void run(Game *g,int ticks){
    while(ticks--)tick_game(g,0,0,false);
}
static bool trial(Game *g,const char *path,bool scale){
    game_init(g,2177,PLANET,false);g->silent=true;g->focus_rx=g->focus_ry=48;
    Progress *p=&g->s.p;
    p->tier=TIERS-1;p->won=true;p->crown_mask=255;
    memset(p->tech,1,sizeof p->tech);
    for(int j=0;j<4;j++)p->orbital[j]=16;
    for(int i=0;i<8;i++)p->belt_ore[i]=crown[i].ore;
    int n=scale?8:1,crew=scale?2048:8,target=scale?131072:31;
    int packs=scale?400:3;
    gain(g,P_DRONE,n*crew);gain(g,P_BATTERY,packs);p->reserve_packs=1;
    p->belt_sector=scale?-2:0;
    for(int i=0;i<n;i++){
        Point q=belt_site(g->w.seed,i,0);
        CHECK(station(g,q,B_DEPOT,-1));
        Building *ring=station(g,q,B_FUSION,1);
        CHECK(ring&&stock_add(ring,M_DEUTERIUM,64)==64);
        int m=belt_mark(g,i,true);
        CHECK(m==i&&!wing_order(g,i,asteroids[i].ore,crew,target,true));
        p->wing_step[i]=1;
    }
    if(!scale){
        // Force an exhausted scan to check the paid hop without a long sweep.
        // Reserve the neighboring mine with a different waypoint. It must be skipped.
        p->wings[0].scanned=4*512*512;
        p->belt_sector=1;
        CHECK(belt_mark(g,0,true)==1);
        p->reserve_packs=packs;
        run(g,36);CHECK(g->wing_status[0]==W_FUEL&&inventory(g,P_BATTERY)==packs);
        p->reserve_packs=1;
    }
    CHECK(save_game(g,path)&&load_game(g,path));
    g->focus_rx=g->focus_ry=48;
    int moves=0;
    Pos sectors[8]={0};
    for(int i=0;i<n;i++)sectors[i]=scale?-2:0;
    for(int t=0;t<50000;t+=12){
        run(g,12);
        for(int i=0;i<n;i++){
            Pos sector;
            CHECK(wing_belt(g,i,asteroids[i].ore,&sector)==i);
            CHECK(g->wing_status[i]!=W_RANGE);
            if(sectors[i]!=sector){
                CHECK(sector==sectors[i]+(scale?1:2));moves++;sectors[i]=sector;
            }
            if(p->wings[i].drones){
                CHECK(p->wing_lot[i]==target-(int)p->wings[i].recovered);
                CHECK(p->wing_step[i]==1);
            }
        }
        if(inventory(g,P_DRONE)==crew*n)break;
    }
    CHECK(inventory(g,P_DRONE)==crew*n);
    CHECK(p->drone_ore==(uint64_t)target*n);
    for(int i=0;i<n;i++){
        CHECK(!p->wing_lot[i]&&!p->wing_step[i]&&p->wings[i].charge>=0);
        CHECK(p->belt_ore[i]==(uint64_t)crown[i].ore+target);
    }
    CHECK(moves>=n);
    run(g,240);
    CHECK(inventory(g,P_BATTERY)==packs-moves-n*((target+wing_pack(g)-1)/wing_pack(g)));
    for(int i=0;i<n;i++)CHECK(inventory(g,asteroids[i].ore)==target);
    CHECK(save_game(g,path)&&load_game(g,path));
    CHECK(p->drone_ore==(uint64_t)target*n);
    printf("Belt routes: %" PRIu64 " ore, %d drones returned, %d powered sector moves, %d packs spent in %u ticks including unload.\n",
           p->drone_ore,inventory(g,P_DRONE),moves,packs-inventory(g,P_BATTERY),g->w.tick);
    return true;
}
int test_routes(void){
    char path[]="/tmp/starfall-routes-XXXXXX";
    int fd=mkstemp(path);if(fd<0)return 1;
    close(fd);Game *g=calloc(1,sizeof *g);
    bool ok=g&&trial(g,path,false);
    if(g)game_free(g);
    if(ok&&getenv("TIMTECH_SCALE")){
        ok=trial(g,path,true);
        game_free(g);
    }
    free(g);unlink(path);return !ok;
}
