#include "app.h"
#include "drones.h"
#include <inttypes.h>

static bool mine(const Game *g,int i){
    return i>=0&&i<MAX_MARKS&&g->s.marks[i].active&&g->s.p.mark_radius[i]>0;
}
void routes_view(App *a,int mark){
    open_panel(a,DISPATCHER);
    a->tab=5;a->sub=0;a->detail=mine(a->g,mark)?mark:-1;
}

// Only deployed crews have a destination. Use the same assignment as the
// power bill, even when a closer depot exists. Never rescan all buildings.
typedef struct {
    int ids[MAX_MARKS],dock[MAX_MARKS];
    int n,drones,cargo,depots,powered,crews,paused;
} Routes;

static Routes manifest(Game *g){
    Routes r={0};
    bool listed[MAX_MARKS]={0};
    for(int i=0;i<MAX_MARKS;i++){
        if(!mine(g,i))continue;
        Wing *w=&g->s.p.wings[i];
        int k=g->wing_dock[i];
        Building *b=k>=0&&k<g->s.used?&g->s.buildings[k]:NULL;
        bool linked=w->drones&&b&&b->kind==B_DEPOT&&!b->disabled&&!b->ghost;
        r.dock[i]=linked?k:-1;
        r.crews+=!!w->drones;r.paused+=w->hold;
        r.drones+=w->drones;r.cargo+=w->cargo;
    }
    // Keep crews with a shared destination together, in pin order.
    for(int i=0;i<MAX_MARKS;i++){
        if(!mine(g,i)||listed[i]||!g->s.p.wings[i].drones)continue;
        if(r.dock[i]>=0){
            r.depots++;
            r.powered+=depot_powered(g,&g->s.buildings[r.dock[i]]);
        }
        for(int j=i;j<MAX_MARKS;j++)if(mine(g,j)&&g->s.p.wings[j].drones&&r.dock[j]==r.dock[i]){
            listed[j]=true;
            r.ids[r.n++]=j;
        }
    }
    for(int i=0;i<MAX_MARKS;i++)if(mine(g,i)&&!listed[i])r.ids[r.n++]=i;
    return r;
}

static int state(Game *g,int i,int dock){
    Wing *w=&g->s.p.wings[i];
    if(g->s.p.wing_lot[i]<0)return W_FULL;
    if(w->hold&&!w->cargo)return W_PAUSED;
    if(!w->drones)return W_READY;
    if(dock<0)return W_PORT;
    int s=g->wing_status[i];
    // A service turn can choose a new dock after reporting a power fault.
    Building *b=&g->s.buildings[dock];
    if(s==W_POWER||s==W_PORT||s==W_GRID||s==W_FLY||s==W_MINING||s==W_READY||s==W_SEARCH){
        if(!depot_powered(g,b))return W_POWER;
        if(b->fraction<100)return W_GRID;
        if(w->cargo)return W_FLY;
        if(s==W_POWER||s==W_PORT||s==W_GRID)return W_READY;
    }
    return s==W_PAUSED?W_READY:s;
}
static Color route_color(int s){
    if(s==W_READY||s==W_PAUSED)return MUTED;
    if(s==W_STOCK)return GREEN;
    if(s==W_FLY||s==W_SEARCH||s==W_MINING)return CYAN;
    if(s==W_POWER||s==W_PORT)return RED;
    return GOLD;
}
static const char *instruction(Game *g,int i,int s){
    Wing *w=&g->s.p.wings[i];
    if(!unlocked(g,T_DRONES))return "Research Remote construction.";
    if(!w->drones)return "Assign drones and choose a material.";
    if(g->s.p.wing_lot[i]<0)return "Free pack space for returning drones.";
    switch(s){
    case W_PORT:return "Enable a depot in range of this pin.";
    case W_POWER:return "Restore power to the depot.";
    case W_GRID:return "More grid power speeds up this route.";
    case W_FULL:return w->cargo?"Clear space at the depot.":"Make room for the next delivery.";
    case W_FUEL:return (g->s.p.refinery_guard&(1<<i))?
        "Two spare packs held for the refinery.":"Make packs or lower the reserve.";
    case W_EMPTY:return "Choose a new target or rescan.";
    case W_RANGE:return "Extend depot coverage along this route.";
    case W_STOCK:return "Waiting for stock to fall.";
    case W_PAUSED:return "Resume to start cutting again.";
    default:return w->hold?"Pausing after this delivery.":w->cargo?"Returning cargo to the depot.":"Looking for the next load.";
    }
}
static bool route_controls(App *a,Rect r,const Routes *m){
    Canvas *c=&a->screen;Game *g=a->g;
    int x=r.x,y=r.y,right=r.x+r.w;
    if(button(a,(Rect){x,y,98,36},"<  Drones",BLUE,false)){
        choose_wing(a,a->detail,0);return true;
    }
    text(c,x+116,y+2,BOLD,25,WHITE,"Mining routes");
    char s[144];
    if(!m->crews)snprintf(s,sizeof s,"%d mining region%s    /    No assigned crews",m->n,m->n==1?"":"s");
    else snprintf(s,sizeof s,"%d drones   /   %d inbound   /   %d/%d depots online",
        m->drones,m->cargo,m->powered,m->depots);
    fit(c,x+291,y+9,r.w-609,BOLD,17,CYAN,s);
    if(over(a,(Rect){x+291,y,r.w-609,36}))
        tip(a,"Active assignments","%d crews, %d paused. Online counts each powered destination once. Inbound counts units still on drones.",m->crews,m->paused);
    if(button(a,(Rect){right-300,y,86,36},"Survey",BLUE,false)){
        open_panel(a,SURVEY);return true;
    }
    for(int j=0;j<2;j++){
        Rect b={right-208+j*101,y,j?107:95,36};
        int n=j?m->paused:m->crews-m->paused;
        const char *name=j?"Resume all":"Pause all";
        if(n?button(a,b,name,j?GREEN:GOLD,false):action(a,b,name,DIM,false)){
            for(int row=0;row<m->n;row++){
                Wing *w=&g->s.p.wings[m->ids[row]];
                if(w->drones)w->hold=!j;
            }
        }
        if(over(a,b)){
            if(j)tip(a,"Resume all paused crews","Resume %d crews. Crews spend spare packs automatically for cuts and moves.",n);
            else tip(a,"Pause current crews","Stop new cuts and moves for %d crews. Loaded drones finish their deliveries. New orders can still deploy crews.",n);
        }
    }
    return false;
}

static void flight(App *a,int x,int y,int end,int i,int status){
    Color co=route_color(status);
    Canvas *c=&a->screen;Progress *p=&a->g->s.p;Wing *w=&p->wings[i];
    // Work accrues only on ticks paid by the grid. Credit at most the
    // current leg until the next service turn actually processes it.
    double paid=clamp(p->wing_power[i]/(100.*MAX_MARKS),0,1);
    int turn=(p->elapsed+MAX_MARKS-i)%MAX_MARKS;
    if(status==W_FLY)paid=fmin(paid,turn/(double)MAX_MARKS);
    double f=w->flight?clamp(1.-(w->travel-paid)/w->flight,0,1):0;
    int u=x+13+(int)((end-x-27)*f);
    Color tint=mix(co,tint_of(w->raw),135);
    box(c,x,y,end-x+1,1,0x39546b);
    for(int t=x+8;t<end-6;t+=9)box(c,t,y-1,2,3,0x44617a);
    if(w->cargo){
        if(a->prefs.reduced)u=(x+end)/2;
        else{
            box(c,x,y-1,u-x,3,mix(UI_DARK,tint,115));
            box(c,x,y,u-x,1,tint);
        }
        glow(c,u,y,17,tint,110);
        icon(c,P_DRONE,u-13,y-14,26);
        box(c,u-4,y+3,8,6,UI_DARK);
        box(c,u-3,y+4,6,4,tint_of(w->raw));
    }
    disk(c,x,y,4,UI_DARK);ring(c,x,y,4,co);disk(c,x,y,1,co);
    box(c,end-2,y-2,5,5,co);
}

static void depot(App *a,const Routes *m,int row,int count,int x,int y,int step){
    Game *g=a->g;Canvas *c=&a->screen;int k=m->dock[m->ids[row]];
    Building *b=&g->s.buildings[k];
    bool on=depot_powered(g,b);
    int span=step*count,cy=y+span/2,rail=x-11;
    Color co=on?b->fraction==100?GREEN:GOLD:RED;
    box(c,rail-1,y+step/2,3,span-step,mix(UI_EDGE,co,132));
    box(c,rail,cy-1,12,3,co);
    bool large=span>=74;
    int h=large?min_i(span-6,100):min_i(span-3,46);
    Rect r={x,cy-h/2,122,h};
    panel_box(c,r,over(a,r)?UI_HOVER:0x172b3a,mix(UI_EDGE,co,80));
    char s[80];int size=large?38:min_i(29,h-2);
    int mid=large?cy-10:cy;
    machine_art(c,B_DEPOT,x+3,mid-size/2,size,0,0,0,on,0);
    snprintf(s,sizeof s,"#%d",k+1);
    fit(c,x+size+6,mid-(large?18:9),large?70:78-size,BOLD,large?17:16,WHITE,s);
    snprintf(s,sizeof s,"%d%%",on?b->fraction:0);
    right_text(c,x+116,mid+(large?2:-8),BOLD,large?16:15,co,s);
    if(large){
        bar(c,(Rect){x+46,mid+11,29,4},on?b->fraction/100.f:0,co);
        int total=0;
        for(int j=row;j<row+count;j++)total+=g->s.p.wings[m->ids[j]].cargo;
        snprintf(s,sizeof s,"%d inbound",total);
        center(c,(Rect){x,cy+10,122,21},BOLD,15,MUTED,s);
    }
    if(over(a,r)){
        snprintf(s,sizeof s,"Depot %d   /   %d crew%s",k+1,count,count==1?"":"s");
        tip(a,s,"X %" PRId64 "   Y %" PRId64 "   /   Grid %d. Select to inspect depot storage.",b->x,b->y,b->network);
    }
    if(click(a,r)){open_panel(a,STATION);a->selected=k;}
}

// When there are few routes, use the remaining chart space for shortcuts
// to the parts needed for another deployment.
static void stores(App *a,Rect r){
    Game *g=a->g;Canvas *c=&a->screen;
    bool vertical=r.w<400;
    int gap=10;
    if(vertical)text(c,r.x+1,r.y+7,BOLD,21,WHITE,"Equipment");
    if(!vertical&&r.h>=146){
        text(c,r.x+2,r.y+11,BOLD,19,WHITE,"Add a route");
        text(c,r.x+2,r.y+41,REG,17,MUTED,"Save a Survey pin, set a width and select the new region to assign a crew.");
        r.y+=70;r.h-=70;
    }
    int w=vertical?r.w:(r.w-2*gap)/3,h=vertical?(r.h-53-2*gap)/3:min_i(94,r.h);
    for(int j=0;j<3;j++){
        Rect b={r.x+(vertical?0:j*(w+gap)),r.y+(vertical?53+j*(h+gap):0),w,h};
        Id id=j==1?P_DRONE:P_BATTERY;
        int n=j?inventory(g,id):g->placed[B_DEPOT];
        int size=min_i(h-14,50),cy=b.y+h/2;
        panel_box(c,b,over(a,b)?UI_HOVER:UI_SHEET,UI_EDGE);
        if(j)icon(c,id,b.x+10,cy-size/2,size);
        else machine_art(c,B_DEPOT,b.x+10,cy-size/2,size,0,0,0,false,0);
        int tx=b.x+size+21;
        text(c,tx,cy-22,BOLD,15,MUTED,j==1?"IDLE DRONES":j?"CELL PACKS":"DEPOTS");
        char s[48];snprintf(s,sizeof s,"%d %s",n,j?"in pack":"built");
        fit(c,tx,cy-2,b.x+w-tx-24,BOLD,19,n?WHITE:GOLD,s);
        right_text(c,b.x+b.w-12,cy-10,BOLD,18,BLUE,">");
        if(click(a,b)){
            if(j)pick_item(a,id);
            else pick_building(a,B_DEPOT);
            return;
        }
    }
}

static void start_routes(App *a,Rect r){
    Game *g=a->g;Canvas *c=&a->screen;
    int x=r.x+29,y=r.y+26,step=(r.h-136)/3;
    panel_box(c,r,UI_DARK,UI_EDGE);
    text(c,x,y,BOLD,27,WHITE,"Set up your first mining route");
    char power[112];
    snprintf(power,sizeof power,"Build and power a construction depot within %d cells of the pin.",wing_reach(g));
    const char *titles[]={"Mark a region","Connect a depot","Assign drones"};
    const char *notes[]={"In Survey, save a waypoint. Press + beside Point to give it a width.",power,
        "Select a region here. Choose the material and crew size. Each drone carries one unit per trip."};
    for(int j=0;j<3;j++){
        int ty=y+54+j*step;
        if(j<2)box(c,x+15,ty+14,2,step,UI_EDGE);
        disk(c,x+16,ty+14,15,UI_SHEET);ring(c,x+16,ty+14,15,CYAN);
        textf(c,x+11,ty+4,BOLD,18,CYAN,"%d",j+1);
        text(c,x+47,ty+1,BOLD,20,WHITE,titles[j]);
        wrap(c,x+47,ty+32,r.w-106,REG,18,MUTED,notes[j]);
    }
    bool tech=unlocked(g,T_DRONES);
    if(action(a,(Rect){x,r.y+r.h-65,r.w-58,40},tech?"Open Survey":"Research Remote construction",CYAN,true)){
        if(tech)open_panel(a,SURVEY);
        else pick_tech(a,T_DRONES);
    }
}

static void board(App *a,Rect r,const Routes *m){
    Canvas *c=&a->screen;Game *g=a->g;Progress *p=&g->s.p;
    int x=r.x,y=r.y,dx=r.x+r.w-130,n=m->n;
    int crew=x+153+(r.w-640)/4,cuts=crew+57,load=cuts+46,status=load+53,track=status+105;
    int step=min_i(110,(r.h-34)/n);
    int spare=r.h-34-n*step;
    if(spare>=88){
        stores(a,(Rect){r.x,y+34+n*step+12,r.w,spare-12});
        if(a->panel!=DISPATCHER)return;
    }
    panel_box(c,(Rect){x,y,r.w,34+n*step},UI_DARK,UI_EDGE);
    text(c,x+11,y+8,BOLD,14,MUTED,"REGION");
    center(c,(Rect){crew,y,57,32},BOLD,14,MUTED,"DRONES");
    center(c,(Rect){cuts,y,46,32},BOLD,14,MUTED,"CUTS");
    center(c,(Rect){load,y,46,32},BOLD,14,MUTED,"LOAD");
    text(c,status,y+8,BOLD,14,MUTED,"STATUS");
    center(c,(Rect){track,y,dx-track-11,32},BOLD,14,MUTED,"RETURN  >");
    center(c,(Rect){dx,y,122,32},BOLD,14,MUTED,"DEPOT   /   POWER");
    if(over(a,(Rect){cuts,y,46,32}))tip(a,"Paid cuts left","Each region keeps its unused charge even after recall.");
    if(over(a,(Rect){track,y,dx-track-11,32}))tip(a,"Return progress",
        a->prefs.reduced?"Each symbol represents one loaded crew. Movement is off.":"Each symbol represents one loaded crew. Flight lengths are scaled to fit.");
    y+=32;
    int current=0;
    for(int j=0;j<n;j++){
        Rect hit={x+2,y+j*step,dx-x-18,step};
        if(click(a,hit))a->detail=m->ids[j];
        if(m->ids[j]==a->detail)current=j;
    }
    int move=key(a,SDL_SCANCODE_DOWN)-key(a,SDL_SCANCODE_UP);
    a->detail=m->ids[(current+move+n)%n];
    for(int j=0;j<n;j++){
        int i=m->ids[j],k=m->dock[i],s=state(g,i,k);
        Wing *w=&p->wings[i];
        Rect hit={x+2,y+j*step,dx-x-18,step};
        bool selected=i==a->detail,wide=step>=49;
        int cy=hit.y+step/2,size=min_i(step-4,wide?36:28);
        Color co=route_color(s);
        Color fill=selected?0x19394a:over(a,hit)?UI_HOVER:j%2?0x102032:UI_DARK;
        box(c,hit.x,hit.y,hit.w,step-1,fill);
        if(selected)box(c,hit.x,hit.y,3,step-1,CYAN);
        textf(c,x+9,cy-9,MONO,16,selected?CYAN:MUTED,"%02d",i+1);
        const char *pin=p->mark_name[i][0]?p->mark_name[i]:"Unnamed";
        icon(c,w->raw?w->raw:P_DRONE,x+31,cy-size/2,size);
        int label=x+36+size;
        fit(c,label,cy-(wide?19:9),crew-label,BOLD,wide?18:16,WHITE,w->raw?name_of(w->raw):pin);
        if(wide)fit(c,label,cy+2,crew-label,REG,15,MUTED,w->raw?pin:"Open region");
        char buf[64];
        int values[]={w->drones,w->charge,w->cargo};
        int col[]={crew,cuts,load,status-7};
        for(int h=0;h<3;h++){
            snprintf(buf,sizeof buf,"%d",values[h]);
            center(c,(Rect){col[h],hit.y,col[h+1]-col[h],step},MONO,17,
                h==2&&values[h]?CYAN:h==1&&!values[h]&&w->drones&&!automation_stock(g,P_BATTERY)?GOLD:h==1?MUTED:WHITE,
                values[h]||h==1?buf:"-");
        }
        const char *name=!w->drones?"Unassigned":w->hold&&s==W_FLY?"Returning":wing_states[s];
        fit(c,status,cy-9,track-status-12,BOLD,16,co,name);
        if(k>=0){
            flight(a,track,cy,dx-11,i,s);
            if(step>=75){
                Building *b=&g->s.buildings[k];Mark pin=g->s.marks[i];
                snprintf(buf,sizeof buf,"%.0f cells",hypot(b->x+8-pin.x,b->y+8-pin.y));
                center(c,(Rect){track,cy+14,dx-track-11,22},REG,15,MUTED,buf);
            }
        }
    }
    for(int j=0;j<n;){
        int end=j+1,k=m->dock[m->ids[j]];
        while(end<n&&m->dock[m->ids[end]]==k)end++;
        if(k>=0)depot(a,m,j,end-j,dx,y+j*step,step);
        j=end;
    }
}

static void supplies(App *a,Rect r){
    Game *g=a->g;Canvas *c=&a->screen;
    int x=r.x+13,y=r.y+10,w=r.w-26;
    panel_box(c,r,UI_SHEET,UI_EDGE);
    int *reserve=&g->s.p.reserve_packs;
    int step=a->in.ctrl?100:a->in.shift?10:1;
    if(button(a,(Rect){x,y,34,31},"-",BLUE,false))*reserve=max_i(0,*reserve-step);
    if(button(a,(Rect){x+w-34,y,34,31},"+",BLUE,false)){
        int limit=storage_capacity(g,P_BATTERY);
        if(*reserve<limit)*reserve=min_i(limit,*reserve+step);
    }
    char s[80];
    snprintf(s,sizeof s,"Reserve   %d",*reserve);
    center(c,(Rect){x+39,y,w-78,31},BOLD,18,*reserve?GOLD:WHITE,s);
    if(over(a,r))tip(a,"Cell pack reserve","Keep packs for personal use. All automation shares the rest. Shift changes 10. Ctrl changes 100. Lowering the reserve can restart mining.");
    icon(c,P_BATTERY,x,y+37,25);
    int spare=automation_stock(g,P_BATTERY);
    snprintf(s,sizeof s,"%d spare   /   %d packs in stock",spare,inventory(g,P_BATTERY));
    fit(c,x+32,y+40,w-32,BOLD,17,spare?CYAN:GOLD,s);
    snprintf(s,sizeof s,"1 pack per %d cuts or per move",wing_pack(g));
    fit(c,x+1,y+68,w-2,REG,16,MUTED,s);
}

static bool look(App *a,Rect r,const char *name,Pos x,Pos y,bool enabled){
    if(!enabled)return action(a,r,name,BLUE,false);
    if(over(a,r))tip(a,"Move camera","X %" PRId64 "   Y %" PRId64 "   /   Your robot stays put.",x,y);
    if(!button(a,r,name,BLUE,false))return false;
    open_panel(a,CLOSED);focus_camera(a,x,y);return true;
}

static void inspect(App *a,Rect r,int k){
    Game *g=a->g;Canvas *c=&a->screen;Progress *p=&g->s.p;
    int i=a->detail,x=r.x+14,y=r.y+12,w=r.w-28,end=r.y+r.h-13;
    int s=state(g,i,k),gap=(r.h-336)/8;
    Wing *wing=&p->wings[i];Mark m=g->s.marks[i];
    Building *b=k<0?NULL:&g->s.buildings[k];
    panel_box(c,r,UI_DARK,UI_EDGE);
    char buf[128];
    int size=42+min_i(13,gap);
    glow(c,x+size/2,y+size/2,size*2/3,wing->raw?tint_of(wing->raw):BLUE,62);
    icon(c,wing->raw?wing->raw:P_DRONE,x,y,size);
    snprintf(buf,sizeof buf,"REGION %02d    /    %s",i+1,wing->raw?name_of(wing->raw):"Unassigned");
    fit(c,x+size+8,y+gap/4,w-size-8,BOLD,16,CYAN,buf);
    fit(c,x+size+8,y+19+gap/3,w-size-8,BOLD,21,WHITE,*p->mark_name[i]?p->mark_name[i]:"Unnamed");
    y+=51+gap;
    snprintf(buf,sizeof buf,"X %" PRId64 "     Y %" PRId64,m.x,m.y);
    fit(c,x,y,w,REG,16,MUTED,buf);
    y+=28+gap;
    box(c,x,y,w,1,UI_EDGE);
    y+=10+gap;
    if(wing->drones){
        int lot=p->wing_lot[i],stock=inventory(g,mined(wing->raw));
        int goal=wing->goal?wing->goal:storage_capacity(g,mined(wing->raw));
        int have=lot?goal-max_i(lot,0):stock;
        snprintf(buf,sizeof buf,"%s     %d / %d",lot?"Delivered":"In stock",have,goal);
        fit(c,x,y,w,BOLD,17,WHITE,buf);
        bar(c,(Rect){x,y+24,w,5},(float)have/goal,CYAN);
        y+=39+gap;
        int side=2*wing_radius(g,i);
        snprintf(buf,sizeof buf,"Scan   %.1f%%     /     %d paid cuts left",100.*wing->scanned/(side*side),wing->charge);
        fit(c,x,y,w,REG,16,MUTED,buf);
        y+=22+gap;
        int moves=p->ground_moves[i],dir=moves?moves:p->wing_step[i];
        if(moves)snprintf(buf,sizeof buf,"%d moves left   /   %s",abs(moves),dir>0?"East":"West");
        else if(dir)snprintf(buf,sizeof buf,"Next sector   /   %s",dir>0?"East":"West");
        else snprintf(buf,sizeof buf,"Fixed region   /   %d x %d",side,side);
        fit(c,x,y,w,REG,16,MUTED,buf);
        y+=22+gap;
        if(b){
            snprintf(buf,sizeof buf,"Depot #%d    /    %.0f cells    /    %d W",k+1,hypot(b->x+8-m.x,b->y+8-m.y),
                wing_watts(max_i(wing->drones,wing->cargo)));
            fit(c,x,y,w,REG,16,MUTED,buf);
            if(over(a,(Rect){x,y,w,22}))tip(a,"Depot distance and crew load","Distance from the pin. Watts show extra demand while the crew works. Select the depot on the chart to inspect storage.");
        }
    }else{
        snprintf(buf,sizeof buf,"%d available drones   /   %d paid cuts left",inventory(g,P_DRONE),wing->charge);
        fit(c,x,y,w,BOLD,17,WHITE,buf);
        snprintf(buf,sizeof buf,"Power a depot within %d cells of the pin. One drone carries one unit per flight.",wing_reach(g));
        wrap(c,x,y+29+gap,w,REG,17,MUTED,buf);
    }
    fit(c,x,end-106-gap,w,BOLD,16,route_color(s),instruction(g,i,s));
    int half=(w-6)/2;
    bool view=!p->sandbox&&(unlocked(g,T_SONAR)||unlocked(g,T_DRONES)||check_range(a,m.x,m.y));
    if(look(a,(Rect){x,end-76,half,34},"View mine",m.x,m.y,view))return;
    if(look(a,(Rect){x+half+6,end-76,half,34},"View depot",b?b->x+8:0,b?b->y+8:0,view&&b))return;
    Rect pause={x,end-36,half,36},edit={x+half+6,end-36,half,36};
    if(wing->drones){
        if(button(a,pause,wing->hold?"Resume":"Pause",BLUE,wing->hold))wing->hold=!wing->hold;
        if(over(a,pause))tip(a,"Pause or resume this crew","Pause stops cutting and moves. Cargo still returns. Resume allows automatic pack use.");
    }else edit=(Rect){x,end-36,w,36};
    if(action(a,edit,wing->drones?"Edit crew":unlocked(g,T_DRONES)?"Assign crew":"Research drones",CYAN,true)){
        if(unlocked(g,T_DRONES))choose_wing(a,i,0);
        else pick_tech(a,T_DRONES);
    }
}

void routes_panel(App *a,Rect r){
    Routes m=manifest(a->g);
    if(route_controls(a,r,&m))return;
    int side=r.w*31/100;
    Rect map={r.x,r.y+48,r.w-side-14,r.h-48};
    Rect right={r.x+r.w-side,map.y,side,map.h-116};
    supplies(a,(Rect){right.x,right.y+right.h+12,side,104});
    if(!m.n){
        start_routes(a,map);
        stores(a,right);
    }else{
        board(a,map,&m);
        if(a->panel==DISPATCHER)inspect(a,right,m.dock[a->detail]);
    }
}
