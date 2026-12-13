#include "game.h"

#define CHECK(t) do { if (!(t)) { fprintf(stderr,"Refuel line %d: %s\n",__LINE__,#t); return false; } } while (0)

static Building *build(Game *g,int kind,int x){
    for(int i=0;i<COUNT(machines[kind].cost);i++){
        Stack s=machines[kind].cost[i];
        if(s.n)gain(g,s.id,s.n);
    }
    return place(g,kind,x*TILE,0,0,false);
}

static void run_terminals(Game *g){
    for(int i=0;i<8;i++){
        tick_clock(&g->w);
        tick_factory(g);
    }
}

static bool district(Game *g,int kind,Id fuel){
    enum { SITES=32 };
    Building *plant[SITES];
    game_init(g,2177,EMPTY,false);
    g->silent=true;
    memset(g->s.p.tech,1,sizeof g->s.p.tech);
    for(int i=0;i<SITES;i++){
        int x=16*i;
        Building *terminal=build(g,B_SUPPLY,x);
        plant[i]=build(g,kind,x+1);
        CHECK(terminal&&plant[i]&&build(g,B_SOLAR,x+2)&&build(g,B_DEPOT,x+3));
        terminal->filter=fuel;
    }
    // Daylight covers the starter load. Both isotope fuels share one reserve.
    int mixed=kind==B_REACTOR;
    if(mixed)CHECK(stock_add(plant[0],M_TA_DUST,1)==1);
    gain(g,fuel,2*SITES-mixed);
    run_terminals(g);
    CHECK(g->network_count==SITES&&!inventory(g,fuel));
    if(mixed)CHECK(stock_count(plant[0],M_TA_DUST)==1);
    for(int i=0;i<SITES;i++)CHECK(stock_count(plant[i],fuel)==2-(mixed&&i==0));

    // Only the last site is empty. Earlier terminals must leave it both units.
    CHECK(stock_take(plant[SITES-1],fuel,2)==2);
    gain(g,fuel,2);
    run_terminals(g);
    CHECK(!inventory(g,fuel)&&stock_count(plant[SITES-1],fuel)==2);

    // At night each plant burns one unit and replaces it while under load.
    g->w.tick=5400;
    gain(g,fuel,SITES+1);
    run_terminals(g);
    CHECK(inventory(g,fuel)==1);
    for(int i=0;i<SITES;i++){
        CHECK(plant[i]->fuel>0&&g->networks[plant[i]->network].percent==100);
        CHECK(stock_count(plant[i],fuel)+stock_count(plant[i],M_TA_DUST)==2);
    }
    CHECK(stock_add(plant[0],fuel,BATCH)==BATCH);
    return true;
}

int test_refuel(void){
    Game *g=calloc(1,sizeof *g);
    if(!g)return 1;
    bool ok=district(g,B_FUSION,M_DEUTERIUM);
    game_free(g);
    if(ok){
        ok=district(g,B_REACTOR,M_RADON);
        game_free(g);
    }
    free(g);
    return !ok;
}
