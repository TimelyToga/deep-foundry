#include "game.h"
#include "circuit.h"
#include "sound.h"
#include "relay.h"
#include "drones.h"
#include "procure.h"
#include "freight.h"
#include "service.h"
#include "studies.h"
#include "crown.h"
#include "convoy.h"
#include "dawn.h"
#include "helios.h"
#include <stdarg.h>

void notice(Game *g,Color color,const char *fmt,...){
    if(g->silent)return;
    char buf[sizeof(g->log[0].text)];
    va_list args;va_start(args,fmt);vsnprintf(buf,sizeof(buf),fmt,args);va_end(args);
    if(strcmp(g->log[0].text,buf)){
        memmove(g->log+1,g->log,sizeof(Log)*(LOG_N-1));
        snprintf(g->log[0].text,sizeof(g->log[0].text),"%s",buf);
    }
    g->log[0].color=color;
    g->log[0].ticks=104;
}
void effect(Game *g,double x,double y,float vx,float vy,int ticks,Color color,int kind){
    if(g->silent)return;
    g->fx[g->fx_head]=(Fx){x,y,vx,vy,(float)ticks,(float)ticks,color,kind};
    g->fx_head=(g->fx_head+1)%MAX_FX;
}
void chime(Game *g,int event){if(!g->silent)sound_play(event,0);}
void game_init(Game *g,uint32_t seed,int terrain,bool sandbox){
    memset(g,0,sizeof(*g));
    world_init(&g->w,seed,terrain);define_catalog();
    g->s.p.tech[T_FREE]=true;g->s.p.sandbox=sandbox;g->w.creative=sandbox;
    g->s.p.scenario=-1;
    if(sandbox){
        g->s.p.tier=TIERS-1;
        memset(g->s.p.tech,1,sizeof(g->s.p.tech));
    }else{
        g->s.p.amount[M_WOOD]=32;
    }
    g->s.bot=(Robot){.x=38,.y=terrain==FLAT?64:0,.hp=100,.jet=100,.facing=1,.grounded=1};
    g->power_dirty=true;g->crown_depot=g->dawn_depot=-1;
    g->focus_rx=340;g->focus_ry=213;
}
void game_free(Game *g){finish_autosave(g,true);factory_free(g);world_free(&g->w);}
float sky_daylight(uint32_t tick){
    return (float)fmax(0,cos((tick%10800)/10800.*6.28318530718));
}
int storage_capacity(Game *g,Id id){
    if(g->s.p.sandbox)return 100000000;
    int scale=1+unlocked(g,T_HARVEST)+2*unlocked(g,T_LOGISTICS)+4*unlocked(g,T_NETWORK)
              +8*unlocked(g,T_DRONES)+16*unlocked(g,T_QUANTUM);
    if(project_done(g,6))scale*=2;
    int64_t extra=(int64_t)g->placed[B_CRATE]*(project_done(g,0)?512:256)+(int64_t)g->placed[B_DEPOT]*1024;
    int64_t bank=(id<MAT_COUNT?512:128)+extra*(installed(g,C_VAULT)?4:1);
    return (int)fmin(100000000,bank*scale*(1LL+g->s.p.orbital[2])*(1+ship_rank(g,CARRIER)));
}
int free_space(Game *g,Id id){
    int space=storage_capacity(g,id)-inventory(g,id);
    // Reserved materials still need room if their job is cancelled.
    for(int i=0;i<g->s.job_count;i++)space-=g->s.jobs[i].held[id];
    return max_i(0,space);
}
int reach(Game *g){
    return g->s.p.sandbox?8192:116+24*unlocked(g,T_HARVEST)+45*unlocked(g,T_NETWORK)+170*unlocked(g,T_DRONES)+340*unlocked(g,T_FIELD)+96*g->s.p.orbital[2]+64*project_done(g,1);
}
static bool clear_robot(World *w,double x,double y);
static bool landing(World *w,Pos *x,Pos *y);
bool travel(Game *g,Pos x,Pos y){
    Progress *p=&g->s.p;
    if(llabs(x)>LIMIT-8192||llabs(y)>LIMIT-8192)return false;
    if(!p->sandbox){
        bool home=x==38&&y==0;
        if(!home&&!unlocked(g,T_TELEPORT)){notice(g,0xf6b56e,"Research fold gates to travel to marks");return false;}
        if(home&&g->w.terrain==PLANET&&!landing(&g->w,&x,&y)){
            notice(g,0xff9167,"No clear landing near Hub   /   Leave a cool ledge by the surface");
            return false;
        }
        if(!clear_robot(&g->w,x,y)){
            int lift=1;while(lift<=96&&!clear_robot(&g->w,x,y-lift))++lift;
            if(lift>96){notice(g,0xff9167,"Landing zone blocked");return false;}
            y-=lift;
        }
        if(p->transport_cooldown>0){notice(g,0xf6b56e,"Drive charging - %ds",(p->transport_cooldown+29)/30);return false;}
        if(!home){
            if(!p->fold_charge&&!inventory(g,P_BATTERY)){notice(g,0xf6b56e,"A fold jump needs a cell pack");return false;}
            if(!p->fold_charge){
                p->amount[P_BATTERY]--;
                p->fold_charge=((project_done(g,5)?4:1)+ship_rank(g,SAILSHIP))*(1+dawn_reward(g,VIRIDIA));
            }
            p->fold_charge--;
        }
        if(home&&g->rubble_trip)set_rubble_trip(g,false);
        p->transport_cooldown=dawn_reward(g,VIRIDIA)?30:installed(g,C_CORRIDOR)?60:unlocked(g,T_TELEPORT)?240:project_done(g,2)?300:900;
    }
    warp(g,x,y);
    if(!p->sandbox)g->s.bot.jet=0;
    return true;
}
bool ride(Game *g,int k){
    Progress *p=&g->s.p;
    if(k<0||k>=TIERS||!linked(g,k)||g->w.terrain!=PLANET||p->sandbox)return false;
    Point q=p->relay[k];
    if(!at_terminal(g)||at_relay(g,q)||p->transport_cooldown>0)return false;
    const Stack *fare=&relays[k].fare;
    if(!afford(g,fare,1,1)||llabs(q.x)>LIMIT-8192||llabs(q.y)>LIMIT-8192)return false;
    // A visit never clears a player construction. Require a clear, cool pad and
    // a floor before consuming fuel, even if the player dismantled the station.
    int support=0;
    for(int i=-3;i<=3;i++){
        if(rigid(matter(&g->w,q.x+i,q.y)))support++;
        for(int j=1;j<=15;j++){
            Cell v=read_cell(&g->w,q.x+i,q.y-j);
            if(v.id && (mat[v.id].state!=GAS || has(v.id,TOXIC|HOT) || v.t>170 || v.t< -65)){
                notice(g,0xff9167,"Clear the landing pad at %s",relays[k].name);return false;
            }
        }
    }
    if(support<3){notice(g,0xff9167,"Repair the landing pad at %s",relays[k].name);return false;}
    pay(g,fare,1,1);p->rides++;
    p->transport_cooldown=link_count(g)==TIERS?45:90;
    warp(g,q.x,q.y);
    g->s.bot.jet=0;g->remote_view=false;
    if(p->path_to==k+1)p->path_to=0;
    return true;
}
void warp(Game *g,Pos x,Pos y){
    if(llabs(x)>LIMIT-8192||llabs(y)>LIMIT-8192)return;
    Robot *b=&g->s.bot;
    burst(&g->w,(Pos)b->x,(Pos)b->y-6,13,0x7fffee);
    b->x=(double)x;b->y=(double)y;b->vx=b->vy=0;b->jet=100;
    b->damage=0;
    ++g->s.p.dives;
    chime(g,SND_WARP);
    for(int j=0;j<42;j++){
        double a=j*6.283185/42;
        effect(g,x,y-8,2*cos(a),2*sin(a),17,0x67f4ea,0);
    }
}

static unsigned bucket(Pos x,Pos y){return hash2(x/TILE,y/TILE,101)&(SITE_BUCKETS-1);}
static void index_site(Game *g,int i){
    Building *b=&g->s.buildings[i];
    int *head=&g->site_head[bucket(b->x,b->y)];
    g->site_next[i]=*head;*head=i+1;
}
static void unindex(Game *g,Building *b){
    int *link=&g->site_head[bucket(b->x,b->y)];
    int index=(int)(b-g->s.buildings);
    while(*link&&*link!=index+1)link=&g->site_next[*link-1];
    if(*link)*link=g->site_next[index];
    g->free_hint=min_i(g->free_hint,index);
    if(!b->ghost)g->placed[b->kind]--;
}
static int requested(const Game *g,int i){
    return g->s.p.wanted[i>>2] >> (2*(i&3)) & 3;
}
static void set_requested(Game *g,int i,int level){
    g->upgrades+=!!level-!!requested(g,i);
    int shift=2*(i&3);
    g->s.p.wanted[i>>2]=(g->s.p.wanted[i>>2]&~(3<<shift))|(level<<shift);
}
int target_level(const Game *g,const Building *b){
    return max_i(b->level,requested(g,(int)(b-g->s.buildings)));
}
bool want_level(Game *g,Building *b,int level){
    if(!b||!b->kind||level<0||level>3||(!b->ghost&&level<=b->level))return false;
    set_requested(g,(int)(b-g->s.buildings),level);
    return true;
}
bool excavating(const Building *b){return b&&b->ghost&&b->target==1;}
void rebuild_sites(Game *g){
    memset(g->site_head,0,sizeof(g->site_head));
    memset(g->placed,0,sizeof(g->placed));
    g->free_hint=g->s.used;
    g->plans=g->excavations=g->upgrades=g->next_plan=g->upgrade_cursor=0;
    for(int i=0;i<g->s.used;i++){
        Building *b=&g->s.buildings[i];
        if(!b->kind){g->free_hint=min_i(g->free_hint,i);continue;}
        index_site(g,i);if(!b->ghost)g->placed[b->kind]++;
        g->plans+=b->ghost;
        g->excavations+=excavating(b);
        g->upgrades+=requested(g,i)>0;
    }
    // Site zero may be a valid depot. Rebuild destinations before the
    // first grid calculation so every flight resumes on its own grid.
    for(int i=0;i<MAX_MARKS;i++)
        g->wing_dock[i]=g->s.p.wings[i].drones?wing_depot(g,i):-1;
    g->crown_depot=g->s.p.crown_project?crown_depot(g,g->s.p.crown_project-1,g->s.p.crown_sector):-1;
    g->power_dirty=true;
}
Building *building_at(Game *g,Pos x,Pos y){
    x=snap(x);y=snap(y);
    for(int link=g->site_head[bucket(x,y)];link;link=g->site_next[link-1]){
        Building *b=&g->s.buildings[link-1];
        if(b->x==x&&b->y==y)return b;
    }
    return NULL;
}
Building *first_machine(Game *g,int kind){
    for(int i=0;i<g->s.used;i++){
        Building *b=&g->s.buildings[i];
        if(b->kind==kind&&!b->ghost&&!b->disabled)return b;
    }
    return NULL;
}
static const char *permitted(Game *g,int kind,Pos x,Pos y){
    if(kind<=B_NONE||kind>=B_COUNT)return "Select a machine";
    if(llabs(x)>LIMIT-8192||llabs(y)>LIMIT-8192)return "Beyond survey range";
    if(!unlocked(g,machines[kind].tech))return "Research required";
    if(g->w.terrain==PLANET&&x>=-32&&x<32&&y>=-48&&y<0)return "Hub clearance";
    return NULL;
}
static bool needs_cut(Id id){
    return (rigid(id)&&!has(id,PLANT))||id==M_WOOD||id==M_RESIN_WOOD||loose(id);
}
// A casing can lift a shallow puddle onto its roof. Collect destinations in
// the preflight so a preview, an unpaid ghost or a full site index moves nothing.
// Allow three layers of standing water plus scattered drops from a
// shower. Four complete layers or a deep column still need draining.
enum { PUDDLE=3, MAX_RAIN=(PUDDLE+1)*TILE-1 };
typedef struct {
    int n;
    struct { Cell drop; uint8_t col, height; } rain[MAX_RAIN];
} Roof;
static const char *footprint(Game *g,int kind,Pos x,Pos y,Roof *roof){
    roof->n=0;
    const char *why=permitted(g,kind,x,y);
    if(why)return why;
    if(!g->s.p.sandbox){
        for(int i=0;i<TILE;i++){
            int above=0,drops=0;
            for(int j=0;j<TILE;j++){
                Cell c=read_cell(&g->w,x+i,y+j);
                if(!c.id)continue;
                if(!diggable(c.id,rank_of(g)))return "A harder drill is needed";
                if(c.id==M_WATER){
                    if(++drops>2*PUDDLE||roof->n==MAX_RAIN)return "Deep water - drain the site first";
                    Id dst;
                    do{
                        if(++above>2*PUDDLE)return "Deep water - drain the site first";
                        dst=matter(&g->w,x+i,y-above);
                    }while(dst==M_WATER);
                    if(dst)return "No room for water above the site";
                    roof->rain[roof->n].drop=c;
                    roof->rain[roof->n].col=i;
                    roof->rain[roof->n++].height=above;
                }else if(needs_cut(c.id))return "Dig a clear 16 x 16 site first";
            }
        }
    }
    return NULL;
}
const char *can_build(Game *g,int kind,Pos x,Pos y){
    x=snap(x);y=snap(y);
    if(building_at(g,x,y))return "Occupied";
    Roof roof;
    const char *error=footprint(g,kind,x,y,&roof);
    if(error)return error;
    if(!g->s.p.sandbox&&!afford(g,machines[kind].cost,3,1))return "Plan only - missing parts";
    return NULL;
}
bool loose_rubble(Id id){
    return id==M_STONE||id==M_GNEISS||id==M_GRANITE||id==M_GRAVEL||id==M_SANDSTONE||id==M_SOIL;
}
void set_rubble_trip(Game *g,bool on){
    g->rubble_trip=on&&!g->s.p.sandbox;
    g->rubble_deep=g->rubble_trip&&g->s.bot.y>=64;
}
static bool discard_cut(Game *g,Id id){
    return g->s.p.discard_excess[id]||(g->rubble_trip&&loose_rubble(id));
}
Id blocked_drill(Game *g){
    Id id=g->drill_full;
    return id&&!discard_cut(g,id)&&!free_space(g,id)?id:0;
}
static bool mine_cell(Game *g,Id raw){
    if(g->s.p.sandbox)return true;
    if(!raw||raw==M_FRAME)return false;
    Id item=mined(raw);
    if(!free_space(g,item)){
        if(discard_cut(g,item))return true;
        if(!g->drill_full)g->drill_full=item;
        g->drill_warning=240;
        return false;
    }
    gain(g,item,1);
    ++g->s.p.harvested[item];
    return true;
}
static void materialize(Game *g,Building *b,const Roof *roof){
    for(int i=0;i<roof->n;i++)
        put(&g->w,b->x+roof->rain[i].col,b->y-roof->rain[i].height,roof->rain[i].drop);
    int k=b->kind;
    if(!g->s.p.sandbox)pay(g,machines[k].cost,3,1);
    if(b->ghost){g->plans--;g->excavations-=excavating(b);}
    b->target=b->progress=0;
    b->ghost=false;g->power_dirty=true;g->placed[k]++;
    for(int j=0;j<TILE;j++)for(int i=0;i<TILE;i++){
        Pos x=b->x+i,y=b->y+j;
        put(&g->w,x,y,cell(M_FRAME));
    }
    for(int i=0;i<TILE;i+=2)effect(g,b->x+i,b->y,-.25f+.03f*i,-.9f,12,0xffcf79,1);
}
static Building *reserve_site(Game *g,int kind,Pos x,Pos y,int dir,bool ghost,const Roof *roof){
    int i=g->free_hint;while(i<g->s.used&&g->s.buildings[i].kind)++i;
    if(i>=MAX_BUILDINGS){notice(g,0xff9373,"Machine limit reached");return NULL;}
    if(i==g->s.used)++g->s.used;
    Building *b=&g->s.buildings[i];
    *b=(Building){.x=x,.y=y,.kind=kind,.dir=dir&3,.recipe=-1,.fraction=machines[kind].watts?0:100,.ghost=ghost};
    index_site(g,i);g->free_hint=i+1;
    if(ghost)g->plans++;
    else materialize(g,b,roof);
    return b;
}
Building *place(Game *g,int kind,Pos x,Pos y,int dir,bool allow_ghost){
    x=snap(x);y=snap(y);
    Roof roof;
    if(building_at(g,x,y)||footprint(g,kind,x,y,&roof))return NULL;
    bool ghost=!g->s.p.sandbox&&!afford(g,machines[kind].cost,3,1);
    if(ghost&&!allow_ghost)return NULL;
    return reserve_site(g,kind,x,y,dir,ghost,&roof);
}
int excavation_batch(const Game *g){
    const Progress *p=&g->s.p;
    int sites=(p->tech[T_FOLD]?48:p->tech[T_FIELD]?24:p->tech[T_QUANTUM]?12:p->tech[T_DRONES]?4:2)+p->orbital[2];
    return sites*(installed(g,C_YARD)?4:1);
}
uint32_t excavation_cost(Game *g,int sites){
    int pack=excavation_batch(g);
    int old=g->excavations-g->s.p.excavation_credit;
    int total=max_i(0,old+bound(sites,0,MAX_BUILDINGS));
    return (total+pack-1)/pack - (max_i(0,old)+pack-1)/pack;
}
static const char *check_dig(Game *g,int kind,Pos x,Pos y,bool local,const Building *plan){
    x=snap(x);y=snap(y);
    if(g->s.p.sandbox||!unlocked(g,T_ROBOTICS))return "Research robotics first";
    const char *why=permitted(g,kind,x,y);
    if(why)return why;
    if(building_at(g,x,y)!=plan)return "Occupied";
    if(local&&hypot(x+8-g->s.bot.x,y+8-g->s.bot.y+8)>reach(g))return "Out of reach";
    bool blocked=false;
    Chunk *ch=at(&g->w,x,y);
    if(!ch)return "Beyond survey range";
    Cell *site=ch->c+index_in(x,y);
    for(int j=0;j<TILE;j++)for(int i=0;i<TILE;i++){
        Id id=site[j*CH+i].id;
        if(id&&!diggable(id,rank_of(g)))return "A harder drill is needed";
        blocked|=needs_cut(id);
    }
    return blocked?NULL:"Already clear";
}
const char *can_excavate(Game *g,int kind,Pos x,Pos y){
    return check_dig(g,kind,x,y,true,NULL);
}
const char *check_plan_site(Game *g,int kind,Pos x,Pos y,bool allow_cut,bool *needs_dig){
    x=snap(x);y=snap(y);
    *needs_dig=false;
    if(building_at(g,x,y))return "Occupied";
    Roof roof;
    const char *why=footprint(g,kind,x,y,&roof);
    if(!why||!allow_cut)return why;
    why=check_dig(g,kind,x,y,false,NULL);
    *needs_dig=!why;
    return why;
}
// Only called after the appropriate checks for local or depot construction.
// A ghost stores no prepaid parts. Installation rechecks the materials and site.
Building *queue_plan_site(Game *g,int kind,Pos x,Pos y,int dir,int level,bool needs_dig){
    x=snap(x);y=snap(y);
    if(level<0||level>3||permitted(g,kind,x,y)||building_at(g,x,y))return NULL;
    Building *b=reserve_site(g,kind,x,y,dir,true,NULL);
    if(b){
        if(needs_dig){b->target=1;g->excavations++;}
        want_level(g,b,level);
    }
    return b;
}
Building *plan_excavation(Game *g,int kind,Pos x,Pos y,int dir,int level){
    if(can_excavate(g,kind,x,y))return NULL;
    return queue_plan_site(g,kind,x,y,dir,level,true);
}
// The site is already reserved. Keep the original plan, settings and bill.
// Only the normal construction pass may dig, collect or spend anything.
const char *order_clearance(Game *g,Building *b,bool commit){
    if(!b||!b->kind||!b->ghost||excavating(b))return "Choose an unexcavated plan";
    const char *why=check_dig(g,b->kind,b->x,b->y,!unlocked(g,T_DRONES),b);
    if(why)return why;
    Roof roof;
    if(!footprint(g,b->kind,b->x,b->y,&roof))return "Already clear";
    if(commit){b->target=1;b->progress=0;g->excavations++;}
    return NULL;
}
// Preflight a full tile before digging. Any shortage leaves the terrain, pack,
// and fuel unchanged. The paid machine casing replaces the excavated cells
// immediately, so a river cannot refill the site between actions.
static Id survey_cut(Game *g,const Building *b,int *count,Id *items,int *n,Id *obstacle){
    Chunk *ch=at(&g->w,b->x,b->y);if(!ch)return MAT_COUNT;
    Cell *site=ch->c+index_in(b->x,b->y);
    for(int j=0;j<TILE;j++)for(int i=0;i<TILE;i++){
        Id raw=site[j*CH+i].id;
        if(!raw)continue;
        if(!diggable(raw,rank_of(g))){*obstacle=raw;return MAT_COUNT;}
        if(needs_cut(raw)&&(!*obstacle||*obstacle==M_WATER))*obstacle=raw;
        Id id=mined(raw);
        if(!count[id]++)items[(*n)++]=id;
    }
    if(!*obstacle||!excavating(b))return 0;
    Progress *p=&g->s.p;
    // The machine's bill may also contain a cell pack.
    int packs=0;
    for(int i=0;i<3;i++)if(machines[b->kind].cost[i].id==P_BATTERY)packs+=machines[b->kind].cost[i].n;
    if(!p->excavation_credit)packs++;
    if(automation_stock(g,P_BATTERY)<packs)return P_BATTERY;
    for(int i=0;i<*n;i++){
        Id id=items[i];
        int space=free_space(g,id);
        if(space<count[id]&&!p->discard_excess[id])return id;
        count[id]=min_i(count[id],space);
    }
    return 0;
}
const char *plan_obstruction(Game *g,const Building *b){
    return plan_status(g,b,NULL);
}
const char *plan_status(Game *g,const Building *b,Id *shortage){
    if(shortage)*shortage=0;
    if(!b||!b->kind||!b->ghost||g->s.p.sandbox)return NULL;
    const char *error=permitted(g,b->kind,b->x,b->y);
    if(error)return error;
    if(!excavating(b)){
        Roof roof;
        if(!footprint(g,b->kind,b->x,b->y,&roof))return NULL;
    }else if(!unlocked(g,T_ROBOTICS))return "Research Servo control";
    int count[MAT_COUNT]={0},n=0;Id items[TILE*TILE],obstacle=0;
    Id hold=survey_cut(g,b,count,items,&n,&obstacle);
    if(shortage&&hold!=MAT_COUNT)*shortage=hold;
    static _Thread_local char reason[96];
    if(hold==MAT_COUNT){
        if(!obstacle)return "Site unavailable";
        if(obstacle==M_FRAME)return "Blocked by machine casing";
        snprintf(reason,sizeof reason,"%s needs drill grade %d",name_of(obstacle),mat[obstacle].hardness);
    }else if(hold==P_BATTERY)return "Need a cell pack above reserve";
    else if(hold)snprintf(reason,sizeof reason,"Make room for %s",name_of(hold));
    else if(obstacle&&!excavating(b))snprintf(reason,sizeof reason,"Blocked by %s",name_of(obstacle));
    else return NULL;
    return reason;
}
static bool cut_site(Game *g,Building *b){
    if(!unlocked(g,T_ROBOTICS))return false;
    int count[MAT_COUNT]={0},n=0;Id items[TILE*TILE],obstacle=0;
    b->progress=survey_cut(g,b,count,items,&n,&obstacle);
    if(b->progress){
        if(b->progress<MAT_COUNT&&!g->full_warning){
            notice(g,0xffc575,"Plans waiting for %s space. Manage excess in Pack.",name_of(b->progress));
            g->full_warning=210;
        }
        return false;
    }
    if(!obstacle)return true;
    Progress *p=&g->s.p;
    if(!p->excavation_credit){
        p->amount[P_BATTERY]--;p->excavation_credit=excavation_batch(g);
    }
    p->excavation_credit--;p->cleared_sites++;
    for(int i=0;i<n;i++){
        Id id=items[i];
        if(count[id]){gain(g,id,count[id]);p->harvested[id]+=count[id];}
    }
    return true;
}
static void advance_ghosts(Game *g){
    int n=g->s.used;
    if(!n||(!g->plans&&!g->upgrades))return;
    bool drones=unlocked(g,T_DRONES);
    int budget=installed(g,C_YARD)?32:drones?8:unlocked(g,T_LOGISTICS)?3:1;
    int probes=2*budget+12;
    for(int i=0;i<n&&g->plans&&probes&&budget;i++){
        if(g->next_plan>=n)g->next_plan=0;
        Building *b=&g->s.buildings[g->next_plan++];
        if(!b->kind||!b->ghost)continue;
        if(!drones && hypot(g->s.bot.x-b->x-8,g->s.bot.y-b->y-16)>reach(g))continue;
        const Stack *parts=machines[b->kind].cost;
        if(!afford(g,parts,3,1))continue;
        if(g->s.p.reserve_packs){
            int packs=0;
            for(int j=0;j<3;j++)if(parts[j].id==P_BATTERY)packs+=parts[j].n;
            if(packs>automation_stock(g,P_BATTERY))continue;
        }
        probes--;
        Roof roof={0};
        if(excavating(b)){
            if(!cut_site(g,b))continue;
        }else if(footprint(g,b->kind,b->x,b->y,&roof))continue;
        materialize(g,b,&roof);chime(g,SND_BUILD);
        budget--;
    }
    // Upgrade only with surplus plates. Otherwise a large plan can starve
    // its own unbuilt sites by spending their construction budget first.
    if(!g->upgrades||inventory(g,P_PLATE)<2)return;
    int spare=inventory(g,P_PLATE);
    if(g->plans)for(int i=0;i<n;i++){
        Building *b=&g->s.buildings[i];if(!b->ghost)continue;
        const Stack *bill=machines[b->kind].cost;
        for(int j=0;j<3;j++)if(bill[j].id==P_PLATE)spare-=bill[j].n;
        if(spare<2)return;
    }
    for(int j=0;j<n&&spare>=2&&budget;j++){
        if(g->upgrade_cursor>=n)g->upgrade_cursor=0;
        int i=g->upgrade_cursor++,level=requested(g,i);
        if(!level)continue;
        Building *b=&g->s.buildings[i];
        if(!b->kind||b->level>=level){set_requested(g,i,0);continue;}
        if(b->ghost||(!drones&&hypot(g->s.bot.x-b->x-8,g->s.bot.y-b->y-16)>reach(g)))continue;
        int price=2*(b->level+1);
        if(spare>=price&&upgrade_machine(g,b)){spare-=price;budget--;}
    }
}
static void refund(Game *g,Stack a){if(a.id&&a.n)gain(g,a.id,a.n);}
bool may_remove(Game *g,Building **sites,int count){
    if(g->s.p.sandbox)return true;
    int64_t add[ITEM_COUNT]={0};
    int crates=0,depots=0;
    for(int n=0;n<count;n++){
        Building *b=sites[n];
        if(!b||!b->kind)return false;
        if(b->ghost)continue;
        for(int i=0;i<STOCK;i++)add[b->slots[i].id]+=b->slots[i].n;
        add[b->cargo.id]+=b->cargo.n;
        for(int i=0;i<3;i++){
            Stack s=machines[b->kind].cost[i];
            add[s.id]+=s.n;
        }
        add[P_PLATE]+=b->level*(b->level+1);
        crates+=b->kind==B_CRATE;
        depots+=b->kind==B_DEPOT;
    }
    // Preflight the entire action including the storage it would remove.
    g->placed[B_CRATE]-=crates;g->placed[B_DEPOT]-=depots;
    Id overflow=0;
    for(int i=1;i<ITEM_COUNT;i++){
        if(!crates&&!depots&&!add[i])continue;
        int64_t total=inventory(g,i)+add[i];
        for(int j=0;j<g->s.job_count;j++)total+=g->s.jobs[j].held[i];
        if(total>storage_capacity(g,i)){overflow=i;break;}
    }
    g->placed[B_CRATE]+=crates;g->placed[B_DEPOT]+=depots;
    if(overflow)notice(g,0xffc373,"Make room for %s first. Empty stock or add another crate.",name_of(overflow));
    return !overflow;
}
bool remove_building(Game *g,Building *b){
    if(!b||!b->kind||!may_remove(g,&b,1))return false;
    if(!b->ghost){
        for(int j=g->s.job_count-1;j>=0;j--)if(g->s.jobs[j].station==(b-g->s.buildings))cancel_job(g,j);
        for(int i=0;i<STOCK;i++)refund(g,b->slots[i]);
        refund(g,b->cargo);
        if(!g->s.p.sandbox){
            for(int j=0;j<3;j++)refund(g,machines[b->kind].cost[j]);
            if(b->level)gain(g,P_PLATE,b->level*(b->level+1));
        }
        for(int j=0;j<TILE;j++)for(int i=0;i<TILE;i++)
            if(matter(&g->w,b->x+i,b->y+j)==M_FRAME)put(&g->w,b->x+i,b->y+j,cell(M_AIR));
    }
    g->plans-=b->ghost;g->excavations-=excavating(b);
    set_requested(g,(int)(b-g->s.buildings),0);
    unindex(g,b);*b=(Building){0};g->power_dirty=true;
    while(g->s.used&&!g->s.buildings[g->s.used-1].kind)--g->s.used;
    return true;
}
bool upgrade_machine(Game *g,Building *b){
    if(!b||!b->kind||b->ghost||b->level>=3)return false;
    int cost=2*(b->level+1);
    if(!g->s.p.sandbox){
        if(rank_of(g)<1+2*b->level || inventory(g,P_PLATE)<cost)return false;
        g->s.p.amount[P_PLATE]-=cost;
    }
    ++b->level;
    int index=(int)(b-g->s.buildings);
    if(b->level>=requested(g,index))set_requested(g,index,0);
    g->power_dirty=true;chime(g,SND_BUILD);return true;
}
static int drill_stroke(Game *g,Pos x,Pos y,int radius,bool boost,bool shaft){
    int n=0;World *w=&g->w;
    Progress *p=&g->s.p;
    g->drill_full=0;
    // Soft material clears at full brush width. The powered tip cuts
    // harder ore at the centre first. Automated bores run continuously.
    int effort=32+12*unlocked(g,T_HARVEST)+16*unlocked(g,T_BORE);
    int charge_limit=project_done(g,6)?64:32;
    radius=bound(radius,0,48);
    for(int ring=0;ring<=radius;ring++)
    for(int j=-ring;j<=ring;j++)for(int i=-ring;i<=ring;i++){
        if(abs(i)!=ring&&abs(j)!=ring)continue;
        if(shaft ? (j< -1||j>2) : (i*i+j*j>radius*radius))continue;
        Id id=matter(w,x+i,y+j);
        if(!id||id==M_FRAME||(!p->sandbox&&!diggable(id,rank_of(g))))continue;
        bool assisted=false;
        int cost=0;
        if(!p->sandbox&&has(id,VEIN)){
            cost=ore_load(mat[id].hardness)/2;
            if(effort<cost){
                if(!charge_limit||!boost||!unlocked(g,T_CELLS)||(!p->drill_charge&&!inventory(g,P_BATTERY)))continue;
                assisted=true;
            }
        }
        if(!mine_cell(g,id))continue;
        if(assisted){
            if(!p->drill_charge){
                p->amount[P_BATTERY]--;p->drill_charge=128;
                notice(g,0x9adcef,"Powered drill  /  -1 cell pack");
            }
            p->drill_charge--;charge_limit--;
        }else effort-=cost;
        put(w,x+i,y+j,cell(M_AIR));
        uint32_t h=hash2(x+i,y+j,w->tick);
        if((h&7u)==0)effect(g,x+i,y+j,(float)unit(h)*1.6f-.8f,-(float)(h%18)*.1f,8+(h%9),mat[id].color,1);
        ++n;
    }
    if(n)g->s.bot.tool=3;
    return n;
}
int cut_with_drill(Game *g,Pos x,Pos y,int radius,bool boost){
    return drill_stroke(g,x,y,radius,boost,false);
}
int cut_shaft(Game *g,int radius,bool boost){
    if(radius<3)return 0;
    // A 7-wide circular head is only wide enough at its equator. Under
    // the robot, cut four rows of seven instead of a 29-pixel disc.
    Pos x=(Pos)floor(g->s.bot.x),y=(Pos)floor(g->s.bot.y);
    return drill_stroke(g,x,y+radius/2,radius,boost,radius==3);
}
int dig(Game *g,Pos x,Pos y,int radius){return cut_with_drill(g,x,y,radius,false);}
bool spray(Game *g,Pos x,Pos y,int radius,Id id){
    return spray_configured(g,x,y,radius,id,0,0);
}
bool spray_configured(Game *g,Pos x,Pos y,int radius,Id id,int mode,int turn){
    if(!id||id>=MAT_COUNT||id==M_FRAME)return false;
    Cell sample=circuit_cell(id,mode,turn);
    if(!g->s.p.sandbox){
        if(id==M_COPY&&circuit_setting(sample)==LOOM_PAIR)return false;
        sample=deposited(sample);
    }
    bool painted=false;
    for(int j=-radius;j<=radius;j++)for(int i=-radius;i<=radius;i++){
        if(i*i+j*j>radius*radius)continue;
        if(!g->s.p.sandbox && inventory(g,id)<1)return painted;
        Id old=matter(&g->w,x+i,y+j);
        if(old)continue;
        put(&g->w,x+i,y+j,sample);painted=true;
        if(!g->s.p.sandbox)--g->s.p.amount[id];
    }
    return painted;
}

// The robot walks in front of machines and plants. A 7x15 collision box is
// integrated in substeps so a one-cell glass ledge catches even a fast fall.
static bool blocking(World *w,Pos x,Pos y,Id m){
    if(m==M_GRASS||m==M_HONEY)return !natural_plant(w,x,y,m);
    if(m==M_BARK||m==M_WOOD||m==M_RESIN_WOOD)return natural_plant(w,x,y,m);
    return m!=M_FRAME&&!has(m,PLANT)&&(rigid(m)||mat[m].state==POWDER);
}
static bool obstacle(World *w,Pos x,Pos y){return blocking(w,x,y,matter(w,x,y));}
static bool clear_robot(World *w,double x,double y){
    Pos X=(Pos)floor(x),Y=(Pos)floor(y);
    for(int i=-3;i<=3;i++){
        if(obstacle(w,X+i,Y-1)||obstacle(w,X+i,Y-15))return false;
    }
    for(int j=2;j<15;j++){
        if(obstacle(w,X-3,Y-j)||obstacle(w,X+3,Y-j))return false;
    }
    return true;
}
// A player often drills straight through the default recall point. Pick solid
// footing in the Hub area first. Never dig out a landing or cover the shaft.
static bool footing(World *w,Pos x,Pos y){
    int support=0;
    for(int i=-3;i<=3;i++){
        Cell c=read_cell(w,x+i,y);
        bool firm=rigid(c.id)&&blocking(w,x+i,y,c.id)&&!has(c.id,HOT|TOXIC)&&c.t>=-65&&c.t<=170;
        if(firm)support++;
        if(!i&&!firm)return false;
    }
    if(support<4)return false;
    // A storm can wet every ledge while the player is off-world. Keep
    // the hull clear of deep water, but let drops and shallow rain pass.
    for(int i=-3;i<=3;i++){
        int water=0;
        for(int j=1;j<=15;j++){
            Cell c=read_cell(w,x+i,y-j);
            if(c.id==M_WATER&&c.t>=0&&c.t<=65&&++water<=4)continue;
            if(blocking(w,x+i,y-j,c.id)||has(c.id,HOT|TOXIC)||c.t>170||c.t< -65||
               c.id==M_ACID||c.id==M_NEGATIVE||mat[c.id].state==LIQUID)return false;
        }
    }
    return true;
}
static bool landing(World *w,Pos *x,Pos *y){
    // Prefer the standard pad. Search by distance so a neighbouring ledge
    // wins over a landing partway down a deep shaft or on an orbital base.
    for(int ring=0;ring<=96;ring++){
        for(int dy=-min_i(ring,50);dy<=min_i(ring,26);dy++){
            int dx=ring-abs(dy);
            if(dx>53)continue;
            for(int side=-1;side<=1;side+=2){
                Pos u=38+side*dx;
                if(footing(w,u,dy)){*x=u;*y=dy;return true;}
                if(!dx)break;
            }
        }
    }
    return false;
}
static void motion(Game *g,int ax,int ay,bool thrust){
    Robot *b=&g->s.bot;World *w=&g->w;Progress *p=&g->s.p;
    if(b->damage)b->damage--;
    if(b->tool)b->tool--;
    if(p->transport_cooldown>0)--p->transport_cooldown;
    if(p->sandbox){b->x+=ax*4.6;b->y+=ay*4.6;return;}
    bool jets=unlocked(g,T_JETS),lift=unlocked(g,T_GRAVITY);
    Cell body=read_cell(w,(Pos)floor(b->x),(Pos)floor(b->y)-7);
    bool swim=mat[body.id].state==LIQUID;
    float maxspeed=(jets?3.1:2.05)+(lift?2:0)+unlocked(g,T_MOTORS)*.65;
    if(swim)maxspeed*=.6;
    if(ax)b->facing=ax>0;
    b->vx+=(ax*maxspeed-b->vx)*(ax?.34:.45);
    if(!ax&&fabs(b->vx)<.025)b->vx=0;
    if(unlocked(g,T_SHIELDS)&&b->damage==0)b->shield=(float)fmin(100,b->shield+.22);
    if(thrust&&b->jet>0){
        b->vy=fmax(-(jets?4.6:3.1),b->vy-(jets?.88:.64));
        b->flight=1;
        b->jet=(float)fmax(0,b->jet-(swim?.5:lift?.25:jets?.75:1.65)/(1+dawn_reward(g,VIRIDIA)));
        uint32_t r=hash2((Pos)b->x,(Pos)b->y,w->tick);
        for(int i=0;i<4;i++){
            effect(g,b->x+(b->facing?-4:4),b->y-1,((int)((r>>(i*4))&15)-8)*.085f,
                1.1f+.25f*i,6+i,i%2?0x7fffea:0xfac76e,0);
        }
        if(w->tick%5==0){
            Pos x=(Pos)b->x+(b->facing?-4:4),y=(Pos)b->y;
            if(!matter(w,x,y)){Cell c=heated(M_MIST,155);c.vy=1;c.age=30;put(w,x,y,c);}
        }
    }else{
        b->flight=0;
        if(lift&&ay==0&&b->jet>0){
            b->vy*=.65;b->jet=(float)fmax(0,b->jet-.08/(1+dawn_reward(g,VIRIDIA)));
        }else b->vy=fmin(swim?1.25:6.4,b->vy+(swim?.16:.34)+(ay>0?.55:0));
        if(b->grounded||swim)b->jet=(float)fmin(100,b->jet+(jets?3.2:2.2)*(project_done(g,2)?2:1));
        if(g->auto_cell&&b->jet<10&&inventory(g,P_BATTERY)&&unlocked(g,T_CELLS)){
            p->amount[P_BATTERY]--;b->jet=100;notice(g,0x9adcef,"Flight pack recharged  /  -1 cell pack");
        }
    }
    if(b->vx!=0){
        // A submerged foot can clear the extra cell at a gravel bank.
        // Dry walls and airborne movement still need the jetpack.
        bool wading=swim||matter(w,(Pos)floor(b->x),(Pos)floor(b->y)-2)==M_WATER;
        int max_step=b->grounded?(wading?5:4):0;
        int n=(int)ceil(fabs(b->vx));
        for(int i=0;i<n;i++){
            double tx=b->x+b->vx/n;
            int step=0;
            while(step<=max_step&&!clear_robot(w,tx,b->y-step))step++;
            if(step>max_step){b->vx=0;break;}
            b->x=tx;b->y-=step;
            if(b->grounded)b->gait+=fabs(b->vx/n);
        }
    }
    bool ground=false;
    int n=max_i(1,(int)ceil(fabs(b->vy)));
    for(int i=0;i<n;i++){
        double ty=b->y+b->vy/n;
        if(!clear_robot(w,b->x,ty)){
            if(b->vy>0){
                if(!b->grounded&&b->vy>2.4)chime(g,SND_LAND);
                ground=true;b->y=floor(b->y);
            }
            b->vy=0;break;
        }
        b->y=ty;
    }
    b->grounded=ground||(!thrust&&fabs(b->vy)<1&&!clear_robot(w,b->x,b->y+1));
    b->x=clamp(b->x,-LIMIT+8192,LIMIT-8192);
    b->y=clamp(b->y,-LIMIT+8192,LIMIT-8192);
    p->furthest=max_i(p->furthest,(int)clamp(b->y,0,INT_MAX));
    // Touch hazards only count when they reach the hull.
    float hazard=0;
    for(int i=0;i<=3;i++){
        Cell a=read_cell(w,(Pos)b->x,(Pos)b->y-1-i*4);
        int limit=unlocked(g,T_SUIT)?700:175;
        if(a.t>limit)hazard+=.46f;
        if(has(a.id,TOXIC)||a.id==M_ACID||a.id==M_NEGATIVE)hazard+=unlocked(g,T_SUIT)?.06f:.3f;
        if(a.t< -70)hazard+=unlocked(g,T_SUIT)?.02f:.21f;
    }
    if(hazard>0){
        float absorbed=fminf(b->shield,hazard*1.8f);
        b->shield-=absorbed;b->hp-=hazard-absorbed/1.8f;
        if(!b->damage)chime(g,SND_HIT);
        b->damage=12;
    }
    if(fabs(b->x)<52&&fabs(b->y)<42)b->hp=(float)fmin(100,b->hp+.75);
    if(b->hp<=0){
        set_rubble_trip(g,false);
        int n=min_i(12,p->amount[M_CU]);p->amount[M_CU]-=n;
        Pos x=38,y=0;
        if(w->terrain==PLANET)landing(w,&x,&y);
        warp(g,x,y);b->hp=65;notice(g,0xff9578,"Emergency rebuild at Hub  /  -%d copper",n);
    }
}
static void weather(Game *g){
    World *w=&g->w;Robot *b=&g->s.bot;
    if(w->terrain!=PLANET||fabs(b->y)>260)return;
    // Storm fronts move independently of the player. No rain in sealed caves.
    int season=(int)((w->tick/2100+w->seed)%6);
    if(w->tick<1600||season>1||w->tick%3)return;
    Pos fx=(Pos)b->x;int region=biome(w->seed,fx);
    if(region==DUNES)return;
    // The initial landing strip gets ordinary showers. A distant forest
    // fire in a wide viewport must not poison the opening construction sites.
    bool landing=!g->s.p.sandbox&&g->s.p.tier<2&&llabs(fx)<480;
    for(int i=0;i<4;i++){
        uint32_t h=hash2(div_floor(fx,128),i,w->tick);
        Pos x=fx+(h%481)-240,y=-138;
        if(matter(w,x,y))continue;
        Id drop=region==FROST?M_SNOW:!landing&&w->pollution>900?M_ACID:M_WATER;
        Cell a=cell(drop);a.vx=region==FROST?1:0;a.vy=region==FROST?0:4;
        put(w,x,y,a);
    }
    if(!landing&&w->tick%567==0){
        Pos x=fx+(hash2(fx,41,w->tick)%312)-156;
        if(!matter(w,x,-134))put(w,x,-134,cell(M_LIGHTNING));
    }
}
static void animate(Game *g){
    if(g->silent)return;
    for(int i=0;i<LOG_N;i++)if(g->log[i].ticks)g->log[i].ticks--;
    for(int i=0;i<MAX_FX;i++){
        Fx *f=&g->fx[i];
        if(f->life<=0)continue;
        f->x+=f->vx;f->y+=f->vy;
        if(f->kind==1)f->vy+=.135f;
        else{f->vx*=.94f;f->vy*=.94f;}
        f->life-=1;
    }
    for(int i=0;i<g->w.burst_count;i++){
        Burst *e=&g->w.bursts[i];
        if(fabs(g->s.bot.x-e->x)>700||fabs(g->s.bot.y-e->y)>400)continue;
        if(!i&&e->size>=6)chime(g,SND_BURST);
        for(int j=0;j<e->size*2;j++){
            double t=unit(hash2(j,i,g->w.tick))*6.283185;
            float v=e->size*(.09f+.09f*(j%3));
            effect(g,e->x,e->y,(float)cos(t)*v,(float)sin(t)*v,8+(j%13),e->color,0);
        }
    }
}
void tick_game(Game *g,int ax,int ay,bool thrust){
    World *w=&g->w;
    tick_clock(w);g->s.p.elapsed++;
    if(g->full_warning)g->full_warning--;
    if(g->drill_warning&&!--g->drill_warning)g->drill_full=0;
    motion(g,ax,ay,thrust);
    if(g->rubble_trip){
        if(g->s.bot.y>=64)g->rubble_deep=true;
        else if(g->rubble_deep&&g->s.bot.y<=16){
            set_rubble_trip(g,false);
            notice(g,0x95ecaa,"Back at the surface. Temporary rock discard is off.");
        }
    }
    weather(g);
    if(w->tick%30==0&&w->pollution>0)w->pollution--;
    if(w->tick%(project_done(g,4)?3:12)==0)advance_ghosts(g);
    if(g->s.used)tick_factory(g);
    else g->network_count=g->lift_watts=0;
    if(g->s.p.helios.running)helios_tick(g);
    tick_wings(g);
    if(g->s.p.elapsed%30==0)service_depots(g);
    if(g->s.p.bore_freight)tick_freight(g);
    if(g->s.p.crown_project)crown_tick(g);
    if(g->s.p.port.active||g->s.p.port.flight)port_tick(g);
    if(g->s.p.convoy.running)convoy_tick(g);
    tick_production(g);
    if(g->s.p.studies.running)studies_tick(g);
    tick_dispatch(g);
    if(g->s.p.order_count&&g->s.p.elapsed%6==0)tick_mine_orders(g);
    if(g->s.p.manifest_kind)tick_manifest(g);
    if(g->s.p.auto_supply)tick_supply(g);
    if(g->s.p.convoy.running&&g->s.p.yard.mode)yard_tick(g);
    Progress *p=&g->s.p;
    if(p->launch>0&&--p->launch_left<=0){
        ++p->orbital[p->launch-1];p->launch=0;
        notice(g,0xffc373,"Orbital module online");chime(g,SND_UNLOCK);
        burst(w,0,-64,18,0xffe6bd);
    }
    Pos fx=g->remote_view?g->view_x:(Pos)g->s.bot.x, fy=g->remote_view?g->view_y:(Pos)g->s.bot.y;
    if(g->remote_view)sim_anchor(w,(Pos)g->s.bot.x,(Pos)g->s.bot.y);
    sim_tick(w,fx,fy,g->focus_rx,g->focus_ry);
    if(g->s.p.dawn.active||g->s.bot.y<=LAND_BOTTOM)dawn_tick(g);
    tick_relays(g);
    world_maintain(w);
    animate(g);
}

// The broadcast opens the orbital shipyard. A module is paid at launch.
// Only the finished satellites affect production, storage and drill range.
int launch_cost(Game *g,int module,Stack out[4]){
    static const Stack bill[][4]={
        {{P_SAIL,12},{P_RELAY,4},{M_STARMETAL,36},{P_FUSION,6}},
        {{P_ANCHOR,3},{P_DRONE,12},{P_LASER,16},{P_SUPERCONDUCTOR,32}},
        {{P_MATRIX,8},{P_SPOOL,12},{P_PROCESSOR,10},{P_CUBE,6}},
        {{P_GYRO,6},{P_PLASMA,16},{P_SINGULARITY,2},{P_SIGNAL,9}}
    };
    if(module<0||module>=COUNT(bill))return 0;
    int level=g->s.p.orbital[module];
    if(level>=16)return 0;
    for(int i=0;i<4;i++){
        out[i]=bill[module][i];
        out[i].n*=1+level+level*level/8;
    }
    return (project_done(g,7)?15:30)*(12+5*level);
}
bool launch_module(Game *g,int module){
    Progress *p=&g->s.p;
    if(p->launch||(!p->sandbox&&!p->won))return false;
    Stack bill[4];
    int ticks=launch_cost(g,module,bill);
    if(!ticks)return false;
    if(!p->sandbox){
        if(!afford(g,bill,4,1))return false;
        pay(g,bill,4,1);
        for(int i=0;i<4;i++)p->cargo_sent+=bill[i].n;
    }
    p->launch=module+1;p->launch_left=ticks;
    chime(g,SND_WARP);
    notice(g,0xffc373,"Launch in progress. Arrival in %ds.",ticks/30);
    return true;
}
