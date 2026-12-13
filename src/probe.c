#include "probe.h"
#include "belt_world.h"
#include "relay.h"
#include "sound.h"
#include <assert.h>

enum { SEARCH=7, SAMPLE=128, LEG=512, OIL=32 };
static const int modules[]={B_DEPOT,B_GENERATOR};

static bool same(Point a,Point b){return a.x==b.x&&a.y==b.y;}

static const char *origin(Game *g,ProbePlan *q){
    if(g->power_dirty)return "Resume to update depot power.";
    double best=INFINITY;
    for(int i=0;i<g->s.used;i++){
        Building *b=&g->s.buildings[i];
        if(b->kind!=B_DEPOT||b->y<=BELT_BOTTOM||!depot_powered(g,b))continue;
        double d=hypot(b->x+8-q->pin.x,b->y+8-q->pin.y);
        if(d<best){best=d;q->origin=(Point){b->x,b->y};}
    }
    if(!isfinite(best))return "Power a depot on the planet first.";
    return best>PROBE_RANGE?"Move the pin within 2048 cells of a powered depot.":NULL;
}

// Limit cold reads even if late research lets crews scan huge regions.
static bool deposit(Game *g,const ProbePlan *q){
    int r=min_i(SAMPLE,wing_radius(g,q->mark));
    Point p=q->pin;
    for(Pos y=p.y-r;y<p.y+r;y++)for(Pos x=p.x-r;x<p.x+r;){
        Chunk *c=at(&g->w,x,y);
        if(!c)return false;
        int n=min_i((int)(p.x+r-x),CH-mod(x,CH));
        Cell *row=c->c+index_in(x,y);
        for(int j=0;j<n;j++){
            Id id=row[j].id;
            if(id==q->raw||(q->raw==M_COAL&&id==M_COAL_SEAM))return true;
        }
        x+=n;
    }
    return false;
}

// Protected room includes the empty space around the artwork and tank.
static bool protected_site(Game *g,Point p){
    Robot *b=&g->s.bot;
    if(fabs(p.x+TILE-b->x)<TILE+8&&fabs(p.y+8-b->y+10)<20)return true;
    Pos sector=div_floor(p.x+TILE+SECTOR/2,SECTOR);
    for(int k=0;k<TIERS;k++){
        Point r=relay_site(g->w.seed,k,sector);
        if(llabs(p.x+TILE-r.x)<TILE+(k?73:92)&&
           llabs(p.y+8-r.y+29)<8+(k?50:145))return true;
    }
    return false;
}

// Only excavate common terrain. Leave ore, structures and fluids alone.
static bool rock(Id id){
    switch(id){
    case M_STONE:case M_LIME_ROCK:case M_SANDSTONE:case M_SHALE:case M_GNEISS:
    case M_MARBLE:case M_GRANITE:case M_BASALT:case M_OBSIDIAN:case M_GLIMMER:
    case M_DEEPSTONE:case M_CORESTONE:case M_RIFTSTONE:case M_SOIL:return true;
    default:return false;
    }
}

static bool pad(Game *g,ProbePlan *q,Point p){
    if(p.y<0||protected_site(g,p))return false;
    q->cells=0;
    memset(q->recovered,0,sizeof q->recovered);
    for(int i=0;i<COUNT(modules);i++){
        Pos x=p.x+i*TILE;
        Chunk *c=at(&g->w,x,p.y);
        if(!c)return false;
        Cell *site=c->c+index_in(x,p.y);
        // A tile is aligned and entirely inside a single chunk.
        for(int y=0;y<TILE;y++)for(int j=0;j<TILE;j++){
            Id id=site[y*CH+j].id;
            if(!id)continue;
            if(!rock(id)||id==q->raw||!diggable(id,rank_of(g)))return false;
            q->recovered[id]++;q->cells++;
        }
        bool cut;
        if(check_plan_site(g,modules[i],x,p.y,true,&cut))return false;
    }
    return q->cells>0;
}

// Trace a straight route out of the sender's casing. The delivery can cross
// drillable ground without harvesting it, but cannot cross a harder seam.
static bool route(Game *g,Point from,Point to){
    int x=(int)(to.x-from.x),y=(int)(to.y-from.y);
    int n=max_i(abs(x),abs(y));
    for(int i=8;i<n;i++){
        Pos px=from.x+8+x*i/n,py=from.y+8+y*i/n;
        if(snap(px)==from.x&&snap(py)==from.y)continue;
        Chunk *c=at(&g->w,px,py);
        if(!c)return false;
        Id id=c->c[index_in(px,py)].id;
        if(id&&!diggable(id,rank_of(g)))return false;
    }
    return true;
}

static const char *locate(Game *g,ProbePlan *q){
    for(int r=0;r<=SEARCH;r++)for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++){
        if(max_i(abs(i),abs(j))!=r)continue;
        Point p={snap(q->pin.x)+i*TILE,snap(q->pin.y)+j*TILE};
        int d=(int)ceil(hypot(p.x-q->origin.x,p.y-q->origin.y));
        if(d>PROBE_RANGE||!pad(g,q,p))continue;
        q->located=true;
        q->depot=p;q->generator=(Point){p.x+TILE,p.y};
        if(!route(g,q->origin,p))continue;
        q->distance=d;q->routed=true;
        return NULL;
    }
    q->cells=0;
    memset(q->recovered,0,sizeof q->recovered);
    return q->located?"No clear drill route from the nearest depot.":"No safe rock site near this pin.";
}

static const char *invoice(Game *g,ProbePlan *q){
    for(int i=0;i<COUNT(modules);i++){
        const Machine *m=&machines[modules[i]];
        for(int j=0;j<COUNT(m->cost);j++){
            Stack s=m->cost[j];
            if(s.id)q->cost[s.id]+=s.n;
        }
    }
    q->packs=1+(q->distance+LEG-1)/LEG;
    q->oil=OIL;
    q->cooldown=90*q->packs;
    q->cost[P_BATTERY]+=q->packs;
    q->cost[P_DRONE]++;
    q->cost[M_OIL]+=q->oil;

    int slots=MAX_BUILDINGS-g->s.used;
    for(int i=g->free_hint;i<g->s.used&&slots<2;i++)slots+=!g->s.buildings[i].kind;
    if(slots<2)return "Need two free machine slots.";
    if(g->s.p.transport_cooldown)return "Wait for the drive to recharge.";
    for(Id id=1;id<ITEM_COUNT;id++)if(q->cost[id]>automation_stock(g,id)){
        q->missing=id;
        return id==P_BATTERY?"Need more cell packs above reserve.":"Collect the missing supplies first.";
    }
    for(Id id=1;id<MAT_COUNT;id++)if(q->recovered[id]&&q->recovered[id]>free_space(g,id))
        return "Make pack space for the excavated rock.";
    return NULL;
}

void probe_plan(Game *g,int mark,Id raw,ProbePlan *q){
    *q=(ProbePlan){.mark=mark,.raw=raw};
    if(!g->s.p.tech[T_DRONES]||!g->s.p.tech[T_ORGANIC])
        q->blocked="Research Remote construction and Coal and crude.";
    else if(!ground_region(g,mark)||g->s.marks[mark].y<0)
        q->blocked="Choose an underground mining region.";
    else if(!wing_material(g,raw))q->blocked="Choose a resource within drill grade.";
    else{
        Mark m=g->s.marks[mark];
        q->pin=(Point){m.x,m.y};
        q->blocked=origin(g,q);
        if(!q->blocked&&!deposit(g,q))q->blocked="No matching deposit near the pin in this region.";
        if(!q->blocked)q->blocked=locate(g,q);
        if(!q->blocked)q->blocked=invoice(g,q);
        if(g->w.io_error)q->blocked="Could not read the site.";
    }
}

const char *send_probe(Game *g,const ProbePlan *review){
    if(!review||review->blocked||!review->routed)return "Review the station first.";
    ProbePlan q;
    probe_plan(g,review->mark,review->raw,&q);
    if(q.blocked)return q.blocked;
    if(!same(q.pin,review->pin)||!same(q.origin,review->origin)||!same(q.depot,review->depot)||
       !same(q.generator,review->generator)||q.distance!=review->distance||q.packs!=review->packs||
       q.oil!=review->oil||q.cooldown!=review->cooldown||q.cells!=review->cells||
       memcmp(q.cost,review->cost,sizeof q.cost)||memcmp(q.recovered,review->recovered,sizeof q.recovered))
        return "Station or invoice changed. Review again.";

    // Both sites passed check_plan_site, both pages are resident, and the
    // slot and parts checks cover both machines together. No tick interleaves
    // these writes. place pays the catalog prices and indexes real machines.
    rect_cells(&g->w,q.depot.x,q.depot.y,2*TILE,TILE,M_AIR);
    Building *depot=place(g,B_DEPOT,q.depot.x,q.depot.y,0,false);
    Building *generator=place(g,B_GENERATOR,q.generator.x,q.generator.y,0,false);
    assert(depot&&generator);
    (void)depot;
    int loaded=stock_add(generator,M_OIL,q.oil);
    assert(loaded==q.oil);
    (void)loaded;
    Progress *p=&g->s.p;
    p->amount[P_BATTERY]-=q.packs;
    p->amount[P_DRONE]--;
    p->amount[M_OIL]-=q.oil;
    p->transport_cooldown=q.cooldown;
    for(Id id=1;id<MAT_COUNT;id++)if(q.recovered[id]){
        gain(g,id,q.recovered[id]);
        p->harvested[id]+=q.recovered[id];
    }
    chime(g,SND_BUILD);
    notice(g,0x82e4d5,"Mining station installed   /   %d oil   /   %d packs spent",q.oil,q.packs);
    return NULL;
}
