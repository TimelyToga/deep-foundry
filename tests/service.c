#define _POSIX_C_SOURCE 200809L
#include "service.h"
#include "probe.h"
#include <unistd.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"Fuel service line %d at %llu: %s\n",__LINE__,(unsigned long long)g->s.p.elapsed,#x);return false;}}while(0)

static void step(Game *g,int n){for(int i=0;i<n;i++)tick_game(g,0,0,false);}
static bool roundtrip(Game *g){
    char path[]="build/tender-XXXXXX";
    int fd=mkstemp(path);
    CHECK(fd>=0);
    close(fd);
    bool ok=save_game(g,path)&&load_game(g,path);
    unlink(path);
    CHECK(ok);
    return true;
}

static Building *install(Game *g,int kind,int x){
    for(int k=0;k<COUNT(machines[kind].cost);k++){
        Stack s=machines[kind].cost[k];
        if(s.id)gain(g,s.id,s.n);
    }
    return place(g,kind,x,-64,0,false);
}

static bool run(Game *g){
    game_init(g,2177,PLANET,false);
    g->silent=true;
    Progress *p=&g->s.p;
    p->tier=4;
    memset(p->tech,1,T_DRONES+1);
    CHECK(install(g,B_DEPOT,48)&&install(g,B_SOLAR,64));
    step(g,3);
    Point pin;
    CHECK(terrain_source(M_TI_ORE,&pin));
    int m=guide_mine(g,pin,M_TI_ORE,true);
    CHECK(m>=0);
    ProbePlan q;
    probe_plan(g,m,M_TI_ORE,&q);
    CHECK(q.routed);
    for(Id id=1;id<ITEM_COUNT;id++)if(q.cost[id])gain(g,id,q.cost[id]);
    probe_plan(g,m,M_TI_ORE,&q);
    CHECK(!send_probe(g,&q));
    step(g,3);
    Building *b=building_at(g,q.depot.x,q.depot.y);
    Building *gen=building_at(g,q.generator.x,q.generator.y);
    CHECK(b&&gen);
    int i=(int)(b-g->s.buildings);
    // All 32 oil are spent by earlier work. Three ore remain after recall.
    CHECK(stock_take(gen,M_OIL,32)==31);
    gen->fuel=0;
    CHECK(stock_add(b,M_TI_ORE,3)==3);
    p->reserve_packs=2;
    gain(g,P_BATTERY,2);
    gain(g,M_OIL,64);
    step(g,60);
    CHECK(!b->fraction&&g->stranded==1&&stock_count(b,M_TI_ORE)==3);
    CHECK(set_tender(g,i,true)&&!b->tender);
    gain(g,P_DRONE,1);
    CHECK(!set_tender(g,i,true)&&!inventory(g,P_DRONE));
    step(g,150);
    CHECK(!b->service_time&&g->stranded==1&&inventory(g,M_OIL)==64);
    gain(g,P_BATTERY,1);
    gen->filter=M_METHANE;
    step(g,150);
    CHECK(!b->service_time&&inventory(g,P_BATTERY)==3);
    gen->filter=0;
    gen->disabled=true;
    step(g,150);
    CHECK(!b->service_time&&inventory(g,P_BATTERY)==3);
    gen->disabled=false;
    p->amount[M_TI_ORE]=storage_capacity(g,M_TI_ORE);
    step(g,150);
    CHECK(!b->service_time&&inventory(g,M_OIL)==64&&inventory(g,P_BATTERY)==3);
    p->amount[M_TI_ORE]=0;
    step(g,60);
    CHECK(b->service_time==2&&!b->fraction);
    CHECK(!set_tender(g,i,false)&&b->tender==TENDER_OFF&&!b->service_time);
    step(g,150);
    CHECK(!set_tender(g,i,true)&&b->tender==TENDER_ON&&inventory(g,M_OIL)==64);
    step(g,60);
    CHECK(b->service_time==2&&roundtrip(g));
    b=&g->s.buildings[i];
    gen=building_at(g,q.generator.x,q.generator.y);
    CHECK(b->service_time==2&&b->tender==TENDER_ON&&gen);
    step(g,30);
    CHECK(b->service_time==3&&!inventory(g,M_TI_ORE)&&inventory(g,M_OIL)==64);
    step(g,60);
    CHECK(!b->service_time&&inventory(g,M_OIL)==32&&inventory(g,P_BATTERY)==2);
    CHECK(inventory(g,M_TI_ORE)==3&&!stock_count(b,M_TI_ORE)&&b->made==3&&!g->stranded);
    CHECK(stock_count(gen,M_OIL)==31&&gen->fuel>0);
    // An idle site must not consume stock. An actual, stalled crew wakes it.
    CHECK(stock_take(gen,M_OIL,32)==31);
    gen->fuel=0;
    gain(g,P_BATTERY,2);gain(g,P_DRONE,2);
    step(g,210);
    CHECK(inventory(g,M_OIL)==32&&inventory(g,P_BATTERY)==4);
    CHECK(!wing_order(g,m,M_TI_ORE,2,4,true));
    for(int k=0;k<600&&inventory(g,M_TI_ORE)<7;k++)step(g,1);
    CHECK(inventory(g,M_TI_ORE)==7&&inventory(g,M_OIL)==0&&inventory(g,P_BATTERY)==2);
    CHECK(g->s.p.drone_ore==4);
    CHECK(roundtrip(g));
    puts("Paid tender recovered three stranded ore across a reload and restarted a second crew. Two packs protected.");
    return true;
}

int test_service(void){
    Game *g=calloc(1,sizeof *g);
    if(!g)return 1;
    bool ok=run(g);game_free(g);free(g);return !ok;
}
