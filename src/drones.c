#include "drones.h"
#include "crown.h"
#include "port.h"
#include "dawn.h"
#include "sound.h"

enum { FLIGHT_WORK=100*MAX_MARKS };
const char *wing_states[]={"Ready","No power","Exhausted","Stocked","Paused","Need packs",
                           "Low power","Need depot","In flight","Mining","Searching","Full","Route blocked"};
int refinery_order(const Game *g){
    const Progress *p=&g->s.p;
    for(int i=0;i<p->order_count;i++){
        Order job=p->orders[i];
        MineRule r=p->mine_rules[i];
        if(!job.paused&&r.crew&&!r.once&&recipes[job.recipe].out.id==P_BATTERY)return i;
    }
    return -1;
}
int surplus_packs(const Game *g){
    int stock=automation_stock(g,P_BATTERY);
    return max_i(0,stock-(refinery_order(g)>=0?REFINERY_PACKS:0));
}

bool wing_material(const Game *g,Id raw){
    if(!raw||raw>=MAT_COUNT||!diggable(raw,g->s.p.tier))return false;
    if(has(raw,VEIN))return true;
    switch(raw){
    case M_STONE:case M_GRASS:case M_SOIL:case M_GRAVEL:case M_CLAY:case M_SAND:
    case M_SILT:case M_LIME_ROCK:case M_ICE:case M_SALT:case M_COAL_SEAM:case M_COAL:
    case M_OIL:case M_WATER:case M_SULFUR:case M_BRINE:case M_WOOD:case M_RESIN_WOOD:
    case M_STASIS:case M_ECHO:case M_CORESTONE:case M_RIFTSTONE:case M_CORE:case M_STARDUST:
    case M_SHARD:case M_CRYSTAL:case M_QUARTZ:case M_DIAMOND:case M_AMETHYST:
    case M_BASALT:case M_OBSIDIAN:case M_GLIMMER:case M_MOSS:case M_LAVA:case M_RUBY:
    case M_DEEPSTONE:case M_LUMEN:
       return true;
    default:return false;
    }
}
int wing_limit(const Game *g){
    const Progress *p=&g->s.p;
    int n=!p->tech[T_DRONES]?0:p->tech[T_FOLD]?256+p->orbital[1]*16:
        p->tech[T_GRAVITY]?96:p->tech[T_TELEPORT]?32:8;
    n*= (installed(g,C_SWARM)?4:1)*(1+dawn_reward(g,PYRA));
    return helios_on(g)?n+n*ship_rank(g,PROSPECTOR)/8:n;
}
int wing_reach(const Game *g){
    const Progress *p=&g->s.p;
    int range=p->tech[T_FOLD]?32768:p->tech[T_GRAVITY]?8192:p->tech[T_TELEPORT]?4096:768;
    return range*(installed(g,C_CORRIDOR)?4:1)+131072*ship_rank(g,SAILSHIP);
}
int wing_radius(const Game *g,int i){
    const Progress *p=&g->s.p;
    int r=p->tech[T_FOLD]?2048:p->tech[T_GRAVITY]?1024:p->tech[T_TELEPORT]?512:128;
    return i>=0&&i<MAX_MARKS?(int)clamp(p->mark_radius[i],0,r):0;
}
int wing_pack(const Game *g){
    const Progress *p=&g->s.p;
    int n=p->tech[T_FOLD]?1536:p->tech[T_GRAVITY]?768:p->tech[T_TELEPORT]?384:96;
    n*=installed(g,C_RECYCLE)?4:1;
    return helios_on(g)?n+n*ship_rank(g,CARRIER)/8:n;
}
int wing_watts(int n){return n>0?4+2*n:0;}
static bool viable(const Game *g,int i,int k){
    if(k<0||k>=g->s.used)return false;
    const Building *b=&g->s.buildings[k];
    Mark m=g->s.marks[i];
    return b->kind==B_DEPOT&&!b->disabled&&!b->ghost&&
           hypot((double)(b->x+8-m.x),(double)(b->y+8-m.y))<=wing_reach(g);
}
static int wing_speed(const Game *g){
    const Progress *p=&g->s.p;
    int speed=p->tech[T_FOLD]?4096:p->tech[T_GRAVITY]?1536:p->tech[T_TELEPORT]?640:280;
    if(installed(g,C_CORRIDOR))speed*=4;
    if(dawn_reward(g,NIX))speed*=2;
    return speed;
}
// A zero load requests the nearest depot. Only forecast a crew's next
// trip after the grid has billed this tick's work to its previous depot.
static int choose_dock(Game *g,Mark m,int load,int billed){
    if(!m.active||!g->placed[B_DEPOT])return -1;
    int dock=-1,reach=wing_reach(g),speed=load?wing_speed(g):1;
    double best=0;
    bool live=false;
    for(int j=0;j<g->s.used;j++){
        Building *b=&g->s.buildings[j];
        if(b->kind!=B_DEPOT||b->ghost||b->disabled)continue;
        double d=hypot((double)(b->x+8-m.x),(double)(b->y+8-m.y));
        if(d>reach)continue;
        bool power=depot_powered(g,b);
        double cost=d;
        if(load&&power){
            const Network *net=&g->networks[b->network];
            // Count the crew once, even between depots on the same grid.
            double demand=(double)net->demand+(b->network==billed?0:load);
            // Allow idle generators to ramp up. During a brownout prefer
            // actual production, including the observed battery share.
            double supply=net->percent==100?net->rated:net->generated;
            supply=fmax(1,fmax(supply,net->demand*(net->percent/100.)));
            // The exact cut location is unknown until the next sortie.
            // Include one turn to mine and at least one turn to unload.
            cost=(2+d/speed)*fmax(1,demand/supply);
        }
        if(dock<0||(power&&!live)||(power==live&&cost<best)){best=cost;dock=j;live=power;}
    }
    return dock;
}
void restore_wing_depots(Game *g,const int docks[MAX_MARKS]){
    // rebuild_sites already assigned a fallback to every active crew.
    for(int i=0;i<MAX_MARKS;i++)
        if(g->s.p.wings[i].drones&&viable(g,i,docks[i]))g->wing_dock[i]=docks[i];
}
int depot_for_site(Game *g,Point site){
    return choose_dock(g,(Mark){site.x,site.y,true},0,0);
}
int wing_depot(Game *g,int i){
    if(i<0||i>=MAX_MARKS)return -1;
    // The dispatcher and crew resizing use the assigned belt depot.
    const Wing *w=&g->s.p.wings[i];
    int k=g->wing_dock[i];Pos sector;
    if(w->drones&&g->network_count&&viable(g,i,k)&&depot_powered(g,&g->s.buildings[k])&&
       wing_belt(g,i,w->raw,&sector)>=0)return k;
    return choose_dock(g,g->s.marks[i],0,0);
}
int wing_belt(const Game *g,int i,Id raw,Pos *sector){
    if(!port_open(g)||i<0||i>=MAX_MARKS||g->s.p.mark_radius[i]<512)return -1;
    Mark m=g->s.marks[i];
    if(!m.active||m.x< -LIMIT+4096||m.x>LIMIT-4096)return -1;
    int site=belt_at(g->w.seed,m.x,m.y,sector);
    if(site<0||asteroids[site].ore!=raw)return -1;
    Point q=belt_site(g->w.seed,site,*sector);
    return q.x==m.x&&q.y==m.y?site:-1;
}
void wing_rescan(Game *g,int i){
    if(i>=0&&i<MAX_MARKS){
        Wing *w=&g->s.p.wings[i];
        w->cursor=w->scanned=0;
        if(!w->cargo)g->wing_status[i]=W_READY;
    }
}
Point ground_origin(const Game *g,Id raw,Point fallback){
    return raw<MAT_COUNT&&g->s.p.ground_radius[raw]?g->s.p.ground_site[raw]:fallback;
}

bool ground_region(const Game *g,int i){
    if(i<0||i>=MAX_MARKS||g->w.terrain!=PLANET||g->s.p.sandbox||!g->s.p.tech[T_DRONES])return false;
    Mark m=g->s.marks[i];
    int r=wing_radius(g,i);
    // Research can enlarge the scan. Keep the entire marked area on the
    // planet so an upgrade cannot strand a paid route or invalidate a save.
    return m.active&&r>=32&&m.y>BELT_BOTTOM+g->s.p.mark_radius[i]&&m.y<=LIMIT-4096&&
           m.x>=-LIMIT+4096&&m.x<=LIMIT-4096;
}
// This quote considers pins and boundaries only. It neither generates
// distant geology nor guarantees the presence of the selected material.
bool ground_next(const Game *g,int i,int moves,Point *out){
    if(!moves||!out||!ground_region(g,i))return false;
    int r=wing_radius(g,i);
    Mark m=g->s.marks[i];
    for(int k=0;k<MAX_MARKS;k++){
        m.x+=(moves<0?-2:2)*r;
        if(m.x< -LIMIT+4096||m.x>LIMIT-4096)return false;
        bool busy=false;
        for(int j=0;j<MAX_MARKS;j++){
            Mark other=g->s.marks[j];
            if(j!=i&&other.active&&llabs(other.x-m.x)<r&&llabs(other.y-m.y)<r){busy=true;break;}
        }
        if(!busy){*out=(Point){m.x,m.y};return true;}
    }
    return false;
}
const char *wing_roam(Game *g,int i,int steps){
    if(i<0||i>=MAX_MARKS||!g->s.p.wings[i].drones)return "Assign a crew first.";
    if(steps< -MAX_GROUND_MOVES||steps>MAX_GROUND_MOVES)return "Choose at most 64 moves.";
    if(steps&&!ground_region(g,i))return "Choose a planetary mining region.";
    Progress *p=&g->s.p;
    if(p->ground_moves[i]!=steps){
        p->ground_moves[i]=steps;
        if(!p->wings[i].cargo)g->wing_status[i]=W_READY;
    }
    return NULL;
}

// Reuse Guide pins after delivery. Manually placed or renamed waypoints
// and active crews are never moved. A lookup alone leaves the world untouched.
int guide_pin(Game *g,Point site,Id raw,bool create,bool guide_only){
    Progress *p=&g->s.p;
    if(p->sandbox||g->w.terrain!=PLANET||!unlocked(g,T_DRONES)||!wing_material(g,raw)||
       site.x< -LIMIT+4096||site.x>LIMIT-4096||site.y< -LIMIT+4096||site.y>LIMIT-4096)return -1;
    int reusable=-1,available=-1,nearby=-1;
    for(int i=0;i<MAX_MARKS;i++){
        Mark m=g->s.marks[i];
        if(!m.active){
            if(available<0)available=i;
            continue;
        }
        int r=wing_radius(g,i);
        Wing *w=&p->wings[i];
        if(llabs(m.x-site.x)<r&&llabs(m.y-site.y)<r){
            if(w->drones&&w->raw==raw)return i;
            if(!w->drones&&m.x==site.x&&m.y==site.y&&(!guide_only||(p->guide_marks&(1<<i))))nearby=i;
        }
        if(!w->drones&&(p->guide_marks&(1<<i))&&
           (reusable<0||(!p->wings[reusable].charge&&w->charge)))reusable=i;
    }
    if(nearby>=0){
        // A named waypoint belongs to the player. Automatic pins may
        // instead share the remaining paid cuts of an idle crew.
        if(!(p->guide_marks&(1<<nearby))||p->wings[nearby].charge||
           reusable<0||!p->wings[reusable].charge)return nearby;
    }
    int i=reusable<0?available:reusable;
    if(i>=0&&create){
        g->s.marks[i]=(Mark){site.x,site.y,true};
        Point prior=p->ground_site[raw];
        p->mark_radius[i]=p->ground_radius[raw]&&site.x==prior.x&&site.y==prior.y?
            p->ground_radius[raw]:512;
        p->guide_marks|=1<<i;
        snprintf(p->mark_name[i],sizeof p->mark_name[i],"Guide  %.16s",name_of(raw));
    }
    return i;
}
int guide_mine(Game *g,Point site,Id raw,bool create){
    return guide_pin(g,site,raw,create,false);
}
const char *wing_assign(Game *g,int i,Id raw,int drones,int goal){
    return wing_order(g,i,raw,drones,goal,false);
}
static void release_order(Progress *p,int i){
    p->refinery_guard&=~(1<<i);
    p->yard.ore_marks&=~(1<<i);
    p->yard.input_marks&=~(1<<i);
}
const char *wing_order(Game *g,int i,Id raw,int drones,int goal,bool once){
    if(g->s.p.sandbox||!unlocked(g,T_DRONES))return "Research Remote construction first.";
    if(i<0||i>=MAX_MARKS||!g->s.marks[i].active||!wing_radius(g,i))
        return "Set a region width in Survey.";
    Mark m=g->s.marks[i];
    if(llabs(m.x)>LIMIT-4096||llabs(m.y)>LIMIT-4096)return "Out of survey range.";
    if(!wing_material(g,raw))return "Choose a deposit within your drill grade.";
    if(drones<1||drones>wing_limit(g))return "Choose an available fleet size.";
    if((once&&!goal)||goal<0||goal>storage_capacity(g,mined(raw)))return "That target exceeds pack capacity.";
    Wing *w=&g->s.p.wings[i];
    if(w->cargo&&(raw!=w->raw||drones<w->cargo))return "Wait for the loaded drones to return.";
    int lot=g->s.p.wing_lot[i];
    bool same=once&&lot&&raw==w->raw&&goal==w->goal;
    if(once&&!same&&w->cargo)return "Unload the current flight before starting a batch.";
    int n=drones-w->drones;
    if(n>inventory(g,P_DRONE))return "Fabricate more survey drones.";
    if(n<0&&-n>free_space(g,P_DRONE))return "Make room for the returning drones.";
    int dock=wing_depot(g,i);
    if(dock<0&&!w->drones)return "Build a construction depot closer to the mark.";
    release_order(&g->s.p,i);
    g->s.p.amount[P_DRONE]-=n;
    if(n||w->raw!=raw)g->s.p.wing_power[i]=0;
    if(w->raw!=raw){
        wing_rescan(g,i);
        w->recovered=0;
        w->raw=raw;
        g->s.p.wing_step[i]=g->s.p.ground_moves[i]=0;
    }
    g->s.p.wing_lot[i]=once?(same?lot:goal):0;
    w->goal=goal;w->drones=drones;
    g->wing_dock[i]=dock;
    if(!w->cargo)g->wing_status[i]=W_READY;
    chime(g,SND_BUILD);
    return NULL;
}
const char *wing_recall(Game *g,int i){
    if(i<0||i>=MAX_MARKS||!g->s.p.wings[i].drones)return "No drones are assigned.";
    Wing *w=&g->s.p.wings[i];
    if(w->cargo)return "Pause and let the drones unload at a powered depot.";
    if(free_space(g,P_DRONE)<w->drones)return "Make room for the returning drones.";
    gain(g,P_DRONE,w->drones);
    *w=(Wing){.charge=w->charge};
    release_order(&g->s.p,i);
    g->s.p.wing_lot[i]=0;
    g->s.p.wing_step[i]=g->s.p.ground_moves[i]=0;
    g->wing_dock[i]=-1;g->wing_status[i]=W_READY;g->s.p.wing_power[i]=0;
    chime(g,SND_REMOVE);
    return NULL;
}
bool wings_valid(Game *g){
    const Progress *p=&g->s.p;
    if(p->manifest_moves< -MAX_GROUND_MOVES||p->manifest_moves>MAX_GROUND_MOVES||
       (p->manifest_moves&&(p->sandbox||!unlocked(g,T_DRONES)||g->w.terrain!=PLANET)))return false;
    for(Id raw=0;raw<MAT_COUNT;raw++){
        int r=p->ground_radius[raw];Point q=p->ground_site[raw];
        if(!r){if(q.x||q.y)return false;continue;}
        if(r<32||r>2048||(r&(r-1))||!wing_material(g,raw)||!unlocked(g,T_DRONES)||
           p->sandbox||g->w.terrain!=PLANET||q.x< -LIMIT+4096||q.x>LIMIT-4096||
           q.y<=BELT_BOTTOM+r||q.y>LIMIT-4096)return false;
    }
    if(g->s.p.guide_marks<0||g->s.p.guide_marks>=(1<<MAX_MARKS))return false;
    if(p->refinery_guard<0||p->refinery_guard>=(1<<MAX_MARKS))return false;
    for(int i=0;i<MAX_MARKS;i++){
        const Wing *w=&g->s.p.wings[i];Mark m=g->s.marks[i];
        int lot=g->s.p.wing_lot[i];
        if((p->refinery_guard&(1<<i))&&lot<=0)return false;
        int power=g->s.p.wing_power[i];
        if(power<0||power>=2*FLIGHT_WORK||(!w->drones&&power))return false;
        int step=g->s.p.wing_step[i],moves=p->ground_moves[i];Pos sector;
        if(moves&&(moves< -MAX_GROUND_MOVES||moves>MAX_GROUND_MOVES||step||!w->drones||!ground_region(g,i)))return false;
        if(step&&((step!=1&&step!=-1)||!w->drones||wing_belt(g,i,w->raw,&sector)<0))return false;
        if((g->s.p.guide_marks&(1<<i))&&(!m.active||g->s.p.sandbox||!g->s.p.tech[T_DRONES]))return false;
        if(lot&&(!w->drones||w->goal<1||lot< -1||lot>w->goal||w->cargo>max_i(0,lot)))return false;
        if(w->charge<0||w->charge>=wing_pack(g)||w->drones<0||w->drones>wing_limit(g))return false;
        if(!w->drones){
            if(w->raw||w->cargo||w->flight||w->travel||w->hold||w->goal||w->cursor||w->scanned)return false;
            continue;
        }
        int r=wing_radius(g,i),area=4*r*r;
        if(!m.active||r<32||g->s.p.sandbox||!wing_material(g,w->raw)||
           llabs(m.x)>LIMIT-4096||llabs(m.y)>LIMIT-4096||
           w->goal<0||w->goal>100000000||w->hold<0||w->hold>1||
           w->cursor<0||w->cursor>=area||w->scanned<0||w->scanned>area||
           w->cargo<0||w->cargo>wing_limit(g)||w->flight<0||w->flight>16+32*ship_rank(g,SAILSHIP)||w->travel<0||w->travel>w->flight||
           (!!w->flight!=!!w->cargo)||w->source.x<=-LIMIT||w->source.x>=LIMIT||
           w->source.y<=-LIMIT||w->source.y>=LIMIT)return false;
    }
    return true;
}
void power_wings(Game *g){
    g->wing_demand=0;
    if(!g->s.p.tech[T_DRONES]||g->s.p.sandbox)return;
    for(int i=0;i<MAX_MARKS;i++){
        Wing *w=&g->s.p.wings[i];
        if(!w->drones)continue;
        int k=g->wing_dock[i];
        if(!viable(g,i,k))k=g->wing_dock[i]=wing_depot(g,i);
        if(k<0||(!w->cargo&&(w->hold||g->wing_status[i]==W_EMPTY||g->wing_status[i]==W_STOCK||
                            g->wing_status[i]==W_FUEL||g->wing_status[i]==W_FULL||g->wing_status[i]==W_RANGE)))continue;
        Building *b=&g->s.buildings[k];
        if(b->network>0&&b->fraction){
            g->wing_demand|=1u<<i;
            // An older save may contain more loaded carriers than assigned drones.
            g->networks[b->network].demand+=wing_watts(max_i(w->drones,w->cargo));
        }
    }
}
// Search one 32-cell tile at a time, spiralling from the survey pin. Every
// point in the square appears once. A huge mark never scans an entire world
// in one frame, and a depleted mark sleeps until a player requests a rescan.
static Point scan_tile(int tile){
    int ring=1+(int)sqrt(tile)/2;
    int inner=2*ring-2,side=inner+1;
    int offset=tile-inner*inner,t=offset%side;
    switch(offset/side){
    case 0:return (Point){t-ring,-ring};
    case 1:return (Point){ring-1,t-ring};
    case 2:return (Point){ring-1-t,ring-1};
    default:return (Point){-ring,ring-1-t};
    }
}
static int pending(Game *g,Id item){
    int n=0;
    for(int i=0;i<MAX_MARKS;i++){
        Wing *w=&g->s.p.wings[i];
        if(!w->drones||mined(w->raw)!=item)continue;
        n+=w->cargo;
        int dock=g->wing_dock[i];
        if(!viable(g,i,dock))continue;
        bool seen=false;
        for(int j=0;j<i;j++)
            if(g->wing_dock[j]==dock&&g->s.p.wings[j].drones&&mined(g->s.p.wings[j].raw)==item)seen=true;
        if(!seen)n+=stock_count(&g->s.buildings[dock],item);
    }
    return n;
}
static int sortie(Game *g,int i,int max_load){
    Progress *p=&g->s.p;Wing *w=&p->wings[i];
    int r=wing_radius(g,i),area=4*r*r;
    Mark mark=g->s.marks[i];
    int scan=(2048+min_i(w->drones,128)*64)*(1+dawn_reward(g,NIX));
    // Mobile survey crews sweep the whole block once, then leave. Later
    // drives resolve more cells per powered pass. Limit cold-page work per
    // service tick even for the most advanced fleet.
    bool roaming=p->ground_moves[i]!=0;
    int speedup=roaming?(unlocked(g,T_FOLD)?8:unlocked(g,T_GRAVITY)?4:unlocked(g,T_TELEPORT)?2:1):1;
    int cap=65536+(helios_on(g)?8192*ship_rank(g,PROSPECTOR):0);
    int budget=min_i(area-w->scanned,min_i(cap,speedup*scan*(2+ship_rank(g,PROSPECTOR))/2));
    while(budget>0&&w->cargo<max_load&&w->scanned<area){
        if(!w->charge&&!wing_fuel(g,i))break;
        Point tile=scan_tile(w->cursor/1024);
        Pos x=mark.x+tile.x*32+(w->cursor&31);
        Pos y=mark.y+tile.y*32+((w->cursor>>5)&31);
        Chunk *page=at(&g->w,x,y);
        if(!page)break;
        Cell *row=page->c+index_in(x,y);
        int count=min_i(budget,min_i(32-(w->cursor&31),CH-((int)x&63)));
        for(int j=0;j<count&&w->cargo<max_load;j++){
            if(!w->charge&&!wing_fuel(g,i))break;
            w->cursor=(w->cursor+1)%area;budget--;
            Cell cut=row[j];
            Id id=cut.id;
            if(id!=w->raw && !(w->raw==M_COAL&&id==M_COAL_SEAM)){
                w->scanned++;
                continue;
            }
            if(!w->charge){
                p->amount[P_BATTERY]--;g->drone_packs++;w->charge=wing_pack(g);
            }
            w->charge--;w->scanned=roaming?w->scanned+1:0;
            w->source=(Point){x+j,y};
            put(&g->w,x+j,y,cell(M_AIR));w->cargo++;p->drone_ore++;
            p->harvested[mined(id)]++;
            if(y<=BELT_BOTTOM)crown_extract(g,x+j,y,cut);
            if(w->cargo<=4)effect(g,x+j,y,0,-.6f,24,mat[id].color,1);
        }
    }
    if(!w->cargo)return w->scanned>=area?W_EMPTY:W_SEARCH;
    Building *dock=&g->s.buildings[g->wing_dock[i]];
    double distance=hypot(w->source.x-dock->x-8,w->source.y-dock->y-8);
    int speed=wing_speed(g);
    w->flight=w->travel=1+(int)(distance/speed);
    return W_MINING;
}
// A stranded crew and the outpost planner must pick the same next body.
// Never claim a mine that another waypoint already occupies.
int wing_destination(const Game *g,int i,Pos *sector){
    if(i<0||i>=MAX_MARKS)return -1;
    int step=g->s.p.wing_step[i];
    int site=wing_belt(g,i,g->s.p.wings[i].raw,sector);
    if(!step||site<0)return -1;
    for(int attempt=0;attempt<MAX_MARKS;attempt++){
        *sector+=step;
        if(*sector< -BELT_SECTORS||*sector>BELT_SECTORS)return -1;
        Point q=belt_site(g->w.seed,site,*sector);
        bool busy=false;
        for(int j=0;j<MAX_MARKS;j++){
            Mark m=g->s.marks[j];
            if(m.active&&m.x==q.x&&m.y==q.y){busy=true;break;}
        }
        if(!busy)return site;
    }
    return -1;
}
static int move_route(Game *g,int i,int old){
    Progress *p=&g->s.p;Wing *w=&p->wings[i];
    Pos previous,sector;
    if(p->ground_moves[i]){
        if(!wing_fuel(g,i))return W_FUEL;
        Point q;
        if(!ground_next(g,i,p->ground_moves[i],&q))return W_RANGE;
        Mark next={q.x,q.y,true};
        int dock=choose_dock(g,next,0,0);
        if(dock<0||!depot_powered(g,&g->s.buildings[dock]))return W_RANGE;
        if(old==W_RANGE)return W_READY;
        p->amount[P_BATTERY]--;g->drone_packs++;
        p->ground_moves[i]+=p->ground_moves[i]<0?1:-1;
        if(p->guide_marks&(1<<i)){
            p->ground_site[w->raw]=q;
            p->ground_radius[w->raw]=wing_radius(g,i);
        }
        g->s.marks[i]=next;
        wing_rescan(g,i);g->wing_dock[i]=dock;
        notice(g,mat[w->raw].color,"Mine %02d   /   X %lld   /   1 pack   /   %d moves left",i+1,
            (long long)q.x,abs(p->ground_moves[i]));
        return W_READY;
    }
    if(!p->wing_step[i]||wing_belt(g,i,w->raw,&previous)<0)return W_EMPTY;
    if(!wing_fuel(g,i))return W_FUEL;
    int site=wing_destination(g,i,&sector);
    if(site<0)return W_RANGE;
    Point q=belt_site(g->w.seed,site,sector);
    Mark next={q.x,q.y,true};
    int dock=choose_dock(g,next,0,0);
    if(dock<0||!depot_powered(g,&g->s.buildings[dock]))return W_RANGE;
    // The idle wing did not draw power this tick. Request it first.
    if(old==W_RANGE)return W_READY;
    p->amount[P_BATTERY]--;g->drone_packs++;
    char expected[24];
    snprintf(expected,sizeof expected,"%s %lld",asteroids[site].name,(long long)previous);
    if(!strcmp(p->mark_name[i],expected))
        snprintf(p->mark_name[i],sizeof p->mark_name[i],"%s %lld",asteroids[site].name,(long long)sector);
    g->s.marks[i]=next;
    wing_rescan(g,i);g->wing_dock[i]=dock;
    notice(g,asteroids[site].tint,"Mine %02d   /   %s sector %lld   /   1 pack",i+1,asteroids[site].name,(long long)sector);
    return W_READY;
}
static int cycle(Game *g,int i){
    Wing *w=&g->s.p.wings[i];
    int k=g->wing_dock[i],n=w->drones;Id item=mined(w->raw);
    int cap=0;
    bool move=false;
    int *lot=&g->s.p.wing_lot[i];
    if(*lot<0)return wing_recall(g,i)?W_FULL:W_READY;
    if(!w->cargo){
        if(w->hold)return W_PAUSED;
        int r=wing_radius(g,i);
        move=w->scanned>=4*r*r;
        if(move&&!g->s.p.wing_step[i]&&!g->s.p.ground_moves[i])return W_EMPTY;
        int incoming=pending(g,item);
        if(*lot>0)cap=min_i(n,*lot);
        else if(w->goal)cap=min_i(n,w->goal-inventory(g,item)-incoming);
        else cap=n;
        if(cap<=0)return W_STOCK;
        cap=min_i(cap,free_space(g,item)-incoming);
        if(cap<=0)return W_FULL;
        if((move||!w->charge)&&!wing_fuel(g,i))return W_FUEL;
        int old=g->wing_status[i];
        if(old==W_STOCK||old==W_EMPTY||old==W_PAUSED||old==W_FUEL||old==W_FULL)return W_READY;
    }
    if(!viable(g,i,k))return W_PORT;
    Building *b=&g->s.buildings[k];
    if(move&&g->wing_status[i]==W_RANGE)return move_route(g,i,W_RANGE);
    if(!depot_powered(g,b)||!(g->wing_demand&(1u<<i)))return W_POWER;
    int *power=&g->s.p.wing_power[i];
    if(*power<FLIGHT_WORK)return b->fraction==100?W_READY:W_GRID;
    *power-=FLIGHT_WORK;
    if(move)return move_route(g,i,g->wing_status[i]);
    if(!w->cargo)return sortie(g,i,cap);
    if(w->travel>0&&--w->travel)return W_FLY;
    int delivered=stock_add(b,item,w->cargo);
    w->cargo-=delivered;w->recovered+=delivered;
    if(*lot>0&&(*lot-=delivered)==0){
        release_order(&g->s.p,i);
        *lot=-1;
        notice(g,0x82e4d5,"Mine %02d   /   %d %s delivered",i+1,w->goal,name_of(item));
    }
    if(w->cargo)return W_FULL;
    w->flight=0;
    effect(g,b->x+8,b->y+4,0,-.4f,20,0x7efed8,2);
    if(*lot<0)return wing_recall(g,i)?W_FULL:W_READY;
    return w->hold?W_PAUSED:W_READY;
}
void tick_wings(Game *g){
    if(g->s.p.sandbox||!unlocked(g,T_DRONES))return;
    // Charge every billed crew on every tick. Sampling power only on its
    // service turn can miss every pulse on a grid below 1% supply.
    Progress *p=&g->s.p;
    for(int j=0;j<MAX_MARKS;j++)if(g->wing_demand&(1u<<j)){
        int k=g->wing_dock[j];
        if(viable(g,j,k))
            p->wing_power[j]=min_i(2*FLIGHT_WORK-1,p->wing_power[j]+g->s.buildings[k].fraction);
    }
    int i=p->elapsed%MAX_MARKS;
    if(g->s.p.wings[i].drones){
        int billed=(g->wing_demand&(1u<<i))?g->s.buildings[g->wing_dock[i]].network:0;
        g->wing_status[i]=cycle(g,i);
        // After grid allocation we know which depots have power. Reroute
        // for the next tick only, so this flight pays on the correct grid.
        Wing *w=&p->wings[i];
        bool check=(p->elapsed/MAX_MARKS)%5==0;
        Pos sector;
        if(w->drones&&wing_belt(g,i,w->raw,&sector)>=0){
            // A loaded crew keeps its original destination through brownouts.
            if(w->cargo){
                if(g->wing_status[i]==W_POWER)g->wing_dock[i]=wing_depot(g,i);
            }else if(g->wing_status[i]==W_READY||check){
                g->wing_dock[i]=choose_dock(g,g->s.marks[i],wing_watts(w->drones),billed);
            }
        }else if(w->drones&&check)g->wing_dock[i]=wing_depot(g,i);
    }
    g->wing_demand=0;
}
