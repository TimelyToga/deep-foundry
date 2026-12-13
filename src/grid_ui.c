#include "grid_art.h"
#include <inttypes.h>

// Keep selection tied to a station. Network numbers change after construction.
// The watch list is disposable and allocated only when the player opens it.
typedef struct GridUI {
    GridWatch grids[MAX_BUILDINGS+1];
    int rows[MAX_BUILDINGS];
    int quoted,network,station;
} GridUI;

void grid_view(App *a,int site){
    open_panel(a,FLEET);
    a->sub=8;
    a->selected=site;
    a->scroll=-1;
    if(a->grid_ui)a->grid_ui->quoted=0;
}
void grid_ui_destroy(App *a){
    free(a->grid_ui);
    a->grid_ui=NULL;
}

static bool risk(const GridWatch *q){return q->deficit||q->night_deficit;}
static void grid_row(App *a,Rect r,const GridWatch *q,bool active){
    Canvas *c=&a->screen;
    Color state=q->deficit?RED:q->night_deficit?GOLD:q->demand?GREEN:MUTED;
    panel_box(c,r,active?0x17364a:over(a,r)?UI_HOVER:UI_SHEET,active?CYAN:UI_EDGE);
    if(active)box(c,r.x+1,r.y+5,3,r.h-10,CYAN);
    int x=r.x+12,y=r.y+r.h/2,right=r.x+r.w-12;
    textf(c,x,y-23,BOLD,18,active?CYAN:WHITE,"Grid %d",q->network);
    const char *status=q->deficit?"Short now":q->night_deficit?"Night risk":q->demand?"Supplied":"Idle";
    right_text(c,right,y-21,BOLD,16,state,status);
    char s[48],n[32];
    count_text(n,sizeof n,q->demand);
    snprintf(s,sizeof s,"%s W",n);
    right_text(c,right,y+2,REG,16,MUTED,s);
    textf(c,x,y+2,BOLD,16,state,"%d%%",q->percent);
    bar(c,(Rect){x+48,y+10,r.w-145,5},q->percent/100.f,state);
}

// Keep IDs in world order while running. A changing forecast must not move a
// different grid under the pointer. Only visible rows pay for text and art.
static GridWatch *directory(App *a,Rect r){
    GridUI *ui=a->grid_ui;
    Game *g=a->g;
    int choice=a->selected>=0&&a->selected<g->s.used?g->s.buildings[a->selected].network:0;
    int worst=1,risks=0;
    for(int i=1;i<=g->network_count;i++){
        GridWatch *q=&ui->grids[i],*w=&ui->grids[worst];
        risks+=risk(q);
        if(q->deficit>w->deficit||(q->deficit==w->deficit&&q->night_deficit>w->night_deficit))
            worst=i;
    }
    if(choice<1||choice>g->network_count){
        choice=worst;
        a->selected=ui->grids[choice].focus;
        a->scroll=-1;
    }
    char all[32],alerts[32];
    snprintf(all,sizeof all,"All   %d",g->network_count);
    snprintf(alerts,sizeof alerts,"At risk   %d",risks);
    const char *tabs[]={all,alerts};
    int filter=tab_buttons(a,(Rect){r.x,r.y,r.w,34},tabs,2,a->filter);
    if(filter!=a->filter){a->filter=filter;a->scroll=-1;}
    search_field(a,(Rect){r.x,r.y+41,r.w,33},"Grid number");
    const char *query=a->search+(*a->search=='#');
    char *end;
    long number=strtol(query,&end,10);
    int n=0,current=-1;
    for(int i=1;i<=g->network_count;i++){
        if(*query&&(*end||i!=number))continue;
        if(filter&&!risk(&ui->grids[i]))continue;
        if(i==choice)current=n;
        ui->rows[n++]=i;
    }
    r.y+=83;r.h-=83;
    int visible=max_i(1,r.h/59),step=min_i(72,r.h/min_i(visible,max_i(1,n)));
    if(!n){
        center(&a->screen,(Rect){r.x,r.y+8,r.w,36},REG,18,MUTED,
               *query?"No matching grid":"No grids at risk");
        return &ui->grids[choice];
    }
    int move=key(a,SDL_SCANCODE_DOWN)-key(a,SDL_SCANCODE_UP);
    if(move||a->scroll<0||(current<0&&*query&&a->editing)){
        current=current<0?0:(current+move+n)%n;
        a->scroll=bound(a->scroll,current-visible+1,current);
        int id=ui->rows[current];
        if(id!=choice){choice=id;a->selected=ui->grids[id].focus;}
    }
    scroll_bar(a,r,n,visible,&a->scroll);
    r.w-=n>visible?11:0;
    r.h=step-5;
    for(int j=a->scroll;j<min_i(n,a->scroll+visible);j++,r.y+=step){
        int id=ui->rows[j];
        if(click(a,r)){choice=id;a->selected=ui->grids[id].focus;}
        grid_row(a,r,&ui->grids[id],choice==id);
    }
    return &ui->grids[choice];
}

static void station(App *a,Rect r,int network){
    Game *g=a->g;Canvas *c=&a->screen;
    int x=r.x+9,y=r.y+10,right=r.x+r.w-9;
    panel_box(c,r,UI_DARK,UI_EDGE);
    int move=0;
    if(button(a,(Rect){right-65,y,30,34},"<",BLUE,false))move=-1;
    if(button(a,(Rect){right-30,y,30,34},">",BLUE,false))move=1;
    if(over(a,(Rect){right-65,y,65,34}))tip(a,"Browse stations","Select another station on grid %d.",network);
    if(move)for(int n=0,i=a->selected;n<g->s.used;n++){
        i=(i+move+g->s.used)%g->s.used;
        if(g->s.buildings[i].network==network){a->selected=i;break;}
    }
    Building *b=&g->s.buildings[a->selected];
    machine_art(c,b->kind,x,y,36,b->dir,b->level,a->time,b->status==WORKING,b->cargo.id);
    fit(c,x+44,y-3,r.w-134,BOLD,18,WHITE,machines[b->kind].name);
    char s[80];
    snprintf(s,sizeof s,"%" PRId64 ", %" PRId64,b->x,b->y);
    fit(c,x+44,y+19,r.w-134,REG,15,MUTED,s);
    bool inspect=unlocked(g,T_DRONES)||check_range(a,b->x+8,b->y+8);
    bool view=inspect||unlocked(g,T_SONAR);
    int w=(right-x-6)/2;
    Rect inspect_btn={x,y+46,w,34},camera={x+w+6,y+46,w,34};
    if(action(a,inspect_btn,"Inspect",CYAN,inspect)){
        open_panel(a,STATION);a->selected=(int)(b-g->s.buildings);
    }
    if(action(a,camera,"View",BLUE,view)){
        open_panel(a,CLOSED);focus_camera(a,b->x+8,b->y+8);
    }
    if(over(a,inspect_btn)&&!inspect)tip(a,"Out of reach","Move closer or research Remote construction.");
    if(over(a,camera)&&!view)tip(a,"Out of range","Move closer or research Echo mapping.");
}

static void build_link(App *a,Rect r,int kind,const char *name){
    const Machine *m=&machines[kind];
    bool known=unlocked(a->g,m->tech);
    char s[80];
    snprintf(s,sizeof s,"%s %s",known?"Build":"Unlock",name);
    if(button(a,r,s,known?BLUE:LILAC,false)){
        if(known)pick_building(a,kind);
        else pick_tech(a,m->tech);
    }
    if(over(a,r)){
        if(!known)tip(a,m->name,"Research %s. %s",techs[m->tech].name,m->help);
        else{
            Stack first=m->cost[0],second=m->cost[1],last=m->cost[2];
            char extra[64]="";
            if(last.id)snprintf(extra,sizeof extra,", %d %s",last.n,name_of(last.id));
            tip(a,m->name,"Cost per machine is %d %s, %d %s%s. %s",
                first.n,name_of(first.id),second.n,name_of(second.id),extra,m->help);
        }
    }
}

static void budget_row(App *a,Rect r,int kind,const char *link,const char *held,const char *plan,Color tint){
    Canvas *c=&a->screen;
    int y=r.y+r.h/2;
    int split=r.x+r.w*37/100;
    int size=min_i(44,r.h-6);
    box(c,r.x+11,r.y,r.w-22,1,UI_EDGE);
    machine_art(c,kind,r.x+11,y-size/2,size,0,0,a->time,false,0);
    fit(c,r.x+62,y-11,split-r.x-70,BOLD,18,WHITE,held);
    fit(c,split,y-11,r.x+r.w-155-split,BOLD,18,tint,plan);
    build_link(a,(Rect){r.x+r.w-142,y-17,131,34},kind,link);
}

static void steam_reserve(App *a,Rect r){
    Game *g=a->g;
    Progress *p=&g->s.p;
    Canvas *c=&a->screen;
    int x=r.x+13,y=r.y+r.h/2;
    int levels[]={0,8,32,128};
    char s[80];
    text(c,x,y-10,BOLD,17,WHITE,"Freight reserve");
    for(int i=0;i<COUNT(levels);i++){
        Rect b={x+137+i*52,y-16,47,32};
        snprintf(s,sizeof s,"%d",levels[i]);
        if(button(a,b,s,CYAN,p->reserve_steam==levels[i])){
            p->reserve_steam=levels[i];
            if(a->grid_ui)a->grid_ui->quoted=0;
        }
    }
    int stock=inventory(g,M_STEAM),spare=spare_steam(g);
    snprintf(s,sizeof s,"%d steam held   /   %d free",stock-spare,spare);
    fit(c,x+359,y-10,r.w-382,BOLD,17,p->reserve_steam?CYAN:MUTED,s);
    if(over(a,r)){
        tip(a,"Steam for shipping","Keep up to %d steam in the pack for freight. Turbine loads and automatic production can use the other %d. Shipping can use all %d.",
            p->reserve_steam,spare,stock);
    }
}

static void transfer(App *a,Rect r,const GridWatch *q){
    GridUI *ui=a->grid_ui;
    Game *g=a->g;Canvas *c=&a->screen;
    char s[88];
    int stock=inventory(g,M_STEAM),y=r.y+r.h/2;
    int x=r.x+10,right=r.x+r.w-10;
    icon(c,M_STEAM,x,y-14,28);
    snprintf(s,sizeof s,"%d steam in pack",stock);
    fit(c,x+34,y-11,169,BOLD,18,WHITE,s);
    const char *hint=!q->night_deficit?"No top-up needed":
        !q->turbines?"Build a steam turbine":
        q->remote==q->turbines?"Move closer to load":
        !stock?"Make steam in a boiler":
        !spare_steam(g)?"Held for freight":
        !q->load?"No room in reach":
        q->load<q->extra_steam?"Partial top-up":"Full top-up";
    fit(c,x+206,y-10,r.w-511,REG,17,MUTED,hint);
    if(button(a,(Rect){right-272,y-18,103,36},"Get steam",BLUE,false)){
        pick_item(a,M_STEAM);return;
    }
    Rect load={right-161,y-18,161,36};
    if(q->load)snprintf(s,sizeof s,"Load %d steam",q->load);
    else snprintf(s,sizeof s,"Load steam");
    if(action(a,load,s,GOLD,q->load>0)){
        int paid=0;
        if(ui->station==a->selected&&ui->network==q->network&&ui->quoted==q->load)
            paid=grid_refuel(g,q->network,q->load);
        if(paid)notice(g,GREEN,"Loaded %d steam into grid %d",paid,q->network);
        else notice(g,GOLD,"The grid or price changed. Check the amount again.");
    }
    ui->quoted=q->load;ui->network=q->network;ui->station=a->selected;
    if(over(a,load)){
        if(q->load)tip(a,"Load turbines","Spend %d steam from your pack on grid %d only. %d turbines are out of reach.",
            q->load,q->network,q->remote);
        else tip(a,"Load turbines","%s. Only reachable turbines on this grid can take steam.",hint);
    }
}

static void budget(App *a,Rect r,const GridWatch *q){
    Canvas *c=&a->screen;
    int step=(r.h-143)/3;
    char held[96],plan[96];
    panel_box(c,r,UI_SHEET,UI_EDGE);
    int x=r.x+14,y=r.y+12;
    if(q->night_deficit)
        snprintf(plan,sizeof plan,"Night   /   %d W short on average",q->night_deficit);
    else snprintf(plan,sizeof plan,"Night   /   Enough energy");
    fit(c,x,y,r.w/2-16,BOLD,20,q->night_deficit?GOLD:GREEN,plan);
    fit(c,x+r.w/2,y+2,r.w/2-25,REG,16,MUTED,
        q->vents?"180 s at this load, no deliveries or vents":"180 s at this load, no deliveries");
    if(over(a,(Rect){r.x,r.y,r.w,45}))
        tip(a,"Night estimate","Starts with today's charge and fuel. Use either full banks or turbines with steam. These are minimums. Charging and fuel use can change the result.");
    Rect row={r.x,r.y+46,r.w,step};
    snprintf(held,sizeof held,"%d array%s   /   %d shaded",q->arrays,q->arrays==1?"":"s",q->shaded);
    snprintf(plan,sizeof plan,"%d W at night",q->night_solar);
    if(!q->arrays)snprintf(plan,sizeof plan,"Leave 32 clear cells above");
    else if(q->shaded)snprintf(plan,sizeof plan,"%d W at night   /   Check roofs",q->night_solar);
    else if(q->extra_banks&&grid_solar(a->g,q,0)<=q->demand)
        snprintf(plan,sizeof plan,"%d W at night   /   No solar surplus",q->night_solar);
    budget_row(a,row,B_SOLAR,"array",held,plan,q->shaded?GOLD:MUTED);
    if(over(a,(Rect){row.x,row.y,row.w-150,row.h}))
        tip(a,"Solar output","Peak %d W, night %d W. Surplus power charges banks. Check for shade within 32 cells above each array.",grid_solar(a->g,q,0),q->night_solar);
    row.y+=step;
    int pct=q->capacity?(int)(100LL*q->charged/q->capacity):0;
    snprintf(held,sizeof held,"%d bank%s   /   %d%% charged",q->banks,q->banks==1?"":"s",pct);
    if(!q->banks)snprintf(held,sizeof held,"No buffer banks");
    if(q->extra_banks)snprintf(plan,sizeof plan,"Add %d full bank%s",q->extra_banks,q->extra_banks==1?"":"s");
    else snprintf(plan,sizeof plan,"No extra banks needed");
    budget_row(a,row,B_BATTERY,"bank",held,plan,q->extra_banks?CYAN:MUTED);
    if(over(a,(Rect){row.x,row.y,row.w-150,row.h}))
        tip(a,"Buffer banks","Stored %" PRId64 " of %" PRId64 " watt-ticks. Charge new banks with surplus power before dusk. This estimate assumes standard banks.",q->charged,q->capacity);
    row.y+=step;
    snprintf(held,sizeof held,"%d turbine%s   /   %d steam",q->turbines,q->turbines==1?"":"s",q->steam);
    if(q->extra_turbines)snprintf(plan,sizeof plan,"Or add %d turbine%s + %d steam",q->extra_turbines,q->extra_turbines==1?"":"s",q->extra_steam);
    else if(q->extra_steam)snprintf(plan,sizeof plan,"Or add %d steam",q->extra_steam);
    else snprintf(plan,sizeof plan,"No extra steam needed");
    budget_row(a,row,B_TURBINE,"turbine",held,plan,q->extra_steam?CYAN:MUTED);
    if(over(a,(Rect){row.x,row.y,row.w-150,row.h}))
        tip(a,"Steam turbines","The estimate counts fuel already burning and stored steam. Add turbines if the current ones cannot deliver enough watts.");
    row.y+=step;
    box(c,row.x+1,row.y,row.w-2,r.y+r.h-row.y-3,UI_DARK);
    steam_reserve(a,(Rect){row.x,row.y,row.w,46});
    row.y+=41;
    transfer(a,(Rect){row.x,row.y,row.w,r.y+r.h-row.y},q);
}

static void summary(App *a,Rect r,const GridWatch *q){
    Canvas *c=&a->screen;int x=r.x,y=r.y+3;
    char s[80];
    textf(c,x,y,BOLD,25,WHITE,"Grid %d",q->network);
    snprintf(s,sizeof s,"%d%% supplied",q->percent);
    fit(c,x+134,y+4,127,BOLD,18,q->deficit?RED:GREEN,s);
    snprintf(s,sizeof s,"%d W generated",q->generated);
    fit(c,x+277,y+4,159,BOLD,18,MUTED,s);
    if(q->deficit)snprintf(s,sizeof s,"%d W short now",q->deficit);
    else if(q->demand>q->generated)snprintf(s,sizeof s,"%d W from banks",q->demand-q->generated);
    else if(q->generated>q->demand)snprintf(s,sizeof s,"%d W surplus",q->generated-q->demand);
    else if(q->demand)snprintf(s,sizeof s,"Demand met");
    else snprintf(s,sizeof s,"No demand");
    right_text(c,x+r.w,y+4,BOLD,19,q->deficit?RED:CYAN,s);
    if(over(a,r))tip(a,"Last tick","%d W generated for %d W of demand. Batteries can absorb or supply the difference. %d generators, with %d W available from fuel excluding vents.",
        q->generated,q->demand,q->generators,q->fuel_watts);
}

static void empty_page(App *a,Rect r){
    Canvas *c=&a->screen;
    bool updating=a->g->power_dirty&&a->g->s.used;
    int mid=r.x+r.w/2,y=r.y+r.h/2;
    panel_box(c,r,UI_DARK,UI_EDGE);
    for(int i=0;i<3;i++){
        int kinds[]={B_SOLAR,B_BATTERY,B_TURBINE};
        machine_art(c,kinds[i],mid-131+94*i,y-127,74,0,0,a->time,false,0);
    }
    center(c,(Rect){r.x,y-40,r.w,38},BOLD,26,WHITE,updating?"Updating power grids":"No power grids yet");
    center(c,(Rect){r.x,y+5,r.w,29},REG,19,MUTED,updating?
        "Resume time to update connections.":"Place a machine within six tiles of a turbine or an array. Use grid poles to extend the connection.");
    build_link(a,(Rect){mid-246,y+60,157,38},B_TURBINE,"turbine");
    build_link(a,(Rect){mid-78,y+60,157,38},B_SOLAR,"array");
    build_link(a,(Rect){mid+90,y+60,157,38},B_POLE,"pole");
    steam_reserve(a,(Rect){mid-340,y+117,680,48});
}

void grid_panel(App *a,Rect r){
    Canvas *c=&a->screen;
    Game *g=a->g;
    int left=r.w*27/100;
    text(c,r.x,r.y+3,BOLD,25,WHITE,"Power");
    if(button(a,(Rect){r.x+left-120,r.y,120,35},"< Fleet grids",BLUE,false)){
        open_panel(a,FLEET);a->tab=2;return;
    }
    if(!grid_ready(g)){
        if(a->grid_ui)a->grid_ui->quoted=0;
        empty_page(a,(Rect){r.x,r.y+48,r.w,r.h-48});
        return;
    }
    if(!a->grid_ui)a->grid_ui=calloc(1,sizeof(GridUI));
    if(!a->grid_ui){
        center(c,r,BOLD,19,RED,"Not enough memory to show grid forecasts.");return;
    }
    grid_watch(g,a->grid_ui->grids);
    GridWatch *q=directory(a,(Rect){r.x,r.y+48,left,r.h-155});
    if(a->selected<0||a->selected>=g->s.used)return;
    station(a,(Rect){r.x,r.y+r.h-100,left,100},q->network);
    if(a->panel!=FLEET)return;
    r.x+=left+18;r.w-=left+18;
    summary(a,(Rect){r.x,r.y,r.w,42},q);
    int h=262+(r.h-497)/3;
    solar_chart(a,(Rect){r.x,r.y+48,r.w,r.h-h-58},q);
    budget(a,(Rect){r.x,r.y+r.h-h,r.w,h},q);
}
