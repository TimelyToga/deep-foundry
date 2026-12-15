#define _POSIX_C_SOURCE 200809L
#include "helios.h"
#include "mining_plan.h"
#include "outpost.h"
#include "procure.h"
#include <inttypes.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"Helios %s:%d tick %" PRIu64 "  %s\n",__func__,__LINE__,g->s.p.elapsed,#x);return false; } } while(0)
static void advance(Game *g,int n){for(int i=0;i<n;i++)tick_game(g,0,0,false);}
static bool checkpoint(Game *g){
    char path[]="build/helios-XXXXXX";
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

static bool equip_at(Game *g,Pos x,Pos y,int kind){
    for(int j=0;j<COUNT(machines[kind].cost);j++){
        Stack s=machines[kind].cost[j];if(s.id)gain(g,s.id,s.n);
    }
    Building *b=place(g,kind,x,y,0,false);
    CHECK(b&&!b->ghost);
    gain(g,P_PLATE,12);
    for(int j=0;j<3;j++)CHECK(upgrade_machine(g,b));
    return true;
}

static bool build(Game *g,int x,int kind){return equip_at(g,x,-144,kind);}

static bool drop(Game *g,int k,bool land){
    DropOrder o={.site=land?k:ships[k].site[0],.second=land?-1:ships[k].site[1],
        .count=land?1:2,.land=land,.stride=1,.mark=!land};
    DropPlan q;
    drop_plan(g,o,&q);
    if(q.blocked)fprintf(stderr,"Drop %d, land %d: %s\n",k,land,q.blocked);
    CHECK(!q.blocked&&q.packs==2*o.count);
    for(int j=1;j<ITEM_COUNT;j++)if(q.cost[j])gain(g,j,q.cost[j]);
    CHECK(!send_drop(g,&q));
    for(int i=0;i<1200&&(g->plans||g->upgrades||g->s.p.transport_cooldown);i++)advance(g,1);
    CHECK(!g->plans&&!g->upgrades&&!g->s.p.transport_cooldown);
    advance(g,1);
    return true;
}

static bool link_worlds(Game *g){
    Progress *p=&g->s.p;
    p->won=true;p->tier=TIERS-1;
    memset(p->tech,1,sizeof p->tech);
    for(int i=0;i<4;i++)p->orbital[i]=16;
    p->crown_mask=255;
    for(int site=0;site<BELT_COUNT;site++)p->belt_ore[site]=crown[site].ore;
    for(int k=0;k<4;k++){
        p->port.commissioned[k]=2;
        for(int j=0;j<2;j++)p->belt_ore[ships[k].site[j]]+=3*(8192>>j);
    }
    CHECK(!relay_open(g,0));
    p->dawn=(Dawn){.primed=15,.paid=15,.restored=15};
    CHECK(build(g,64,B_DEPOT)&&build(g,80,B_SOLAR));
    p->reserve_packs=2;
    gain(g,P_BATTERY,200);
    gain(g,P_DRONE,32768+12);
    advance(g,2);
    for(int i=0;i<4;i++){
        CHECK(drop(g,i,true)&&helios_depot(g,i)>=0);
        CHECK(drop(g,i,false));
    }
    CHECK(inventory(g,P_DRONE)==32768&&inventory(g,P_BATTERY)==176);
    CHECK(helios_start(g)&&!p->helios.running);
    for(int i=0;i<4;i++){
        Stack bill[4];relay_bill(i,bill);
        CHECK(relay_open(g,i)&&!install_relay(g,i));
        SupplyBill order;
        CHECK(select_manifest(g,MAN_HELIOS,i)&&manifest_bill(g,MAN_HELIOS,i,&order));
        CHECK(order.count==2&&order.need[P_ANCHOR]==16&&order.need[P_MATRIX]==32);
        gain(g,P_ANCHOR,16);gain(g,P_MATRIX,32);
        MiningPlan plan;
        project_plan(g,i,2,4096,1,false,true,&plan);
        if(plan.blocked)fprintf(stderr,"Crew plan: %s\n",plan.blocked);
        CHECK(plan.helios&&!plan.blocked&&plan.count==2&&plan.assigned==8192);
        CHECK(plan.scheduled[0]==HELIOS_ORE&&plan.scheduled[1]==HELIOS_ORE);
        // A changed quote must not touch the ship, drone count or reserve.
        plan.runs[0].quota--;
        CHECK(send_mining_plan(g,&plan));
        plan.runs[0].quota++;
        CHECK(!send_mining_plan(g,&plan));
    }
    CHECK(!inventory(g,P_DRONE)&&inventory(g,P_BATTERY)==172);
    uint64_t started=p->elapsed;
    advance(g,50);
    CHECK(checkpoint(g));
    while(p->elapsed-started<9000){
        bool working=false;
        for(int j=0;j<MAX_MARKS;j++)working|=p->wings[j].drones!=0;
        if(!working&&p->delivered==8*HELIOS_ORE)break;
        advance(g,1);
        CHECK(inventory(g,P_BATTERY)>=2);
    }
    CHECK(p->delivered==8*HELIOS_ORE&&p->drone_ore==p->delivered&&inventory(g,P_DRONE)==32768);
    printf("Eight crews, 32768 drones, %" PRIu64 " certified cuts in %" PRIu64 " ticks, %d packs used including 12 outposts.\n",
        p->delivered,p->elapsed-started,200-inventory(g,P_BATTERY));
    for(int k=0;k<4;k++){
        Stack bill[4];relay_bill(k,bill);
        for(int j=0;j<2;j++)CHECK(ship_credit(g,k,j)==HELIOS_ORE&&inventory(g,bill[j].id)==HELIOS_ORE);
        p->belt_ore[ships[k].site[0]]--;
        CHECK(!install_relay(g,k)&&inventory(g,bill[0].id)==HELIOS_ORE);
        p->belt_ore[ships[k].site[0]]++;
        CHECK(install_relay(g,k)&&!install_relay(g,k));
        for(int j=0;j<2;j++){
            CHECK(!ship_credit(g,k,j)&&!inventory(g,bill[j].id));
            CHECK(ship_unproven(g,k,j)==4*(8192>>j));
        }
    }
    CHECK(!inventory(g,P_ANCHOR)&&!inventory(g,P_MATRIX));
    CHECK(port_valid(g)&&helios_valid(g)&&!helios_start(g));
    advance(g,300);CHECK(p->helios.work==30000);
    int k=helios_depot(g,2);
    CHECK(k>=0);
    Building *port=&g->s.buildings[k];
    int grid=port->network;
    int panels[7],used=0;
    for(int i=0;i<g->s.used;i++){
        Building *b=&g->s.buildings[i];
        if(b->network==grid&&b->kind==B_SOLAR){
            CHECK(used<7);panels[used++]=i;b->disabled=true;
        }
    }
    CHECK(used==7);
    g->power_dirty=true;
    advance(g,30);
    CHECK(p->helios.work==30000&&p->helios.running);
    g->s.buildings[panels[used-1]].disabled=false;g->power_dirty=true;
    advance(g,30);
    CHECK(p->helios.work>30000&&p->helios.work<31500);
    for(int i=0;i<used;i++)g->s.buildings[panels[i]].disabled=false;
    port->disabled=true;g->power_dirty=true;
    int work=p->helios.work;
    advance(g,5);
    CHECK(p->helios.work==work&&!p->helios.running&&helios_start(g));
    port->disabled=false;g->power_dirty=true;
    advance(g,1);
    CHECK(!helios_start(g)&&checkpoint(g));
    // A weak but live first depot must yield to a second, stronger grid.
    // Save the selected grid so loading never charges the wrong one.
    Point pad=land_site(g->w.seed,2,0);
    int alternate=g->s.used;
    for(int i=0;i<5;i++)CHECK(equip_at(g,pad.x+64+16*i,pad.y-240,i?B_SOLAR:B_DEPOT));
    for(int i=1;i<used;i++)g->s.buildings[panels[i]].disabled=true;
    g->power_dirty=true;
    advance(g,62);
    CHECK(p->helios.depot[2]==alternate+1&&g->s.buildings[alternate].fraction==100);
    CHECK(checkpoint(g));
    work=p->helios.work;
    advance(g,1);
    CHECK(p->helios.work==work+100&&p->helios.depot[2]==alternate+1);
    for(int i=1;i<used;i++)g->s.buildings[panels[i]].disabled=false;
    g->power_dirty=true;
    work=p->helios.work;
    advance(g,(HELIOS_WORK-work-1)/100);
    CHECK(!helios_on(g)&&p->helios.running);
    advance(g,1);
    CHECK(helios_on(g)&&!p->helios.running&&helios_valid(g));
    CHECK(wing_limit(g)==5120&&wing_pack(g)==7680&&dawn_solar(g)==1.875f&&forge_limit(g)==1);
    CHECK(dawn_next(g)&&helios_depot(g,2)==k&&helios_on(g));
    CHECK(checkpoint(g));
    puts("All four first-system grids synchronized. Power loss, brownout, removed depot, reload and system change verified.");
    return true;
}

static bool line(Game *g){
    Progress *p=&g->s.p;Helios *h=&p->helios;
    // The upper-rank throughput fixture starts after the paid ring trial.
    for(int k=0;k<4;k++){
        for(int j=0;j<2;j++)p->belt_ore[ships[k].site[j]]+=(255-3)*(8192>>j);
        p->port.commissioned[k]=8;
    }
    CHECK(port_valid(g)&&wing_limit(g)==8192&&wing_pack(g)==12288&&dawn_solar(g)==3.f&&forge_limit(g)==7);
    CHECK(build(g,96,B_WIREMILL));
    int idx=g->s.used-1;
    Building *b=&g->s.buildings[idx];
    CHECK(b->kind==B_WIREMILL);
    int ri=-1;
    for(int j=0;j<recipe_count;j++)if(recipes[j].machine==B_WIREMILL&&recipes[j].out.id==P_COIL)ri=j;
    CHECK(ri>=0&&recipe_ticks(g,b,ri)==1);
    b->recipe=ri;
    const Recipe *r=&recipes[ri];
    for(int j=0;j<COUNT(r->in);j++){
        Stack s=r->in[j];if(!s.id)continue;
        CHECK(stock_add(b,s.id,12*s.n)==12*s.n);
        gain(g,s.id,325*s.n);
    }
    int packs=inventory(g,P_BATTERY);
    advance(g,1);CHECK(b->made==(uint64_t)r->out.n);
    h->overdrive=1;
    advance(g,1);
    CHECK(b->made==9u*r->out.n&&h->batches==7&&h->credit==249);
    advance(g,20);
    CHECK(b->made==12u*r->out.n&&h->batches==9&&inventory(g,P_BATTERY)==packs-1);
    CHECK(queue_job(g,ri,325*r->out.n)&&!g->s.job_count);
    CHECK(stock_take(b,P_COIL,12*r->out.n)==12*r->out.n);
    CHECK(queue_job(g,ri,325*r->out.n)); // still pinned to the local recipe
    CHECK(!station_set(g,b,STATION_DISPATCH,false));
    CHECK(!queue_job(g,ri,325*r->out.n));
    p->reserve_packs=packs-1;
    advance(g,1);
    CHECK(inventory(g,P_COIL)==8*r->out.n&&h->batches==16);
    CHECK(checkpoint(g));
    advance(g,35);
    printf("After 36 ticks: %" PRIu64 " extra, %d credits, %d packs (reserve %d), %d queued, %d delivered, power %d, ticks %d\n",
        h->batches,h->credit,inventory(g,P_BATTERY),p->reserve_packs,g->s.job_count,inventory(g,P_COIL),b->fraction,g->s.jobs[0].ticks);
    CHECK(h->batches==256&&!h->credit&&inventory(g,P_BATTERY)==packs-1);
    int made=inventory(g,P_COIL);
    advance(g,1);CHECK(inventory(g,P_COIL)==made+r->out.n);
    p->reserve_packs=2;
    advance(g,10);
    CHECK(!g->s.job_count&&inventory(g,P_COIL)==325*r->out.n&&inventory(g,P_BATTERY)==packs-2);
    CHECK(h->batches+h->credit==512&&h->batches>256&&checkpoint(g));
    printf("Forge rank 8, %" PRIu64 " paid extra batches, %d remaining credits. Idle machines and protected packs charged zero.\n",h->batches,h->credit);
    return true;
}

int test_helios(void){
    Game *g=calloc(1,sizeof *g);
    if(!g)return 1;
    game_init(g,2177,PLANET,false);
    g->silent=true;g->focus_rx=g->focus_ry=48;
    bool ok=link_worlds(g)&&line(g);
    game_free(g);free(g);return !ok;
}
