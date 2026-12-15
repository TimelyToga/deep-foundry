#include "app.h"
#include "solar.h"
#include "drones.h"
#include <inttypes.h>

// Telemetry is disposable. The simulation owns every counter and every item.
// Each second we sample cumulative production. Summing belt traffic instead
// would count a product again at every transfer.
enum { RATE_SECS=10, HISTORY=61, GRID=64 };
enum { SITES, MINES, GRIDS, MATERIALS, REGIONS, FLOW };
enum { ALL, STOPPED, STARVED, JAMMED, UNPOWERED, HALTED, PLANS, DRY };
typedef struct {
    Point at;
    uint64_t made;
    int depth,cursor,scanned,dir;
    Id filter;
} Shaft;
typedef struct {
    int sites,drills,working,dry,stops;
} RegionStats;
typedef struct {
    uint64_t dug[ITEM_COUNT],made[ITEM_COUNT],line[ITEM_COUNT];
    uint64_t drone_packs,shipping_packs;
    int pack[ITEM_COUNT];
    int stalls,drills;
} Sample;
typedef struct {
    Pos x,y;
    Id cell[AREA];
} Preview;
typedef struct Fleet {
    Sample samples[HISTORY];
    int newest,age;
    uint64_t last_sample;
    int rows[MAX_BUILDINGS+1],anchor[MAX_BUILDINGS+1],members[MAX_BUILDINGS+1];
    int64_t field[ITEM_COUNT];
    int grid; // 0 whole fleet, positive grid, -1 map snapshot, -2-i saved region i
    bool member[MAX_BUILDINGS];
    Shaft shaft[MAX_BUILDINGS];
    RegionStats stats[MAX_MARKS];
    Point center,target,drag;
    int mx,my,zoom,mark;
    bool dragging,sampled,hide_shafts,reveal_pin;
    Id highlight,stock_item,pinned;
    int drill_filter;
    char drill_search[96];
    Preview *tiles[GRID][GRID];
} Fleet;

static Fleet *monitor(App *a){
    if(!a->fleet)a->fleet=calloc(1,sizeof(Fleet));
    return a->fleet;
}
void fleet_destroy(App *a){
    if(!a->fleet)return;
    for(int y=0;y<GRID;y++)for(int x=0;x<GRID;x++)free(a->fleet->tiles[y][x]);
    free(a->fleet);a->fleet=NULL;
}
static bool stalled(const Building *b){
    return !b->disabled&&!b->ghost&&b->status>=NO_INPUT&&b->status!=PAUSED;
}
static Point site(const Building *b){return (Point){b->x+TILE/2,b->y+TILE/2};}
static int depth_limit(Game *g,Building *b){
    return drill_depth(g,b);
}
static bool needs_steam(Game *g,Building *b){
    Stack tank=b->slots[STOCK-1];
    return !b->fuel&&!(tank.id==M_STEAM&&tank.n)&&(!b->level||!unlocked(g,T_ELECTRIC));
}
static bool same_shaft(Game *g,Building *b,Shaft *s){
    return s->at.x==b->x&&s->at.y==b->y&&s->dir==b->dir&&s->filter==b->filter&&
           s->depth==depth_limit(g,b)&&s->made==b->made;
}
// A bore can search for many ticks between cuts. Count rows actually scanned
// without output, even under partial power. At most half a shaft moves in
// eight ticks, so sampling each site once per eight ticks detects wraps.
static void track_drills(Game *g,Fleet *f){
    for(int i=g->s.p.elapsed%8;i<g->s.used;i+=8){
        Shaft *s=&f->shaft[i];
        Building *b=&g->s.buildings[i];
        if(b->kind!=B_DRILL||!stalled(b)||b->status!=NO_INPUT||needs_steam(g,b)){
            if(s->depth)s->depth=0;
        }else if(!same_shaft(g,b,s)){
            *s=(Shaft){{b->x,b->y},b->made,depth_limit(g,b),b->counter,0,b->dir,b->filter};
        }else{
            s->scanned=min_i(s->depth,s->scanned+mod(b->counter-s->cursor,s->depth));
            s->cursor=b->counter;
        }
    }
}
static bool depleted(App *a,Building *b){
    if(b->kind!=B_DRILL||!stalled(b)||b->status!=NO_INPUT)return false;
    Shaft *s=&a->fleet->shaft[b-a->g->s.buildings];
    return s->depth&&s->scanned==s->depth&&same_shaft(a->g,b,s)&&!needs_steam(a->g,b);
}
static Sample *ago(Fleet *f,int seconds){
    return &f->samples[(f->newest+HISTORY-min_i(f->age,seconds))%HISTORY];
}
void fleet_tick(App *a){
    Game *g=a->g;
    Fleet *f=monitor(a);if(!f)return;
    if(g->placed[B_DRILL])track_drills(g,f);
    if(f->sampled&&g->s.p.elapsed-f->last_sample<30)return;
    if(f->sampled){
        f->newest=(f->newest+1)%HISTORY;
        f->age=min_i(f->age+1,HISTORY-1);
    }
    f->sampled=true;f->last_sample=g->s.p.elapsed;
    Sample *s=ago(f,0);
    memcpy(s->dug,g->s.p.harvested,sizeof s->dug);
    memcpy(s->made,g->s.p.made,sizeof s->made);
    memcpy(s->line,g->s.p.line_made,sizeof s->line);
    memcpy(s->pack,g->s.p.amount,sizeof s->pack);
    s->drone_packs=g->drone_packs;s->shipping_packs=g->shipping_packs;
    s->stalls=s->drills=0;
    for(int i=0;i<g->s.used;i++){
        Building *b=&g->s.buildings[i];
        if(!b->kind)continue;
        if(stalled(b))s->stalls++;
        if(b->kind==B_DRILL&&!b->disabled&&!b->ghost&&b->status==WORKING)s->drills++;
    }
}
static uint64_t delta(uint64_t newer,uint64_t older){return newer>=older?newer-older:0;}
static int rate(uint64_t n,int time){
    return time?(int)fmin(INT_MAX,(double)n*60/time):0;
}
static int metric(Fleet *f,int m,int t){
    Sample *s=ago(f,t),*old=ago(f,t+RATE_SECS);
    if(m==2)return s->drills;
    if(m==3)return s->stalls;
    uint64_t n=0;
    for(int i=1;i<ITEM_COUNT;i++)
        n+=m?delta(s->made[i],old->made[i]):delta(s->dug[i],old->dug[i]);
    return rate(n,min_i(RATE_SECS,f->age-t));
}
static void dashboard(App *a,Rect area){
    const char *names[]={"MINED / MIN","MADE / MIN","DRILLS CUTTING","STALLED"};
    const Color colors[]={GOLD,CYAN,BLUE,RED};
    Canvas *c=&a->screen;Fleet *f=a->fleet;
    for(int m=0;m<4;m++){
        Rect r={area.x+(area.w+8)*m/4,area.y,(area.w-24)/4,70};
        panel_box(c,r,UI_DARK,UI_EDGE);
        text(c,r.x+13,r.y+7,BOLD,15,MUTED,names[m]);
        int n=min_i(60,max_i(0,f->age-1)),v[61],hi=1;
        for(int j=0;j<=n;j++){v[j]=metric(f,m,j);hi=max_i(hi,v[j]);}
        char buf[32];count_text(buf,sizeof buf,v[0]);
        fit(c,r.x+12,r.y+28,r.w/2-14,BOLD,28,colors[m],buf);
        int right=r.x+r.w-13,base=r.y+54,span=r.w/2-12;
        box(c,right-span,base+1,span,1,UI_EDGE);
        int prev=base;
        for(int j=0;j<=span;j++){
            int y=base-(int)(v[min_i(n,j*60/span)]*32./hi);
            if(j*60>n*span)break;
            shade(c,right-j,y,1,base+1-y,colors[m],35);
            if(j)line(c,right-j+1,prev,right-j,y,colors[m]);
            prev=y;
        }
        if(over(a,r))tip(a,names[m],"%s  History covers up to 60 seconds.",
            m==0?"All collection, including hand mining. Rates use the last 10 seconds.":
            m==1?"All completed products, including byproducts. Rates use the last 10 seconds.":
            m==2?"Drills actively removing material.":"Machines waiting on input, power, space or repairs. Paused sites excluded.");
    }
}

static bool in_reach(App *a,Point p){
    return unlocked(a->g,T_DRONES)||check_range(a,p.x,p.y);
}
static void view_site(App *a,Point p){
    open_panel(a,CLOSED);focus_camera(a,p.x,p.y);
}
static void view_button(App *a,Rect r,Point p){
    bool ok=unlocked(a->g,T_SONAR)||in_reach(a,p);
    if(action(a,r,"View",BLUE,ok))view_site(a,p);
    if(!ok&&over(a,r))tip(a,"Out of range","Research Echo mapping for remote viewing.");
}
static const char *condition(App *a,Building *b){
    if(excavating(b)){
        if(b->progress==MAT_COUNT)return "Hard layer";
        if(b->progress==P_BATTERY)return "Need cell pack";
        if(b->progress)return "Need storage";
        return "Site clearance";
    }
    if(b->ghost)return "Awaiting parts";
    if(b->disabled)return "Paused";
    if(b->status==PAUSED)return "Switch off";
    if(b->kind==B_SOLAR)return solar_condition(a->g,b);
    if(b->recipe==STATION_DISPATCH&&b->status==IDLE)return "Linked to Dispatch";
    if(station_ready(b)&&b->status==NO_INPUT)return "Output ready";
    if(b->kind==B_DRILL){
        if(b->status==WRONG_MATERIAL)return "Hard layer / frame";
        if(b->status==NO_INPUT){
            if(needs_steam(a->g,b))return "Needs steam";
            if(depleted(a,b))return b->filter?"Target exhausted":"Shaft empty";
            return b->filter?"Seeking target":"Seeking material";
        }
    }
    return status_name[b->status];
}
static bool passes(App *a,Building *b,int filter){
    switch(filter){
    case STOPPED:return stalled(b);
    case STARVED:return stalled(b)&&b->status==NO_INPUT;
    case JAMMED:return stalled(b)&&(b->status==FULL||b->status>=NEED_ROOM);
    case UNPOWERED:return stalled(b)&&b->status==NO_POWER;
    case HALTED:return b->disabled||b->status==PAUSED;
    case PLANS:return b->ghost;
    case DRY:return depleted(a,b);
    default:return true;
    }
}
static bool site_matches(Building *b,const char *search,Id stock_item){
    if(stock_item)return stock_count(b,stock_item)>0;
    if(!*search||matches(machines[b->kind].name,search))return true;
    if(b->recipe>=0&&b->recipe<recipe_count&&matches(name_of(recipes[b->recipe].out.id),search))return true;
    if(b->filter&&matches(name_of(b->filter),search))return true;
    if(b->cargo.id&&matches(name_of(b->cargo.id),search))return true;
    for(int j=0;j<STOCK;j++)if(b->slots[j].id&&matches(name_of(b->slots[j].id),search))return true;
    return false;
}
static bool within(Game *g,int i,Point p){
    Mark m=g->s.marks[i];Pos r=g->s.p.mark_radius[i];
    return m.active&&r>0&&p.x>=m.x-r&&p.x<m.x+r&&p.y>=m.y-r&&p.y<m.y+r;
}
static void region_name(Game *g,int i,char *buf,size_t size){
    const char *name=g->s.p.mark_name[i];
    snprintf(buf,size,"%d  %s",i+1,*name?name:g->s.p.mark_radius[i]?"Mine":"Waypoint");
}
static int regions(App *a){
    Game *g=a->g;Fleet *f=a->fleet;int n=0;
    memset(f->stats,0,sizeof f->stats);
    for(int i=0;i<MAX_MARKS;i++){
        if(!g->s.marks[i].active)continue;
        char name[48];region_name(g,i,name,sizeof name);
        if(!matches(name,a->search))continue;
        RegionStats *s=&f->stats[i];
        if(g->s.p.mark_radius[i])for(int j=0;j<g->s.used;j++){
            Building *b=&g->s.buildings[j];
            if(!b->kind||!within(g,i,site(b)))continue;
            s->sites++;
            if(stalled(b))s->stops++;
            if(b->kind!=B_DRILL)continue;
            s->drills++;
            if(!b->disabled&&!b->ghost&&b->status==WORKING)s->working++;
            if(depleted(a,b))s->dry++;
        }
        if((a->filter==1&&!s->drills)||(a->filter==2&&!s->stops)||(a->filter==3&&!s->dry))continue;
        f->rows[n++]=i;
    }
    return n;
}
static int collect(App *a,int grid){
    Game *g=a->g;Fleet *f=a->fleet;int n=0;
    if(a->tab==REGIONS)return regions(a);
    int counts[4]={0};
    if(a->tab==GRIDS)memset(f->members,0,(g->network_count+1)*sizeof(int));
    bool products=a->tab==MATERIALS||a->tab==FLOW;
    if(products)memset(f->field,0,sizeof f->field);
    for(int i=0;i<g->s.used;i++){
        Building *b=&g->s.buildings[i];if(!b->kind)continue;
        if(a->tab==GRIDS){
            if(b->network>0&&b->network<=g->network_count&&!f->members[b->network]++)f->anchor[b->network]=i;
        }else if(products){
            for(int j=0;j<STOCK;j++)f->field[b->slots[j].id]+=b->slots[j].n;
            f->field[b->cargo.id]+=b->cargo.n;
        }else if((grid<-1?within(g,-2-grid,site(b)):!grid||f->member[i])&&
                 (a->tab!=MINES||b->kind==B_DRILL)&&passes(a,b,a->filter)&&site_matches(b,a->search,f->stock_item)){
            // Stable order within each group, linear work even at the site cap.
            int priority=depleted(a,b)?0:!stalled(b)?3:b->status==NO_POWER?1:b->kind==B_DRILL?2:3;
            f->members[n]=priority;counts[priority]++;
            f->anchor[n++]=i;
        }
    }
    if(a->tab==GRIDS){
        for(int j=1;j<=g->network_count;j++){
            Network *p=&g->networks[j];
            if(!f->members[j]||(a->filter==1&&p->percent==100)||(a->filter==2&&!p->capacity))continue;
            if(*a->search){char s[36];snprintf(s,sizeof s,"%d",j);if(!matches(s,a->search))continue;}
            f->rows[n++]=j;
        }
    }else if(products){
        Sample *now=ago(f,0),*old=ago(f,RATE_SECS);
        bool ordered[ITEM_COUNT]={0};
        for(int i=0;i<g->s.p.order_count;i++)ordered[recipes[g->s.p.orders[i].recipe].out.id]=true;
        for(int j=M_FRAME+1;j<ITEM_COUNT;j++){
            bool producing=now->dug[j]!=old->dug[j]||now->made[j]!=old->made[j];
            if(a->tab==FLOW){
                if(!*a->search&&!ordered[j]&&j!=f->pinned&&!inventory(g,j)&&!f->field[j]&&!old->pack[j]&&
                   !g->s.p.harvested[j]&&!g->s.p.made[j]&&!(j==P_BATTERY&&g->s.p.reserve_packs))continue;
                if((a->filter==1&&now->pack[j]>=old->pack[j])||(a->filter==2&&!producing))continue;
                if(matches(name_of(j),a->search))f->rows[n++]=j;
                continue;
            }
            int held=inventory(g,j);
            if(!held&&!f->field[j]&&!g->s.p.harvested[j]&&!g->s.p.made[j])continue;
            if((a->filter==1&&held<storage_capacity(g,j)*.9)||(a->filter==2&&!f->field[j]))continue;
            if(a->filter==3&&!producing)continue;
            if(!*a->search||matches(name_of(j),a->search))f->rows[n++]=j;
        }
    }else{
        int start[4]={0};
        for(int i=1;i<COUNT(start);i++)start[i]=start[i-1]+counts[i-1];
        for(int i=0;i<n;i++)f->rows[start[f->members[i]]++]=f->anchor[i];
    }
    return n;
}
static void row_site(App *a,Rect r,int i){
    Game *g=a->g;Building *b=&g->s.buildings[i];Canvas *c=&a->screen;
    int x=r.x,y=r.y+(r.h-36)/2;
    Point p=site(b);bool allowed=in_reach(a,p);
    machine_art(c,b->kind,x+8,y,36,b->dir,b->level,a->time,b->status==WORKING,b->cargo.id);
    const char *label=a->tab==MINES?(b->filter?name_of(b->filter):"Any material"):machines[b->kind].name;
    fit(c,x+54,y+7,169,BOLD,19,WHITE,label);
    Color status=b->ghost?BLUE:b->disabled?DIM:stalled(b)?RED:b->status==WORKING?CYAN:MUTED;
    fit(c,x+230,y+8,146,REG,18,status,condition(a,b));
    textf(c,x+387,y+8,BOLD,18,MUTED,"%dx",1<<b->level);
    if(b->network)textf(c,x+444,y+8,REG,18,MUTED,"%d",b->network);
    else text(c,x+444,y+8,REG,18,DIM,"-");
    char buf[96];snprintf(buf,sizeof buf,"%" PRId64 " , %" PRId64,b->x,b->y);
    fit(c,x+520,y+8,r.w-708,REG,18,MUTED,buf);
    if(over(a,(Rect){x,y,r.w-181,36})){
        Id id=b->filter?b->filter:b->recipe>=0&&b->recipe<recipe_count?recipes[b->recipe].out.id:b->cargo.id;
        tip(a,machines[b->kind].name,"%s  /  Total %" PRIu64 "  /  %s",buf,b->made,id?name_of(id):condition(a,b));
        if(depleted(a,b))tip(a,"No yield in a full pass","Searched %d rows without a cut. Change the target, extend the shaft or move the drill.",depth_limit(g,b));
    }
    if(action(a,(Rect){x+r.w-180,y,90,36},"Inspect",CYAN,allowed)){
        open_panel(a,STATION);a->selected=i;return;
    }
    view_button(a,(Rect){x+r.w-84,y,76,36},p);
    if(!allowed&&over(a,(Rect){x+r.w-180,y,90,36}))tip(a,"Out of reach","Move closer or research Remote construction.");
}
static void row_grid(App *a,Rect r,int j){
    Fleet *f=a->fleet;Game *g=a->g;Canvas *c=&a->screen;
    Network *n=&g->networks[j];int i=f->anchor[j],x=r.x,y=r.y+(r.h-36)/2;
    Color color=n->percent<100?RED:CYAN;
    textf(c,x+14,y+7,BOLD,19,WHITE,"#%d",j);
    textf(c,x+100,y+7,REG,18,MUTED,"%d",f->members[j]);
    textf(c,x+183,y+7,BOLD,18,color,"%d%%",n->percent);
    bar(c,(Rect){x+238,y+16,61,5},n->percent/100.f,color);
    textf(c,x+325,y+7,REG,18,MUTED,"%d",n->generated);
    textf(c,x+454,y+7,REG,18,MUTED,"%d",n->demand);
    char buf[64];snprintf(buf,sizeof buf,"%d / %d",n->battery,n->capacity);
    fit(c,x+570,y+7,r.w-760,REG,18,n->capacity?GOLD:DIM,n->capacity?buf:"No banks");
    if(button(a,(Rect){x+r.w-180,y,90,36},"Sites",CYAN,false)){
        // A paused site drops off the electrical grid. Retain this selection
        // so Resume still addresses the same stations after a grid rebuild.
        f->grid=j;
        for(int k=0;k<g->s.used;k++)f->member[k]=g->s.buildings[k].network==j;
        a->tab=SITES;a->scroll=a->filter=0;a->search[0]=0;f->stock_item=0;
    }
    view_button(a,(Rect){x+r.w-84,y,76,36},site(&g->s.buildings[i]));
}
static void show_mark(App *a,int i);
static void manage_region(App *a,int i,bool drills){
    open_panel(a,FLEET);a->detail=1;a->tab=drills?MINES:SITES;
    a->fleet->grid=-2-i;a->fleet->stock_item=0;
}
static void row_region(App *a,Rect r,int i){
    Canvas *c=&a->screen;Game *g=a->g;Mark m=g->s.marks[i];
    RegionStats stats=a->fleet->stats[i];int radius=(int)g->s.p.mark_radius[i];
    int x=r.x,y=r.y+(r.h-36)/2,right=x+r.w;
    char name[48];region_name(g,i,name,sizeof name);
    fit(c,x+12,y+7,191,BOLD,19,GOLD,name);
    if(radius){
        textf(c,x+215,y+8,REG,18,MUTED,"%d",2*radius);
        textf(c,x+290,y+8,REG,18,WHITE,"%d",stats.sites);
        textf(c,x+360,y+8,BOLD,18,CYAN,"%d / %d",stats.working,stats.drills);
        textf(c,x+493,y+8,BOLD,18,stats.dry?GOLD:DIM,"%d",stats.dry);
        textf(c,x+565,y+8,BOLD,18,stats.stops?RED:DIM,"%d",stats.stops);
    }else text(c,x+215,y+8,REG,18,MUTED,"Waypoint only. Set a width on the map.");
    if(over(a,(Rect){x,r.y,r.w-293,r.h}))
        tip(a,name,"%" PRId64 ", %" PRId64 "  /  %s",m.x,m.y,radius?"Includes all machine centres in the square, even outside the map view.":"Select Map and increase the width to save a mine region.");
    if(button(a,(Rect){right-292,y,65,36},"Map",GOLD,false)){
        open_panel(a,SURVEY);a->detail=1;show_mark(a,i);return;
    }
    if(action(a,(Rect){right-222,y,65,36},"Sites",CYAN,stats.sites>0))manage_region(a,i,false);
    if(action(a,(Rect){right-152,y,65,36},"Drills",CYAN,stats.drills>0))manage_region(a,i,true);
    view_button(a,(Rect){right-82,y,74,36},(Point){m.x,m.y});
}
// Both the material table and Flow open the same target and stock views.
static Order stock_order(Game *g,Id id,int *status){
    Progress *p=&g->s.p;
    for(int i=0;i<p->order_count;i++){
        Order o=p->orders[i];
        if(recipes[o.recipe].out.id==id){
            if(status)*status=o.paused?D_HOLD:g->order_status[i];
            return o;
        }
    }
    if(order_limit(g))for(int i=0;i<recipe_count;i++){
        Recipe *q=&recipes[i];
        if(q->out.id==id&&q->machine&&unlocked(g,q->tech)&&unlocked(g,machines[q->machine].tech))
            return (Order){.recipe=i};
    }
    return (Order){.recipe=-1};
}
static void locate_stock(App *a,Id id){
    a->fleet->stock_item=id;
    snprintf(a->search,sizeof a->search,"%s",name_of(id));
    a->tab=SITES;a->scroll=a->filter=0;
}
static void order_stock(App *a,Order o){
    pick_order(a,o.recipe,o.target?o.target:recipes[o.recipe].out.n);
}
static int64_t pack_rate(Fleet *f,Id id){
    int span=min_i(RATE_SECS,f->age);
    return span?60LL*(ago(f,0)->pack[id]-ago(f,span)->pack[id])/span:0;
}

// Stock is a point sample. Output bars count completed units in each
// one-second interval. A transfer between sites changes neither counter.
static void flow_chart(App *a,Rect r,Id id,bool output){
    Fleet *f=a->fleet;Canvas *c=&a->screen;
    Color color=output?CYAN:BLUE;
    panel_box(c,r,UI_DARK,UI_EDGE);
    int x=r.x+14,y=r.y+9,right=r.x+r.w-15;
    text(c,x,y,BOLD,16,MUTED,output?"MINED + MADE / SEC":"PACK SAMPLE");
    if(!f->sampled||(output&&!f->age)){
        center(c,r,REG,17,DIM,"Waiting for a sample");
        return;
    }
    int n=f->age-output;
    int64_t v[HISTORY],lo=output?0:INT64_MAX,hi=0;
    for(int t=0;t<=n;t++){
        Sample *s=ago(f,t),*old=ago(f,t+1);
        v[t]=output?(int64_t)delta(s->dug[id],old->dug[id])+delta(s->made[id],old->made[id]):s->pack[id];
        if(v[t]>hi)hi=v[t];
        if(v[t]<lo)lo=v[t];
    }
    if(lo==hi){if(lo)lo--;else hi++;}
    char buf[64];
    snprintf(buf,sizeof buf,"%" PRId64,hi);
    int left=x+max_i(28,width(MONO,14,buf)+9),top=y+36,base=r.y+r.h-34;
    int span=right-left;
    right_text(c,left-9,top-9,MONO,14,MUTED,buf);
    snprintf(buf,sizeof buf,"%" PRId64,lo);
    right_text(c,left-9,base-9,MONO,14,MUTED,buf);
    for(int i=0;i<=2;i++){
        box(c,left,top+(base-top)*i/2,span,1,i==1?UI_SHEET:UI_EDGE);
        int tick=left+span*i/2;
        box(c,tick,top,1,base-top+4,UI_EDGE);
        center(c,(Rect){tick-24,base+5,48,22},REG,15,MUTED,i==0?"-60s":i==1?"-30s":"0s");
    }
    int active=-1;
    if(over(a,(Rect){right-f->age*span/60,top,f->age*span/60+1,base-top+1})){
        active=bound(((right-a->in.mx)*60+(output?0:span/2))/span,0,n);
        int xx=right-(active*2+output)*span/120;
        box(c,xx,top,1,base-top,WHITE);
        snprintf(buf,sizeof buf,"%ds ago   %" PRId64,active,v[active]);
    }else if(output){
        Sample *s=ago(f,0),*old=ago(f,f->age);
        snprintf(buf,sizeof buf,"%" PRIu64 " in %ds",delta(s->dug[id],old->dug[id])+delta(s->made[id],old->made[id]),f->age);
    }else snprintf(buf,sizeof buf,"%" PRId64,v[0]);
    int size=20;
    while(size>13&&width(BOLD,size,buf)>r.w-170)size--;
    right_text(c,right,y+17-size,BOLD,size,color,buf);
    int last=0;
    for(int t=0;t<=n;t++){
        int xx=right-t*span/60,next=right-(t+1)*span/60;
        int yy=base-(int)((v[t]-lo)*(base-top)/(hi-lo));
        if(output){
            if(v[t])box(c,next+1,yy,xx-next-1,max_i(1,base-yy),t==active?WHITE:color);
        }else{
            if(t){
                int prev=right-(t-1)*span/60;
                shade(c,xx,yy,prev-xx,base-yy,color,35);
                box(c,xx,yy-1,prev-xx,2,color);
                line(c,prev,last,prev,yy,color);
            }
            if(t==max_i(0,active))disk(c,xx,yy,3,WHITE);
            last=yy;
        }
    }
}
static void trajectory(App *a,Rect r,Id id,Order o,int status){
    Fleet *f=a->fleet;Game *g=a->g;
    int stock=inventory(g,id),reserve=id==P_BATTERY?g->s.p.reserve_packs:0;
    int span=min_i(RATE_SECS,f->age);
    int change=ago(f,0)->pack[id]-ago(f,span)->pack[id];
    char buf[128],forecast[80]="";
    Color color=change<0?RED:change>0?GREEN:MUTED;
    if(span){
        snprintf(buf,sizeof buf,"Pack net   %+" PRId64 " / min    (%d s)",pack_rate(f,id),span);
        int goal=o.target>stock&&status==D_RUNNING?o.target:0;
        int units=change<0?stock-reserve:goal-stock;
        if(span==RATE_SECS&&change&&units>0){
            int64_t seconds=(units*(int64_t)span+abs(change)-1)/abs(change);
            const char *what=change>0?"Target":reserve?"Reserve":"Empty";
            if(seconds<120)snprintf(forecast,sizeof forecast,"%s in ~%" PRId64 " s",what,seconds);
            else if(seconds<7200)snprintf(forecast,sizeof forecast,"%s in ~%" PRId64 " min",what,(seconds+30)/60);
            else snprintf(forecast,sizeof forecast,"%s in ~%" PRId64 " h",what,(seconds+1800)/3600);
        }
    }else snprintf(buf,sizeof buf,"Waiting for a second sample");
    int w=r.w*43/100;
    fit(&a->screen,r.x,r.y,w-6,BOLD,18,color,buf);
    if(o.target){
        const char *reason[]={"Checking","Paused","Stocked","On order","Station busy","Need station",
            "Need inputs","Need fuel","Need assembler","Storage full","No power","Link station"};
        snprintf(buf,sizeof buf,"Target %d   /   %s",o.target,reason[status]);
    }
    else snprintf(buf,sizeof buf,"%d free spaces",free_space(g,id));
    if(id==P_BATTERY&&stock<=reserve)snprintf(forecast,sizeof forecast,"No spare packs");
    else if(!stock)snprintf(forecast,sizeof forecast,"Pack empty");
    fit(&a->screen,r.x+w,r.y,r.w-w-width(BOLD,18,forecast)-10,REG,18,status>=D_BUSY?GOLD:MUTED,buf);
    right_text(&a->screen,r.x+r.w,r.y,BOLD,18,stock<=reserve?RED:color,forecast);
    if(over(a,r)&&span)tip(a,"Pack net","%d to %d in %d s, including transfers and job reservations. Estimates assume the last 10 seconds continue at the same rate.",
        ago(f,span)->pack[id],ago(f,0)->pack[id],span);
}
static void flow_detail(App *a,Rect r,Id id){
    Game *g=a->g;Fleet *f=a->fleet;Canvas *c=&a->screen;
    int x=r.x,y=r.y,w=r.w,bottom=y+r.h;
    int status=D_IDLE;Order order=stock_order(g,id,&status);
    icon(c,id,x,y+1,38);
    fit(c,x+46,y+3,w/2-46,BOLD,24,WHITE,name_of(id));
    char buf[160];
    snprintf(buf,sizeof buf,"Live pack    %d / %d",inventory(g,id),storage_capacity(g,id));
    right_text(c,x+w,y+6,BOLD,19,BLUE,buf);
    int h=r.h-206;
    flow_chart(a,(Rect){x,y+47,w/2-4,h},id,false);
    flow_chart(a,(Rect){x+w/2+4,y+47,w-w/2-4,h},id,true);
    trajectory(a,(Rect){x,bottom-151,w,26},id,order,status);
    Sample *s=ago(f,0),*old=ago(f,f->age);
    int held=0;
    Job *largest=NULL;
    for(int i=0;i<g->s.job_count;i++){
        Job *job=&g->s.jobs[i];
        held+=job->held[id];
        if(job->held[id]&&(!largest||job->held[id]>largest->held[id]))largest=job;
    }
    snprintf(buf,sizeof buf,"On site   %" PRId64 "       Held by jobs   %d       Queued output   %d",
             f->field[id],held,order_pending(g,id));
    int link=w*39/100;
    fit(c,x,bottom-121,largest?w-link-10:w,REG,17,MUTED,buf);
    if(largest){
        const char *name=name_of(recipes[largest->recipe].out.id);
        snprintf(buf,sizeof buf,"%d held for %s  >",largest->held[id],name);
        Rect queue={x+w-link,bottom-125,link,30};
        if(button(a,queue,buf,BLUE,false)){
            pick_recipe(a,largest->recipe);a->tab=4;
            snprintf(a->search,sizeof a->search,"%s",name);
            return;
        }
        if(over(a,queue))tip(a,"Largest reservation","View the queue for the job holding the most %s.",name_of(id));
    }
    if(id==P_BATTERY){
        uint64_t drone=delta(s->drone_packs,old->drone_packs),ship=delta(s->shipping_packs,old->shipping_packs);
        snprintf(buf,sizeof buf,"Spent in %d s     Drones   %" PRIu64 "     Shipping   %" PRIu64 "         Reserve   %d     Spare   %d",
            f->age,drone,ship,g->s.p.reserve_packs,automation_stock(g,id));
        if(over(a,(Rect){x,bottom-92,w,30}))tip(a,"Cell pack spending",
            "Drones spent %" PRIu64 " on mining and route changes. Shipping cost %" PRIu64 ". Excludes flight, construction, ingredients and other uses.",drone,ship);
    }else{
        snprintf(buf,sizeof buf,"Last %d s       Mined   %" PRIu64 "       Made   %" PRIu64 "       Includes   %" PRIu64 " from automatic lines",
            f->age,delta(s->dug[id],old->dug[id]),delta(s->made[id],old->made[id]),delta(s->line[id],old->line[id]));
    }
    fit(c,x,bottom-92,w,REG,17,CYAN,buf);
    int recipe=order.target?order.recipe:recipe_for(g,id,false);
    if(recipe<0)for(int i=0;i<recipe_count;i++)if(recipes[i].out.id==id){recipe=i;break;}
    int d=(w+6)/5;
    y=bottom-39;
    if(button(a,(Rect){x,y,d-6,39},"Sources",BLUE,false))pick_item(a,id);
    if(button(a,(Rect){x+d,y,d-6,39},"Uses",BLUE,false)){pick_item(a,id);a->sub=1;}
    if(action(a,(Rect){x+2*d,y,d-6,39},"Recipe",CYAN,recipe>=0))pick_recipe(a,recipe);
    if(action(a,(Rect){x+3*d,y,d-6,39},"Locate",BLUE,f->field[id]>0))locate_stock(a,id);
    if(action(a,(Rect){x+4*d,y,w-4*d,39},order.target?"Target":"Order",GOLD,order.recipe>=0))order_stock(a,order);
}
static void flow_view(App *a,Rect r){
    Fleet *f=a->fleet;Canvas *c=&a->screen;
    int x=r.x,y=r.y,w=r.w*27/100;
    const char *filters[]={"All","Falling","Producing"};
    int filter=tab_buttons(a,(Rect){x,y,w,34},filters,COUNT(filters),a->filter);
    if(filter!=a->filter){a->filter=filter;a->scroll=0;f->reveal_pin=true;}
    int n=collect(a,0);
    if(!f->pinned&&n)f->pinned=f->rows[0];
    text(c,x+4,y+43,BOLD,15,MUTED,"PIN PRODUCT");
    right_text(c,x+w-14,y+43,BOLD,15,MUTED,"PACK NET / MIN");
    Rect list={x,y+68,w,r.h-68};int visible=list.h/42,step=list.h/visible;
    if(f->reveal_pin){
        for(int i=0;i<n;i++)if(f->rows[i]==f->pinned)a->scroll=i/visible*visible;
        f->reveal_pin=false;
    }
    scroll_bar(a,list,n,visible,&a->scroll);
    if(!n)center(c,list,REG,18,MUTED,"No matching products");
    for(int i=0;i<visible&&i+a->scroll<n;i++){
        Id id=f->rows[i+a->scroll];
        Rect row={x,list.y+step*i,w-11,step-3};
        if(click(a,row))f->pinned=id;
        bool on=id==f->pinned;
        box(c,x,row.y,row.w,row.h,on?0x373237:over(a,row)?UI_HOVER:UI_SHEET);
        if(on)box(c,x,row.y,3,row.h,GOLD);
        int mid=row.y+row.h/2;
        icon(c,id,x+8,mid-14,28);
        int64_t net=pack_rate(f,id);char buf[32];
        if(net)snprintf(buf,sizeof buf,"%+" PRId64,net);
        else snprintf(buf,sizeof buf,"%s",f->age?"0":"-");
        right_text(c,x+row.w-8,mid-10,BOLD,17,net>0?GREEN:net<0?RED:DIM,buf);
        fit(c,x+42,mid-10,row.w-58-width(BOLD,17,buf),BOLD,17,on?GOLD:WHITE,name_of(id));
    }
    Rect detail={x+w+19,y,r.w-w-19,r.h};
    if(f->pinned)flow_detail(a,detail,f->pinned);
    else center(c,detail,REG,20,MUTED,"Search for a product or collect an item to start.");
}
static void row_material(App *a,Rect r,int j){
    Fleet *f=a->fleet;Canvas *c=&a->screen;Game *g=a->g;
    Sample *s=ago(f,0),*old=ago(f,RATE_SECS);int span=min_i(RATE_SECS,f->age);
    int x=r.x,y=r.y+(r.h-36)/2;
    icon(c,j,x+12,y+1,34);fit(c,x+54,y+7,184,BOLD,19,WHITE,name_of(j));
    int mined=rate(delta(s->dug[j],old->dug[j]),span),made=rate(delta(s->made[j],old->made[j]),span);
    textf(c,x+250,y+7,BOLD,18,mined?GOLD:DIM,"%d",mined);
    textf(c,x+360,y+7,BOLD,18,made?CYAN:DIM,"%d",made);
    char field[32];snprintf(field,sizeof field,"%" PRId64,f->field[j]);
    fit(c,x+465,y+7,88,REG,18,MUTED,field);
    int n=inventory(g,j),cap=storage_capacity(g,j);
    Color color=n>=cap*.9?RED:BLUE;
    char buf[64];snprintf(buf,sizeof buf,"%d / %d",n,cap);
    fit(c,x+565,y+4,r.w-758,REG,18,color,buf);
    bar(c,(Rect){x+565,y+29,r.w-758,4},(float)n/cap,color);
    Rect product={x,r.y,r.w-191,r.h};
    if(over(a,product))tip(a,"Flow","Pin %s to chart its stock and output.",name_of(j));
    if(click(a,product)){
        f->pinned=j;f->reveal_pin=true;a->tab=FLOW;a->scroll=a->filter=0;return;
    }
    Order o=stock_order(g,j,NULL);
    Rect order={x+r.w-185,y,80,36};
    if(o.recipe>=0&&button(a,order,o.target?"Target":"Order",GOLD,o.target>0)){
        order_stock(a,o);return;
    }
    if(o.recipe>=0&&over(a,order))tip(a,"Dispatch","Review a stock target for %s. Confirm in Dispatch to start production.",name_of(j));
    if(action(a,(Rect){x+r.w-99,y,90,36},"Locate",CYAN,f->field[j]>0))locate_stock(a,j);
}

static void bulk(App *a,Rect r,int total){
    Game *g=a->g;Fleet *f=a->fleet;int on=0,off=0;
    for(int j=0;j<total;j++){
        Building *b=&g->s.buildings[f->rows[j]];
        if(b->ghost||!in_reach(a,site(b)))continue;
        if(b->disabled)off++;else on++;
    }
    char buf[112];
    snprintf(buf,sizeof buf,"%d matches   /   %d in reach   /   %s",total,on+off,
        unlocked(g,T_DRONES)?"Remote control":"Research Remote construction for distant sites");
    if(a->tab==MINES){
        snprintf(buf,sizeof buf,"%d drills   /   %d in reach",total,on+off);
        Rect assign={r.x+r.w-626,r.y,186,36},reset={r.x+r.w-434,r.y,134,36};
        Id target=mined(f->highlight);
        fit(&a->screen,r.x+4,r.y+9,r.w-(target?734:635),REG,18,MUTED,buf);
        snprintf(buf,sizeof buf,"Target %s",name_of(target));
        bool set=button(a,assign,target?buf:"Choose deposit",GOLD,false);
        if((set&&!target)||(target&&button(a,(Rect){assign.x-99,r.y,93,36},"Change",BLUE,false))){
            f->drill_filter=a->filter;
            snprintf(f->drill_search,sizeof f->drill_search,"%s",a->search);
            f->highlight=0;
            open_panel(a,SURVEY);a->sub=1;
            if(f->grid<-1){a->detail=1;show_mark(a,-2-f->grid);}
            else if(total&&unlocked(g,T_SONAR)){
                f->target=f->center=site(&g->s.buildings[f->rows[0]]);
                f->zoom=1;f->dragging=false;f->mark=-1;a->detail=1;
            }
            return;
        }
        if(over(a,assign))tip(a,"Set drill filters","Select a deposit in Survey to change the target. Apply it here to all matching drills in reach.");
        bool clear=button(a,reset,"Any material",BLUE,false);
        if(over(a,reset))tip(a,"Clear drill filters","Allow every matching drill in reach to mine any material.");
        if(set||clear){
            for(int j=0;j<total;j++){
                Building *b=&g->s.buildings[f->rows[j]];
                if(!b->ghost&&in_reach(a,site(b))){
                    b->filter=clear?0:target;
                    f->shaft[f->rows[j]].depth=0;
                }
            }
            notice(g,CYAN,"%d drills  /  %s",on+off,clear?"All materials":name_of(target));
        }
    }else fit(&a->screen,r.x+4,r.y+9,r.w-307,REG,18,MUTED,buf);
    for(int i=0;i<2;i++){
        int n=i?off:on;
        snprintf(buf,sizeof buf,"%s %d",i?"Resume":"Pause",n);
        Rect cmd={r.x+r.w-294+i*150,r.y,144,36};
        if(action(a,cmd,buf,i?CYAN:GOLD,n>0)){
            for(int j=0;j<total;j++){
                Building *b=&g->s.buildings[f->rows[j]];
                if(!b->ghost&&in_reach(a,site(b)))b->disabled=!i;
            }
            g->power_dirty=true;
            notice(g,CYAN,"%s %d machines",i?"Resumed":"Paused",n);
        }
        if(over(a,cmd))tip(a,"Apply to all matches","%s every matching machine in reach, including other pages. Plans are excluded.",i?"Resume":"Pause");
    }
}
void fleet_panel(App *a,Rect area){
    if(a->sub==8){grid_panel(a,area);return;}
    Fleet *f=monitor(a);if(!f)return;
    Canvas *c=&a->screen;
    if(!a->detail){a->detail=1;f->grid=0;f->stock_item=0;}
    dashboard(a,area);
    int x=area.x,y=area.y+79,w=area.w;
    const char *tabs[]={"Machines","Drills","Grids","Materials","Regions","Flow"};
    const char *sites[]={"All","Stalled","Input","Blocked","Power","Paused","Plans","Depleted"};
    const char *areas[]={"All waypoints","With drills","Stalled","Depleted"};
    const char *grids[]={"All grids","Shortfall","With banks"};
    const char *items[]={"All","Pack 90%+","On site","Producing"};
    int t=tab_buttons(a,(Rect){x,y,w-290,36},tabs,COUNT(tabs),a->tab);
    if(t!=a->tab){a->tab=t;a->filter=a->scroll=0;if(t>=GRIDS)f->grid=0;f->reveal_pin=t==FLOW;a->search[0]=0;}
    bool searching=*a->search!=0;
    search_field(a,(Rect){x+w-280,y,280,36},a->tab==GRIDS?"Grid number":(a->tab==MATERIALS||a->tab==FLOW)?"Find item":a->tab==REGIONS?"Name or number":"Machine or item");
    if(f->stock_item&&strcmp(a->search,name_of(f->stock_item)))f->stock_item=0;
    y+=44;
    if(a->tab==FLOW){
        if(searching&&!*a->search)f->reveal_pin=true;
        flow_view(a,(Rect){x,y,w,area.h-123});return;
    }
    int grid=f->grid,extra=grid?155:0;
    if(grid){
        char s[64]="Map area   x";
        if(grid>0)snprintf(s,sizeof s,"Grid %d   x",grid);
        if(grid<-1){
            char name[48];region_name(a->g,-2-grid,name,sizeof name);
            snprintf(s,sizeof s,"%s   x",name);
            if(over(a,(Rect){x+w-145,y,145,34}))tip(a,name,"Clear this region to show all sites.");
        }
        if(button(a,(Rect){x+w-145,y,145,34},s,GOLD,true)){f->grid=0;grid=0;a->scroll=0;}
    }else if(a->tab==REGIONS){
        extra=155;
        if(button(a,(Rect){x+w-145,y,145,34},"+ Map region",GOLD,false)){
            open_panel(a,SURVEY);return;
        }
    }
    if(!grid&&a->tab==GRIDS){
        extra=145;
        if(button(a,(Rect){x+w-137,y,137,34},"Forecast",GOLD,false)){grid_view(a,-1);return;}
    }else if(!grid&&!a->g->s.p.sandbox&&a->tab==MINES){
        extra=138;
        if(button(a,(Rect){x+w-130,y,130,34},"Steam bores",GOLD,false)){
            bore_view(a,M_CU_ORE);
            if(a->g->placed[B_DRILL]){a->sub=1;a->selected=0;}
            return;
        }
    }else if(!grid && !a->g->s.p.sandbox && a->tab==SITES){
        extra=138;
        if(button(a,(Rect){x+w-130,y,130,34},"U   Supplies",CYAN,false)){
            open_panel(a,SUPPLIES);a->tab=1;return;
        }
    }
    int filter=tab_buttons(a,(Rect){x,y,w-extra,34},
        a->tab==GRIDS?grids:a->tab==MATERIALS?items:a->tab==REGIONS?areas:sites,
        a->tab==GRIDS?COUNT(grids):a->tab==MATERIALS?COUNT(items):a->tab==REGIONS?COUNT(areas):COUNT(sites),a->filter);
    if(filter!=a->filter){a->filter=filter;a->scroll=0;}
    y+=41;
    static const char *heading[][6]={
        {"MACHINE","STATUS","SPEED","GRID","LOCATION",NULL},
        {"GRID","SITES","SUPPLIED","OUTPUT W","LOAD W","STORED / CAPACITY"},
        {"MATERIAL","MINED / MIN","MADE / MIN","ON SITE","PACK / CAPACITY",NULL},
        {"WAYPOINT","WIDTH","SITES","CUTTING / ALL","EMPTY","STALLED"}};
    static const int xpos[][6]={{13,230,387,444,520,0},{14,100,183,325,454,570},{13,250,360,465,565,0},{12,215,290,360,493,565}};
    int kind=max_i(0,a->tab-1);
    for(int i=0;i<6&&heading[kind][i];i++)text(c,x+xpos[kind][i],y,BOLD,15,MUTED,a->tab==MINES&&!i?"DRILL FILTER":heading[kind][i]);
    y+=24;
    int n=collect(a,grid),h=area.y+area.h-y-47,visible=max_i(1,h/47),step=h/visible;
    scroll_bar(a,(Rect){x,y,w,h},n,visible,&a->scroll);
    if(!n){
        center(c,(Rect){x,y+h/2-42,w,38},BOLD,24,WHITE,"No matching records");
        center(c,(Rect){x,y+h/2,w,32},REG,18,MUTED,
            *a->search||a->filter?"Try another filter or clear the search.":
            a->tab==GRIDS?"Place power producers, banks or machines to see local grids.":
            a->tab==MATERIALS?"Mine or craft an item to start tracking it.":
            a->tab==REGIONS?"Open the map, choose a blank waypoint and increase its width to include machines.":
            a->tab==MINES?"Place a bore to track its status here.":"Build a machine or place a plan to start.");
    }
    int tab=a->tab;
    for(int k=0;k<visible&&k+a->scroll<n;k++){
        Rect r={x,y+k*step,w-16,step-2};int id=f->rows[a->scroll+k];
        box(c,x,r.y,r.w,r.h,over(a,r)?UI_HOVER:k%2?UI_BG:UI_DARK);
        if(tab==REGIONS)row_region(a,r,id);
        else if(tab==MATERIALS)row_material(a,r,id);
        else if(tab==GRIDS)row_grid(a,r,id);
        else row_site(a,r,id);
        if(a->panel!=FLEET||a->tab!=tab)return;
    }
    Rect footer={x,area.y+area.h-38,w,36};
    if(tab<=MINES)bulk(a,footer,n);
    else textf(c,x+5,footer.y+8,REG,18,MUTED,"%d %s   /   %s",n,n==1?"match":"matches",tab==GRIDS?
        "Select Sites to manage this grid. Stored energy is held in buffer banks.":
        tab==REGIONS?"Map edits a region. Sites and Drills select every machine of that type inside its square.":
        "Select an item for Flow. Rates cover 10 s. On site includes cargo and machine storage.");
}

// The survey never pages chunks into the game. Live cells take precedence
// over forecasts. Evicted edits are hidden until the area is visited again.
typedef struct {
    Rect r;
    Point start;
    int pixels,step,generated,pending,stored,sites,drills;
    int count[MAT_COUNT],best[MAT_COUNT];
    Point nearest[MAT_COUNT];
    bool sonar;
} Survey;
static Point feet(Game *g){
    return (Point){(Pos)floor(g->s.bot.x),(Pos)floor(g->s.bot.y)};
}
static Point bounded(Point p){
    return (Point){(Pos)clamp(p.x,8192-LIMIT,LIMIT-8192),(Pos)clamp(p.y,8192-LIMIT,LIMIT-8192)};
}
static void show_mark(App *a,int i){
    Fleet *f=a->fleet;Mark m=a->g->s.marks[i];
    f->center=f->target=bounded((Point){m.x,m.y});
    f->mark=i;f->dragging=false;
    int radius=(int)a->g->s.p.mark_radius[i];
    f->zoom=1;
    while(radius>80&&f->zoom<4){radius/=2;f->zoom++;}
}
static Point at_pixel(Survey *s,int x,int y){
    return bounded((Point){s->start.x+div_floor((x-s->r.x)*s->step,s->pixels),
                           s->start.y+div_floor((y-s->r.y)*s->step,s->pixels)});
}
static bool project(Survey *s,Point p,int *x,int *y){
    Pos i=div_floor((p.x-s->start.x)*s->pixels,s->step);
    Pos j=div_floor((p.y-s->start.y)*s->pixels,s->step);
    if(i < -CH*s->pixels||j < -CH*s->pixels||i>s->r.w+72||j>s->r.h+72)return false;
    *x=s->r.x+(int)i;*y=s->r.y+(int)j;
    return true;
}
static void align_map(Survey *s,Fleet *f){
    s->pixels=1<<max_i(0,2-f->zoom);
    s->step=1<<max_i(0,f->zoom-2);
    s->start=(Point){(div_floor(f->center.x,s->step)-s->r.w/(2*s->pixels))*s->step,
                     (div_floor(f->center.y,s->step)-s->r.h/(2*s->pixels))*s->step};
}
static void pan_map(App *a,Survey *s,int zoom){
    Fleet *f=a->fleet;Rect r=s->r;Input *in=&a->in;
    int mx=in->mx,my=in->my;
    align_map(s,f);
    if(over(a,r)&&in->scroll){
        Point before=at_pixel(s,mx,my);
        f->zoom=bound(f->zoom-(in->scroll>0?1:-1),0,s->sonar?4:2);
        align_map(s,f);
        Point after=at_pixel(s,mx,my);
        f->center.x+=before.x-after.x;f->center.y+=before.y-after.y;
    }else f->zoom=bound(f->zoom+zoom,0,s->sonar?4:2);
    if(over(a,r)&&in->lc&&!in->consumed){
        f->dragging=true;f->drag=f->center;f->mx=mx;f->my=my;
    }
    if(f->dragging){
        int dx=mx-f->mx,dy=my-f->my;
        if(abs(dx)+abs(dy)>4){
            f->center=(Point){f->drag.x-dx*s->step/s->pixels,f->drag.y-dy*s->step/s->pixels};
        }else if(in->lu||!in->left){f->target=at_pixel(s,mx,my);f->mark=-1;}
        if(in->lu||!in->left)f->dragging=false;
    }
    if(!s->sonar){
        Point p=feet(a->g);
        f->center.x=(Pos)clamp(f->center.x,p.x-200,p.x+200);
        f->center.y=(Pos)clamp(f->center.y,p.y-200,p.y+200);
    }
    f->center=bounded(f->center);align_map(s,f);
}
static bool deposit(Id id){
    if(has(id,VEIN))return true;
    switch(id){
    case M_COAL_SEAM:case M_QUARTZ:case M_OIL:case M_SULFUR:case M_SALT:
    case M_DIAMOND:case M_SAPPHIRE:case M_RUBY:case M_OPAL:case M_AMETHYST:
    case M_CRYSTAL:case M_STARDUST:case M_CORE:case M_RELIC:case M_STASIS:
    case M_LIME_ROCK:case M_SAND:case M_CLAY:case M_GRAVEL:case M_ICE:
    case M_WATER:case M_LAVA:case M_METHANE:case M_ECHO:return true;
    default:return false;
    }
}
static Preview *forecast(App *a,Survey *s,Pos x,Pos y){
    Preview **slot=&a->fleet->tiles[mod(y,GRID)][mod(x,GRID)];
    if(*slot&&(*slot)->x==x&&(*slot)->y==y)return *slot;
    if(s->generated>=12){s->pending++;return NULL;}
    if(!*slot)*slot=malloc(sizeof(Preview));
    if(!*slot)return NULL;
    Preview *t=*slot;t->x=x;t->y=y;
    Cell cells[AREA];
    Chunk tmp={.x=x,.y=y,.c=cells};
    generate(&a->g->w,&tmp);
    for(int i=0;i<AREA;i++)t->cell[i]=cells[i].id;
    s->generated++;
    return t;
}
static void map_tile(App *a,Survey *s,Pos x,Pos y,const Color *color,const bool *ore){
    Canvas *c=&a->screen;int left,top;
    if(!project(s,(Point){x*CH,y*CH},&left,&top))return;
    int side=CH*s->pixels/s->step;
    if(left+side<=s->r.x||top+side<=s->r.y||left>=s->r.x+s->r.w||top>=s->r.y+s->r.h)return;
    const Chunk *chunk=world_probe(&a->g->w,x,y);
    const Cell *live=chunk?chunk->c:NULL;
    Preview *t=NULL;
    if(!live){
        if(!s->sonar)return;
        if(chunk){s->stored++;return;}
        t=forecast(a,s,x,y);
        if(!t)return;
    }
    Point p=feet(a->g);
    if(!s->sonar&&(llabs(x*CH-p.x)>300||llabs(y*CH-p.y)>300))return;
    int step=s->step,scale=s->pixels;
    for(int j=0;j<CH;j+=step){
        int sy=top+j*scale/step;
        if(sy<s->r.y||sy>=s->r.y+s->r.h)continue;
        for(int i=0;i<CH;i+=step){
            int sx=left+i*scale/step;
            if(sx<s->r.x||sx>=s->r.x+s->r.w)continue;
            if(!s->sonar){
                int dx=(int)(x*CH+i-p.x),dy=(int)(y*CH+j-p.y);
                if(dx*dx+dy*dy>225*225)continue;
            }
            int k=j*CH+i;
            Id id=live?live[k].id:t->cell[k];
            if(scale==1)px(c,sx,sy,color[id]);else box(c,sx,sy,scale,scale,color[id]);
            if(!ore[id])continue;
            int dx=sx-s->r.x-s->r.w/2,dy=sy-s->r.y-s->r.h/2;
            int d=dx*dx+dy*dy;
            if(!s->count[id]++||d<s->best[id]){
                s->best[id]=d;s->nearest[id]=(Point){x*CH+i,y*CH+j};
            }
        }
    }
}
// Project the entire footprint before clipping. Both the origin of a long
// shaft and the centre of a saved region can lie well outside the map.
static bool footprint(Survey *s,Pos x,Pos y,int w,int h,Rect *r){
    Pos left=div_floor((x-s->start.x)*s->pixels,s->step);
    Pos top=div_floor((y-s->start.y)*s->pixels,s->step);
    int width=max_i(1,w*s->pixels/s->step),height=max_i(1,h*s->pixels/s->step);
    if(left+width<=0||top+height<=0||left>=s->r.w||top>=s->r.h)return false;
    *r=(Rect){s->r.x+(int)left,s->r.y+(int)top,width,height};
    return true;
}
static void plot_shaft(App *a,Survey *s,Building *b){
    Fleet *f=a->fleet;Canvas *c=&a->screen;
    int d=b->dir,len=depth_limit(a->g,b),width=2<<b->level;
    // Same centre strip and outside edge as the cutter in factory.c.
    int pad=(TILE-width)/2;
    Pos x=b->x+(d==0?TILE:d==2?-len:pad),y=b->y+(d==1?TILE:d==3?-len:pad);
    Rect r;
    if(!footprint(s,x,y,dx[d]?len:width,dy[d]?len:width,&r))return;
    bool match=!f->highlight||!b->filter||b->filter==mined(f->highlight)||b->filter==f->highlight;
    Color col=b->ghost?LILAC:b->disabled||!match?DIM:depleted(a,b)?RED:f->highlight?GOLD:CYAN;
    shade(c,r.x,r.y,r.w,r.h,col,match?51:18);
    border(c,r.x,r.y,r.w,r.h,mix(UI_DARK,col,match?175:75));
    int cx,cy;
    if(project(s,site(b),&cx,&cy)){
        int step=TILE*s->pixels/(2*s->step)+7;
        cx+=dx[d]*step;cy+=dy[d]*step;
        for(int k=-1;k<=1;k+=2)
            line(c,cx,cy,cx-4*dx[d]+k*3*dy[d],cy-4*dy[d]+k*3*dx[d],col);
    }
    if(over(a,s->r)&&over(a,r))
        tip(a,b->filter?name_of(b->filter):"Any material","%d wide / %d deep. %s. %s",width,len,condition(a,b),
            match?"Maximum reach. Hard layers and machines can block the cut.":"Change this filter to reach the highlighted material.");
}
static void plot_map(App *a,Survey *s){
    Game *g=a->g;Fleet *f=a->fleet;Canvas *c=&a->screen;Rect r=s->r,old=c->clip;
    clip(c,r);box(c,r.x,r.y,r.w,r.h,0x09111d);
    bool ore[MAT_COUNT];Color color[MAT_COUNT];
    for(Id i=0;i<MAT_COUNT;i++){
        ore[i]=deposit(i);
        Color v=i==M_COAL_SEAM?0xb696cb:mat[i].color;
        if(!i)v=UI_SHEET;
        color[i]=f->highlight?(i==f->highlight?GOLD:mix(UI_DARK,v,40)):
            ore[i]?v:mix(UI_SHEET,v,121);
    }
    // Fill the centre first. Forecast work is capped, even during a long pan.
    Pos cx=div_floor(f->center.x,CH),cy=div_floor(f->center.y,CH);
    int radius=max_i(r.w,r.h)*s->step/(2*CH*s->pixels)+2;
    for(int k=0;k<=radius;k++){
        for(int i=-k;i<=k;i++){
            map_tile(a,s,cx+i,cy-k,color,ore);
            if(k)map_tile(a,s,cx+i,cy+k,color,ore);
        }
        for(int i=1-k;i<k;i++){
            map_tile(a,s,cx-k,cy+i,color,ore);
            map_tile(a,s,cx+k,cy+i,color,ore);
        }
    }
    int spacing=64*s->step;
    for(int x=mod(-s->start.x,spacing)*s->pixels/s->step;x<r.w;x+=64*s->pixels)
        shade(c,r.x+x,r.y,1,r.h,BLUE,26);
    for(int y=mod(-s->start.y,spacing)*s->pixels/s->step;y<r.h;y+=64*s->pixels)
        shade(c,r.x,r.y+y,r.w,1,BLUE,26);
    bool region=f->mark>=0&&g->s.p.mark_radius[f->mark];
    if(region){
        Mark m=g->s.marks[f->mark];int radius=(int)g->s.p.mark_radius[f->mark];
        Rect area;
        if(footprint(s,m.x-radius,m.y-radius,2*radius,2*radius,&area)){
            shade(c,area.x,area.y,area.w,area.h,GOLD,21);
            border(c,area.x,area.y,area.w,area.h,GOLD);
        }
    }
    if(!f->hide_shafts)for(int i=0;i<g->s.used;i++){
        Building *b=&g->s.buildings[i];
        if(b->kind==B_DRILL)plot_shaft(a,s,b);
    }
    int x,y;
    for(int i=0;i<g->s.used;i++){
        Building *b=&g->s.buildings[i];
        if(!a->sub)f->member[i]=false;
        if(!b->kind)continue;
        bool shown=project(s,site(b),&x,&y);
        if(region?within(g,f->mark,site(b)):shown&&inside(r,x,y)){
            if(!a->sub)f->member[i]=true;
            s->sites++;if(b->kind==B_DRILL)s->drills++;
        }
        if(!shown)continue;
        int size=TILE*s->pixels/s->step;
        Color ink=b->ghost?LILAC:b->disabled?DIM:stalled(b)?RED:b->kind==B_DRILL?GOLD:CYAN;
        box(c,x-size/2,y-size/2,size,size,UI_DARK);
        if(size>=16)machine_art(c,b->kind,x-size/2,y-size/2,size,b->dir,b->level,a->time,false,0);
        border(c,x-size/2,y-size/2,size,size,ink);
        if(b->kind==B_DRILL&&over(a,r)&&over(a,(Rect){x-size/2,y-size/2,size,size}))
            tip(a,b->filter?name_of(b->filter):"Any material","%s  /  %d wide  /  %d deep  /  %" PRIu64 " mined",condition(a,b),2<<b->level,depth_limit(g,b),b->made);
    }
    if(project(s,(Point){0,-16},&x,&y)&&g->w.terrain==PLANET){
        panel_box(c,(Rect){x-20,y-11,40,22},UI_DARK,GOLD);
        center(c,(Rect){x-20,y-11,40,22},BOLD,14,GOLD,"HUB");
    }
    for(int i=0;i<MAX_MARKS;i++){
        Mark m=g->s.marks[i];if(!m.active||!project(s,(Point){m.x,m.y},&x,&y))continue;
        char buf[12];snprintf(buf,sizeof buf,"%d",i+1);
        line(c,x,y,x,y-15,GOLD);disk(c,x,y-20,11,GOLD);
        center(c,(Rect){x-11,y-31,22,22},BOLD,15,UI_BG,buf);
    }
    if(project(s,feet(g),&x,&y)){
        disk(c,x,y,8,UI_DARK);disk(c,x,y,5,CYAN);
        ring(c,x,y,10,CYAN);
    }
    if(project(s,f->target,&x,&y)){
        ring(c,x,y,13,WHITE);
        for(int i=-1;i<=1;i+=2){
            line(c,x+9*i,y,x+18*i,y,WHITE);line(c,x,y+9*i,x,y+18*i,WHITE);
        }
    }
    char line1[120];
    if(region){
        char name[48];region_name(g,f->mark,name,sizeof name);
        snprintf(line1,sizeof line1,"%s  /  %d drills  /  %d sites",name,s->drills,s->sites);
    }else if(g->w.terrain==PLANET)
        snprintf(line1,sizeof line1,"%s   /   %s",biomes[biome(g->w.seed,f->center.x)],
                 f->center.y<0?"SKY":strata[layer(f->center.y)]);
    else snprintf(line1,sizeof line1,"%s",g->w.terrain==FLAT?"FLAT WORLD":"EMPTY WORLD");
    int w=width(BOLD,16,line1)+20;
    shade(c,r.x+12,r.y+12,w,28,UI_DARK,223);
    text(c,r.x+22,r.y+17,BOLD,16,WHITE,line1);
    int x1=r.x+r.w-112,y1=r.y+r.h-43;
    shade(c,x1,y1,99,31,UI_DARK,223);
    textf(c,x1+20,y1+2,BOLD,15,MUTED,"%d cells",64*s->step/s->pixels);
    box(c,x1+17,y1+22,64,2,MUTED);
    clip(c,old);border(c,r.x,r.y,r.w,r.h,UI_EDGE);
}

static void ore_list(App *a,Survey *s,Rect r){
    Fleet *f=a->fleet;Canvas *c=&a->screen;
    text(c,r.x,r.y+3,BOLD,23,WHITE,"Deposits");
    if(f->highlight){
        if(button(a,(Rect){r.x+r.w-134,r.y,134,32},"Clear highlight",GOLD,false))f->highlight=0;
    }else right_text(c,r.x+r.w-5,r.y+9,BOLD,15,MUTED,s->step>1?"SAMPLES":"CELLS");
    r.y+=40;r.h-=40;
    int visible=max_i(1,r.h/40),n=0;Id order[MAT_COUNT];
    for(int j=0;j<2;j++)for(Id id=1;id<MAT_COUNT;id++)
        if(s->count[id]&&(!has(id,VEIN))==j)order[n++]=id;
    a->scroll=bound(a->scroll,0,max_i(0,n-visible));
    if(n>visible)scroll_bar(a,r,n,visible,&a->scroll);
    if(!n)center(c,r,REG,18,MUTED,s->pending?"Scanning...":"No deposits in view");
    for(int j=0;j<visible&&a->scroll+j<n;j++){
        Id id=order[a->scroll+j];
        Rect row={r.x,r.y+r.h*j/visible,r.w-(n>visible?15:0),r.h/visible-3};
        bool active=id==f->highlight;
        int y=row.y+(row.h-30)/2;
        box(c,row.x,row.y,row.w,row.h,active?0x453831:over(a,row)?UI_HOVER:UI_DARK);
        box(c,row.x,row.y,3,row.h,tint_of(id));
        icon(c,id,row.x+11,y,30);
        char buf[96];
        if(has(id,VEIN))snprintf(buf,sizeof buf,"%s / %s",name_of(mat[id].base),name_of(id));
        else snprintf(buf,sizeof buf,"%s",name_of(id));
        fit(c,row.x+48,y+5,row.w-109,BOLD,18,active?GOLD:WHITE,buf);
        count_text(buf,sizeof buf,s->count[id]);
        right_text(c,row.x+row.w-9,y+6,REG,17,MUTED,buf);
        if(over(a,row)){
            Point p=s->nearest[id];
            tip(a,name_of(id),"Locate nearest sample at %" PRId64 ", %" PRId64 ".  %s",p.x,p.y,
                diggable(id,rank_of(a->g))?"Within drill tier.":"Needs a stronger drill.");
        }
        if(click(a,row)){
            f->highlight=id;f->target=f->center=bounded(s->nearest[id]);f->mark=-1;
        }
    }
}
static void jump(App *a,Point p){
    if(!travel(a->g,p.x,p.y))return;
    view_site(a,feet(a->g));
    a->cam.detached=a->g->s.p.sandbox;
    a->g->remote_view=false;
}
static void mark_settings(App *a,Rect r){
    Fleet *f=a->fleet;int i=f->mark;
    if(i<0){
        center(&a->screen,r,REG,17,MUTED,"Choose a slot to name a region");
        return;
    }
    Progress *p=&a->g->s.p;
    Rect name={r.x,r.y,157,r.h},size={r.x+163,r.y,137,r.h};
    if(click(a,name)){
        snprintf(a->search,sizeof a->search,"%s",p->mark_name[i]);
        a->editing=true;
    }
    panel_box(&a->screen,name,UI_DARK,a->editing?CYAN:UI_EDGE);
    char buf[48];
    snprintf(buf,sizeof buf,"%s%s",p->mark_name[i],a->editing?"|":"");
    const char *str=buf;
    while(a->editing&&*str&&width(REG,17,str)>name.w-12)str++;
    fit(&a->screen,name.x+7,name.y+7,name.w-12,REG,17,*str?WHITE:DIM,*str?str:"Name waypoint");
    if(over(a,name))tip(a,"Name waypoint","Click to edit. Use up to 23 characters. Press Enter to finish.");
    int radius=(int)p->mark_radius[i];
    if(action(a,(Rect){size.x,size.y,31,r.h},"-",MUTED,radius>0))radius=radius==32?0:radius/2;
    if(action(a,(Rect){size.x+106,size.y,31,r.h},"+",GOLD,radius<2048))radius=radius?radius*2:32;
    if(!radius&&p->wings[i].drones){
        radius=(int)p->mark_radius[i];
        notice(a->g,GOLD,"Recall drones in Dispatch before removing a region.");
    }
    if(radius!=p->mark_radius[i]){
        p->guide_marks&=~(1<<i);
        if(radius<512)p->wing_step[i]=0;
        p->ground_moves[i]=0;
        p->mark_radius[i]=radius;wing_rescan(a->g,i);show_mark(a,i);
    }
    snprintf(buf,sizeof buf,"%d cells",2*radius);
    center(&a->screen,(Rect){size.x+31,size.y,75,r.h},BOLD,16,GOLD,radius?buf:"Point");
    if(over(a,size))tip(a,"Region width","Use + to include machines in a square around this point. Open Fleet > Regions to manage them.");
}
static void marks(App *a,Rect r){
    Game *g=a->g;Fleet *f=a->fleet;Canvas *c=&a->screen;
    int x=r.x,y=r.y,w=r.w;
    bool pin=unlocked(g,T_DRONES)||unlocked(g,T_TELEPORT);
    text(c,x,y,BOLD,22,WHITE,"Waypoints");
    right_text(c,x+w-2,y+6,REG,16,MUTED,pin?"Empty slot saves pin":"Empty slot saves robot");
    for(int i=0;i<MAX_MARKS;i++){
        Mark *m=&g->s.marks[i];
        char label[16];snprintf(label,sizeof label,"%d%s",i+1,m->active?"":" +");
        Rect key={x+(i%6)*(w+4)/6,y+33+i/6*38,(w+4)/6-4,34};
        if(button(a,key,label,m->active?GOLD:DIM,f->mark==i)){
            if(!m->active){
                Point p=pin?f->target:feet(g);
                *m=(Mark){p.x,p.y,true};
            }
            show_mark(a,i);
        }
        if(over(a,key)){
            if(m->active){
                char name[48];region_name(g,i,name,sizeof name);
                tip(a,name,"%" PRId64 ", %" PRId64,m->x,m->y);
            }
            else tip(a,"Save waypoint","%s",pin?"Save the white reticle position.":"Save the current position of the robot.");
        }
    }
    Mark *m=f->mark>=0?&g->s.marks[f->mark]:NULL;
    bool selected=m&&m->active;
    mark_settings(a,(Rect){x,y+112,w,34});y+=41;
    bool fold=unlocked(g,T_TELEPORT),ready=!g->s.p.transport_cooldown;
    bool pack=g->s.p.sandbox||g->s.p.fold_charge||inventory(g,P_BATTERY)>0;
    if(action(a,(Rect){x,y+112,85,36},"Clear",RED,selected)){
        if(g->s.p.wings[f->mark].drones){
            choose_wing(a,f->mark,0);
            notice(g,GOLD,"Recall drones before removing this region.");return;
        }
        g->s.p.guide_marks&=~(1<<f->mark);
        g->s.p.mark_name[f->mark][0]=0;g->s.p.mark_radius[f->mark]=0;
        *m=(Mark){0};f->mark=-1;selected=false;
    }
    Rect go={x+91,y+112,w-91,36};
    if(action(a,go,!fold?"Fold locked":!selected?"Select a mark":!ready?"Charging":g->s.p.sandbox?"Jump":g->s.p.fold_charge?"Jump  /  charged":"Jump  /  1 cell pack",CYAN,
              selected&&fold&&ready&&pack)){
        jump(a,(Point){m->x,m->y});return;
    }
    if(over(a,go))tip(a,"Waypoint travel",!fold?"Research A paired fold.":!pack?"Craft a cell pack.":"Choose a waypoint with clear space for the robot.");
    char buf[96];
    snprintf(buf,sizeof buf,"Cell packs   %d",inventory(g,P_BATTERY));
    if(g->s.p.fold_charge)snprintf(buf,sizeof buf,"Jumps left   %d",g->s.p.fold_charge);
    if(!ready)snprintf(buf,sizeof buf,"Ready in %d s",(g->s.p.transport_cooldown+29)/30);
    if(selected&&g->s.p.mark_radius[f->mark]&&!g->s.p.sandbox){
        Rect drones={x,y+158,117,38};
        if(button(a,drones,"Drones",CYAN,g->s.p.wings[f->mark].drones>0)){
            choose_wing(a,f->mark,f->highlight);return;
        }
        if(over(a,drones))tip(a,"Mining drones","Assign survey drones to this region. Each crew needs power, cell packs and a construction depot.");
    }else fit(c,x,y+169,119,BOLD,17,ready?MUTED:GOLD,buf);
    bool origin=g->s.p.sandbox&&g->w.terrain!=PLANET;
    if(action(a,(Rect){x+123,y+158,w-123,38},origin?"Return to origin":"Return to Hub",GOLD,ready))
        jump(a,(Point){origin?0:38,0});
}
static void back_to_drills(App *a){
    Fleet *f=a->fleet;
    open_panel(a,FLEET);a->detail=1;a->tab=MINES;a->filter=f->drill_filter;
    snprintf(a->search,sizeof a->search,"%s",f->drill_search);
}
void survey_panel(App *a,Rect area){
    if(a->sub==9){lift_panel(a,area);return;}
    Game *g=a->g;Fleet *f=monitor(a);if(!f)return;
    bool sonar=unlocked(g,T_SONAR);
    if(!a->detail){
        f->center=f->target=sonar&&a->cam.detached?bounded((Point){(Pos)a->cam.x,(Pos)a->cam.y}):feet(g);
        f->zoom=1;f->mark=-1;f->dragging=false;a->detail=1;
    }
    if(a->editing&&f->mark>=0){
        g->s.p.guide_marks&=~(1<<f->mark);
        a->search[sizeof g->s.p.mark_name[0]-1]=0;
        snprintf(g->s.p.mark_name[f->mark],sizeof g->s.p.mark_name[0],"%s",a->search);
    }
    if(a->in.lc)a->editing=false;
    int x=area.x,y=area.y,w=area.w-318;
    Survey s={.r={x,y+45,w,area.h-108},.sonar=sonar};
    if(button(a,(Rect){x,y,88,36},"Robot",CYAN,false)){
        f->target=f->center=feet(g);f->mark=-1;
    }
    if(action(a,(Rect){x+94,y,98,36},"View pin",BLUE,sonar||in_reach(a,f->target))){
        view_site(a,f->target);return;
    }
    if(button(a,(Rect){x+198,y,80,36},"Local",MUTED,f->zoom<=1))f->zoom=1;
    if(action(a,(Rect){x+284,y,92,36},"Wide",BLUE,sonar))f->zoom=4;
    if(!sonar&&over(a,(Rect){x+284,y,92,36}))tip(a,"Local range","Research Echo mapping to scan regional terrain.");
    int zoom=0;
    if(button(a,(Rect){x+w-85,y,39,36},"-",WHITE,false))zoom++;
    if(button(a,(Rect){x+w-40,y,39,36},"+",WHITE,false))zoom--;
    pan_map(a,&s,zoom);
    plot_map(a,&s);
    char buf[140];
    Rect manage={x+382,y,w-473,36};
    if(a->sub){
        if(button(a,manage,"Back to drills",GOLD,false)){
            back_to_drills(a);return;
        }
    }else if(s.sites){
        bool region=f->mark>=0&&g->s.p.mark_radius[f->mark];
        snprintf(buf,sizeof buf,region?"Region / %d sites":"Manage %d sites",s.sites);
        if(button(a,manage,buf,CYAN,false)){
            if(region){manage_region(a,f->mark,f->highlight&&s.drills);return;}
            open_panel(a,FLEET);a->detail=1;f->grid=-1;f->stock_item=0;
            if(f->highlight&&s.drills)a->tab=MINES;
            return;
        }
        if(over(a,manage))tip(a,"Select an outpost",region?"Manage all machine centres in the saved square, including those outside this view.":"Manage machines with centres inside this map area. Zoom or pan to adjust the selection.");
    }else center(&a->screen,manage,REG,16,MUTED,sonar?"Echo mapping":"Local scan");
    snprintf(buf,sizeof buf,"PIN    %" PRId64 " , %" PRId64,f->target.x,f->target.y);
    y=area.y+area.h-54;
    fit(&a->screen,x+4,y,w-358,BOLD,19,WHITE,buf);
    if(unlocked(g,T_TELEPORT)){
        fit(&a->screen,x+w-353,y+2,145,REG,16,MUTED,"Pin  /  Pan  /  Zoom");
        Rect lifts={x+w-203,y-5,98,31};
        if(button(a,lifts,"Lifts",BLUE,false)){lift_view(a,-1);return;}
        if(over(a,lifts))tip(a,"Orbital lifts","Travel between two charged lifts. Both need an active depot on their grid.");
    }else right_text(&a->screen,x+w-111,y+2,REG,17,MUTED,"Click to pin  /  Drag to pan  /  Wheel zoom");
    Rect shafts={x+w-99,y-5,99,31};
    if(button(a,shafts,"Shafts",CYAN,!f->hide_shafts))f->hide_shafts=!f->hide_shafts;
    if(over(a,shafts))tip(a,"Drill coverage","Show maximum reach. Select a deposit to highlight compatible drills. Obstacles can shorten a shaft.");
    if(a->sub)snprintf(buf,sizeof buf,"Select a deposit to set a drill target. Apply it in Fleet.");
    else if(s.pending)snprintf(buf,sizeof buf,"Scanning   /   %d sectors left",s.pending);
    else if(f->highlight)snprintf(buf,sizeof buf,"%s   /   Set this target in Fleet > Drills.",name_of(mined(f->highlight)));
    else snprintf(buf,sizeof buf,"%s",!sonar?"Local scan   /   Research Echo mapping for distant deposits.":
        s.stored?"Dark sectors contain saved edits. Visit to refresh.":"Select a deposit to locate it. Gold marks show saved waypoints.");
    fit(&a->screen,x+4,y+28,w-8,REG,17,s.pending?CYAN:MUTED,buf);
    ore_list(a,&s,(Rect){x+w+18,area.y,300,area.h-254});
    if(a->sub&&f->highlight){
        // Changing a target must not silently widen a map or grid selection.
        back_to_drills(a);return;
    }
    marks(a,(Rect){x+w+18,area.y+area.h-240,300,240});
}
