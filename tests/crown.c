#define _POSIX_C_SOURCE 200809L
#include "crown.h"
#include "drones.h"
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr,"Crown %s line %d: %s\n",asteroids[g->s.p.belt_target].name,__LINE__,#test); return false; \
} } while (0)

static void play(Game *g,int ticks){
    while(ticks-- > 0)tick_game(g,0,0,false);
}
static bool reload(Game *g){
    char path[]="/tmp/timtech-crown-XXXXXX";
    int fd=mkstemp(path);CHECK(fd>=0);close(fd);
    bool ok=save_game(g,path)&&load_game(g,path);
    unlink(path);
    CHECK(ok);
    g->focus_rx=g->focus_ry=48;
    return true;
}
static Building *build(Game *g,Point q,int offset,int kind){
    for(int i=0;i<3;i++){
        Stack s=machines[kind].cost[i];
        if(s.id)gain(g,s.id,s.n);
    }
    return place(g,kind,q.x+offset*TILE,q.y-TILE,kind==B_DRILL,false);
}
static bool arrive(Game *g,int i,bool revisit){
    Progress *p=&g->s.p;
    Point q=belt_site(g->w.seed,i,p->belt_sector);
    uint64_t flights=p->belt_flights;
    int packs=inventory(g,P_BATTERY);
    p->belt_target=i;
    CHECK(belt_land(g,i));
    CHECK(p->transport_cooldown==(installed(g,C_CORRIDOR)?60:240));
    CHECK(!belt_land(g,i)&&p->belt_flights==flights+1&&inventory(g,P_BATTERY)==packs-1);
    // On a return flight the depot overlaps the first berth.
    CHECK(g->s.bot.x==q.x+(revisit?8:0)&&g->s.bot.y==q.y);
    for(int dx=-3;dx<=3;dx++){
        Pos x=(Pos)g->s.bot.x+dx;
        CHECK(rigid(matter(&g->w,x,q.y)));
        for(int y=1;y<=15;y++)CHECK(!matter(&g->w,x,q.y-y));
    }
    play(g,10);
    CHECK(g->s.bot.hp==100&&g->s.bot.grounded);
    return true;
}

// Count physical ore independently of the production and delivery counters.
static int remaining(Game *g,Point q,Id ore){
    int count=0;
    for(Pos y=div_floor(q.y-BELT_UP,CH)*CH;y<q.y+BELT_DOWN;y+=CH)
        for(Pos x=div_floor(q.x-BELT_RX,CH)*CH;x<q.x+BELT_RX;x+=CH){
            Chunk *c=at(&g->w,x,y);
            if(!c)return -1;
            for(int k=0;k<AREA;k++)count+=c->c[k].id==ore;
        }
    return count;
}

static bool bore(Game *g,Point q){
    Building *b=build(g,q,-3,B_DRILL);
    CHECK(b&&build(g,q,-2,B_BELT));
    b->filter=M_FE_ORE;
    gain(g,P_PLATE,2);
    CHECK(upgrade_machine(g,b));
    for(int t=0;t<400&&b->made<16;t++)play(g,1);
    CHECK(b->made==16&&b->fraction==100&&g->s.p.drilled==16);
    CHECK(g->s.p.belt_ore[C_FREIGHT]==16);
    CHECK(remove_building(g,b));
    play(g,16);
    CHECK(inventory(g,M_FE_ORE)==16);
    return true;
}

// Recycle one imported cell twice in empty sky above Ferrum. Both machines
// must return the ore, but neither cut came from a local deposit.
static bool imported_ore(Game *g){
    game_init(g,2177,PLANET,false);
    g->silent=true;g->focus_rx=g->focus_ry=48;
    Progress *p=&g->s.p;
    p->tier=TIERS-1;p->won=true;p->orbital[0]=1;
    memset(p->tech,1,sizeof p->tech);
    gain(g,P_BATTERY,2);gain(g,P_DRONE,1);
    CHECK(arrive(g,C_FREIGHT,false));
    Point q=belt_site(g->w.seed,C_FREIGHT,0);
    q.y-=3*TILE;
    Pos x=q.x+TILE,y=q.y-TILE/2;
    CHECK(belt_at(g->w.seed,x,y,NULL)==C_FREIGHT&&!matter(&g->w,x,y));
    Building *out=build(g,q,0,B_OUTLET);
    CHECK(out&&station_accepts(g,out,M_FE_ORE)&&stock_add(out,M_FE_ORE,1)==1);
    play(g,4);
    CHECK(matter(&g->w,x,y)==M_FE_ORE&&reload(g));
    Building *drill=build(g,q,2,B_DRILL);
    CHECK(drill&&stock_add(drill,M_STEAM,1)==1);
    drill->dir=2;drill->filter=M_FE_ORE;
    play(g,8);
    CHECK(!matter(&g->w,x,y)&&stock_count(drill,M_FE_ORE)==1);
    CHECK(!p->belt_ore[C_FREIGHT]);
    CHECK(remove_building(g,drill));

    CHECK(spray(g,x,y,0,M_FE_ORE)&&!inventory(g,M_FE_ORE)&&reload(g));
    Building *power=build(g,q,-1,B_FUSION);
    CHECK(power&&stock_add(power,M_DEUTERIUM,1)==1&&build(g,q,2,B_DEPOT));
    g->s.marks[0]=(Mark){x,y,true};p->mark_radius[0]=32;
    CHECK(!wing_assign(g,0,M_FE_ORE,1,1));
    play(g,96);
    CHECK(!matter(&g->w,x,y)&&inventory(g,M_FE_ORE)==1);
    CHECK(!p->belt_ore[C_FREIGHT]);

    // Model a single untouched seam beside a loom. Recover the original
    // and its copy in the same survey. Only the original earns credit.
    CHECK(!wing_recall(g,0));
    put(&g->w,x,y,cell(M_FE_ORE));
    gain(g,M_COPY,1);gain(g,M_STARDUST,1);
    CHECK(spray(g,x+1,y,0,M_COPY));
    // Drop the grain just before the next pulse so it cannot slide off.
    play(g,3);
    while((g->w.tick+1)%3)play(g,1);
    CHECK(spray(g,x+1,y-1,0,M_STARDUST));
    play(g,1);
    CHECK(matter(&g->w,x+2,y)==M_FE_ORE&&!matter(&g->w,x+1,y-1));
    CHECK(!wing_assign(g,0,M_FE_ORE,1,3));
    play(g,144);
    CHECK(!matter(&g->w,x,y)&&!matter(&g->w,x+2,y)&&inventory(g,M_FE_ORE)==3);
    CHECK(p->belt_ore[C_FREIGHT]==1);
    return true;
}

static bool mine(Game *g,int i){
    Progress *p=&g->s.p;
    Point q=belt_site(g->w.seed,i,p->belt_sector);
    Id ore=asteroids[i].ore;
    int goal=crown[i].ore;
    CHECK(arrive(g,i,false));
    CHECK(belt_mark(g,i,false)<0);
    int m=belt_mark(g,i,true);
    CHECK(m>=0&&wing_radius(g,m)==512&&p->mark_name[m][0]);
    CHECK(g->s.marks[m].x==q.x&&g->s.marks[m].y==q.y);
    int original=remaining(g,q,ore);
    CHECK(original>=goal&&!inventory(g,ore)&&!p->belt_ore[i]);
    Building *dock=build(g,q,-1,B_DEPOT),*power=build(g,q,1,B_FUSION);
    CHECK(dock&&power&&stock_add(power,M_DEUTERIUM,1)==1);
    CHECK(crown_depot(g,i,p->belt_sector)==dock-g->s.buildings);
    play(g,1);
    CHECK(power->fuel+watts_used(dock)==1500*machines[B_FUSION].watts*(installed(g,C_HEAT)?2:1));
    if(i==C_FREIGHT){
        // Imported inventory alone cannot pay for an industrial milestone.
        // Remove the entire negative-test bill before making the first cut.
        Stack bill[4];crown_bill(i,bill);
        for(int j=0;j<4;j++)gain(g,bill[j].id,bill[j].n);
        CHECK(afford(g,bill,4,1)&&!crown_start(g,i));
        pay(g,bill,4,1);
        CHECK(!inventory(g,ore)&&!p->belt_ore[i]&&bore(g,q));
    }
    int quota=goal-inventory(g,ore);
    uint64_t prior=p->drone_ore;
    int n=wing_limit(g);
    CHECK(!wing_assign(g,m,ore,n,goal));
    strcpy(p->mark_name[m],"Crew");
    CHECK(belt_mark(g,i,true)==m&&!strcmp(p->mark_name[m],"Crew")&&p->wings[m].drones==n);
    play(g,1);
    CHECK(g->networks[dock->network].demand==watts_used(dock)+wing_watts(n));
    for(int t=0;t<1800&&inventory(g,ore)<goal;t++)play(g,1);
    CHECK(p->drone_ore==prior+quota&&p->wings[m].recovered==(uint64_t)quota);
    CHECK(p->wings[m].charge==(wing_pack(g)-quota%wing_pack(g))%wing_pack(g));
    CHECK(p->belt_ore[i]==(uint64_t)goal&&inventory(g,ore)==goal);
    CHECK(!wing_recall(g,m)&&remaining(g,q,ore)==original-goal);
    CHECK(p->harvested[ore]==(uint64_t)goal);
    return true;
}

// Leave Ferrum during construction. A second Ferrum in a different sector
// cannot supply the job. A second grid on the original rock can.
static bool outage(Game *g,Point q,Building *dock){
    Progress *p=&g->s.p;
    Building *power=building_at(g,q.x+TILE,q.y-TILE);
    CHECK(power);
    power->disabled=true;g->power_dirty=true;
    int left=p->crown_left;
    p->belt_sector=-1;
    CHECK(arrive(g,C_FREIGHT,false));
    Point other=belt_site(g->w.seed,C_FREIGHT,-1);
    CHECK(belt_mark(g,C_FREIGHT,true)>0);
    CHECK(build(g,other,-1,B_DEPOT));
    Building *remote=build(g,other,1,B_FUSION);
    CHECK(remote&&stock_add(remote,M_DEUTERIUM,1)==1);
    play(g,30);
    CHECK(!dock->fraction&&remote->fuel>0&&p->crown_left==left);
    CHECK(reload(g)&&p->crown_sector==0&&p->belt_sector==-1&&p->crown_left==left);
    play(g,230);
    CHECK(!dock->fraction&&p->crown_left==left);
    // Fill every alternative berth. A rejected trip must leave the player,
    // drive and paid machinery intact.
    for(int tile=-6;tile<6;tile++)if(tile!=-1&&tile!=1)CHECK(build(g,other,tile,B_BELT));
    int packs=inventory(g,P_BATTERY);
    CHECK(!p->transport_cooldown&&!belt_land(g,C_FREIGHT));
    CHECK(inventory(g,P_BATTERY)==packs&&p->belt_flights==2&&g->s.bot.x==other.x);
    CHECK(building_at(g,other.x+TILE,other.y-TILE)==remote);
    p->belt_sector=0;
    CHECK(arrive(g,C_FREIGHT,true)&&belt_mark(g,C_FREIGHT,false)==0);
    Building *backup=build(g,q,8,B_DEPOT),*solar=build(g,q,7,B_SOLAR);
    CHECK(backup&&solar);
    for(int t=0;t<30&&p->crown_left==left;t++)play(g,1);
    CHECK(backup->network!=dock->network&&backup->fraction>0&&backup->fraction<100);
    CHECK(g->networks[backup->network].demand==watts_used(backup)+crown[C_FREIGHT].watts);
    CHECK(p->crown_left==left-backup->fraction);
    CHECK(remove_building(g,solar));
    Building *source=build(g,q,7,B_FUSION);
    CHECK(source&&stock_add(source,M_DEUTERIUM,1)==1);
    return true;
}

static bool assemble(Game *g,int i){
    Progress *p=&g->s.p;
    const Crown *section=&crown[i];
    Point q=belt_site(g->w.seed,i,p->belt_sector);
    Building *dock=building_at(g,q.x-TILE,q.y-TILE);
    CHECK(dock);
    Stack bill[4];
    crown_bill(i,bill);
    CHECK(bill[0].id==asteroids[i].ore&&bill[0].n==section->ore);
    uint64_t cargo=p->cargo_sent,total=0;
    int before[4];
    for(int j=0;j<4;j++){
        if(j){
            Stack s=section->parts[j-1];
            CHECK(bill[j].id==s.id&&bill[j].n==s.n);
            if(i!=C_SWARM)gain(g,s.id,s.n);
        }
        before[j]=inventory(g,bill[j].id);
        total+=bill[j].n;
    }
    CHECK(afford(g,bill,4,1));
    // The vault is the first section to require a second satellite. Only
    // after that gate do we supply the remaining orbital upgrades.
    if(i==C_VAULT){
        CHECK(satellites(g)==1&&!crown_start(g,i));
        p->orbital[0]=p->orbital[1]=p->orbital[2]=16;
        CHECK(wing_limit(g)==512&&excavation_batch(g)==64);
    }
    p->belt_sector++;
    CHECK(!crown_start(g,i));
    p->belt_sector--;
    dock->disabled=true;
    CHECK(!crown_start(g,i));
    dock->disabled=false;
    pay(g,bill+3,1,1);
    CHECK(!crown_start(g,i)&&!p->crown_project&&p->cargo_sent==cargo);
    gain(g,bill[3].id,bill[3].n);
    CHECK(crown_start(g,i)&&!crown_start(g,i));
    CHECK(p->crown_project==i+1&&p->crown_left==section->seconds*3000);
    CHECK(p->cargo_sent==cargo+total);
    for(int j=0;j<4;j++)CHECK(inventory(g,bill[j].id)==before[j]-bill[j].n);
    Building *reactor=building_at(g,q.x+TILE,q.y-TILE);
    CHECK(reactor);
    int prior=crown_count(g),fuel=reactor->fuel;
    if(i==C_SUN)CHECK(build(g,q,3,B_SOLAR));
    play(g,1);
    CHECK(g->networks[dock->network].demand==section->watts+watts_used(dock));
    CHECK(p->crown_left==section->seconds*3000-100);
    if(i==C_FREIGHT)CHECK(outage(g,q,dock));
    play(g,(p->crown_left-1)/100);
    CHECK(!installed(g,i)&&p->crown_left>0&&p->crown_left<=100);
    int capacity=storage_capacity(g,M_STONE);
    play(g,1);
    CHECK(installed(g,i)&&crown_count(g)==prior+1&&!p->crown_left&&!p->crown_project);
    if(i!=C_FREIGHT){ // Uninterrupted grid, with full illumination from the orbital mirrors.
        int load=section->watts+watts_used(dock)-(i==C_SUN?machines[B_SOLAR].watts:0);
        CHECK(fuel-reactor->fuel==load*section->seconds*30);
    }
    CHECK(!crown_start(g,i)&&p->cargo_sent==cargo+total&&crown_valid(g));
    play(g,1);
    CHECK(g->networks[dock->network].demand==watts_used(dock));
    if(i==C_FREIGHT){
        Building *crate=build(g,q,2,B_CRATE),*belt=build(g,q,3,B_BELT);
        CHECK(crate&&belt&&stock_add(crate,P_WIRE,32)==32);
        play(g,1);
        CHECK(stock_count(belt,P_WIRE)==16);
    }
    if(i==C_RECYCLE)CHECK(wing_pack(g)==6144);
    if(i==C_VAULT){
        int base=512*32*(1+p->orbital[2]);
        CHECK(storage_capacity(g,M_STONE)==base+4*(capacity-base));
    }
    if(i==C_CORRIDOR)CHECK(wing_reach(g)==131072);
    if(i==C_SUN)CHECK(g->networks[dock->network].generated==2*machines[B_SOLAR].watts);
    if(i==C_YARD){
        CHECK(excavation_batch(g)==256&&plan_excavation(g,B_CRATE,q.x+3*TILE,q.y,0,0));
        play(g,12);
        CHECK(!g->plans&&p->excavation_credit==255&&reload(g)&&p->excavation_credit==255);
    }
    return true;
}

// Send the largest legal wing beyond the old range. Reload during flight,
// then try to buy Cargo rail again with a complete second bill.
static bool fleet(Game *g){
    Progress *p=&g->s.p;
    p->belt_sector=2;
    int m=belt_mark(g,C_FREIGHT,true);
    CHECK(wing_limit(g)==2048&&m>=0&&wing_depot(g,m)>=0);
    Building *dock=&g->s.buildings[wing_depot(g,m)];
    Building *reactor=building_at(g,dock->x+2*TILE,dock->y);
    gain(g,P_PLATE,2);
    CHECK(reactor&&reactor->kind==B_FUSION&&upgrade_machine(g,reactor));
    gain(g,P_DRONE,2049-inventory(g,P_DRONE));
    CHECK(wing_assign(g,m,M_FE_ORE,2049,2048));
    CHECK(!wing_assign(g,m,M_FE_ORE,2048,2048));
    Wing *w=&p->wings[m];
    for(int t=0;t<100&&!w->cargo;t++)play(g,1);
    double distance=hypot(w->source.x-dock->x-8,w->source.y-dock->y-8);
    CHECK(w->cargo&&distance>32768&&w->flight==1+(int)(distance/16384));
    int cargo=w->cargo;
    CHECK(reload(g)&&w->drones==2048&&w->cargo==cargo);
    play(g,1000);
    CHECK(w->recovered==2048&&inventory(g,M_FE_ORE)==2048&&!wing_recall(g,m));
    CHECK(p->belt_ore[C_FREIGHT]==2048+(uint64_t)crown[C_FREIGHT].ore);
    p->belt_sector=0;
    Stack bill[4];crown_bill(C_FREIGHT,bill);
    for(int j=1;j<4;j++)gain(g,bill[j].id,bill[j].n);
    uint64_t sent=p->cargo_sent;
    CHECK(!crown_start(g,C_FREIGHT)&&afford(g,bill,4,1)&&p->cargo_sent==sent);
    CHECK(crown_count(g)==8&&!p->crown_project);
    return true;
}

static bool expedition(Game *g){
    game_init(g,2177,PLANET,false);
    g->silent=true;g->focus_rx=g->focus_ry=48;
    Progress *p=&g->s.p;
    p->tier=TIERS-1;
    memset(p->tech,1,sizeof p->tech);
    CHECK(!belt_unlocked(g)&&!belt_land(g,C_FREIGHT));
    p->won=true;
    CHECK(!belt_unlocked(g)&&belt_mark(g,C_FREIGHT,true)<0);
    Stack bill[4];
    int ticks=launch_cost(g,1,bill);
    CHECK(ticks>0);
    for(int i=0;i<4;i++)gain(g,bill[i].id,bill[i].n);
    CHECK(launch_module(g,1));
    play(g,ticks-1);
    CHECK(!belt_unlocked(g)&&!satellites(g));
    play(g,1);
    CHECK(belt_unlocked(g)&&satellites(g)==1);
    // One real launch above. Supply the remaining satellite unlocks, mission
    // parts, machine kits, fuel and fleet. No extraction counters are seeded.
    CHECK(!belt_land(g,C_FREIGHT)&&!p->belt_flights);
    gain(g,P_BATTERY,28);gain(g,P_DRONE,512);
    uint64_t sent=p->cargo_sent;
    CHECK(wing_reach(g)==32768&&wing_pack(g)==1536);
    for(int i=0;i<BELT_COUNT;i++){
        if(i==C_YARD){
            CHECK(mine(g,C_SWARM));
            for(int j=0;j<3;j++){
                Stack s=crown[C_SWARM].parts[j];
                gain(g,s.id,s.n);
            }
            CHECK(!crown_start(g,C_SWARM));
        }
        if(i==C_SWARM)CHECK(arrive(g,i,true));
        else CHECK(mine(g,i));
        if(i==C_FREIGHT)play(g,p->transport_cooldown);
        CHECK(assemble(g,i));
    }
    CHECK(reload(g)&&crown_count(g)==8);
    CHECK(p->drilled==16&&p->drone_ore==13808&&p->cargo_sent-sent==14484);
    return fleet(g);
}
int test_crown(void){
    Game *g=calloc(1,sizeof *g);
    if(!g)return 1;
    bool ok=imported_ore(g);
    if(ok){
        game_free(g);
        ok=expedition(g);
    }
    game_free(g);free(g);
    return !ok;
}
