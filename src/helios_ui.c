#include "app.h"
#include "helios.h"
#include "helios_art.h"
#include "procure.h"
#include "contracts.h"
#include <inttypes.h>

void helios_view(App *a,int k){
    Game *g=a->g;
    if(!port_open(g))return;
    open_panel(a,ORBIT);a->sub=6;
    int paid=g->s.p.helios.paid;
    if(k<0)for(int i=0;i<SHIP_TYPES;i++)if(!(paid&(1<<i))){k=i;break;}
    a->tab=bound(k,0,SHIP_TYPES-1);
    a->focus=paid==DAWN_ALL;
}

static void overview(App *a,Rect r){
    Game *g=a->g;Canvas *c=&a->screen;
    Helios *h=&g->s.p.helios;
    int x=r.x,y=r.y,w=r.w,bottom=y+r.h;
    Rect chart={x,y,w,r.h-169};
    float charge=(float)h->work/HELIOS_WORK;
    helios_star(c,chart,a->prefs.reduced?0:a->time,h->paid,a->tab,charge);
    border(c,x,y,w,chart.h,UI_EDGE);
    text(c,x+13,y+10,MONO,15,CYAN,"NACRE   /   SECOND SUN");
    char s[100];
    snprintf(s,sizeof s,"%.1f%%",charge*100);
    right_text(c,x+w-14,y+10,BOLD,16,helios_on(g)?GOLD:WHITE,s);
    bar(c,(Rect){x+12,y+chart.h-14,w-24,5},charge,GOLD);
    for(int k=0;k<SHIP_TYPES;k++){
        bool selected=k==a->tab,built=h->paid&(1<<k);
        Color ink=lands[k].tint;
        Rect row={x+k%2*(w+8)/2,bottom-158+k/2*70,(w+8)/2-8,64};
        if(click(a,row)||key(a,SDL_SCANCODE_1+k)){
            a->tab=k;
            a->focus=helios_on(g)||h->paid==DAWN_ALL;
            selected=true;
        }
        panel_box(c,row,selected?mix(UI_DARK,ink,32):over(a,row)?UI_HOVER:UI_SHEET,selected?ink:UI_EDGE);
        icon(c,ships[k].part[0].id,row.x+6,row.y+13,38);
        fit(c,row.x+51,row.y+9,row.w-61,BOLD,18,ink,lands[k].name);
        snprintf(s,sizeof s,"Rank %d    /    %s",ship_rank(g,k),built?"Installed":relay_open(g,k)?"Build relay":"Locked");
        fit(c,row.x+51,row.y+34,row.w-61,REG,16,built?GREEN:MUTED,s);
    }
    const char *tag=helios_on(g)?"Launch higher ranks to extend the ring.":
        "Install four relays. Power all four at once for 60 seconds.";
    fit(c,x,bottom-18,w,REG,16,MUTED,tag);
}

static void relay_panel_cost(App *a,Rect r){
    Game *g=a->g;Canvas *c=&a->screen;
    int k=a->tab,x=r.x,y=r.y,w=r.w,end=x+w,bottom=y+r.h;
    Helios *h=&g->s.p.helios;
    bool paid=h->paid&(1<<k),open=relay_open(g,k);
    Color ink=lands[k].tint;
    char s[168];
    snprintf(s,sizeof s,"%s relay",lands[k].name);
    fit(c,x,y,w-118,BOLD,24,ink,s);
    right_text(c,end,y+5,BOLD,17,paid?GREEN:open?CYAN:GOLD,paid?"Installed":open?"Available":"Locked");
    snprintf(s,sizeof s,"Requires %s rank 2    /    Current rank %d",ships[k].name,ship_rank(g,k));
    fit(c,x,y+35,w,REG,17,MUTED,s);
    Stack bill[4];relay_bill(k,bill);
    int row=bound((r.h-220)/4,47,77);
    for(int j=0;j<4;j++){
        Stack part=bill[j];
        int have=inventory(g,part.id);
        int credit=j<2?ship_credit(g,k,j):0;
        Rect tile={x,y+66+j*row,w,row-5};
        int v=tile.y+tile.h/2;
        panel_box(c,tile,over(a,tile)?UI_HOVER:UI_SHEET,UI_EDGE);
        icon(c,part.id,x+8,v-17,34);
        fit(c,x+51,v-10,w*40/100-47,BOLD,17,WHITE,name_of(part.id));
        if(paid)snprintf(s,sizeof s,"%d paid",part.n);
        else snprintf(s,sizeof s,"%d / %d",have,part.n);
        right_text(c,end-12,v-(j<2&&!paid?19:10),BOLD,17,paid||have>=part.n?GREEN:GOLD,s);
        if(!paid&&j<2){
            snprintf(s,sizeof s,"%d / %d belt cuts",min_i(HELIOS_ORE,credit),HELIOS_ORE);
            right_text(c,end-12,v+1,REG,15,credit>=part.n?CYAN:GOLD,s);
        }
        if(over(a,tile)&&j<2)tip(a,asteroids[ships[k].site[j]].name,
            "Each ore needs both stored material and a cut from this asteroid. Ships and relays share cut credit. Click to inspect the item.");
        if(click(a,tile)){pick_item(a,part.id);return;}
    }
    int mid=(w-8)/2;
    if(button(a,(Rect){x,bottom-135,mid,37},"Mine fleet",BLUE,false)){
        if(!open||paid){notice(g,GOLD,"%s",paid?"Relay already paid.":"Unlock this relay first.");return;}
        open_mining_plan(a);
        a->recipe=min_i(wing_limit(g),max_i(1,inventory(g,P_DRONE)/2));
        a->wing_step=1;return;
    }
    if(button(a,(Rect){x+mid+8,bottom-135,w-mid-8,37},"Prepare parts",BLUE,false)){
        if(open&&!paid)prepare_manifest(a,MAN_HELIOS,k);
        else notice(g,GOLD,"%s",paid?"Relay already paid.":"Unlock this relay first.");
        return;
    }
    const char *why=relay_block(g,k);
    fit(c,x,bottom-84,w,BOLD,17,paid?GREEN:why?GOLD:CYAN,
        paid?"The relay is ready. Check its colony grid.":why?why:"Both deposits verified. Installation spends all four stacks.");
    Rect go={x,bottom-48,w,46};
    if(!dawn_stars(g)){
        if(action(a,go,"Open Worlds",GOLD,true))dawn_view(a,k);
    }else if(!open){
        if(action(a,go,"Open Starport",GOLD,true))port_view(a,k);
    }else if(paid){
        if(action(a,go,"Colony grids",ink,true))a->focus=1;
    }else if(action(a,go,"Install relay",ink,!why)&&install_relay(g,k)){
        if(h->paid==DAWN_ALL)a->focus=1;
        else for(int j=1;j<4;j++)if(!(h->paid&(1<<((j+k)%4)))){a->tab=(j+k)%4;break;}
    }
}

static void power_status(App *a,Rect r){
    Game *g=a->g;Canvas *c=&a->screen;
    Helios *h=&g->s.p.helios;
    int x=r.x,y=r.y,w=r.w,bottom=y+r.h,end=x+w;
    char s[160];
    fit(c,x,y,w,BOLD,23,WHITE,"Synchronize the four relays");
    fit(c,x,y+36,w,REG,17,MUTED,"Each original colony needs 4,096 W and a depot within 320 cells.");
    int gap=bound((r.h-195)/4,52,88),weak=100;
    for(int k=0;k<4;k++){
        Rect card={x,y+70+k*gap,w,gap-6};
        int i=h->running?h->depot[k]-1:helios_depot(g,k);
        Building *b=i>=0&&i<g->s.used?&g->s.buildings[i]:NULL;
        Network *n=b&&b->network>0&&b->network<=g->network_count?&g->networks[b->network]:NULL;
        bool paid=h->paid&(1<<k);
        int fraction=n&&b?b->fraction:0;
        weak=min_i(weak,fraction);
        Color ink=lands[k].tint;
        bool here=k==a->tab;
        panel_box(c,card,here?mix(UI_DARK,ink,30):over(a,card)?UI_HOVER:UI_SHEET,here?ink:UI_EDGE);
        int v=card.y+card.h/2;
        machine_art(c,B_DEPOT,x+8,v-18,36,0,0,a->prefs.reduced?0:a->time,fraction>0,0);
        fit(c,x+54,v-20,w-165,BOLD,18,ink,lands[k].name);
        if(n)snprintf(s,sizeof s,"Grid %d    /    %d W rated    /    %d W requested",b->network,n->rated,n->demand+(h->running?0:HELIOS_WATTS));
        else snprintf(s,sizeof s,"Connect a depot to the first landing pad");
        fit(c,x+54,v+2,w-70,REG,15,MUTED,s);
        if(!paid)snprintf(s,sizeof s,"Build relay");
        else if(!n)snprintf(s,sizeof s,"No grid");
        else if(h->running)snprintf(s,sizeof s,"%d%%",fraction);
        else snprintf(s,sizeof s,"%s",n->rated>=n->demand+HELIOS_WATTS?"Ready":"Check power");
        right_text(c,end-12,v-21,BOLD,16,paid&&n&&fraction==100?GREEN:GOLD,s);
        if(click(a,card)){a->tab=k;if(!paid)a->focus=0;return;}
    }
    int mid=(w-8)/2;
    if(button(a,(Rect){x,bottom-114,mid,34},"View colony",CYAN,false)){
        Point p=land_site(g->w.seed,a->tab,0);
        open_panel(a,CLOSED);focus_camera(a,p.x,p.y);a->cam.zoom=2;return;
    }
    if(button(a,(Rect){x+mid+8,bottom-114,w-mid-8,34},"Power forecast",BLUE,false)){
        grid_view(a,h->running?h->depot[a->tab]-1:helios_depot(g,a->tab));
        return;
    }
    if(h->running)snprintf(s,sizeof s,"%d%% synchronized    /    Slowest grid %d%%    /    All four draw power",h->work*100/HELIOS_WORK,weak);
    else snprintf(s,sizeof s,"%.1f / 60 s    /    The slowest grid sets the pace.",h->work/3000.);
    fit(c,x,bottom-70,w,BOLD,16,GOLD,s);
    if(action(a,(Rect){x,bottom-43,w,42},h->running?"Pause Helios":"Start synchronized power",h->running?GOLD:CYAN,h->paid==DAWN_ALL)){
        if(h->running)h->running=0;
        else {const char *why=helios_start(g);if(why)notice(g,GOLD,"%s",why);}
    }
}

static void benefits(App *a,Rect r){
    Game *g=a->g;Canvas *c=&a->screen;
    Helios *h=&g->s.p.helios;
    int x=r.x,y=r.y,w=r.w,bottom=y+r.h;
    text(c,x,y,BOLD,25,GOLD,"Helios online");
    char s[132];
    snprintf(s,sizeof s,"Up to %d survey drones across twelve regions.",MAX_MARKS*wing_limit(g));
    fit(c,x,y+36,w,REG,18,MUTED,s);
    int row=bound((r.h-235)/4,45,71);
    for(int k=0;k<4;k++){
        Rect tile={x,y+67+k*row,w,row-6};
        panel_box(c,tile,over(a,tile)?UI_HOVER:UI_SHEET,a->tab==k?lands[k].tint:UI_EDGE);
        int v=tile.y+tile.h/2;
        icon(c,ships[k].part[0].id,x+6,v-15,30);
        snprintf(s,sizeof s,"%s  %d",ships[k].name,ship_rank(g,k));
        fit(c,x+42,v-10,w*45/100-46,BOLD,17,lands[k].tint,s);
        if(k==CARRIER)snprintf(s,sizeof s,"%d cuts per pack",wing_pack(g));
        if(k==PROSPECTOR)snprintf(s,sizeof s,"%d drones per crew",wing_limit(g));
        if(k==SAILSHIP)snprintf(s,sizeof s,"%.1f%% solar collection",dawn_solar(g)*100);
        if(k==FORGE)snprintf(s,sizeof s,"%d batches per tick",1+forge_limit(g));
        right_text(c,x+w-11,v-10,BOLD,17,WHITE,s);
        if(click(a,tile)){port_view(a,k);return;}
        if(over(a,tile))tip(a,ships[k].name,"One more rank increases this limit, up to rank eight. Open the Starport to review the next launch.");
    }
    fit(c,x,bottom-147,w,BOLD,18,CYAN,"Forge overdrive    /    1 spare pack per 256 extra batches");
    fit(c,x,bottom-118,w,REG,16,MUTED,"Fully powered one-tick recipes still need every ingredient and output slot.");
    if(!surplus_packs(g)&&refinery_order(g)>=0)
        snprintf(s,sizeof s,"%d prepaid batches left. Two packs held for the refinery.",h->credit);
    else snprintf(s,sizeof s,"%" PRIu64 " extra batches    /    %d prepaid    /    %d spare packs",h->batches,h->credit,surplus_packs(g));
    fit(c,x,bottom-85,w,BOLD,17,WHITE,s);
    int mid=(w-8)/2;
    Rect overdrive={x,bottom-47,mid,44};
    if(action(a,overdrive,h->overdrive?"Stop overdrive":"Start overdrive",h->overdrive?GOLD:CYAN,true))
        h->overdrive=!h->overdrive;
    if(over(a,overdrive))tip(a,"Parallel production","Repeat one-tick recipes in the same delivery. At 1,536 available or returning drones, input mining can plan up to 640 batches ahead within your stock target. A running pack refinery keeps two spare packs.");
    if(button(a,(Rect){x+mid+8,bottom-47,w-mid-8,44},"Drone foundry",BLUE,false))stock_contracts(a,DRONE_FOUNDRY);
}

void helios_panel(App *a,Rect r){
    if(a->modal){mining_plan_panel(a,r);return;}
    Game *g=a->g;Canvas *c=&a->screen;
    int x=r.x,y=r.y,w=r.w,left=w*48/100;
    if(button(a,(Rect){x,y,104,36},"<  Orbit",CYAN,false)){open_panel(a,ORBIT);return;}
    text(c,x+125,y+1,BOLD,25,WHITE,"Helios");
    if(button(a,(Rect){x+233,y,108,36},"Worlds",BLUE,false)){dawn_view(a,a->tab);return;}
    if(button(a,(Rect){x+349,y,108,36},"Starport",GOLD,false)){port_view(a,a->tab);return;}
    int start=x+left+23,mid=(w-left-31)/2;
    if(button(a,(Rect){start,y,mid,36},"Relay cargo",CYAN,!a->focus))a->focus=0;
    if(button(a,(Rect){start+mid+8,y,w-left-mid-31,36},helios_on(g)?"Ring output":"Colony grids",GOLD,a->focus))a->focus=1;
    Rect l={x,y+54,left,r.h-54},p={start,y+54,w-left-23,r.h-54};
    overview(a,l);
    if(!a->focus)relay_panel_cost(a,p);
    else if(helios_on(g))benefits(a,p);
    else power_status(a,p);
}
