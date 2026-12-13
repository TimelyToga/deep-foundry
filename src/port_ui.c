#include "app.h"
#include "convoy.h"
#include "drydock.h"
#include "drones.h"
#include "procure.h"

void port_view(App *a,int type){
    if(!port_open(a->g))return;
    Starport *p=&a->g->s.p.port;
    open_panel(a,ORBIT);a->sub=2;
    if(type<0){
        type=p->flight?p->flight-1:p->active-1;
        if(type<0)for(int j=0;j<SHIP_TYPES;j++)
            if(p->work[j]==ship_energy(a->g,j)){type=j;break;}
    }
    a->tab=bound(type,0,SHIP_TYPES-1);
}
static double completion(Game *g,int t){
    Starport *p=&g->s.p.port;
    Stack bill[4];ship_bill(g,t,bill);
    double value=.5*p->work[t]/ship_energy(g,t);
    for(int j=0;j<4;j++)value+=.125*p->cargo[t][j]/bill[j].n;
    return clamp(value,0,1);
}
static void select_ship(App *a,Rect r){
    Game *g=a->g;Canvas *c=&a->screen;Starport *p=&g->s.p.port;
    int x=r.x,y=r.y,w=r.w;
    if(button(a,(Rect){x,y,94,35},"<   Orbit",CYAN,false)){a->tab=a->sub=0;return;}
    if(button(a,(Rect){x+102,y,136,35},"Asteroid belt",CYAN,false)){crown_view(a,-1);return;}
    if(button(a,(Rect){x+246,y,120,35},"Mine fleet",GOLD,false)){open_mining_plan(a);return;}
    char buf[92];
    if(button(a,(Rect){x+374,y,w-374,35},"Worlds",GOLD,false)){dawn_view(a,a->tab);return;}
    if(key(a,SDL_SCANCODE_LEFT))a->tab=mod(a->tab-1,SHIP_TYPES);
    if(key(a,SDL_SCANCODE_RIGHT))a->tab=(a->tab+1)%SHIP_TYPES;
    int cards=bound((r.h-310)/2,54,74);
    int height=r.h-45-2*cards-61;
    int row=y+45+height+10;
    for(int t=0;t<SHIP_TYPES;t++){
        int u=x+t%2*(w+8)/2;
        Rect tile={u,row+t/2*cards,(w+8)/2-8,cards-7};
        if(click(a,tile)||key(a,SDL_SCANCODE_1+t))a->tab=t;
        Color ink=ships[t].color;
        bool here=t==a->tab;
        panel_box(c,tile,here?mix(UI_DARK,ink,36):over(a,tile)?UI_HOVER:UI_SHEET,here?ink:UI_EDGE);
        icon(c,ships[t].part[0].id,u+8,tile.y+(tile.h-30)/2,30);
        fit(c,u+45,tile.y+(tile.h-40)/2,tile.w-50,BOLD,18,here?ink:WHITE,ships[t].name);
        const char *state=p->flight==t+1?"In flight":p->active==t+1?"Active":
            p->work[t]==ship_energy(g,t)?"Ready":completion(g,t)>0?"Paused":"";
        snprintf(buf,sizeof buf,"Rank %d / 8   %s",ship_rank(g,t),state);
        fit(c,u+45,tile.y+(tile.h-40)/2+22,tile.w-50,REG,15,*state?ink:MUTED,buf);
        bar(c,(Rect){u+2,tile.y+tile.h-4,tile.w-4,2},completion(g,t),ink);
    }
    int t=a->tab;
    Rect frame={x,y+45,w,height};
    bool still=a->prefs.reduced;
    double flight=p->flight==t+1&&!still?1.-p->launch_left/(double)LAUNCH_TICKS:0.;
    draw_drydock(c,frame,t,ship_rank(g,t),ship_serial(g),still?0:a->time,completion(g,t),flight);
    border(c,x,frame.y,w,height,UI_EDGE);
    int v=y+r.h-40;
    if(button(a,(Rect){x,v,39,38},"-",WHITE,false)&&g->s.p.belt_sector> -BELT_SECTORS)g->s.p.belt_sector--;
    if(button(a,(Rect){x+w-155,v,39,38},"+",WHITE,false)&&g->s.p.belt_sector<BELT_SECTORS)g->s.p.belt_sector++;
    snprintf(buf,sizeof buf,"Sector   /   %lld",(long long)g->s.p.belt_sector);
    Rect sector={x+46,v,w-208,38};
    int queued=convoy_total(g);
    char label[30];
    if(queued)snprintf(label,sizeof label,"Queue  %d",queued);
    else snprintf(label,sizeof label,"Queue");
    if(button(a,(Rect){x+w-108,v,108,38},label,GOLD,g->s.p.convoy.running)){
        convoy_view(a,t);return;
    }
    if(over(a,(Rect){x+w-108,v,108,38}))tip(a,"Launch queue","Automate a batch of ships. Each launch spends one spare cell pack and one powered lift charge.");
    if(button(a,sector,buf,CYAN,false))g->s.p.belt_sector=0;
    if(over(a,sector))tip(a,"Mining sector","Ore from any sector counts. Use + or - to send the next crew to fresh deposits. Click here to return to zero.");
}
static void mining(App *a,int t,int j,int count){
    Game *g=a->g;int site=ships[t].site[j];
    int m=belt_mark(g,site,true);
    if(m<0){
        notice(g,GOLD,"Clear a waypoint before marking a new mine.");open_panel(a,SURVEY);return;
    }
    mine_lot(a,m,asteroids[site].ore,count);
}
static void assembly(App *a,Rect r){
    Game *g=a->g;Canvas *c=&a->screen;Starport *p=&g->s.p.port;
    int t=a->tab,x=r.x,y=r.y,w=r.w,bottom=y+r.h;
    const Ship *ship=&ships[t];Color ink=ship->color;
    Stack bill[4];ship_bill(g,t,bill);
    bool flight=p->flight==t+1,active=p->active==t+1;
    bool ready=p->work[t]>=ship_energy(g,t),assembled=ship_loaded(g,t);
    char buf[156],info[176];
    text(c,x,y+7,BOLD,16,ink,"INTERSTELLAR STARPORT");
    snprintf(buf,sizeof buf,"SHIP %03d",p->commissioned[t]+1);
    right_text(c,x+w,y+7,MONO,16,MUTED,buf);
    fit(c,x,y+35,w,BOLD,30,WHITE,ship->name);
    wrap(c,x,y+76,w,REG,17,MUTED,ship->service);
    int top=y+(r.h<550?134:146);
    int row=bound((r.h-(top-y)-145)/4,50,78);
    text(c,x,top,BOLD,15,ink,"CARGO   /   SELECT TO SUPPLY");
    right_text(c,x+w,top,BOLD,15,MUTED,"LOADED   /   TOTAL");
    for(int j=0;j<4;j++){
        Id id=bill[j].id;
        int held=p->cargo[t][j],need=bill[j].n,rem=need-held,stock=inventory(g,id);
        int more=max_i(0,rem-stock);
        int cuts=j<2?ship_unproven(g,t,j):0;
        int amount=max_i(more,cuts);
        Rect line={x,top+23+j*row,w,row-4};
        int v=line.y+(line.h-40)/2;
        bool hot=over(a,line);
        panel_box(c,line,hot?UI_HOVER:UI_DARK,hot?ink:UI_EDGE);
        icon(c,id,x+7,line.y+(line.h-32)/2,32);
        fit(c,x+48,v,w-218,BOLD,17,WHITE,name_of(id));
        snprintf(buf,sizeof buf,"%d / %d",held,need);
        right_text(c,x+w-10,v+1,MONO,15,rem?WHITE:GREEN,buf);
        if(!rem)snprintf(info,sizeof info,"Loaded");
        else if(j<2&&amount)snprintf(info,sizeof info,"%s   /   Mine %d   >",asteroids[ship->site[j]].name,amount);
        else if(!more)snprintf(info,sizeof info,"In pack   /   %d available",stock);
        else snprintf(info,sizeof info,"Prepare %d more   >",more);
        fit(c,x+48,v+21,w-58,REG,15,!rem?GREEN:amount?ink:MUTED,info);
        bar(c,(Rect){x+2,line.y+line.h-3,w-4,2},held/(float)need,ink);
        if(hot&&j<2)tip(a,asteroids[ship->site[j]].name,"%d more automatic cuts required in the belt. Each cut counts once. You have %d ore in storage. Select to review a mining order.",cuts,stock);
        if(hot&&j>=2)tip(a,"Ship components","%d stored. Prepare the remaining parts through Supplies. The dock can load them as they arrive.",stock);
        if(click(a,line)){
            if(j<2&&amount)mining(a,t,j,amount);
            else if(j>=2&&more)prepare_manifest(a,MAN_SHIP,t);
            else pick_item(a,id);
            return;
        }
    }
    int watt=ship_rate(g,t);
    double seconds=ship_energy(g,t)/(3000.*watt);
    y=top+28+row*4;
    snprintf(buf,sizeof buf,"DEPOT POWER   /   %d W MAX",watt);
    fit(c,x,y,w-117,BOLD,15,CYAN,buf);
    if(active)snprintf(buf,sizeof buf,"%d W",g->port_watts);
    else snprintf(buf,sizeof buf,"%.1f s at max",seconds);
    right_text(c,x+w,y,MONO,15,MUTED,buf);
    bar(c,(Rect){x,y+24,w,6},completion(g,t),ink);
    if(active&&!g->port_capacity)snprintf(info,sizeof info,"Connect a construction depot to a working grid.");
    else if(active&&assembled)snprintf(info,sizeof info,"Assembly   /   %.1f%%    Grid shortages slow construction.",100.*p->work[t]/ship_energy(g,t));
    else if(active)snprintf(info,sizeof info,"Loading from your pack. Pausing keeps all delivered cargo.");
    else if(flight)snprintf(info,sizeof info,"Drive committed. Service begins on arrival.");
    else if(ready)snprintf(info,sizeof info,"Construction complete. Launch to activate the service.");
    else snprintf(info,sizeof info,"Depots spend cargo from your pack. Loaded parts stay on this ship.");
    fit(c,x,y+38,w,REG,16,MUTED,info);
    if(over(a,(Rect){x,y,w,32}))tip(a,"Power from all depots","Each depot supplies up to 256 W. Orbital lifts add %d W in total, up to 8x the base rate. Freight draws 32 watt-ticks per unit. Assembly takes %.1f seconds at full power.",g->lift_watts,seconds);
    Rect run={x,bottom-44,w,44};
    if(g->s.p.convoy.running){
        snprintf(buf,sizeof buf,"Queue   /   %s",convoy_status(g));
        if(button(a,run,buf,GOLD,false))convoy_view(a,t);
    }
    else if(flight)action(a,run,"Under way",ink,false);
    else if((p->active&&!active)||p->flight){
        int other=(p->active?p->active:p->flight)-1;
        snprintf(buf,sizeof buf,"View %s",ships[other].name);
        if(button(a,run,buf,BLUE,false))a->tab=other;
    }else if(ready){
        if(action(a,run,"Launch ship",GOLD,true))ship_launch(g,t);
    }else if(active){
        if(button(a,run,"Pause shipyard",GOLD,false))ship_pause(g);
    }else if(action(a,run,completion(g,t)>0?"Resume shipyard":"Start loading",ink,true))ship_start(g,t);
}
void port_panel(App *a,Rect r){
    if(a->modal){mining_plan_panel(a,r);return;}
    int w=r.w*49/100;
    select_ship(a,(Rect){r.x,r.y,w,r.h});
    if(a->panel==ORBIT&&a->sub==2&&!a->modal)assembly(a,(Rect){r.x+w+26,r.y,r.w-w-26,r.h});
}
