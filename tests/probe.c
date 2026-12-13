#define _POSIX_C_SOURCE 200809L
#include "probe.h"
#include "relay.h"
#include <unistd.h>

#define CHECK(x) do{if(!(x)){fprintf(stderr,"Probe line %d: %s\n",__LINE__,#x);return false;}}while(0)

static Building *build(Game *g,int kind,Pos x){
    for(int i=0;i<COUNT(machines[kind].cost);i++){
        Stack s=machines[kind].cost[i];
        if(s.id)gain(g,s.id,s.n);
    }
    return place(g,kind,x,-64,0,false);
}

static bool rejected(Game *g,const ProbePlan *q){
    Progress before;
    memcpy(&before,&g->s.p,sizeof before);
    int used=g->s.used;
    uint64_t changed=g->w.changed;
    CHECK(send_probe(g,q));
    CHECK(g->w.changed==changed&&g->s.used==used&&!g->plans);
    CHECK(!memcmp(&before,&g->s.p,sizeof before));
    return true;
}

static bool failures(Game *g,const ProbePlan *q){
    Progress *p=&g->s.p;
    ProbePlan bad=*q;
    bad.packs--;
    CHECK(rejected(g,&bad));
    g->power_dirty=true;
    CHECK(rejected(g,q));
    g->power_dirty=false;
    g->s.buildings[0].disabled=true;
    CHECK(rejected(g,q));
    g->s.buildings[0].disabled=false;
    p->tech[T_DRONES]=false;
    CHECK(rejected(g,q));
    p->tech[T_DRONES]=true;
    p->tech[T_ORGANIC]=false;
    CHECK(rejected(g,q));
    p->tech[T_ORGANIC]=true;
    p->tier--;
    CHECK(rejected(g,q));
    p->tier++;
    p->transport_cooldown=1;
    CHECK(rejected(g,q));
    p->transport_cooldown=0;
    p->reserve_packs++;
    CHECK(rejected(g,q));
    p->reserve_packs--;
    for(Id id=1;id<ITEM_COUNT;id++)if(q->cost[id]){
        p->amount[id]--;
        CHECK(rejected(g,q));
        p->amount[id]++;
    }
    for(Id id=1;id<MAT_COUNT;id++)if(q->recovered[id]){
        int old=inventory(g,id);
        p->amount[id]=storage_capacity(g,id);
        CHECK(rejected(g,q));
        p->amount[id]=old;
        break;
    }
    int used=g->s.used,free_hint=g->free_hint;
    g->free_hint=g->s.used=MAX_BUILDINGS-1;
    CHECK(rejected(g,q));
    g->s.used=used;g->free_hint=free_hint;
    Mark *m=&g->s.marks[q->mark];
    m->x++;
    CHECK(rejected(g,q));
    m->x--;
    m->y=q->origin.y+8+PROBE_RANGE+1;
    probe_plan(g,q->mark,q->raw,&bad);
    CHECK(bad.blocked&&!bad.routed&&rejected(g,q));
    m->y=q->pin.y;
    g->w.terrain=FLAT;
    CHECK(rejected(g,q));
    g->w.terrain=PLANET;
    p->sandbox=true;
    CHECK(rejected(g,q));
    p->sandbox=false;
    // An ore cell or a ghost occupying either reviewed footprint stops the
    // shipment even if other pads are available beside it.
    Point b=q->generator;
    Cell old=read_cell(&g->w,b.x,b.y);
    put(&g->w,b.x,b.y,cell(M_TI_ORE));
    CHECK(rejected(g,q)&&matter(&g->w,b.x,b.y)==M_TI_ORE);
    put(&g->w,b.x,b.y,old);
    Building *ghost=queue_plan_site(g,B_DEPOT,b.x,b.y,0,0,true);
    CHECK(ghost&&send_probe(g,q)&&building_at(g,b.x,b.y)==ghost);
    CHECK(remove_building(g,ghost));
    tick_factory(g);
    return true;
}

static bool checkpoint(Game *g){
    char path[]="build/probe-XXXXXX";
    int fd=mkstemp(path);
    CHECK(fd>=0);
    close(fd);
    bool ok=save_game(g,path)&&load_game(g,path);
    unlink(path);
    CHECK(ok);
    g->focus_rx=g->focus_ry=48;
    return true;
}

static int titanium(Game *g,Point pin){
    int n=0;
    for(Pos y=pin.y-128;y<pin.y+128;y++)for(Pos x=pin.x-128;x<pin.x+128;x++)
        n+=matter(&g->w,x,y)==M_TI_ORE;
    return n;
}

static bool obstacles(Game *g,int mark){
    ProbePlan q;
    // A wall across the entire approach stops a launch even when both
    // machine footprints and the target ore are within drill grade.
    rect_cells(&g->w,-160,520,512,1,M_RIFTSTONE);
    probe_plan(g,mark,M_TI_ORE,&q);
    CHECK(q.blocked&&q.located&&!q.routed&&rejected(g,&q));
    // Make the only possible pair of footprints inside a relay room.
    Point r=relay_site(g->w.seed,1,0);
    g->s.marks[mark]=(Mark){r.x,r.y,true};
    Pos x=snap(r.x),y=snap(r.y);
    rect_cells(&g->w,x-128,y-128,288,272,M_RIFTSTONE);
    rect_cells(&g->w,x,y,32,16,M_STONE);
    probe_plan(g,mark,M_TI_ORE,&q);
    CHECK(q.blocked&&!q.located);
    put(&g->w,x-1,y,cell(M_TI_ORE));
    probe_plan(g,mark,M_TI_ORE,&q);
    CHECK(q.blocked&&!q.located&&rejected(g,&q));
    // The same artificial site away from any relay is valid. An absent
    // deposit or a single hard cell prevents the order.
    x=160;y=208;
    g->s.marks[mark]=(Mark){x,y,true};
    rect_cells(&g->w,x-128,y-128,288,272,M_RIFTSTONE);
    rect_cells(&g->w,x,y,32,16,M_STONE);
    rect_cells(&g->w,32,y-128,256,128,M_AIR);
    probe_plan(g,mark,M_TI_ORE,&q);
    CHECK(q.blocked&&!q.located);
    put(&g->w,x-1,y,cell(M_TI_ORE));
    probe_plan(g,mark,M_TI_ORE,&q);
    CHECK(q.routed&&q.packs==2&&q.cells==512);
    put(&g->w,x+31,y+15,cell(M_RIFTSTONE));
    CHECK(rejected(g,&q));
    return true;
}

static bool run(Game *g){
    game_init(g,2177,PLANET,false);
    g->silent=true;
    Progress *p=&g->s.p;
    p->tier=4;
    p->tech[T_ROBOTICS]=p->tech[T_DRONES]=p->tech[T_ORGANIC]=true;
    Point pin;
    CHECK(terrain_source(M_TI_ORE,&pin)&&pin.y>wing_reach(g));
    int mark=guide_mine(g,pin,M_TI_ORE,true);
    CHECK(mark>=0&&wing_reach(g)==768);
    Building *origin=build(g,B_DEPOT,48),*power=build(g,B_GENERATOR,64);
    CHECK(origin&&power);
    tick_factory(g);
    ProbePlan q;
    probe_plan(g,-1,M_TI_ORE,&q);
    CHECK(q.blocked&&!q.routed);
    probe_plan(g,mark,M_TI_ORE,&q);
    CHECK(q.blocked&&!q.routed);
    CHECK(stock_add(power,M_OIL,1)==1);
    tick_factory(g);
    CHECK(depot_powered(g,origin)&&wing_depot(g,mark)<0);
    uint64_t changed=g->w.changed;
    probe_plan(g,mark,M_TI_ORE,&q);
    if(!q.routed)fprintf(stderr,"Probe quote failed: %s\n",q.blocked);
    CHECK(q.routed&&q.blocked&&q.missing&&q.packs==4&&q.cells>0);
    CHECK(q.cost[P_DRONE]==2&&q.oil==32&&q.cost[M_OIL]==q.oil);
    p->reserve_packs=2;
    gain(g,P_BATTERY,p->reserve_packs);
    for(Id id=1;id<ITEM_COUNT;id++)gain(g,id,q.cost[id]);
    probe_plan(g,mark,M_TI_ORE,&q);
    CHECK(!q.blocked&&g->w.changed==changed&&failures(g,&q));
    int ore=titanium(g,pin);
    Robot bot=g->s.bot;
    Progress before=*p;
    CHECK(!send_probe(g,&q));
    CHECK(!memcmp(&g->s.bot,&bot,sizeof bot)&&!p->wings[mark].drones);
    CHECK(p->transport_cooldown==q.cooldown&&inventory(g,P_BATTERY)==p->reserve_packs);
    for(Id id=1;id<ITEM_COUNT;id++)
        CHECK(inventory(g,id)==before.amount[id]-q.cost[id]+(id<MAT_COUNT?q.recovered[id]:0));
    CHECK(titanium(g,pin)==ore&&rejected(g,&q)&&checkpoint(g));
    Building *dock=building_at(g,q.depot.x,q.depot.y);
    Building *gen=building_at(g,q.generator.x,q.generator.y);
    CHECK(dock&&dock->kind==B_DEPOT&&gen&&gen->kind==B_GENERATOR);
    CHECK(!dock->ghost&&!gen->ghost&&stock_count(gen,M_OIL)==q.oil);
    tick_factory(g);
    CHECK(depot_powered(g,dock)&&dock->network==gen->network&&gen->fuel>0);
    CHECK(wing_depot(g,mark)==dock-g->s.buildings);
    gain(g,P_DRONE,2);
    gain(g,P_BATTERY,1);
    CHECK(!wing_order(g,mark,M_TI_ORE,2,4,true));
    for(int t=0;t<300&&inventory(g,M_TI_ORE)<4;t++)tick_game(g,0,0,false);
    CHECK(inventory(g,M_TI_ORE)==4&&p->drone_ore==4&&inventory(g,P_BATTERY)==p->reserve_packs);
    CHECK(titanium(g,pin)==ore-4);
    CHECK(p->transport_cooldown<q.cooldown&&stock_count(gen,M_OIL)==q.oil-1);
    // Replaying the same invoice after recharge must also fail.
    p->transport_cooldown=0;
    for(Id id=1;id<ITEM_COUNT;id++)gain(g,id,q.cost[id]);
    CHECK(rejected(g,&q));
    // Use the original launch depot alone for the terrain tests.
    dock->disabled=true;
    CHECK(obstacles(g,mark));
    // A live grid with an unrelated consumer must not authorize a launch
    // through a depot whose input switch is off.
    p->tech[T_ELECTRIC]=p->tech[T_NETWORK]=true;
    origin=building_at(g,48,-64);
    Building *gate=build(g,B_SWITCH,32);
    CHECK(origin&&gate&&build(g,B_COMPUTER,80));
    tick_factory(g);
    CHECK(origin->status==PAUSED&&g->networks[origin->network].energized);
    CHECK(!depot_powered(g,origin));
    probe_plan(g,mark,M_TI_ORE,&q);
    CHECK(q.blocked&&!q.routed);
    gate->disabled=g->power_dirty=true;
    tick_factory(g);
    CHECK(depot_powered(g,origin));
    return true;
}

int test_probe(void){
    Game *g=calloc(1,sizeof *g);
    if(!g)return 1;
    bool ok=run(g);
    game_free(g);
    free(g);
    return !ok;
}
