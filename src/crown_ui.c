#include "app.h"
#include "procure.h"
#include "port.h"
#include "crown.h"
#include "drones.h"
#include <inttypes.h>

void crown_view(App *a,int section){
    Progress *p=&a->g->s.p;
    open_panel(a,ORBIT);a->sub=1;
    if(section>=0&&section<BELT_COUNT)p->belt_target=section;
    else if(p->crown_project){
        p->belt_target=p->crown_project-1;
        p->belt_sector=p->crown_sector;
    }
}
static void take_view(App *a,int i,bool travel_now){
    Game *g=a->g;
    if(!belt_unlocked(g))return;
    Point q=belt_site(g->w.seed,i,g->s.p.belt_sector);
    if(travel_now){
        if(!belt_land(g,i))return;
        a->cam.detached=g->s.p.sandbox;
        a->cam.x=g->s.bot.x;a->cam.y=g->s.bot.y-25;
        a->cam.zoom=bound(a->prefs.zoom,2,5);
    }else{
        focus_camera(a,q.x,q.y+148);a->cam.zoom=1;
    }
    open_panel(a,CLOSED);
}
static void next_sector(App *a,int dir){
    Progress *p=&a->g->s.p;
    int amount=a->in.shift?10:1;
    Pos sector=p->belt_sector+amount*dir;
    if(!dir)sector=0;
    p->belt_sector=sector< -BELT_SECTORS?-BELT_SECTORS:sector>BELT_SECTORS?BELT_SECTORS:sector;
}
static void belt_nav(App *a,Rect r){
    Game *g=a->g;Progress *p=&g->s.p;
    int x=r.x,y=r.y,w=r.w;
    if(button(a,(Rect){x,y,121,35},"<   Shipyard",CYAN,false)){
        a->sub=0;return;
    }
    int sx=x+w-292;
    if(button(a,(Rect){sx,y,39,35},"-",WHITE,false))next_sector(a,-1);
    if(button(a,(Rect){sx+253,y,39,35},"+",WHITE,false))next_sector(a,1);
    char sector[52];
    snprintf(sector,sizeof sector,"Sector  %" PRId64,p->belt_sector);
    Rect zero={sx+45,y,202,35};
    if(button(a,zero,sector,MUTED,false))next_sector(a,0);
    if(over(a,(Rect){sx,y,292,35}))tip(a,"Asteroid belt","Each sector has fresh veins. Click the sector number to return to zero. Hold Shift to skip ten sectors.");
}
static void choose_site(App *a,Rect r){
    Game *g=a->g;Progress *p=&g->s.p;Canvas *c=&a->screen;
    if(key(a,SDL_SCANCODE_LEFT))p->belt_target=mod(p->belt_target-1,BELT_COUNT);
    if(key(a,SDL_SCANCODE_RIGHT))p->belt_target=(p->belt_target+1)%BELT_COUNT;
    for(int i=0;i<BELT_COUNT;i++){
        int x=r.x+(i%4)*(r.w+5)/4,y=r.y+(i/4)*(r.h+5)/2;
        Rect tile={x,y,r.x+(i%4+1)*(r.w+5)/4-x-5,(r.h-5)/2};
        if(click(a,tile)||key(a,SDL_SCANCODE_1+i))p->belt_target=i;
        Color col=asteroids[i].tint;
        bool sel=i==p->belt_target,done=installed(g,i);
        panel_box(c,tile,sel?mix(UI_DARK,col,46):over(a,tile)?UI_HOVER:UI_SHEET,sel?col:UI_EDGE);
        int h=tile.h;
        icon(c,asteroids[i].ore,x+6,y+(h-25)/2,25);
        fit(c,x+35,y+(h-18)/2,tile.w-40,BOLD,16,sel?col:WHITE,asteroids[i].name);
        if(done||p->crown_project==i+1)box(c,x+6,y+h-4,tile.w-12,2,done?GREEN:GOLD);
        if(over(a,tile))tip(a,asteroids[i].name,"%s and %s. %s",name_of(asteroids[i].ore),name_of(asteroids[i].secondary),crown[i].feature);
    }
}
static void itinerary(App *a,Rect r){
    Game *g=a->g;Progress *p=&g->s.p;Canvas *c=&a->screen;
    bool open=belt_unlocked(g);
    int i=p->belt_target;
    Point q=belt_site(g->w.seed,i,p->belt_sector);
    int x=r.x,y=r.y,w=r.w;
    char s[128];
    snprintf(s,sizeof s,"%" PRId64 ", %" PRId64,q.x,q.y);
    int max_ore=w-width(MONO,15,s)-10;
    fit(c,x,y,max_ore,BOLD,17,asteroids[i].tint,crown[i].feature);
    right_text(c,x+w,y+1,MONO,15,MUTED,s);
    y+=31;
    if(!open){
        const char *label=g->w.terrain!=PLANET?"Start a planet world to visit this mine":
            p->won?"Launch your first satellite in the shipyard":"Finish the Hub and launch one satellite";
        if(button(a,(Rect){x,y,w,41},label,GOLD,false)){
            if(g->w.terrain!=PLANET)return;
            if(p->won)a->sub=0;else open_panel(a,GUIDE);
        }
        return;
    }
    bool ready=!p->transport_cooldown||p->sandbox;
    bool fueled=p->sandbox||p->fold_charge||inventory(g,P_BATTERY);
    if(!ready)snprintf(s,sizeof s,"Drive   %d s",(p->transport_cooldown+29)/30);
    else snprintf(s,sizeof s,"%s",p->sandbox?"Land here":p->fold_charge?"Jump   /   Charged":"Jump   /   1 pack");
    int button_w=(w-12)/3;
    Rect view={x,y,button_w,41},crew={x+button_w+6,y,button_w,41},go={x+2*button_w+12,y,w-2*button_w-12,41};
    if(button(a,view,"View mine",CYAN,false)){take_view(a,i,false);return;}
    if(over(a,view))tip(a,"Live survey","View this deposit at full scale. Move to return to the robot.");
    if(p->sandbox){
        if(button(a,crew,"Mark site",CYAN,false)){
            int m=belt_mark(g,i,true);
            if(m<0)notice(g,GOLD,"Free a waypoint in Survey first");
            else notice(g,CYAN,"Saved in waypoint %d",m+1);
        }
    }else{
        if(button(a,crew,belt_mark(g,i,false)<0?"Mark + drones":"Drones",CYAN,false)){
            int m=belt_mark(g,i,true);
            if(m>=0){
                int target=crown[i].ore;
                int shortage=target-inventory(g,asteroids[i].ore);
                int cuts=p->belt_ore[i]<(uint64_t)target?target-(int)p->belt_ore[i]:0;
                int lot=max_i(cuts,shortage);
                mine_lot(a,m,asteroids[i].ore,lot>0&&!installed(g,i)?lot:512);
            }
            else {notice(g,GOLD,"Free a waypoint to add this region");open_panel(a,SURVEY);}
            return;
        }
        if(over(a,crew))tip(a,"Mining crew","Set up a batch of %s for this section. Review the crew and quota before deploying. Depot range is %d cells.",name_of(asteroids[i].ore),wing_reach(g));
    }
    if(action(a,go,s,GOLD,ready&&fueled)){take_view(a,i,true);return;}
    if(over(a,go))tip(a,"Travel to the shelf",p->sandbox?"Move to the landing shelf.":"Pay the normal fold fare. Home returns to the Hub after the drive recharges.");
}
static void status_row(App *a,Rect r,const char *title,const char *value,Color col){
    Canvas *c=&a->screen;
    int y=r.y+(r.h-17)/2;
    box(c,r.x,r.y,r.w,1,0x2c3d50);
    fit(c,r.x+8,y,r.w-20-width(BOLD,17,value),REG,17,WHITE,title);
    right_text(c,r.x+r.w-8,y,BOLD,17,col,value);
}
static void payload(App *a,Rect r){
    Game *g=a->g;Progress *p=&g->s.p;Canvas *c=&a->screen;
    int i=p->belt_target,n=crown_count(g),current=p->crown_project-1;
    bool done=installed(g,i),active=current==i;
    const Crown *s=&crown[i];Color col=asteroids[i].tint;
    int x=r.x,y=r.y,w=r.w,bottom=r.y+r.h;
    text(c,x,y+6,BOLD,16,col,n==8?"THE CROWN   /   ONLINE":"THE CROWN   /   ORBITAL RING");
    for(int k=0;k<BELT_COUNT;k++){
        int u=x+w-117+k*15;
        bool in_use=k==current;
        box(c,u,y+7,12,16,installed(g,k)?asteroids[k].tint:in_use?GOLD:UI_EDGE);
        if(k==i)border(c,u-2,y+5,16,20,WHITE);
    }
    y+=41;
    fit(c,x,y,w,BOLD,29,WHITE,s->name);y+=42;
    int font=18;
    while(font>15&&wrap(NULL,0,0,w,REG,font,WHITE,s->benefit)>68)font--;
    wrap(c,x,y,w,REG,font,MUTED,s->benefit);
    y=r.y+(r.h<560?143:163);
    int row=bound((r.h-(y-r.y)-123)/7,29,46);
    char buf[116],title[92];
    snprintf(buf,sizeof buf,"%d / %d",satellites(g),s->modules);
    status_row(a,(Rect){x,y,w,row},"Satellites in orbit",buf,satellites(g)>=s->modules?GREEN:GOLD);y+=row;
    snprintf(title,sizeof title,"Automatic cuts   /   %s",name_of(asteroids[i].ore));
    snprintf(buf,sizeof buf,"%" PRIu64 " / %d",p->belt_ore[i],s->ore);
    Rect mined_row={x,y,w,row};
    status_row(a,mined_row,title,buf,p->belt_ore[i]>=(uint64_t)s->ore?GREEN:GOLD);y+=row;
    if(over(a,mined_row))tip(a,"Industrial extraction","Bores and mining drones count at every %s deposit in the belt. Hand mining does not count. Keep the raw ore for shipment.",asteroids[i].name);
    Pos sector=active?p->crown_sector:p->belt_sector;
    int dock=crown_depot(g,i,sector);
    if(active&&g->crown_depot>=0&&g->crown_depot<g->s.used)dock=g->crown_depot;
    int power=dock<0?0:g->s.buildings[dock].fraction;
    snprintf(buf,sizeof buf,"%s",dock<0?"Build here":!power?"No power":"Connected");
    if(power)snprintf(buf,sizeof buf,"Grid %d   /   %d%%",g->s.buildings[dock].network,power);
    snprintf(title,sizeof title,"Depot in sector %" PRId64 "   /   +%d W",sector,s->watts);
    Rect grid={x,y,w,row};
    status_row(a,grid,title,done?"Complete":buf,done||power?GREEN:GOLD);y+=row;
    if(over(a,grid))tip(a,"Construction depot","Build on this body. The local power grid must supply the depot and the ring. A shortage slows construction.");
    if(!done&&click(a,grid)){
        if(dock<0)pick_building(a,B_DEPOT);
        else{open_panel(a,STATION);a->selected=dock;}
        return;
    }
    y+=11;
    text(c,x,y,BOLD,15,col,active||done?"CARGO SENT":"PAYLOAD");
    right_text(c,x+w,y,BOLD,15,MUTED,active||done?"PAID":"HELD / NEEDED");y+=22;
    Stack bill[4];crown_bill(i,bill);
    for(int j=0;j<4;j++){
        if(done||active){
            icon(c,bill[j].id,x+4,y+(row-24)/2,24);
            text(c,x+36,y+(row-18)/2,REG,17,WHITE,name_of(bill[j].id));
            snprintf(buf,sizeof buf,"%d",bill[j].n);right_text(c,x+w-8,y+(row-18)/2,BOLD,17,GREEN,buf);
        }else stack_row(a,(Rect){x,y,w,row},bill[j],true);
        if(a->panel!=ORBIT)return;
        y+=row;
    }
    Rect send={x,bottom-44,w,44};
    if(active){
        double left=p->crown_left/3000.;
        bar(c,(Rect){x,bottom-56,w,5},1-(float)left/s->seconds,col);
        if(!power)snprintf(buf,sizeof buf,"%s",dock<0?"Build another depot at this mine":"The grid needs power");
        else snprintf(buf,sizeof buf,"Installing   /   %.1f s left at %d%%",left*100/power,power);
        if(button(a,send,buf,col,true))p->belt_sector=p->crown_sector;
    }else if(done){
        if(n==8){
            Rect dock={send.x+send.w/2+4,send.y,send.w-send.w/2-4,send.h};
            send.w=send.w/2-4;
            if(button(a,dock,"Starport   >",GOLD,true)){port_view(a,-1);return;}
            if(button(a,send,"View ring",GREEN,true)){
                Point q=belt_site(g->w.seed,i,p->belt_sector);focus_camera(a,q.x,q.y-357);
                a->cam.zoom=1;open_panel(a,CLOSED);
            }
        }else action(a,send,"Section online",GREEN,false);
    }else if(current>=0){
        snprintf(buf,sizeof buf,"Building %s   /   View",crown[current].name);
        if(button(a,send,buf,CYAN,false))crown_view(a,-1);
    }else{
        const char *reason=crown_block(g,i);
        if(reason&&!p->sandbox&&belt_unlocked(g)&&!afford(g,bill,4,1)){
            Rect prep={send.x,send.y,138,send.h};
            if(button(a,prep,"Prepare cargo",CYAN,false)){prepare_manifest(a,MAN_CROWN,i);return;}
            send.x+=145;send.w-=145;
        }
        snprintf(buf,sizeof buf,"Ship cargo   /   %d s at %d W",s->seconds,s->watts);
        if(action(a,send,reason?reason:buf,GOLD,!reason))crown_start(g,i);
        if(over(a,send))tip(a,"Build the ring","Consume the four payload stacks and draw %d W at this mine for %d seconds. A disconnected depot pauses the clock.",s->watts,s->seconds);
    }
}
void crown_panel(App *a,Rect r){
    Progress *p=&a->g->s.p;Canvas *c=&a->screen;
    int w=r.w*50/100,x=r.x,y=r.y;
    belt_nav(a,(Rect){x,y,w,36});if(!a->sub)return;
    int slots=bound((r.h-270)/2,91,109);
    int image_height=r.h-slots-143;
    Rect frame={x,y+45,w,image_height};
    choose_site(a,(Rect){x,frame.y+frame.h+9,w,slots});
    int i=p->belt_target;
    draw_prospect(a,frame,i);
    shade(c,x+5,frame.y+6,width(BOLD,19,asteroids[i].name)+22,30,UI_DARK,214);
    text(c,x+15,frame.y+10,BOLD,19,asteroids[i].tint,asteroids[i].name);
    Rect build={frame.x+frame.w-143,frame.y+8,135,34};
    if(!p->sandbox&&installed(a->g,C_YARD)&&button(a,build,"Outposts",GOLD,true)){
        open_outposts(a,i,p->belt_sector,-1);return;
    }
    if(over(a,build)&&!p->sandbox&&installed(a->g,C_YARD))
        tip(a,"Orbital construction","Send a powered mine layout to one or more landing sites. Install parts through Supplies.");
    else if(over(a,frame))tip(a,"Geological survey","This is the original terrain from this world's seed. Use View mine to see your buildings and excavations.");
    itinerary(a,(Rect){x,y+r.h-73,w,73});
    if(a->panel!=ORBIT)return;
    payload(a,(Rect){x+w+22,y,r.w-w-22,r.h});
}
