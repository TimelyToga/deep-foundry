#include "game.h"
#include "sound.h"
#include "procure.h"
#include "drones.h"
#include "port.h"
#include "dawn.h"

// Contracts are optional. Each must run in the world, then be commissioned
// with physical parts. Queued work does not count as automatic line output.
const Project projects[PROJECTS]={
    {"First shift","Run 16 crushed Malachite through a stamp crusher on automatic.",
     "Field crates add twice as much storage.",16,0,{{P_BRONZE_GEAR,2},{M_BRICK,4}}},
    {"Twin shafts","Extract 256 cells with steam bores. Keep two bores installed.",
     "Increase reach by 64 cells.",256,2,{{P_PUMP,2},{P_PLATE,8}}},
    {"Night freight","Move 1,200 items off wooden belts. Install a buffer bank.",
     "Recharge jets twice as fast and recall in 10 seconds.",1200,1,{{P_ROTOR,2},{P_CABLE,16}}},
    {"Cold loop","Make 60 coolant on automatic. Collect byproducts to avoid stalls.",
     "Ship twice as many stock orders per cell pack.",60,0,{{P_VALVE,12},{P_RADIATOR,4}}},
    {"Freight elevator","Return 1,024 items to the pack by construction depot.",
     "Dispatch drones complete plans four times faster.",1024,0,{{P_DRONE,8},{P_ARM,16}}},
    {"Two places at once","Send 512 items through fold gates. Keep two gates installed.",
     "A cell pack powers four jumps to marked sites.",512,2,{{P_ANCHOR,3},{P_PROCESSOR,8}}},
    {"Planetary works","Extract 16,384 cells with bores. Keep sixteen bores installed.",
     "Double pack storage and cut 64 extra ore per boosted stroke.",16384,16,{{M_STARMETAL,48},{P_GYRO,12}}},
    {"The second dawn","Mine 65,536 cells with bores and deploy eight orbital modules.",
     "The shipyard launches new modules in half the time.",65536,8,{{P_BEACON,1},{P_SIGNAL,24}}}
};
int project_amount(Game *g,int i){
    Progress *p=&g->s.p;
    uint64_t n=0;
    switch(i){
    case 0:n=p->line_made[M_CU_GRIT];break;
    case 1:case 6:case 7:n=p->drilled;break;
    case 2:n=p->conveyed;break;
    case 3:n=p->line_made[P_COOLANT];break;
    case 4:n=p->delivered;break;
    case 5:n=p->folded;break;
    }
    return n>INT_MAX?INT_MAX:(int)n;
}
int project_extra(Game *g,int i){
    switch(i){
    case 1:case 6:return g->placed[B_DRILL];
    case 2:return g->placed[B_BATTERY];
    case 5:return g->placed[B_WARP];
    case 7:return g->s.p.orbital[0]+g->s.p.orbital[1]+g->s.p.orbital[2]+g->s.p.orbital[3];
    default:return 0;
    }
}
bool commission(Game *g,int i){
    if(i<0||i>=PROJECTS||g->s.p.sandbox||i>rank_of(g)||project_done(g,i))return false;
    const Project *p=&projects[i];
    if(project_amount(g,i)<p->goal||project_extra(g,i)<p->extra||!afford(g,p->cost,2,1))return false;
    pay(g,p->cost,2,1);
    g->s.achievements|=UINT64_C(1)<<i;
    notice(g,0x8debba,"%s commissioned",p->name);
    chime(g,SND_UNLOCK);
    return true;
}

// A target requests a real order when stored and on-order stock fall short.
// Use a compact rotating list so a starved line cannot block later ones.
int order_limit(Game *g){
    if(!unlocked(g,T_LOGISTICS))return 0;
    if(unlocked(g,T_QUANTUM))return MAX_TARGETS;
    if(unlocked(g,T_DRONES))return 12;
    if(unlocked(g,T_NETWORK))return 6;
    return 2;
}
int order_pending(Game *g,Id item){
    int64_t pending=0;
    for(int i=0;i<g->s.job_count;i++){
        Job *j=&g->s.jobs[i];
        for(int k=j->step;k<j->count;k++){
            const Recipe *r=&recipes[j->steps[k].recipe];
            int n=j->steps[k].batches;
            if(r->out.id==item)pending+=(int64_t)n*r->out.n-j->steps[k].keep_out;
            if(r->by.id==item)pending+=(int64_t)n*r->by.n-j->steps[k].keep_by;
        }
    }
    return pending>INT_MAX?INT_MAX:(int)pending;
}
static int locate(Progress *p,Id item){
    for(int i=0;i<p->order_count;i++)
        if(recipes[p->orders[i].recipe].out.id==item)return i;
    return -1;
}
const char *order_set(Game *g,int recipe,int target){
    Progress *p=&g->s.p;
    if(!order_limit(g))return "Research A moving line first.";
    if(recipe<0||recipe>=recipe_count)return "Select a product.";
    Recipe *r=&recipes[recipe];
    if(!r->machine)return "Choose a station recipe. Handwork cannot run unattended.";
    if(!unlocked(g,r->tech)||!unlocked(g,machines[r->machine].tech))return "Research the recipe first.";
    if(target<1||target>storage_capacity(g,r->out.id))return "Target exceeds storage capacity.";
    int index=locate(p,r->out.id);
    if(index<0){
        if(p->order_count>=order_limit(g))return "All dispatch slots are in use.";
        index=p->order_count++;
    }
    // A changed contract needs its own explicit mining authorization.
    if(p->orders[index].recipe!=recipe||p->orders[index].target!=target)
        p->mine_rules[index]=(MineRule){0};
    g->stock_hold[index]=NULL;g->order_blocked[index]=0;
    p->orders[index]=(Order){recipe,target,0};g->order_status[index]=D_IDLE;
    return NULL;
}
void order_clear(Game *g,int index){
    Progress *p=&g->s.p;
    if(index<0||index>=p->order_count)return;
    int n=--p->order_count-index;
    memmove(&p->orders[index],&p->orders[index+1],n*sizeof(Order));
    memmove(&g->order_status[index],&g->order_status[index+1],n*sizeof(int));
    memmove(&g->order_blocked[index],&g->order_blocked[index+1],n*sizeof(Id));
    memmove(&p->mine_rules[index],&p->mine_rules[index+1],n*sizeof(MineRule));
    memmove(&g->stock_hold[index],&g->stock_hold[index+1],n*sizeof(g->stock_hold[0]));
    p->mine_rules[p->order_count]=(MineRule){0};p->mine_next=0;
    g->stock_hold[p->order_count]=NULL;g->order_blocked[p->order_count]=0;
    p->orders[p->order_count]=(Order){0};
    g->order_status[p->order_count]=D_IDLE;p->dispatch_next=0;
}
bool dispatch_valid(Game *g){
    Progress *p=&g->s.p;
    if(p->order_count<0||p->order_count>order_limit(g)||p->dispatch_next<0||
       p->dispatch_next>=max_i(1,p->order_count)||p->shipments_left<0||p->shipments_left>1024*(1+dawn_reward(g,PELAGOS))||
       p->fold_charge<0||p->fold_charge>=(4+ship_rank(g,SAILSHIP))*(1+dawn_reward(g,VIRIDIA))||(g->s.achievements>>PROJECTS))return false;
    if(p->mine_next<0||p->mine_next>=max_i(1,p->order_count))return false;
    for(int i=0;i<MAX_TARGETS;i++){
        MineRule m=p->mine_rules[i];
        if(m.once&&(m.once!=1||i>=p->order_count))return false;
        if(!m.crew){if(m.moves)return false;continue;}
        if(i>=p->order_count||m.crew<0||m.crew>wing_limit(g)||
           m.moves< -MAX_GROUND_MOVES||m.moves>MAX_GROUND_MOVES||
           !supply_unlocked(g)||g->w.terrain!=PLANET||!unlocked(g,T_QUANTUM))return false;
    }
    for(int i=0;i<p->order_count;i++){
        Order o=p->orders[i];
        if(o.recipe<0||o.recipe>=recipe_count||o.target<1||o.target>100000000||
           o.paused<0||o.paused>1)return false;
        Recipe *r=&recipes[o.recipe];
        if(!r->machine||!unlocked(g,r->tech)||!unlocked(g,machines[r->machine].tech))return false;
    }
    return true;
}
int shipment_size(Game *g){
    if(!unlocked(g,T_NETWORK))return 1;
    int base=unlocked(g,T_QUANTUM)?512:unlocked(g,T_DRONES)?128:32;
    return base*(project_done(g,3)?2:1)*(1+dawn_reward(g,PELAGOS));
}
static int issue_order(Game *g,Order o,int held,int held_steam,bool study){
    if(o.recipe<0||o.recipe>=recipe_count||o.target<1||o.target>100000000)return D_MISSING;
    Recipe *check=&recipes[o.recipe];
    if(!check->machine||!unlocked(g,check->tech)||!unlocked(g,machines[check->machine].tech))return D_STATION;
    Progress *p=&g->s.p;
    if(o.paused)return D_HOLD;
    Recipe *r=&recipes[o.recipe];
    Id item=r->out.id;
    // A pack held in reserve still counts towards the stock target. It
    // cannot pay for freight, a flight or a recipe.
    int n=o.target-inventory(g,item)-(item==P_BATTERY?held:0);
    if(n<=0)return D_STOCKED;
    int pending=order_pending(g,item);
    if(pending>=n)return D_RUNNING;
    int space=free_space(g,item);
    if(item==P_DRONE){
        int i=locate(p,item);
        if(i>=0&&p->mine_rules[i].crew)space=max_i(0,space-returning_drones(g));
    }
    int available=(space-pending)/r->out.n;
    if(available<1)return D_FULL;
    if(g->s.job_count>=MAX_TASKS-4)return D_BUSY;
    if(!g->placed[B_ASSEMBLER])return D_ASSEMBLER;
    // An automatic switch can inhibit an assembler without changing the
    // manual pause flag. Check the last actual operating fraction.
    bool staffed=false;
    for(int i=0;i<g->s.used;i++){
        Building *b=&g->s.buildings[i];
        if(b->kind==B_ASSEMBLER&&!b->ghost&&!b->disabled&&b->fraction){staffed=true;break;}
    }
    if(!staffed)return D_ASSEMBLER;
    if(!g->placed[r->machine])return D_STATION;
    bool idle=false,online=false,linked=false;
    for(int j=0;j<g->s.used&&!idle;j++){
        Building *b=&g->s.buildings[j];
        if(b->kind!=r->machine||b->ghost||b->recipe!=STATION_DISPATCH)continue;
        linked=true;
        if(!b->disabled&&b->fraction>0){
            online=true;
            if(accepts_orders(b)&&!reserved(g,b))idle=true;
        }
    }
    if(!linked)return D_LINK;
    if(!online)return D_OFF;
    if(!idle)return D_BUSY;
    bool automatic=unlocked(g,T_NETWORK),chain=unlocked(g,T_DRONES);
    Id fuel=automatic?P_BATTERY:M_STEAM;
    bool refill=!p->sandbox&&!p->shipments_left;
    if(refill&&!p->amount[fuel])return D_FUEL;
    if(refill)p->amount[fuel]--;
    // Steam can pay for a shipment. The rest of the floor is protected
    // from direct and recursive ingredients until that decision returns.
    int saved_steam=bound(p->reserve_steam-held_steam,0,p->amount[M_STEAM]);
    p->amount[M_STEAM]-=saved_steam;
    // A single rule may use multiple machines, but only when each has
    // capacity. Keep four open queue slots for direct player requests.
    n-=pending;
    int batches=min_i(available,min_i((n+r->out.n-1)/r->out.n,chain?32:automatic?8:4));
    int direct=craftable(g,o.recipe);
    const char *failure="Missing inputs";
    bool silent=g->silent;g->silent=true;
    if(direct)failure=queue_job(g,o.recipe,min_i(direct,batches)*r->out.n);
    else if(chain||study){
        // Bound attempts even for a recipe with many alternative ingredients.
        failure=plan_job(g,o.recipe,batches*r->out.n);
        if(failure&&batches>1)failure=plan_job(g,o.recipe,1);
    }
    g->silent=silent;
    p->amount[M_STEAM]+=saved_steam;
    if(failure){
        if(refill)p->amount[fuel]++;
        return D_MISSING;
    }
    if(!p->sandbox){
        if(refill){
            p->shipments_left=shipment_size(g);
            if(fuel==P_BATTERY)g->shipping_packs++;
        }
        p->shipments_left--;
    }
    ++p->shipments;
    return D_RUNNING;
}
int dispatch_protected(Game *g,Order o,int held_packs,int held_steam,bool study){
    // Building and delivery planners may already have protected some packs.
    // Keep the same reserve for both the shipping fee and recursive recipes.
    Progress *p=&g->s.p;
    int held=bound(p->reserve_packs-held_packs,0,p->amount[P_BATTERY]);
    p->amount[P_BATTERY]-=held;
    // Mainframes may order intermediates for a study at the existing
    // batch size. Drone research still unlocks chains for all other orders.
    int status=issue_order(g,o,held,held_steam,study);
    p->amount[P_BATTERY]+=held;
    return status;
}
static int stock_order(Game *g,Order o,Id *blocked){
    int jobs=g->s.job_count,credit=g->s.p.shipments_left;
    int state=dispatch_protected(g,o,0,0,false);
    Id full=check_shipment(g,jobs,credit,NULL);
    // A large batch may overflow the byproduct bin while a smaller one fits.
    if(full){
        Stack out=recipes[o.recipe].out;
        int single=inventory(g,out.id)+order_pending(g,out.id)+out.n;
        if(o.target>single){
            o.target=single;
            state=dispatch_protected(g,o,0,0,false);
            full=check_shipment(g,jobs,credit,NULL);
        }
        if(full)state=D_FULL;
    }
    if(blocked)*blocked=state==D_FULL?(full?full:recipes[o.recipe].out.id):0;
    return state;
}
int dispatch_issue(Game *g,Order o){return stock_order(g,o,NULL);}
void tick_dispatch(Game *g){
    Progress *p=&g->s.p;
    if(!p->order_count)return;
    int interval=unlocked(g,T_QUANTUM)?1:unlocked(g,T_DRONES)?2:unlocked(g,T_NETWORK)?5:15;
    if(p->elapsed%interval)return;
    int slot=p->dispatch_next;
    p->dispatch_next=(slot+1)%p->order_count;
    Order o=p->orders[slot];
    Id product=recipes[o.recipe].out.id;
    if(!o.paused&&p->mine_rules[slot].once&&inventory(g,product)>=o.target){
        p->orders[slot].paused=1;
        g->order_status[slot]=D_HOLD;g->stock_hold[slot]=NULL;
        notice(g,0x91e6d7,"%d %s in stock. Order paused.",o.target,name_of(product));
        return;
    }
    // Replacing the same drones every time they fetch ingredients can
    // occupy the last storage slot and prevent those crews from landing.
    if(p->mine_rules[slot].crew&&recipes[o.recipe].out.id==P_DRONE&&!o.paused){
        int back=returning_drones(g);
        o.target-=back;
        if(o.target<=inventory(g,P_DRONE)+order_pending(g,P_DRONE)){
            g->order_status[slot]=o.target<=inventory(g,P_DRONE)&&!back?D_STOCKED:D_RUNNING;
            g->order_blocked[slot]=0;
            return;
        }
    }
    g->order_status[slot]=stock_order(g,o,&g->order_blocked[slot]);
}
