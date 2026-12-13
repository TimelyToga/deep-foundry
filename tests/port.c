#define _POSIX_C_SOURCE 200809L
#include "port.h"
#include "drones.h"
#include <inttypes.h>
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr,"Starport %s line %d: %s\n",__func__,__LINE__,#test); return false; \
} } while (0)

enum { CREW=2048, PACKS=5, FUEL_UNITS=4 };

static void play(Game *g,int ticks){
    while(ticks-->0)tick_game(g,0,0,false);
}

static bool reload(Game *g){
    char path[]="/tmp/timtech-ship-XXXXXX";
    int fd=mkstemp(path);
    CHECK(fd>=0);
    close(fd);
    Progress before=g->s.p;
    bool ok=save_game(g,path)&&load_game(g,path);
    unlink(path);
    CHECK(ok&&!memcmp(&before,&g->s.p,sizeof before));
    g->focus_rx=g->focus_ry=48;
    return true;
}

static Building *install(Game *g,Point q,int offset,int kind,int level){
    for(int i=0;i<COUNT(machines[kind].cost);i++){
        Stack s=machines[kind].cost[i];
        if(s.n)gain(g,s.id,s.n);
    }
    Building *b=place(g,kind,q.x+offset*TILE,q.y-TILE,0,false);
    if(!b||b->ghost)return NULL;
    gain(g,P_PLATE,level*(level+1));
    for(int i=0;i<level;i++)if(!upgrade_machine(g,b))return NULL;
    return b;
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
    p->crown_mask=127;
    CHECK(!ship_start(g,CARRIER)&&!ship_launch(g,CARRIER));
    p->crown_mask=255;
    CHECK(crown_valid(g)&&port_open(g)&&port_valid(g)&&wing_limit(g)==CREW);
    for(int i=0;i<BELT_COUNT;i++){
        Point q=belt_site(g->w.seed,i,0);
        CHECK(belt_mark(g,i,true)==i);
        CHECK(install(g,q,-1,B_DEPOT,3)==&g->s.buildings[2*i]);
        Building *source=install(g,q,1,B_FUSION,2);
        CHECK(source==&g->s.buildings[2*i+1]);
        CHECK(stock_add(source,M_DEUTERIUM,FUEL_UNITS)==FUEL_UNITS);
    }
    for(int id=1;id<ITEM_COUNT;id++)CHECK(inventory(g,id)==(id==M_WOOD?32:0));
    gain(g,P_DRONE,BELT_COUNT*CREW);
    gain(g,P_BATTERY,BELT_COUNT*PACKS);
    return true;
}

static bool mine(Game *g){
    Progress *p=&g->s.p;
    uint64_t target=p->drone_ore;
    for(int t=0;t<SHIP_TYPES;t++){
        Stack bill[4];
        ship_bill(g,t,bill);
        for(int j=0;j<2;j++){
            int i=ships[t].site[j];
            CHECK(!inventory(g,bill[j].id)&&ship_unproven(g,t,j)==bill[j].n);
            CHECK(!wing_order(g,i,bill[j].id,CREW,bill[j].n,true));
            target+=bill[j].n;
        }
    }
    CHECK(!inventory(g,P_DRONE));
    int peak=0;
    for(int i=0;i<3000&&p->delivered<target;i++){
        int before=inventory(g,M_FE_ORE);
        play(g,1);
        peak=max_i(peak,inventory(g,M_FE_ORE)-before);
    }
    CHECK(peak==128*(1+ship_rank(g,CARRIER)));
    CHECK(p->drone_ore==target&&p->delivered==target&&inventory(g,P_DRONE)==BELT_COUNT*CREW);
    int charge=0;
    for(int i=0;i<BELT_COUNT;i++){
        Id ore=asteroids[i].ore;
        CHECK(p->belt_ore[i]==crown[i].ore+p->harvested[ore]);
        CHECK(!p->wings[i].drones&&!p->wing_lot[i]);
        charge+=p->wings[i].charge;
    }
    CHECK(target+charge==(uint64_t)(BELT_COUNT*PACKS-inventory(g,P_BATTERY))*wing_pack(g));
    return wings_valid(g);
}

// A warehouse full of ore cannot replace the cuts used for the Crown or
// the preceding ship. Remove these imports before dispatching the wings.
static bool reject_imports(Game *g){
    Progress *p=&g->s.p;
    Stack bill[4];
    ship_bill(g,CARRIER,bill);
    uint64_t sent=p->cargo_sent;
    for(int j=0;j<2;j++)gain(g,bill[j].id,bill[j].n);
    CHECK(afford(g,bill,2,1)&&ship_start(g,CARRIER));
    play(g,3);
    CHECK(!g->port_watts&&p->cargo_sent==sent&&afford(g,bill,2,1));
    ship_pause(g);
    pay(g,bill,2,1);
    p->port.cargo[CARRIER][0]++;
    CHECK(!port_valid(g));
    p->port.cargo[CARRIER][0]--;
    return port_valid(g);
}

static void power_up(Game *g,int grids){
    for(int i=0;i<BELT_COUNT;i++)g->s.buildings[2*i+1].disabled=i>=grids;
    g->power_dirty=true;
}

static int64_t fuel_left(Game *g){
    int64_t fuel=0;
    for(int i=0;i<BELT_COUNT;i++){
        Building *source=&g->s.buildings[2*i+1];
        fuel+=source->fuel+(int64_t)stock_count(source,M_DEUTERIUM)*3000*machines[B_FUSION].watts;
    }
    return fuel;
}

static bool interruption(Game *g){
    Starport *yard=&g->s.p.port;
    CHECK(yard->work[CARRIER]==0);
    power_up(g,4);
    play(g,1);
    CHECK(g->port_watts==1024&&yard->work[CARRIER]==102400);
    for(int i=0;i<BELT_COUNT;i++){
        Building *dock=&g->s.buildings[2*i];
        Network grid=g->networks[dock->network];
        CHECK(grid.port==256&&grid.demand==256+watts_used(dock));
        CHECK(grid.generated==(i<4?grid.demand:0));
    }
    power_up(g,0);
    play(g,8);
    CHECK(!g->port_watts&&yard->work[CARRIER]==102400);
    ship_pause(g);
    power_up(g,8);
    CHECK(ship_start(g,PROSPECTOR)&&!ship_launch(g,CARRIER));
    play(g,1);
    CHECK(yard->cargo[PROSPECTOR][0]==64&&yard->work[CARRIER]==102400);
    ship_pause(g);
    CHECK(reload(g)&&ship_start(g,CARRIER));
    play(g,1);
    CHECK(g->port_watts==2048&&yard->work[CARRIER]==307200);
    return true;
}

static bool commission_ship(Game *g,int t){
    Progress *p=&g->s.p;
    Starport *yard=&p->port;
    int prior=ship_rank(g,t),serial=ship_serial(g);
    bool first=!serial;
    Stack bill[4];
    ship_bill(g,t,bill);
    int left=0;
    for(int j=0;j<4;j++){
        if(j>=2)gain(g,bill[j].id,bill[j].n);
        else CHECK(!ship_unproven(g,t,j));
        CHECK(inventory(g,bill[j].id)+yard->cargo[t][j]==bill[j].n);
        left+=inventory(g,bill[j].id);
    }
    uint64_t sent=p->cargo_sent;
    int64_t fuel=fuel_left(g),start=p->elapsed;
    CHECK(ship_start(g,t)&&!ship_start(g,(t+1)%SHIP_TYPES)&&!ship_launch(g,t));
    int watts=2048*(1+prior);
    int loading=(left*32+watts-1)/watts;
    play(g,loading-1);
    CHECK(!ship_loaded(g,t)&&!yard->work[t]);
    CHECK((p->cargo_sent-sent)*32==(uint64_t)(loading-1)*watts);
    if(first)CHECK(reload(g));
    play(g,1);
    CHECK(ship_loaded(g,t)&&!yard->work[t]&&p->cargo_sent==sent+left);
    for(int j=0;j<4;j++)CHECK(yard->cargo[t][j]==bill[j].n&&!inventory(g,bill[j].id));
    int64_t energy=(int64_t)watts*(20+6*prior)*3000;
    CHECK(energy==ship_energy(g,t));
    if(first)CHECK(interruption(g));
    int ticks=(int)((energy-yard->work[t]-1)/(100*watts));
    play(g,ticks);
    CHECK(yard->active==t+1&&yard->work[t]<energy&&!ship_launch(g,t));
    play(g,1);
    CHECK(!yard->active&&yard->work[t]==energy&&!ship_start(g,t));
    yard->active=t+1;
    CHECK(!port_valid(g));
    yard->active=0;
    CHECK(ship_launch(g,t)&&!ship_launch(g,t)&&!ship_start(g,(t+1)%SHIP_TYPES));
    play(g,90);
    CHECK(yard->flight==t+1&&yard->launch_left==90);
    if(first)CHECK(reload(g));
    play(g,89);
    CHECK(ship_rank(g,t)==prior&&ship_serial(g)==serial&&yard->launch_left==1);
    play(g,1);
    CHECK(ship_rank(g,t)==prior+1&&ship_serial(g)==serial+1);
    CHECK(!yard->flight&&!yard->launch_left&&!yard->work[t]&&!yard->freight[t]);
    for(int j=0;j<4;j++)CHECK(!yard->cargo[t][j]);
    CHECK(!ship_launch(g,t)&&port_valid(g));
    // The first interruption loses four depot-ticks then eight whole grids
    // for eight ticks. It also pays for 64 units of the next ship's bill.
    int64_t depots=(p->elapsed-start)*BELT_COUNT-(first?4+8*8:0);
    CHECK(fuel-fuel_left(g)==32*depots+32*(int64_t)(p->cargo_sent-sent)+energy/100);
    return true;
}

static bool bonuses(Game *g,int ranks,int capacity){
    CHECK(storage_capacity(g,M_STONE)==capacity*(1+ranks));
    Building drill={.kind=B_DRILL},synth={.kind=B_SYNTH};
    CHECK(drill_depth(g,&drill)==64*17+128*ranks);
    int ri=recipe_for(g,P_KEY,false);
    CHECK(ri>=0&&recipes[ri].machine==B_SYNTH);
    CHECK(recipe_ticks(g,&synth,ri)==(recipes[ri].ticks+4+ranks)/(5+ranks));
    CHECK(recipe_ticks(g,NULL,ri)==recipes[ri].ticks);
    CHECK(wing_reach(g)==131072*(1+ranks));
    return true;
}

static bool field_checks(Game *g){
    Progress *p=&g->s.p;
    // A search for absent tungsten at Ferrum measures the scan budget.
    CHECK(!wing_assign(g,0,M_W_ORE,1,1));
    play(g,MAX_MARKS);
    CHECK(p->wings[0].scanned==(2048+64)*(2+ship_rank(g,PROSPECTOR))/2);
    CHECK(!wing_recall(g,0));
    int packs=inventory(g,P_BATTERY);
    Mark m=g->s.marks[0];
    CHECK(travel(g,m.x,m.y)&&inventory(g,P_BATTERY)==packs-1);
    CHECK(p->fold_charge==ship_rank(g,SAILSHIP)&&reload(g));
    // Removing the entire factory must invalidate the last tick's grids.
    gain(g,P_MOTOR,128);
    CHECK(ship_start(g,CARRIER));
    play(g,1);
    CHECK(g->port_watts>0);
    while(g->s.used)CHECK(remove_building(g,&g->s.buildings[g->s.used-1]));
    uint64_t sent=p->cargo_sent;
    play(g,3);
    CHECK(!g->network_count&&!g->port_watts&&!g->port_capacity&&p->cargo_sent==sent);
    ship_pause(g);
    return true;
}

// Synthetic history for arithmetic and validation only. Never tick this world.
static bool limits(Game *g){
    Progress *p=&g->s.p;
    Starport *yard=&p->port;
    const int trips[]={7,8,9,1000000};
    for(int k=0;k<COUNT(trips);k++){
        int n=trips[k];
        yard->commissioned[FORGE]=n;
        Stack bill[4];
        ship_bill(g,FORGE,bill);
        CHECK(ship_rank(g,FORGE)==min_i(n,8));
        CHECK(bill[0].n==1048576&&bill[1].n==524288&&bill[2].n==64&&bill[3].n==192);
        CHECK(ship_watts(g,FORGE)==16384&&ship_seconds(g,FORGE)==62);
        CHECK(ship_energy(g,FORGE)==INT64_C(3047424000));
        for(int j=0;j<2;j++){
            int i=ships[FORGE].site[j];
            p->belt_ore[i]=crown[i].ore+127*(8192>>j)+(uint64_t)(n-7)*bill[j].n;
        }
        for(int j=0;j<2;j++){
            int i=ships[FORGE].site[j];
            CHECK(ship_unproven(g,FORGE,j)==bill[j].n&&port_valid(g));
            p->belt_ore[i]--;
            CHECK(!port_valid(g));
            p->belt_ore[i]++;
        }
    }
    CHECK(!ship_start(g,FORGE));
    yard->active=FORGE+1;
    CHECK(!port_valid(g));
    yard->active=0;
    Stack bill[4];
    ship_bill(g,FORGE,bill);
    for(int j=0;j<4;j++)yard->cargo[FORGE][j]=bill[j].n;
    for(int j=0;j<2;j++)p->belt_ore[ships[FORGE].site[j]]+=bill[j].n;
    yard->work[FORGE]=ship_energy(g,FORGE);
    CHECK(port_valid(g)&&!ship_launch(g,FORGE));
    yard->flight=FORGE+1;
    yard->launch_left=1;
    CHECK(!port_valid(g));
    return true;
}

static bool trial(Game *g,bool scale){
    CHECK(prepare(g));
    int capacity=storage_capacity(g,M_STONE);
    CHECK(bonuses(g,0,capacity));
    for(int n=1;n<=(scale?2:1);n++){
        CHECK(reject_imports(g)&&mine(g));
        for(int t=0;t<SHIP_TYPES;t++)CHECK(commission_ship(g,t));
        CHECK(bonuses(g,n,capacity));
        CHECK(g->s.p.drone_ore==49152u*((1u<<n)-1));
        CHECK(g->s.p.cargo_sent==g->s.p.drone_ore+288*n*(n+1)/2);
        printf("%d ships, %" PRIu64 " ore, %" PRIu64 " units shipped, %" PRIu64 " ticks\n",
               ship_serial(g),g->s.p.drone_ore,g->s.p.cargo_sent,g->s.p.elapsed);
    }
    return reject_imports(g)&&field_checks(g)&&limits(g);
}

int test_starport(void){
    Game *g=calloc(1,sizeof *g);
    if(!g)return 1;
    const char *scale=getenv("TIMTECH_SCALE");
    bool ok=trial(g,scale&&!strcmp(scale,"1"));
    game_free(g);
    free(g);
    return !ok;
}
