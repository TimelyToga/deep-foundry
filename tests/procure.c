#define _POSIX_C_SOURCE 200809L
#include "procure.h"
#include "crown.h"
#include "drones.h"
#include <unistd.h>

#define CHECK(t) do{if(!(t)){fprintf(stderr,"Supplies %s line %d: %s\n",__func__,__LINE__,#t);return false;}}while(0)

static void start(Game *g,int terrain){
    game_free(g);
    game_init(g,133,terrain,false);
    g->silent=true;
    g->s.p.tier=4;
    memset(g->s.p.tech,1,40);
    g->focus_rx=g->focus_ry=48;
    if(terrain==EMPTY)rect_cells(&g->w,32,0,16,1,M_STONE);
}

static Building *install(Game *g,int kind,int x){
    for(int i=0;i<3;i++){
        Stack s=machines[kind].cost[i];
        if(s.id)gain(g,s.id,s.n);
    }
    Building *b = place(g,kind,x*TILE,0,0,false);
    if (b && processor(kind)) b->recipe = STATION_DISPATCH;
    return b;
}

static bool reload(Game *g){
    char path[]="/tmp/starfall-supply-XXXXXX";int fd=mkstemp(path);
    CHECK(fd>=0);
    close(fd);
    bool ok=save_game(g,path)&&load_game(g,path);
    unlink(path);
    return ok;
}

static bool costs(Game *g){
    start(g,FLAT);
    SupplyBill b;
    g->s.p.excavation_credit=1;
    Building *bank=plan_excavation(g,B_BATTERY,32,64,0,3);
    CHECK(bank);
    for(int i=0;i<5;i++)CHECK(plan_excavation(g,B_BELT,48+i*TILE,64,0,0));
    supply_bill(g,&b);
    CHECK(b.fuel==2&&b.need[P_BATTERY]==5&&b.need[P_CABLE]==2);
    CHECK(b.plates==12&&b.locked_plates==6&&b.need[P_PLATE]==16);
    CHECK(b.need[M_WOOD]==10&&!shortfall(g,&b,M_WOOD));
    gain(g,P_BATTERY,5);gain(g,P_CABLE,2);gain(g,P_PLATE,6);
    g->s.p.reserve_packs=3;CHECK(shortfall(g,&b,P_BATTERY)==3);
    g->s.p.reserve_packs=6;b.pending[P_BATTERY]=4;CHECK(shortfall(g,&b,P_BATTERY)==2);
    g->s.p.reserve_packs=0;
    for(int i=0;i<12;i++)tick_game(g,0,0,false);
    CHECK(!bank->ghost&&bank->level==1&&!g->plans&&g->upgrades==1);
    supply_bill(g,&b);
    CHECK(!b.fuel&&b.count==1&&b.plates==10&&b.locked_plates==6);
    CHECK(!inventory(g,P_BATTERY)&&!inventory(g,P_PLATE));
    CHECK(remove_building(g,bank));
    supply_bill(g,&b);
    CHECK(!b.count&&inventory(g,P_BATTERY)==3&&inventory(g,P_PLATE)==6);
    return true;
}

static bool chain(Game *g){
    start(g,EMPTY);
    CHECK(install(g,B_ASSEMBLER,4)&&install(g,B_KILN,5));
    Building *lab=place(g,B_LAB,6*TILE,0,0,true);
    CHECK(lab&&lab->ghost);
    gain(g,M_CLAY,4);gain(g,M_WATER,1);gain(g,M_SAND,3);
    tick_supply(g);
    CHECK(!g->s.job_count&&!g->s.p.auto_supply);
    g->s.p.auto_supply=1;g->s.p.tech[T_DRONES]=false;
    tick_supply(g);
    CHECK(!g->s.job_count);
    g->s.p.tech[T_DRONES]=true;
    tick_supply(g);
    CHECK(g->supply_status==D_FUEL&&!g->s.job_count);
    gain(g,P_BATTERY,1);
    // Even a byproduct of an intermediate step needs somewhere to go.
    gain(g,M_ASH,storage_capacity(g,M_ASH));
    tick_supply(g);
    CHECK(g->supply_status==D_FULL&&!g->s.job_count&&!g->s.p.shipments);
    CHECK(inventory(g,P_BATTERY)==1&&inventory(g,M_WATER)==1&&inventory(g,M_SAND)==3);
    pay(g,(Stack[]){{M_ASH,1}},1,1);
    tick_supply(g);
    CHECK(g->s.job_count==1&&g->s.jobs[0].count==3&&valid_job(g,g->s.jobs));
    CHECK(!inventory(g,P_BATTERY)&&!inventory(g,M_WATER)&&!inventory(g,M_SAND));
    CHECK(g->s.p.shipments_left==127&&g->s.p.shipments==1);
    CHECK(place(g,B_SOLAR,7*TILE,0,0,true));
    SupplyBill b;supply_bill(g,&b);
    CHECK(b.pending[P_GLASS]==4&&!shortfall(g,&b,P_GLASS));
    CHECK(b.pending[M_GLASS]==2&&shortfall(g,&b,M_GLASS)==2);
    CHECK(b.pending[M_CHAR]==5&&b.pending[M_ASH]==1);
    tick_supply(g);
    CHECK(g->s.job_count==1&&g->s.p.supply_cursor);
    int cursor=g->s.p.supply_cursor;
    CHECK(reload(g)&&g->s.p.auto_supply&&g->s.p.supply_cursor==cursor);
    CHECK(g->s.job_count==1&&g->s.p.shipments_left==127);
    // Removing both plans leaves only the paid job. Cancelling returns
    // stock, but cannot buy back dispatch credit or reorder removed plans.
    CHECK(remove_building(g,building_at(g,6*TILE,0)));
    CHECK(remove_building(g,building_at(g,7*TILE,0)));
    cancel_job(g,0);tick_supply(g);
    CHECK(!g->s.job_count&&g->s.p.shipments==1&&g->s.p.shipments_left==127);
    CHECK(inventory(g,M_SAND)==3&&inventory(g,M_WATER)==1&&inventory(g,M_WOOD)==32);
    return true;
}

static bool limits(Game *g){
    start(g,EMPTY);
    g->s.p.auto_supply=1;
    // A hand-only wood shortage and an unavailable hopper recipe must
    // leave the paid station free to make the pipe's clay.
    g->s.p.amount[M_WOOD]=0;
    CHECK(place(g,B_BELT,6*TILE,0,0,true)&&place(g,B_HOPPER,7*TILE,0,0,true));
    CHECK(place(g,B_PIPE,8*TILE,0,0,true));
    gain(g,P_BATTERY,1);gain(g,M_SOIL,6);gain(g,M_WATER,1);
    tick_supply(g);
    CHECK(g->supply_status==D_ASSEMBLER);
    CHECK(install(g,B_ASSEMBLER,4));
    Building *mill=install(g,B_CRUSHER,5);CHECK(mill);
    mill->disabled=true;
    for(int i=0;i<5;i++)tick_supply(g);
    CHECK(!g->s.job_count&&inventory(g,P_BATTERY)==1);
    mill->disabled=false;
    gain(g,M_SAND,storage_capacity(g,M_SAND));
    for(int i=0;i<5;i++)tick_supply(g);
    CHECK(!g->s.job_count&&inventory(g,M_SOIL)==6&&!g->s.p.shipments);
    pay(g,(Stack[]){{M_SAND,2}},1,1);
    CHECK(!order_set(g,recipe_for(g,P_BATTERY,false),1));
    for(int i=0;i<5;i++)tick_supply(g);
    CHECK(!g->s.job_count&&inventory(g,P_BATTERY)==1);
    order_clear(g,0);
    for(int i=0;i<5;i++)tick_supply(g);
    CHECK(g->s.job_count==1&&g->s.p.shipments==1&&order_pending(g,M_CLAY)==6);
    CHECK(!inventory(g,M_SOIL)&&!inventory(g,P_BATTERY));
    return true;
}

static bool recycling(Game *g){
    start(g,EMPTY);
    CHECK(install(g,B_ASSEMBLER,4)&&install(g,B_KILN,5)&&install(g,B_CRUSHER,6));
    for(int i=0;i<2;i++)CHECK(place(g,B_SOLAR,(7+i)*TILE,0,0,true));
    // Crushing four finished glass into dust to make another six could
    // consume the first site's entire supply. Wait for real extra dust.
    gain(g,M_GLASS,4);gain(g,M_GLASS_DUST,1);gain(g,M_COAL,1);gain(g,P_BATTERY,1);
    g->s.p.auto_supply=1;
    for(int i=0;i<9;i++)tick_supply(g);
    CHECK(!g->s.job_count&&!g->s.p.shipments&&inventory(g,M_GLASS)==4);
    gain(g,M_GLASS_DUST,4);
    for(int i=0;i<9;i++)tick_supply(g);
    CHECK(g->s.job_count==1&&order_pending(g,M_GLASS)==6&&inventory(g,M_GLASS)==4);
    CHECK(!inventory(g,M_COAL)&&!inventory(g,M_GLASS_DUST)&&!inventory(g,P_BATTERY));
    return true;
}

static bool seeded(Game *g){
    start(g,EMPTY);
    g->s.p.tier=6;memset(g->s.p.tech,1,T_PHASE+1);
    CHECK(install(g,B_ASSEMBLER,4)&&install(g,B_ARC,5));
    Building *source=install(g,B_FUSION,6);
    CHECK(source&&stock_add(source,M_DEUTERIUM,1));
    tick_factory(g);
    CHECK(first_machine(g,B_ARC)->fraction>0);
    CHECK(place(g,B_SYNTH,7*TILE,0,0,true));
    gain(g,M_PLASMA,12);gain(g,P_BATTERY,1);
    g->s.p.auto_supply=1;
    for(int i=0;i<6;i++)tick_supply(g);
    CHECK(!g->s.job_count&&!g->s.p.shipments&&inventory(g,P_BATTERY)==1);
    // A physical plasma cell cannot substitute for the bottled part.
    gain(g,P_CAVITY,2);gain(g,M_HYDROGEN,6);gain(g,M_ARGON,2);gain(g,P_CONDENSATE,1);
    for(int i=0;i<6;i++)tick_supply(g);
    CHECK(g->s.job_count==1&&g->s.jobs[0].held[P_CAVITY]==2&&!inventory(g,P_CAVITY));
    CHECK(g->s.p.shipments==1&&order_pending(g,P_PLASMA)==6);
    cancel_job(g,0);
    CHECK(inventory(g,M_PLASMA)==12&&inventory(g,P_CAVITY)==2&&inventory(g,M_HYDROGEN)==6);
    return true;
}

static bool build_many(Game *g){
    start(g,EMPTY);
    CHECK(install(g,B_PRESS,4)&&install(g,B_ASSEMBLER,5));
    for(int i=0;i<240;i++)CHECK(place(g,B_SPLITTER,(6+i%30)*TILE,(i/30)*TILE,0,true));
    SupplyBill b;supply_bill(g,&b);
    CHECK(g->plans==240&&b.need[P_TUBE]==240&&b.need[P_BRONZE_GEAR]==480);
    CHECK(b.priority[P_TUBE]==8&&b.priority[P_BRONZE_GEAR]==16);
    // A press makes six tubes per two bronze and five gears per three
    // bronze plus a mold. Supply exactly enough for all 240 installations.
    gain(g,M_BRONZE,368);gain(g,P_BRICK_MOLD,96);gain(g,P_BATTERY,1);
    g->s.p.auto_supply=1;
    for(int i=0;i<4500&&g->plans;i++)tick_game(g,0,0,false);
    CHECK(!g->plans&&!g->s.job_count&&g->placed[B_SPLITTER]==240);
    CHECK(g->s.p.made[P_TUBE]==240&&g->s.p.made[P_BRONZE_GEAR]==480);
    CHECK(!inventory(g,M_BRONZE)&&!inventory(g,P_BRICK_MOLD)&&!inventory(g,P_BATTERY));
    CHECK(g->s.p.shipments>1&&g->s.p.shipments+g->s.p.shipments_left==128);
    return true;
}

static bool site_limit(Game *g){
    // Exercise the bill at the save limit without generating terrain.
    start(g,EMPTY);
    g->s.used=MAX_BUILDINGS;
    for(int i=0;i<MAX_BUILDINGS;i++){
        Building *b=&g->s.buildings[i];
        *b=(Building){.kind=B_DRILL,.ghost=true,.x=i*TILE};
        CHECK(want_level(g,b,3));
    }
    rebuild_sites(g);
    SupplyBill b;supply_bill(g,&b);
    CHECK(b.count==4&&b.need[P_GUIDE]==MAX_BUILDINGS&&b.need[P_PISTON]==2*MAX_BUILDINGS);
    CHECK(b.plates==12*MAX_BUILDINGS&&b.locked_plates==6*MAX_BUILDINGS);
    return true;
}

static bool early_study(Game *g){
    start(g,EMPTY);
    Progress *p=&g->s.p;
    p->tier=0;memset(p->tech+1,0,sizeof p->tech-1);
    CHECK(manifest_valid(g)&&!select_manifest(g,MAN_STUDY,T_FREE));
    CHECK(select_manifest(g,MAN_STUDY,T_POTTERY)&&reload(g));
    SupplyBill b;
    CHECK(manifest_bill(g,MAN_STUDY,T_POTTERY,&b)&&b.count==1&&shortfall(g,&b,M_CLAY)==6);
    CHECK(!p->manifest_auto&&p->manifest_kind==MAN_STUDY);
    p->manifest_auto=1;
    CHECK(!manifest_valid(g));
    tick_manifest(g);CHECK(!g->s.job_count&&!p->shipments);
    p->manifest_auto=0;
    gain(g,M_CLAY,6);tick_manifest(g);
    CHECK(!p->research&&research(g,T_POTTERY)&&!inventory(g,M_CLAY));
    CHECK(reload(g)); // Paused immediately after confirming research.
    tick_game(g,0,0,false);
    CHECK(!p->manifest_kind&&!select_manifest(g,MAN_STUDY,T_POTTERY));
    CHECK(!select_manifest(g,MAN_MODULE,0)&&!select_manifest(g,MAN_CROWN,0));
    CHECK(!select_manifest(g,MAN_HUB,TIERS)&&!select_manifest(g,MAN_STUDY,TECH_COUNT));
    p->manifest_id=INT_MAX;
    CHECK(!manifest_valid(g));
    return true;
}

static bool milestone_order(Game *g){
    start(g,EMPTY);
    Progress *p=&g->s.p;
    Building *assembler=install(g,B_ASSEMBLER,4);CHECK(assembler);
    CHECK(select_manifest(g,MAN_HUB,4));
    SupplyBill b;
    CHECK(manifest_bill(g,MAN_HUB,4,&b)&&b.count==4&&b.need[P_DRONE]==16);
    // Survey drones consume arrays, but 25 arrays belong to this same bill.
    gain(g,P_SHIELD,30);gain(g,P_ARRAY,25);gain(g,P_CHIP,48);
    gain(g,P_ARM,8);gain(g,P_CORE,4);gain(g,M_STEAM,12);gain(g,P_BATTERY,2);
    tick_manifest(g);
    CHECK(!p->manifest_auto&&!g->s.job_count);
    p->manifest_auto=1;
    CHECK(select_manifest(g,MAN_HUB,4)&&p->manifest_auto);
    tick_manifest(g);
    CHECK(inventory(g,P_ARRAY)==25&&!p->shipments&&!g->s.job_count);
    gain(g,P_ARRAY,4);
    assembler->disabled=true;tick_manifest(g);
    CHECK(!g->s.job_count&&g->manifest_status==D_ASSEMBLER);
    assembler->disabled=false;p->reserve_packs=2;tick_manifest(g);
    CHECK(!g->s.job_count&&g->manifest_status==D_FUEL);
    p->reserve_packs=1;tick_manifest(g);
    CHECK(g->s.job_count==1&&inventory(g,P_BATTERY)==1&&inventory(g,P_ARRAY)==25);
    CHECK(p->shipments==1&&order_pending(g,P_DRONE)==16&&!p->auto_supply);
    CHECK(manifest_bill(g,MAN_HUB,4,&b)&&!shortfall(g,&b,P_DRONE)&&b.pending[P_DRONE]==16);
    tick_manifest(g);CHECK(p->shipments==1&&p->manifest_auto);
    CHECK(reload(g)&&p->manifest_auto&&p->manifest_id==4);
    // Stop new work before cancelling a paid job. No reordering or fee refund.
    CHECK(select_manifest(g,MAN_NONE,0)&&g->s.job_count==1&&!p->manifest_auto);
    cancel_job(g,0);tick_manifest(g);
    CHECK(!g->s.job_count&&p->shipments==1&&inventory(g,P_ARRAY)==29);
    CHECK(select_manifest(g,MAN_HUB,4));p->manifest_auto=1;
    for(int i=0;i<600&&p->manifest_auto;i++)tick_game(g,0,0,false);
    CHECK(!g->s.job_count&&!p->manifest_auto&&p->shipments==2&&p->tier==4);
    CHECK(inventory(g,P_DRONE)==16&&inventory(g,P_ARRAY)==25);
    pay(g,(Stack[]){{P_DRONE,4}},1,1);
    for(int i=0;i<12;i++)tick_game(g,0,0,false);
    CHECK(!g->s.job_count&&p->shipments==2&&!deliver(g));
    gain(g,P_DRONE,4);CHECK(deliver(g)&&p->tier==5);
    tick_manifest(g);CHECK(!p->manifest_kind&&!p->manifest_auto);
    return true;
}

static bool contracted_mining(Game *g){
    start(g,PLANET);
    Progress *p=&g->s.p;
    memset(p->tech,1,sizeof p->tech);
    p->tech[T_POTTERY]=0;
    for(int i=3;i<=7;i++)rect_cells(&g->w,i*TILE,0,TILE,TILE,M_AIR);
    CHECK(install(g,B_ASSEMBLER,3)&&install(g,B_DEPOT,4));
    CHECK(install(g,B_FUSION,5)&&stock_add(first_machine(g,B_FUSION),M_DEUTERIUM,6));
    g->s.marks[0]=(Mark){-751,520,true};p->mark_radius[0]=64;
    snprintf(p->mark_name[0],sizeof p->mark_name[0],"Keep me");
    gain(g,P_DRONE,8);gain(g,P_BATTERY,3);p->reserve_packs=3;
    tick_factory(g);
    CHECK(select_manifest(g,MAN_STUDY,T_POTTERY));
    p->manifest_auto=1;p->manifest_mine=3;
    CHECK(!manifest_valid(g));p->manifest_mine=1;
    tick_manifest(g);
    CHECK(!g->s.marks[1].active&&inventory(g,P_DRONE)==8&&g->mining_hold);
    p->reserve_packs=2;tick_manifest(g);
    CHECK(g->s.marks[1].active&&p->wing_lot[1]==6&&p->wings[1].drones==6);
    CHECK(!strcmp(p->mark_name[0],"Keep me")&&!p->wings[0].drones&&p->guide_marks==2);
    CHECK(reload(g)&&p->manifest_auto&&p->manifest_mine&&inventory(g,P_DRONE)==2);
    SupplyBill b;
    CHECK(manifest_bill(g,MAN_STUDY,T_POTTERY,&b)&&b.pending[P_DRONE]==6);
    for(int i=0;i<2000&&p->manifest_auto;i++)tick_game(g,0,0,false);
    CHECK(!p->manifest_auto&&!p->manifest_mine&&!p->research&&!p->tech[T_POTTERY]);
    CHECK(inventory(g,M_CLAY)==6&&inventory(g,P_BATTERY)==2&&inventory(g,P_DRONE)==8);
    CHECK(p->wings[1].charge==wing_pack(g)-6);
    CHECK(research(g,T_POTTERY)&&!inventory(g,M_CLAY));
    return true;
}

// Keep a real supply order moving after the Guide deposit is empty. The
// first mine has been cut out. The next block is native, generated terrain.
static bool roaming_order(Game *g){
    start(g,PLANET);
    Progress *p=&g->s.p;
    memset(p->tech,1,sizeof p->tech);p->tech[T_POTTERY]=0;
    Point q;
    CHECK(terrain_source(M_CLAY,&q));
    for(Pos x=q.x-256;x<q.x+256;x++)
        for(Pos y=q.y-256;y<q.y+256;y++)
            if(matter(&g->w,x,y)==M_CLAY)put(&g->w,x,y,cell(M_AIR));
    for(int i=3;i<=5;i++)rect_cells(&g->w,i*TILE,0,TILE,TILE,M_AIR);
    CHECK(install(g,B_ASSEMBLER,3)&&install(g,B_DEPOT,4));
    CHECK(install(g,B_FUSION,5)&&stock_add(first_machine(g,B_FUSION),M_DEUTERIUM,6));
    gain(g,P_DRONE,8);gain(g,P_BATTERY,8);p->reserve_packs=2;
    tick_factory(g);
    CHECK(select_manifest(g,MAN_STUDY,T_POTTERY));
    p->manifest_auto=p->manifest_mine=1;
    CHECK(!p->manifest_moves);
    p->manifest_moves=4;tick_manifest(g);
    CHECK(p->guide_marks==1&&p->mark_radius[0]==256&&p->ground_moves[0]==4&&p->wing_lot[0]==6);
    // An unfinished order should remember both its limits and its destination.
    for(int i=0;i<1400&&p->ground_moves[0]==4;i++)tick_game(g,0,0,false);
    CHECK(p->ground_moves[0]==3&&g->s.marks[0].x==q.x+512&&inventory(g,P_BATTERY)==7);
    CHECK(reload(g)&&p->manifest_moves==4&&p->ground_moves[0]==3);
    for(int i=0;i<4000&&p->manifest_auto;i++)tick_game(g,0,0,false);
    CHECK(!p->manifest_auto&&!p->manifest_moves&&!p->ground_moves[0]&&!p->wings[0].drones);
    CHECK(inventory(g,M_CLAY)==6&&inventory(g,P_DRONE)==8&&p->drone_ore==6);
    Point next=ground_origin(g,M_CLAY,q);
    CHECK(next.x==g->s.marks[0].x&&next.x>q.x&&next.y==q.y);
    CHECK(inventory(g,P_BATTERY)==7-(next.x-q.x)/512);
    CHECK(select_manifest(g,MAN_NONE,0)&&!p->manifest_moves&&research(g,T_POTTERY));
    return true;
}

static bool cargo_fuel(Game *g){
    start(g,PLANET);
    Progress *p=&g->s.p;p->won=true;p->tier=TIERS-1;
    memset(p->tech,1,sizeof p->tech);p->orbital[0]=1;
    rect_cells(&g->w,64,0,TILE,TILE,M_AIR);
    CHECK(install(g,B_ASSEMBLER,4)&&select_manifest(g,MAN_CROWN,C_RECYCLE));
    Stack cargo[4];crown_bill(C_RECYCLE,cargo);
    for(int i=0;i<4;i++)gain(g,cargo[i].id,cargo[i].id==P_BATTERY?47:cargo[i].n);
    gain(g,M_MG,2);gain(g,M_LI,3);gain(g,P_CABLE,3);gain(g,M_STEAM,1);
    p->reserve_packs=47;p->manifest_auto=1;tick_manifest(g);
    CHECK(!p->shipments&&inventory(g,P_BATTERY)==47);
    p->reserve_packs=46;tick_manifest(g);
    CHECK(p->shipments==1&&inventory(g,P_BATTERY)==46&&order_pending(g,P_BATTERY)==8);
    for(int i=0;i<300&&p->manifest_auto;i++)tick_game(g,0,0,false);
    CHECK(!p->manifest_auto&&inventory(g,P_BATTERY)==54&&!p->crown_project);
    return true;
}

static bool cargo_levels(Game *g){
    start(g,PLANET);
    Progress *p=&g->s.p;
    p->won=true;p->tier=TIERS-1;memset(p->tech,1,sizeof p->tech);
    p->orbital[2]=6;
    CHECK(select_manifest(g,MAN_MODULE,2)&&p->manifest_level==6);
    SupplyBill b;Stack cargo[4];
    CHECK(manifest_bill(g,MAN_MODULE,2,&b)&&launch_cost(g,2,cargo));
    for(int i=0;i<4;i++){
        CHECK(b.need[cargo[i].id]==cargo[i].n);
        gain(g,cargo[i].id,cargo[i].n);
    }
    p->manifest_auto=1;
    CHECK(launch_module(g,2)&&reload(g));
    tick_manifest(g);
    CHECK(!p->manifest_kind&&!p->manifest_auto&&!p->shipments);
    CHECK(!select_manifest(g,MAN_MODULE,2));
    p->launch=p->launch_left=0;p->orbital[2]++;
    CHECK(select_manifest(g,MAN_MODULE,2));
    p->orbital[2]++;p->manifest_auto=1;tick_manifest(g);
    CHECK(!p->manifest_kind&&!p->manifest_auto);
    p->orbital[2]=16;
    CHECK(!select_manifest(g,MAN_MODULE,2)&&!select_manifest(g,MAN_MODULE,4));
    CHECK(select_manifest(g,MAN_CROWN,C_FREIGHT));
    CHECK(manifest_bill(g,MAN_CROWN,C_FREIGHT,&b)&&b.count==4);
    crown_bill(C_FREIGHT,cargo);
    for(int i=0;i<4;i++){
        CHECK(b.need[cargo[i].id]==cargo[i].n);
        if(i)gain(g,cargo[i].id,cargo[i].n);
    }
    p->manifest_auto=1;tick_manifest(g);
    CHECK(p->manifest_auto&&!p->shipments&&!g->s.job_count&&g->manifest_status==D_HOLD);
    gain(g,cargo[0].id,cargo[0].n);tick_manifest(g);
    CHECK(!p->manifest_auto&&!p->crown_project&&!crown_start(g,C_FREIGHT));
    p->crown_project=C_FREIGHT+1;tick_manifest(g);
    CHECK(!p->manifest_kind&&!select_manifest(g,MAN_CROWN,BELT_COUNT));
    return true;
}

static bool keep_crew(Game *g){
    start(g,EMPTY);
    CHECK(install(g,B_LAB,0)&&install(g,B_ASSEMBLER,1));
    Progress *p=&g->s.p;
    p->reserve_steam=8;
    for(int i=0;i<4;i++){
        Stack s=stages[MINING_HUB].cost[i];gain(g,s.id,s.n);
    }
    for(int j=0;j<4;j++)tick_game(g,0,0,false);
    SupplyBill b;
    CHECK(select_manifest(g,MAN_HUB,MINING_HUB)&&manifest_bill(g,MAN_HUB,MINING_HUB,&b));
    CHECK(b.need[P_DRONE]==16&&!shortfall(g,&b,P_DRONE));
    keep_hub_crew(g,true);
    CHECK(reload(g)&&p->keep_hub_crew&&manifest_bill(g,MAN_HUB,MINING_HUB,&b));
    CHECK(b.need[P_DRONE]==24&&shortfall(g,&b,P_DRONE)==8);
    gain(g,P_ARM,4);gain(g,P_CORE,2);gain(g,P_ARRAY,2);gain(g,M_STEAM,14);
    BenchOrder q;
    CHECK(bench_preview(g,&b,&q)&&!q.job.count);
    CHECK(bench_queue(g,&b,&q.job)&&!g->s.job_count&&inventory(g,M_STEAM)==14);
    gain(g,P_BATTERY,1);
    p->manifest_auto=true;
    for(int t=0;t<12&&!g->s.job_count;t++)tick_game(g,0,0,false);
    CHECK(g->s.job_count==1&&p->shipments==1&&inventory(g,M_STEAM)==8);
    CHECK(!inventory(g,P_ARM)&&inventory(g,P_ARRAY)==stages[MINING_HUB].cost[2].n&&!inventory(g,P_CORE)&&!inventory(g,P_BATTERY));
    CHECK(manifest_bill(g,MAN_HUB,MINING_HUB,&b)&&!shortfall(g,&b,P_DRONE));
    for(int t=0;t<250&&g->s.job_count;t++)tick_game(g,0,0,false);
    CHECK(!g->s.job_count&&inventory(g,P_DRONE)==24&&inventory(g,M_STEAM)==8);
    CHECK(deliver(g)&&inventory(g,P_DRONE)==8&&!p->keep_hub_crew&&p->tier==5);
    CHECK(reload(g)&&inventory(g,P_DRONE)==8);
    return true;
}

int test_procure(void){
    Game *g=calloc(1,sizeof *g);
    bool ok=g&&costs(g)&&chain(g)&&limits(g)&&recycling(g)&&seeded(g)&&build_many(g)&&site_limit(g)
        &&early_study(g)&&milestone_order(g)&&cargo_levels(g)&&contracted_mining(g)&&roaming_order(g)&&cargo_fuel(g)&&keep_crew(g);
    if(g)game_free(g);
    free(g);
    return !ok;
}
