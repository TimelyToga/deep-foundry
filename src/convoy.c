#include "convoy.h"
#include "mining_plan.h"
#include "procure.h"
#include "studies.h"
#include "helios.h"
#include "outpost.h"

int convoy_limit(const Game *g,int t){
    if(t<0||t>=SHIP_TYPES)return 0;
    const Starport *yard=&g->s.p.port;
    return bound(SHIP_LIMIT-yard->commissioned[t]-(yard->flight==t+1),0,CONVOY_MAX);
}
int convoy_ships(const Game *g){
    int sum=0;
    for(int t=0;t<SHIP_TYPES;t++)sum+=g->s.p.convoy.left[t];
    return sum;
}
int convoy_total(const Game *g){
    int count=convoy_ships(g);
    for(int t=0;t<SHIP_TYPES;t++)count+=(g->s.p.yard.relays>>t)&1;
    return count;
}
int convoy_eligible(const Game *g){
    const Progress *p=&g->s.p;
    if(!port_open(g)||!dawn_stars(g))return 0;
    int mask=0;
    for(int t=0;t<SHIP_TYPES;t++)
        if(ship_rank(g,t)+(p->port.flight==t+1)+p->convoy.left[t]>=2)mask|=1<<t;
    return mask&~p->helios.paid;
}
static void trim_queue(Game *g){
    Progress *p=&g->s.p;
    p->yard.relays&=convoy_eligible(g);
    if(!convoy_total(g)){
        p->convoy.running=0;
        p->yard.mode=p->yard.outposts=0;
    }
}
bool convoy_relays(Game *g,int mask){
    if(g->s.p.convoy.running||!port_open(g)||(mask&~convoy_eligible(g)))return false;
    g->s.p.yard.relays=mask;
    trim_queue(g);
    return true;
}
void convoy_installed(Game *g,int t){
    if(g->s.p.yard.relays&(1<<t)){
        g->s.p.convoy.next=(t+1)%SHIP_TYPES;
        trim_queue(g);
    }
}
// The hulls have priority. Their verified cuts and parts cannot be promised
// to a relay until every ship in the queue has left the yard.
int convoy_relay(const Game *g){
    const Progress *p=&g->s.p;
    if(!p->yard.relays||convoy_ships(g)||p->port.flight)return -1;
    for(int i=0;i<SHIP_TYPES;i++){
        int t=(p->convoy.next+i)%SHIP_TYPES;
        if(p->yard.relays&(1<<t))return t;
    }
    return -1;
}
bool convoy_valid(const Game *g){
    const Convoy *q=&g->s.p.convoy;
    if((unsigned)q->next>=SHIP_TYPES||(unsigned)q->running>1)return false;
    for(int t=0;t<SHIP_TYPES;t++)if(q->left[t]<0||q->left[t]>convoy_limit(g,t))return false;
    const YardSupply *y=&g->s.p.yard;
    if((y->relays&~convoy_eligible(g))||(unsigned)y->mode>YARD_ALL||((y->mode&YARD_INPUTS)&&!(y->mode&YARD_PARTS))||
       (unsigned)y->crews>MAX_MARKS||(unsigned)y->size>(unsigned)wing_limit(g)||
       (unsigned)y->west>1||(y->ore_marks&y->input_marks)||
       (unsigned)y->outposts>YARD_OUTPOSTS||(y->outposts&&!(y->mode&YARD_ORE))||
       (unsigned)(y->ore_marks|y->input_marks)>=(1u<<MAX_MARKS))return false;
    for(int i=0;i<MAX_MARKS;i++)if(((y->ore_marks|y->input_marks)>>i)&1)
        if(!g->s.p.wings[i].drones||g->s.p.wing_lot[i]<=0)return false;
    if(!convoy_total(g))return !q->running&&!y->mode;
    if(q->running&&g->s.p.port.active&&!q->left[g->s.p.port.active-1])return false;
    return port_open(g);
}
bool convoy_set(Game *g,int t,int n){
    Convoy *q=&g->s.p.convoy;
    if(!port_open(g)||q->running||t<0||t>=SHIP_TYPES||n<0||n>convoy_limit(g,t))return false;
    q->left[t]=n;
    trim_queue(g);
    if(!convoy_total(g))q->next=0;
    return true;
}
void convoy_bill(const Game *g,int t,int count,Stack bill[4],int cuts[2]){
    memset(bill,0,4*sizeof(*bill));cuts[0]=cuts[1]=0;
    if(t<0||t>=SHIP_TYPES)return;
    const Starport *yard=&g->s.p.port;
    int first=yard->flight==t+1;
    count=bound(count,0,convoy_limit(g,t));
    for(int i=0;i<count;i++){
        Stack cost[4];ship_quote(g,t,first+i,cost);
        for(int j=0;j<4;j++){
            bill[j].id=cost[j].id;
            bill[j].n+=cost[j].n-((first+i)?0:yard->cargo[t][j]);
        }
    }
    for(int j=0;j<2;j++)cuts[j]=max_i(0,bill[j].n-ship_credit(g,t,j));
}
const char *convoy_block(const Game *g){
    if(!port_open(g))return "Complete the Crown";
    if(g->s.p.convoy.running)return "Queue running";
    if(!convoy_total(g))return "Add a ship to the queue";
    if(!g->placed[B_ELEVATOR])return "Build an orbital lift";
    if(g->s.p.port.active)return "Pause manual loading first";
    return NULL;
}
bool convoy_start(Game *g){
    if(convoy_block(g))return false;
    g->s.p.convoy.running=1;
    return true;
}
void convoy_pause(Game *g){
    if(g->s.p.convoy.running)ship_pause(g);
}
int convoy_lift(const Game *g){
    int i=g->charged_lift-1;
    return lift_linked(g,i)&&g->s.buildings[i].progress>=LIFT_CHARGE?i:-1;
}
static bool built(const Game *g,int t){
    return g->s.p.port.work[t]>=ship_energy(g,t);
}
static int next_ship(Game *g,bool launch){
    const Convoy *q=&g->s.p.convoy;
    for(int i=0;i<SHIP_TYPES;i++){
        int t=(q->next+i)%SHIP_TYPES;
        if(q->left[t]&&built(g,t)==launch&&(launch||ship_supplied(g,t)))return t;
    }
    return -1;
}
const char *convoy_status(Game *g){
    const Progress *p=&g->s.p;
    if(!p->convoy.running){
        const char *why=convoy_block(g);
        return why?why:"Ready to start";
    }
    if(p->port.flight)return "Ship in flight";
    int relay=convoy_relay(g);
    if(relay>=0){
        const char *why=yard_block(g);
        if(why)return why;
        why=relay_block(g,relay);
        if(why)return why;
        if(!surplus_packs(g))return "Keep a spare pack for installation";
        if(convoy_lift(g)<0)return "Charge a powered lift";
        return "Installing relay";
    }
    if(next_ship(g,true)>=0){
        if(!automation_stock(g,P_BATTERY))return "Need a pack above reserve";
        if(!g->placed[B_ELEVATOR])return "Rebuild an orbital lift";
        if(!g->lift_watts)return "Connect a lift to a depot";
        if(convoy_lift(g)<0)return "Charge a powered lift";
        return "Ready to launch";
    }
    if(p->port.active){
        if(!g->port_capacity)return g->placed[B_DEPOT]?"Checking depot grid":"Connect a depot";
        if(!g->port_watts)return "Waiting for grid power";
        return ship_loaded(g,p->port.active-1)?"Assembling":"Loading from stock";
    }
    if(next_ship(g,false)>=0)return "Preparing cargo";
    for(int t=0;t<SHIP_TYPES;t++)if(p->convoy.left[t])
        for(int i=0;i<2;i++)if(ship_unproven(g,t,i))return "Mine more asteroid ore";
    return "Waiting for supplies";
}
// Only one hull occupies the yard. A missing part never withholds the yard
// from a different design. A ready ship can wait for dispatch in its own bay.
void convoy_tick(Game *g){
    Convoy *q=&g->s.p.convoy;
    Starport *yard=&g->s.p.port;
    if(!q->running||yard->flight)return;
    if(!convoy_total(g)){convoy_pause(g);return;}
    int relay=convoy_relay(g);
    if(relay>=0){
        int lift=convoy_lift(g);
        if(lift>=0&&surplus_packs(g)&&!yard_block(g)&&!relay_block(g,relay)&&install_relay(g,relay)){
            g->s.buildings[lift].progress=0;
            g->s.p.amount[P_BATTERY]--;
            g->shipping_packs++;
        }
        return;
    }
    if(automation_stock(g,P_BATTERY)&&convoy_lift(g)>=0){
        int t=next_ship(g,true);
        if(t>=0){
            ship_idle(g);
            if(ship_launch(g,t))return;
        }
    }
    if(yard->active){
        int t=yard->active-1;
        if(ship_supplied(g,t))return;
        ship_idle(g);
        q->next=(t+1)%SHIP_TYPES;
    }
    int t=next_ship(g,false);
    if(t>=0)ship_start(g,t);
}

int yard_crews(const Game *g){
    return g->s.p.yard.crews?g->s.p.yard.crews:2;
}
int yard_size(const Game *g){
    return g->s.p.yard.size?g->s.p.yard.size:min_i(128,wing_limit(g));
}
bool yard_configure(Game *g,int mode,int crews,int size,bool west){
    if(!port_open(g)||!convoy_total(g)||(unsigned)mode>YARD_ALL||
       ((mode&YARD_INPUTS)&&!(mode&YARD_PARTS))||crews<1||crews>MAX_MARKS||
       size<1||size>wing_limit(g))return false;
    YardSupply *y=&g->s.p.yard;
    y->mode=mode;y->crews=crews;y->size=size;y->west=west;
    if(!(mode&YARD_ORE))y->outposts=0;
    g->yard_parts[0]=g->yard_ore[0]=0;
    return true;
}
const char *yard_block(const Game *g){
    if(!convoy_total(g))return "Add a launch to the queue";
    if(!supply_unlocked(g)||g->w.terrain!=PLANET)return "Research drones and the logistics network";
    if(!g->placed[B_ELEVATOR])return "Build an orbital lift";
    if(studies_computer(g)<0)return "Power a research mainframe";
    if(!g->s.p.convoy.running)return "Start the queue to order supplies";
    return NULL;
}

bool yard_allow_outposts(Game *g,int count){
    Progress *p=&g->s.p;
    if((unsigned)count>YARD_OUTPOSTS||p->convoy.running||!convoy_total(g)||
       !(p->yard.mode&YARD_ORE)||!port_open(g))return false;
    p->yard.outposts=count;
    return true;
}
int yard_stranded(const Game *g){
    const Progress *p=&g->s.p;
    for(int i=0;i<MAX_MARKS;i++){
        if((p->yard.ore_marks&(1<<i))&&g->wing_status[i]==W_RANGE&&p->wing_step[i]&&
           p->wing_lot[i]>0&&p->wings[i].drones&&!p->wings[i].hold&&!p->wings[i].cargo)return i;
    }
    return -1;
}

// Use the same landing rules, cargo, plans and drive time as a manual
// delivery. Never move a waypoint or bypass a depot that needs power.
static void extend_route(Game *g,int i){
    Progress *p=&g->s.p;
    char *s=g->yard_ore;
    size_t n=sizeof g->yard_ore;
    Pos sector;
    int site=wing_destination(g,i,&sector);
    if(site<0){snprintf(s,n,"Crew %02d   /   Change direction at the survey boundary",i+1);return;}
    Point q=belt_site(g->w.seed,site,sector);
    int dock=depot_for_site(g,q);
    if(dock>=0){
        snprintf(s,n,"Crew %02d   /   %s",i+1,depot_powered(g,&g->s.buildings[dock])?
            "Waiting for the next flight":"Restore depot power along the route");
        return;
    }
    if(!p->yard.outposts){
        snprintf(s,n,"Crew %02d   /   %s %lld needs a depot. Pause > Auto supply > Outposts",
                 i+1,asteroids[site].name,(long long)sector);
        return;
    }
    if(p->transport_cooldown){snprintf(s,n,"Crew %02d   /   Recharging the fold drive",i+1);return;}
    if(surplus_packs(g)<3){
        snprintf(s,n,"Crew %02d   /   Need two spare packs for delivery and one to move",i+1);
        return;
    }
    DropPlan plan;
    drop_plan(g,(DropOrder){.site=site,.first=sector,.second=-1,.count=1,.stride=1},&plan);
    if(plan.blocked){
        snprintf(s,n,"Crew %02d   /   %s",i+1,plan.blocked);
        return;
    }
    SupplyBill committed;
    supply_bill(g,&committed);
    for(int id=1;id<ITEM_COUNT;id++)if(plan.cost[id]){
        int required=plan.cost[id]+committed.need[id]+(id==P_DRONE?plan.drones:0);
        int missing=required-automation_stock(g,id);
        if(missing>0){
            snprintf(s,n,"Outpost for crew %02d   /   Need %d more %s",i+1,missing,name_of(id));
            return;
        }
    }
    const char *why=send_drop(g,&plan);
    if(why){snprintf(s,n,"Crew %02d   /   %s",i+1,why);return;}
    --p->yard.outposts;
    snprintf(s,n,"Building at %s %lld   /   %d more outposts allowed",
             asteroids[site].name,(long long)sector,p->yard.outposts);
}
static void ore_wave(Game *g){
    Progress *p=&g->s.p;
    YardSupply *y=&p->yard;
    char *msg=g->yard_ore;
    size_t cap=sizeof g->yard_ore;
    if(y->ore_marks){
        int stranded=yard_stranded(g);
        if(stranded>=0){extend_route(g,stranded);return;}
        int crews=0,n=0,blocked=-1;
        for(int i=0;i<MAX_MARKS;i++)if(y->ore_marks&(1<<i)){
            crews++;
            n+=p->wing_lot[i];
            int s=g->wing_status[i];
            if(s==W_EMPTY||s==W_RANGE||s==W_FUEL||s==W_PORT||s==W_POWER||s==W_PAUSED||s==W_FULL)blocked=i;
        }
        if(blocked>=0)snprintf(msg,cap,"Crew %02d   /   %s   /   Check Routes",blocked+1,wing_states[g->wing_status[blocked]]);
        else snprintf(msg,cap,"%d crew%s   /   %d ore left to deliver",crews,crews==1?"":"s",n);
        return;
    }
    // One group at a time. Recheck both ship proof and incoming material
    // after the last crew docks. A blocked ship leaves the next one eligible.
    const char *first=NULL;
    int stalled=0,relay=convoy_relay(g);
    // Relay ingredients may consume the same ores as the final delivery.
    // Secure their inputs before committing to the final asteroid quantities.
    if(relay>=0&&(y->mode&YARD_INPUTS)){
        SupplyBill parts;
        if(manifest_bill(g,MAN_HELIOS,relay,&parts))
            for(int j=0;j<parts.count;j++)if(shortfall(g,&parts,parts.ids[j])){
                snprintf(msg,cap,"Preparing parts before the %s ore run",lands[relay].name);
                return;
            }
    }
    for(int j=0;j<SHIP_TYPES;j++){
        int t=(p->convoy.next+j)%SHIP_TYPES;
        if(relay>=0?t!=relay:(!p->convoy.left[t]||p->port.flight==t+1||ship_loaded(g,t)))continue;
        MiningPlan plan;
        yard_plan(g,t,yard_crews(g),yard_size(g),y->west?-1:1,refinery_order(g)>=0,relay>=0,&plan);
        if(!stalled)stalled=plan.stalled;
        if(plan.blocked&&!plan.shortfall[0]&&!plan.shortfall[1]&&!plan.count)continue;
        const char *why=plan.blocked?plan.blocked:send_mining_plan(g,&plan);
        if(why){if(!first)first=why;continue;}
        for(int i=0;i<plan.count;i++)y->ore_marks|=1<<plan.runs[i].mark;
        y->groups++;
        snprintf(msg,cap,"%s   /   %d drones sent",ships[t].name,plan.assigned);
        return;
    }
    if(stalled)snprintf(msg,cap,"Ore held at depot %d   /   Check power or J > Drones > Fuel",stalled);
    else snprintf(msg,cap,"%s",first?first:"Ore stored, loaded or assigned");
}
void yard_tick(Game *g){
    const Progress *p=&g->s.p;
    if(!p->convoy.running||!p->yard.mode||p->elapsed%6!=3||yard_block(g))return;
    if(p->yard.mode&YARD_PARTS)yard_parts_tick(g);
    if((p->yard.mode&YARD_ORE)&&p->elapsed%30==15)ore_wave(g);
}
