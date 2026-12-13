#include "app.h"
#include "service.h"
#include "crown.h"
#include <inttypes.h>

void service_view(App *a,int mark){
    open_panel(a,DISPATCHER);
    a->tab=8;
    a->detail=mark;
    a->sub=0;
    a->selected=-1;
    a->scroll=-1;
    Game *g=a->g;
    if(mark>=0&&mark<MAX_MARKS)a->selected=wing_depot(g,mark);
    if(g->stranded)a->selected=-1;
}

// The drone follows the paid service clock. Keep the diagnostic view local
// to the panel. Looking at a distant depot must not wake the terrain there.
static void flight_deck(App *a,Rect r,FuelSite *q){
    Game *g=a->g;
    Building *b=&g->s.buildings[q->depot],*gen=&g->s.buildings[q->generator];
    Canvas *c=&a->screen;
    double t=a->prefs.reduced?0:a->time;
    panel_box(c,r,0x0b192d,UI_EDGE);
    int end=r.x+r.w,y=r.y+r.h-34,h=min_i(92,r.h-54),x=end-2*h-21;
    for(int j=0;j<r.h-3;j+=3){
        int i=r.y+j+1;
        Color ink=mix(0x112946,0x291b3a,200*j/r.h);
        box(c,r.x+1,i,r.w-2,min_i(3,r.y+r.h-i-1),ink);
    }
    for(int i=r.x+2;i<end-4;i+=4){
        unsigned n=hash2(i/4,31,g->w.seed);
        int u=(int)(sin(i*.044)*9+sin(i*.13)*5);
        int floor=y+u+n%9;
        box(c,i,floor,4,r.y+r.h-floor-2,0x142031);
        box(c,i,floor,4,3,0x35425a);
        if((n&7)==0)box(c,i,floor+3,2,n%13+2,0x6dd3ce);
        if((n&3)==0)box(c,i,r.y+4+n%(r.h-26),2,2,0x476085);
    }
    int sx=r.x+65,sy=r.y+r.h/2,tx=x+h,ty=y-h/2;
    double f=0;
    if(b->service_time){
        double phase=a->prefs.reduced?0:(g->s.p.elapsed%30)/30.;
        f=clamp((b->service_time-1+phase)/TENDER_SECONDS,0,1);
    }
    for(int j=0;j<=80;j++){
        double p=j/80.;
        int u=sx+(tx-sx)*p,v=sy+(ty-sy)*p-18*sin(p*M_PI);
        if(j%3==0)box(c,u,v,4,2,p<=f?CYAN:0x546883);
    }
    glow(c,sx-22,sy,39,GOLD,76);
    icon(c,M_OIL,sx-48,sy-23,48);
    box(c,x-10,y,2*h+16,8,0x536278);
    box(c,x-10,y,2*h+16,2,b->fraction?CYAN:GOLD);
    machine_art(c,B_DEPOT,x,y-h,h,0,b->level,t,b->fraction>0,0);
    machine_art(c,B_GENERATOR,x+h,y-h,h,0,gen->level,t,gen->status==WORKING,0);
    if(b->tender){
        double p=b->service_time?f:.12;
        int u=sx+(tx-sx)*p,v=sy+(ty-sy)*p-18*sin(p*M_PI);
        glow(c,u,v,21,CYAN,b->tender==TENDER_ON?115:28);
        icon(c,P_DRONE,u-20,v-20,40);
        if(b->service_time)icon(c,M_OIL,u-9,v+7,18);
    }
    char s[110];
    snprintf(s,sizeof s,"DEPOT %02d     X %" PRId64 "    Y %" PRId64,q->depot+1,b->x,b->y);
    fit(c,r.x+13,r.y+10,r.w-2*h-64,MONO,16,MUTED,s);
    snprintf(s,sizeof s,"%d%% power    /    %d cargo    /    %d crews",b->fraction,q->cargo,q->crews);
    fit(c,r.x+13,r.y+r.h-26,r.w-2*h-40,BOLD,16,b->fraction?WHITE:GOLD,s);
}

static int rows(App *a,Rect r){
    Game *g=a->g;Canvas *c=&a->screen;
    int first=-1,urgent=-1,n=0,chosen=-1,selected_row=0,urgent_row=0;
    FuelSite q;
    for(int i=0;i<g->s.used;i++)if(g->s.buildings[i].kind==B_DEPOT&&fuel_site(g,i,&q)){
        if(first<0)first=i;
        if(urgent<0&&q.demand&&q.low){urgent=i;urgent_row=n;}
        if(a->selected==i){chosen=i;selected_row=n;}
        n++;
    }
    if(chosen<0){chosen=urgent>=0?urgent:first;selected_row=urgent_row;}
    a->selected=chosen;
    int h=70,visible=r.h/h;
    if(a->scroll<0)a->scroll=max_i(0,selected_row-visible/2);
    scroll_bar(a,r,n,visible,&a->scroll);
    for(int i=0,k=0;i<g->s.used&&k<a->scroll+visible;i++){
        Building *b=&g->s.buildings[i];
        if(b->kind!=B_DEPOT||!fuel_site(g,i,&q)||k++<a->scroll)continue;
        Rect row={r.x,r.y+(k-1-a->scroll)*h,r.w-12,h-5};
        bool selected=i==a->selected;
        Color tint=q.low&&q.demand?GOLD:CYAN;
        panel_box(c,row,selected?mix(UI_DARK,tint,33):over(a,row)?UI_HOVER:UI_SHEET,selected?tint:UI_EDGE);
        machine_art(c,B_DEPOT,row.x+7,row.y+10,43,0,b->level,a->prefs.reduced?0:a->time,b->fraction>0,0);
        char s[82];
        snprintf(s,sizeof s,"%s  %02d",fuel_group(b)==FUEL_BELT?"Belt":fuel_group(b)==FUEL_COLONIES?"Colony":"Nacre",i+1);
        fit(c,row.x+58,row.y+9,row.w-134,BOLD,18,WHITE,s);
        right_text(c,row.x+row.w-11,row.y+10,BOLD,15,b->tender==TENDER_ON?CYAN:MUTED,
                   b->tender==TENDER_ON?"Auto":b->tender?"Off":"Manual");
        snprintf(s,sizeof s,"%d oil    /    %d cargo    /    %d%%",q.oil,q.cargo,b->fraction);
        fit(c,row.x+58,row.y+36,row.w-65,REG,16,q.low&&q.demand?GOLD:MUTED,s);
        if(click(a,row))a->selected=i;
    }
    if(visible-n>=3&&a->selected>=0){
        Building *b=&g->s.buildings[a->selected];
        int x=r.x,y=r.y+n*h+14,end=x+r.w-15;
        char s[96];
        snprintf(s,sizeof s,"Depot %02d    /    Cargo",a->selected+1);
        fit(c,x,y,r.w-18,BOLD,18,WHITE,s);
        y+=31;
        int stacks=0;
        for(int i=0;i<STOCK;i++)if(b->slots[i].n){
            if(y+77>r.y+r.h){text(c,x,y,REG,16,MUTED,"Inspect depot to see all stacks");break;}
            Stack cargo=b->slots[i];
            Rect item={x,y,end-x,38};
            panel_box(c,item,over(a,item)?UI_HOVER:UI_SHEET,UI_EDGE);
            icon(c,cargo.id,x+4,y+3,32);
            fit(c,x+44,y+9,item.w-120,REG,17,WHITE,name_of(cargo.id));
            count_text(s,sizeof s,cargo.n);
            right_text(c,end-10,y+9,BOLD,17,free_space(g,cargo.id)?CYAN:GOLD,s);
            if(over(a,item))tip(a,name_of(cargo.id),"Open Pack. You have room for %d more.",free_space(g,cargo.id));
            if(click(a,item)){pick_item(a,cargo.id);return n;}
            y+=42;stacks++;
        }
        if(!stacks){text(c,x,y,REG,17,MUTED,"Nothing waiting to unload.");y+=33;}
        snprintf(s,sizeof s,"%" PRIu64 " items unloaded",b->made);
        fit(c,x,y+6,end-x,REG,16,MUTED,s);
    }
    return n;
}

static void details(App *a,Rect r,FuelSite *q){
    Game *g=a->g;Canvas *c=&a->screen;
    Building *b=&g->s.buildings[q->depot];
    int x=r.x,w=r.w,bottom=r.y+r.h,end=x+w;
    int y=bottom-263;
    flight_deck(a,(Rect){x,r.y,w,y-r.y-14},q);
    char s[140];
    snprintf(s,sizeof s,"Gas generator    /    %d oil in tank",q->oil);
    fit(c,x,y,w-160,BOLD,19,WHITE,s);
    int64_t demand=0;
    if(b->network>0&&b->network<=g->network_count)demand=g->networks[b->network].demand;
    if(demand){
        int64_t seconds=q->energy/(30*demand);
        snprintf(s,sizeof s,"%" PRId64 "m %02" PRId64 "s at load",seconds/60,seconds%60);
    }else snprintf(s,sizeof s,"No grid load");
    right_text(c,end,y+2,MONO,16,q->low?GOLD:CYAN,s);
    int unit=burn_time(B_GENERATOR,M_OIL)*machines[B_GENERATOR].watts*(1+installed(g,C_HEAT));
    float scale=(float)q->energy/(TENDER_OIL*unit);
    bar(c,(Rect){x,y+31,w,7},scale,q->low?GOLD:CYAN);
    box(c,x+w*TENDER_LOW/TENDER_OIL,y+28,2,13,WHITE);
    if(over(a,(Rect){x,y,w,45}))tip(a,"Remaining generator fuel","Time assumes this generator alone supplies the last measured grid demand. The white mark is four oil. Stored gas and fuel already burning count too.");
    Rect left={x,y+54,(w-16)/3,36},mid=left,right=left;
    mid.x+=left.w+8;right.x=mid.x+left.w+8;
    if(button(a,left,"Load generator",BLUE,false)){
        open_panel(a,STATION);a->selected=q->generator;return;
    }
    if(button(a,mid,"Inspect depot",BLUE,false)){
        open_panel(a,STATION);a->selected=q->depot;return;
    }
    if(button(a,right,"View site",CYAN,false)){
        select_tool(a,DRILL,0);focus_camera(a,(b->x+g->s.buildings[q->generator].x)/2+TILE/2,b->y+TILE/2);return;
    }
    y+=106;
    bool on=b->tender==TENDER_ON,fit_drone=b->tender!=NO_TENDER;
    panel_box(c,(Rect){x,y,w,bottom-y},UI_SHEET,UI_EDGE);
    icon(c,P_DRONE,x+12,y+8,38);
    fit(c,x+57,y+15,w-273,BOLD,19,WHITE,on?"Fuel service on":fit_drone?"Fuel service paused":"Automatic fuel service");
    Rect install={end-214,y+12,200,39};
    bool available=fit_drone||automation_stock(g,P_DRONE)>0;
    if(action(a,install,on?"Pause service":fit_drone?"Resume service":"Fit for 1 drone",on?GOLD:CYAN,available)){
        const char *e=set_tender(g,q->depot,!on);
        if(e)notice(g,GOLD,"%s",e);
        return;
    }
    if(over(a,install))tip(a,"Permanent upgrade","Install one survey drone. Pausing keeps the drone at this depot. Dismantling removes it.");
    fit(c,x+14,y+54,w-28,REG,17,WHITE,"At 4 oil or less, send 32 oil for 1 spare cell pack. Each trip takes 3 seconds.");
    fit(c,x+14,y+79,w-28,REG,17,MUTED,"Runs only for working crews or cargo. The depot can receive fuel without power.");
    box(c,x+14,y+107,w-28,1,UI_EDGE);
    if(!available)snprintf(s,sizeof s,"Need 1 spare survey drone.");
    else if(q->blocked)snprintf(s,sizeof s,"%s",q->blocked);
    else if(!on)snprintf(s,sizeof s,"Low fuel. Enable service or load the generator.");
    else snprintf(s,sizeof s,"Next load arrives in %d s",TENDER_SECONDS+1-b->service_time);
    fit(c,x+14,y+119,w-28,BOLD,17,q->low&&q->demand?GOLD:CYAN,s);
}

static const char *zones[FUEL_GROUPS]={"Nacre","Asteroid belt","Colonies"};

static void control_fleet(App *a,Rect r,FuelFleet q,int mode,const char *label,bool enabled){
    Game *g=a->g;
    if(action(a,r,label,mode==FLEET_PAUSE?GOLD:CYAN,enabled)){
        const char *why=order_fuel_fleet(g,&q,mode);
        if(why)notice(g,GOLD,"%s",why);
        else notice(g,CYAN,"%s    /    %s",zones[q.group],mode==FLEET_FIT?"Drones installed":mode==FLEET_PAUSE?"Service paused":"Service resumed");
    }
    if(over(a,r)){
        if(mode==FLEET_FIT)tip(a,"Permanent installation","One drone per manual site. New service starts immediately. Paused sites are left alone.");
        else if(mode==FLEET_PAUSE)tip(a,"Pause this region","Cancel oil flights in this region. No in-flight load has been charged. Installed drones stay.");
        else tip(a,"Resume paid service","Enable the installed drones in this region. Idle sites will wait for cargo or a crew.");
    }
}

static void fleet_view(App *a,Rect area){
    Game *g=a->g;Canvas *c=&a->screen;
    int x=area.x,y=area.y,w=area.w,bottom=y+area.h;
    int h=(area.h-137)/3;
    fit(c,x,y+51,w,REG,17,MUTED,"Each automatic delivery takes 3 s and spends 32 oil and 1 spare pack. Idle sites wait for a crew or cargo.");
    for(int k=0;k<FUEL_GROUPS;k++){
        FuelFleet q;fuel_fleet(g,k,&q);
        Rect row={x,y+83+h*k,w,h-9};
        Color color=k==FUEL_NACRE?GREEN:k==FUEL_BELT?GOLD:BLUE;
        panel_box(c,row,UI_SHEET,q.stopped?GOLD:UI_EDGE);
        int center=row.y+row.h/2,u=x+18,right=x+w-16;
        int controls=right-410;
        int radius=min_i(row.h-24,80);
        icon(c,k==FUEL_NACRE?M_LUMEN:k==FUEL_BELT?M_STARMETAL:P_SAIL,u,center-radius/2,radius);
        int left=u+radius+15,room=controls-left-10;
        char s[148];
        snprintf(s,sizeof s,"%s    /    %d paired depot%s",zones[k],q.sites,q.sites==1?"":"s");
        fit(c,left,center-41,room,BOLD,20,color,s);
        snprintf(s,sizeof s,"%d auto    /    %d paused    /    %d manual    /    %d active",q.running,q.paused,q.manual,q.active);
        fit(c,left,center-9,room,REG,17,WHITE,s);
        if(q.stopped)snprintf(s,sizeof s,"%" PRId64 " item%s waiting at %d unpowered site%s",q.waiting,q.waiting==1?"":"s",q.stopped,q.stopped==1?"":"s");
        else if(q.sites)snprintf(s,sizeof s,"%d active site%s low on fuel",q.low,q.low==1?"":"s");
        else snprintf(s,sizeof s,"No nearby gas generators");
        fit(c,left,center+17,room,REG,16,q.stopped?GOLD:MUTED,s);
        snprintf(s,sizeof s,"Install %d service drone%s",q.manual,q.manual==1?"":"s");
        if(!q.manual)snprintf(s,sizeof s,"%s",q.sites?"All depots equipped":"No sites");
        else if(q.manual>automation_stock(g,P_DRONE))
            snprintf(s,sizeof s,"Need %d more drones",q.manual-automation_stock(g,P_DRONE));
        control_fleet(a,(Rect){controls,center-37,410,34},q,FLEET_FIT,s,q.manual>0&&q.manual<=automation_stock(g,P_DRONE));
        snprintf(s,sizeof s,"Resume %d",q.paused);
        control_fleet(a,(Rect){controls,center+5,201,34},q,FLEET_RESUME,q.paused?s:"Resume",q.paused>0);
        snprintf(s,sizeof s,"Pause %d",q.running);
        control_fleet(a,(Rect){controls+209,center+5,201,34},q,FLEET_PAUSE,q.running?s:"Pause",q.running>0);
    }
    fit(c,x,bottom-42,w,BOLD,16,CYAN,"Pair a depot with a gas generator up to three tiles away on the same row. The closest one gets the fuel.");
}

void service_panel(App *a,Rect r){
    Game *g=a->g;Canvas *c=&a->screen;
    int x=r.x,y=r.y,w=r.w;
    if(button(a,(Rect){x,y,112,38},"<  Drones",CYAN,false)){choose_wing(a,a->detail,0);return;}
    text(c,x+130,y+3,BOLD,24,WHITE,"Depot fuel");
    if(button(a,(Rect){x+272,y,148,38},a->sub?"View depots":"Fleet service",CYAN,a->sub))a->sub=!a->sub;
    char s[128];
    snprintf(s,sizeof s,"%d oil    /    %d spare packs    /    %d reserved    /    %d spare drones",
        inventory(g,M_OIL),automation_stock(g,P_BATTERY),g->s.p.reserve_packs,inventory(g,P_DRONE));
    int tw=min_i(w-436,width(BOLD,17,s));
    fit(c,x+w-tw,y+9,tw,BOLD,17,CYAN,s);
    if(a->sub){fleet_view(a,r);return;}
    Rect list={x,y+55,w*34/100,r.h-55},rgt={x+list.w+13,y+55,w-list.w-13,r.h-55};
    FuelSite q;
    int total=rows(a,list);
    if(a->panel!=DISPATCHER)return;
    if(!total||!fuel_site(g,a->selected,&q)){
        panel_box(c,list,UI_SHEET,UI_EDGE);
        machine_art(c,B_DEPOT,x+list.w/2-98,y+list.h/2,96,0,0,0,true,0);
        machine_art(c,B_GENERATOR,x+list.w/2,y+list.h/2,96,0,0,0,true,0);
        text(c,rgt.x,rgt.y+18,BOLD,23,WHITE,"No paired depots yet");
        wrap(c,rgt.x,rgt.y+61,rgt.w-30,REG,19,MUTED,
          "Place a gas generator on the same row, within three tiles of a depot. You can also pick a mining region and send a Deep station with both machines and 32 oil.");
        if(button(a,(Rect){rgt.x,rgt.y+176,207,40},"Deep station",CYAN,false))probe_view(a,a->detail,0);
        return;
    }
    details(a,rgt,&q);
}
