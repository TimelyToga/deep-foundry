#include "app.h"
#include <inttypes.h>

// Telemetry is disposable. The simulation owns every counter and every item.
// Each second we sample cumulative production. Summing belt traffic instead
// would count a product again at every transfer.
enum { RATE_SECS=10, HISTORY=61, GRID=64 };
enum { SITES, MINES, GRIDS, MATERIALS };
enum { ALL, STOPPED, STARVED, JAMMED, UNPOWERED, HALTED, PLANS };
typedef struct {
    uint64_t dug[ITEM_COUNT],made[ITEM_COUNT];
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
    int grid; // 0 = whole fleet, -1 = map selection, positive = grid at selection time
    bool member[MAX_BUILDINGS];
    Point center,target,drag;
    int mx,my,zoom,mark;
    bool dragging,sampled;
    Id highlight,stock_item;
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
static Sample *ago(Fleet *f,int seconds){
    return &f->samples[(f->newest+HISTORY-min_i(f->age,seconds))%HISTORY];
}
void fleet_tick(App *a){
    Game *g=a->g;
    if(a->fleet&&a->fleet->sampled&&g->s.p.elapsed-a->fleet->last_sample<30)return;
    Fleet *f=monitor(a);if(!f)return;
    if(f->sampled){
        f->newest=(f->newest+1)%HISTORY;
        f->age=min_i(f->age+1,HISTORY-1);
    }
    f->sampled=true;f->last_sample=g->s.p.elapsed;
    Sample *s=ago(f,0);
    memcpy(s->dug,g->s.p.harvested,sizeof s->dug);
    memcpy(s->made,g->s.p.made,sizeof s->made);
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
static Point site(Building *b){return (Point){b->x+8,b->y+8};}
static void view_site(App *a,Point p){
    open_panel(a,CLOSED);focus_camera(a,p.x,p.y);
}
static void view_button(App *a,Rect r,Point p){
    bool ok=unlocked(a->g,T_SONAR)||in_reach(a,p);
    if(action(a,r,"View",BLUE,ok))view_site(a,p);
    if(!ok&&over(a,r))tip(a,"Out of range","Research Echo mapping for remote viewing.");
}
static const char *condition(Game *g,Building *b){
    if(b->ghost)return "Awaiting parts";
    if(b->disabled)return "Paused";
    if(b->status==PAUSED)return "Switch off";
    if(b->kind==B_DRILL){
        if(b->status==WRONG_MATERIAL)return "Hard layer / frame";
        if(b->status==NO_INPUT){
            if(!b->fuel&&!stock_count(b,M_STEAM)&&(!b->level||!unlocked(g,T_ELECTRIC)))return "Needs steam";
            return b->filter?"Seeking target":"Seeking material";
        }
    }
    return status_name[b->status];
}
static bool passes(Building *b,int filter){
    switch(filter){
    case STOPPED:return stalled(b);
    case STARVED:return stalled(b)&&b->status==NO_INPUT;
    case JAMMED:return stalled(b)&&(b->status==FULL||b->status>=NEED_ROOM);
    case UNPOWERED:return stalled(b)&&b->status==NO_POWER;
    case HALTED:return b->disabled||b->status==PAUSED;
    case PLANS:return b->ghost;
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
static int collect(App *a,int grid){
    Game *g=a->g;Fleet *f=a->fleet;int n=0;
    if(a->tab==GRIDS)memset(f->members,0,(g->network_count+1)*sizeof(int));
    if(a->tab==MATERIALS)memset(f->field,0,sizeof f->field);
    for(int i=0;i<g->s.used;i++){
        Building *b=&g->s.buildings[i];if(!b->kind)continue;
        if(a->tab==GRIDS){
            if(b->network>0&&b->network<=g->network_count&&!f->members[b->network]++)f->anchor[b->network]=i;
        }else if(a->tab==MATERIALS){
            for(int j=0;j<STOCK;j++)f->field[b->slots[j].id]+=b->slots[j].n;
            f->field[b->cargo.id]+=b->cargo.n;
        }else if((!grid||f->member[i])&&(a->tab!=MINES||b->kind==B_DRILL)
                  &&passes(b,a->filter)&&site_matches(b,a->search,f->stock_item))f->rows[n++]=i;
    }
    if(a->tab==GRIDS){
        for(int j=1;j<=g->network_count;j++){
            Network *p=&g->networks[j];
            if(!f->members[j]||(a->filter==1&&p->percent==100)||(a->filter==2&&!p->capacity))continue;
            if(*a->search){char s[36];snprintf(s,sizeof s,"%d",j);if(!matches(s,a->search))continue;}
            f->rows[n++]=j;
        }
    }else if(a->tab==MATERIALS){
        for(int j=1;j<ITEM_COUNT;j++){
            int held=inventory(g,j);
            if(!held&&!f->field[j]&&!g->s.p.harvested[j]&&!g->s.p.made[j])continue;
            if((a->filter==1&&held<storage_capacity(g,j)*.9)||(a->filter==2&&!f->field[j]))continue;
            if(a->filter==3&&ago(f,0)->dug[j]==ago(f,RATE_SECS)->dug[j]&&ago(f,0)->made[j]==ago(f,RATE_SECS)->made[j])continue;
            if(!*a->search||matches(name_of(j),a->search))f->rows[n++]=j;
        }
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
    fit(c,x+230,y+8,146,REG,18,status,condition(g,b));
    textf(c,x+387,y+8,BOLD,18,MUTED,"%dx",1<<b->level);
    if(b->network)textf(c,x+444,y+8,REG,18,MUTED,"%d",b->network);
    else text(c,x+444,y+8,REG,18,DIM,"-");
    char buf[96];snprintf(buf,sizeof buf,"%" PRId64 " , %" PRId64,b->x,b->y);
    fit(c,x+520,y+8,r.w-708,REG,18,MUTED,buf);
    if(over(a,(Rect){x,y,r.w-181,36})){
        Id id=b->filter?b->filter:b->recipe>=0&&b->recipe<recipe_count?recipes[b->recipe].out.id:b->cargo.id;
        tip(a,machines[b->kind].name,"%s  /  Total %" PRIu64 "  /  %s",buf,b->made,id?name_of(id):condition(g,b));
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
        a->tab=SITES;a->scroll=a->filter=0;a->search[0]=0;
    }
    view_button(a,(Rect){x+r.w-84,y,76,36},site(&g->s.buildings[i]));
}
static void row_material(App *a,Rect r,int j){
    Fleet *f=a->fleet;Canvas *c=&a->screen;Game *g=a->g;
    Sample *s=ago(f,0),*o=ago(f,RATE_SECS);int span=min_i(RATE_SECS,f->age);
    int x=r.x,y=r.y+(r.h-36)/2;
    icon(c,j,x+12,y+1,34);fit(c,x+54,y+7,184,BOLD,19,WHITE,name_of(j));
    int mined=rate(delta(s->dug[j],o->dug[j]),span),made=rate(delta(s->made[j],o->made[j]),span);
    textf(c,x+250,y+7,BOLD,18,mined?GOLD:DIM,"%d",mined);
    textf(c,x+377,y+7,BOLD,18,made?CYAN:DIM,"%d",made);
    char field[32];snprintf(field,sizeof field,"%" PRId64,f->field[j]);
    fit(c,x+500,y+7,105,REG,18,MUTED,field);
    int n=inventory(g,j),cap=storage_capacity(g,j);
    Color color=n>=cap*.9?RED:BLUE;
    char buf[64];snprintf(buf,sizeof buf,"%d / %d",n,cap);
    fit(c,x+615,y+4,r.w-733,REG,18,color,buf);
    bar(c,(Rect){x+615,y+29,r.w-733,4},(float)n/cap,color);
    if(action(a,(Rect){x+r.w-99,y,90,36},"Locate",CYAN,f->field[j]>0)){
        f->stock_item=j;
        snprintf(a->search,sizeof a->search,"%s",name_of(j));
        a->tab=SITES;a->scroll=a->filter=0;
    }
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
        fit(&a->screen,r.x+4,r.y+9,r.w-635,REG,18,MUTED,buf);
        Rect assign={r.x+r.w-626,r.y,186,36},reset={r.x+r.w-434,r.y,134,36};
        Id target=mined(f->highlight);
        snprintf(buf,sizeof buf,"Target %s",name_of(target));
        bool set=button(a,assign,target?buf:"Choose deposit",GOLD,false);
        if(set&&!target){
            f->drill_filter=a->filter;
            snprintf(f->drill_search,sizeof f->drill_search,"%s",a->search);
            open_panel(a,SURVEY);a->sub=1;return;
        }
        if(over(a,assign))tip(a,"Set drill filters","Select a deposit in Survey to change the target. Apply it here to all matching drills in reach.");
        bool clear=button(a,reset,"Any material",BLUE,false);
        if(over(a,reset))tip(a,"Clear drill filters","Allow every matching drill in reach to mine any material.");
        if(set||clear){
            for(int j=0;j<total;j++){
                Building *b=&g->s.buildings[f->rows[j]];
                if(!b->ghost&&in_reach(a,site(b)))b->filter=clear?0:target;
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
    Fleet *f=monitor(a);if(!f)return;
    Canvas *c=&a->screen;
    if(!a->detail){a->detail=1;f->grid=0;f->stock_item=0;}
    dashboard(a,area);
    int x=area.x,y=area.y+79,w=area.w;
    const char *tabs[]={"Machines","Drills","Grids","Materials"};
    const char *sites[]={"All","Stalled","Input","Blocked","Power","Paused","Plans"};
    const char *grids[]={"All grids","Shortfall","With banks"};
    const char *items[]={"All","Pack 90%+","On site","Producing"};
    int t=tab_buttons(a,(Rect){x,y,w-290,36},tabs,COUNT(tabs),a->tab);
    if(t!=a->tab){a->tab=t;a->filter=a->scroll=0;if(t>=GRIDS)f->grid=0;a->search[0]=0;}
    search_field(a,(Rect){x+w-280,y,280,36},a->tab==GRIDS?"Grid number":a->tab==MATERIALS?"Find item":"Machine or item");
    if(f->stock_item&&strcmp(a->search,name_of(f->stock_item)))f->stock_item=0;
    y+=44;
    int grid=f->grid;
    if(grid){
        char s[40]="Map area   x";
        if(grid>0)snprintf(s,sizeof s,"Grid %d   x",grid);
        if(button(a,(Rect){x+w-145,y,145,34},s,GOLD,true)){f->grid=0;grid=0;a->scroll=0;}
    }
    int filter=tab_buttons(a,(Rect){x,y,grid?w-155:w,34},
        a->tab==GRIDS?grids:a->tab==MATERIALS?items:sites,
        a->tab==GRIDS?COUNT(grids):a->tab==MATERIALS?COUNT(items):COUNT(sites),a->filter);
    if(filter!=a->filter){a->filter=filter;a->scroll=0;}
    y+=41;
    static const char *heading[][6]={
        {"MACHINE","STATUS","SPEED","GRID","LOCATION",NULL},
        {"GRID","SITES","SUPPLIED","OUTPUT W","LOAD W","STORED / CAPACITY"},
        {"MATERIAL","MINED / MIN","MADE / MIN","ON SITE","PACK / CAPACITY",NULL}};
    static const int xpos[][6]={{13,230,387,444,520,0},{14,100,183,325,454,570},{13,250,377,500,615,0}};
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
            a->tab==MINES?"Place a bore to track its status here.":"Build a machine or place a plan to start.");
    }
    int tab=a->tab;
    for(int k=0;k<visible&&k+a->scroll<n;k++){
        Rect r={x,y+k*step,w-16,step-2};int id=f->rows[a->scroll+k];
        box(c,x,r.y,r.w,r.h,over(a,r)?UI_HOVER:k%2?UI_BG:UI_DARK);
        if(tab==MATERIALS)row_material(a,r,id);
        else if(tab==GRIDS)row_grid(a,r,id);
        else row_site(a,r,id);
        if(a->panel!=FLEET||a->tab!=tab)return;
    }
    Rect footer={x,area.y+area.h-38,w,36};
    if(tab<=MINES)bulk(a,footer,n);
    else textf(c,x+5,footer.y+8,REG,18,MUTED,"%d matches   /   %s",n,tab==GRIDS?
        "Select Sites to manage this grid. Stored energy is held in buffer banks.":
        "Rates use the last 10 s. On site includes cargo and machine storage.");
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
static Point at_pixel(Survey *s,int x,int y){
    return bounded((Point){s->start.x+div_floor((x-s->r.x)*s->step,s->pixels),
                           s->start.y+div_floor((y-s->r.y)*s->step,s->pixels)});
}
static bool project(Survey *s,Point p,int *x,int *y){
    Pos i=div_floor((p.x-s->start.x)*s->pixels,s->step);
    Pos j=div_floor((p.y-s->start.y)*s->pixels,s->step);
    if(i < -72||j < -72||i>s->r.w+72||j>s->r.h+72)return false;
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
    int x,y;
    for(int i=0;i<g->s.used;i++){
        Building *b=&g->s.buildings[i];
        if(!a->sub)f->member[i]=false;
        if(!b->kind||!project(s,site(b),&x,&y))continue;
        if(inside(r,x,y)){if(!a->sub)f->member[i]=true;s->sites++;if(b->kind==B_DRILL)s->drills++;}
        int size=TILE*s->pixels/s->step;
        Color ink=b->ghost?LILAC:b->disabled?DIM:stalled(b)?RED:b->kind==B_DRILL?GOLD:CYAN;
        box(c,x-size/2,y-size/2,size,size,UI_DARK);
        if(size>=16)machine_art(c,b->kind,x-size/2,y-size/2,size,b->dir,b->level,a->time,false,0);
        border(c,x-size/2,y-size/2,size,size,ink);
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
    if(g->w.terrain==PLANET)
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
            f->center=f->target=bounded((Point){m->x,m->y});f->mark=i;
        }
        if(over(a,key)){
            if(m->active)tip(a,"Show waypoint","%" PRId64 ", %" PRId64,m->x,m->y);
            else tip(a,"Save waypoint","%s",pin?"Save the white reticle position.":"Save the current position of the robot.");
        }
    }
    Mark *m=f->mark>=0?&g->s.marks[f->mark]:NULL;
    bool selected=m&&m->active;
    bool fold=unlocked(g,T_TELEPORT),ready=!g->s.p.transport_cooldown;
    bool pack=g->s.p.sandbox||g->s.p.fold_charge||inventory(g,P_BATTERY)>0;
    if(action(a,(Rect){x,y+112,85,36},"Clear",RED,selected)){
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
    fit(c,x,y+169,119,BOLD,17,ready?MUTED:GOLD,buf);
    bool origin=g->s.p.sandbox&&g->w.terrain!=PLANET;
    if(action(a,(Rect){x+123,y+158,w-123,38},origin?"Return to origin":"Return to Hub",GOLD,ready))
        jump(a,(Point){origin?0:38,0});
}
void survey_panel(App *a,Rect area){
    Game *g=a->g;Fleet *f=monitor(a);if(!f)return;
    bool sonar=unlocked(g,T_SONAR);
    if(!a->detail){
        f->center=f->target=sonar&&a->cam.detached?bounded((Point){(Pos)a->cam.x,(Pos)a->cam.y}):feet(g);
        f->zoom=1;f->mark=-1;f->dragging=false;a->detail=1;
    }
    int x=area.x,y=area.y,w=area.w-318;
    Survey s={.r={x,y+45,w,area.h-108},.sonar=sonar};
    if(button(a,(Rect){x,y,88,36},"Robot",CYAN,false)){
        f->target=f->center=feet(g);f->mark=-1;
    }
    if(action(a,(Rect){x+94,y,98,36},"View pin",BLUE,sonar||in_reach(a,f->target))){
        view_site(a,f->target);return;
    }
    if(button(a,(Rect){x+198,y,80,36},"Local",MUTED,f->zoom<=1))f->zoom=1;
    if(action(a,(Rect){x+284,y,92,36},"Region",BLUE,sonar))f->zoom=4;
    if(!sonar&&over(a,(Rect){x+284,y,92,36}))tip(a,"Local range","Research Echo mapping to scan regional terrain.");
    int zoom=0;
    if(button(a,(Rect){x+w-85,y,39,36},"-",WHITE,false))zoom++;
    if(button(a,(Rect){x+w-40,y,39,36},"+",WHITE,false))zoom--;
    pan_map(a,&s,zoom);
    plot_map(a,&s);
    char buf[140];
    Rect manage={x+382,y,w-473,36};
    if(a->sub)center(&a->screen,manage,BOLD,17,GOLD,"Pick drill target");
    else if(s.sites){
        snprintf(buf,sizeof buf,"Manage %d sites",s.sites);
        if(button(a,manage,buf,CYAN,false)){
            open_panel(a,FLEET);a->detail=1;f->grid=-1;f->stock_item=0;
            if(f->highlight&&s.drills)a->tab=MINES;
            return;
        }
        if(over(a,manage))tip(a,"Select an outpost","Manage machines with centres inside this map area. Zoom or pan to adjust the selection.");
    }else center(&a->screen,manage,REG,16,MUTED,sonar?"Echo mapping":"Local scan");
    snprintf(buf,sizeof buf,"PIN    %" PRId64 " , %" PRId64,f->target.x,f->target.y);
    y=area.y+area.h-54;
    fit(&a->screen,x+4,y,w-334,BOLD,19,WHITE,buf);
    right_text(&a->screen,x+w-3,y+2,REG,17,MUTED,"Click to pin   /   Drag to pan   /   Wheel to zoom");
    if(s.pending)snprintf(buf,sizeof buf,"Scanning   /   %d sectors left",s.pending);
    else if(f->highlight)snprintf(buf,sizeof buf,"%s   /   Set this target in Fleet > Drills.",name_of(mined(f->highlight)));
    else snprintf(buf,sizeof buf,"%s",!sonar?"Local scan   /   Research Echo mapping for distant deposits.":
        s.stored?"Dark sectors contain saved edits. Visit to refresh.":"Select a deposit to locate it. Gold marks show saved waypoints.");
    fit(&a->screen,x+4,y+28,w-8,REG,17,s.pending?CYAN:MUTED,buf);
    ore_list(a,&s,(Rect){x+w+18,area.y,300,area.h-213});
    if(a->sub&&f->highlight){
        // Changing a target must not silently widen a map or grid selection.
        open_panel(a,FLEET);a->detail=1;a->tab=MINES;a->filter=f->drill_filter;
        snprintf(a->search,sizeof a->search,"%s",f->drill_search);
        return;
    }
    marks(a,(Rect){x+w+18,area.y+area.h-199,300,199});
}
