#include "app.h"
#include "lift.h"
#include "lift_art.h"
#include "lands.h"
#include "belt_world.h"
#include <inttypes.h>

static bool built(const Game *g,int i){
    return i>=0&&i<g->s.used&&g->s.buildings[i].kind==B_ELEVATOR&&!g->s.buildings[i].ghost;
}

void lift_view(App *a,int from){
    open_panel(a,SURVEY);
    a->sub=9;
    // Opening a remote station previews that destination.
    a->selected=lift_in_range(a->g,from)?from:lift_nearest(a->g);
    a->detail=from==a->selected?-1:from;
    a->scroll=-1;
}

static const char *region(const Game *g,const Building *b){
    if(g->w.terrain!=PLANET)return "Workshop";
    Pos x=b->x+8,y=b->y+8;
    int k=land_at(g->w.seed,x,y,NULL);
    if(k>=0)return lands[k].name;
    k=belt_at(g->w.seed,x,y,NULL);
    if(k>=0)return asteroids[k].name;
    if(y< -3800)return "High orbit";
    return y>125?strata[layer(y)]:biomes[biome(g->w.seed,x)];
}

static Color condition(const Game *g,int i,const char **state){
    const Building *b=&g->s.buildings[i];
    if(b->disabled){*state="Off";return RED;}
    if(g->s.p.sandbox){*state="Sandbox";return CYAN;}
    if(g->power_dirty){*state="Updating";return GOLD;}
    if(b->network<=0||b->network>g->network_count||!g->networks[b->network].links){
        *state="No depot";return RED;
    }
    if(!lift_linked(g,i)){*state="No power";return RED;}
    if(b->progress<LIFT_CHARGE){*state="Charging";return GOLD;}
    *state="Ready";return GREEN;
}

static void coordinates(char *s,size_t n,const Building *b){
    snprintf(s,n,"X %" PRId64 "    Y %" PRId64,b->x+8,b->y+8);
}

static void row(App *a,Rect r,int i){
    Game *g=a->g;Canvas *c=&a->screen;
    Building *b=&g->s.buildings[i];
    bool active=i==a->detail;
    const char *state;
    Color co=condition(g,i,&state);
    int x=r.x+13,y=r.y+r.h/2,right=r.x+r.w-13;
    panel_box(c,r,active?0x16394b:over(a,r)?UI_HOVER:UI_DARK,active?CYAN:UI_EDGE);
    if(active)box(c,r.x+1,r.y+5,3,r.h-10,CYAN);
    char s[96];
    snprintf(s,sizeof s,"%s   #%d",region(g,b),i+1);
    fit(c,x,y-22,r.w-108,BOLD,18,active?CYAN:WHITE,s);
    right_text(c,right,y-20,BOLD,16,co,state);
    coordinates(s,sizeof s,b);
    fit(c,x,y+3,r.w-116,REG,16,MUTED,s);
    int pct=100*b->progress/LIFT_CHARGE;
    if(!g->s.p.sandbox){
        bar(c,(Rect){right-78,y+10,39,5},pct/100.f,co);
        snprintf(s,sizeof s,"%d%%",pct);
        right_text(c,right,y+3,BOLD,14,co,s);
    }
}

// Keep the list in building order. Find the next local departure in the
// same pass. Expensive grid checks only run on the rows that are drawn.
static int directory(App *a,Rect r){
    Game *g=a->g;Canvas *c=&a->screen;
    static int ids[MAX_BUILDINGS];
    int first=-1,next=-1,n=0,current=-1;
    bool filtered=a->search[0]!=0;
    search_field(a,(Rect){r.x,r.y,r.w,36},"Find a region or lift number");
    if(filtered&&!a->search[0])a->scroll=-1;
    const char *q=a->search;
    bool by_number=*q=='#'||(*q>='0'&&*q<='9');
    long number=0;
    if(by_number){
        char *end;
        number=strtol(q+(*q=='#'),&end,10);
        if(*end)number=0;
    }
    for(int i=0;i<g->s.used;i++){
        if(!built(g,i)||i==a->selected)continue;
        if(lift_in_range(g,i)){
            if(first<0)first=i;
            if(next<0&&i>a->selected)next=i;
        }
        if(by_number){
            if(i+1!=number)continue;
        }else if(*q&&!matches(region(g,&g->s.buildings[i]),q))continue;
        if(i==a->detail)current=n;
        ids[n++]=i;
    }
    int h=r.h-78,visible=max_i(1,h/61);
    bool help=!g->s.p.sandbox&&a->selected>=0&&h-n*61>=100;
    int step=min_i(76,(h-(help?100:0))/max_i(1,min_i(n,visible)));
    textf(c,r.x+2,r.y+48,BOLD,15,MUTED,"DESTINATIONS   /   %d",n);
    if(n>1)right_text(c,r.x+r.w-2,r.y+48,REG,15,MUTED,"Up / Down to select");
    Rect list={r.x,r.y+78,r.w,h};
    if(n){
        int move=key(a,SDL_SCANCODE_DOWN)-key(a,SDL_SCANCODE_UP);
        if(move||current<0||a->scroll<0||a->in.typed[0]||key(a,SDL_SCANCODE_BACKSPACE)){
            current=(max_i(0,current)+move+n)%n;
            a->scroll=bound(a->scroll,current-visible+1,current);
        }
        scroll_bar(a,list,n,visible,&a->scroll);
        list.w-=n>visible?11:0;list.h=step-5;
        a->detail=ids[current];
        for(int j=a->scroll;j<min_i(n,a->scroll+visible);j++){
            if(click(a,list))a->detail=ids[j];
            row(a,list,ids[j]);
            list.y+=step;
        }
    }else{
        a->detail=-1;
        wrap(c,r.x+2,list.y+8,r.w-8,REG,18,MUTED,
            a->search[0]?"No matches. Clear the search to see all destinations.":"Build another lift to add a destination.");
    }
    if(help){
        int y=r.y+r.h-91;
        box(c,r.x,y,r.w,1,UI_EDGE);
        bool convoy=g->s.p.convoy.running;
        text(c,r.x+2,y+11,BOLD,17,convoy?GOLD:BLUE,convoy?"Convoy active":"Route setup");
        wrap(c,r.x+2,y+35,r.w-4,REG,16,MUTED,convoy?
            "Each automatic launch uses one lift charge. Pause the convoy to save charge for travel.":
            "Connect each lift to a powered construction depot. The two stations can use separate grids.");
    }
    return next<0?first:next;
}

static bool header(App *a,Rect r){
    Canvas *c=&a->screen;
    int x=r.x,y=r.y,end=x+r.w;
    if(button(a,(Rect){x,y,98,36},"<  Survey",BLUE,false)){
        open_panel(a,SURVEY);return true;
    }
    text(c,x+116,y+2,BOLD,25,WHITE,"Orbital lifts");
    if(a->g->placed[B_ELEVATOR]&&!a->g->s.p.sandbox){
        char s[120];
        int count=a->g->placed[B_ELEVATOR];
        snprintf(s,sizeof s,"%d station%s    /    +%d W Starport capacity",count,count==1?"":"s",a->g->lift_watts);
        fit(c,x+283,y+9,r.w-564,BOLD,17,CYAN,s);
        if(over(a,(Rect){x+283,y,r.w-564,36}))tip(a,"Starport capacity","Lifts on depot grids let the Starport draw up to eight times the base power. The grid must supply the extra watts.");
    }
    for(int j=0;j<2;j++){
        int k=j?B_ELEVATOR:B_DEPOT,tech=machines[k].tech;
        bool known=unlocked(a->g,tech);
        Rect b={end-268+j*137,y,131,36};
        const char *label=j?(known?"Build lift":"Research lift"):(known?"Build depot":"Research depot");
        if(button(a,b,label,j?CYAN:BLUE,false)){
            if(known)pick_building(a,k);
            else pick_tech(a,tech);
            return true;
        }
        if(over(a,b))tip(a,machines[k].name,"%s",known?machines[k].help:techs[tech].name);
    }
    return false;
}

static void setup_guide(App *a,Rect r){
    Canvas *c=&a->screen;
    int w=r.w*36/100,x=r.x,y=r.y;
    lift_art(c,(Rect){x+w+17,y,r.w-w-17,r.h},a->prefs.reduced?0:a->time,CYAN,GOLD,true);
    text(c,x,y+6,BOLD,26,WHITE,"Your first route");
    const char *titles[]={"Build two orbital lifts","Connect each station","Board a lift"};
    const char *steps[]={
        "Place one lift near the Hub and another at your outpost.",
        "Put each 64 W lift on the same grid as a powered construction depot.",
        "Move within 112 cells. A trip spends both stations' charge. You keep your cell packs."
    };
    if(a->g->s.p.sandbox){
        steps[0]="Place a lift at each end of the route.";
        titles[1]="Choose a destination";
        steps[1]="Use the station list to select the other lift. Sandbox travel needs no depot or power.";
        steps[2]="Move within 112 cells. You can ride again right away.";
    }
    int dy=(r.h-85)/3;
    for(int i=0;i<3;i++){
        int ty=y+54+dy*i;
        textf(c,x,ty,MONO,19,CYAN,"0%d",i+1);
        text(c,x+36,ty,BOLD,19,WHITE,titles[i]);
        wrap(c,x+36,ty+26,w-38,REG,17,MUTED,steps[i]);
    }
    char s[128];
    snprintf(s,sizeof s,"Press %s in the field to return to the %s.",binding(a,"Return to Hub"),a->g->s.p.sandbox?"origin":"Hub");
    fit(c,x,y+r.h-23,w,BOLD,16,GOLD,s);
}

static bool endpoint(App *a,Rect r,int i,bool origin,int next){
    Game *g=a->g;Canvas *c=&a->screen;
    Color tone=origin?CYAN:GOLD;
    panel_box(c,r,UI_DARK,UI_EDGE);
    int x=r.x+13,y=r.y+10,w=r.w-26,end=r.y+r.h-13;
    char s[128];
    text(c,x,y,BOLD,15,tone,origin?"DEPARTURE":"ARRIVAL");
    if(i<0){
        if(origin)snprintf(s,sizeof s,"Stand within 112 cells of a lift. Press %s in the field to return to the %s.",binding(a,"Return to Hub"),g->s.p.sandbox?"origin":"Hub");
        else snprintf(s,sizeof s,"%s",a->search[0]?"Clear the search or try another lift number.":"Open Construction and build a second orbital lift.");
        wrap(c,x,y+31,w,REG,18,MUTED,s);return false;
    }
    Building *b=&g->s.buildings[i];
    if(origin&&next>=0){
        Rect change={x+w-104,y-5,104,28};
        if(button(a,change,"Next nearby",CYAN,false)){
            a->selected=next;a->scroll=-1;
            if(a->detail==next)a->detail=i;
            return true;
        }
        if(over(a,change))tip(a,"Switch departure","Select the next lift within 112 cells of your robot.");
    }
    snprintf(s,sizeof s,"%s   #%d",region(g,b),i+1);
    fit(c,x,y+23,w,BOLD,21,WHITE,s);
    coordinates(s,sizeof s,b);
    fit(c,x,y+50,w,REG,16,MUTED,s);
    const char *state;
    Color co=condition(g,i,&state);
    if(g->s.p.sandbox)snprintf(s,sizeof s,"No power or charge required");
    else if(g->power_dirty||b->network<=0)snprintf(s,sizeof s,"%d W    /    %s",watts_used(b),g->power_dirty?"Checking grid":"Disconnected");
    else snprintf(s,sizeof s,"%d W    /    Grid %d at %d%%",watts_used(b),b->network,b->fraction);
    fit(c,x,end-54,w,REG,16,MUTED,s);
    text(c,x,end-29,BOLD,16,co,state);
    if(!g->s.p.sandbox){
        int rate=30*(1<<bound(b->level,0,3))*b->fraction;
        int pct=b->progress*100/LIFT_CHARGE;
        if(b->progress<LIFT_CHARGE&&rate&&lift_linked(g,i))
            snprintf(s,sizeof s,"%d s    /    %d%%",(LIFT_CHARGE-b->progress+rate-1)/rate,pct);
        else snprintf(s,sizeof s,"%d%%",pct);
        right_text(c,x+w,end-29,BOLD,16,co,s);
    }
    bar(c,(Rect){x,end-5,w,6},g->s.p.sandbox?1.f:b->progress/(float)LIFT_CHARGE,tone);
    Rect hit={x,y+23,w,end-y-15};
    if(over(a,hit)){
        snprintf(s,sizeof s,"Inspect station #%d",i+1);
        tip(a,s,"X %" PRId64 "    Y %" PRId64 ". A linked lift adds %d W of Starport capacity.",b->x+8,b->y+8,lift_capacity(b));
    }
    if(click(a,hit)){
        open_panel(a,STATION);a->selected=i;return true;
    }
    return false;
}

static void controls_row(App *a,Rect r,const char *block){
    Game *g=a->g;Canvas *c=&a->screen;
    int x=r.x,y=r.y,end=x+r.w;
    int from=a->selected,to=a->detail;
    char s[128];
    if(!g->s.p.sandbox&&g->s.p.transport_cooldown&&from>=0)
        snprintf(s,sizeof s,"Drive ready in %d s",(g->s.p.transport_cooldown+29)/30);
    else snprintf(s,sizeof s,"%s",block?block:"Ready to board");
    fit(c,x,y,r.w/2,BOLD,18,block?GOLD:GREEN,s);
    right_text(c,end,y+1,REG,17,MUTED,g->s.p.sandbox?"Sandbox travel is free":"Fare   /   Full charge at both stations");
    Rect view={x,y+33,r.w/4,41},inspect={x+r.w/4+8,y+33,r.w/4,41};
    Rect ride={inspect.x+inspect.w+8,y+33,end-inspect.x-inspect.w-8,41};
    const Building *b=to>=0?&g->s.buildings[to]:NULL;
    if(action(a,view,g->s.p.sandbox?"View site":"View arrival",BLUE,b!=NULL)){
        open_panel(a,CLOSED);
        focus_camera(a,b->x+8,b->y+8);
        return;
    }
    if(b&&over(a,view))tip(a,"View arrival",g->s.p.sandbox?"Move the camera to this lift.":"Move only the camera. No charge spent. Press Esc to return.");
    if(action(a,inspect,"Inspect lift",BLUE,b!=NULL)){
        open_panel(a,STATION);a->selected=to;return;
    }
    if(action(a,ride,"Ride lift",CYAN,!block)&&lift_ride(g,from,to)){
        open_panel(a,CLOSED);a->cam.detached=g->s.p.sandbox;
        a->cam.x=g->s.bot.x;a->cam.y=g->s.bot.y;
    }
}

void lift_panel(App *a,Rect r){
    Game *g=a->g;Canvas *c=&a->screen;
    if(header(a,r))return;
    Rect content={r.x,r.y+49,r.w,r.h-49};
    if(!g->placed[B_ELEVATOR]){
        a->editing=false;
        setup_guide(a,content);return;
    }
    if(!lift_in_range(g,a->selected))a->selected=lift_nearest(g);
    int side=r.w*34/100;
    int next=directory(a,(Rect){r.x,content.y,side,content.h});
    int from=a->selected,to=a->detail;
    const char *block=lift_block(g,from,to);
    int x=r.x+side+14,w=r.w-side-14,y=r.y+r.h-79;
    int depth=150+(content.h-448)/8;
    Rect scene={x,content.y,w,y-content.y-depth-21};
    lift_art(c,scene,a->prefs.reduced?0:a->time,from>=0?CYAN:DIM,to>=0?GOLD:DIM,!block);
    if(from>=0&&to>=0){
        Building *b=&g->s.buildings[from],*d=&g->s.buildings[to];
        char s[96];snprintf(s,sizeof s,"%.0f cells",hypot(d->x-b->x,d->y-b->y));
        int dw=width(BOLD,16,s)+26;
        Rect distance={x+(w-dw)/2,scene.y+scene.h-33,dw,27};
        panel_box(c,distance,UI_DARK,UI_EDGE);
        center(c,distance,BOLD,16,WHITE,s);
    }
    int half=(w-10)/2;
    if(endpoint(a,(Rect){x,y-depth-11,half,depth},from,true,next))return;
    if(endpoint(a,(Rect){x+half+10,y-depth-11,w-10-half,depth},to,false,-1))return;
    controls_row(a,(Rect){x,y,w,79},block);
}
