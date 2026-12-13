#include "convoy.h"
#include "sound.h"

// The ships carry two distinct ore types and two finished components.
// Each asteroid supplies only one class. Old extra cuts count, but each cut
// can certify cargo only once, no matter how often a crew is reassigned.
const Ship ships[SHIP_TYPES]={
    [CARRIER]={"Freight carrier","Each rank adds a depot's base unloading rate and another copy of your storage capacity.",
        {0,2},{{P_FRAME,48},{P_MOTOR,64}},0x64e8bc},
    [PROSPECTOR]={"Deep prospector","Each rank increases drone search speed by 50% of base and extends every bore by 128 cells.",
        {1,3},{{P_ARRAY,16},{P_COOLANT,64}},0xf2b770},
    [SAILSHIP]={"Survey sailship","Each rank adds 131,072 cells of drone range and a further fold jump per cell pack.",
        {4,5},{{P_SAIL,48},{P_MATRIX,16}},0x82cdff},
    [FORGE]={"Stellar forge","Each rank adds a full base production rate to every powered and mechanical station.",
        {6,7},{{P_ANCHOR,8},{P_FUSION,24}},0xd7a4ff}
};
enum { FREIGHT_COST=3200, MAX_TRIPS=SHIP_LIMIT };
static int grade(const Game *g,int t){return min_i(SHIP_RANKS-1,ship_rank(g,t));}
int ship_serial(const Game *g){
    int n=0;
    for(int i=0;i<SHIP_TYPES;i++)n+=g->s.p.port.commissioned[i];
    return n;
}
int ship_watts(const Game *g,int t){return 2048*(grade(g,t)+1);}
// Lifts raise the instantaneous transfer limit. Every freight unit and
// assembly still costs the same amount of energy.
int ship_rate(const Game *g,int t){
    int base=ship_watts(g,t);
    return min_i(base*8,base+g->lift_watts);
}
int ship_seconds(const Game *g,int t){return 20+6*grade(g,t);}
int64_t ship_energy(const Game *g,int t){return (int64_t)ship_watts(g,t)*ship_seconds(g,t)*3000;}
void ship_bill(const Game *g,int t,Stack bill[4]){
    ship_quote(g,t,0,bill);
}
void ship_quote(const Game *g,int t,int ahead,Stack bill[4]){
    int rank=min_i(SHIP_RANKS-1,grade(g,t)+ahead);
    for(int j=0;j<2;j++){
        bill[j]=(Stack){asteroids[ships[t].site[j]].ore,(8192>>j)<<rank};
        bill[j+2]=ships[t].part[j];
        bill[j+2].n*=1+rank;
    }
}
static uint64_t certified(const Game *g,int t,int j){
    int n=g->s.p.port.commissioned[t],paid=min_i(n,SHIP_RANKS);
    uint64_t units=(1u<<paid)-1u+(uint64_t)(n-paid)*(1u<<(SHIP_RANKS-1));
    int ring=(g->s.p.helios.paid&(1<<t))?HELIOS_ORE:0;
    return crown[ships[t].site[j]].ore+units*(8192>>j)+g->s.p.port.cargo[t][j]+ring;
}
int ship_credit(const Game *g,int t,int j){
    uint64_t used=certified(g,t,j),cuts=g->s.p.belt_ore[ships[t].site[j]];
    return cuts>used?(int)fmin(cuts-used,INT_MAX):0;
}
int ship_unproven(const Game *g,int t,int j){
    Stack bill[4];ship_bill(g,t,bill);
    return max_i(0,bill[j].n-g->s.p.port.cargo[t][j]-ship_credit(g,t,j));
}
bool ship_loaded(const Game *g,int t){
    Stack bill[4];ship_bill(g,t,bill);
    for(int j=0;j<4;j++)if(g->s.p.port.cargo[t][j]<bill[j].n)return false;
    return true;
}
bool port_valid(const Game *g){
    const Starport *yard=&g->s.p.port;
    if(yard->active<0||yard->active>4||yard->flight<0||yard->flight>4||
       yard->launch_left<0||yard->launch_left>LAUNCH_TICKS||
       !!yard->flight!=!!yard->launch_left||(yard->flight&&yard->active))return false;
    bool used=yard->active||yard->flight;
    for(int t=0;t<SHIP_TYPES;t++){
        if(yard->commissioned[t]<0||yard->commissioned[t]>MAX_TRIPS||yard->freight[t]<0||
           yard->freight[t]>=FREIGHT_COST||yard->work[t]<0||yard->work[t]>ship_energy(g,t))return false;
        Stack bill[4];ship_bill(g,t,bill);
        for(int j=0;j<4;j++){
            int n=yard->cargo[t][j];
            if(n<0||n>bill[j].n)return false;
            if(n)used=true;
        }
        used|=yard->commissioned[t]||yard->freight[t]||yard->work[t];
        if(yard->work[t]&&!ship_loaded(g,t))return false;
        if((yard->flight==t+1||yard->active==t+1)&&yard->commissioned[t]>=MAX_TRIPS)return false;
        if(yard->flight==t+1&&yard->work[t]!=ship_energy(g,t))return false;
        if(yard->active==t+1&&yard->work[t]>=ship_energy(g,t))return false;
        if(port_open(g))for(int j=0;j<2;j++){
            if(certified(g,t,j)>g->s.p.belt_ore[ships[t].site[j]])return false;
        }
    }
    return !used||port_open(g);
}
bool ship_start(Game *g,int t){
    Starport *yard=&g->s.p.port;
    if(!port_open(g)||t<0||t>=4||yard->active||yard->flight||
       yard->work[t]>=ship_energy(g,t)||yard->commissioned[t]>=MAX_TRIPS)return false;
    if(g->s.p.convoy.running&&!g->s.p.convoy.left[t])return false;
    yard->active=t+1;
    if(!g->s.p.convoy.running)chime(g,SND_BUILD);
    return true;
}
void ship_pause(Game *g){
    g->s.p.convoy.running=0;
    ship_idle(g);
}
void ship_idle(Game *g){
    g->s.p.port.active=0;
    g->port_capacity=g->port_watts=0;
}
bool ship_launch(Game *g,int t){
    Starport *yard=&g->s.p.port;
    if(!port_open(g)||t<0||t>=4||yard->active||yard->flight||!ship_loaded(g,t)||
       yard->work[t]!=ship_energy(g,t)||yard->commissioned[t]>=MAX_TRIPS)return false;
    Convoy *q=&g->s.p.convoy;
    if(q->running){
        int lift=convoy_lift(g);
        if(!q->left[t]||lift<0||!automation_stock(g,P_BATTERY))return false;
        g->s.buildings[lift].progress=0;
        g->s.p.amount[P_BATTERY]--;
        g->shipping_packs++;
        q->left[t]--;
        q->next=(t+1)%SHIP_TYPES;
        if(!convoy_total(g))q->running=0;
    }
    yard->flight=t+1;yard->launch_left=LAUNCH_TICKS;
    q->left[t]=min_i(q->left[t],convoy_limit(g,t));
    if(!convoy_total(g))g->s.p.yard.mode=g->s.p.yard.outposts=0;
    chime(g,SND_WARP);
    return true;
}
static int available(Game *g,int t,int j,const Stack bill[4]){
    int remains=bill[j].n-g->s.p.port.cargo[t][j];
    int n=min_i(remains,automation_stock(g,bill[j].id));
    if(n&&j<2)n=min_i(n,ship_credit(g,t,j));
    return n;
}
bool ship_supplied(Game *g,int t){
    if(ship_loaded(g,t))return true;
    Stack bill[4];ship_bill(g,t,bill);
    for(int j=0;j<4;j++)if(available(g,t,j,bill))return true;
    return false;
}
// Each live depot contributes 256/512/1024/2048 W of capacity on its
// local grid. Divide the request proportionally before fuel and battery
// dispatch. A disconnected grid contributes no work.
void port_load(Game *g){
    int t=g->s.p.port.active-1;
    int capacity=0,grids=0;
    for(int k=1;k<=g->network_count;k++){
        capacity+=g->networks[k].port;
        grids+=g->networks[k].port>0;
    }
    g->port_capacity=capacity;
    Stack bill[4];ship_bill(g,t,bill);
    int n=0;
    for(int j=0;j<4;j++)n+=available(g,t,j,bill);
    int64_t required=n?(int64_t)n*FREIGHT_COST-g->s.p.port.freight[t]:
        ship_loaded(g,t)?ship_energy(g,t)-g->s.p.port.work[t]:0;
    int load=min_i(capacity,min_i(ship_rate(g,t),(int)((required+99)/100)));
    // The last grid gets any fractional watt after rounding. Rotate
    // through actual depot grids, including those idling between pulses.
    // A spent reactor can no longer claim the final watt indefinitely.
    if(!grids)return;
    int skip=(int)(g->s.p.elapsed%grids),first=1;
    while(skip){
        if(g->networks[first].port)skip--;
        first++;
    }
    int left=capacity;
    for(int i=0,k=first;i<g->network_count;i++,k=k==g->network_count?1:k+1){
        Network *net=&g->networks[k];
        int amount=net->port;
        if(!amount)continue;
        net->port=(int)((int64_t)amount*load/left);
        left-=amount;load-=net->port;
        net->demand+=net->port;
    }
}
static void arrive(Game *g,int t){
    Starport *yard=&g->s.p.port;
    ++yard->commissioned[t];
    memset(yard->cargo[t],0,sizeof yard->cargo[t]);
    yard->work[t]=0;yard->freight[t]=0;yard->flight=0;
    notice(g,ships[t].color,"%s %d arrived   /   Rank %d online",ships[t].name,yard->commissioned[t],ship_rank(g,t));
    chime(g,SND_WIN);
}
void port_tick(Game *g){
    Starport *yard=&g->s.p.port;
    if(yard->flight){
        if(!--yard->launch_left)arrive(g,yard->flight-1);
        return;
    }
    int t=yard->active-1;
    if(t<0)return;
    if(!g->s.used||!g->factory){
        g->port_capacity=g->port_watts=0;
        return;
    }
    int power=0;
    for(int k=1;k<=g->network_count;k++)power+=g->networks[k].port*g->networks[k].percent;
    g->port_watts=(power+50)/100;
    if(!power)return;
    if(!ship_loaded(g,t)){
        int energy=yard->freight[t]+power;
        int budget=energy/FREIGHT_COST;
        yard->freight[t]=energy%FREIGHT_COST;
        Stack bill[4];ship_bill(g,t,bill);
        for(int j=0;j<4&&budget;j++){
            int n=min_i(budget,available(g,t,j,bill));
            yard->cargo[t][j]+=n;g->s.p.amount[bill[j].id]-=n;
            g->s.p.cargo_sent+=n;budget-=n;
        }
    }else{
        yard->work[t]+=power;
        if(yard->work[t]>=ship_energy(g,t)){
            yard->work[t]=ship_energy(g,t);
            ship_idle(g);
            if(!g->s.p.convoy.running)notice(g,ships[t].color,"%s ready to launch   /   Open Orbit",ships[t].name);
            chime(g,SND_UNLOCK);
        }
    }
}
