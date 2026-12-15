#define _POSIX_C_SOURCE 200809L
#include "convoy.h"
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr,"Convoy %s line %d: %s\n",__func__,__LINE__,#test); return false; \
} } while (0)

static void play(Game *g,int ticks){
    while(ticks-->0)tick_game(g,0,0,false);
}

static bool reload(Game *g){
    char path[]="/tmp/timtech-convoy-XXXXXX";
    int fd=mkstemp(path);
    CHECK(fd>=0);
    close(fd);
    Progress before=g->s.p;
    bool ok=save_game(g,path)&&load_game(g,path);
    unlink(path);
    g->focus_rx=g->focus_ry=48;
    return ok&&!memcmp(&before,&g->s.p,sizeof before);
}

static bool install(Game *g,int kind,int offset){
    Point q=belt_site(g->w.seed,0,0);
    for(int j=0;j<COUNT(machines[kind].cost);j++){
        Stack s=machines[kind].cost[j];
        if(s.n)gain(g,s.id,s.n);
    }
    Building *b=place(g,kind,q.x+offset*TILE,q.y-TILE,0,false);
    CHECK(b&&!b->ghost);
    if (processor(b->kind)) b->recipe = STATION_DISPATCH;
    gain(g,P_PLATE,12);
    for(int j=0;j<3;j++)CHECK(upgrade_machine(g,b));
    return true;
}

static bool prepare(Game *g){
    game_init(g,2177,PLANET,false);
    g->silent=true;
    g->focus_rx=g->focus_ry=48;
    Progress *p=&g->s.p;
    p->tier=TIERS-1;
    memset(p->tech,1,sizeof p->tech);
    p->won=true;
    for(int i=0;i<COUNT(p->orbital);i++)p->orbital[i]=16;
    for(int i=0;i<BELT_COUNT;i++)p->belt_ore[i]=crown[i].ore;
    p->crown_mask=255;
    CHECK(crown_valid(g)&&port_valid(g)&&convoy_valid(g));
    CHECK(!convoy_set(g,-1,1)&&!convoy_set(g,SHIP_TYPES,1));
    CHECK(!convoy_set(g,CARRIER,-1)&&!convoy_set(g,CARRIER,9));
    CHECK(convoy_set(g,CARRIER,8)&&convoy_set(g,CARRIER,2)&&convoy_total(g)==2);
    CHECK(install(g,B_DEPOT,-1)&&install(g,B_FUSION,1));
    CHECK(stock_add(&g->s.buildings[1],M_DEUTERIUM,4)==4);
    CHECK(convoy_block(g)&&!convoy_start(g)&&convoy_lift(g)==-1);
    CHECK(install(g,B_ELEVATOR,0));
    p->crown_mask=127;
    CHECK(convoy_block(g)&&!convoy_start(g));
    p->crown_mask=255;
    CHECK(ship_start(g,FORGE)&&convoy_block(g)&&!convoy_start(g));
    convoy_pause(g);
    CHECK(p->port.active==FORGE+1);
    ship_pause(g);
    return true;
}

// The warehouse holds both carriers' ore. Only 13 units have fresh cuts.
// A partial delivery must survive pausing, removing the order and saving.
static bool partial(Game *g){
    Progress *p=&g->s.p;
    Starport *yard=&p->port;
    Stack bill[4];int cuts[2];
    convoy_bill(g,CARRIER,2,bill,cuts);
    CHECK(bill[0].n==24576&&bill[1].n==12288&&bill[2].n==144&&bill[3].n==192);
    CHECK(cuts[0]==24576&&cuts[1]==12288);
    gain(g,bill[0].id,24576);
    gain(g,bill[1].id,12288);
    gain(g,P_FRAME,4);
    p->belt_ore[ships[CARRIER].site[0]]+=13;
    CHECK(!convoy_block(g)&&convoy_start(g)&&!convoy_set(g,CARRIER,0));
    play(g,12);
    CHECK(p->cargo_sent==17&&yard->cargo[CARRIER][0]==13&&yard->cargo[CARRIER][2]==4);
    CHECK(inventory(g,bill[0].id)==24563&&!inventory(g,P_FRAME));
    CHECK(!yard->work[CARRIER]&&!ship_serial(g)&&p->convoy.running);
    convoy_pause(g);
    CHECK(!p->convoy.running&&!yard->active&&convoy_set(g,CARRIER,0));
    CHECK(!convoy_total(g)&&convoy_block(g)&&!convoy_start(g)&&reload(g));
    convoy_bill(g,CARRIER,2,bill,cuts);
    CHECK(bill[0].n==24563&&bill[1].n==12288&&bill[2].n==140&&bill[3].n==192);
    CHECK(cuts[0]==24563&&cuts[1]==12288);
    p->belt_ore[ships[CARRIER].site[0]]+=24562;
    p->belt_ore[ships[CARRIER].site[1]]+=12288;
    gain(g,P_FRAME,140);
    gain(g,P_MOTOR,192);
    gain(g,P_BATTERY,2);
    p->reserve_packs=2;
    CHECK(convoy_set(g,CARRIER,2)&&convoy_set(g,PROSPECTOR,1)&&convoy_set(g,FORGE,1));
    play(g,10);
    CHECK(p->cargo_sent==17&&!yard->active&&!yard->flight);
    return true;
}

// Power one full build, interrupt assembly, and verify fuel drawn for
// freight, assembly and the two machines on the same grid.
static bool build(Game *g){
    Progress *p=&g->s.p;
    Starport *yard=&p->port;
    Building *ring=&g->s.buildings[1];
    int before=ring->fuel;
    uint64_t start=p->elapsed;
    CHECK(convoy_start(g));
    play(g,50);
    int64_t work=yard->work[CARRIER];
    CHECK(ship_loaded(g,CARRIER)&&work>0&&work<ship_energy(g,CARRIER));
    CHECK(yard->active==CARRIER+1&&reload(g));
    CHECK(!ship_launch(g,CARRIER)&&p->convoy.running);
    convoy_pause(g);
    play(g,5);
    CHECK(!yard->active&&yard->work[CARRIER]==work&&convoy_start(g));
    ring->disabled=g->power_dirty=true;
    play(g,10);
    CHECK(yard->work[CARRIER]==work&&!ship_serial(g));
    ring->disabled=false;
    g->power_dirty=true;
    play(g,180);
    CHECK(yard->work[CARRIER]==ship_energy(g,CARRIER)&&!yard->flight);
    int idle=watts_used(g->s.buildings)+watts_used(g->s.buildings+2);
    CHECK(before-ring->fuel==idle*(int)(p->elapsed-start-10)+32*(12400-17)+2048*600);
    CHECK(p->cargo_sent==12400&&p->convoy.running&&convoy_total(g)==4);
    CHECK(convoy_lift(g)==2&&inventory(g,P_BATTERY)==2&&!ship_launch(g,CARRIER));
    // The ready carrier cannot launch, but other bays can still load.
    gain(g,P_ARRAY,1);
    play(g,6);
    CHECK(yard->cargo[PROSPECTOR][2]==1&&!yard->active&&!yard->flight);
    CHECK(!inventory(g,P_ARRAY)&&!ship_start(g,SAILSHIP)&&convoy_total(g)==4);
    return true;
}

static bool launch(Game *g){
    Progress *p=&g->s.p;
    Starport *yard=&p->port;
    Building *lift=&g->s.buildings[2],*ring=&g->s.buildings[1];
    lift->disabled=g->power_dirty=true;
    gain(g,P_BATTERY,1);
    play(g,4);
    CHECK(lift->progress==LIFT_CHARGE&&convoy_lift(g)==-1&&!yard->flight);
    lift->disabled=false;
    ring->disabled=g->power_dirty=true;
    play(g,4);
    CHECK(convoy_lift(g)==-1&&!yard->flight&&inventory(g,P_BATTERY)==3);
    lift->progress=0;
    ring->disabled=false;
    g->power_dirty=true;
    play(g,44);
    CHECK(lift->progress==LIFT_CHARGE-800&&convoy_lift(g)==-1&&!yard->flight);
    play(g,1);
    CHECK(yard->flight==CARRIER+1&&yard->launch_left==LAUNCH_TICKS&&!ship_serial(g));
    CHECK(!lift->progress&&inventory(g,P_BATTERY)==2&&p->convoy.left[CARRIER]==1);
    CHECK(convoy_total(g)==3&&p->convoy.running&&reload(g));
    Stack bill[4];int cuts[2];
    convoy_bill(g,CARRIER,1,bill,cuts);
    CHECK(bill[0].n==16384&&bill[1].n==8192&&bill[2].n==96&&bill[3].n==128);
    CHECK(cuts[0]==1&&!cuts[1]);
    convoy_pause(g);
    play(g,LAUNCH_TICKS-1);
    CHECK(yard->launch_left==1&&!ship_serial(g));
    play(g,3);
    CHECK(ship_rank(g,CARRIER)==1&&!p->convoy.running&&!yard->active&&!yard->flight);
    CHECK(p->cargo_sent==12401&&convoy_total(g)==3&&inventory(g,P_BATTERY)==2);
    return true;
}

static void supply(Game *g,int t){
    Stack bill[4];ship_bill(g,t,bill);
    for(int j=0;j<4;j++){
        int n=bill[j].n-g->s.p.port.cargo[t][j];
        gain(g,bill[j].id,n);
        if(j<2)g->s.p.belt_ore[ships[t].site[j]]+=n;
    }
}

static bool voyage(Game *g,int t,int packs){
    Starport *yard=&g->s.p.port;
    int serial=ship_serial(g),rank=ship_rank(g,t),orders=convoy_total(g);
    for(int i=0;i<900&&!yard->flight;i++)play(g,1);
    CHECK(yard->flight==t+1&&yard->launch_left==LAUNCH_TICKS&&convoy_total(g)==orders-1);
    CHECK(inventory(g,P_BATTERY)==packs&&!g->s.buildings[2].progress);
    CHECK(g->s.buildings[3].progress==LIFT_CHARGE);
    CHECK(ship_loaded(g,t)&&yard->work[t]==ship_energy(g,t)&&port_valid(g)&&convoy_valid(g));
    Stack bill[4];ship_bill(g,t,bill);
    for(int j=0;j<4;j++)CHECK(!inventory(g,bill[j].id));
    play(g,LAUNCH_TICKS-1);
    CHECK(yard->launch_left==1&&ship_serial(g)==serial&&ship_rank(g,t)==rank);
    play(g,1);
    CHECK(ship_rank(g,t)==rank+1&&ship_serial(g)==serial+1&&!yard->flight);
    return true;
}

// Skip an unfunded prospector, serve the forge before a second carrier,
// then wait for the last certified cut and the missing prospector cargo.
static bool rotation(Game *g){
    Progress *p=&g->s.p;
    CHECK(install(g,B_ELEVATOR,2));
    play(g,45);
    CHECK(convoy_lift(g)==2&&g->s.buildings[3].progress==LIFT_CHARGE);
    supply(g,FORGE);
    gain(g,P_BATTERY,3);
    CHECK(convoy_start(g)&&voyage(g,FORGE,4));
    play(g,240);
    CHECK(p->port.cargo[CARRIER][0]==16383&&ship_unproven(g,CARRIER,0)==1);
    CHECK(!p->port.work[CARRIER]&&inventory(g,M_FE_ORE)==1&&ship_serial(g)==2);
    p->belt_ore[ships[CARRIER].site[0]]++;
    CHECK(voyage(g,CARRIER,3));
    play(g,30);
    CHECK(p->convoy.running&&convoy_total(g)==1&&p->convoy.left[PROSPECTOR]==1);
    supply(g,PROSPECTOR);
    CHECK(voyage(g,PROSPECTOR,2));
    play(g,30);
    CHECK(!p->convoy.running&&!convoy_total(g)&&!p->port.active&&ship_serial(g)==4);
    CHECK(p->cargo_sent==3*12400+12320+12368&&inventory(g,P_BATTERY)==p->reserve_packs);
    return true;
}

// The forge has one completed rank. Eight more orders cost grades
// 2 through 8 plus another grade 8. Then simulate the final manual launch.
static bool limits(Game *g){
    Progress *p=&g->s.p;
    Stack bill[4];int cuts[2];
    convoy_bill(g,FORGE,8,bill,cuts);
    CHECK(bill[0].n==382*8192&&bill[1].n==382*4096);
    CHECK(bill[2].n==43*8&&bill[3].n==43*24);
    CHECK(cuts[0]==bill[0].n&&cuts[1]==bill[1].n);
    p->port.commissioned[FORGE]=999999;
    ship_bill(g,FORGE,bill);
    for(int j=0;j<4;j++){
        p->port.cargo[FORGE][j]=bill[j].n;
        if(j<2){
            int site=ships[FORGE].site[j];
            p->belt_ore[site]=crown[site].ore+(255ull+999992ull*128)*(8192>>j);
        }
    }
    p->port.work[FORGE]=ship_energy(g,FORGE);
    CHECK(port_valid(g)&&convoy_limit(g,FORGE)==1&&!convoy_set(g,FORGE,2));
    CHECK(convoy_set(g,FORGE,1)&&ship_launch(g,FORGE));
    CHECK(!convoy_total(g)&&!convoy_limit(g,FORGE)&&convoy_valid(g)&&reload(g));
    p->convoy.left[FORGE]=1;
    CHECK(!convoy_valid(g));
    p->convoy.left[FORGE]=0;
    play(g,LAUNCH_TICKS);
    CHECK(p->port.commissioned[FORGE]==1000000&&!convoy_set(g,FORGE,1));
    CHECK(port_valid(g)&&convoy_valid(g)&&inventory(g,P_BATTERY)==2);
    return true;
}

int test_convoy(void){
    Game *g=calloc(1,sizeof *g);
    if(!g)return 1;
    bool ok=prepare(g)&&partial(g)&&build(g)&&launch(g)&&rotation(g)&&limits(g);
    game_free(g);
    free(g);
    return !ok;
}

#include "yard_cases.h"
