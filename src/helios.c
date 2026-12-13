#include "helios.h"
#include "convoy.h"
#include "drones.h"
#include "sound.h"

bool relay_open(const Game *g,int k){
    return (unsigned)k<SHIP_TYPES&&port_open(g)&&dawn_stars(g)>0&&ship_rank(g,k)>=2;
}

bool helios_valid(const Game *g){
    const Helios *h=&g->s.p.helios;
    if((unsigned)h->paid>DAWN_ALL||(unsigned)h->running>1||
       (unsigned)h->work>HELIOS_WORK||(unsigned)h->overdrive>1||
       (unsigned)h->credit>=HELIOS_BATCHES)return false;
    if((h->work||h->running)&&h->paid!=DAWN_ALL)return false;
    if(helios_on(g)?h->running:(h->overdrive||h->credit||h->batches))return false;
    if((h->batches+h->credit)%HELIOS_BATCHES)return false;
    for(int k=0;k<SHIP_TYPES;k++)
        if((unsigned)h->depot[k]>MAX_BUILDINGS||
           ((h->paid&(1<<k))&&!relay_open(g,k)))return false;
    return true;
}

void relay_bill(int k,Stack bill[4]){
    for(int j=0;j<2;j++)bill[j]=(Stack){asteroids[ships[k].site[j]].ore,HELIOS_ORE};
    bill[2]=(Stack){P_ANCHOR,16};
    bill[3]=(Stack){P_MATRIX,32};
}

const char *relay_block(Game *g,int k){
    if((unsigned)k>=SHIP_TYPES||!port_open(g))return "Complete the Crown";
    if(!dawn_stars(g))return "Restore the first four worlds";
    if(g->s.p.helios.paid&(1<<k))return "Relay installed";
    if(!relay_open(g,k))return "Commission the matching rank 2 ship";
    if(ship_credit(g,k,0)<HELIOS_ORE||ship_credit(g,k,1)<HELIOS_ORE)
        return "Mine both ores in the asteroid belt";
    Stack bill[4];relay_bill(k,bill);
    if(!afford(g,bill,4,1))return "Gather the four cargo stacks";
    return NULL;
}

bool install_relay(Game *g,int k){
    const char *why=relay_block(g,k);
    if(why){notice(g,0xffce87,"%s",why);return false;}
    Stack bill[4];relay_bill(k,bill);
    pay(g,bill,4,1);
    // ship_credit subtracts the same cut requirement from future hulls.
    g->s.p.helios.paid|=1<<k;
    convoy_installed(g,k);
    notice(g,lands[k].tint,"%s   /   Helios relay installed",lands[k].name);
    chime(g,SND_UNLOCK);
    return true;
}

static bool connected(const Game *g,int idx,Point q){
    if(idx<0||idx>=g->s.used)return false;
    const Building *b=&g->s.buildings[idx];
    if(b->kind!=B_DEPOT||b->ghost||b->disabled||b->status==PAUSED||b->network<=0||
       b->network>g->network_count)return false;
    Pos x=b->x+8-q.x,y=b->y+8-q.y;
    return llabs(x)<=DAWN_REACH&&llabs(y)<=DAWN_REACH&&x*x+y*y<=DAWN_REACH*DAWN_REACH;
}

int helios_depot(const Game *g,int k){
    if((unsigned)k>=SHIP_TYPES||!g->placed[B_DEPOT])return -1;
    Point q=land_site(g->w.seed,k,0);
    int best=-1,score=-1;
    for(int j=0;j<g->s.used;j++){
        if(!connected(g,j,q))continue;
        const Building *b=&g->s.buildings[j];
        const Network *n=&g->networks[b->network];
        // Prefer a live grid with enough capacity for the relay. When
        // reconsidering a running grid, count the load it already supplies.
        int active=g->s.p.helios.depot[k]-1;
        bool serving=g->s.p.helios.running&&connected(g,active,q)&&
            g->s.buildings[active].network==b->network;
        int available=serving?HELIOS_WATTS-n->deficit:n->rated-n->demand;
        int quality=(n->energized?HELIOS_WATTS+1:0)+bound(available,0,HELIOS_WATTS);
        if(quality>score){score=quality;best=j;}
        if(score==HELIOS_WATTS*2+1)break;
    }
    return best;
}

const char *helios_start(Game *g){
    Helios *h=&g->s.p.helios;
    if(h->running||helios_on(g))return "The ring has already started.";
    if(h->paid!=DAWN_ALL)return "Install all four relays.";
    if(g->power_dirty)return "Resume to update the grid.";
    for(int k=0;k<SHIP_TYPES;k++){
        int i=helios_depot(g,k);
        if(i<0)return "Connect a depot at each original colony.";
        g->s.p.helios.depot[k]=i+1;
    }
    h->running=1;
    return NULL;
}

// Charge each colony on the grid that actually serves its depot. Recheck
// before adding any load, so a missing station stalls all four together.
void helios_power(Game *g){
    for(int k=0;k<SHIP_TYPES;k++){
        Point q=land_site(g->w.seed,k,0);
        int j=g->s.p.helios.depot[k]-1;
        if(!connected(g,j,q)){
            j=helios_depot(g,k);
            g->s.p.helios.depot[k]=j+1;
            if(j<0){
                g->s.p.helios.running=0;
                notice(g,0xffce87,"Helios paused   /   Reconnect %s",lands[k].name);
                return;
            }
        }
    }
    for(int k=0;k<SHIP_TYPES;k++){
        int net=g->s.buildings[g->s.p.helios.depot[k]-1].network;
        g->networks[net].demand+=HELIOS_WATTS;
    }
}

void helios_tick(Game *g){
    Helios *h=&g->s.p.helios;
    if(!h->running)return;
    int power=100;
    for(int k=0;k<SHIP_TYPES;k++){
        int i=g->s.p.helios.depot[k]-1;
        if(i<0||i>=g->s.used){h->running=0;return;}
        int fraction=g->s.buildings[i].fraction;
        power=min_i(power,fraction);
        if(fraction<100&&!(g->w.tick%60))g->s.p.helios.depot[k]=helios_depot(g,k)+1;
    }
    h->work=min_i(HELIOS_WORK,h->work+power);
    if(!helios_on(g))return;
    h->running=0;
    notice(g,0xffd597,"Helios online   /   Return to Nacre to see the ring");
    chime(g,SND_WIN);
}

int forge_limit(const Game *g){
    return helios_on(g)?max_i(0,ship_rank(g,FORGE)-1):0;
}

bool forge_available(const Game *g){
    const Helios *h=&g->s.p.helios;
    return h->overdrive&&helios_on(g)&&(h->credit||surplus_packs(g)>0);
}

// Called only when a full additional batch was possible. Never charge a
// stationary line, a blocked output, a handcraft or a starved workstation.
void forge_spend(Game *g){
    Helios *h=&g->s.p.helios;
    if(!h->credit){
        g->s.p.amount[P_BATTERY]--;
        h->credit=HELIOS_BATCHES;
    }
    h->credit--;
    h->batches++;
}
