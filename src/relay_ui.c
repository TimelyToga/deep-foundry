#include "app.h"
#include "relay.h"

static void locator(Canvas *c,int x,int y,int r,double vx,double vy,Color co){
    ring(c,x,y,r,UI_EDGE);
    disk(c,x,y,2,co);
    double f=hypot(vx,vy);
    if(f<1){ring(c,x,y,r-4,co);return;}
    double u=vx/f,v=vy/f;
    int dx=(int)lround(u*r),dy=(int)lround(v*r);
    line(c,x,y,x+dx,y+dy,co);
    for(int i=0;i<=6;i++){
        int cx=x+dx-(int)lround(u*i),cy=y+dy-(int)lround(v*i);
        line(c,cx-(int)lround(v*i*.65),cy+(int)lround(u*i*.65),
               cx+(int)lround(v*i*.65),cy-(int)lround(u*i*.65),co);
    }
}
static void open_signal(App *a,int k){
    open_panel(a,DISPATCHER);
    a->tab=2;a->detail=k;
}
void relay_hud(App *a){
    Game *g=a->g;Progress *p=&g->s.p;Canvas *c=&a->screen;
    if(p->sandbox||g->w.terrain!=PLANET)return;
    int k=p->path_to?p->path_to-1:layer((Pos)g->s.bot.y);
    Point q=relay_target(g,k);
    bool near=at_relay(g,q),done=linked(g,k),ready=calibrated(g,k);
    if(!near&&!p->path_to)return;
    Color co=done?GREEN:ready?CYAN:GOLD;
    const Relay *r=&relays[k];
    if(fabs(a->cam.x-q.x)<c->w && fabs(a->cam.y-q.y)<c->h){
        int z=a->cam.zoom,u=sx(a,q.x),v=sy(a,q.y-38);
        int power=a->prefs.reduced?160:(int)(160+80*sin(4*a->time));
        glow(c,u,v,z*10,co,power);
        if(near&&!done){
            int xx=sx(a,q.x+PORT_X),yy=sy(a,q.y+PORT_Y);
            int w=PORT_W*z,h=PORT_H*z;
            for(int i=0;i<2;i++)for(int j=0;j<2;j++){
                int l=xx+i*(w-1),t=yy+j*(h-1),b=min_i(z*3,11);
                box(c,l-i*b-1,t-1,b+3,4,UI_DARK);
                box(c,l-1,t-j*b-1,4,b+3,UI_DARK);
                box(c,l-i*b,t,b+1,2,co);
                box(c,l,t-j*b,2,b+1,co);
            }
            if(k==2&&z>=3){
                line(c,xx,yy+7*z+z/2,xx+w-1,yy+7*z+z/2,0x614537);
                for(int i=1;i<w;i+=z*2)box(c,xx+i,yy+7*z+z/2,2,1,GOLD);
            }
        }
    }
    Rect panel={16,104,235,62};
    panel_box(c,panel,UI_BG,co);
    locator(c,panel.x+26,panel.y+31,15,q.x-g->s.bot.x,q.y-g->s.bot.y,co);
    fit(c,panel.x+54,panel.y+8,panel.w-80,BOLD,18,WHITE,r->name);
    right_text(c,panel.x+panel.w-11,panel.y+10,MONO,14,co,"J");
    char buf[120];
    if(done&&near)snprintf(buf,sizeof buf,"Online    /    Select route");
    else if(near&&ready)snprintf(buf,sizeof buf,"Ready to connect");
    else if(near)snprintf(buf,sizeof buf,"%s    %d / %d",name_of(r->sample),relay_sample(g,k),r->threshold);
    else snprintf(buf,sizeof buf,"%.0f m    /    %s",hypot(q.x-g->s.bot.x,q.y-g->s.bot.y),done?"Online":"Signal");
    fit(c,panel.x+54,panel.y+32,panel.w-62,REG,16,co,buf);
    if(over(a,panel))tip(a,"J    Signal stations","%s",done?"Start a trip from the Hub or a restored station.":r->task);
    if(click(a,panel))open_signal(a,k);
}

void relay_panel(App *a,Rect l,Rect r){
    Game *g=a->g;Progress *p=&g->s.p;Canvas *c=&a->screen;
    int k=bound(a->detail,0,TIERS-1),row=l.h/TIERS;
    for(int i=0;i<TIERS;i++){
        Rect b={l.x,l.y+i*row,l.w,row-5};
        bool done=linked(g,i),current=i<=rank_of(g);
        Point q=relay_target(g,i);
        Color co=done?GREEN:!current?DIM:calibrated(g,i)?CYAN:GOLD;
        int y=b.y+(b.h-39)/2;
        panel_box(c,b,i==k?mix(UI_SHEET,co,25):over(a,b)?UI_HOVER:UI_DARK,i==k?co:UI_EDGE);
        locator(c,b.x+26,b.y+b.h/2,14,q.x-g->s.bot.x,q.y-g->s.bot.y,co);
        fit(c,b.x+56,y,b.w-195,BOLD,19,current?WHITE:MUTED,relays[i].name);
        char s[104];
        snprintf(s,sizeof s,"%s    /    %.0f m",strata[i],hypot(q.x-g->s.bot.x,q.y-g->s.bot.y));
        fit(c,b.x+56,y+23,b.w-115,REG,14,MUTED,s);
        const char *status=done?"Online":!current?"Later":calibrated(g,i)?"Calibrated":at_relay(g,q)?"In range":
                         p->path_to==i+1?"Tracking":"Offline";
        right_text(c,b.x+b.w-13,y+2,BOLD,16,co,status);
        if(click(a,b)){a->detail=k=i;}
    }
    const Relay *e=&relays[k];Point q=relay_target(g,k);
    bool done=linked(g,k),ready=calibrated(g,k),near=at_relay(g,q),tracking=p->path_to==k+1;
    int x=r.x,y=r.y,w=r.w,bottom=y+r.h;
    Color co=done?GREEN:ready?CYAN:GOLD;
    char s[200];
    snprintf(s,sizeof s,"SIGNAL  %02d    /    %s",k+1,ages[k]);
    fit(c,x,y,w,BOLD,15,co,s);
    text(c,x,y+21,BOLD,29,WHITE,e->name);
    icon(c,e->sample,x+w-46,y+3,44);
    snprintf(s,sizeof s,"X  %lld     Y  %lld     /     %.0f m",(long long)q.x,(long long)q.y,hypot(q.x-g->s.bot.x,q.y-g->s.bot.y));
    fit(c,x,y+62,w,MONO,16,BLUE,s);
    if(done){
        text(c,x,y+104,BOLD,15,GREEN,"RECOVERED LOG");
        wrap(c,x,y+128,w,REG,19,WHITE,e->record);
        text(c,x,y+213,BOLD,15,GREEN,"RETURN ROUTE");
        wrap(c,x,y+237,w,REG,17,MUTED,"Depart from the Hub or another linked station. Keep the centre of the arrival pad clear.");
        text(c,x,bottom-140,BOLD,15,CYAN,"ONE-WAY FARE");
        stack_row(a,(Rect){x,bottom-117,w,34},e->fare,true);
        if(a->panel!=DISPATCHER)return;
        snprintf(s,sizeof s,"%llu trips    /    +%d bore reach across the fleet",(unsigned long long)p->rides,8*link_count(g));
        fit(c,x,bottom-78,w,BOLD,16,MUTED,s);
    }else{
        int n=ready?e->threshold:near?relay_sample(g,k):0;
        snprintf(s,sizeof s,"%s    /    %d of %d    /    %s",name_of(e->sample),n,e->threshold,ready?"Calibrated":near?"Sensor active":"Approach to test");
        fit(c,x,y+97,w,BOLD,17,co,s);
        bar(c,(Rect){x,y+124,w,5},(float)n/e->threshold,co);
        wrap(c,x,y+141,w,REG,18,WHITE,e->task);
        Rect tool={x,y+211,w,35};
        int stock=inventory(g,e->tool);
        snprintf(s,sizeof s,"%s %s    /    %d in stock",stock?"Equip":"Find",name_of(e->tool),stock);
        if(button(a,tool,s,CYAN,false)){
            if(stock){
                track_relay(g,k);select_tool(a,PAINT,e->tool);a->radius=k==2?0:2;
            }else pick_item(a,e->tool);
            return;
        }
        icon(c,e->tool,x+9,tool.y+5,24);
        Rect research={x,bottom-180,w,30};
        if(over(a,research))box(c,x,research.y,w,30,UI_HOVER);
        snprintf(s,sizeof s,"%s    /    %s   >",unlocked(g,e->tech)?"Research done":"Research",techs[e->tech].name);
        fit(c,x+4,research.y+4,w-8,BOLD,16,unlocked(g,e->tech)?BLUE:GOLD,s);
        if(click(a,research)){pick_tech(a,e->tech);return;}
        for(int j=0;j<2;j++){
            stack_row(a,(Rect){x,bottom-147+33*j,w,32},e->cost[j],true);
            if(a->panel!=DISPATCHER)return;
        }
        snprintf(s,sizeof s,"+8 bore reach    /    Return for %d %s",e->fare.n,name_of(e->fare.id));
        fit(c,x,bottom-75,w,BOLD,17,GREEN,s);
    }
    Rect watch={x,bottom-44,148,44},go={x+156,bottom-44,w-156,44};
    if(button(a,watch,tracking?"Stop tracking":"Track signal",BLUE,tracking)){
        track_relay(g,tracking?-1:k);
        if(!tracking)open_panel(a,CLOSED);
        return;
    }
    const char *reason=NULL;
    if(done){
        if(near)reason="Already here";
        else if(!at_terminal(g))reason="Go to a terminal";
        else if(p->transport_cooldown){
            snprintf(s,sizeof s,"Drive charging    %d s",(p->transport_cooldown+29)/30);
            reason=s;
        }else if(!afford(g,&e->fare,1,1))reason="Need fare";
        if(action(a,go,reason?reason:"Pay fare and travel",GOLD,!reason)&&ride(g,k)){
            a->cam.detached=false;a->cam.x=g->s.bot.x;a->cam.y=g->s.bot.y-14;
            open_panel(a,CLOSED);
        }
    }else{
        if(k>rank_of(g))reason="Reach this age";
        else if(!unlocked(g,e->tech))reason="Research required";
        else if(!near)reason="Visit the signal";
        else if(!ready)reason="Calibrate the tank";
        else if(!afford(g,e->cost,2,1))reason="Need parts";
        if(action(a,go,reason?reason:"Pay and connect",GOLD,!reason))link_relay(g,k);
    }
}
