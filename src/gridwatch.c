#include "gridwatch.h"
#include "crown.h"
#include "dawn.h"
#include "solar.h"

bool grid_ready(const Game *g){
    return g&&!g->power_dirty&&g->network_count>0&&g->network_count<=MAX_BUILDINGS;
}

// The engine rounds each panel independently. Group equal roofs and speeds
// once so a graph costs at most sixteen samples per point at any factory size.
int grid_solar(const Game *g,const GridWatch *q,uint32_t tick){
    float light=fmaxf(sky_daylight(tick),g->s.p.orbital[0]/16.f)*(1+installed(g,C_SUN))*dawn_solar(g);
    if(!q->arrays||light<=0)return 0;
    int watts=0;
    for(int l=0;l<4;l++)for(int i=0;i<4;i++){
        int n=q->panels[l][i];
        if(n)watts+=n*solar_output(&(Building){.level=l},light,i+1);
    }
    return watts;
}

static int strips(Game *g,const Building *b){
    if(b->y>64)return 0;
    if(b->counter)return bound(b->counter-1,0,SOLAR_STRIPS);
    // A new panel at night may have no reading. Never generate terrain to
    // draw a forecast. Unseen planetary roofs get no credit until sampled.
    if(g->w.terrain==PLANET)for(int d=TILE;d<=SOLAR_DEPTH;d+=TILE)
        if(!world_probe(&g->w,div_floor(b->x,CH),div_floor(b->y-d,CH)))return 0;
    return solar_clear(&g->w,b);
}

static int units(int64_t energy,int per){
    if(energy<=0)return 0;
    int64_t n=(energy+per-1)/per;
    return n>INT_MAX?INT_MAX:(int)n;
}

static int fuel_unit(const Game *g,int kind,Id id){
    return burn_time(kind,id)*machines[kind].watts*(1+installed(g,C_HEAT));
}

static bool accessible(Game *g,const Building *b){
    return unlocked(g,T_DRONES)||hypot(b->x+8-g->s.bot.x,b->y+16-g->s.bot.y)<=reach(g);
}

static bool online(const Building *b){
    return b->kind&&!b->disabled&&!b->ghost&&b->status!=PAUSED;
}

static void collect(Game *g,GridWatch *q,Building *b,int index){
    int priority=1;
    int k=b->kind;
    if(k==B_SOLAR){
        int clear=strips(g,b);
        if(clear)q->panels[b->level][clear-1]++;
        q->arrays++;
        q->generators++;
        q->shaded+=clear<SOLAR_STRIPS;
        priority=clear<SOLAR_STRIPS?5:2;
    }else if(k==B_BATTERY){
        q->banks++;
        q->charged+=b->energy;
        q->capacity+=bank_size(b);
    }else if(k==B_GEO){
        q->generators++;
        q->vents++;
    }else if(k==B_TURBINE||k==B_GENERATOR||k==B_REACTOR||k==B_FUSION){
        q->generators++;
        int rate=machines[k].watts*(1<<b->level);
        int64_t energy=b->fuel;
        for(int s=0;s<STOCK;s++){
            Stack stack=b->slots[s];
            if(stack.id&&(!b->filter||b->filter==stack.id))
                energy+=(int64_t)stack.n*fuel_unit(g,k,stack.id);
        }
        q->fuel_watts+=energy<rate?(int)energy:rate;
        q->energy+=energy<rate*GRID_NIGHT?energy:rate*GRID_NIGHT;
        if(k==B_TURBINE){
            q->turbines++;
            q->steam+=stock_count(b,M_STEAM);
            q->remote+=!accessible(g,b);
            priority=energy?4:6;
        }else priority=3;
    }
    if(priority>q->priority){
        q->priority=priority;
        q->focus=index;
    }
}

// Bound added energy separately for each turbine. A full-speed unit with
// enough steam for two nights cannot lend its second night's fuel to a peer.
static int allocate_steam(GridWatch *q,Building *b,int unit){
    int rate=machines[B_TURBINE].watts*(1<<b->level);
    int64_t headroom=(int64_t)rate*GRID_NIGHT-b->fuel-stock_count(b,M_STEAM)*unit;
    if(headroom<=0)return 0;
    int need=(int)(q->missing<headroom?q->missing:headroom);
    Building preview=*b;
    int n=stock_add(&preview,M_STEAM,units(need,unit));
    q->missing-=min_i(need,n*unit);
    q->extra_steam+=n;
    return n;
}

// One pass over all sites for each phase, independent of the grid count.
// With a selected grid, also build the exact transfer list for confirmation.
static void forecast(Game *g,GridWatch *out,int selected,int *delivery){
    int first=selected?selected:1,last=selected?selected:g->network_count;
    for(int j=first;j<=last;j++){
        const Network *net=&g->networks[j];
        out[j-first]=(GridWatch){.network=j,.focus=-1,.demand=net->demand,
            .generated=net->generated,.percent=net->percent,.deficit=net->deficit};
    }
    bool remote=false,turbines=false;
    for(int i=0;i<g->s.used;i++){
        Building *b=&g->s.buildings[i];
        if(b->network<first||b->network>last)continue;
        GridWatch *q=&out[b->network-first];
        if(q->focus<0)q->focus=i;
        if(!online(b))continue;
        collect(g,q,b,i);
        remote|=q->remote>0;
        turbines|=q->turbines>0;
    }
    int unit=fuel_unit(g,B_TURBINE,M_STEAM);
    int bank=bank_size(&(Building){.kind=B_BATTERY});
    for(int j=first;j<=last;j++){
        GridWatch *q=&out[j-first];
        if(q->arrays){
            q->solar=grid_solar(g,q,g->w.tick);
            q->night_solar=grid_solar(g,q,GRID_CYCLE/2);
        }
        q->energy+=q->charged;
        q->missing=(int64_t)(q->demand-q->night_solar)*GRID_NIGHT-q->energy;
        q->night_deficit=units(q->missing,GRID_NIGHT);
        q->extra_banks=units(q->missing,bank);
    }
    // Prefer reachable turbines, then count units the player can load by
    // moving closer. Only the former qualify for a transfer right now.
    if(turbines)for(int pass=0;pass<(remote?2:1);pass++)for(int i=0;i<g->s.used;i++){
        Building *b=&g->s.buildings[i];
        if(b->kind!=B_TURBINE||b->network<first||b->network>last||!online(b))continue;
        GridWatch *q=&out[b->network-first];
        if(q->missing<=0||!station_accepts(g,b,M_STEAM)||accessible(g,b)!=(pass==0))continue;
        int n=allocate_steam(q,b,unit);
        if(!pass){
            q->load+=n;
            if(delivery)delivery[i]=n;
        }
    }
    for(int j=first;j<=last;j++){
        GridWatch *q=&out[j-first];
        if(q->missing>0){
            // With the Heat exchanger, each new base turbine needs 337.5
            // units per full night. Round up separately for each fuel bin.
            int output=machines[B_TURBINE].watts*GRID_NIGHT;
            int full=(int)(q->missing/output),rest=(int)(q->missing%output);
            q->extra_turbines=full+(rest>0);
            q->extra_steam+=full*units(output,unit)+units(rest,unit);
        }
        q->load=min_i(q->load,automation_stock(g,M_STEAM));
    }
}

void grid_watch(Game *g,GridWatch *out){
    if(out&&grid_ready(g))forecast(g,out+1,0,NULL);
}

int grid_refuel(Game *g,int network,int quoted){
    if(!grid_ready(g)||network<1||network>g->network_count||quoted<=0||
       quoted>automation_stock(g,M_STEAM))return 0;
    int *delivery=calloc(g->s.used,sizeof *delivery);
    if(!delivery)return 0;
    GridWatch q;
    forecast(g,&q,network,delivery);
    int moved=0;
    if(q.load==quoted){
        // Split scarce stock in proportion to each planned delivery.
        int total=0,planned=0;
        for(int i=0;i<g->s.used;i++)total+=delivery[i];
        for(int i=0;i<g->s.used;i++)if(delivery[i]){
            planned+=delivery[i];
            int target=units((int64_t)quoted*planned,total);
            moved+=stock_add(&g->s.buildings[i],M_STEAM,target-moved);
        }
        g->s.p.amount[M_STEAM]-=moved;
    }
    free(delivery);
    return moved;
}
