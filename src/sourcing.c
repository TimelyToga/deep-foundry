#include "sourcing.h"
#include "drones.h"
#include "landmark.h"

enum { MAX_DEPTH=32, MAX_VISITS=8192 };
typedef struct {
    Game *g;
    const SupplyBill *bill;
    Sourcing *out;
    bool forecast,automated,needs_link[B_COUNT];
    int stock[ITEM_COUNT],row[ITEM_COUNT],visits;
    bool visiting[ITEM_COUNT],raw[ITEM_COUNT],reachable[ITEM_COUNT];
    Point sites[ITEM_COUNT];
    // One-based recipe lists, in catalog order for each product.
    uint16_t first[2][ITEM_COUNT],next[2][MAX_RECIPES];
} Estimate;

static int limit(Estimate *e,int64_t n){
    if(n<=INT_MAX)return (int)n;
    e->out->partial=true;
    return INT_MAX;
}

static int locked(const Estimate *e,const Recipe *r){
    Game *g=e->g;
    int t=machines[r->machine].tech;
    if(e->forecast){
        if(tech_tier(r->tech)>rank_of(g))return r->tech;
        return tech_tier(t)>rank_of(g)?t:0;
    }
    if(!unlocked(g,r->tech))return r->tech;
    return unlocked(g,t)?0:t;
}

static bool online(Estimate *e,const Recipe *r){
    return !r->machine||e->bill->online[r->machine];
}

// Prefer routes whose inputs can all be made from deposits. This inexpensive
// check avoids a dead end several levels down when another station will work.
// Quantities, existing parts and cycle checks are handled during expansion.
static void index_routes(Estimate *e){
    Game *g=e->g;
    for(Id id=1;id<MAT_COUNT;id++)
        e->reachable[id]=e->raw[id]=diggable(id,rank_of(g))&&guide_source(id,&e->sites[id]);
    for(int i=recipe_count-1;i>=0;i--){
        const Recipe *r=&recipes[i];
        if(e->forecast&&locked(e,r))continue;
        for(int by=0;by<2;by++){
            Stack s=by?r->by:r->out;
            if(!s.n)continue;
            e->next[by][i]=e->first[by][s.id];
            e->first[by][s.id]=(uint16_t)(i+1);
        }
    }
    for(int pass=0;pass<MAX_DEPTH;pass++){
        bool changed=false;
        for(int i=0;i<recipe_count;i++){
            const Recipe *r=&recipes[i];
            if(e->reachable[r->out.id]&&(!r->by.n||e->reachable[r->by.id]))continue;
            if(!online(e,r)||locked(e,r))continue;
            bool ready=true;
            for(int j=0;j<COUNT(r->in);j++)
                if(r->in[j].n&&!e->reachable[r->in[j].id])ready=false;
            if(!ready)continue;
            e->reachable[r->out.id]=true;
            if(r->by.n)e->reachable[r->by.id]=true;
            changed=true;
        }
        if(!changed)break;
    }
}

static int route(Estimate *e,Id id,int n,bool root){
    int best=-1,score=-1;
    for(int by=0;by<2;by++)for(int link=e->first[by][id];link;link=e->next[by][link-1]){
        if(link==e->bill->order_recipe)continue;
        int i=link-1;
        const Recipe *r=&recipes[i];
        int batches=1+(n-1)/(by?r->by.n:r->out.n);
        bool direct=true,possible=true,cycle=false;
        for(int j=0;j<COUNT(r->in);j++){
            Stack s=r->in[j];
            if(!s.n)continue;
            for(int k=0;k<j;k++)if(r->in[k].id==s.id)s.n+=r->in[k].n;
            if((int64_t)s.n*batches<=e->stock[s.id])continue;
            direct=false;
            if(e->visiting[s.id])cycle=true;
            if(!e->reachable[s.id])possible=false;
        }
        if(cycle)continue;
        // A whole batch from available inputs beats a speculative chain.
        // For ties prefer primary station products and then catalog order.
        int rank=locked(e,r)?0:!online(e,r)?1:direct?4:possible?3:2;
        int value=rank*4+(!by)*2+(r->machine!=B_NONE);
        // Dispatch can use hand steps and byproducts inside a chain, but
        // its requested product must be the main output of a linked station.
        // A ready hand recipe cannot satisfy a standing automatic request.
        bool serviceable=(!root||(!by&&r->machine))&&(!r->machine||e->bill->linked[r->machine]);
        if(e->automated&&rank>=2&&serviceable)value+=12;
        if(value>score){best=i;score=value;}
    }
    return best;
}

static void report(Estimate *e,Id id,int n,int kind,int recipe){
    if(!e->row[id]){
        SourceRow *row=&e->out->rows[e->out->count++];
        e->row[id]=e->out->count;
        row->id=id;
        row->kind=kind;
        row->recipe=recipe;
        if(recipe>=0){
            row->machine=recipes[recipe].machine;
            row->tech=locked(e,&recipes[recipe]);
        }
        if(kind==SRC_MINE){
            row->site=e->sites[id];
            if(!e->forecast)row->site=ground_origin(e->g,id,row->site);
            row->drone=wing_material(e->g,id);
        }
    }
    SourceRow *row=&e->out->rows[e->row[id]-1];
    row->missing=limit(e,(int64_t)row->missing+n);
    if(kind==SRC_UNKNOWN)e->out->partial=true;
}

static void expand(Estimate *e,Id id,int n,int depth){
    int take=min_i(n,e->stock[id]);
    e->stock[id]-=take;
    n-=take;
    if(!n)return;
    // Dispatch specifies the final recipe even when its output can be mined.
    // Nested ingredients still follow the usual route selection.
    int choice=depth?0:e->bill->order_recipe;
    bool pinned=choice>0&&choice<=recipe_count&&recipes[choice-1].out.id==id;
    if(!pinned&&e->raw[id]){
        report(e,id,n,e->g->w.terrain==PLANET?SRC_MINE:SRC_UNKNOWN,-1);
        return;
    }
    if(depth>=MAX_DEPTH||e->visiting[id]||++e->visits>MAX_VISITS){
        report(e,id,n,SRC_UNKNOWN,-1);
        return;
    }
    // As in plan_job, exclude the selected recipe, but allow a different
    // recipe for the same item (e.g. boiler steam to refine light oil).
    e->visiting[id]=!pinned;
    int i=pinned?choice-1:route(e,id,n,depth==0);
    if(i<0)report(e,id,n,SRC_UNKNOWN,-1);
    else{
        const Recipe *r=&recipes[i];
        if(locked(e,r))report(e,id,n,SRC_TECH,i);
        else if(!online(e,r))report(e,id,n,SRC_STATION,i);
        else{
            int k=r->machine;
            if(k&&e->automated&&!e->bill->linked[k]&&!e->needs_link[k]&&
               (!depth||unlocked(e->g,T_DRONES)||e->bill->study)){
                if(!e->out->links)e->out->link_machine=k;
                e->out->links++;
                e->needs_link[k]=true;
            }
            // Dispatch accepts only a station's primary product. Its recursive
            // planner can still use handwork and byproducts for ingredients.
            if(!e->forecast&&!depth&&(!r->machine||r->out.id!=id))report(e,id,n,SRC_HAND,i);
            int yield=r->out.id==id?r->out.n:r->by.n;
            int batches=1+(n-1)/yield;
            Stack inputs[COUNT(r->in)];
            // Keep loose parts before a sibling can turn them into something else.
            for(int j=0;j<COUNT(r->in);j++){
                Stack s=r->in[j];
                int qty=limit(e,(int64_t)s.n*batches);
                take=min_i(qty,e->stock[s.id]);
                e->stock[s.id]-=take;
                inputs[j]=(Stack){s.id,qty-take};
            }
            for(int j=0;j<COUNT(inputs);j++)
                if(inputs[j].n)expand(e,inputs[j].id,inputs[j].n,depth+1);
            Stack products[]={r->out,r->by};
            for(int j=0;j<COUNT(products);j++){
                Stack s=products[j];
                int64_t extra=(int64_t)s.n*batches-(s.id==id?n:0);
                e->stock[s.id]=limit(e,e->stock[s.id]+extra);
            }
        }
    }
    e->visiting[id]=false;
}

// Depot delivery runs before drone arrivals. A recalled crew can therefore
// leave its final load in the depot until the next transfer. Count each
// powered depot once, even when multiple marks used the same dock.
static void unloaded(Estimate *e){
    Game *g=e->g;
    int left=g->placed[B_DEPOT];
    for(int i=0;i<g->s.used&&left>0;i++){
        const Building *b=&g->s.buildings[i];
        if(b->kind!=B_DEPOT||b->ghost)continue;
        left--;
        if(b->disabled||b->fraction<=0)continue;
        for(int j=0;j<STOCK;j++){
            Stack s=b->slots[j];
            if(!s.n||!e->row[s.id])continue;
            SourceRow *r=&e->out->rows[e->row[s.id]-1];
            if(r->kind==SRC_MINE)r->incoming+=min_i(r->missing-r->incoming,s.n);
        }
    }
}

// A one-time lot includes its loaded drones. Multiple continuous crews
// maintain the same pack count, so their targets must never be summed.
static void ordered(Estimate *e,SourceRow *r){
    Game *g=e->g;
    Id id=r->id;
    const Progress *p=&g->s.p;
    int goal=0;
    int64_t due=r->incoming;
    for(int i=0;i<MAX_MARKS;i++){
        const Wing *w=&p->wings[i];
        if(!w->drones||mined(w->raw)!=id)continue;
        int lot=p->wing_lot[i];
        if(w->hold||g->wing_status[i]==W_EMPTY||lot<0)due+=w->cargo;
        else if(lot>0)due+=lot;
        else{
            goal=max_i(goal,w->goal);
            due+=w->cargo;
        }
    }
    int64_t restock=(int64_t)goal-inventory(g,id)-e->bill->pending[id];
    if(restock>due)due=restock;
    r->incoming=due>r->missing?r->missing:(int)due;
    r->missing-=r->incoming;
}

static void estimate(Game *g,const SupplyBill *bill,Sourcing *out,bool forecast){
    memset(out,0,sizeof *out);
    Estimate e={.g=g,.bill=bill,.out=out,.forecast=forecast,
                .automated=!forecast&&supply_automated(g,bill)};
    const Progress *p=&g->s.p;
    int keep[ITEM_COUNT]={0},missing[ITEM_COUNT]={0};
    keep[P_BATTERY]=p->reserve_packs;
    keep[M_STEAM]=p->reserve_steam;
    for(int i=0;i<p->order_count;i++){
        Order o=p->orders[i];
        Id id=recipes[o.recipe].out.id;
        if(!o.paused)keep[id]=max_i(keep[id],o.target);
    }
    bool short_any=false;
    for(Id id=1;id<ITEM_COUNT;id++){
        // Held job inputs have already left inventory. Pending is the net
        // unreserved output of every unfinished step, including byproducts.
        int64_t stock=(int64_t)inventory(g,id)+bill->pending[id];
        // A trip forecast leaves Dispatch targets and personal packs intact,
        // even for the loose items named in a future payment.
        int target=supply_target(g,bill,id);
        int64_t usable=stock-(forecast?keep[id]:0);
        if(usable<0)usable=0;
        if(target>usable){
            missing[id]=target-(int)usable;
            short_any=true;
        }
        int64_t available=usable-target;
        if(available>stock-keep[id])available=stock-keep[id];
        if(available>0)e.stock[id]=limit(&e,available);
    }
    if(!short_any)return;
    index_routes(&e);
    // Make main products first. Surplus and byproducts may satisfy other
    // lines in the same bill (for example, glass also produces ash).
    for(int pass=0;pass<2;pass++)for(Id id=1;id<ITEM_COUNT;id++){
        if(!missing[id])continue;
        bool last=e.raw[id]||!e.first[0][id];
        if(last==pass)expand(&e,id,missing[id],0);
    }
    unloaded(&e);
    int mines=0;
    for(int i=0;i<out->count;i++){
        SourceRow row=out->rows[i];
        if(row.kind!=SRC_MINE)continue;
        ordered(&e,&row);
        out->rows[i]=out->rows[mines];
        out->rows[mines++]=row;
    }
}

bool order_bill(Game *g,int recipe,int target,SupplyBill *out){
    memset(out,0,sizeof *out);
    if(recipe<0||recipe>=recipe_count||target<1||target>100000000)return false;
    const Recipe *r=&recipes[recipe];
    if(!r->machine)return false;
    Id id=r->out.id;
    out->order_recipe=recipe+1;
    out->ids[out->count++]=id;
    out->need[id]=out->priority[id]=target;
    supply_snapshot(g,out);
    if(id==P_DRONE)for(int i=0;i<g->s.p.order_count;i++){
        if(g->s.p.orders[i].recipe!=recipe||!g->s.p.mine_rules[i].crew)continue;
        out->pending[id]+=min_i(INT_MAX-out->pending[id],returning_drones(g));
        break;
    }
    return true;
}

void sourcing(Game *g,const SupplyBill *bill,Sourcing *out){
    estimate(g,bill,out,false);
}

const int guide_stations[TIERS][4]={
    {B_KILN,B_SMELTER,B_PRESS,B_LAB}, {B_BOILER,B_DRILL,B_BELT,B_CRATE},
    {B_TURBINE,B_SOLAR,B_POLE,B_BATTERY}, {B_ELECTROLYZER,B_CENTRIFUGE,B_CHEM,B_REFINERY},
    {B_ARC,B_CHIP,B_MAGNET,B_DEPOT}, {B_CRYO,B_REACTOR,B_FUSION,B_WARP},
    {B_TAP,B_ACCEL,B_PLASMA_ROOM,B_SYNTH}, {B_TAP,B_WIREMILL,B_ACCEL,B_SYNTH}
};

static void include_cost(SupplyBill *bill,const Stack *cost,int count){
    for(int i=0;i<count;i++)bill->need[cost[i].id]+=cost[i].n;
}

void age_sourcing(Game *g,Sourcing *out){
    const Progress *p=&g->s.p;
    int age=p->tier;
    SupplyBill bill;
    // Take one snapshot of unfinished production along with the Hub price.
    // Research in progress was already paid for when the player started it.
    if(g->w.terrain!=PLANET||!manifest_bill(g,MAN_HUB,age,&bill)){
        memset(out,0,sizeof *out);
        return;
    }
    bool include[B_COUNT]={0};
    for(int i=age*8;i<(age+1)*8;i++){
        if(unlocked(g,i)||p->research==i)continue;
        include_cost(&bill,techs[i].cost,COUNT(techs[i].cost));
        include[B_LAB]=true;
    }
    for(int j=0;j<COUNT(guide_stations[age]);j++)include[guide_stations[age][j]]=true;
    for(int k=1;k<B_COUNT;k++){
        // Assume earlier workshops are available. Include the cost of each
        // new processor once, even when it also appears in the Guide.
        int tier=tech_tier(machines[k].tech);
        if(k<B_KILN_ROOM&&processor(k)&&tier<=age){
            bill.online[k]=true;
            if(tier==age)include[k]=true;
        }
        if(include[k]&&!g->placed[k])include_cost(&bill,machines[k].cost,COUNT(machines[k].cost));
    }
    estimate(g,&bill,out,true);
    // This is a gathering list. Do not offer a station or recipe action
    // for a hypothetical route the player may not have researched yet.
    while(out->count&&out->rows[out->count-1].kind!=SRC_MINE){
        out->partial=true;
        out->count--;
    }
}
