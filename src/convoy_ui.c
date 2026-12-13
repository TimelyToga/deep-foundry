#include "app.h"
#include "convoy.h"
#include "drydock.h"

void convoy_view(App *a,int type){
    if(!port_open(a->g))return;
    open_panel(a,ORBIT);
    a->sub=5;
    a->tab=bound(type,0,SHIP_TYPES-1);
}

static bool edit_button(App *a,Rect r,const char *title,Color color,bool enabled){
    if(enabled&&!a->g->s.p.convoy.running)return button(a,r,title,color,false);
    if(over(a,r)&&a->g->s.p.convoy.running)tip(a,"Queue running","Pause to change launch counts.");
    return action(a,r,title,color,false);
}

static void presets(App *a,int right,int y){
    Game *g=a->g;
    Convoy *q=&g->s.p.convoy;
    bool room=false;
    for(int t=0;t<SHIP_TYPES;t++)room|=q->left[t]<convoy_limit(g,t);
    Rect add={right-174,y,89,36},clear={right-78,y,78,36};
    if(edit_button(a,add,"+1 each",CYAN,room)){
        for(int t=0;t<SHIP_TYPES;t++)
            if(q->left[t]<convoy_limit(g,t))convoy_set(g,t,q->left[t]+1);
    }
    if(edit_button(a,clear,"Clear",MUTED,convoy_total(g)>0))
        for(int t=0;t<SHIP_TYPES;t++)convoy_set(g,t,0);
    if(!q->running&&over(a,add))tip(a,"Add one launch per class","Skips classes at their limit. Each class can have up to %d launches waiting.",CONVOY_MAX);
    if(!q->running&&over(a,clear))tip(a,"Clear all orders","Each ship keeps its loaded cargo and assembly progress. Ships in flight finish their trips.");
}

static void ship_row(App *a,Rect r,int t){
    Game *g=a->g;Canvas *c=&a->screen;
    const Starport *p=&g->s.p.port;
    int n=g->s.p.convoy.left[t],limit=convoy_limit(g,t);
    int mid=r.y+r.h/2,right=r.x+r.w-12;
    Rect more={right-38,mid-24,38,36},less={right-122,mid-24,38,36};
    Color ink=ships[t].color;
    bool here=a->tab==t;
    panel_box(c,r,here?mix(UI_DARK,ink,31):over(a,r)?UI_HOVER:UI_SHEET,here?ink:UI_EDGE);
    bool next=edit_button(a,more,"+",ships[t].color,n<limit);
    bool prev=edit_button(a,less,"-",WHITE,n>0);
    if(next||prev){
        convoy_set(g,t,n+next-prev);
        n=g->s.p.convoy.left[t];
    }
    if(next||prev||click(a,(Rect){r.x,r.y,less.x-r.x,r.h}))a->tab=t;
    Rect image={r.x+4,r.y+4,r.w*31/100,r.h-8};
    bool flight=p->flight==t+1;
    double release=flight&&!a->prefs.reduced?1.-p->launch_left/(double)LAUNCH_TICKS:0;
    // The portraits share a cached sky. Offset their idle animations.
    draw_drydock(c,image,t,ship_rank(g,t),ship_serial(g),a->prefs.reduced?0:a->time+1.2*t,1,release);
    int x=image.x+image.w+12,w=less.x-x-8;
    fit(c,x,mid-26,w,BOLD,21,ink,ships[t].name);
    char buf[100],state[50];
    if(flight)snprintf(state,sizeof state,"In flight");
    else if(!limit)snprintf(state,sizeof state,"At limit");
    else if(p->work[t]==ship_energy(g,t))snprintf(state,sizeof state,"Ready");
    else if(ship_loaded(g,t))snprintf(state,sizeof state,"Build %d%%",(int)(100*p->work[t]/ship_energy(g,t)));
    else{
        Stack bill[4];ship_bill(g,t,bill);
        int loaded=0,total=0;
        for(int j=0;j<4;j++){loaded+=p->cargo[t][j];total+=bill[j].n;}
        snprintf(state,sizeof state,"%s %d%%",p->active==t+1?"Loading":"Cargo",loaded*100/total);
    }
    snprintf(buf,sizeof buf,"Rank %d   /   %s",ship_rank(g,t),state);
    fit(c,x,mid+3,w,REG,16,p->active==t+1||flight?GREEN:MUTED,buf);
    if(over(a,image))tip(a,ships[t].name,"%s",ships[t].service);
    snprintf(buf,sizeof buf,"%d",n);
    center(c,(Rect){less.x+38,less.y,46,36},BOLD,25,n?WHITE:DIM,buf);
    for(int i=0;i<CONVOY_MAX;i++)
        box(c,less.x+16*i,mid+20,10,4,i<n?ink:i<limit?UI_EDGE:UI_DARK);
}

static void cargo_row(App *a,Rect r,Stack cost,int site,int cuts,Color ink){
    Canvas *c=&a->screen;
    int stock=inventory(a->g,cost.id),shortage=max_i(0,cost.n-stock);
    int x=r.x,y=r.y+r.h/2,right=x+r.w;
    if(over(a,r))box(c,x,r.y,r.w,r.h,UI_HOVER);
    icon(c,cost.id,x+4,y-16,32);
    fit(c,x+44,y-(site<0?10:20),r.w-302,BOLD,18,WHITE,name_of(cost.id));
    char s[100];
    if(site>=0){
        if(cuts)snprintf(s,sizeof s,"%s   /   %d cut%s due",asteroids[site].name,cuts,cuts==1?"":"s");
        else snprintf(s,sizeof s,"%s   /   Cuts met",asteroids[site].name);
        fit(c,x+44,y+2,r.w-302,REG,15,cuts?GOLD:MUTED,s);
    }
    int amount[]={cost.n,stock,shortage};
    int offset[]={184,81,6};
    Color color[]={ink,MUTED,shortage?GOLD:GREEN};
    for(int i=0;i<3;i++){
        snprintf(s,sizeof s,"%d",amount[i]);
        right_text(c,right-offset[i],y-10,MONO,16,color[i],s);
    }
    box(c,x,r.y+r.h-1,r.w,1,UI_EDGE);
    if(over(a,r)){
        if(site>=0)tip(a,name_of(cost.id),"Need %d more ore in storage and %d more verified cuts at %s. New deliveries can cover both. Use Mine fleet at the Starport.",shortage,cuts,asteroids[site].name);
        else tip(a,name_of(cost.id),"The shipyard takes parts from storage as they arrive. Use Supplies at the Starport or set a stock target in Dispatch.");
    }
}

static void launch_expenses(App *a,Rect r){
    Canvas *c=&a->screen;Game *g=a->g;
    int lift=convoy_lift(g),packs=automation_stock(g,P_BATTERY);
    text(c,r.x,r.y,BOLD,15,CYAN,"EACH AUTOMATIC LAUNCH USES");
    char s[90];
    for(int i=0;i<2;i++){
        int w=(r.w-10)/2;
        Rect slot={r.x+i*(w+10),r.y+24,w,r.h-24};
        int y=slot.y+slot.h/2,x=slot.x+52;
        bool ready=i?packs>0:lift>=0;
        Color ink=ready?GREEN:GOLD;
        panel_box(c,slot,over(a,slot)?UI_HOVER:UI_SHEET,over(a,slot)?ink:UI_EDGE);
        if(i){
            icon(c,P_BATTERY,slot.x+9,y-17,34);
            snprintf(s,sizeof s,"%d above reserve",packs);
        }else{
            machine_art(c,B_ELEVATOR,slot.x+9,y-17,34,0,0,a->prefs.reduced?0:a->time,ready,0);
            if(ready)snprintf(s,sizeof s,"Lift #%d ready",lift+1);
            else snprintf(s,sizeof s,"%s",g->placed[B_ELEVATOR]?"No lift ready":"Build a lift");
        }
        fit(c,x,y-21,w-60,BOLD,17,WHITE,i?"1 cell pack":"1 full lift charge");
        fit(c,x,y+1,w-60,REG,16,ink,s);
        if(over(a,slot)){
            if(i)tip(a,"Launch fuel","%d cell packs in storage, %d reserved. Each automatic launch needs one spare. Manual launches use no packs.",inventory(g,P_BATTERY),g->s.p.reserve_packs);
            else tip(a,"Orbital lifts","Launch drains one fully charged orbital lift on a powered depot grid. Manual launches use no lift charge. Select to view lifts.");
        }
        if(click(a,slot)){
            if(i)pick_item(a,P_BATTERY);
            else lift_view(a,lift);
            return;
        }
    }
}

static void cargo(App *a,Rect r){
    Game *g=a->g;Canvas *c=&a->screen;
    int t=a->tab,n=g->s.p.convoy.left[t],right=r.x+r.w;
    Color ink=ships[t].color;
    char s[90];
    fit(c,r.x,r.y+2,r.w-161,BOLD,24,ink,ships[t].name);
    if(n)snprintf(s,sizeof s,"%d launch%s queued",n,n==1?"":"es");
    else snprintf(s,sizeof s,"%s",convoy_limit(g,t)?"Preview  /  1 launch":"Limit reached");
    right_text(c,right,r.y+8,BOLD,17,n?WHITE:MUTED,s);
    int h=bound(r.h/4,87,109);
    launch_expenses(a,(Rect){r.x,r.y+r.h-h,r.w,h});
    if(a->panel!=ORBIT)return;
    if(!convoy_limit(g,t)){
        center(c,(Rect){r.x,r.y+44,r.w,r.h-44-h},BOLD,18,MUTED,"All launches for this class are accounted for.");
        return;
    }
    if(over(a,(Rect){r.x,r.y,r.w,39}))
        tip(a,"Remaining cargo","Includes rank increases. Excludes cargo already loaded and ships in flight. With no orders, the list previews one launch.");
    int y=r.y+45;
    text(c,r.x+4,y,BOLD,15,MUTED,"CARGO");
    right_text(c,right-184,y,BOLD,15,MUTED,"TO LOAD");
    right_text(c,right-81,y,BOLD,15,MUTED,"IN PACK");
    right_text(c,right-6,y,BOLD,15,MUTED,"SHORT");
    y+=21;
    int pitch=(r.y+r.h-y-h-14)/4;
    Stack bill[4];int cuts[2];
    convoy_bill(g,t,max_i(1,n),bill,cuts);
    for(int j=0;j<4;j++)
        cargo_row(a,(Rect){r.x,y+j*pitch,r.w,pitch},bill[j],j<2?ships[t].site[j]:-1,j<2?cuts[j]:0,ink);
}

static void controls_bar(App *a,Rect r){
    Canvas *c=&a->screen;Game *g=a->g;
    int n=convoy_total(g),x=r.x+16,y=r.y+11,w=r.w-252;
    bool run=g->s.p.convoy.running;
    const char *why=run?NULL:convoy_block(g);
    Color ink=run?GREEN:why?GOLD:CYAN;
    panel_box(c,r,UI_SHEET,UI_EDGE);
    disk(c,x+5,y+11,4,ink);
    textf(c,x+18,y,BOLD,18,ink,"%d launch%s left",n,n==1?"":"es");
    const Starport *p=&g->s.p.port;
    int active=p->active-1;
    const char *status=convoy_status(g);
    char s[110];
    if(run&&active>=0)
        snprintf(s,sizeof s,"%s    /    %s    %d W",status,ships[active].name,g->port_watts);
    else if(p->flight)
        snprintf(s,sizeof s,"%s in flight    /    %.1f s to arrival",ships[p->flight-1].name,p->launch_left/30.);
    else snprintf(s,sizeof s,"%s",status);
    fit(c,x+160,y,w-160,BOLD,18,WHITE,s);
    fit(c,x,y+30,w,REG,17,WHITE,"Powered depots load your stock automatically. The yard rotates through classes and skips blocked ships.");
    fit(c,x,y+55,w,REG,16,MUTED,"Order mining and parts separately at the Starport. Pausing or clearing keeps cargo and assembly work.");
    Rect toggle={r.x+r.w-210,r.y+26,194,46};
    if(action(a,toggle,run?"Pause queue":"Start queue",run?GOLD:CYAN,!why)){
        if(run)convoy_pause(g);
        else convoy_start(g);
    }
    if(over(a,toggle)&&why)tip(a,"Cannot start","%s",why);
}

void convoy_panel(App *a,Rect r){
    Canvas *c=&a->screen;
    int w=r.w*49/100,y=r.y+48,pitch=(r.h-156)/SHIP_TYPES;
    if(button(a,(Rect){r.x,r.y,106,36},"<  Starport",CYAN,false)){
        port_view(a,a->tab);return;
    }
    fit(c,r.x+120,r.y+2,w-302,BOLD,25,WHITE,"Launch queue");
    presets(a,r.x+w,r.y);
    int move=key(a,SDL_SCANCODE_DOWN)-key(a,SDL_SCANCODE_UP);
    a->tab=mod(a->tab+move,SHIP_TYPES);
    for(int t=0;t<SHIP_TYPES;t++)if(key(a,SDL_SCANCODE_1+t))a->tab=t;
    for(int t=0;t<SHIP_TYPES;t++)ship_row(a,(Rect){r.x,y+t*pitch,w,pitch-7},t);
    cargo(a,(Rect){r.x+w+24,r.y,r.w-w-24,r.h-115});
    if(a->panel==ORBIT)controls_bar(a,(Rect){r.x,r.y+r.h-98,r.w,98});
}
