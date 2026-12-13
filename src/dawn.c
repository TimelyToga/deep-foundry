#include "dawn.h"
#include "sound.h"

// A hull opens its matching voyage. The colony is a separate investment.
// The chamber runs on cells in the world. The depot bills the local grid.
const DawnSite dawn_sites[LAND_COUNT]={
    [PELAGOS]={"The hollow sea","The reef grew around an air pocket. Its last polyps still remember the tide.",
        "Twice as many factory shipments per cell pack.",
        4096,600,12,{{P_FILTER,96},{P_PUMP,32},{P_SHIELD,12}}},
    [NIX]={"The inverted city","At the bottom of the city, a clock waits for eight drops of frozen light.",
        "Mining drones scan and fly at twice their normal speed.",
        6144,900,18,{{P_CONDENSATE,64},{P_CUBE,16},{P_SUPERCONDUCTOR,64}}},
    [VIRIDIA]={"The buried moon","The trees once carried a whole observatory. Raise the next canopy above its ruins.",
        "Double jet endurance and jumps per pack. Fold again after one second.",
        8192,1200,24,{{P_LATTICE,96},{P_MATRIX,32},{P_SPOOL,16}}},
    [PYRA]={"The sunken forge","Four old conduits lead to the caldera. Cast the missing contact and give them a sun.",
        "Twice as many drones per mine. Up to 4,096 with all resonators.",
        10240,1600,30,{{P_FUSION,48},{P_ANCHOR,16},{P_SINGULARITY,8}}}
};
_Static_assert((int)LAND_COUNT==(int)SHIP_TYPES,"one service per world");

bool dawn_open(const Game *g,int k){
    const Progress *p=&g->s.p;
    return (unsigned)k<LAND_COUNT&&g->w.terrain==PLANET&&
        (p->sandbox||(port_open(g)&&p->port.commissioned[k]>p->dawn.system));
}
static int grade(const Game *g){return min_i(8,g->s.p.dawn.system);}
int dawn_seconds(const Game *g,int k){return dawn_sites[k].seconds+2*grade(g);}
int dawn_watts(const Game *g,int k){return dawn_sites[k].watts*(4+grade(g))/4;}
void dawn_bill(const Game *g,int k,Stack bill[4]){
    const DawnSite *d=&dawn_sites[k];
    bill[0]=(Stack){mined(lands[k].ore),d->ore*(8+grade(g))/8};
    for(int i=0;i<3;i++){
        bill[i+1]=d->parts[i];
        bill[i+1].n= bill[i+1].n*(4+grade(g))/4;
    }
}
bool dawn_valid(const Game *g){
    const Progress *p=&g->s.p;
    const Dawn *d=&p->dawn;
    if((unsigned)d->system>=DAWN_LIMIT||(unsigned)d->active>LAND_COUNT||
       (unsigned)d->primed>DAWN_ALL||(d->paid&~d->primed)||(d->restored&~d->paid))return false;
    if(d->active&&!d->left[d->active-1])return false;
    for(int k=0;k<LAND_COUNT;k++){
        int bit=1<<k;
        if(((d->primed&bit)||d->cuts[k]||d->system)&&(!port_open(g)||g->w.terrain!=PLANET))return false;
        if(p->port.commissioned[k]<d->system+!!(d->primed&bit))return false;
        if((unsigned)d->left[k]>(unsigned)dawn_seconds(g,k)*3000)return false;
        if((d->left[k]!=0)!=!!((d->paid&~d->restored)&bit))return false;
    }
    return true;
}
static Point landing(const Game *g,int k){
    return land_site(g->w.seed,k,g->s.p.dawn.system);
}
bool dawn_near(const Game *g,int k){
    if(!dawn_open(g,k))return false;
    Point q=landing(g,k);
    return hypot(g->s.bot.x-q.x,g->s.bot.y-q.y)<=192;
}
bool dawn_return(Game *g,int k,int system){
    if((unsigned)k>=LAND_COUNT||g->w.terrain!=PLANET||system<0)return false;
    if(!g->s.p.sandbox){
        if(!port_open(g)||system>g->s.p.dawn.system||g->s.p.port.commissioned[k]<=system)return false;
    }
    Point q=land_site(g->w.seed,k,system);
    return travel(g,q.x,q.y);
}
bool dawn_land(Game *g,int k){
    return dawn_return(g,k,g->s.p.dawn.system);
}
const char *dawn_feed(Game *g,int k,int r){
    if(!dawn_near(g,k))return "Stand near the landing pad";
    if(!g->s.p.sandbox&&(g->s.p.dawn.primed&(1<<k)))return "Sample recorded";
    const char *msg=nursery_feed(g,k,landing(g,k),r);
    if(!msg)chime(g,SND_BUILD);
    return msg;
}
void dawn_extract(Game *g,Pos x,Pos y,Cell raw){
    if(!port_open(g)||g->w.terrain!=PLANET||raw.age==REDEPOSITED_ORE)return;
    int k=land_at(g->w.seed,x,y,NULL);
    if(k<0||raw.id!=lands[k].ore)return;
    uint64_t *n=&g->s.p.dawn.cuts[k];
    if(*n<UINT64_MAX)++*n;
}
static bool in_range(const Game *g,int j,Point q){
    if(j<0||j>=g->s.used)return false;
    const Building *b=&g->s.buildings[j];
    if(b->kind!=B_DEPOT||b->ghost||b->disabled)return false;
    return hypot(b->x+8-q.x,b->y+8-q.y)<=DAWN_REACH;
}
int dawn_depot(const Game *g,int k){
    if(!dawn_open(g,k)||!g->placed[B_DEPOT])return -1;
    Point q=landing(g,k);
    int best=-1,score=-1;
    for(int j=0;j<g->s.used;j++){
        if(!in_range(g,j,q))continue;
        const Building *b=&g->s.buildings[j];
        int power=b->network?b->fraction+1:0;
        if(power>score){best=j;score=power;}
        if(score==101)break;
    }
    return best;
}
const char *dawn_block(Game *g,int k){
    Progress *p=&g->s.p;
    Dawn *d=&p->dawn;
    if(p->sandbox)return "Expedition project";
    if(!dawn_open(g,k))return "Commission the matching ship";
    int bit=1<<k;
    if(d->restored&bit)return "World restored";
    if(d->active)return "One world can draw power at a time";
    if(!(d->primed&bit))return "Complete the habitat experiment";
    if(!(d->paid&bit)){
        Stack bill[4];dawn_bill(g,k,bill);
        if(d->cuts[k]<(uint64_t)bill[0].n)return "Mine the ore with bores or drones";
        if(!afford(g,bill,4,1))return "Gather all four cargo stacks";
    }
    if(dawn_depot(g,k)<0)return "Build a depot within 320 cells of the landing pad";
    return NULL;
}
bool dawn_start(Game *g,int k){
    if(dawn_block(g,k))return false;
    Progress *p=&g->s.p;
    Dawn *d=&p->dawn;
    if(!(d->paid&(1<<k))){
        Stack bill[4];dawn_bill(g,k,bill);
        pay(g,bill,4,1);
        d->cuts[k]-=bill[0].n;
        for(int i=0;i<4;i++)p->cargo_sent+=bill[i].n;
        d->paid|=1<<k;
        d->left[k]=3000*dawn_seconds(g,k);
    }
    d->active=k+1;
    g->dawn_depot=dawn_depot(g,k);
    chime(g,SND_WARP);
    return true;
}
void dawn_pause(Game *g){
    g->s.p.dawn.active=0;
    g->dawn_depot=-1;
}
bool dawn_next(Game *g){
    Dawn *d=&g->s.p.dawn;
    if(d->restored!=DAWN_ALL||d->system>=DAWN_LIMIT-1||!port_open(g))return false;
    d->system++;
    d->paid=d->primed=d->restored=0;
    chime(g,SND_WARP);
    notice(g,0xffca7d,"System %d charted. All upgrades retained.",d->system+1);
    return true;
}
// No work on a tick unless this exact grid accepted the load. Power is
// measured in hundredths of a powered tick, as for the orbital shipyard.
void dawn_power(Game *g){
    int k=g->s.p.dawn.active-1;
    if(k<0)return;
    Point q=landing(g,k);
    int j=g->dawn_depot;
    if(!in_range(g,j,q)){
        j=g->dawn_depot=dawn_depot(g,k);
        if(j<0)return;
    }
    const Building *b=&g->s.buildings[j];
    if(!b->network||!b->fraction){g->dawn_depot=-1;return;}
    g->networks[b->network].demand+=dawn_watts(g,k);
}
static void sample(Game *g){
    Dawn *d=&g->s.p.dawn;
    const Robot *b=&g->s.bot;
    if(g->w.tick%3||b->y<LAND_TOP||b->y>=LAND_BOTTOM||!port_open(g))return;
    int k=land_at(g->w.seed,(Pos)b->x,(Pos)b->y,NULL);
    if(k<0||(d->primed&(1<<k))||!dawn_near(g,k))return;
    Point q=landing(g,k);
    if(!nursery_sample(g,k,q,NULL))return;
    d->primed|=1<<k;
    notice(g,lands[k].tint,"%s   /   Sample recorded. Supply the depot in Worlds.",nurseries[k].name);
    chime(g,SND_UNLOCK);
    burst(&g->w,q.x+84,q.y-87,12,lands[k].tint);
}
void dawn_tick(Game *g){
    sample(g);
    Dawn *d=&g->s.p.dawn;
    int k=d->active-1,j=g->dawn_depot;
    if(k<0||!in_range(g,j,landing(g,k)))return;
    const Building *b=&g->s.buildings[j];
    if(!b->network||!b->fraction){
        if(!(g->w.tick%15))g->dawn_depot=dawn_depot(g,k);
        return;
    }
    d->left[k]=max_i(0,d->left[k]-b->fraction);
    if(d->left[k])return;
    d->restored|=1<<k;
    dawn_pause(g);
    bool lit=d->restored==DAWN_ALL;
    if(lit)notice(g,0xffce87,d->system==0?"System %d   /   A new sun rises. Open Orbit to build Helios.":
        d->system<9?"System %d   /   A new sun rises over Nacre. Solar output increased.":
        "System %d   /   Another star is lit. Solar collection is at capacity.",d->system+1);
    else notice(g,lands[k].tint,"%s restored   /   %s",lands[k].name,d->system?"Signal locked":dawn_sites[k].reward);
    chime(g,lit?SND_WIN:SND_UNLOCK);
    burst(&g->w,b->x+8,b->y,24,lands[k].tint);
}
