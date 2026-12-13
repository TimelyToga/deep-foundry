#include "app.h"
#include "helios.h"

void open_mining_plan(App *a){
    a->modal=1;
    a->qty=2;
    a->recipe=32;
    a->wing_step=0;
    a->scroll=0;
    a->group_review=(MiningPlan){.helios=a->sub==6};
}

void fleet_adjust(App *a,Rect r,int *value,int maximum,bool double_step){
    Canvas *c=&a->screen;
    int x=r.x,y=r.y,w=r.w;
    char buf[88];
    snprintf(buf,sizeof buf,"%s   %d",double_step?"Drones per crew":"Maximum crews",*value);
    fit(c,x,y+8,w-164,BOLD,17,WHITE,buf);
    if(button(a,(Rect){x+w-154,y,39,35},"-",WHITE,false))
        *value=max_i(1,double_step?*value/2:*value-1);
    if(button(a,(Rect){x+w-110,y,39,35},"+",WHITE,false))
        *value=min_i(maximum,double_step?*value*2:*value+1);
    if(button(a,(Rect){x+w-66,y,66,35},"Max",CYAN,*value==maximum))*value=maximum;
}
static void route_controls(App *a,Rect r){
    int x=r.x,y=r.y,w=r.w;
    fleet_adjust(a,(Rect){x,y,w,35},&a->qty,MAX_MARKS,false);
    fleet_adjust(a,(Rect){x,y+41,w,35},&a->recipe,wing_limit(a->g),true);
    int third=(w-12)/3;
    const char *label[]={"Stay here","Sector +","Sector -"};
    const int step[]={0,1,-1};
    for(int j=0;j<3;j++){
        Rect option={x+(third+6)*j,y+85,third,36};
        if(button(a,option,label[j],GOLD,a->wing_step==step[j]))a->wing_step=step[j];
        if(over(a,option))tip(a,"When a mine runs dry","%s",j?
            "Pay one spare cell pack to move to the next unmarked sector in this direction. It needs a powered depot in range.":
            "Stop at the current mine. Recall or redirect an exhausted crew in Dispatch.");
    }
}
static void demand(App *a,Rect r,const MiningPlan *p,int j){
    Canvas *c=&a->screen;
    int x=r.x+11,y=r.y+(r.h-58)/2,w=r.w-22;
    int site=ships[p->type].site[j];
    Color color=asteroids[site].tint;
    Id id=asteroids[site].ore;
    int n=p->scheduled[j]+p->shortfall[j];
    panel_box(c,r,UI_SHEET,UI_EDGE);
    icon(c,id,x,y+2,40);
    fit(c,x+56,y,w-220,BOLD,19,WHITE,name_of(id));
    char text_[128];
    snprintf(text_,sizeof text_,"%d / %d",p->scheduled[j],n);
    right_text(c,x+w,y+1,MONO,15,p->shortfall[j]?GOLD:GREEN,n?text_:"Covered");
    snprintf(text_,sizeof text_,"%d crew%s   /   %d incoming   /   %d left",
             p->crews_for[j],p->crews_for[j]==1?"":"s",p->incoming[j],p->shortfall[j]);
    fit(c,x+56,y+24,w-56,REG,16,MUTED,text_);
    bar(c,(Rect){x,y+51,w,5},n?p->scheduled[j]/(float)n:1.f,color);
    if(over(a,r))tip(a,asteroids[site].name,"Crews split by remaining demand after current orders and depot loads. Marked mines take priority. Each cut can certify one ship or relay delivery.");
}

static void routes(App *a,Rect r,const MiningPlan *p){
    Canvas *c=&a->screen;
    int x=r.x,y=r.y,w=r.w,right=x+w-22;
    char s[156];
    snprintf(s,sizeof s,"%d crews   /   %d drones   /   +%d W",p->count,p->assigned,p->watts);
    fit(c,x,y,w-148,BOLD,21,CYAN,s);
    if(p->count){
        int seconds=p->min_ticks/30;
        if(seconds>=3600)snprintf(s,sizeof s,"Min. %dh %dm",seconds/3600,seconds/60%60);
        else if(seconds>=60)snprintf(s,sizeof s,"Min. %dm %ds",seconds/60,seconds%60);
        else snprintf(s,sizeof s,"Min. %.1f s",p->min_ticks/30.);
        right_text(c,x+w,y+4,MONO,16,WHITE,s);
        if(over(a,(Rect){x+w-148,y,148,28}))tip(a,"Minimum flight time",
            "The slowest crew needs at least this long to cut and unload full loads. Searches, distance, grid shortages, refills and depot queues take extra time.");
    }
    text(c,x+8,y+36,BOLD,15,MUTED,"MINE   /   SECTOR");
    const int offs[]={253,160,70,0};
    const char *col[]={"DRONES","ORE","POWER","PACKS"};
    for(int i=0;i<4;i++)right_text(c,right-offs[i],y+36,BOLD,15,MUTED,col[i]);
    Rect list={x,y+61,w,r.h-125};
    int pitch=bound(list.h/max_i(p->count,1),35,56);
    int rows=list.h/pitch;
    scroll_bar(a,list,p->count,rows,&a->scroll);
    if(!p->count){
        machine_art(c,B_DEPOT,x+w/2-30,list.y+list.h/2-60,60,0,0,a->time,false,0);
        center(c,(Rect){x,list.y+list.h/2+17,w,26},REG,17,MUTED,"No new crews assigned");
    }
    for(int i=a->scroll;i<min_i(p->count,a->scroll+rows);i++){
        MiningRun v=p->runs[i];
        int site=ships[p->type].site[v.lane];
        const Asteroid *rock=&asteroids[site];
        Rect row={x,list.y+(i-a->scroll)*pitch,w-12,pitch-4};
        panel_box(c,row,over(a,row)?UI_HOVER:UI_DARK,UI_EDGE);
        int mid=row.y+row.h/2;
        box(c,row.x+1,row.y+1,3,row.h-2,rock->tint);
        icon(c,rock->ore,x+9,mid-12,24);
        snprintf(s,sizeof s,"%s   %lld",rock->name,(long long)v.sector);
        fit(c,x+40,mid-10,w-378,BOLD,17,rock->tint,s);
        int value[]={v.drones,v.quota,wing_watts(v.drones),v.cells};
        for(int k=0;k<4;k++){
            snprintf(s,sizeof s,"%d%s",value[k],k==2?" W":"");
            right_text(c,right-offs[k],mid-9,MONO,15,k==3?GOLD:WHITE,s);
        }
        if(over(a,row)){
            const Building *dock=&a->g->s.buildings[v.depot];
            tip(a,rock->name,"Waypoint %02d%s. Depot at %lld, %lld on grid %d. Populated sites take priority. The grid may slow down under the new load.",
                v.mark+1,v.established?"":" (reusable)",(long long)dock->x,(long long)dock->y,dock->network);
        }
    }
    int bot=r.y+r.h;
    box(c,x,bot-60,w,1,UI_EDGE);
    int spare=automation_stock(a->g,P_BATTERY);
    snprintf(s,sizeof s,"%d spare packs    /    %d reserved    /    %d drones %s",
        spare,a->g->s.p.reserve_packs,p->count?p->spare_drones:inventory(a->g,P_DRONE),
        p->count?"left idle":"available");
    fit(c,x,bot-48,w,REG,17,WHITE,s);
    int grid=0,deficit=0;
    for(int i=0;i<p->count;i++){
        int k=a->g->s.buildings[p->runs[i].depot].network;
        Network *net=&a->g->networks[k];
        int extra=0;
        for(int j=0;j<p->count;j++){
            if(a->g->s.buildings[p->runs[j].depot].network==k)
                extra+=wing_watts(p->runs[j].drones);
        }
        int gap=net->demand+extra-net->rated;
        if(gap>deficit){deficit=gap;grid=k;}
    }
    if(deficit)snprintf(s,sizeof s,"Grid %d   /   Add about %d W for full speed at this light.",grid,deficit);
    else snprintf(s,sizeof s,"Crews use marked mines first, then split by ore demand.");
    fit(c,x,bot-23,w,BOLD,16,deficit?GOLD:MUTED,s);
    if(deficit&&over(a,(Rect){x,bot-29,w,29}))tip(a,"Power estimate","This is the largest grid shortfall. It uses current solar output and assumes fueled generators. Batteries can cover temporary peaks.");
}

void mining_plan_panel(App *a,Rect area){
    Game *g=a->g;Canvas *c=&a->screen;
    int x=area.x,y=area.y,w=area.w,h=area.h,left=w*42/100;
    int bottom=y+h;
    bool ring=a->sub==6;
    if(button(a,(Rect){x,y,111,36},ring?"<  Helios":"<  Starport",CYAN,false)){a->modal=0;return;}
    char title[160];
    snprintf(title,sizeof title,"Mine fleet   /   %s",ring?lands[a->tab].name:ships[a->tab].name);
    fit(c,x+129,y+2,w-410,BOLD,24,WHITE,title);
    if(button(a,(Rect){x+w-264,y,125,36},"Outposts",CYAN,false)){
        open_outposts(a,ships[a->tab].site[0],g->s.p.belt_sector,-1);return;
    }
    if(button(a,(Rect){x+w-130,y,130,36},"View crews",BLUE,false)){choose_wing(a,-1,0);return;}
    int yy=y+55,end=bottom-95;
    route_controls(a,(Rect){x,end-121,left,121});
    MiningPlan p;
    project_plan(g,a->tab,a->qty,a->recipe,a->wing_step,a->group_review.guard,ring,&p);
    bool option=p.refinery_target||p.guard;
    if(option){
        Rect toggle={x,end-163,left,35};
        bool recommend=!p.guard&&p.cells+1>automation_stock(g,P_BATTERY);
        const char *label=p.guard?"Keep refinery running    /    On":
            recommend?"Keep refinery running    /    Recommended":"Keep refinery running    /    Off";
        if(button(a,toggle,label,recommend?GOLD:CYAN,p.guard))
            project_plan(g,a->tab,a->qty,a->recipe,a->wing_step,!p.guard,ring,&p);
        if(over(a,toggle))tip(a,"Keep refinery running",
            "Leave a Guide waypoint and drones for pack inputs. These crews leave two packs above your personal reserve for inputs and shipping. Other orders can still spend them.");
    }
    int pair=(end-yy-(option?198:173))/2;
    text(c,x,yy+5,BOLD,16,MUTED,ring?"ORE FOR THIS RELAY":"ORE FOR THIS SHIP");
    snprintf(title,sizeof title,"NEAR SECTOR %lld",(long long)g->s.p.belt_sector);
    right_text(c,x+left,yy+5,MONO,15,MUTED,title);
    for(int j=0;j<2;j++)demand(a,(Rect){x,yy+34+j*pair,left,pair-7},&p,j);
    routes(a,(Rect){x+left+24,yy,w-left-24,end-yy},&p);
    panel_box(c,(Rect){x,bottom-80,w,80},UI_SHEET,UI_EDGE);
    int available=automation_stock(g,P_BATTERY);
    bool short_on_fuel=p.cells+1+(p.guard?REFINERY_PACKS:0)>available;
    if(!p.blocked)snprintf(title,sizeof title,"1 pack now    /    %d for mining    /    %s",p.cells,p.step?"1 per move":"no moves");
    fit(c,x+15,bottom-68,w-245,BOLD,19,p.blocked||short_on_fuel?GOLD:CYAN,p.blocked?p.blocked:title);
    if(p.blocked)snprintf(title,sizeof title,"Review orders in Dispatch or change the crew limits.");
    else if(p.guard)snprintf(title,sizeof title,"Guide pin %02d stays free. Crews leave two spare packs for refinery inputs and shipping.",p.guide_mark+1);
    else if(short_on_fuel&&p.refinery_target)snprintf(title,sizeof title,"Fuel will run short. Keep the refinery running to leave drones and a pin for pack inputs.");
    else if(short_on_fuel)snprintf(title,sizeof title,"More packs needed. Set up a Cell refinery in Dispatch or supply packs yourself.");
    else snprintf(title,sizeof title,"%s Drones return after unloading.",p.step?
        "Exhausted crews move along the belt.":"Crews stop if a deposit runs out.");
    fit(c,x+15,bottom-39,w-245,REG,17,short_on_fuel&&!p.blocked&&!p.guard?GOLD:MUTED,title);
    Rect send={x+w-211,bottom-61,194,42};
    const MiningPlan *last=&a->group_review;
    bool same_settings=last->type==p.type&&last->crews==p.crews&&last->size==p.size&&last->step==p.step&&last->guard==p.guard&&last->helios==p.helios;
    if(action(a,send,"Dispatch crews",GOLD,!p.blocked&&same_settings&&last->count)){
        const char *why=send_mining_plan(g,last);
        if(why)notice(g,GOLD,"%s",why);
        else{if(ring)helios_view(a,p.type);else port_view(a,p.type);return;}
    }
    if(over(a,send))tip(a,"One-time fleet order","Spend one spare cell pack now. Crews spend mining and travel charge as they work. Cargo stays available until spent.");
    a->group_review=p;
}
