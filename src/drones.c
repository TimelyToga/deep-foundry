#include "drones.h"
#include "sound.h"

const char *wing_states[]={"Ready","No power","Exhausted","Stocked","Paused","Need packs",
                           "Low power","Need depot","In flight","Mining","Searching","Full"};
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
       return true;
    default:return false;
    }
}
int wing_limit(const Game *g){
    const Progress *p=&g->s.p;
    return !p->tech[T_DRONES]?0:p->tech[T_FOLD]?256+p->orbital[1]*16:
        p->tech[T_GRAVITY]?96:p->tech[T_TELEPORT]?32:8;
}
int wing_reach(const Game *g){
    const Progress *p=&g->s.p;
    return p->tech[T_FOLD]?32768:p->tech[T_GRAVITY]?8192:p->tech[T_TELEPORT]?4096:768;
}
int wing_radius(const Game *g,int i){
    const Progress *p=&g->s.p;
    int r=p->tech[T_FOLD]?2048:p->tech[T_GRAVITY]?1024:p->tech[T_TELEPORT]?512:128;
    return i>=0&&i<MAX_MARKS?(int)clamp(p->mark_radius[i],0,r):0;
}
int wing_pack(const Game *g){
    const Progress *p=&g->s.p;
    return p->tech[T_FOLD]?1536:p->tech[T_GRAVITY]?768:p->tech[T_TELEPORT]?384:96;
}
int wing_watts(int n){return n>0?4+2*n:0;}
static bool viable(const Game *g,int i,int k){
    if(k<0||k>=g->s.used)return false;
    const Building *b=&g->s.buildings[k];
    Mark m=g->s.marks[i];
    return b->kind==B_DEPOT&&!b->disabled&&!b->ghost&&
           hypot((double)(b->x+8-m.x),(double)(b->y+8-m.y))<=wing_reach(g);
}
int wing_depot(Game *g,int i){
    if(i<0||i>=MAX_MARKS||!g->s.marks[i].active||!g->placed[B_DEPOT])return -1;
    Mark m=g->s.marks[i];
    int dock=-1;double best=wing_reach(g)+.001;
    for(int j=0;j<g->s.used;j++){
        Building *b=&g->s.buildings[j];
        if(b->kind!=B_DEPOT||b->ghost||b->disabled)continue;
        double d=hypot((double)(b->x+8-m.x),(double)(b->y+8-m.y));
        if(d<best){best=d;dock=j;}
    }
    return dock;
}
void wing_rescan(Game *g,int i){
    if(i>=0&&i<MAX_MARKS){
        Wing *w=&g->s.p.wings[i];
        w->cursor=w->scanned=0;
        if(!w->cargo)g->wing_status[i]=W_READY;
    }
}
const char *wing_assign(Game *g,int i,Id raw,int drones,int goal){
    if(g->s.p.sandbox||!unlocked(g,T_DRONES))return "Research Remote construction first.";
    if(i<0||i>=MAX_MARKS||!g->s.marks[i].active||!wing_radius(g,i))
        return "Set a region width in Survey.";
    Mark m=g->s.marks[i];
    if(llabs(m.x)>LIMIT-4096||llabs(m.y)>LIMIT-4096)return "Out of survey range.";
    if(!wing_material(g,raw))return "Choose a deposit within your drill grade.";
    if(drones<1||drones>wing_limit(g))return "Choose an available fleet size.";
    if(goal<0||goal>storage_capacity(g,mined(raw)))return "That target exceeds pack capacity.";
    Wing *w=&g->s.p.wings[i];
    if(w->cargo&&raw!=w->raw)return "Wait for the loaded drones to return.";
    int n=drones-w->drones;
    if(n>inventory(g,P_DRONE))return "Fabricate more survey drones.";
    if(n<0&&-n>free_space(g,P_DRONE))return "Make room for the returning drones.";
    int dock=wing_depot(g,i);
    if(dock<0&&!w->drones)return "Build a construction depot closer to the mark.";
    g->s.p.amount[P_DRONE]-=n;
    if(w->raw!=raw){
        wing_rescan(g,i);
        w->recovered=0;
        w->raw=raw;
    }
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
    g->wing_dock[i]=-1;g->wing_status[i]=W_READY;g->wing_power[i]=0;
    chime(g,SND_REMOVE);
    return NULL;
}
bool wings_valid(Game *g){
    for(int i=0;i<MAX_MARKS;i++){
        const Wing *w=&g->s.p.wings[i];Mark m=g->s.marks[i];
        if(w->charge<0||w->charge>=1536||w->drones<0||w->drones>wing_limit(g))return false;
        if(!w->drones){
            if(w->raw||w->cargo||w->flight||w->travel||w->hold||w->goal||w->cursor||w->scanned)return false;
            continue;
        }
        int r=wing_radius(g,i),area=4*r*r;
        if(!m.active||r<32||g->s.p.sandbox||!wing_material(g,w->raw)||
           llabs(m.x)>LIMIT-4096||llabs(m.y)>LIMIT-4096||
           w->goal<0||w->goal>100000000||w->hold<0||w->hold>1||
           w->cursor<0||w->cursor>=area||w->scanned<0||w->scanned>area||
           w->cargo<0||w->cargo>512||w->flight<0||w->flight>16||w->travel<0||w->travel>w->flight||
           (!!w->flight!=!!w->cargo)||w->source.x<=-LIMIT||w->source.x>=LIMIT||
           w->source.y<=-LIMIT||w->source.y>=LIMIT)return false;
    }
    return true;
}
void power_wings(Game *g){
    if(!g->s.p.tech[T_DRONES]||g->s.p.sandbox)return;
    for(int i=0;i<MAX_MARKS;i++){
        Wing *w=&g->s.p.wings[i];
        if(!w->drones)continue;
        int k=g->wing_dock[i];
        if(!viable(g,i,k)||g->w.tick%60==(unsigned)i)k=g->wing_dock[i]=wing_depot(g,i);
        if(k<0||(!w->cargo&&(w->hold||g->wing_status[i]==W_EMPTY||g->wing_status[i]==W_STOCK||
                            g->wing_status[i]==W_FUEL||g->wing_status[i]==W_FULL)))continue;
        Building *b=&g->s.buildings[k];
        if(b->network>0 && b->fraction)g->networks[b->network].demand+=wing_watts(w->drones);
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
    int budget=min_i(area-w->scanned,2048+min_i(w->drones,128)*64);
    while(budget>0&&w->cargo<max_load&&w->scanned<area){
        if(!w->charge&&!inventory(g,P_BATTERY))break;
        Point tile=scan_tile(w->cursor/1024);
        Pos x=mark.x+tile.x*32+(w->cursor&31);
        Pos y=mark.y+tile.y*32+((w->cursor>>5)&31);
        Chunk *page=at(&g->w,x,y);
        if(!page)break;
        Cell *row=page->c+index_in(x,y);
        int count=min_i(budget,min_i(32-(w->cursor&31),CH-((int)x&63)));
        for(int j=0;j<count&&w->cargo<max_load;j++){
            if(!w->charge&&!inventory(g,P_BATTERY))break;
            w->cursor=(w->cursor+1)%area;budget--;
            Id id=row[j].id;
            if(id!=w->raw && !(w->raw==M_COAL&&id==M_COAL_SEAM)){
                w->scanned++;
                continue;
            }
            if(!w->charge){
                p->amount[P_BATTERY]--;w->charge=wing_pack(g);
            }
            w->charge--;w->scanned=0;
            w->source=(Point){x+j,y};
            put(&g->w,x+j,y,cell(M_AIR));w->cargo++;p->drone_ore++;
            p->harvested[mined(id)]++;
            if(w->cargo<=4)effect(g,x+j,y,0,-.6f,24,mat[id].color,1);
        }
    }
    if(!w->cargo)return w->scanned>=area?W_EMPTY:W_SEARCH;
    Building *dock=&g->s.buildings[g->wing_dock[i]];
    double distance=hypot(w->source.x-dock->x-8,w->source.y-dock->y-8);
    int speed=p->tech[T_FOLD]?4096:p->tech[T_GRAVITY]?1536:p->tech[T_TELEPORT]?640:280;
    w->flight=w->travel=1+(int)(distance/speed);
    return W_MINING;
}
static int cycle(Game *g,int i){
    Wing *w=&g->s.p.wings[i];
    int k=g->wing_dock[i],n=w->drones;Id item=mined(w->raw);
    int cap=0;
    if(!w->cargo){
        if(w->hold)return W_PAUSED;
        int r=wing_radius(g,i);
        if(w->scanned>=4*r*r)return W_EMPTY;
        int incoming=pending(g,item);
        if(w->goal)cap=min_i(n,w->goal-inventory(g,item)-incoming);
        else cap=n;
        if(cap<=0)return W_STOCK;
        cap=min_i(cap,free_space(g,item)-incoming);
        if(cap<=0)return W_FULL;
        if(!w->charge&&!inventory(g,P_BATTERY))return W_FUEL;
        int old=g->wing_status[i];
        if(old==W_STOCK||old==W_EMPTY||old==W_PAUSED||old==W_FUEL||old==W_FULL)return W_READY;
    }
    if(!viable(g,i,k))return W_PORT;
    Building *b=&g->s.buildings[k];
    if(!b->fraction||!b->network)return W_POWER;
    g->wing_power[i]+=b->fraction;
    if(g->wing_power[i]<100)return W_GRID;
    g->wing_power[i]-=100;
    if(!w->cargo)return sortie(g,i,cap);
    if(w->travel>0&&--w->travel)return W_FLY;
    int delivered=stock_add(b,item,w->cargo);
    w->cargo-=delivered;w->recovered+=delivered;
    if(w->cargo)return W_FULL;
    w->flight=0;
    effect(g,b->x+8,b->y+4,0,-.4f,20,0x7efed8,2);
    return w->hold?W_PAUSED:W_READY;
}
void tick_wings(Game *g){
    if(g->s.p.sandbox||!unlocked(g,T_DRONES))return;
    int i=g->s.p.elapsed%MAX_MARKS;
    if(g->s.p.wings[i].drones)g->wing_status[i]=cycle(g,i);
}
