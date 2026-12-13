#define _POSIX_C_SOURCE 200809L
#include "game.h"
#include <unistd.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"Worksites line %d: %s\n",__LINE__,#x);return false;}}while(0)

static void step(Game *g,int ticks){while(ticks--)tick_game(g,0,0,false);}
static bool sites(Game *g,const char *path){
    game_init(g,181,FLAT,false);g->silent=true;g->focus_rx=g->focus_ry=88;
    CHECK(can_excavate(g,B_BELT,32,64));
    CHECK(!plan_excavation(g,B_BELT,32,64,0,0));
    g->s.p.tier=3;
    memset(g->s.p.tech,1,T_ROBOTICS+1);
    CHECK(!can_excavate(g,B_BELT,32,64));
    CHECK(can_excavate(g,B_BELT,32,48));
    CHECK(can_excavate(g,B_BELT,700,64));
    CHECK(!place(g,B_BELT,32,64,0,true));
    CHECK(excavation_batch(g)==2&&excavation_cost(g,3)==2);
    Building *b=plan_excavation(g,B_BELT,32,64,1,2);
    CHECK(b&&excavating(b)&&g->plans==1&&g->excavations==1&&g->upgrades==1);
    CHECK(!plan_excavation(g,B_BELT,32,64,0,0));
    CHECK(excavation_cost(g,1)==0);
    b->filter=M_CU_ORE;
    step(g,24);
    CHECK(b->progress==P_BATTERY&&excavating(b)&&target_level(g,b)==2);
    CHECK(save_game(g,path)&&load_game(g,path));
    b=building_at(g,32,64);
    CHECK(excavating(b)&&target_level(g,b)==2&&g->plans==1&&g->upgrades==1);
    gain(g,P_BATTERY,1);
    gain(g,M_CONCRETE,storage_capacity(g,M_CONCRETE)-1);
    step(g,12);
    CHECK(excavating(b)&&b->progress==M_CONCRETE&&inventory(g,P_BATTERY)==1);
    CHECK(matter(&g->w,32,65)==M_CONCRETE&&inventory(g,M_WOOD)==32);
    g->s.p.discard_excess[M_CONCRETE]=true;
    put(&g->w,36,66,cell(M_AE_ORE));
    step(g,12);
    CHECK(excavating(b)&&inventory(g,P_BATTERY)==1&&b->progress==MAT_COUNT);
    put(&g->w,36,66,cell(M_CU_ORE));
    step(g,12);
    CHECK(!b->ghost&&b->level==0&&b->dir==1&&b->filter==M_CU_ORE);
    CHECK(g->s.p.harvested[M_CONCRETE]==1&&inventory(g,M_CU_ORE)==1);
    CHECK(matter(&g->w,36,66)==M_FRAME&&!inventory(g,P_BATTERY)&&inventory(g,M_WOOD)==30);
    CHECK(!g->plans&&g->s.p.excavation_credit==1&&excavation_cost(g,1)==0);
    gain(g,P_PLATE,6);
    step(g,36);
    CHECK(!g->upgrades&&b->level==2&&!inventory(g,P_PLATE));
    CHECK(remove_building(g,b));
    CHECK(!matter(&g->w,36,66)&&inventory(g,M_CU_ORE)==1&&inventory(g,P_PLATE)==6);
    CHECK(g->s.p.cleared_sites==1);
    b=plan_excavation(g,B_BELT,48,64,2,3);
    CHECK(b&&remove_building(g,b)&&!g->plans&&!g->upgrades&&!g->excavations);
    CHECK(g->s.p.excavation_credit==1&&matter(&g->w,48,64)==M_CONCRETE);
    b=plan_excavation(g,B_BELT,48,64,2,0);
    CHECK(b&&target_level(g,b)==0);
    step(g,12);
    CHECK(!b->ghost&&!g->s.p.excavation_credit&&g->s.p.cleared_sites==2);
    // One pack cannot pay both the clearance fee and the battery itself.
    b=plan_excavation(g,B_BATTERY,64,64,2,1);
    CHECK(b);
    gain(g,P_BATTERY,3);gain(g,P_CABLE,2);
    step(g,24);CHECK(excavating(b)&&inventory(g,P_BATTERY)==3);
    gain(g,P_BATTERY,1);step(g,24);
    CHECK(!b->ghost&&!inventory(g,P_BATTERY)&&!inventory(g,P_PLATE)&&b->level==1);
    CHECK(save_game(g,path)&&load_game(g,path));
    CHECK(g->s.p.cleared_sites==3&&g->s.p.excavation_credit==1);
    CHECK(!g->plans&&!g->excavations&&!g->upgrades);
    return true;
}

int test_worksites(void){
    char path[]="/tmp/starfall-worksites-XXXXXX";int f=mkstemp(path);
    if(f<0)return 1;
    close(f);
    Game *g=calloc(1,sizeof *g);
    bool ok=g&&sites(g,path);
    if(g)game_free(g);
    free(g);unlink(path);return !ok;
}
