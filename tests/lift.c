#define _POSIX_C_SOURCE 200809L
#include "lift.h"
#include "port.h"
#include "drones.h"
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr,"Lift %s line %d: %s\n",__func__,__LINE__,#test); return false; \
} } while (0)

static void play(Game *g,int ticks){
    while(ticks-->0)tick_game(g,0,0,false);
}

static void prepare(Game *g){
    game_init(g,2177,PLANET,false);
    g->silent=true;
    g->focus_rx=g->focus_ry=48;
    g->s.p.tier=TIERS-1;
    memset(g->s.p.tech,1,sizeof g->s.p.tech);
}

static bool reload(Game *g){
    char path[]="/tmp/timtech-lift-XXXXXX";
    int fd=mkstemp(path);
    CHECK(fd>=0);
    close(fd);
    bool ok=save_game(g,path)&&load_game(g,path);
    unlink(path);
    g->focus_rx=g->focus_ry=48;
    return ok;
}

static bool upgrade(Game *g,Building *b,int level){
    while(b->level<level){
        gain(g,P_PLATE,2*(b->level+1));
        CHECK(upgrade_machine(g,b)&&!inventory(g,P_PLATE));
    }
    return true;
}

static Building *install(Game *g,Point q,int offset,int kind,int level){
    for(int j=0;j<COUNT(machines[kind].cost);j++){
        Stack s=machines[kind].cost[j];
        if(s.n)gain(g,s.id,s.n);
    }
    Building *b=place(g,kind,q.x+offset*TILE,q.y-TILE,0,false);
    return b&&!b->ghost&&upgrade(g,b,level)?b:NULL;
}

static void disable(Game *g,Building *b,bool disabled){
    b->disabled=disabled;
    g->power_dirty=true;
    play(g,1);
}

static bool travel_checks(Game *g){
    prepare(g);
    Point a=belt_site(g->w.seed,0,0),b=belt_site(g->w.seed,2,0);
    CHECK(machines[B_ELEVATOR].tech==T_TELEPORT&&LIFT_CHARGE==36000);
    Building *left=install(g,a,0,B_ELEVATOR,0),*right=install(g,b,0,B_ELEVATOR,0);
    CHECK(left==g->s.buildings&&right==left+1);
    CHECK(!inventory(g,P_ANCHOR)&&!inventory(g,P_PLASMA)&&!inventory(g,P_SUPERCONDUCTOR));
    Building *first=install(g,a,1,B_TURBINE,0),*second=install(g,b,1,B_TURBINE,0);
    CHECK(first&&second&&stock_add(first,M_STEAM,100)==100&&stock_add(second,M_STEAM,100)==100);
    // Keep each depot connected even if its turbine shuts down.
    CHECK(install(g,a,2,B_POLE,0)&&install(g,b,2,B_POLE,0));
    CHECK(install(g,a,-1,B_DEPOT,0));
    play(g,1);
    CHECK(left->network!=right->network&&lift_linked(g,0)&&!lift_linked(g,1));
    CHECK(watts_used(left)==64&&g->lift_watts==1024);
    CHECK(left->progress==100&&!right->progress&&lift_nearest(g)==-1);
    Building *depot=install(g,b,-1,B_DEPOT,0);
    CHECK(depot);
    play(g,179);
    CHECK(left->progress==18000&&right->progress==17900);
    disable(g,second,true);
    play(g,9);
    CHECK(right->network==depot->network&&!lift_linked(g,1));
    CHECK(left->progress==19000&&right->progress==17900);
    CHECK(reload(g)&&second->disabled&&left->progress==19000&&right->progress==17900);
    disable(g,second,false);
    play(g,179);
    CHECK(left->progress==LIFT_CHARGE&&right->progress==LIFT_CHARGE-100);
    warp(g,a.x+8,a.y);
    CHECK(lift_nearest(g)==0&&lift_block(g,0,1)&&!lift_ride(g,0,1));
    warp(g,b.x+8,b.y);
    CHECK(lift_nearest(g)==1&&lift_block(g,1,0)&&!lift_ride(g,1,0));
    CHECK(left->progress==LIFT_CHARGE&&right->progress==LIFT_CHARGE-100);
    play(g,1);
    CHECK(right->progress==LIFT_CHARGE&&!lift_block(g,1,0));
    CHECK(!lift_ride(g,0,1)&&!lift_ride(g,1,1)&&!lift_ride(g,1,-1));
    warp(g,b.x+8+113,b.y);
    CHECK(lift_nearest(g)==-1&&!lift_ride(g,1,0));
    warp(g,b.x+8+112,b.y);
    CHECK(lift_nearest(g)==1&&!lift_block(g,1,0));
    warp(g,b.x+8,b.y);
    g->s.p.tech[T_TELEPORT]=false;
    CHECK(!lift_ride(g,1,0));
    g->s.p.tech[T_TELEPORT]=true;
    disable(g,left,true);
    CHECK(!lift_ride(g,1,0)&&!lift_linked(g,0));
    disable(g,left,false);
    disable(g,depot,true);
    CHECK(!lift_linked(g,1)&&!lift_ride(g,1,0)&&g->lift_watts==1024);
    disable(g,depot,false);
    disable(g,first,true);
    CHECK(!lift_ride(g,1,0));
    disable(g,first,false);
    CHECK(left->progress==LIFT_CHARGE&&right->progress==LIFT_CHARGE);
    CHECK(!inventory(g,P_BATTERY)&&!g->s.p.fold_charge);
    g->s.p.transport_cooldown=1;
    CHECK(!lift_ride(g,1,0));
    play(g,1);
    CHECK(lift_ride(g,1,0)&&lift_nearest(g)==0);
    CHECK(g->s.bot.x==left->x+8&&g->s.bot.y==left->y+16&&!g->s.bot.jet);
    CHECK(!left->progress&&!right->progress&&g->s.p.transport_cooldown==30);
    CHECK(reload(g)&&g->s.p.transport_cooldown==30&&!left->progress&&!right->progress);
    play(g,29);
    CHECK(g->s.p.transport_cooldown==1&&!lift_ride(g,0,1));
    play(g,1);
    CHECK(!g->s.p.transport_cooldown&&!lift_ride(g,0,1));

    // A 160 W turbine covers exactly 8/13 of a 256 W lift and a 4 W depot.
    CHECK(upgrade(g,left,2)&&watts_used(left)==256&&lift_capacity(left)==4096);
    play(g,13);
    CHECK(g->networks[left->network].demand==260&&g->networks[left->network].generated==160);
    CHECK(left->progress==3000+8*400&&right->progress==4300);
    play(g,317);
    gain(g,P_BATTERY,1);
    CHECK(lift_ride(g,0,1)&&inventory(g,P_BATTERY)==1&&!g->s.p.fold_charge);
    CHECK(!left->progress&&!right->progress&&g->s.bot.x==right->x+8&&g->s.bot.y==right->y+16);
    return true;
}

// Start after the Crown. Cut both ore lots from the belt and pay for
// freight and assembly through two independently fuelled depot grids.
static bool carrier(Game *g){
    prepare(g);
    Progress *p=&g->s.p;
    p->won=true;
    for(int i=0;i<COUNT(p->orbital);i++)p->orbital[i]=16;
    for(int i=0;i<BELT_COUNT;i++)p->belt_ore[i]=crown[i].ore;
    p->crown_mask=255;
    CHECK(crown_valid(g)&&port_open(g)&&ship_rate(g,CARRIER)==2048);
    Building *ring[2],*lift[2];
    Stack bill[4];
    ship_bill(g,CARRIER,bill);
    int units=0;
    for(int i=0;i<2;i++){
        int site=ships[CARRIER].site[i];
        Point q=belt_site(g->w.seed,site,0);
        CHECK(install(g,q,-1,B_DEPOT,3)&&install(g,q,2,B_POLE,0));
        ring[i]=install(g,q,1,B_FUSION,3);
        lift[i]=install(g,q,0,B_ELEVATOR,0);
        CHECK(ring[i]&&lift[i]&&stock_add(ring[i],M_DEUTERIUM,1)==1);
        CHECK(belt_mark(g,site,true)==i);
        gain(g,P_DRONE,2048);
        gain(g,P_BATTERY,2);
        CHECK(!wing_order(g,i,bill[i].id,2048,bill[i].n,true));
        gain(g,bill[i+2].id,bill[i+2].n);
        units+=bill[i].n+bill[i+2].n;
    }
    for(int t=0;t<3000&&p->delivered<12288;t++)play(g,1);
    CHECK(p->drone_ore==12288&&p->delivered==12288&&g->network_count==2);
    CHECK(!ship_unproven(g,CARRIER,0)&&!ship_unproven(g,CARRIER,1));
    CHECK(afford(g,bill,4,1)&&ship_start(g,CARRIER));
    int before=ring[0]->fuel+ring[1]->fuel;
    play(g,1);
    CHECK(g->lift_watts==2048&&g->port_capacity==6144&&g->port_watts==4096&&p->cargo_sent==128);
    disable(g,lift[0],true);
    CHECK(g->lift_watts==1024&&g->port_watts==3072&&p->cargo_sent==224);
    disable(g,lift[1],true);
    CHECK(!g->lift_watts&&g->port_watts==2048&&p->cargo_sent==288);
    CHECK(before-ring[0]->fuel-ring[1]->fuel==288*32+6*32+3*64);
    for(int i=0;i<2;i++){
        lift[i]->disabled=false;
        CHECK(upgrade(g,lift[i],3)&&lift_capacity(lift[i])==8192&&watts_used(lift[i])==512);
    }
    before=ring[0]->fuel+ring[1]->fuel;
    int remaining=units-288;
    int loading=(remaining+511)/512;
    play(g,loading-1);
    CHECK(g->lift_watts==16384&&g->port_capacity==20480&&ship_rate(g,CARRIER)==16384);
    CHECK(g->port_watts==16384&&p->cargo_sent==288u+512u*(loading-1)&&!ship_loaded(g,CARRIER));
    play(g,1);
    CHECK(ship_loaded(g,CARRIER)&&p->cargo_sent==(uint64_t)units&&!p->port.work[CARRIER]);
    for(int i=0;i<4;i++)CHECK(!inventory(g,bill[i].id)&&p->port.cargo[CARRIER][i]==bill[i].n);
    CHECK(before-ring[0]->fuel-ring[1]->fuel==remaining*32+loading*2*(512+32));

    // One unpowered grid contributes no assembly work. Restoring it
    // must still require the last half tick of the original energy bill.
    before=ring[0]->fuel+ring[1]->fuel;
    int64_t energy=ship_energy(g,CARRIER);
    CHECK(energy==2048*20*3000);
    disable(g,ring[1],true);
    CHECK(g->port_watts==8192&&p->port.work[CARRIER]==819200);
    CHECK(reload(g)&&p->port.work[CARRIER]==819200);
    disable(g,ring[1],false);
    play(g,73);
    CHECK(p->port.work[CARRIER]==energy-819200&&!ship_launch(g,CARRIER));
    play(g,1);
    CHECK(p->port.work[CARRIER]==energy&&ship_launch(g,CARRIER));
    CHECK(before-ring[0]->fuel-ring[1]->fuel==energy/100+(75*2+1)*(512+32));
    play(g,LAUNCH_TICKS);
    CHECK(ship_rank(g,CARRIER)==1&&port_valid(g));
    return true;
}

int test_lift(void){
    Game *g=calloc(1,sizeof *g);
    if(!g)return 1;
    bool ok=travel_checks(g);
    game_free(g);
    if(ok){ok=carrier(g);game_free(g);}
    free(g);
    return !ok;
}
