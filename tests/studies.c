#define _POSIX_C_SOURCE 200809L
#include "studies.h"
#include "procure.h"
#include "drones.h"
#include <unistd.h>

#define CHECK(test) do { if(!(test)){ \
    fprintf(stderr,"Studies %s line %d: %s\n",__func__,__LINE__,#test); return false; \
} } while(0)

static void play(Game *g,int ticks){
    while(ticks-->0)tick_game(g,0,0,false);
}

static void supply(Game *g,const Stack *cost,int count){
    for(int i=0;i<count;i++)if(cost[i].n)gain(g,cost[i].id,cost[i].n);
}

static Building *build(Game *g,int kind,int x){
    supply(g,machines[kind].cost,3);
    Building *b = place(g,kind,x*TILE,0,0,false);
    if (b && processor(kind)) b->recipe = STATION_DISPATCH;
    return b;
}

static void reset(Game *g,int last){
    game_free(g);
    game_init(g,73,EMPTY,false);
    g->silent=true;
    g->focus_rx=g->focus_ry=48;
    g->s.p.tier=tech_tier(last);
    for(int t=1;t<=last;t++)g->s.p.tech[t]=true;
    rect_cells(&g->w,32,0,TILE,1,M_STONE);
}

static bool reload(Game *g){
    char path[]="/tmp/starfall-studies-XXXXXX";
    int fd=mkstemp(path);
    CHECK(fd>=0);
    close(fd);
    Progress before=g->s.p;
    bool ok=save_game(g,path)&&load_game(g,path);
    unlink(path);
    g->focus_rx=g->focus_ry=48;
    CHECK(ok&&studies_valid(g)&&!memcmp(&before,&g->s.p,sizeof before));
    return true;
}

// Find the required set independently of the planner's traversal order.
// Each entry must be ready when reached, even T_FUSION which needs the
// later-numbered T_SUPER. Shared dependencies appear and cost exactly once.
static bool curricula(Game *g){
    reset(g,T_FREE);
    for(int goal=1;goal<STUDY_GOALS;goal++){
        int age=goal<TECH_COUNT?tech_tier(goal):(goal-STUDY_HUB)%TIERS;
        CHECK(studies_age(goal)==age);
        g->s.p.tier=age;
        bool need[TECH_COUNT]={0},done[TECH_COUNT]={[T_FREE]=true};
        if(goal<TECH_COUNT)need[goal]=true;
        else if(goal<STUDY_AGE){
            for(int i=0;i<COUNT(stages[age].requires);i++){
                int t=stages[age].requires[i];
                if(t>0)need[t]=true;
            }
        }else{
            for(int t=1;t<TECH_COUNT;t++)if(tech_tier(t)==age)need[t]=true;
        }
        bool changed;
        do{
            changed=false;
            for(int t=1;t<TECH_COUNT;t++)if(need[t]){
                for(int j=0;j<3;j++){
                    int r=techs[t].requires[j];
                    if(r>0&&!need[r])need[r]=changed=true;
                }
            }
        }while(changed);
        Curriculum plan;
        studies_plan(g,goal,&plan);
        int seconds=0,cost[ITEM_COUNT]={0};
        CHECK(plan.count>0&&plan.count<TECH_COUNT);
        for(int i=0;i<plan.count;i++){
            int t=plan.ids[i];
            CHECK(t>0&&t<TECH_COUNT&&need[t]&&!done[t]);
            for(int j=0;j<3;j++){
                int r=techs[t].requires[j];
                CHECK(r<0||done[r]);
                Stack s=techs[t].cost[j];
                cost[s.id]+=s.n;
            }
            seconds+=techs[t].seconds;
            done[t]=true;
        }
        for(int t=1;t<TECH_COUNT;t++)CHECK(need[t]==done[t]);
        CHECK(seconds==plan.seconds&&!memcmp(cost,plan.cost,sizeof cost));
    }
    return true;
}

static bool activation(Game *g){
    reset(g,T_ELECTRIC);
    Progress *p=&g->s.p;
    CHECK(machines[B_COMPUTER].tech==T_ELECTRIC&&machines[B_COMPUTER].watts==32);
    CHECK(build(g,B_LAB,0));
    Building *ghost=place(g,B_COMPUTER,0,TILE,0,true);
    CHECK(ghost&&ghost->ghost&&!studies_start(g,T_SOLAR,false));
    CHECK(remove_building(g,ghost)&&build(g,B_COMPUTER,1));
    CHECK(remove_building(g,first_machine(g,B_LAB))&&!studies_start(g,T_SOLAR,false));
    CHECK(build(g,B_LAB,0));
    p->tech[T_ELECTRIC]=false;
    CHECK(studies_block(g,T_SOLAR)&&!studies_start(g,T_SOLAR,false));
    p->tech[T_ELECTRIC]=true;
    int blocked[]={-1,T_FREE,T_ELECTRIC,T_REFINING,STUDY_AGE+3,STUDY_HUB+3,STUDY_GOALS};
    for(int i=0;i<COUNT(blocked);i++){
        CHECK(studies_block(g,blocked[i])&&!studies_start(g,blocked[i],true));
        CHECK(!p->studies.running);
    }
    supply(g,techs[T_SOLAR].cost,3);
    CHECK(!studies_block(g,T_SOLAR)&&studies_start(g,T_SOLAR,false));
    play(g,30);
    CHECK(!p->research&&inventory(g,P_KIT1)==2&&p->studies.running);
    CHECK(studies_computer(g)==-1&&!studies_speed(g));
    return true;
}

static bool setup(Game *g,int last){
    reset(g,last);
    CHECK(build(g,B_COMPUTER,0)&&build(g,B_LAB,1));
    Building *turbine=build(g,B_TURBINE,-1);
    CHECK(turbine&&stock_add(turbine,M_STEAM,96)==96);
    play(g,1);
    return true;
}

static bool power(Game *g){
    CHECK(setup(g,T_WIRING));
    Progress *p=&g->s.p;
    Building *cpu=first_machine(g,B_COMPUTER),*turbine=first_machine(g,B_TURBINE);
    p->tier=5;
    gain(g,P_PLATE,14);
    CHECK(upgrade_machine(g,turbine));
    supply(g,techs[T_SOLAR].cost,3);
    supply(g,techs[T_LOGIC].cost,3);
    CHECK(studies_start(g,T_LOGIC,false)&&studies_next(g)==T_SOLAR);
    play(g,20);
    CHECK(p->research==T_SOLAR&&p->studies.managed&&inventory(g,P_KIT1)==3);
    for(int level=0;level<=3;level++){
        if(level)CHECK(upgrade_machine(g,cpu));
        int before=p->research_left;
        play(g,3);
        CHECK(watts_used(cpu)==(32<<level)&&g->networks[cpu->network].demand==(32<<level));
        CHECK(studies_computer(g)==0&&studies_speed(g)==(200<<level));
        CHECK(before-p->research_left==3*(2<<level));
    }
    Building *second=build(g,B_COMPUTER,-2);
    CHECK(second);
    int before=p->research_left;
    play(g,1);
    CHECK(studies_computer(g)==0&&studies_speed(g)==1600&&before-p->research_left==16);
    cpu->disabled=g->power_dirty=true;
    play(g,1);
    CHECK(studies_computer(g)==second-g->s.buildings&&before-p->research_left==18);
    CHECK(remove_building(g,second)&&remove_building(g,turbine));
    cpu->disabled=false;
    before=p->research_left;
    play(g,20);
    CHECK(!studies_speed(g)&&p->research_left==before&&p->studies.running);
    CHECK(reload(g));

    // A 160 W turbine supplies 62%, then 63%, of a 256 W load.
    turbine=build(g,B_TURBINE,-1);
    CHECK(turbine&&stock_add(turbine,M_STEAM,8)==8);
    play(g,1);
    CHECK(turbine->fuel==7*160&&studies_speed(g)==992);
    CHECK(before-p->research_left==9&&p->studies.credit==92);
    Studies active=p->studies;
    p->studies.credit=100;
    CHECK(!studies_valid(g));
    p->studies=active;
    p->studies.goal=STUDY_GOALS;
    CHECK(!studies_valid(g));
    p->studies=active;
    turbine->disabled=g->power_dirty=true;
    play(g,7);
    CHECK(before-p->research_left==9&&p->studies.credit==92&&reload(g));
    turbine->disabled=false;
    g->power_dirty=true;
    play(g,1);
    CHECK(studies_speed(g)==1008&&before-p->research_left==20&&!p->studies.credit);
    play(g,1);
    before=p->research_left;
    studies_stop(g);
    CHECK(!p->studies.running&&!p->studies.managed&&!p->studies.credit);
    CHECK(p->research==T_SOLAR&&p->research_left==before&&reload(g));
    play(g,3);
    CHECK(p->research_left==before-3&&inventory(g,P_KIT1)==3);
    play(g,before-3+30);
    CHECK(p->tech[T_SOLAR]&&!p->research&&!p->tech[T_LOGIC]&&inventory(g,P_KIT1)==3);
    return true;
}

// On separate grids, the 4x machine at full power beats a 16x machine
// sharing its turbine with a 400 W particle ring. Removing the load flips
// the choice without restarting the paid study.
static bool surface_bench(Game *g){
    CHECK(setup(g,T_ELECTRIC));
    Progress *p=&g->s.p;
    p->tech[T_JETS]=false;
    supply(g,techs[T_JETS].cost,3);
    Building *bench=first_machine(g,B_LAB);
    bench->disabled=g->power_dirty=true;
    CHECK(studies_start(g,T_JETS,false));
    play(g,25);
    CHECK(!p->research&&inventory(g,P_TUBE)==2&&inventory(g,P_WIRE)==3);
    bench->disabled=false;
    g->power_dirty=true;
    play(g,2);
    CHECK(p->research==T_JETS&&p->studies.managed&&!inventory(g,P_TUBE));
    int left=p->research_left;
    CHECK(remove_building(g,bench));
    play(g,15);
    CHECK(p->research_left==left&&reload(g));
    studies_stop(g);
    play(g,left);
    CHECK(p->tech[T_JETS]&&!p->research);
    return true;
}

static bool competing(Game *g){
    CHECK(setup(g,T_SPIN));
    Progress *p=&g->s.p;
    Building *fast=first_machine(g,B_COMPUTER),*ring=build(g,B_ACCEL,-2);
    Building *other=build(g,B_COMPUTER,12),*turbine=build(g,B_TURBINE,13);
    CHECK(ring&&other&&turbine&&stock_add(turbine,M_STEAM,8)==8);
    gain(g,P_PLATE,14);
    for(int i=0;i<3;i++)CHECK(upgrade_machine(g,fast));
    CHECK(upgrade_machine(g,other));
    supply(g,techs[T_LATTICE].cost,3);
    CHECK(studies_start(g,T_LATTICE,false));
    play(g,2);
    CHECK(p->research==T_LATTICE&&fast->fraction>0&&fast->fraction<=25&&other->fraction==100);
    CHECK(studies_computer(g)==other-g->s.buildings&&studies_speed(g)==400);
    int before=p->research_left;
    play(g,5);
    CHECK(before-p->research_left==20);
    CHECK(remove_building(g,ring));
    play(g,1);
    CHECK(studies_computer(g)==0&&studies_speed(g)==16*fast->fraction&&studies_speed(g)>900);
    Building *lab=first_machine(g,B_LAB);
    lab->disabled=true;
    before=p->research_left;
    play(g,5);
    CHECK(p->research_left==before);
    lab->disabled=false;
    play(g,1);
    CHECK(p->research_left<before);
    return true;
}

// The Hub bill is already in the pack. Even if the program finishes all
// prerequisites, the player must still choose and pay for the repair.
static bool hub(Game *g){
    CHECK(setup(g,T_ELECTRIC));
    Progress *p=&g->s.p;
    int goal=STUDY_HUB+p->tier;
    int reserve[ITEM_COUNT]={0};
    const Stage *stage=&stages[p->tier];
    supply(g,stage->cost,4);
    memcpy(reserve,p->amount,sizeof reserve);
    for(int t=T_WIRING;t<=T_SONAR;t++)supply(g,techs[t].cost,3);
    CHECK(research(g,T_WIRING));
    Curriculum plan;
    studies_plan(g,goal,&plan);
    CHECK(plan.count==7&&plan.cost[P_WIRE]==0&&plan.cost[P_RUBBER]==0);
    CHECK(plan.cost[P_KIT1]==18);
    int before=p->research_left;
    CHECK(studies_start(g,goal,false));
    play(g,15);
    CHECK(!p->studies.managed&&p->research_left==before-15);
    play(g,before-15);
    CHECK(p->tech[T_WIRING]);
    for(int i=0;i<100&&p->research!=T_NETWORK;i++)play(g,15);
    CHECK(p->research==T_NETWORK&&p->studies.managed);
    CHECK(inventory(g,P_BATTERY)==reserve[P_BATTERY]&&reload(g));
    play(g,600);
    CHECK(!p->studies.running&&!p->research&&p->tier==2&&!p->won);
    for(int t=T_WIRING;t<=T_SONAR;t++)CHECK(p->tech[t]);
    CHECK(!memcmp(p->amount,reserve,sizeof reserve));
    CHECK(!studies_start(g,goal,true)&&deliver(g)&&p->tier==3);
    return true;
}

// One assembler job makes ten kits. The recipe needs two steam in both
// cases, plus either one steam or a non-reserved pack for the shipment.
static bool craft(Game *g,bool network){
    CHECK(setup(g,network?T_NETWORK:T_ELECTRIC));
    Progress *p=&g->s.p;
    int t=network?T_SONAR:T_SOLAR;
    CHECK(build(g,B_ASSEMBLER,-2));
    gain(g,P_KIT0,2);
    gain(g,P_ROTOR,1);
    gain(g,M_FE,3);
    gain(g,M_STEAM,2);
    gain(g,P_BATTERY,2);
    p->reserve_packs=2;
    supply(g,techs[t].cost+1,2);
    Stack freight={network?P_BATTERY:M_STEAM,1};
    supply(g,&freight,1);
    CHECK(studies_start(g,t,false));
    play(g,45);
    CHECK(!p->research&&!g->s.job_count&&!p->shipments);
    studies_stop(g);
    pay(g,&freight,1,1);
    CHECK(studies_start(g,t,true));
    play(g,45);
    CHECK(!p->research&&!p->shipments&&!g->s.job_count);
    CHECK(inventory(g,P_BATTERY)==2&&inventory(g,M_STEAM)==2);
    supply(g,&freight,1);
    Building *turbine=first_machine(g,B_TURBINE);
    turbine->disabled=g->power_dirty=true;
    play(g,30);
    CHECK(!g->s.job_count&&!p->shipments&&!studies_speed(g));
    turbine->disabled=false;
    g->power_dirty=true;
    for(int i=0;i<45&&!g->s.job_count;i++)play(g,1);
    CHECK(g->s.job_count==1&&order_pending(g,P_KIT1)==10&&p->shipments==1);
    CHECK(!inventory(g,M_STEAM)&&inventory(g,P_BATTERY)==2);
    CHECK(!inventory(g,P_KIT0)&&!inventory(g,P_ROTOR)&&!inventory(g,M_FE));
    CHECK(p->shipments_left==(network?31:0)&&reload(g));
    play(g,300);
    CHECK(p->tech[t]&&!p->studies.running&&!p->research&&!g->s.job_count);
    CHECK(p->made[P_KIT1]==10&&inventory(g,P_KIT1)==10-techs[t].cost[0].n);
    CHECK(p->shipments==1&&!p->order_count);
    return true;
}

// Before drones, ordinary stock orders still need the intermediate parts.
// Study Craft can commission the whole chain. Three steam go to assembly
// and one pays freight. Four glass must be left for the actual study.
static bool chain(Game *g){
    CHECK(setup(g,T_ELECTRIC));
    Progress *p=&g->s.p;
    CHECK(build(g,B_ASSEMBLER,-2)&&build(g,B_KILN,-3));
    Stack materials[]={{M_GLASS,6},{M_QUARTZ,6},{M_SOIL,4},{M_FE,6},{M_BRONZE,5},
                       {M_BRICK,3},{M_SAND,2},{M_CHAR,1},{M_STEAM,4}};
    supply(g,materials,COUNT(materials));
    int before[ITEM_COUNT];
    memcpy(before,p->amount,sizeof before);
    CHECK(studies_start(g,T_SOLAR,true));
    play(g,30);
    CHECK(!p->research&&!g->s.job_count&&!p->shipments&&!p->shipments_left);
    CHECK(!memcmp(p->amount,before,sizeof before));
    CHECK(build(g,B_PRESS,-4));
    int kit=recipe_for(g,P_KIT1,false);
    CHECK(kit>=0&&dispatch_issue(g,(Order){kit,2})==D_MISSING);
    CHECK(!p->shipments&&!g->s.job_count&&!memcmp(p->amount,before,sizeof before));
    for(int i=0;i<30&&!g->s.job_count;i++)play(g,1);
    CHECK(g->s.job_count==1&&g->s.jobs[0].count==7&&order_pending(g,P_KIT1)==10);
    CHECK(p->shipments==1&&!p->shipments_left&&!inventory(g,M_STEAM));
    CHECK(!p->research&&inventory(g,M_GLASS)==4&&inventory(g,M_QUARTZ)==6&&reload(g));
    play(g,600);
    CHECK(p->tech[T_SOLAR]&&!p->studies.running&&!g->s.job_count&&p->shipments==1);
    for(int i=0;i<COUNT(materials);i++)CHECK(!inventory(g,materials[i].id));
    Stack surplus[]={{P_GLASS,2},{P_KIT0,14},{P_BRICK_MOLD,7},{P_BRONZE_GEAR,4},
                     {P_PLATE,3},{P_ROTOR,3},{P_KIT1,8}};
    for(int i=0;i<COUNT(surplus);i++)CHECK(inventory(g,surplus[i].id)==surplus[i].n);
    return true;
}

static bool switch_control(Game *g){
    CHECK(setup(g,T_ARC));
    Progress *p=&g->s.p;
    Building *assembly=build(g,B_ASSEMBLER,-2);
    Building *gate=build(g,B_SWITCH,-3);
    CHECK(assembly&&gate&&build(g,B_KILN,-4));
    supply(g,techs[T_OPTICS].cost,2);
    gain(g,M_GLASS,2);gain(g,M_SAND,3);gain(g,M_CHAR,1);gain(g,P_BATTERY,1);
    CHECK(studies_start(g,T_OPTICS,true));
    play(g,21);
    CHECK(!assembly->fraction&&assembly->status==PAUSED);
    CHECK(!p->shipments&&!g->s.job_count&&g->study_status==D_ASSEMBLER);
    CHECK(inventory(g,M_SAND)==3&&inventory(g,P_BATTERY)==1);
    gate->disabled=g->power_dirty=true;
    play(g,12);
    CHECK(p->shipments==1&&g->s.job_count==1&&!inventory(g,P_BATTERY));
    play(g,360);
    CHECK(p->tech[T_OPTICS]&&!inventory(g,M_GLASS)&&!p->studies.running);
    return true;
}

static bool shortage(Game *g){
    CHECK(setup(g,T_MOTORS));
    Progress *p=&g->s.p;
    supply(g,techs[T_NETWORK].cost,3);
    p->reserve_packs=1;
    CHECK(studies_start(g,T_NETWORK,false));
    play(g,45);
    CHECK(!p->research&&inventory(g,P_BATTERY)==2&&inventory(g,P_RELAY)==2);
    gain(g,P_BATTERY,1);
    play(g,270);
    CHECK(p->tech[T_NETWORK]&&inventory(g,P_BATTERY)==1);
    return true;
}

// A stock order could send a crew to this known deposit. Enabling Craft
// on the study alone must leave the depot, drones and deposit untouched.
static bool mining(Game *g){
    game_free(g);
    game_init(g,133,PLANET,false);
    g->silent=true;
    g->focus_rx=g->focus_ry=48;
    Progress *p=&g->s.p;
    p->tier=5;
    for(int t=1;t<=T_QUANTUM;t++)p->tech[t]=t!=T_ALUMINIUM;
    rect_cells(&g->w,3*TILE,0,5*TILE,TILE,M_AIR);
    CHECK(build(g,B_ASSEMBLER,3)&&build(g,B_DEPOT,4)&&build(g,B_COMPUTER,5)&&build(g,B_LAB,6));
    Building *ring=build(g,B_FUSION,7);
    CHECK(ring&&stock_add(ring,M_DEUTERIUM,1)==1);
    Point site;
    CHECK(terrain_source(M_AL_ORE,&site)&&matter(&g->w,site.x,site.y)==M_AL_ORE);
    supply(g,techs[T_ALUMINIUM].cost,1);
    supply(g,techs[T_ALUMINIUM].cost+2,1);
    gain(g,P_DRONE,4);
    gain(g,P_BATTERY,4);
    CHECK(studies_start(g,T_ALUMINIUM,true));
    play(g,120);
    CHECK(!p->research&&p->studies.running&&!g->s.job_count&&!p->shipments&&!p->order_count);
    CHECK(matter(&g->w,site.x,site.y)==M_AL_ORE&&!p->harvested[M_AL_ORE]&&!p->drone_ore);
    CHECK(!p->manifest_mine&&!p->guide_marks&&inventory(g,P_DRONE)==4&&inventory(g,P_BATTERY)==4);
    gain(g,M_AL_ORE,6);
    play(g,300);
    CHECK(p->tech[T_ALUMINIUM]&&!p->studies.running&&!inventory(g,M_AL_ORE));
    return true;
}

// The Mantle extractor needs 36 real cells per batch, more than one lot.
// A single pack can pay for all the cuts if the Guide pin is reused.
static bool paid_mines(Game *g){
    game_free(g);
    game_init(g,133,PLANET,false);
    g->silent=true;
    g->focus_rx=g->focus_ry=48;
    Progress *p=&g->s.p;
    p->tier=6;
    for(int t=1;t<=T_CORE;t++)p->tech[t]=true;
    rect_cells(&g->w,3*TILE,0,6*TILE,TILE,M_AIR);
    CHECK(build(g,B_ASSEMBLER,3)&&build(g,B_DEPOT,4)&&build(g,B_COMPUTER,5)&&build(g,B_LAB,6));
    Building *ring=build(g,B_FUSION,7);
    CHECK(ring&&stock_add(ring,M_DEUTERIUM,2)==2);
    Point site;
    CHECK(terrain_source(M_SOL_ORE,&site)&&matter(&g->w,site.x,site.y)==M_SOL_ORE);
    CHECK(!studies_block(g,T_STARS));
    p->tech[T_DRONES]=false;
    CHECK(!studies_start_mining(g,T_STARS));
    p->tech[T_DRONES]=true;p->tech[T_QUANTUM]=false;
    CHECK(!studies_start_mining(g,T_STARS));
    p->tech[T_QUANTUM]=true;
    p->study_mine=1;
    CHECK(!studies_valid(g));
    p->study_mine=0;
    supply(g,techs[T_STARS].cost,1);
    supply(g,techs[T_STARS].cost+2,1);
    gain(g,P_COOLANT,2);
    gain(g,P_DRONE,2);
    gain(g,P_BATTERY,3);
    p->reserve_packs=2;
    CHECK(select_manifest(g,MAN_HUB,6));
    p->manifest_auto=1; // Unavailable Hub recipes must not redirect the program.
    CHECK(!order_set(g,recipe_for(g,P_DRONE,false),2));
    CHECK(!mine_order(g,0,1,3));
    Order order=p->orders[0];
    MineRule rule=p->mine_rules[0];
    // Even a player's pin at exactly the right seam stays idle.
    g->s.marks[0]=(Mark){site.x,site.y,true};
    p->mark_radius[0]=128;
    strcpy(p->mark_name[0],"Home");
    g->s.marks[3]=(Mark){0,500,true};
    p->mark_radius[3]=128;p->guide_marks=1<<3;
    CHECK(studies_start_mining(g,T_STARS)&&studies_valid(g));
    p->studies.craft=0;
    CHECK(!studies_valid(g));
    p->studies.craft=1;
    play(g,30);
    CHECK(g->study_fix==STUDY_STATION&&g->study_station==B_TAP&&!p->drone_ore);
    CHECK(build(g,B_TAP,8));
    play(g,30);
    CHECK(g->study_fix==STUDY_DRONE&&!p->drone_ore&&!p->shipments);
    gain(g,P_DRONE,12);
    play(g,30);
    CHECK(g->study_fix==STUDY_PACK&&g->study_item==M_SOL_ORE&&!p->drone_ore);
    CHECK(inventory(g,P_DRONE)==14&&!p->shipments&&inventory(g,P_BATTERY)==3);
    gain(g,P_BATTERY,1);
    play(g,30);
    CHECK(p->wings[3].drones==12&&p->wing_lot[3]==32&&inventory(g,P_DRONE)==2);
    for(int i=0;i<90&&!p->wings[3].cargo;i++)play(g,1);
    CHECK(p->wings[3].cargo&&p->drone_ore&&g->drone_packs==1);
    Point cut=p->wings[3].source;
    CHECK(matter(&g->w,cut.x,cut.y)==M_AIR&&reload(g));
    CHECK(p->study_mine&&inventory(g,P_BATTERY)==3);
    studies_stop(g);
    CHECK(!p->study_mine&&!g->study_hold);
    play(g,300);
    CHECK(p->drone_ore==32&&inventory(g,P_DRONE)==14&&!p->shipments);
    CHECK(studies_start_mining(g,T_STARS));
    for(int i=0;i<1200&&!p->research;i++){
        play(g,1);
        CHECK(p->wing_lot[3]<=32&&inventory(g,P_BATTERY)>=2);
    }
    CHECK(p->research==T_STARS&&p->studies.managed&&p->study_mine);
    CHECK(p->drone_ore==72&&p->harvested[M_SOL_ORE]==72&&p->made[M_SOL]==8);
    CHECK(!inventory(g,M_SOL_ORE)&&!inventory(g,M_SOL)&&!inventory(g,P_COOLANT));
    CHECK(!inventory(g,P_KIT5)&&!inventory(g,P_COMPOSITE)&&inventory(g,P_DRONE)==14);
    CHECK(p->shipments==2&&p->shipments_left==shipment_size(g)-2&&inventory(g,P_BATTERY)==2);
    CHECK(reload(g));
    play(g,500);
    CHECK(p->tech[T_STARS]&&!p->research&&!p->studies.running&&!p->study_mine&&!g->study_hold);
    CHECK(p->shipments==2&&p->drone_ore==72&&p->guide_marks==(1<<3));
    CHECK(!p->wings[0].charge&&g->s.marks[0].x==site.x&&g->s.marks[0].y==site.y&&!strcmp(p->mark_name[0],"Home"));
    CHECK(p->manifest_kind==MAN_HUB&&p->manifest_id==6&&p->manifest_auto&&!p->manifest_mine);
    CHECK(p->order_count==1&&!memcmp(&order,p->orders,sizeof order)&&!memcmp(&rule,p->mine_rules,sizeof rule));
    return true;
}

int test_studies(void){
    Game *g=calloc(1,sizeof *g);
    if(!g)return 1;
    bool ok=curricula(g)&&activation(g)&&power(g)&&surface_bench(g)&&competing(g)&&hub(g)&&
            craft(g,false)&&craft(g,true)&&chain(g)&&shortage(g)&&switch_control(g)&&mining(g)&&paid_mines(g);
    game_free(g);
    free(g);
    return ok?0:1;
}
