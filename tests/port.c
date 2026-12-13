#define _POSIX_C_SOURCE 200809L
#include "mining_plan.h"
#include <inttypes.h>
#include <time.h>
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr,"Starport %s line %d: %s\n",__func__,__LINE__,#test); return false; \
} } while (0)

enum { CREW=2048, PACKS=5, FUEL_UNITS=4, CREWS_PER_ORE=4 };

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

static bool campaign(Game *g){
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
    return true;
}

static bool prepare(Game *g){
    CHECK(campaign(g));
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
    // Survey slots are staggered, but even the first scan costs a full period.
    play(g,MAX_MARKS-1);
    CHECK(!p->wings[0].scanned&&p->wing_power[0]==100*(MAX_MARKS-1));
    play(g,MAX_MARKS-p->elapsed%MAX_MARKS);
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

static double now(void){
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return t.tv_sec+t.tv_nsec/1e9;
}

// Verify delivery against actual energy from all eight grids. Each reactor
// has enough fuel to run continuously at full load across refills.
static bool launch_forge(Game *g,const Stack bill[4]){
    Progress *p=&g->s.p;
    Starport *yard=&p->port;
    int64_t fuel=fuel_left(g),generated=0,freight=0,work=0;
    uint64_t start=p->elapsed,loaded=0;
    int partial=0;
    for(int j=2;j<4;j++)gain(g,bill[j].id,bill[j].n);
    CHECK(!p->cargo_sent&&ship_start(g,FORGE));
    while(yard->active&&p->elapsed-start<6000){
        play(g,1);
        int power=0;
        for(int k=1;k<=g->network_count;k++){
            Network grid=g->networks[k];
            power+=grid.port*grid.percent;
            generated+=grid.generated;
            partial+=grid.percent<100;
        }
        CHECK(power>0&&power<=16384*100&&!partial);
        if(!loaded){
            freight+=power;
            CHECK(freight==3200*(int64_t)p->cargo_sent+yard->freight[FORGE]);
            if(ship_loaded(g,FORGE))loaded=p->elapsed;
        }else work+=power;
        CHECK(yard->work[FORGE]==(work<ship_energy(g,FORGE)?work:ship_energy(g,FORGE)));
    }
    CHECK(loaded&&yard->freight[FORGE]<100&&work>=INT64_C(3047424000)&&work<INT64_C(3047424100));
    CHECK(generated==fuel-fuel_left(g));
    for(int j=0;j<4;j++)CHECK(!inventory(g,bill[j].id)&&yard->cargo[FORGE][j]==bill[j].n);
    CHECK(ship_launch(g,FORGE)&&!ship_launch(g,FORGE));
    printf("Loading %" PRIu64 ", assembly %" PRIu64 ", flight %d ticks, %d partial grid-ticks\n",
           loaded-start,p->elapsed-loaded,LAUNCH_TICKS,partial);
    play(g,LAUNCH_TICKS-1);
    CHECK(ship_rank(g,FORGE)==7&&yard->launch_left==1);
    play(g,1);
    CHECK(!yard->flight&&ship_serial(g)==29&&ship_rank(g,FORGE)==8&&port_valid(g));
    CHECK(fuel-fuel_left(g)==generated+32*BELT_COUNT*LAUNCH_TICKS);
    return true;
}

static bool plan_voyage(Game *g,const Stack bill[4],const Pos sectors[BELT_COUNT]){
    MiningPlan plan;
    Progress before=g->s.p;
    Mark marks[MAX_MARKS];
    memcpy(marks,g->s.marks,sizeof marks);
    mining_plan(g,FORGE,8,2048,1,&plan);
    CHECK(!memcmp(marks,g->s.marks,sizeof marks)&&!memcmp(&before,&g->s.p,sizeof before));
    if(plan.blocked)fprintf(stderr,"Mining plan blocked: %s\n",plan.blocked);
    CHECK(!plan.blocked&&plan.count==BELT_COUNT);
    CHECK(plan.assigned==16384&&plan.watts==32800&&plan.cells==260&&plan.first_cells==8);
    for(int j=0;j<2;j++)CHECK(!plan.incoming[j]&&!plan.shortfall[j]&&plan.scheduled[j]==bill[j].n);
    bool used[BELT_COUNT]={false};
    for(int k=0;k<plan.count;k++){
        MiningRun r=plan.runs[k];
        int i=r.mark;
        CHECK(i>=0&&i<BELT_COUNT&&!used[i]);
        used[i]=true;
        CHECK(r.established&&r.sector==sectors[i]&&r.depot==2*i);
        CHECK(r.drones==CREW&&r.lane==i/CREWS_PER_ORE&&r.quota==bill[r.lane].n/CREWS_PER_ORE);
        CHECK(r.cells==(r.quota+wing_pack(g)-1)/wing_pack(g));
    }
    int packs=inventory(g,P_BATTERY);
    const char *error=send_mining_plan(g,&plan);
    if(error)fprintf(stderr,"Mining plan rejected: %s\n",error);
    CHECK(!error&&inventory(g,P_BATTERY)==packs-1);
    CHECK(!memcmp(marks,g->s.marks,sizeof marks));
    for(int i=0;i<BELT_COUNT;i++){
        Wing *w=&g->s.p.wings[i];
        Stack item=bill[i/CREWS_PER_ORE];
        CHECK(w->raw==item.id&&w->drones==CREW&&w->goal==item.n/CREWS_PER_ORE);
        CHECK(g->wing_dock[i]==2*i&&g->s.p.wing_lot[i]==w->goal&&g->s.p.wing_step[i]==1);
    }
    CHECK(send_mining_plan(g,&plan)&&inventory(g,P_BATTERY)==packs-1);
    return true;
}

// Each of eight isolated grids powers a different route. Four crews share
// each ore quota. Only the previous seven ranks have supplied cut history.
static bool voyage(Game *g,bool planned){
    enum { PACK_SUPPLY=400, FUEL_SUPPLY=128, SPACING=16 };
    double start=now();
    CHECK(campaign(g));
    Progress *p=&g->s.p;
    for(int t=0;t<SHIP_TYPES;t++){
        p->port.commissioned[t]=7;
        for(int j=0;j<2;j++)p->belt_ore[ships[t].site[j]]+=127*(8192>>j);
    }
    Stack bill[4];
    ship_bill(g,FORGE,bill);
    CHECK(port_valid(g)&&bill[0].n==1048576&&bill[1].n==524288);
    for(int j=0;j<2;j++)CHECK(ship_unproven(g,FORGE,j)==bill[j].n);
    uint64_t total=bill[0].n+bill[1].n;
    gain(g,P_DRONE,BELT_COUNT*CREW);
    gain(g,P_BATTERY,PACK_SUPPLY);
    Pos sectors[BELT_COUNT];
    int64_t generated=0;
    for(int i=0;i<BELT_COUNT;i++){
        int site=ships[FORGE].site[i/CREWS_PER_ORE];
        sectors[i]=p->belt_sector=i*SPACING;
        p->belt_target=site;
        Point q=belt_site(g->w.seed,site,sectors[i]);
        CHECK(belt_land(g,site)&&belt_mark(g,site,true)==i);
        CHECK(install(g,q,-1,B_DEPOT,3)==&g->s.buildings[2*i]);
        Building *source=install(g,q,1,B_FUSION,2);
        CHECK(source==&g->s.buildings[2*i+1]);
        CHECK(stock_add(source,M_DEUTERIUM,FUEL_SUPPLY)==FUEL_SUPPLY);
        CHECK(p->transport_cooldown==60);
        play(g,60);
        generated+=60*32*(i+1);
    }
    CHECK(travel(g,38,0)&&p->belt_flights==8&&!p->fold_charge);
    CHECK(inventory(g,P_BATTERY)==PACK_SUPPLY-1);
    int64_t supplied=(int64_t)BELT_COUNT*FUEL_SUPPLY*3000*machines[B_FUSION].watts;
    CHECK(fuel_left(g)+generated==supplied);
    if(planned){
        CHECK(plan_voyage(g,bill,sectors));
    }else for(int i=0;i<BELT_COUNT;i++){
        Stack item=bill[i/CREWS_PER_ORE];
        CHECK(!wing_order(g,i,item.id,CREW,item.n/CREWS_PER_ORE,true));
        p->wing_step[i]=1;
    }
    CHECK(!inventory(g,P_DRONE)&&wings_valid(g));
    int hops=0,trips=0,landed=0;
    uint64_t setup=p->elapsed;
    double ready=now();
    while(p->delivered<total&&p->elapsed<150000){
        int i=(p->elapsed+1)%MAX_MARKS;
        Wing *w=&p->wings[i];
        int cargo=w->cargo,packs=inventory(g,P_BATTERY);
        uint64_t before=p->drone_ore;
        play(g,1);
        CHECK(!g->w.io_error&&g->network_count==BELT_COUNT);
        int pending=0;
        for(int k=0;k<BELT_COUNT;k++){
            Building *dock=&g->s.buildings[2*k];
            Network grid=g->networks[dock->network];
            CHECK(grid.generated==grid.demand);
            generated+=grid.generated;
            pending+=p->wings[k].cargo+stock_count(dock,bill[k/CREWS_PER_ORE].id);
        }
        CHECK(p->drone_ore==p->delivered+pending);
        if(i>=BELT_COUNT)continue;
        if(p->drone_ore>before){
            CHECK(!cargo&&w->cargo&&p->drone_ore-before==(uint64_t)w->cargo);
            CHECK(matter(&g->w,w->source.x,w->source.y)==M_AIR);
            trips++;
        }
        if(cargo&&!w->cargo)landed++;
        Pos sector;
        int j=i/CREWS_PER_ORE;
        CHECK(wing_belt(g,i,bill[j].id,&sector)==ships[FORGE].site[j]);
        CHECK(g->wing_status[i]!=W_RANGE&&g->wing_status[i]!=W_FUEL);
        if(sector!=sectors[i]){
            CHECK(sector==sectors[i]+1&&sector<(i+1)*SPACING);
            CHECK(!cargo&&!w->cargo&&inventory(g,P_BATTERY)==packs-1);
            sectors[i]=sector;
            hops++;
        }
    }
    CHECK(p->drone_ore==total&&p->delivered==total&&trips==landed&&hops>=BELT_COUNT);
    CHECK(inventory(g,P_DRONE)==BELT_COUNT*CREW&&wings_valid(g)&&fuel_left(g)+generated==supplied);
    int charge=0;
    for(int i=0;i<BELT_COUNT;i++){
        CHECK(!p->wings[i].drones&&!p->wing_step[i]&&!p->wing_lot[i]);
        CHECK(g->s.buildings[2*i].made==(uint64_t)bill[i/CREWS_PER_ORE].n/CREWS_PER_ORE);
        charge+=p->wings[i].charge;
    }
    int mining=PACK_SUPPLY-1-planned-hops-inventory(g,P_BATTERY);
    CHECK(total+charge==(uint64_t)mining*wing_pack(g));
    for(int j=0;j<2;j++){
        CHECK(p->harvested[bill[j].id]==(uint64_t)bill[j].n);
        CHECK(inventory(g,bill[j].id)==bill[j].n&&!ship_unproven(g,FORGE,j));
    }
    double loaded=now();
    uint64_t mining_ticks=p->elapsed-setup;
    CHECK(launch_forge(g,bill));
    CHECK(ship_rank(g,FORGE)==8&&p->cargo_sent==total+256);
    for(int j=0;j<2;j++)CHECK(ship_unproven(g,FORGE,j)==bill[j].n);
    printf("%s dispatch, %d packs left\n",planned?"Planned":"Manual",inventory(g,P_BATTERY));
    printf("Rank 8 forge: %" PRIu64 " ore, %d trips, %d paid sector moves, %d packs for cuts, %d charge left\n",
           total,trips,hops,mining,charge);
    printf("Setup %" PRIu64 ", mining %" PRIu64 ", ship %" PRIu64 " ticks (%.3f, %.3f, %.3f wall s), "
           "%" PRId64 " watt-ticks total\n",setup,mining_ticks,p->elapsed-setup-mining_ticks,
           ready-start,loaded-ready,now()-loaded,supplied-fuel_left(g));
    return true;
}

// A short detour is worthwhile at 69% power, but not at 92%. Loaded
// carriers keep the destination until delivery unless the grid dies.
static bool balance_depots(Game *g,int panels){
    CHECK(campaign(g));
    Progress *p=&g->s.p;
    Point a=belt_site(g->w.seed,C_YARD,0),b=belt_site(g->w.seed,C_SWARM,0);
    Building *first=install(g,a,-2,B_DEPOT,3),*second=install(g,b,-2,B_DEPOT,3);
    CHECK(first&&second);
    Building *left[5],*right[5];
    for(int i=0;i<5;i++){
        left[i]=install(g,a,i+1,B_SOLAR,3);right[i]=install(g,b,i+1,B_SOLAR,3);
        CHECK(left[i]&&right[i]);left[i]->disabled=i>=panels;
    }
    CHECK(belt_mark(g,C_YARD,true)==0);
    gain(g,P_DRONE,CREW);gain(g,P_BATTERY,5);
    p->elapsed=58;play(g,1);
    Id ore=asteroids[C_YARD].ore;
    CHECK(!wing_assign(g,0,ore,CREW,0)&&g->wing_dock[0]==0);
    play(g,1);
    CHECK(g->networks[first->network].demand==4132&&g->networks[second->network].demand==32);
    CHECK(g->wing_dock[0]==(panels<4));
    play(g,1);
    CHECK(g->networks[second->network].demand==(panels<4?4132:32));
    if(panels==4)return true;
    Wing *w=&p->wings[0];
    for(int i=0;!w->cargo&&i<360;i++)play(g,1);
    CHECK(w->cargo&&g->wing_dock[0]==1&&wing_depot(g,0)==1);
    int cargo=w->cargo;
    CHECK(reload(g)&&g->wing_dock[0]==1&&w->cargo==cargo);
    play(g,1);
    CHECK(!wing_assign(g,0,ore,CREW,0)&&g->wing_dock[0]==1);
    for(int i=0;i<5;i++){left[i]->disabled=false;right[i]->disabled=i>0;}
    g->power_dirty=true;p->wing_power[0]=0;p->elapsed=119;
    play(g,1);
    CHECK(g->wing_dock[0]==1&&w->cargo==cargo&&g->wing_status[0]==W_GRID);
    right[0]->disabled=true;g->power_dirty=true;
    play(g,12);
    CHECK(g->wing_dock[0]==0&&w->cargo==cargo&&g->wing_status[0]==W_POWER);
    w->hold=1;play(g,48);
    CHECK(!w->cargo&&p->delivered==(unsigned)cargo&&p->drone_ore==p->delivered&&wings_valid(g));
    return true;
}

// A loaded hull can be less than one watt-tick from completion when
// the last depot runs dry. A healthy source must still finish the job.
static bool final_watt(Game *g){
    CHECK(prepare(g));
    Starport *port=&g->s.p.port;
    Stack bill[4];ship_bill(g,CARRIER,bill);
    for(int i=0;i<4;i++){
        port->cargo[CARRIER][i]=bill[i].n;
        if(i<2)g->s.p.belt_ore[ships[CARRIER].site[i]]+=bill[i].n;
    }
    int64_t full=ship_energy(g,CARRIER);
    port->work[CARRIER]=full-4;
    power_up(g,0);
    CHECK(port_valid(g)&&ship_start(g,CARRIER));
    play(g,15);
    CHECK(port->work[CARRIER]==full-4&&!g->port_watts);
    power_up(g,1);
    CHECK(reload(g));
    for(int i=0;i<BELT_COUNT&&port->active;i++)play(g,1);
    CHECK(!port->active&&port->work[CARRIER]==full&&ship_launch(g,CARRIER));
    return true;
}
int test_starport(void){
    Game *g=calloc(1,sizeof *g);
    if(!g)return 1;
    const char *scale=getenv("TIMTECH_SCALE"),*long_run=getenv("TIMTECH_VOYAGE");
    bool planned=long_run&&!strcmp(long_run,"plan");
    bool manual=long_run&&!strcmp(long_run,"1");
    bool ok=(planned||manual)?voyage(g,planned):trial(g,scale&&!strcmp(scale,"1"));
    game_free(g);
    if(ok){ok=final_watt(g);game_free(g);}
    for(int panels=3;ok&&panels<=4;panels++){
        ok=balance_depots(g,panels);
        game_free(g);
    }
    free(g);
    return !ok;
}
