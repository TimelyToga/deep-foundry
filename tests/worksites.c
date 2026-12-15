#define _POSIX_C_SOURCE 200809L
#include "game.h"
#include <unistd.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"Worksites line %d: %s\n",__LINE__,#x);return false;}}while(0)

static void step(Game *g,int ticks){while(ticks--)tick_game(g,0,0,false);}
static bool rain(Game *g){
    game_init(g,2177,EMPTY,false);g->silent=true;
    World *w=&g->w;
    g->s.p.tech[T_LOGISTICS]=true;
    g->s.p.tier=1;
    Cell upper=heated(M_WATER,66),lower=heated(M_WATER,12);
    upper.age=6;upper.vx=-2;
    rect_cells(w,32,-1,16,1,M_WATER);
    put(w,32,-16,upper);put(w,32,-1,lower);
    put(w,32,-17,cell(M_WATER));
    put(w,47,-17,cell(M_STONE)); // one blocked column rejects the whole job
    CHECK(!place(g,B_BELT,32,-16,0,true)&&!matter(w,32,-18));
    put(w,47,-17,cell(M_AIR));
    CHECK(!can_build(g,B_BELT,32,-16)&&!matter(w,32,-18));
    CHECK(read_cell(w,32,-16).t==66&&inventory(g,M_WOOD)==32);
    CHECK(place(g,B_BELT,32,-16,0,false)&&inventory(g,M_WOOD)==30);
    CHECK(read_cell(w,32,-18).t==66&&read_cell(w,32,-18).vx==-2&&read_cell(w,32,-18).age==6);
    CHECK(read_cell(w,32,-19).t==12&&!inventory(g,M_WATER));
    for(int i=32;i<48;i++)CHECK(matter(w,i,-17)==M_WATER&&matter(w,i,-1)==M_FRAME);
    // Three layers of rain with a few extra falling drops used to
    // block every open site beside the Hub at some window sizes.
    rect_cells(w,64,-3,16,3,M_WATER);
    for(int i=0;i<9;i++)put(w,64+i,-12,upper);
    CHECK(!can_build(g,B_BELT,64,-16)&&place(g,B_BELT,64,-16,0,false));
    int drops=0,hot=0;
    for(int i=64;i<80;i++)for(int j=-24;j<-16;j++){
        Cell c=read_cell(w,i,j);
        drops+=c.id==M_WATER;hot+=c.id==M_WATER&&c.t==66;
    }
    CHECK(drops==57&&hot==9&&!inventory(g,M_WATER));
    rect_cells(w,80,-7,1,7,M_WATER);
    CHECK(!place(g,B_BELT,80,-16,0,true)&&matter(w,80,-2)==M_WATER);
    rect_cells(w,48,-4,16,4,M_WATER);
    CHECK(!place(g,B_BELT,48,-16,0,true)); // never replace a lake
    rect_cells(w,48,-4,16,3,M_AIR);
    g->s.p.amount[M_WOOD]=0;
    Building *ghost=place(g,B_BELT,48,-16,0,true);
    CHECK(ghost&&ghost->ghost&&matter(w,48,-1)==M_WATER&&!matter(w,48,-17));
    // A paid plan must recheck conditions.
    put(w,49,-1,cell(M_ACID));gain(g,M_WOOD,2);w->tick=11;step(g,1);
    CHECK(ghost->ghost&&inventory(g,M_WOOD)==2);
    game_free(g);
    return true;
}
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
    bool ok=g&&rain(g)&&sites(g,path);
    if(g)game_free(g);
    free(g);unlink(path);return !ok;
}
