#include "service.h"
#include "belt_world.h"
#include "crown.h"

static bool ready(Game *g){
    return !g->s.p.sandbox&&g->w.terrain==PLANET&&unlocked(g,T_DRONES)&&unlocked(g,T_ORGANIC);
}

static bool offline(const Building *b){return b->disabled||b->status==PAUSED;}

bool fuel_site(Game *g,int depot,FuelSite *q){
    *q=(FuelSite){.depot=depot,.generator=-1};
    if(depot<0||depot>=g->s.used)return false;
    Building *b=&g->s.buildings[depot];
    if(b->kind!=B_DEPOT||b->ghost||b->y<=BELT_BOTTOM)return false;
    Building *gen=building_at(g,b->x+TILE,b->y);
    if(!gen||gen->kind!=B_GENERATOR||gen->ghost)return false;
    q->generator=(int)(gen-g->s.buildings);
    int unit=machines[B_GENERATOR].watts*(1+installed(g,C_HEAT));
    q->energy=gen->fuel;
    bool can_unload=false;
    for(int j=0;j<STOCK;j++){
        Stack s=gen->slots[j];
        if(s.n&&(!gen->filter||gen->filter==s.id))
            q->energy+=(int64_t)unit*burn_time(B_GENERATOR,s.id)*s.n;
        if(s.id==M_OIL)q->oil+=s.n;
        if(b->slots[j].n){
            q->cargo+=b->slots[j].n;
            if(free_space(g,b->slots[j].id)>0)can_unload=true;
        }
    }
    q->low=q->energy<=(int64_t)TENDER_LOW*unit*burn_time(B_GENERATOR,M_OIL);
    for(int i=0;i<MAX_MARKS;i++){
        Wing *w=&g->s.p.wings[i];
        if(g->wing_dock[i]!=depot||!w->drones)continue;
        int state=g->wing_status[i];
        if(w->cargo||(!w->hold&&state!=W_EMPTY&&state!=W_RANGE&&state!=W_STOCK&&
           state!=W_FULL&&state!=W_FUEL&&state!=W_PAUSED))q->crews++;
    }
    q->demand=q->crews||q->cargo;
    if(!ready(g))q->blocked="Research drones and gas power";
    else if(g->power_dirty)q->blocked="Resume to update the grid";
    else if(offline(b)||offline(gen))q->blocked="Enable both machines";
    else if(gen->filter&&gen->filter!=M_OIL)q->blocked="Change the generator filter";
    else if(!q->demand)q->blocked="Idle until a crew or cargo arrives";
    else if(q->cargo&&!can_unload)q->blocked="Make space for depot cargo";
    else if(!q->low)q->blocked="Enough fuel for now";
    else if(!automation_stock(g,P_BATTERY))q->blocked="Need a pack above reserve";
    else if(!surplus_packs(g))q->blocked="Two packs held for refinery inputs";
    else if(automation_stock(g,M_OIL)<TENDER_OIL)q->blocked="Need 32 oil in storage";
    else {
        Building sim=*gen;
        if(stock_add(&sim,M_OIL,TENDER_OIL)!=TENDER_OIL)q->blocked="Clear a generator slot";
    }
    return true;
}

const char *set_tender(Game *g,int depot,bool enabled){
    FuelSite q;
    if(!fuel_site(g,depot,&q)||!ready(g))return "Choose a depot with a gas generator on its right.";
    Building *b=&g->s.buildings[depot];
    if(!enabled){
        if(b->tender)b->tender=TENDER_OFF;
        b->service_time=0;
        return NULL;
    }
    if(!b->tender){
        if(!automation_stock(g,P_DRONE))return "Need one spare survey drone.";
        g->s.p.amount[P_DRONE]--;
    }
    b->tender=TENDER_ON;
    return NULL;
}

void service_depots(Game *g){
    if(!ready(g)||!g->placed[B_DEPOT]||!g->placed[B_GENERATOR]){g->stranded=0;return;}
    // One sweep for every depot. Rotate the first site so two stations with
    // a depleted tank share intermittent deliveries. An unpowered destination
    // can always receive oil. The drone itself runs on the paid cell pack.
    int n=g->s.used;
    if(!n)return;
    int start=(int)((g->s.p.elapsed/30)%n);
    int alerts=0,first=0;
    for(int j=0;j<n;j++){
        int i=(start+j)%n;
        Building *b=&g->s.buildings[i];
        if(b->kind!=B_DEPOT||b->ghost)continue;
        FuelSite q;
        if(!fuel_site(g,i,&q)){
            b->service_time=0;
            continue;
        }
        if(b->tender!=TENDER_ON||q.blocked){
            b->service_time=0;
            if(q.demand&&q.low&&!b->disabled&&b->status!=PAUSED&&!b->fraction&&q.cargo){
                if(!alerts)first=i+1;
                alerts++;
            }
            continue;
        }
        if(++b->service_time<=TENDER_SECONDS)continue;
        b->service_time=0;
        Building *gen=&g->s.buildings[q.generator];
        // The quote and its storage check refer to the same tick.
        int n=stock_add(gen,M_OIL,TENDER_OIL);
        if(n!=TENDER_OIL){stock_take(gen,M_OIL,n);continue;}
        g->s.p.amount[P_BATTERY]--;
        g->s.p.amount[M_OIL]-=TENDER_OIL;
    }
    if(alerts&&(!g->stranded||g->s.p.elapsed%1800==0))
        notice(g,0xffc475,"Depot %d has cargo and no power   /   J > Drones > Fuel",first);
    g->stranded=alerts;
}
