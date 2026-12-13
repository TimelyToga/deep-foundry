#include "mining_plan.h"
#include "helios.h"
#include "sound.h"

// The shipyard pays for two independent things: stored material and new cuts
// in the belt. A loaded drone already has credit for its cut but has not yet
// delivered the ore. Future work counts only for active, finite assignments.
static int lane_need(Game *g,int t,int j,bool helios,int *incoming,int *stalled){
    Stack bill[4];
    if(helios)relay_bill(t,bill);else ship_bill(g,t,bill);
    Id ore=bill[j].id;
    const Progress *p=&g->s.p;
    int remaining=bill[j].n-(helios?0:p->port.cargo[t][j]);
    int units=max_i(0,remaining-inventory(g,ore));
    int cuts=helios?max_i(0,HELIOS_ORE-ship_credit(g,t,j)):ship_unproven(g,t,j);
    int before=max_i(units,cuts);
    for(int i=0;i<MAX_MARKS;i++){
        const Wing *w=&p->wings[i];
        if(!w->drones||mined(w->raw)!=ore)continue;
        int n=w->cargo;
        if(!w->hold&&p->wing_lot[i]>0&&g->wing_status[i]!=W_EMPTY&&g->wing_status[i]!=W_RANGE)
            n=p->wing_lot[i];
        units=max_i(0,units-n);
        if(n>w->cargo){
            Mark m=g->s.marks[i];Pos sector;
            if(belt_at(g->w.seed,m.x,m.y,&sector)==ships[t].site[j])
                cuts=max_i(0,cuts-(n-w->cargo));
        }
    }
    // Count a depot once even when several crews use its landing pad.
    for(int i=0;i<g->s.used&&units>cuts;i++){
        const Building *b=&g->s.buildings[i];
        if(b->kind!=B_DEPOT||b->ghost)continue;
        bool online=depot_powered(g,b);
        if(!online&&!stalled)continue;
        // A player may deliberately replace a stranded shipment. A repeating
        // queue waits for recovery instead of paying to mine those cells twice.
        for(int k=0;k<STOCK;k++)
            if(b->slots[k].id==ore&&b->slots[k].n>0){
                if(!online&&!*stalled)*stalled=i+1;
                units=max_i(0,units-b->slots[k].n);
            }
    }
    *incoming=before-max_i(units,cuts);
    return max_i(units,cuts);
}

static bool available_depot(const Game *g,int dock){
    return dock>=0&&depot_powered(g,&g->s.buildings[dock]);
}

// Exact Crown landing pads retain their original public names. Renaming a
// mark or changing its radius opts it out of group orders.
static int established_lane(Game *g,int type,int i,Pos *sector){
    const Progress *p=&g->s.p;
    Mark m=g->s.marks[i];
    if(!m.active||p->wings[i].drones||p->mark_radius[i]!=512)return -1;
    int site=belt_at(g->w.seed,m.x,m.y,sector);
    if(site<0)return -1;
    int lane=ships[type].site[0]==site?0:ships[type].site[1]==site?1:-1;
    if(lane<0)return -1;
    Point q=belt_site(g->w.seed,site,*sector);
    if(m.x!=q.x||m.y!=q.y)return -1;
    char name[24];
    snprintf(name,sizeof name,"%s %lld",asteroids[site].name,(long long)*sector);
    return strcmp(name,p->mark_name[i])?-1:lane;
}

typedef struct {
    bool used[MAX_MARKS],guide[MAX_MARKS];
    int guides;
    int lane[MAX_MARKS],dock[MAX_MARKS],next[2];
    Pos sector[MAX_MARKS];
    bool no_power,no_mark;
} Sites;

static bool new_run(Game *g,MiningPlan *plan,Sites *sites,int j,bool pads_only){
    const Progress *p=&g->s.p;
    int site=ships[plan->type].site[j];
    // Use marked mines ahead of new pins, nearest to the selected sector.
    int mark=-1,slot=-1,dock=-1;
    Pos nearest=INT64_MAX;
    for(int i=0;i<MAX_MARKS;i++){
        if(sites->used[i]||p->wings[i].drones||
           (plan->guard&&sites->guide[i]&&sites->guides==1))continue;
        if(sites->lane[i]==j){
            int k=sites->dock[i];
            if(!available_depot(g,k)){sites->no_power=true;continue;}
            Pos d=llabs(sites->sector[i]-p->belt_sector);
            if(d<nearest){nearest=d;mark=i;dock=k;}
        }else if(sites->lane[i]<0&&(p->guide_marks&(1<<i)))slot=i;
        else if(slot<0&&!g->s.marks[i].active)slot=i;
    }
    if(mark>=0){
        plan->runs[plan->count++]=(MiningRun){.lane=j,.mark=mark,.depot=dock,
            .sector=sites->sector[mark],.established=true};
        sites->used[mark]=true;
        sites->guides-=sites->guide[mark];
        return true;
    }
    if(pads_only)return false;
    if(slot<0){sites->no_mark=true;return false;}
    // Probe only nearby coordinates. This is a read-only range check. It
    // must never generate a single cell or inspect unrevealed ore counts.
    int sign=plan->step<0?-1:1;
    while(sites->next[j]<=2*MAX_MARKS){
        int n=sites->next[j]++;
        Pos sector=p->belt_sector+sign*(n%2?1:-1)*((n+1)/2);
        if(sector< -BELT_SECTORS||sector>BELT_SECTORS)continue;
        Point q=belt_site(g->w.seed,site,sector);
        bool busy=false;
        for(int i=0;i<MAX_MARKS;i++){
            Mark m=g->s.marks[i];
            if(m.active&&m.x==q.x&&m.y==q.y){busy=true;break;}
        }
        if(busy)continue;
        int k=depot_for_site(g,q);
        if(!available_depot(g,k)){sites->no_power=true;continue;}
        plan->runs[plan->count++]=(MiningRun){.lane=j,.mark=slot,.depot=k,.sector=sector};
        sites->used[slot]=true;
        sites->guides-=sites->guide[slot];
        return true;
    }
    return false;
}

void mining_plan(Game *g,int type,int crews,int size,int step,MiningPlan *out){
    fleet_plan(g,type,crews,size,step,false,out);
}

void fleet_plan(Game *g,int type,int crews,int size,int step,bool guard,MiningPlan *out){
    project_plan(g,type,crews,size,step,guard,false,out);
}
static void quote(Game *g,int type,int crews,int size,int step,bool guard,bool helios,bool automatic,MiningPlan *out){
    *out=(MiningPlan){.type=type,.crews=crews,.size=size,.step=step,.guard=guard,.helios=helios,
                      .automatic=automatic,.guide_mark=-1};
    if(helios&&(!relay_open(g,type)||(g->s.p.helios.paid&(1<<type)))){
        out->blocked="Select an unbuilt Helios relay and commission its second ship.";return;
    }
    Progress *p=&g->s.p;
    if(!port_open(g)||type<0||type>=SHIP_TYPES||g->w.terrain!=PLANET||
       !p->tech[T_DRONES]||(!helios&&p->port.flight==type+1)){
        out->blocked="Select an unlaunched hull at the Starport.";return;
    }
    if(crews<1||crews>MAX_MARKS||size<1||size>wing_limit(g)||step< -1||step>1){
        out->blocked="Choose a valid crew size and route.";return;
    }
    int refinery=refinery_order(g);
    int inputs=refinery>=0?p->mine_rules[refinery].crew:0;
    if(inputs)out->refinery_target=p->orders[refinery].target;
    int required[2],slots[2]={0},left=inventory(g,P_DRONE);
    for(int j=0;j<2;j++){
        Id id=asteroids[ships[type].site[j]].ore;
        if(!wing_material(g,id)){out->blocked="A higher drill grade is required.";return;}
        required[j]=out->shortfall[j]=lane_need(g,type,j,helios,&out->incoming[j],automatic?&out->stalled:NULL);
    }
    if(!required[0]&&!required[1]){out->blocked="All ore is loaded, stored or assigned.";return;}
    if(!left){out->blocked="Return or fabricate more survey drones.";return;}
    Sites sites={0};
    for(int i=0;i<MAX_MARKS;i++){
        sites.lane[i]=established_lane(g,type,i,&sites.sector[i]);
        // Depot lookup can visit all 65,536 buildings. Cache it for the
        // duration of this quote, including fallback placement attempts.
        if(sites.lane[i]>=0&&required[sites.lane[i]])sites.dock[i]=wing_depot(g,i);
        sites.guide[i]=!p->wings[i].drones&&(!g->s.marks[i].active||(p->guide_marks&(1<<i)));
        sites.guides+=sites.guide[i];
    }
    if(guard){
        if(!inputs){out->blocked="Start a repeating cell pack order with input mining.";return;}
        if(out->refinery_target<=p->reserve_packs+REFINERY_PACKS){
            out->blocked="Set the pack target at least three above your personal reserve.";return;
        }
        if(!sites.guides){out->blocked="Free a Guide waypoint for refinery inputs.";return;}
        if(left<2){out->blocked="The refinery and fleet each need at least one drone.";return;}
        left-=min_i(inputs,max_i(1,left-crews));
    }
    // Keep one delivery drone and one depot controller in storage while
    // extensions are authorized. They still have to be paid at dispatch.
    if(automatic&&p->yard.outposts&&left>2)left-=2;
    int limit=min_i(crews,left);
    // Give both ores a route first. Then assign the next crew to the
    // larger deficit against the proportional split. Exact public pads
    // stay on their own ore, so fall back when only those remain.
    int total=required[0]+required[1];
    while(out->count<limit){
        int first=(out->count+1)*required[1]-slots[1]*total>
                  (out->count+1)*required[0]-slots[0]*total;
        if(slots[first]&&!slots[1-first]&&required[1-first])first=1-first;
        int chosen=-1;
        // Once each requested ore has a crew, fill the remaining paid
        // landing pads before sending crews on longer flights to new pins.
        int passes=slots[0]&&slots[1]?2:1;
        for(int pass=1;pass<=passes&&chosen<0;pass++){
            for(int k=0;k<2;k++){
                int j=k^first;
                if(slots[j]<required[j]&&new_run(g,out,&sites,j,pass<passes)){
                    chosen=j;
                    break;
                }
            }
        }
        if(chosen<0)break;
        slots[chosen]++;
    }
    for(int i=0;i<MAX_MARKS;i++)
        if(!sites.used[i]&&sites.guide[i]){out->guide_mark=i;break;}
    if(!out->count){
        out->blocked=sites.no_power?"Power a depot near a marked mine or the selected sector.":
            sites.no_mark&&guard?"Leave a Guide pin for inputs and free another waypoint.":
            sites.no_mark?"Free a waypoint in Survey or recall an idle crew.":"Choose another mining sector.";
        return;
    }
    for(int i=0;i<out->count;i++){
        MiningRun *run=&out->runs[i];int j=run->lane;
        Id ore=asteroids[ships[type].site[j]].ore;
        int part=(required[j]+slots[j]-1)/slots[j];
        run->quota=min_i(part,storage_capacity(g,ore));
        required[j]-=run->quota;slots[j]--;
        int group=out->count-i;
        run->drones=min_i(run->quota,min_i(size,(left+group-1)/group));
        left-=run->drones;
        int charge=p->wings[run->mark].charge;
        run->cells=(max_i(0,run->quota-charge)+wing_pack(g)-1)/wing_pack(g);
        out->cells+=run->cells;
        out->first_cells+=!charge;
        out->assigned+=run->drones;
        out->watts+=wing_watts(run->drones);
        out->scheduled[j]+=run->quota;
        out->shortfall[j]-=run->quota;
        out->crews_for[j]++;
        // Full loads, one turn to cut and at least one to unload. The
        // first cut can start immediately if the crew already has power.
        int trips=(run->quota+run->drones-1)/run->drones;
        out->min_ticks=max_i(out->min_ticks,(2*trips-1)*MAX_MARKS);
    }
    out->spare_drones=inventory(g,P_DRONE)-out->assigned;
    if(automation_stock(g,P_BATTERY)<1+out->first_cells+(guard?REFINERY_PACKS:0))
        out->blocked=guard?"Need a dispatch pack, first cuts and two spare for the refinery.":
            "Keep enough spare packs for the order and each crew's first cut.";
}

void project_plan(Game *g,int type,int crews,int size,int step,bool guard,bool helios,MiningPlan *out){
    quote(g,type,crews,size,step,guard,helios,false,out);
}
void yard_plan(Game *g,int type,int crews,int size,int step,bool guard,bool helios,MiningPlan *out){
    quote(g,type,crews,size,step,guard,helios,true,out);
}

static bool same_order(const MiningPlan *a,const MiningPlan *b){
    if(a->blocked||a->count!=b->count||a->count<1||a->count>MAX_MARKS)return false;
    if(a->guard&&(a->guide_mark!=b->guide_mark||a->refinery_target!=b->refinery_target||
       a->spare_drones!=b->spare_drones))return false;
    if(a->cells!=b->cells||a->first_cells!=b->first_cells||a->assigned!=b->assigned)return false;
    for(int i=0;i<a->count;i++){
        MiningRun x=a->runs[i],y=b->runs[i];
        if(x.sector!=y.sector||x.lane!=y.lane||x.mark!=y.mark||x.depot!=y.depot||
           x.drones!=y.drones||x.quota!=y.quota||x.cells!=y.cells||x.established!=y.established)return false;
    }
    return true;
}

const char *send_mining_plan(Game *g,const MiningPlan *approved){
    if(!approved)return "Review the crew plan before sending.";
    MiningPlan live;
    quote(g,approved->type,approved->crews,approved->size,approved->step,approved->guard,
          approved->helios,approved->automatic,&live);
    if(live.blocked)return live.blocked;
    if(!same_order(approved,&live))return "Crew plan changed. Review it before sending.";
    Progress *p=&g->s.p;
    // Reverification covers every wing_order precondition. Apply together,
    // including the fee, and keep a checkpoint in case the contract changes.
    Progress before=*p;
    Mark old[MAX_MARKS];memcpy(old,g->s.marks,sizeof old);
    bool silent=g->silent;g->silent=true;
    p->amount[P_BATTERY]--;
    for(int k=0;k<live.count;k++){
        MiningRun r=live.runs[k];int i=r.mark,site=ships[live.type].site[r.lane];
        if(!r.established){
            Point q=belt_site(g->w.seed,site,r.sector);
            g->s.marks[i]=(Mark){q.x,q.y,true};
            p->mark_radius[i]=512;p->guide_marks|=1<<i;
            snprintf(p->mark_name[i],sizeof p->mark_name[i],"%s %lld",asteroids[site].name,(long long)r.sector);
        }
        const char *why=wing_order(g,i,asteroids[site].ore,r.drones,r.quota,true);
        if(why){
            *p=before;memcpy(g->s.marks,old,sizeof old);
            for(int j=0;j<k;j++){
                int mark=live.runs[j].mark;
                g->wing_dock[mark]=-1;g->wing_status[mark]=W_READY;
            }
            g->silent=silent;return why;
        }
        p->wing_step[i]=live.step;
        if(live.guard)p->refinery_guard|=1<<i;
    }
    g->silent=silent;chime(g,SND_BUILD);
    notice(g,0x65ebe0,"Sent %d crews   /   %d drones   /   1 dispatch pack",live.count,live.assigned);
    return NULL;
}
