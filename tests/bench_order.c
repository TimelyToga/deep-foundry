#define _POSIX_C_SOURCE 200809L
#include "procure.h"
#include <unistd.h>

#define REQUIRE(t) do{if(!(t)){fprintf(stderr,"Bench %s at %d: %s\n",__func__,__LINE__,#t);return false;}}while(0)

static Building *built(Game *g,int kind,int x){
    for(int i=0;i<3;i++){
        Stack s=machines[kind].cost[i];
        if(s.n)gain(g,s.id,s.n);
    }
    return place(g,kind,x*TILE,0,0,false);
}
static void start(Game *g){
    game_free(g);game_init(g,2177,EMPTY,false);
    g->silent=true;
    memset(g->s.p.tech,1,T_LOGISTICS+1);
    g->s.p.tier=1;g->focus_rx=g->focus_ry=64;
    rect_cells(&g->w,0,0,16,1,M_STONE);
    g->s.bot.x=8;
}
static bool resume(Game *g){
    char path[]="/tmp/timtech-bench-XXXXXX";
    int fd=mkstemp(path);REQUIRE(fd>=0);close(fd);
    bool ok=save_game(g,path)&&load_game(g,path);
    unlink(path);
    return ok;
}
static bool assembly(Game *g){
    start(g);
    BenchOrder work,repeat;
    SupplyBill bill;
    REQUIRE(built(g,B_PRESS,3)&&place(g,B_ASSEMBLER,4*TILE,0,0,true));
    gain(g,M_BRONZE,6);gain(g,M_CLAY,3);gain(g,P_TUBE,3);gain(g,P_PLATE,2);gain(g,P_BRICK_MOLD,1);
    supply_bill(g,&bill);
    REQUIRE(bill.need[P_TUBE]==3&&bench_preview(g,&bill,&work));
    REQUIRE(built(g,B_LAB,2));
    supply_bill(g,&bill);
    REQUIRE(!bench_preview(g,&bill,&work)&&work.stacks==2&&work.short_stacks==2);
    REQUIRE(!g->s.job_count&&inventory(g,M_BRONZE)==6&&inventory(g,P_TUBE)==3);
    REQUIRE(work.job.held[M_BRONZE]==6&&work.job.held[M_CLAY]==3&&!work.job.held[P_TUBE]&&work.job.held[P_PLATE]==2);
    for(int i=0;i<work.job.count;i++)REQUIRE(!recipes[work.job.steps[i].recipe].machine);
    pay(g,(Stack[]){{M_CLAY,1}},1,1);
    REQUIRE(bench_queue(g,&bill,&work.job)&&!g->s.job_count);
    gain(g,M_CLAY,1);
    REQUIRE(!bench_queue(g,&bill,&work.job)&&g->s.job_count==1);
    REQUIRE(!inventory(g,M_BRONZE)&&inventory(g,P_TUBE)==3&&order_pending(g,P_TUBE)==1);
    REQUIRE(order_pending(g,P_BRONZE_GEAR)==4&&order_pending(g,P_PISTON)==2);
    supply_bill(g,&bill);REQUIRE(bench_preview(g,&bill,&repeat)&&!repeat.job.count);
    REQUIRE(resume(g));
    cancel_job(g,0);
    REQUIRE(inventory(g,M_BRONZE)==6&&inventory(g,P_BRICK_MOLD)==1&&inventory(g,P_TUBE)==3);
    supply_bill(g,&bill);
    REQUIRE(!bench_queue(g,&bill,&work.job));
    for(int i=0;i<600&&g->s.jobs[0].step<1;i++)tick_game(g,0,0,false);
    REQUIRE(g->s.job_count==1&&g->s.jobs[0].step==1&&resume(g));
    for(int i=0;i<800&&g->plans;i++)tick_game(g,0,0,false);
    REQUIRE(!g->plans&&!g->s.job_count&&g->placed[B_ASSEMBLER]==1);
    REQUIRE(inventory(g,P_TUBE)==1&&inventory(g,P_BRONZE_GEAR)==1&&!inventory(g,P_PISTON));
    REQUIRE(!inventory(g,P_PLATE)&&inventory(g,P_BRICK_MOLD)==1&&!inventory(g,M_CLAY)&&!inventory(g,M_BRONZE));
    REQUIRE(!g->s.p.shipments);
    return true;
}

static bool bank(Game *g,bool automatic){
    start(g);
    Progress *p=&g->s.p;
    p->tier=2;
    memset(p->tech,1,T_NETWORK+1);
    REQUIRE(built(g,B_LAB,2)&&built(g,B_ASSEMBLER,3));
    REQUIRE(place(g,B_BATTERY,4*TILE,0,0,true));
    gain(g,P_BATTERY,2);p->reserve_packs=4;
    gain(g,P_CABLE,6);gain(g,P_PLATE,8);gain(g,M_CELL,8);gain(g,M_STEAM,2);
    SupplyBill bill;
    // A manual Hub payment can use all held packs. A plan must leave four.
    REQUIRE(manifest_bill(g,MAN_HUB,2,&bill)&&shortfall(g,&bill,P_BATTERY)==10);
    supply_bill(g,&bill);
    REQUIRE(bill.need[P_BATTERY]==3&&shortfall(g,&bill,P_BATTERY)==5);
    BenchOrder work;
    if(automatic){
        p->tech[T_DRONES]=1;
        first_machine(g,B_ASSEMBLER)->recipe=STATION_DISPATCH;
        p->auto_supply=1;p->shipments_left=1;
        tick_supply(g);
        REQUIRE(p->shipments==1&&!p->shipments_left);
    }else{
        REQUIRE(bench_preview(g,&bill,&work)&&!work.job.count);
        REQUIRE(bench_queue(g,&bill,&work.job)&&!g->s.job_count);
        Building *b=first_machine(g,B_ASSEMBLER);
        REQUIRE(b&&inventory(g,M_STEAM)==2);
        b->recipe=recipe_for(g,P_BATTERY,true);
        REQUIRE(b->recipe>=0&&!station_load(g,b,2,NULL,true));
        for(int i=0;i<240&&stock_count(b,P_BATTERY)<8;i++)tick_game(g,0,0,false);
        REQUIRE(g->plans&&inventory(g,P_BATTERY)==2&&!g->s.job_count);
        REQUIRE(stock_take(b,P_BATTERY,8)==8);
        gain(g,P_BATTERY,8);
    }
    supply_bill(g,&bill);
    REQUIRE(bill.pending[P_BATTERY]==(automatic?8:0)&&!shortfall(g,&bill,P_BATTERY));
    REQUIRE(bench_preview(g,&bill,&work)&&!work.job.count);
    for(int i=0;i<240&&g->plans;i++)tick_game(g,0,0,false);
    REQUIRE(!g->plans&&!g->s.job_count&&g->placed[B_BATTERY]==1);
    REQUIRE(inventory(g,P_BATTERY)==7&&automation_stock(g,P_BATTERY)==3);
    return true;
}

static bool deliverable(Game *g){
    start(g);
    REQUIRE(built(g,B_LAB,2)&&built(g,B_PRESS,3));
    g->s.p.tech[T_JETS]=0;
    REQUIRE(select_manifest(g,MAN_STUDY,T_JETS));
    BenchOrder work;
    SupplyBill bill;
    REQUIRE(manifest_bill(g,MAN_STUDY,T_JETS,&bill));
    gain(g,M_BRONZE,2);gain(g,M_CLAY,1);
    REQUIRE(!bench_preview(g,&bill,&work)&&work.short_stacks==2&&work.stacks==1);
    REQUIRE(!bench_queue(g,&bill,&work.job));
    for(int i=0;i<180&&g->s.job_count;i++)tick_game(g,0,0,false);
    REQUIRE(!g->s.job_count&&inventory(g,P_TUBE)==3&&!inventory(g,M_BRONZE));
    REQUIRE(!g->s.p.research&&!g->s.p.tech[T_JETS]);
    gain(g,P_WIRE,3);REQUIRE(research(g,T_JETS));
    REQUIRE(inventory(g,P_TUBE)==1&&!inventory(g,P_WIRE));
    return true;
}
int test_bench_order(void){
    Game *g=calloc(1,sizeof *g);
    bool ok=g&&assembly(g)&&bank(g,false)&&bank(g,true)&&deliverable(g);
    if(g)game_free(g);
    free(g);
    return !ok;
}
