#include "app.h"
#include "dawn.h"
#include "drones.h"
#include "globes.h"
#include "procure.h"

void dawn_view(App *a,int k){
    Game *g=a->g;Dawn *d=&g->s.p.dawn;
    if(g->w.terrain!=PLANET)return;
    if(k<0){
        k=land_at(g->w.seed,(Pos)a->cam.x,(Pos)a->cam.y,NULL);
        if(k<0)k=d->active-1;
        if(k<0)for(int i=0;i<LAND_COUNT;i++){
            if(dawn_open(g,i)&&!(d->restored&(1<<i))){k=i;break;}
        }
    }
    open_panel(a,ORBIT);a->sub=4;
    a->tab=bound(k,0,LAND_COUNT-1);
    a->selected=d->system;
    a->focus=!!(d->primed&(1<<a->tab));
}

static void look(App *a,int k,bool pilot){
    Game *g=a->g;Point q=land_site(g->w.seed,k,a->selected);
    if(pilot){
        if(!dawn_return(g,k,a->selected))return;
        a->cam.detached=g->s.p.sandbox;
        a->cam.x=g->s.bot.x;a->cam.y=g->s.bot.y-34;
        a->cam.zoom=bound(a->prefs.zoom,2,4);
    }else{
        focus_camera(a,q.x+24,q.y+52);
        a->cam.zoom=1;
    }
    open_panel(a,CLOSED);
}

static int next_world(Game *g,int k){
    Dawn *d=&g->s.p.dawn;
    for(int pass=0;pass<2;pass++)for(int i=1;i<=LAND_COUNT;i++){
        int n=(k+i)%LAND_COUNT;
        if(!(d->restored&(1<<n))&&(pass||dawn_open(g,n)))return n;
    }
    return k;
}
static double progress(Game *g,int k){
    Dawn *d=&g->s.p.dawn;
    if(d->restored&(1<<k))return 1;
    if(d->paid&(1<<k))return 1-.6*d->left[k]/(3000.*dawn_seconds(g,k));
    if(d->primed&(1<<k))return .3;
    return 0;
}
static void chart(App *a,Rect r){
    Game *g=a->g;Progress *p=&g->s.p;Dawn *d=&p->dawn;
    Canvas *c=&a->screen;
    int x=r.x,y=r.y,w=r.w,bottom=y+r.h;
    char buf[164];
    if(button(a,(Rect){x,y,90,34},"<   Orbit",CYAN,false)){open_panel(a,ORBIT);return;}
    if(!p->sandbox&&button(a,(Rect){x+97,y,112,34},"Starport",GOLD,false)){
        if(port_open(g))port_view(a,a->tab);else crown_view(a,-1);
        return;
    }
    if(!p->sandbox&&dawn_stars(g)&&w>=540&&button(a,(Rect){x+217,y,91,34},"Helios",GOLD,false)){
        helios_view(a,a->tab);return;
    }
    if(d->system>0){
        int step=a->in.ctrl?100:a->in.shift?10:1;
        int old=a->selected;
        if(button(a,(Rect){x+w-222,y,32,34},"-",WHITE,false))a->selected=max_i(0,old-step);
        if(button(a,(Rect){x+w-32,y,32,34},"+",WHITE,false))a->selected=min_i(d->system,old+step);
        Rect label={x+w-185,y,148,34};
        snprintf(buf,sizeof buf,"System   %d",a->selected+1);
        if(button(a,label,buf,CYAN,false))a->selected=d->system;
        if(over(a,label))tip(a,"Charted systems","Click to return to the current chart. Hold Shift to step by 10 or Ctrl to step by 100.");
        if(a->selected!=old)a->focus=!!(d->primed&(1<<a->tab));
    }else{
        snprintf(buf,sizeof buf,"SYSTEM   %02d",d->system+1);
        right_text(c,x+w,y+9,MONO,16,d->restored==DAWN_ALL?GOLD:MUTED,buf);
    }
    bool past=a->selected<d->system;
    int complete=past?DAWN_ALL:d->restored;
    int to=a->tab;
    if(key(a,SDL_SCANCODE_LEFT))to=mod(to-1,LAND_COUNT);
    if(key(a,SDL_SCANCODE_RIGHT))to=(to+1)%LAND_COUNT;
    for(int i=0;i<LAND_COUNT;i++){
        Rect tab={x+i*(w+6)/4,y+44,(w+6)/4-6,36};
        Color ink=lands[i].tint;
        if(button(a,tab,lands[i].name,ink,a->tab==i)||key(a,SDL_SCANCODE_1+i))to=i;
        if(complete&(1<<i))box(c,tab.x+4,tab.y+31,tab.w-8,2,GOLD);
        else if(d->paid&(1<<i))bar(c,(Rect){tab.x+4,tab.y+31,tab.w-8,2},progress(g,i),ink);
        if(over(a,tab))tip(a,lands[i].name,"%s",dawn_sites[i].story);
    }
    if(to!=a->tab){
        a->tab=to;a->focus=!!(d->primed&(1<<to));a->detail=0;
    }
    int k=a->tab;
    Color ink=lands[k].tint;
    Point q=land_site(g->w.seed,k,a->selected);
    bool ready=past||dawn_open(g,k),here=ready&&hypot(g->s.bot.x-q.x,g->s.bot.y-q.y)<=192;
    bool lit=complete&(1<<k);
    const DawnSite *site=&dawn_sites[k];
    int gap=r.h>=590?16:10,below=r.h>=590?207:174;
    Rect frame={x,y+90,w,r.h-90-below};
    globe_art(c,frame,k,a->selected,a->prefs.reduced?0:a->time,complete,past?1:progress(g,k));
    border(c,x,frame.y,w,frame.h,UI_EDGE);
    int counts=0;
    for(int i=0;i<LAND_COUNT;i++)counts+=!!(complete&(1<<i));
    snprintf(buf,sizeof buf,"%d / 4   LIT",counts);
    text(c,x+12,frame.y+10,MONO,15,counts==4?GOLD:WHITE,buf);
    if(!p->sandbox){
        snprintf(buf,sizeof buf,"%s   %d",ships[k].name,a->selected+1);
        right_text(c,x+w-12,frame.y+10,BOLD,15,ready?ink:GOLD,buf);
    }
    int under=frame.y+frame.h+gap;
    text(c,x,under,BOLD,23,WHITE,site->place);
    right_text(c,x+w,under+5,BOLD,15,lit?GREEN:ink,lit?"RESTORED":p->sandbox?"SANDBOX":ready?"IN RANGE":"LOCKED");
    const char *line=p->sandbox?site->story:site->reward;
    wrap(c,x,under+34,w,REG,17,MUTED,line);
    int by=bottom-42;
    if(!ready){
        if(port_open(g))snprintf(buf,sizeof buf,"Launch %s %d to reach %s.",ships[k].name,d->system+1,lands[k].name);
        else snprintf(buf,sizeof buf,"Complete the Crown to open the Starport.");
    }else if(here){
        snprintf(buf,sizeof buf,"At the landing pad   /   %s",nurseries[k].name);
    }else{
        snprintf(buf,sizeof buf,"Landing   /   X %lld     Y %lld",(long long)q.x,(long long)q.y);
    }
    fit(c,x,by-29,w,BOLD,16,ready?ink:GOLD,buf);
    Rect left={x,by,(w-9)/2,42},right={x+(w+9)/2,by,w-(w+9)/2,42};
    if(!ready){
        if(button(a,left,"Asteroid belt",CYAN,false)){crown_view(a,-1);return;}
        if(action(a,right,port_open(g)?"Build ship":"View Crown",GOLD,true)){
            if(port_open(g))port_view(a,k);else crown_view(a,-1);
        }
        return;
    }
    if(button(a,left,"Survey world",ink,false)){look(a,k,false);return;}
    if(here){
        if(button(a,right,"View habitat",ink,false)){
            focus_camera(a,q.x+74,q.y-52);a->cam.zoom=bound(a->screen.h/150,3,6);
            open_panel(a,CLOSED);
        }
        return;
    }
    if(!p->sandbox&&p->transport_cooldown)snprintf(buf,sizeof buf,"Charging   /   %d s",(p->transport_cooldown+29)/30);
    else snprintf(buf,sizeof buf,"%s",p->sandbox?"Land here":p->fold_charge?"Jump   /   charged":"Jump   /   1 pack");
    bool fuel=p->sandbox||p->fold_charge||inventory(g,P_BATTERY);
    if(action(a,right,buf,ink,p->sandbox||(!p->transport_cooldown&&fuel)))look(a,k,true);
    if(over(a,right)&&!fuel)tip(a,"Fold drive","Make a cell pack before the trip. The return to the Hub costs time only.");
}

// A magnified view into the actual chamber. Restrict it to the current
// landing site so an unopened chart cannot wake or evolve a distant planet.
static void microscope(App *a,Rect r,int k,Point q,bool near){
    Canvas *c=&a->screen;
    Color ink=lands[k].tint;
    panel_box(c,r,0x060f1e,UI_EDGE);
    int zoom=bound(min_i((r.w-8)/112,(r.h-8)/112),1,3);
    int cx=r.x+r.w/2,cy=r.y+r.h/2;
    glow(c,cx,cy,r.h/2,ink,24);
    if(!near){
        for(int i=0;i<3;i++)ring(c,cx,cy,16+i*16,mix(UI_DARK,ink,80-i*19));
        icon(c,nurseries[k].target[0].id,cx-18,cy-18,36);
        return;
    }
    World *w=&a->g->w;
    for(int j=-56;j<56;j++)for(int i=-56;i<56;i++){
        Cell m=read_cell(w,q.x+84+i,q.y-61+j);
        if(!m.id)continue;
        Color color=mat[m.id].color;
        if(m.t>320)color=mix(color,0xffb563,118);
        box(c,cx+i*zoom,cy+j*zoom,zoom,zoom,color);
    }
    if(over(a,r)){
        int i=(a->in.mx-cx+56*zoom)/zoom-56,j=(a->in.my-cy+56*zoom)/zoom-56;
        if(abs(i)<56&&abs(j)<56){
            Cell m=read_cell(w,q.x+84+i,q.y-61+j);
            if(m.id)tip(a,name_of(m.id),"Temperature   %d C",m.t);
        }
    }
}
static void habitat(App *a,Rect r){
    Game *g=a->g;Progress *p=&g->s.p;
    int k=a->tab,x=r.x,y=r.y,w=r.w,bottom=y+r.h;
    Point q=land_site(g->w.seed,k,p->dawn.system);
    const Nursery *n=&nurseries[k];
    bool near=dawn_near(g,k),primed=p->dawn.primed&(1<<k),creative=p->sandbox;
    Canvas *c=&a->screen;Color ink=lands[k].tint;
    char buf[156];
    int count[2]={0};
    bool done=near&&nursery_sample(g,k,q,count);
    int row=bound((r.h-270)/3,46,63);
    int fy=bottom-56-row*3;
    int height=fy-y-54,side=min_i(w/2,height);
    microscope(a,(Rect){x,y,side,height},k,q,near);
    int tx=x+side+15,tw=w-side-15;
    fit(c,tx,y+1,tw,BOLD,24,WHITE,n->name);
    int lines=n->target[1].id?2:1;
    for(int i=0;i<lines;i++){
        Stack s=n->target[i];
        int by=y+36+35*i;
        fit(c,tx,by,tw-92,BOLD,16,ink,name_of(s.id));
        snprintf(buf,sizeof buf,"%d / %d",count[i],s.n);
        right_text(c,x+w,by,MONO,15,count[i]>=s.n?GREEN:WHITE,buf);
        bar(c,(Rect){tx,by+22,tw,5},count[i]/(float)s.n,ink);
    }
    const char *status=primed?"Sample recorded":!dawn_open(g,k)?"Ship required":!near?"Land to use the chamber":
        done?"Target reached":a->paused?"Paused   /   P to run":"Live sample";
    fit(c,tx,y+height-28,tw,BOLD,16,primed||done?GREEN:near?GOLD:MUTED,status);
    wrap(c,x,y+height+9,w,REG,17,WHITE,n->hint);
    int feeds=n->feed[2].n?3:2;
    for(int i=0;i<feeds;i++){
        Stack s=n->feed[i];
        Rect line={x,fy+row*i,w,row-5};
        Rect open={x,line.y,w-110,line.h},feed={x+w-104,line.y,104,line.h};
        int have=inventory(g,s.id);
        bool ok=creative||have>=s.n;
        panel_box(c,open,over(a,open)?UI_HOVER:UI_SHEET,UI_EDGE);
        int mid=line.y+line.h/2;
        textf(c,x+9,mid-9,MONO,15,ink,"%d",i+1);
        icon(c,s.id,x+28,mid-14,28);
        fit(c,x+63,mid-11,w-277,BOLD,17,WHITE,name_of(s.id));
        if(creative)snprintf(buf,sizeof buf,"%d",s.n);
        else snprintf(buf,sizeof buf,"%d / %d",have,s.n);
        right_text(c,open.x+open.w-9,mid-10,MONO,15,ok?GREEN:GOLD,buf);
        if(click(a,open)){
            if(creative)select_tool(a,PAINT,s.id);else pick_item(a,s.id);
            return;
        }
        if(over(a,open))tip(a,name_of(s.id),creative?"Select the brush to add this material yourself.":"Stock and cost for one pour. Click to view recipes and sources.");
        snprintf(buf,sizeof buf,"Add %d",s.n);
        if(action(a,feed,buf,ink,near&&!primed&&ok)){
            const char *reason=dawn_feed(g,k,i);
            if(reason)notice(g,GOLD,"%s",reason);
            else notice(g,ink,"Added %d %s",s.n,name_of(s.id));
        }
        if(over(a,feed)&&!near)tip(a,"Local feed","Stand within 192 cells of the landing pad.");
    }
    if(feeds==2){
        const char *tiptext=k==NIX?"Look for paired crystals in all eight cups.":"Give the saplings a few seconds to fill the canopy.";
        fit(c,x,fy+2*row+9,w,REG,16,MUTED,tiptext);
    }
    Rect left={x,bottom-42,(w-9)/2,42},right={x+(w+9)/2,bottom-42,w-(w+9)/2,42};
    if(primed){
        if(action(a,(Rect){x,bottom-42,w,42},"Review colony   >",ink,true))a->focus=1;
        return;
    }
    if(button(a,left,"Flush & repair",MUTED,false)){
        if(!near){notice(g,GOLD,"Land first. The robot must be near the habitat.");return;}
        a->qty=nursery_glass(g,k,q);
        if(a->qty<0)notice(g,GOLD,"Move the robot and machines clear of the chamber.");
        else a->modal=1;
        return;
    }
    if(creative){
        if(button(a,right,"Matter lab",CYAN,false))open_panel(a,PALETTE);
    }else if(action(a,right,"Prepare feeds",ink,dawn_open(g,k)))prepare_manifest(a,MAN_HABITAT,k);
}

static void send_mine(App *a,int k,int need){
    Game *g=a->g;
    Point q=land_site(g->w.seed,k,a->selected);
    int m=guide_mine(g,q,lands[k].ore,true);
    if(m<0){
        notice(g,GOLD,"Free an idle mining pin in Survey.");open_panel(a,SURVEY);
        return;
    }
    mine_lot(a,m,lands[k].ore,need);
    if(!g->s.p.wings[m].drones){
        int n=min_i(inventory(g,P_DRONE),min_i(wing_limit(g),need));
        a->recipe=bound(n,1,256);
    }
}
static void restored(App *a,Rect r,int k){
    Game *g=a->g;Dawn *d=&g->s.p.dawn;Canvas *c=&a->screen;
    Color ink=lands[k].tint;
    int x=r.x,y=r.y,w=r.w,bottom=y+r.h;
    bool all=d->restored==DAWN_ALL;
    text(c,x,y+5,BOLD,16,all?GOLD:ink,all?"ALL FOUR SIGNALS RECEIVED":"SIGNAL RECEIVED");
    text(c,x,y+31,BOLD,28,WHITE,all?"A second dawn":nurseries[k].name);
    const char *outcome[]={
        "The glass coral catches the carrier's signal. Every freight terminal answers at once.",
        "The clock starts. A lattice of stars connects the miners to their next vein.",
        "The trees set down roots. Inside the bark, a new fold gate opens.",
        "Current passes through the bronze. The dark ring around the caldera starts to turn."
    };
    int dy=wrap(c,x,y+73,w,REG,18,MUTED,all?
        "The four worlds turn toward Nacre. Return home to see the new star above the Hub.":outcome[k]);
    int top=y+dy+94,row=bound((bottom-top-101)/4,41,64);
    for(int n=0;n<LAND_COUNT;n++){
        bool lit=d->restored&(1<<n);
        Rect line={x,top+n*row,w,row-5};
        panel_box(c,line,over(a,line)?UI_HOVER:UI_SHEET,lit?mix(UI_EDGE,lands[n].tint,95):UI_EDGE);
        int cy=line.y+line.h/2;
        icon(c,nurseries[n].target[0].id,x+7,cy-14,28);
        text(c,x+45,cy-11,BOLD,18,lands[n].tint,lands[n].name);
        const char *reward[]={"Freight","Drone drives","Suit & fold drive","Crew size"};
        right_text(c,x+w-11,cy-10,REG,16,lit?GREEN:MUTED,lit?reward[n]:dawn_open(g,n)?"Available   >":"Ship required   >");
        if(click(a,line)){dawn_view(a,n);return;}
        if(over(a,line))tip(a,lands[n].name,"%s",dawn_sites[n].reward);
    }
    char buf[124];
    if(all)snprintf(buf,sizeof buf,"%d %s lit   /   Solar output %.2f%%",dawn_stars(g),
        dawn_stars(g)==1?"star":"stars",100*dawn_solar(g));
    else snprintf(buf,sizeof buf,"Light all four worlds to increase solar output.");
    fit(c,x,bottom-81,w,BOLD,17,all?GOLD:WHITE,buf);
    if(all){
        int half=(w-8)/2;
        if(button(a,(Rect){x,bottom-42,half,42},"Return home",CYAN,false)){
            if(travel(g,38,0)){
                a->cam.detached=false;a->cam.x=g->s.bot.x;a->cam.y=g->s.bot.y-19;
                open_panel(a,CLOSED);
            }
            return;
        }
        if(action(a,(Rect){x+half+8,bottom-42,w-half-8,42},"Next system",GOLD,d->system<DAWN_LIMIT-1))a->modal=2;
    }else if(action(a,(Rect){x,bottom-42,w,42},"Next world   >",ink,true))dawn_view(a,next_world(g,k));
}
static void colony(App *a,Rect r){
    Game *g=a->g;Canvas *c=&a->screen;Dawn *d=&g->s.p.dawn;
    int k=a->tab,bit=1<<k,x=r.x,y=r.y,w=r.w,bottom=y+r.h;
    if(d->restored&bit){restored(a,r,k);return;}
    bool open=dawn_open(g,k),paid=d->paid&bit,live=d->active==k+1;
    Color ink=lands[k].tint;
    char buf[180];
    Stack bill[4];dawn_bill(g,k,bill);
    int proof=d->cuts[k]<(uint64_t)bill[0].n?(int)d->cuts[k]:bill[0].n;
    int need=paid?0:bill[0].n-min_i(proof,inventory(g,bill[0].id));
    text(c,x,y+6,BOLD,16,ink,paid?"CARGO DELIVERED":"RESTORATION CARGO");
    right_text(c,x+w,y+6,MONO,15,MUTED,paid?"COMMITTED":"PACK   /   COST");
    int row=bound((r.h-261)/4,42,66);
    int top=y+35;
    for(int i=0;i<4;i++){
        Stack s=bill[i];int have=inventory(g,s.id);
        Rect item={x,top+i*row,w,row-4};
        int cy=item.y+item.h/2;
        panel_box(c,item,over(a,item)?UI_HOVER:UI_SHEET,UI_EDGE);
        icon(c,s.id,x+8,cy-14,28);
        fit(c,x+46,cy-11,w-213,BOLD,17,WHITE,name_of(s.id));
        if(paid)snprintf(buf,sizeof buf,"%d paid",s.n);
        else snprintf(buf,sizeof buf,"%d / %d",have,s.n);
        right_text(c,x+w-12,cy-10,MONO,15,paid||have>=s.n?GREEN:GOLD,buf);
        if(over(a,item))tip(a,name_of(s.id),!i?
            "Each mine cut on this world can count once. Ore in storage is a separate cost. Click to review the crew.":
            "Select to show how to make this component. Prepare parts orders every missing stack.");
        if(click(a,item)){
            if(!i&&open&&need)send_mine(a,k,need);
            else pick_item(a,s.id);
            return;
        }
    }
    int mid=top+4*row+6;
    if(paid)snprintf(buf,sizeof buf,"All %d cuts spent. Pausing keeps your progress.",bill[0].n);
    else snprintf(buf,sizeof buf,"Bore and drone cuts    %d / %d",proof,bill[0].n);
    fit(c,x,mid,w,BOLD,16,paid||proof==bill[0].n?GREEN:MUTED,buf);
    bar(c,(Rect){x,mid+23,w,4},paid?1:proof/(float)bill[0].n,ink);
    int bh=bound(bottom-mid-151,32,42),col=(w-14)/3;
    Rect drill={x,mid+37,col,bh},parts={x+col+7,mid+37,col,bh},outpost={x+2*col+14,mid+37,w-2*col-14,bh};
    if(action(a,drill,"Mine ore",ink,open&&need>0)){send_mine(a,k,need);return;}
    if(action(a,parts,"Prepare parts",ink,open&&!paid)){prepare_manifest(a,MAN_DAWN,k);return;}
    if(button(a,outpost,"Outpost",GOLD,false)){
        if(open)open_land_outpost(a,k);
        else notice(g,GOLD,"Commission the matching ship first.");
        return;
    }
    if(over(a,outpost))tip(a,"Deploy power and storage","Review a paid solar or fusion installation at this landing. You can also build by hand.");
    int station=live?g->dawn_depot:dawn_depot(g,k);
    int charge=dawn_watts(g,k),sec=dawn_seconds(g,k);
    int fraction=0;
    if(station>=0&&station<g->s.used){
        Building *b=&g->s.buildings[station];
        fraction=b->network?b->fraction:0;
    }
    int grid=bottom-119;
    snprintf(buf,sizeof buf,"Depot   /   %d W    %d s",charge,sec);
    fit(c,x,grid,w-140,BOLD,16,WHITE,buf);
    if(station<0)snprintf(buf,sizeof buf,"No depot");
    else if(paid)snprintf(buf,sizeof buf,"%.1f s left",d->left[k]/3000.);
    else snprintf(buf,sizeof buf,"Grid   %d%%",fraction);
    right_text(c,x+w,grid,MONO,15,fraction?CYAN:GOLD,buf);
    bar(c,(Rect){x,grid+24,w,5},paid?1-d->left[k]/(3000.*sec):0,ink);
    const char *why=dawn_block(g,k);
    if(live)snprintf(buf,sizeof buf,"%s",station<0?"Restore a local depot to resume.":!fraction?"Waiting for local power.":fraction<100?"Low power. Work continues at reduced speed.":"Restoring the world. You can leave the site.");
    else snprintf(buf,sizeof buf,"%s",why?why:paid?"Cargo committed. Resume at no further material cost.":"Deliver the four stacks and draw power from this depot.");
    fit(c,x,grid+37,w,REG,16,why&&!live?GOLD:MUTED,buf);
    Rect submit={x,bottom-42,w,42};
    if(live){
        if(button(a,submit,"Pause restoration",GOLD,false))dawn_pause(g);
    }else if(d->active){
        snprintf(buf,sizeof buf,"View %s   >",lands[d->active-1].name);
        if(button(a,submit,buf,CYAN,false))dawn_view(a,d->active-1);
    }else if(!(d->primed&bit)){
        if(button(a,submit,"Open habitat",ink,false))a->focus=0;
    }else if(action(a,submit,paid?"Resume restoration":"Deliver cargo & start",ink,!why))dawn_start(g,k);
}
static void confirmation(App *a,Rect r){
    Canvas *c=&a->screen;Game *g=a->g;
    int k=a->tab;
    bool next=a->modal==2,creative=g->s.p.sandbox;
    Point q=land_site(g->w.seed,k,g->s.p.dawn.system);
    int w=min_i(r.w,594),h=252,x=r.x+(r.w-w)/2,y=r.y+(r.h-h)/2;
    shade(c,r.x,r.y,r.w,r.h,UI_DARK,196);
    panel_box(c,(Rect){x,y,w,h},UI_SHEET,GOLD);
    text(c,x+21,y+19,BOLD,25,WHITE,next?"Chart another system?":"Flush the chamber?");
    char buf[236];
    if(next){
        snprintf(buf,sizeof buf,"All upgrades and mines stay online. The chart moves to system %d. Each destination needs ship number %d of its class. You can return to earlier systems from the chart.",g->s.p.dawn.system+2,g->s.p.dawn.system+2);
    }else snprintf(buf,sizeof buf,"This clears the bowls, trees and feed paths. Materials inside will be lost. Missing walls will be replaced with ordinary glass.");
    wrap(c,x+21,y+62,w-42,REG,18,MUTED,buf);
    bool ok=true;
    if(next)snprintf(buf,sizeof buf,"Unused mine cuts carry over. Cargo and experiments reset.");
    else if(creative)snprintf(buf,sizeof buf,"Sandbox   /   no charge");
    else{
        snprintf(buf,sizeof buf,"Cost   /   1 cell pack    %d glass",a->qty);
        ok=inventory(g,P_BATTERY)>=1&&inventory(g,M_GLASS)>=a->qty;
    }
    fit(c,x+21,y+150,w-42,BOLD,17,ok?GOLD:RED,buf);
    if(button(a,(Rect){x+20,y+h-63,160,42},"Cancel",MUTED,false)){a->modal=0;return;}
    if(action(a,(Rect){x+192,y+h-63,w-212,42},next?"Chart next system":"Flush & repair",GOLD,ok)){
        if(next){
            if(dawn_next(g))dawn_view(a,0);
        }else if(dawn_near(g,k)){
            const char *why=nursery_rebuild(g,k,q,a->qty);
            notice(g,why?GOLD:CYAN,"%s",why?why:"Chamber flushed. Ready for a new sample.");
        }
        a->modal=0;
    }
}
// A completed chart is a permanent route. Returning costs fold charge,
// but does not occupy one of the twelve mining waypoints.
static void history(App *a,Rect r){
    Game *g=a->g;Canvas *c=&a->screen;
    int k=a->tab,x=r.x,y=r.y,w=r.w,bottom=y+r.h;
    Color ink=lands[k].tint;
    textf(c,x,y+5,BOLD,16,GOLD,"SYSTEM %d   /   RESTORED",a->selected+1);
    text(c,x,y+34,BOLD,31,WHITE,lands[k].name);
    wrap(c,x,y+86,w,REG,18,MUTED,"The landing route is still open. Your machines keep working here while you visit other systems. Each fresh cut counts toward the next delivery.");
    int top=y+176,row=bound((r.h-281)/4,47,78);
    for(int i=0;i<LAND_COUNT;i++){
        Point q=land_site(g->w.seed,i,a->selected);
        int sites=0,depots=0,crews=0;
        for(int j=0;j<g->s.used;j++){
            Building *b=&g->s.buildings[j];
            if(!b->kind||b->ghost||llabs(b->x+8-q.x)>=LAND_RADIUS||
               b->y+8-q.y< -LAND_UP||b->y+8-q.y>=LAND_DOWN)continue;
            sites++;if(b->kind==B_DEPOT)depots++;
        }
        for(int j=0;j<MAX_MARKS;j++){
            Mark m=g->s.marks[j];
            if(m.active&&llabs(m.x-q.x)<LAND_RADIUS&&llabs(m.y-q.y)<LAND_UP)
                crews+=g->s.p.wings[j].drones;
        }
        Rect line={x,top+i*row,w,row-5};
        panel_box(c,line,over(a,line)?UI_HOVER:UI_SHEET,i==k?lands[i].tint:UI_EDGE);
        int cy=line.y+line.h/2;
        icon(c,lands[i].ore,x+10,cy-15,30);
        text(c,x+50,cy-11,BOLD,18,lands[i].tint,lands[i].name);
        char buf[132];
        snprintf(buf,sizeof buf,"%d sites    %d depots    %d drones",sites,depots,crews);
        right_text(c,x+w-14,cy-10,MONO,14,WHITE,buf);
        if(click(a,line))a->tab=i;
    }
    Stack bill[4];dawn_bill(g,k,bill);
    int need=max_i(0,bill[0].n-(int)fmin(g->s.p.dawn.cuts[k],inventory(g,bill[0].id)));
    char msg[128];
    snprintf(msg,sizeof msg,"%s   /   %d more for system %d",name_of(bill[0].id),need,g->s.p.dawn.system+1);
    fit(c,x,bottom-82,w,BOLD,17,ink,msg);
    if(action(a,(Rect){x,bottom-42,w/2-4,42},"Mine ore",ink,need>0))send_mine(a,k,need);
    if(button(a,(Rect){x+w/2+4,bottom-42,w/2-4,42},"Current system",CYAN,false))dawn_view(a,k);
}
void dawn_panel(App *a,Rect r){
    if(a->modal){confirmation(a,r);return;}
    int left=r.w*48/100;
    chart(a,(Rect){r.x,r.y,left,r.h});
    if(a->panel!=ORBIT||a->sub!=4||a->modal)return;
    int x=r.x+left+25,w=r.w-left-25,k=a->tab;
    if(a->selected<a->g->s.p.dawn.system){
        history(a,(Rect){x,r.y,w,r.h});return;
    }
    bool creative=a->g->s.p.sandbox;
    int mid=(w-8)/2;
    if(button(a,(Rect){x,r.y,creative?w:mid,35},"Habitat",lands[k].tint,!a->focus))a->focus=0;
    if(!creative&&button(a,(Rect){x+mid+8,r.y,w-mid-8,35},"Colony",lands[k].tint,a->focus))a->focus=1;
    Rect body={x,r.y+50,w,r.h-50};
    if(a->focus&&!creative)colony(a,body);else habitat(a,body);
}
