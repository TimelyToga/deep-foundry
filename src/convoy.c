#include "convoy.h"

int convoy_limit(const Game *g,int t){
    if(t<0||t>=SHIP_TYPES)return 0;
    const Starport *yard=&g->s.p.port;
    return bound(SHIP_LIMIT-yard->commissioned[t]-(yard->flight==t+1),0,CONVOY_MAX);
}
int convoy_total(const Game *g){
    int sum=0;
    for(int t=0;t<SHIP_TYPES;t++)sum+=g->s.p.convoy.left[t];
    return sum;
}
bool convoy_valid(const Game *g){
    const Convoy *q=&g->s.p.convoy;
    if((unsigned)q->next>=SHIP_TYPES||(unsigned)q->running>1)return false;
    for(int t=0;t<SHIP_TYPES;t++)if(q->left[t]<0||q->left[t]>convoy_limit(g,t))return false;
    if(!convoy_total(g))return !q->running;
    if(q->running&&g->s.p.port.active&&!q->left[g->s.p.port.active-1])return false;
    return port_open(g);
}
bool convoy_set(Game *g,int t,int n){
    Convoy *q=&g->s.p.convoy;
    if(!port_open(g)||q->running||t<0||t>=SHIP_TYPES||n<0||n>convoy_limit(g,t))return false;
    q->left[t]=n;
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
    if(next_ship(g,true)>=0){
        if(!automation_stock(g,P_BATTERY))return "Need a pack above reserve";
        if(!g->placed[B_ELEVATOR])return "Rebuild an orbital lift";
        if(!g->lift_watts)return "Connect a lift to a depot";
        if(convoy_lift(g)<0)return "Charge a powered lift";
        return "Ready to launch";
    }
    if(p->port.active){
        if(!g->port_capacity)return "Connect a depot";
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
