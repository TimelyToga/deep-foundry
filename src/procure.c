#include "procure.h"
#include "studies.h"
#include "crown.h"
#include "convoy.h"
#include "outpost.h"
#include "dawn.h"
#include "helios.h"
#include "sourcing.h"
#include "drones.h"

enum { FIRST_SITES=8 };

static void add(SupplyBill *bill,Id id,int n,bool priority){
    if(!n)return;
    if(!bill->need[id])bill->ids[bill->count++]=id;
    bill->need[id]+=n;
    if(priority)bill->priority[id]+=n;
}

static void incoming(SupplyBill *bill,Stack s,int batches,int keep){
    int64_t n=bill->pending[s.id]+(int64_t)batches*s.n-keep;
    bill->pending[s.id]=n>INT_MAX?INT_MAX:(int)n;
}

static void queued(Game *g,SupplyBill *bill,int jobs){
    // Include excess from intermediate batches and byproducts. A chain
    // keeps its own ingredients, even if their icons also appear in the bill.
    for(int i=0;i<jobs;i++){
        const Job *j=&g->s.jobs[i];
        for(int k=j->step;k<j->count;k++){
            const Recipe *r=&recipes[j->steps[k].recipe];
            incoming(bill,r->out,j->steps[k].batches,j->steps[k].keep_out);
            incoming(bill,r->by,j->steps[k].batches,j->steps[k].keep_by);
        }
    }
}

static void record_station(SupplyBill *bill,const Building *b){
    if(!b->kind||b->ghost||b->disabled||!b->fraction)return;
    bill->online[b->kind]=true;
    if(accepts_orders(b))bill->linked[b->kind]=true;
}

void supply_bill(Game *g,SupplyBill *bill){
    memset(bill,0,sizeof *bill);
    if(g->s.p.sandbox||(!g->plans&&!g->upgrades))return;
    int sites=0,credit=g->s.p.excavation_credit,age=rank_of(g);
    for(int i=0;i<g->s.used;i++){
        Building *b=&g->s.buildings[i];
        if(!b->kind)continue;
        if(b->ghost){
            bool first=sites++<FIRST_SITES;
            const Machine *m=&machines[b->kind];
            for(int j=0;j<COUNT(m->cost);j++)
                add(bill,m->cost[j].id,m->cost[j].n,first);
            if(excavating(b)){
                if(!credit){
                    credit=excavation_batch(g);
                    add(bill,P_BATTERY,1,first);
                    bill->fuel++;
                }
                credit--;
            }
        }else record_station(bill,b);
        if(g->upgrades){
            int level=target_level(g,b);
            for(int k=b->level;k<level;k++){
                int price=2*(k+1);
                bill->plates+=price;
                if(age<1+2*k)bill->locked_plates+=price;
            }
        }
    }
    add(bill,P_PLATE,bill->plates,false);
    queued(g,bill,g->s.job_count);
}

// Consider real storage, including refund space and surplus from other
// orders, before setting aside construction parts for the planner.
static int room(Game *g,const SupplyBill *bill,Stack s){
    return max_i(0,free_space(g,s.id)-bill->pending[s.id])/s.n;
}

// A chain can also fill a bin before its final step. Held parts already
// occupy storage for refunds. Replay each step's net change to that usage.
static Id overflow(Game *g,const SupplyBill *bill,const Job *job){
    int64_t change[ITEM_COUNT]={0};
    for(int i=0;i<job->count;i++){
        const Recipe *r=&recipes[job->steps[i].recipe];
        int64_t n=job->steps[i].batches;
        for(int k=0;k<COUNT(r->in);k++)change[r->in[k].id]-=r->in[k].n*n;
        change[r->out.id]+=r->out.n*n;
        change[r->by.id]+=r->by.n*n;
        Id out=r->out.id,by=r->by.id;
        if(change[out]+bill->pending[out]>free_space(g,out))return out;
        if(by&&change[by]+bill->pending[by]>free_space(g,by))return by;
    }
    return 0;
}

Id job_overflow(Game *g,const Job *preview){
    SupplyBill bill={0};
    queued(g,&bill,g->s.job_count);
    return overflow(g,&bill,preview);
}

static int request(Game *g,const SupplyBill *bill,int ri,int missing){
    const Recipe *r=&recipes[ri];
    Id id=r->out.id;
    int batches=room(g,bill,r->out);
    if(r->by.n)batches=min_i(batches,room(g,bill,r->by));
    if(!batches)return D_FULL;

    Progress *p=&g->s.p;
    int keep[ITEM_COUNT];
    memcpy(keep,bill->priority,sizeof keep);
    // Never recycle a finished product back into its own ingredients
    // (for example, crushing existing glass to make glass dust).
    keep[id]=inventory(g,id);
    // One available pack can pay for a dispatch refill, even when we
    // are preparing more packs. A failed job restores that charge. The
    // personal reserve and explicit Dispatch stock goals still take priority.
    if(!p->shipments_left&&automation_stock(g,P_BATTERY))
        keep[P_BATTERY]=min_i(keep[P_BATTERY],inventory(g,P_BATTERY)-1);
    for(int i=0;i<p->order_count;i++){
        Order o=p->orders[i];
        Id item=recipes[o.recipe].out.id;
        if(!o.paused)keep[item]=max_i(keep[item],o.target);
    }
    // Dispatch is synchronous. Hide the protected amounts only for
    // the duration of planning, and restore them on every result.
    for(int i=1;i<ITEM_COUNT;i++){
        keep[i]=min_i(keep[i],p->amount[i]);
        p->amount[i]-=keep[i];
    }
    // Dispatch subtracts the remaining final products itself. Our deficit
    // already discounts those and the excess from intermediate steps.
    int target=inventory(g,id)+order_pending(g,id)+min_i(missing,batches*r->out.n);
    int jobs=g->s.job_count,credit=p->shipments_left;
    int status=dispatch_protected(g,(Order){ri,target,0},keep[P_BATTERY],keep[M_STEAM],bill->study);
    for(int i=1;i<ITEM_COUNT;i++)p->amount[i]+=keep[i];
    return check_shipment(g,jobs,credit,bill)?D_FULL:status;
}

Id check_shipment(Game *g,int jobs,int credit,const SupplyBill *bill){
    if(g->s.job_count<=jobs)return 0;
    Progress *p=&g->s.p;
    SupplyBill pending;
    if(!bill){
        memset(&pending,0,sizeof pending);
        queued(g,&pending,jobs);
        bill=&pending;
    }
    Id id=overflow(g,bill,&g->s.jobs[jobs]);
    if(id){
        // No ticks have run. Undo this unstarted order and its fee as a
        // single transaction, without changing any station's idle state.
        Job *j=&g->s.jobs[jobs];
        for(int i=1;i<ITEM_COUNT;i++)p->amount[i]+=j->held[i];
        memset(j,0,sizeof *j);
        g->s.job_count=jobs;
        p->shipments_left=credit;
        if(!credit&&!p->sandbox){
            Id fuel=unlocked(g,T_NETWORK)?P_BATTERY:M_STEAM;
            p->amount[fuel]++;
            if(fuel==P_BATTERY&&g->shipping_packs)g->shipping_packs--;
        }
        p->shipments--;
    }
    return id;
}

static bool try_product_for(Game *g,const SupplyBill *bill,Id id,int missing,int *choice,int *result){
    int best=-1;
    // Prefer a direct batch before paying to synthesize ingredients for
    // an alternate route. Use the catalog order to break ties.
    for(int pass=0;pass<2;pass++)for(int i=0;i<recipe_count;i++){
        const Recipe *r=&recipes[i];
        if(r->out.id!=id||!r->machine||!unlocked(g,r->tech)||
           !unlocked(g,machines[r->machine].tech))continue;
        bool direct=bill->linked[r->machine]&&afford(g,r->in,COUNT(r->in),1);
        if(direct!=(pass==0))continue;
        int status=request(g,bill,i,missing);
        if(status==D_FULL&&missing>r->out.n)status=request(g,bill,i,1);
        if(best<0||bill->linked[r->machine]||(!bill->linked[recipes[best].machine]&&bill->online[r->machine])||status==D_ASSEMBLER){
            best=i;*choice=i;*result=status;
        }
        if(status==D_RUNNING||status==D_ASSEMBLER||status==D_FUEL)return true;
    }
    return best>=0;
}

static bool try_product(Game *g,const SupplyBill *bill,Id id,int missing){
    int *choice=bill->manifest?&g->manifest_recipe:&g->supply_recipe;
    int *result=bill->manifest?&g->manifest_status:&g->supply_status;
    return try_product_for(g,bill,id,missing,choice,result);
}

static const char *order_material(Game *g,const SupplyBill *bill,MineRule rule);

int studies_order(Game *g,int tech){
    // Build a private bill. Leave the player's delivery and stock orders alone.
    SupplyBill bill;
    g->study_recipe=-1;
    if(!manifest_bill(g,MAN_STUDY,tech,&bill))return D_IDLE;
    bill.study=true;
    bill.manifest=false; // preserve the pilot's reserve, even for a pack in the study bill
    int status=D_HOLD,jobs=g->s.job_count;
    bool short_any=false;
    for(int i=0;i<bill.count;i++){
        Id id=bill.ids[i];
        int n=shortfall(g,&bill,id);
        if(!n){
            if(automation_stock(g,id)<bill.need[id]&&status==D_HOLD)status=D_RUNNING;
            continue;
        }
        short_any=true;
        if(!try_product_for(g,&bill,id,n,&g->study_recipe,&status))continue;
        if(status==D_RUNNING||status==D_FUEL||status==D_ASSEMBLER)break;
    }
    // A successful job changes stock and pending products. Wait for a fresh
    // snapshot before sourcing the rest. Retry one mine per second.
    if(g->s.p.study_mine){
        if(!short_any||jobs!=g->s.job_count||status==D_FUEL||status==D_ASSEMBLER||status==D_FULL){
            g->study_hold=NULL;
            g->study_fix=g->study_item=g->study_station=0;
        }else if(g->study_status==D_IDLE||g->s.p.elapsed%30==0){
            g->study_fix=g->study_item=g->study_station=0;
            g->study_hold=order_material(g,&bill,(MineRule){32,0});
        }
    }
    return status;
}

static int priority_shortfall(Game *g,const SupplyBill *bill,Id id){
    if(!bill->priority[id])return 0;
    int later=bill->need[id]-bill->priority[id];
    return max_i(0,shortfall(g,bill,id)-later);
}

void tick_supply(Game *g){
    Progress *p=&g->s.p;
    if(!p->auto_supply||!supply_unlocked(g)||p->elapsed%6)return;
    SupplyBill bill;
    supply_bill(g,&bill);
    g->supply_recipe=-1;g->supply_status=D_IDLE;
    if(!bill.count){p->supply_cursor=0;return;}
    // Visit unmet parts for the first few sites before stockpiling the
    // rest. Rotate past failed routes so a blocked site cannot starve others.
    Id ids[ITEM_COUNT];int n=0;
    for(int pass=0;pass<2;pass++)for(int i=0;i<bill.count;i++){
        Id id=bill.ids[i];
        bool first=priority_shortfall(g,&bill,id)>0;
        if(first==(pass==0))ids[n++]=id;
    }
    for(int i=0;i<n;i++){
        int k=(p->supply_cursor+i)%n;
        Id id=ids[k];
        int missing=shortfall(g,&bill,id)-(id==P_PLATE?bill.locked_plates:0);
        if(missing<=0)continue;
        int first=priority_shortfall(g,&bill,id);
        if(first>0)missing=first;
        if(!try_product(g,&bill,id,missing)){g->supply_status=D_HOLD;continue;}
        p->supply_cursor=g->supply_status==D_RUNNING?0:(k+1)%n;
        return;
    }
}

// A construction list is an inventory target. Placing, upgrading and
// loading machines still spend their full costs at the construction site.
Stack kit_fuel(int kind){
    switch(kind){
    case B_TURBINE:return (Stack){M_STEAM,64};
    case B_GEO:return (Stack){M_WATER,16};
    case B_GENERATOR:return (Stack){M_OIL,32};
    case B_REACTOR:return (Stack){M_TA_DUST,4};
    case B_FUSION:return (Stack){M_DEUTERIUM,2};
    default:return (Stack){0};
    }
}
int kit_target(SiteKit kit){
    if(kit.kind<=0||kit.kind>=B_COUNT||kit.count<1||kit.count>MAX_BUILDINGS||
       (unsigned)kit.level>3||(kit.fuel&&!kit_fuel(kit.kind).id))return 0;
    return kit.kind+B_COUNT*(kit.level+4*kit.fuel+8*(kit.count-1));
}
SiteKit site_kit(int id){
    if(id<=0||id>=8*B_COUNT*MAX_BUILDINGS)return (SiteKit){0};
    int options=id/B_COUNT;
    return (SiteKit){id%B_COUNT,1+options/8,options%4,!!(options&4)};
}

// The price always comes from the same source as the final payment.
// A preview is saved, but only an explicit one-time order can spend stock.
static bool valid_target(int kind,int id,int level){
    if(kind!=MAN_MODULE&&kind!=MAN_SHIP&&kind!=MAN_DAWN&&kind!=MAN_HABITAT&&level)return false;
    switch(kind){
    case MAN_NONE:return !id;
    case MAN_SITE:return id>0&&kit_target(site_kit(id))==id;
    case MAN_HELIOS:return (unsigned)id<SHIP_TYPES;
    case MAN_STUDY:return id>T_FREE&&id<TECH_COUNT;
    case MAN_HUB:return id>=0&&id<TIERS;
    case MAN_MODULE:return id>=0&&id<4&&level>=0&&level<16;
    case MAN_CROWN:return id>=0&&id<BELT_COUNT;
    case MAN_SHIP:return id>=0&&id<SHIP_TYPES&&level>=0&&level<=1000000;
    case MAN_DAWN:case MAN_HABITAT:return (unsigned)id<LAND_COUNT&&(unsigned)level<DAWN_LIMIT;
    default:return false;
    }
}

bool manifest_valid(Game *g){
    Progress *p=&g->s.p;
    // A paused game can save between paying the cargo and the next tick.
    if(!valid_target(p->manifest_kind,p->manifest_id,p->manifest_level))return false;
    if(p->manifest_mine&&((p->manifest_mine!=1&&p->manifest_mine!=2)||!p->manifest_auto||!p->tech[T_QUANTUM]||g->w.terrain!=PLANET))return false;
    if(!p->manifest_kind)return !p->manifest_auto;
    return !p->sandbox&&(!p->manifest_auto||(p->manifest_auto==1&&supply_unlocked(g)));
}

static bool outstanding(Game *g,int kind,int id){
    Progress *p=&g->s.p;
    if(p->sandbox||!valid_target(kind,id,0))return false;
    switch(kind){
    case MAN_SITE:{
        SiteKit k=site_kit(id);
        return unlocked(g,machines[k.kind].tech)&&rank_of(g)>=2*k.level-1;
    }
    case MAN_STUDY:return !p->tech[id]&&p->research!=id;
    case MAN_HUB:return !p->won&&p->tier<=id;
    case MAN_MODULE:return p->won&&p->launch!=id+1&&p->orbital[id]<16;
    case MAN_CROWN:return belt_unlocked(g)&&!installed(g,id)&&p->crown_project!=id+1;
    case MAN_HELIOS:return relay_open(g,id)&&!(p->helios.paid&(1<<id));
    case MAN_DAWN:return dawn_open(g,id)&&!(p->dawn.paid&(1<<id));
    case MAN_HABITAT:return dawn_open(g,id)&&!(p->dawn.primed&(1<<id));
    case MAN_SHIP:{
        if(!port_open(g))return false;
        Stack bill[4];ship_bill(g,id,bill);
        return p->port.cargo[id][2]<bill[2].n||p->port.cargo[id][3]<bill[3].n;
    }
    default:return false;
    }
}

bool select_manifest(Game *g,int kind,int id){
    Progress *p=&g->s.p;
    if(kind!=MAN_NONE&&!outstanding(g,kind,id))return false;
    int level=kind==MAN_MODULE?p->orbital[id]:kind==MAN_SHIP?p->port.commissioned[id]:
        (kind==MAN_DAWN||kind==MAN_HABITAT)?p->dawn.system:0;
    if(kind==p->manifest_kind&&id==p->manifest_id&&level==p->manifest_level)return true;
    p->manifest_kind=kind;
    p->manifest_id=kind?id:0;
    p->manifest_level=level;
    p->manifest_moves=0;
    p->manifest_auto=p->manifest_mine=0;g->mining_hold=NULL;
    g->manifest_recipe=-1;
    g->manifest_status=D_IDLE;
    return true;
}

void supply_snapshot(Game *g,SupplyBill *bill){
    for(int i=0;i<g->s.used;i++){
        Building *b=&g->s.buildings[i];
        record_station(bill,b);
    }
    queued(g,bill,g->s.job_count);
}

void keep_hub_crew(Game *g,bool keep){
    Progress *p=&g->s.p;
    p->keep_hub_crew=keep&&!p->sandbox&&p->tier<=MINING_HUB;
}
bool manifest_bill(Game *g,int kind,int id,SupplyBill *bill){
    memset(bill,0,sizeof *bill);
    if(!outstanding(g,kind,id))return false;
    Stack cargo[4]={0};
    switch(kind){
    case MAN_SITE:{
        SiteKit k=site_kit(id);
        const Machine *m=&machines[k.kind];
        for(int j=0;j<COUNT(m->cost);j++)add(bill,m->cost[j].id,m->cost[j].n*k.count,true);
        add(bill,P_PLATE,k.level*(k.level+1)*k.count,true);
        if(k.fuel){
            Stack s=kit_fuel(k.kind);
            add(bill,s.id,k.count*s.n,true);
        }
        break;
    }
    case MAN_STUDY:memcpy(cargo,techs[id].cost,sizeof techs[id].cost);break;
    case MAN_HUB:
        memcpy(cargo,stages[id].cost,sizeof stages[id].cost);
        // This is a production target, never part of the Hub payment.
        if(id==MINING_HUB&&g->s.p.keep_hub_crew)
            for(int i=0;i<COUNT(cargo);i++)if(cargo[i].id==P_DRONE)cargo[i].n+=EXTRA_CREW;
        break;
    case MAN_MODULE:if(!launch_cost(g,id,cargo))return false;break;
    case MAN_CROWN:crown_bill(id,cargo);break;
    case MAN_DAWN:dawn_bill(g,id,cargo);cargo[0].n=0;break; // Certify the local ore separately.
    case MAN_HELIOS:relay_bill(id,cargo);cargo[0].n=cargo[1].n=0;break;
    case MAN_HABITAT:memcpy(cargo,nurseries[id].feed,sizeof nurseries[id].feed);break;
    case MAN_SHIP:
        ship_bill(g,id,cargo);
        // The mining crews handle the ore. Request only the two components
        // still outstanding. The dock can load them while this order runs.
        for(int i=0;i<4;i++)cargo[i].n=i<2?0:cargo[i].n-g->s.p.port.cargo[id][i];
        break;
    }
    // Protect every cargo stack, including raw ore, from sibling recipes.
    bill->manifest=true;
    for(int i=0;i<COUNT(cargo);i++)add(bill,cargo[i].id,cargo[i].n,true);
    supply_snapshot(g,bill);
    // Finite crews come home after unloading. Do not manufacture replacements
    // for drones temporarily out gathering the other parts of this order.
    for(int i=0;i<MAX_MARKS;i++){
        const Wing *w=&g->s.p.wings[i];
        if(g->s.p.wing_lot[i]&&!w->hold&&g->wing_status[i]!=W_EMPTY)
            bill->pending[P_DRONE]+=w->drones;
    }
    return true;
}

// A crew draws charge when it finds its first cell. If a factory is
// waiting on its first shipment, avoid sending multiple new crews against
// the same remaining pack. Keep the shipping fee above the personal reserve.
static int fresh_charges(Game *g){
    Progress *p=&g->s.p;
    int n=automation_stock(g,P_BATTERY),guarded=0;
    for(int i=0;i<MAX_MARKS;i++)
        if(p->wings[i].drones&&!p->wings[i].charge&&!p->wings[i].hold&&
           p->wing_lot[i]>0&&!p->wings[i].cargo&&g->wing_status[i]!=W_EMPTY&&
           g->wing_status[i]!=W_RANGE&&g->wing_status[i]!=W_PORT){
            if(p->refinery_guard&(1<<i))guarded++;
            else n--;
        }
    // Held ore crews can compete for the surplus only. The last two
    // packs remain available to restart the refinery and pay freight.
    return n-min_i(guarded,max_i(0,automation_stock(g,P_BATTERY)-REFINERY_PACKS))-!p->shipments_left;
}

static const char *study_crew(Game *g,int i){
    g->study_fix=STUDY_CREW;
    switch(g->wing_status[i]){
    case W_EMPTY:return "Mine exhausted";
    case W_PAUSED:return "Resume crew";
    case W_STOCK:return "Check crew target";
    case W_FUEL:g->study_fix=STUDY_PACK;return "Need a spare pack";
    case W_FULL:return "Clear depot or storage";
    case W_PORT:case W_RANGE:return "Check depot range";
    case W_POWER:return "Power the crew depot";
    default:g->study_fix=STUDY_MINE;return "Mining";
    }
}

// An optional crew coordinator for a single paid order. It can claim an
// idle Guide waypoint or create a new pin. Other crews and named pins stay
// untouched. A failed assignment restores the old pin, including its name.
static const char *order_material(Game *g,const SupplyBill *bill,MineRule rule){
    bool stock=bill->order_recipe!=0||bill->yard,study=bill->study;
    Progress *p=&g->s.p;
    if(!bill->online[B_ASSEMBLER]||(!study&&!bill->online[B_DEPOT])){
        if(study){g->study_fix=STUDY_STATION;g->study_station=B_ASSEMBLER;}
        return !bill->online[B_ASSEMBLER]?"Power a steam assembler":"Power a construction depot";
    }
    int crew=inventory(g,P_DRONE);
    if(study){
        int keep=bill->need[P_DRONE];
        for(int i=0;i<p->order_count;i++){
            Order o=p->orders[i];
            if(!o.paused&&recipes[o.recipe].out.id==P_DRONE)keep=max_i(keep,o.target);
        }
        crew=max_i(0,crew-keep);
    }else if(crew<=0)return "Need spare drones";
    Sourcing src;sourcing(g,bill,&src);
    const char *why=NULL;
    // Split a small seed fleet across inputs. A single enormous initial
    // water order must not monopolize every drone until the lake runs dry.
    int waiting=0;
    for(int j=0;j<src.count;j++){
        SourceRow s=src.rows[j];
        if(s.kind==SRC_MINE&&s.drone&&s.missing)waiting++;
    }
    if((stock||study)&&waiting>1)crew=(crew+min_i(4,waiting)-1)/min_i(4,waiting);
    crew=min_i(crew,min_i(wing_limit(g),rule.crew));
    for(int j=0;j<src.count;j++){
        SourceRow s=src.rows[study?(p->elapsed/30+j)%src.count:j];
        if(study&&(!s.missing||s.kind!=SRC_MINE||!s.drone)){
            if(why)continue;
            g->study_item=s.id;
            if(s.kind==SRC_STATION){
                g->study_fix=STUDY_STATION;g->study_station=s.machine;
                why="Build or power";
            }else if(!s.missing){
                g->study_fix=STUDY_MINE;
                why="Unloading";
                for(int i=0;i<MAX_MARKS;i++)
                    if(p->wings[i].drones&&mined(p->wings[i].raw)==s.id){why=study_crew(g,i);break;}
            }else{
                g->study_fix=STUDY_ITEM;
                why=s.kind==SRC_HAND?"Craft by hand":s.kind==SRC_TECH?"Unlock source":"Supply";
            }
            continue;
        }
        if(s.kind!=SRC_MINE||!s.drone||!s.missing)continue;
        if(study){
            g->study_item=s.id;
            g->study_fix=STUDY_CREW;
            if(!bill->online[B_DEPOT]){
                g->study_fix=STUDY_STATION;g->study_station=B_DEPOT;
                return "Build or power";
            }
        }
        int working=-1;
        for(int k=0;k<MAX_MARKS;k++)
            if(p->wings[k].drones&&mined(p->wings[k].raw)==s.id)working=k;
        if(working>=0){why=study?study_crew(g,working):"Check assigned crews in Dispatch";continue;}
        if(!crew){
            if(returning_drones(g)){why="Waiting for crews";continue;}
            g->study_fix=STUDY_DRONE;
            why="Need spare drones";
            continue;
        }
        bool belt=!stock&&!study&&p->manifest_kind==MAN_CROWN&&s.id==asteroids[p->manifest_id].ore;
        int target=study?min_i(32,s.missing):stock?min_i(max_i(32,crew*24),s.missing):
            p->manifest_mine==2&&!belt?max_i(128,s.missing):s.missing;
        int n=min_i(target,free_space(g,s.id));
        if(n<1){if(study)g->study_fix=STUDY_ITEM;why="Make room in storage";continue;}
        Point site=belt?belt_site(g->w.seed,p->manifest_id,p->belt_sector):s.site;
        int i=belt?belt_mark(g,p->manifest_id,false):guide_pin(g,site,s.id,false,study||bill->yard);
        if(belt&&i<0)for(int k=0;k<MAX_MARKS;k++)if(!g->s.marks[k].active){i=k;break;}
        if(i<0){why="No free waypoint";continue;}
        if(study&&!p->wings[i].charge){
            // A raw-only payment needs no shipment. Otherwise leave one
            // pack for Dispatch, in addition to the personal reserve.
            bool freight=g->study_recipe>=0&&!p->shipments_left;
            if(fresh_charges(g)+(!freight&&!p->shipments_left)<1){
                g->study_fix=STUDY_PACK;
                why=freight&&automation_stock(g,P_BATTERY)?"Last pack for freight":"Need a spare pack";
                continue;
            }
        }
        if(p->wings[i].drones||(!p->wings[i].charge&&!automation_stock(g,P_BATTERY))){
            why=p->wings[i].drones?"Crew already assigned":"Need a pack above the reserve";continue;
        }
        if(stock&&!p->wings[i].charge&&fresh_charges(g)<1+(bill->yard&&refinery_order(g)>=0?REFINERY_PACKS:0)){
            why=!p->shipments_left?"One pack held for shipping":"Waiting for a charged crew";
            continue;
        }
        Mark old=g->s.marks[i];
        int flags=p->guide_marks;
        Pos radius=p->mark_radius[i];
        char name[sizeof p->mark_name[0]];memcpy(name,p->mark_name[i],sizeof name);
        int pin=belt?belt_mark(g,p->manifest_id,true):guide_pin(g,site,s.id,true,study||bill->yard);
        if(pin!=i)continue;
        // Only automatic Guide pins can travel for a milestone order.
        // Smaller squares spend less time proving a region is empty.
        bool mobile=!belt&&rule.moves&&(p->guide_marks&(1<<i))&&ground_region(g,i);
        if(mobile&&p->mark_radius[i]>256&&!p->ground_radius[s.id])p->mark_radius[i]=256;
        int dock=wing_depot(g,i);
        if(dock<0||!depot_powered(g,&g->s.buildings[dock])){
            if(study){g->study_fix=dock<0?STUDY_RANGE:STUDY_STATION;g->study_station=B_DEPOT;}
            why=study&&dock<0?"Depot out of range":"Power a depot in range of the mine";
        }
        else{
            int size=min_i(crew,n);
            why=wing_order(g,i,s.id,size,n,true);
            if(!why){
                if(mobile)wing_roam(g,i,rule.moves);
                if(bill->yard){
                    p->yard.input_marks|=1<<i;
                    p->yard.inputs++;
                    if(refinery_order(g)>=0)p->refinery_guard|=1<<i;
                }
                notice(g,0x91e6d7,"Crew %02d   /   %d %s for this order",i+1,n,name_of(s.id));
                if(study)return study_crew(g,i);
                return NULL;
            }
        }
        g->s.marks[i]=old;p->guide_marks=flags;p->mark_radius[i]=radius;
        memcpy(p->mark_name[i],name,sizeof name);
    }
    return why;
}
void tick_manifest(Game *g){
    Progress *p=&g->s.p;
    int kind=p->manifest_kind,id=p->manifest_id;
    if(!kind)return;
    if(!outstanding(g,kind,id)||(kind==MAN_MODULE&&p->orbital[id]!=p->manifest_level)||
       (kind==MAN_SHIP&&p->port.commissioned[id]!=p->manifest_level)||
       ((kind==MAN_DAWN||kind==MAN_HABITAT)&&p->dawn.system!=p->manifest_level)){
        select_manifest(g,MAN_NONE,0);
        return;
    }
    if(!p->manifest_auto||!supply_unlocked(g)||p->elapsed%6)return;
    SupplyBill bill;
    if(!manifest_bill(g,kind,id,&bill))return;
    if(p->manifest_mine&&p->elapsed%30==0)g->mining_hold=order_material(g,&bill,(MineRule){32,p->manifest_moves});
    g->manifest_recipe=-1;
    g->manifest_status=D_IDLE;
    bool ready=true;
    for(int i=0;i<bill.count;i++){
        Id item=bill.ids[i];
        if(inventory(g,item)>=bill.need[item])continue;
        ready=false;
        int n=shortfall(g,&bill,item);
        if(!n)continue;
        if(!try_product(g,&bill,item,n)){
            if(g->manifest_recipe<0)g->manifest_status=D_HOLD;
            continue;
        }
        // A missing input or station must not block independent cargo.
        int status=g->manifest_status;
        if(status==D_RUNNING||status==D_FUEL||status==D_ASSEMBLER)return;
    }
    if(ready){
        p->manifest_moves=0;
        p->manifest_auto=p->manifest_mine=0;g->mining_hold=NULL;
        g->manifest_status=D_STOCKED;
        notice(g,0x95ecaa,"Materials ready. Open Supplies to review the list.");
    }
}

int returning_drones(const Game *g){
    const Progress *p=&g->s.p;
    int n=0;
    for(int i=0;i<MAX_MARKS;i++)if(p->wing_lot[i])n+=p->wings[i].drones;
    return n;
}

const char *mine_order(Game *g,int index,int crew,int moves){
    Progress *p=&g->s.p;
    if(index<0||index>=p->order_count)return "Set a stock target first.";
    if(crew){
        if(!supply_unlocked(g)||!unlocked(g,T_QUANTUM)||g->w.terrain!=PLANET)
            return "Research Quantum memory and Remote construction on the planet.";
        if(p->orders[index].paused)return "Resume the stock order first.";
        if(crew<0||crew>wing_limit(g))return "Choose a valid crew size.";
        if(moves< -MAX_GROUND_MOVES||moves>MAX_GROUND_MOVES)return "Choose up to 64 moves per crew.";
    }
    p->mine_rules[index].crew=crew;
    p->mine_rules[index].moves=crew?moves:0;
    g->stock_hold[index]=NULL;
    return NULL;
}

void tick_mine_orders(Game *g){
    Progress *p=&g->s.p;
    if(!supply_unlocked(g)||!unlocked(g,T_QUANTUM)||g->w.terrain!=PLANET)return;
    // Only one recipe tree is visited per turn, even at the full 24
    // active targets. Each assignment is a paid, finite mining order.
    for(int j=0;j<p->order_count;j++){
        int i=(p->mine_next+j)%p->order_count;
        MineRule rule=p->mine_rules[i];
        Order order=p->orders[i];
        if(!rule.crew||order.paused)continue;
        Id id=recipes[order.recipe].out.id;
        int stock=inventory(g,id)+(id==P_DRONE?returning_drones(g):0);
        int pending=order_pending(g,id);
        if(stock>=order.target||pending>=order.target-stock){
            g->stock_hold[i]=NULL;
            continue;
        }
        p->mine_next=(i+1)%p->order_count;
        SupplyBill bill;
        // Feed a small workshop first, then keep four whole Dispatch jobs
        // supplied. A full target can need more raw materials than there
        // are pins and tie up every starter drone on the first few ores.
        int fleet=inventory(g,P_DRONE)+returning_drones(g);
        // After the foundry has a fleet, Helios can work through an entire
        // delivery before a distant crew returns. Plan for up to twenty jobs,
        // always bounded by the player's target and individual crew limits.
        int batches=fleet<128?16:(p->helios.overdrive&&fleet>=1536?640:128);
        int goal=min_i(order.target,stock+pending+batches*recipes[order.recipe].out.n);
        if(!order_bill(g,order.recipe,goal,&bill))return;
        bool silent=g->silent;
        g->silent=true;
        g->stock_hold[i]=order_material(g,&bill,rule);
        g->silent=silent;
        return;
    }
}

// Order a single kit only when a live route actually needs it. Give any
// earlier site plans first claim on these parts and count pending batches.
static bool extension_bill(Game *g,SupplyBill *b){
    if(!g->s.p.yard.outposts||g->s.p.transport_cooldown)return false;
    int crew=yard_stranded(g);
    Pos sector;
    int site=crew<0?-1:wing_destination(g,crew,&sector);
    if(site<0)return false;
    Point q=belt_site(g->w.seed,site,sector);
    if(depot_for_site(g,q)>=0||building_at(g,q.x-2*TILE,q.y-TILE))return false;
    SupplyBill plans;
    supply_bill(g,&plans);
    int cost[ITEM_COUNT];
    solar_outpost_parts(cost);
    memset(b,0,sizeof *b);
    for(int id=1;id<ITEM_COUNT;id++)if(cost[id])add(b,id,cost[id]+plans.need[id],true);
    supply_snapshot(g,b);
    return true;
}

// The queue never replaces a selected delivery, work order or research goal.
// This private bill counts finished, loaded and pending parts before ordering.
void yard_parts_tick(Game *g){
    Progress *p=&g->s.p;
    char *msg=g->yard_parts;
    size_t length=sizeof g->yard_parts;
    bool source=(p->yard.mode&YARD_INPUTS)&&p->elapsed%30==3;
    const char *first=NULL;
    Id blocked=0;
    int relay=convoy_relay(g);
    for(int j=-1;j<SHIP_TYPES;j++){
        int t=(p->convoy.next+max_i(0,j))%SHIP_TYPES;
        SupplyBill b;
        if(j<0){
            if(!extension_bill(g,&b))continue;
        }else{
            if(relay>=0?t!=relay:(!p->convoy.left[t]||p->port.flight==t+1))continue;
            if(!manifest_bill(g,relay>=0?MAN_HELIOS:MAN_SHIP,t,&b))continue;
        }
        const char *purpose=j<0?"Route outpost":ships[t].name;
        b.manifest=false;
        b.yard=true;
        int jobs=g->s.job_count;
        bool missing=false;
        int status=D_HOLD,choice=-1;
        Id part=0;
        for(int k=0;k<b.count;k++){
            Id id=b.ids[k];
            int n=shortfall(g,&b,id);
            if(!n)continue;
            missing=true;part=id;
            if(!try_product_for(g,&b,id,n,&choice,&status))continue;
            if(g->s.job_count>jobs){
                p->yard.jobs++;
                snprintf(msg,length,"%s   /   Making %s",purpose,name_of(id));
                return;
            }
            if(status==D_ASSEMBLER||status==D_FUEL)break;
        }
        if(!missing)continue;
        const char *why=NULL;
        switch(status){
        case D_FUEL:why="Keep a spare pack for freight";break;
        case D_ASSEMBLER:why="Power a steam assembler";break;
        case D_OFF:case D_STATION:why=choice<0?"Build production line":machines[recipes[choice].machine].name;break;
        case D_FULL:why="Make room in storage";break;
        case D_LINK:why="Link machine to Dispatch";break;
        case D_BUSY:why="Waiting for a station";break;
        default:
            if(source){
                uint64_t before=p->yard.inputs;
                why=order_material(g,&b,(MineRule){32,p->yard.west?-8:8});
                if(before!=p->yard.inputs){
                    snprintf(msg,length,"%s   /   Gathering for %s",purpose,name_of(part));
                    return;
                }
            }
            if(!why)why=p->yard.input_marks?"Gathering inputs":"Missing ingredients";
            break;
        }
        if(!first){first=why;blocked=part;}
    }
    // Keep an actionable mining reason visible until the next source pass.
    if(!first)snprintf(msg,length,"Parts stored, loaded or ordered");
    else if(source||!(p->yard.mode&YARD_INPUTS)||!msg[0])
        snprintf(msg,length,"%s   /   %s",name_of(blocked),first);
}
