#include "mining_plan.h"
#include "sound.h"

// The shipyard pays for two independent things: stored material and new cuts
// in the belt. A loaded drone already has credit for its cut but has not yet
// delivered the ore. Future work counts only for active, finite assignments.
static int lane_need(Game *g,int t,int j,int *incoming){
    Stack bill[4];ship_bill(g,t,bill);
    Id ore=bill[j].id;
    const Progress *p=&g->s.p;
    int remaining=bill[j].n-p->port.cargo[t][j];
    int units=max_i(0,remaining-inventory(g,ore));
    int cuts=ship_unproven(g,t,j);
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
        if(b->kind!=B_DEPOT||!depot_powered(g,b))continue;
        for(int k=0;k<STOCK;k++)
            if(b->slots[k].id==ore)units=max_i(0,units-b->slots[k].n);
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
    bool used[MAX_MARKS];
    int lane[MAX_MARKS],next[2];
    Pos sector[MAX_MARKS];
    bool no_power,no_mark;
} Sites;

static bool new_run(Game *g,MiningPlan *plan,Sites *sites,int j){
    const Progress *p=&g->s.p;
    int site=ships[plan->type].site[j];
    // Use marked mines ahead of new pins, nearest to the selected sector.
    int mark=-1,slot=-1,dock=-1;
    Pos nearest=INT64_MAX;
    for(int i=0;i<MAX_MARKS;i++){
        if(sites->used[i]||p->wings[i].drones)continue;
        if(sites->lane[i]==j){
            int k=wing_depot(g,i);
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
        return true;
    }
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
        return true;
    }
    return false;
}

void mining_plan(Game *g,int type,int crews,int size,int step,MiningPlan *out){
    *out=(MiningPlan){.type=type,.crews=crews,.size=size,.step=step};
    Progress *p=&g->s.p;
    if(!port_open(g)||type<0||type>=SHIP_TYPES||g->w.terrain!=PLANET||
       !p->tech[T_DRONES]||p->port.flight==type+1){
        out->blocked="Select an unlaunched hull at the Starport.";return;
    }
    if(crews<1||crews>MAX_MARKS||size<1||size>wing_limit(g)||step< -1||step>1){
        out->blocked="Choose a valid crew size and route.";return;
    }
    int required[2],slots[2]={0},left=inventory(g,P_DRONE);
    for(int j=0;j<2;j++){
        Id id=asteroids[ships[type].site[j]].ore;
        if(!wing_material(g,id)){out->blocked="A higher drill grade is required.";return;}
        required[j]=out->shortfall[j]=lane_need(g,type,j,&out->incoming[j]);
    }
    if(!required[0]&&!required[1]){out->blocked="All ore is loaded, stored or assigned.";return;}
    if(!left){out->blocked="Return or fabricate more survey drones.";return;}
    Sites sites={0};
    for(int i=0;i<MAX_MARKS;i++)
        sites.lane[i]=established_lane(g,type,i,&sites.sector[i]);
    int limit=min_i(crews,left);
    int first=required[1]>required[0];
    while(out->count<limit){
        int before=out->count;
        for(int k=0;k<2&&out->count<limit;k++){
            int j=k^first;
            if(slots[j]<required[j]&&new_run(g,out,&sites,j))slots[j]++;
        }
        if(before==out->count)break;
    }
    if(!out->count){
        out->blocked=sites.no_power?"Power a depot near a marked mine or the selected sector.":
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
    }
    if(automation_stock(g,P_BATTERY)<1+out->first_cells)
        out->blocked="Keep enough spare packs for the order and each crew's first cut.";
}

static bool same_order(const MiningPlan *a,const MiningPlan *b){
    if(a->blocked||a->count!=b->count||a->count<1||a->count>MAX_MARKS)return false;
    for(int i=0;i<a->count;i++){
        MiningRun x=a->runs[i],y=b->runs[i];
        if(x.sector!=y.sector||x.lane!=y.lane||x.mark!=y.mark||x.depot!=y.depot||
           x.drones!=y.drones||x.quota!=y.quota||x.cells!=y.cells||x.established!=y.established)return false;
    }
    return true;
}

const char *send_mining_plan(Game *g,const MiningPlan *approved){
    MiningPlan live;
    mining_plan(g,approved->type,approved->crews,approved->size,approved->step,&live);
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
    }
    g->silent=silent;chime(g,SND_BUILD);
    notice(g,0x65ebe0,"Sent %d crews   /   %d drones   /   1 dispatch pack",live.count,live.assigned);
    return NULL;
}
