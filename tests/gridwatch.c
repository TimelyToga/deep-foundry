#include "gridwatch.h"
#include "crown.h"
#include "dawn.h"
#include "solar.h"
#include <time.h>

#define CHECK(t) do { if(!(t)){ fprintf(stderr,"Grid forecast line %d: %s\n",__LINE__,#t); return false; } } while(0)

static void fresh(Game *g){
    game_free(g);
    game_init(g,2177,EMPTY,true);
    g->silent=true;
}
static Building *site(Game *g,int kind,int tile){
    return place(g,kind,tile*TILE,0,0,false);
}

static bool night(Game *g,GridWatch *out){
    fresh(g);
    Building *a=site(g,B_TURBINE,0),*b=site(g,B_TURBINE,1);
    Building *load=site(g,B_ELECTROLYZER,2),*other=site(g,B_TURBINE,100);
    CHECK(a&&b&&load&&other&&!grid_ready(g));
    load->level=3; // 320 W
    g->s.p.sandbox=false;
    g->w.tick=GRID_CYCLE/4;
    tick_factory(g);
    CHECK(grid_ready(g)&&a->network!=other->network);
    int id=a->network;
    GridWatch *q=&out[id];
    g->s.p.amount[M_STEAM]=20;
    grid_watch(g,out);
    CHECK(q->deficit==320&&q->night_deficit==320&&!q->extra_turbines);
    CHECK(q->extra_steam==1350&&q->extra_banks==90&&q->load==20);
    CHECK(!grid_refuel(g,id,19)&&!grid_refuel(g,id,21)&&!grid_refuel(g,other->network,20));
    CHECK(!grid_refuel(g,0,20)&&inventory(g,M_STEAM)==20);
    // The price must still be valid when confirmed, including a reserve
    // change made since the preview. Night demand is independent of stock.
    g->s.p.reserve_steam=32;
    CHECK(!grid_refuel(g,id,20));
    grid_watch(g,out);
    CHECK(!q->load&&q->extra_steam==1350&&inventory(g,M_STEAM)==20);
    g->s.p.reserve_steam=8;
    grid_watch(g,out);
    CHECK(q->load==12&&q->extra_steam==1350&&!grid_refuel(g,id,13));
    CHECK(grid_refuel(g,id,12)==12&&inventory(g,M_STEAM)==8);
    CHECK(stock_count(a,M_STEAM)==6&&stock_count(b,M_STEAM)==6);
    CHECK(!grid_refuel(g,id,8));
    g->s.p.reserve_steam=0;
    CHECK(grid_refuel(g,id,8)==8&&!inventory(g,M_STEAM));
    CHECK(stock_count(a,M_STEAM)==10&&stock_count(b,M_STEAM)==10&&!stock_count(other,M_STEAM));
    CHECK(!grid_refuel(g,id,20));
    g->s.p.amount[M_STEAM]=1400;
    grid_watch(g,out);
    CHECK(q->load==1330&&q->steam==20&&q->fuel_watts==320);
    CHECK(grid_refuel(g,id,q->load)==1330&&inventory(g,M_STEAM)==70);
    grid_watch(g,out);
    CHECK(!q->night_deficit&&!q->load&&!q->extra_steam);
    for(int i=0;i<GRID_NIGHT;i++){
        tick_factory(g);
        CHECK(g->networks[id].generated==320&&load->fraction==100);
        tick_clock(&g->w);
    }
    CHECK(!a->fuel&&!b->fuel&&!stock_count(a,M_STEAM)&&!stock_count(b,M_STEAM));
    tick_factory(g);
    CHECK(!load->fraction&&inventory(g,M_STEAM)==70);
    return true;
}

static bool roof(Game *g,GridWatch *out){
    fresh(g);
    Building *a=site(g,B_SOLAR,0),*b=site(g,B_SOLAR,1),*load=site(g,B_ACCEL,2);
    CHECK(a&&b&&load);
    b->level=1;
    put(&g->w,2,-1,cell(M_BRICK));
    g->s.p.orbital[0]=1;
    g->s.p.crown_mask|=1<<C_SUN;
    g->s.p.dawn.system=1;
    tick_factory(g);
    GridWatch *q=&out[a->network];
    grid_watch(g,out);
    CHECK(q->arrays==2&&q->shaded==1&&q->solar==495&&q->generated==q->solar);
    CHECK(q->night_solar==8+22&&q->night_deficit==370&&q->focus==0);
    CHECK(q->extra_turbines==3&&!q->load);
    for(int t=0;t<GRID_CYCLE;t+=83){
        g->w.tick=t;
        tick_factory(g);
        CHECK(grid_solar(g,q,t)==g->networks[a->network].generated);
    }
    g->w.tick=GRID_CYCLE/2;
    g->s.p.orbital[0]=0;
    b->disabled=true;g->power_dirty=true;
    tick_factory(g);
    grid_watch(g,out);
    CHECK(q->arrays==1&&q->solar==0&&q->deficit==400&&q->extra_steam==1688);
    g->s.p.crown_mask|=1<<C_HEAT;
    grid_watch(g,out);
    CHECK(q->extra_steam==338+338+169);
    return true;
}

static bool stores(Game *g,GridWatch *out){
    fresh(g);
    Building *gas=site(g,B_GENERATOR,0),*bank=site(g,B_BATTERY,1);
    Building *vent=site(g,B_GEO,2),*load=site(g,B_ACCEL,3),*steam=site(g,B_TURBINE,4);
    CHECK(gas&&bank&&vent&&load&&steam);
    gas->fuel=9;
    bank->energy=19200;
    tick_factory(g);
    GridWatch *q=&out[gas->network];
    grid_watch(g,out);
    CHECK(q->generated==9&&q->demand==400&&q->deficit==231);
    CHECK(q->charged==19040&&q->capacity==19200&&q->banks==1);
    CHECK(q->vents==1&&q->generators==3&&q->night_deficit==397);
    gas->filter=M_OIL;
    CHECK(stock_add(gas,M_LIGHT_OIL,40)==40&&stock_add(gas,M_OIL,5)==5);
    CHECK(stock_add(steam,M_STEAM,999)==999);
    g->s.p.crown_mask|=1<<C_HEAT;
    grid_watch(g,out);
    CHECK(q->energy==19040+5*150*240*2+160*GRID_NIGHT);
    CHECK(q->fuel_watts==400&&q->extra_turbines==2&&!q->load);
    CHECK(gas->fuel==0&&stock_count(gas,M_LIGHT_OIL)==40);
    return true;
}

static bool transfers(Game *g,GridWatch *out){
    fresh(g);
    Building *a=site(g,B_TURBINE,1000),*load=site(g,B_COMPUTER,1001);
    CHECK(a&&load);
    tick_factory(g);
    int id=a->network;
    GridWatch *q=&out[id];
    g->s.p.sandbox=false;
    g->s.p.tech[T_DRONES]=false;
    g->s.p.amount[M_STEAM]=150;
    grid_watch(g,out);
    CHECK(q->remote==1&&!q->load&&!q->extra_turbines&&q->extra_steam==135);
    CHECK(!grid_refuel(g,id,135));
    g->s.p.tech[T_DRONES]=true;
    CHECK(stock_add(a,M_STONE,(STOCK-1)*BATCH)==(STOCK-1)*BATCH);
    load->level=3;a->level=1;
    tick_factory(g);
    g->s.p.amount[M_STEAM]=1200;
    grid_watch(g,out);
    CHECK(q->load==BATCH&&q->extra_steam==1080&&q->extra_turbines==1);
    a->filter=M_WATER;
    CHECK(!grid_refuel(g,id,BATCH));
    a->filter=0;a->status=PAUSED;
    CHECK(!grid_refuel(g,id,BATCH));
    a->status=IDLE;g->power_dirty=true;
    CHECK(!grid_refuel(g,id,BATCH));
    g->power_dirty=false;
    CHECK(grid_refuel(g,id,BATCH)==BATCH&&inventory(g,M_STEAM)==1200-BATCH);
    CHECK(stock_count(a,M_STONE)==(STOCK-1)*BATCH&&!grid_refuel(g,id,1));
    return true;
}

static bool scale(Game *g,GridWatch *out){
    fresh(g);
    g->s.used=MAX_BUILDINGS;
    for(int i=0;i<g->s.used;i++)g->s.buildings[i]=(Building){
        .kind=i%2?B_TURBINE:B_ACCEL,.x=(Pos)(i/2*10+i%2)*TILE,.recipe=-1,.level=3};
    rebuild_sites(g);
    tick_factory(g);
    CHECK(g->network_count==MAX_BUILDINGS/2);
    grid_watch(g,out);
    clock_t start=clock();
    for(int i=0;i<10;i++)grid_watch(g,out);
    double ms=1000.*(clock()-start)/CLOCKS_PER_SEC/10;
    for(int i=1;i<=g->network_count;i++)
        CHECK(out[i].network==i&&out[i].night_deficit==3200&&out[i].extra_turbines==12);
    printf("Grid forecast: %d sites on %d grids, %.3f CPU ms per refresh.\n",g->s.used,g->network_count,ms);
    // One grid with more stored energy than fits in signed 32-bit counters.
    for(int i=0;i<g->s.used;i++){
        Building *b=&g->s.buildings[i];
        b->kind=B_BATTERY;b->x=i*TILE;b->energy=bank_size(b);
    }
    rebuild_sites(g);
    tick_factory(g);
    grid_watch(g,out);
    CHECK(g->network_count==1&&out[1].capacity==48000LL*MAX_BUILDINGS);
    CHECK(out[1].charged==out[1].capacity);
    return true;
}

int test_gridwatch(void){
    Game *g=calloc(1,sizeof *g);
    GridWatch *out=calloc(MAX_BUILDINGS+1,sizeof *out);
    bool ok=g&&out&&night(g,out)&&roof(g,out)&&stores(g,out)&&transfers(g,out)&&scale(g,out);
    if(g)game_free(g);
    free(g);free(out);
    return !ok;
}
