#include "descent_art.h"

// The kit is another view of existing research and construction. The
// simulation checks the price again and owns all spending and progress.
static void study(App *a, Rect r, int t) {
    Canvas *c=&a->screen;
    Game *g=a->g;
    const Tech *tech=&techs[t];
    bool fitted=unlocked(g,t), studying=g->s.p.research==t;
    Color accent=t==T_HARVEST?CYAN:GOLD;
    int x=r.x+14,w=r.w-28,y=r.y+12;
    int extra=r.h-237;
    panel_box(c,r,UI_SHEET,fitted?accent:UI_EDGE);
    box(c,x,r.y,39,3,accent);
    fit(c,x,y,w-42,BOLD,23,WHITE,tech->name);
    char label[80];
    snprintf(label,sizeof label,"%d s",tech->seconds);
    right_text(c,x+w,y+5,MONO,16,accent,label);
    y+=32+extra/6;
    const char *line1=t==T_HARVEST?"Headlamp, +24 cells of reach.":"Fly faster and recharge sooner.";
    const char *line2=t==T_HARVEST?"Wider drill, more storage.":"Over twice the initial flight time.";
    fit(c,x,y,w,REG,17,MUTED,line1);
    fit(c,x,y+22,w,REG,17,MUTED,line2);
    y+=51+extra/4;
    text(c,x,y,BOLD,14,accent,fitted||studying?"PAID":"COST");
    if(!fitted&&!studying)right_text(c,x+w,y,BOLD,14,MUTED,"HELD / NEEDED");
    y+=21;
    int h=31+extra/8;
    for(int i=0;i<2;i++){
        Stack cost=tech->cost[i];
        Rect row={x,y+i*h,w,h};
        if(fitted||studying){
            icon(c,cost.id,x,row.y+(h-24)/2,24);
            textf(c,x+33,row.y+(h-17)/2,REG,17,WHITE,"%d %s",cost.n,name_of(cost.id));
        }else stack_row(a,row,cost,true);
        if(a->panel!=GUIDE)return;
    }
    int bh=bound(r.h/6,36,44);
    Rect go={x,r.y+r.h-bh-12,w,bh};
    int req=tech->requires[0];
    if(fitted){
        center(c,go,BOLD,18,GREEN,"Installed");
    }else if(studying){
        snprintf(label,sizeof label,"Studying   /   %d s left",(g->s.p.research_left+29)/30);
        center(c,go,BOLD,17,accent,label);
        bar(c,(Rect){x,go.y+bh-4,w,4},1-g->s.p.research_left/(float)research_cost(g,t),accent);
    }else if(can_research(g,t)){
        snprintf(label,sizeof label,"%s   Open Research",binding(a,"Research"));
        if(action(a,go,label,accent,true)){pick_tech(a,t);a->guided=t+1;}
    }else if(!unlocked(g,req)){
        snprintf(label,sizeof label,"Requires %s",techs[req].name);
        if(button(a,go,label,accent,false))pick_tech(a,req);
    }else{
        if(button(a,go,g->s.p.research?"View research":"Find materials",accent,false))pick_tech(a,t);
    }
}

static void crate(App *a, Rect r) {
    Game *g=a->g;
    Canvas *c=&a->screen;
    Stack cost=machines[B_CRATE].cost[0];
    int size=min_i(68,r.h-24),mid=r.y+r.h/2;
    panel_box(c,r,UI_SHEET,UI_EDGE);
    machine_art(c,B_CRATE,r.x+12,mid-size/2,size,0,0,0,false,0);
    int x=r.x+size+26;
    Rect go={r.x+r.w-157,mid-21,143,42};
    textf(c,x,mid-25,BOLD,20,WHITE,"%s   /   %d %s",machines[B_CRATE].name,cost.n,name_of(cost.id));
    char message[96];
    snprintf(message,sizeof message,"Place for +%d base storage per item.",project_done(g,0)?512:256);
    fit(c,x,mid+4,go.x-x-8,REG,17,MUTED,message);
    if(over(a,go))tip(a,"Field crate","You have %d %s. Open Construction to place a crate. Inventory expands when you build it.",inventory(g,cost.id),name_of(cost.id));
    if(button(a,go,"View crate",CYAN,false))pick_building(a,B_CRATE);
}

static void portrait(App *a,Rect r) {
    Game *g=a->g;
    Canvas *c=&a->screen;
    int h=bound(r.h*40/100,138,170),y=r.y+r.h-h,x=r.x+14,w=r.w-28;
    panel_box(c,r,UI_SHEET,UI_EDGE);
    descent_art(a,(Rect){r.x+1,r.y+1,r.w-2,r.h-h-1});
    int step=h/5;
    y+=step/2;
    char line[144];
    snprintf(line,sizeof line,"Reach %d cells     Max width %d cells",reach(g),2*brush_limit(a)+1);
    fit(c,x,y,w,BOLD,18,CYAN,line);
    snprintf(line,sizeof line,"Storage   /   %d per material, %d per part",storage_capacity(g,M_STONE),storage_capacity(g,P_WIRE));
    fit(c,x,y+step,w,REG,17,WHITE,line);
    box(c,x,y+2*step,w,1,UI_EDGE);
    y+=2*step+step/2;
    if(a->radius<3)
        snprintf(line,sizeof line,"Use %s to widen the drill to 7 for shafts.",binding(a,"Larger brush"));
    else
        snprintf(line,sizeof line,"Hold %s and drill at your feet for a shaft.",binding(a,"Descend"));
    fit(c,x,y,w,REG,17,MUTED,line);
    snprintf(line,sizeof line,"Hold %s to fly. Land to recharge.",binding(a,"Jetpack"));
    fit(c,x,y+step,w,REG,17,MUTED,line);
}

static void rubble(App *a, Rect r) {
    Canvas *c=&a->screen;
    Game *g=a->g;
    bool on=g->rubble_trip;
    int x=r.x+16,y=r.y+(r.h-85)/2;
    panel_box(c,r,on?0x2b292b:UI_SHEET,on?GOLD:UI_EDGE);
    Rect go={r.x+r.w-228,r.y+r.h/2-22,212,44};
    int w=go.x-x-12;
    text(c,x,y,BOLD,19,on?GOLD:WHITE,on?"One descent   /   Discard on":"One descent   /   Discard off");
    Id full=0;
    int count=0;
    for(Id i=1;i<MAT_COUNT;i++)if(loose_rubble(i)&&!free_space(g,i)){
        if(!full)full=i;
        count++;
    }
    if(count){
        char message[64];
        if(count==1)snprintf(message,sizeof message,"%s full",name_of(full));
        else snprintf(message,sizeof message,"%d rock types full",count);
        right_text(c,x+w,y+1,BOLD,17,GOLD,message);
    }
    fit(c,x,y+26,w,REG,17,WHITE,"When on, your drill discards only excess rock. Ore and Pack rules stay unchanged.");
    fit(c,x,y+48,w,REG,16,MUTED,"Slate, folded gneiss, rose granite, river gravel, sandstone and loam only.");
    fit(c,x,y+69,w,REG,16,MUTED,"Ends on Hub recall, rebuild, reload or surfacing after reaching depth 64.");
    if(over(a,go))tip(a,"Manual drill and shafts only","Stored items and Pack rules stay unchanged. You can switch this off at any time. Discarded rock is lost.");
    if(button(a,go,on?"Turn discard off":"Discard full rock",GOLD,on)){
        set_rubble_trip(g,!on);
        notice(g,GOLD,g->rubble_trip?"Discarding excess rock for this descent. Pack rules unchanged.":"Temporary discard off. Pack rules unchanged.");
    }
}

void descent_panel(App *a,Rect area) {
    Canvas *c=&a->screen;
    int x=area.x,y=area.y,w=area.w;
    text(c,x,y,BOLD,28,WHITE,"Field kit");
    char hint[144];
    snprintf(hint,sizeof hint,"Both upgrades are optional. Press %s in the field to return to the Hub.",binding(a,"Return to Hub"));
    fit(c,x+140,y+7,w-325,REG,18,MUTED,hint);
    if(button(a,(Rect){x+w-160,y,160,35},"Back to guide",CYAN,false)){leave_panel(a);return;}
    int bottom=bound(area.h/5,105,122);
    int h=area.h-bottom-56,left=w*37/100;
    int split=x+left+12,right=w-left-12,card=(right-10)/2,storage=bound(h/4,84,114);
    y+=46;
    portrait(a,(Rect){x,y,left,h});
    study(a,(Rect){split,y,card,h-storage-10},T_HARVEST);
    if(a->panel!=GUIDE)return;
    study(a,(Rect){split+card+10,y,right-card-10,h-storage-10},T_JETS);
    if(a->panel!=GUIDE)return;
    crate(a,(Rect){split,y+h-storage,right,storage});
    if(a->panel!=GUIDE)return;
    rubble(a,(Rect){x,y+h+10,w,bottom});
}
