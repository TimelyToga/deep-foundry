#include "app.h"
#include "dawn.h"
#include "drop_art.h"
#include "globes.h"

void open_land_outpost(App *a,int k){
    Game *g=a->g;
    if(g->s.p.sandbox||!dawn_open(g,k))return;
    open_panel(a,ORBIT);
    a->drop=(DropOrder){.land=true,.site=k,.first=g->s.p.dawn.system,.count=1,.stride=1,.second=-1,
        .fusion=g->s.p.orbital[0]<10};
    a->drop_review=(DropPlan){0};
    a->drop_sent=false;a->drop_crew=-1;
    a->sub=3;a->focus=1;
}

void open_outposts(App *a,int site,Pos sector,int crew){
    bool pair=a->panel==ORBIT&&(a->sub==2||a->sub==6)&&port_open(a->g);
    int second=pair?ships[a->tab].site[1]:-1;
    int step=pair&&a->wing_step<0?-1:1;
    if(crew>=0)step=a->g->s.p.wing_step[crew]<0?-1:1;
    // Leave working space along the belt. Neighboring depots otherwise
    // converge on a single grid as the first seams run out.
    while(abs(step)<16&&2*abs(step)*BELT_SECTOR<=wing_reach(a->g))step*=2;
    int count=pair?bound(a->qty,2,MAX_MARKS):1;
    if(!pair)open_panel(a,ORBIT);
    a->drop=(DropOrder){.site=site,.second=second,.first=sector,.count=count,.stride=step,
        .fusion=a->g->s.p.orbital[0]<10,.mark=crew<0};
    a->drop_review=(DropPlan){0};
    a->drop_sent=false;a->drop_crew=crew;
    a->sub=3;a->modal=0;a->scroll=a->focus=0;
}
void close_outposts(App *a){
    if(a->drop.land){dawn_view(a,a->drop.site);a->focus=1;return;}
    if(a->drop_crew>=0){choose_wing(a,a->drop_crew,0);return;}
    if(a->drop.second<0){crown_view(a,a->drop.site);return;}
    // Returning from the order should preserve the player's crew size,
    // count and direction. A fresh quote will see any newly built depots.
    a->sub=a->group_review.helios?6:2;a->modal=1;
    a->group_review=(MiningPlan){.helios=a->sub==6,.guard=a->group_review.guard};a->scroll=a->focus=0;
}
static void preview(App *a,Rect r){
    DropOrder o=a->drop;
    Canvas *c=&a->screen;
    if(o.land)globe_art(c,r,o.site,o.first,a->prefs.reduced?0:a->time,a->g->s.p.dawn.restored,0);
    else draw_drop(c,r,o.site,o.fusion,a->time,a->prefs.reduced);
    border(c,r.x,r.y,r.w,r.h,UI_EDGE);
}
enum { LAND_CONTROLS=149 };
static void land_power(App *a,Rect r,const DropPlan *p){
    Canvas *c=&a->screen;
    Game *g=a->g;
    int load=dawn_watts(g,p->order.site),spare=p->supply-load-p->demand;
    int x=r.x,w=r.w,y=r.y+r.h-LAND_CONTROLS+59;
    char buf[120];
    snprintf(buf,sizeof buf,"Restoration   %d W    /    Outpost   %d W",load,p->demand);
    fit(c,x,y,w,BOLD,18,WHITE,buf);
    snprintf(buf,sizeof buf,"%d W %s at night before mining",abs(spare),spare<0?"short":"spare");
    fit(c,x,y+28,w,BOLD,17,spare<0?GOLD:GREEN,buf);
    if(p->order.fusion){
        int n=inventory(g,M_DEUTERIUM);
        snprintf(buf,sizeof buf,"Keep heavy water in stock    /    %d stored",n);
        fit(c,x,y+56,w,REG,17,n?MUTED:GOLD,buf);
    }else{
        snprintf(buf,sizeof buf,"Keep 32 cells clear above each array   /   %d mirrors",g->s.p.orbital[0]);
        fit(c,x,y+56,w,REG,17,MUTED,buf);
    }
}
static void choose_layout(App *a,Rect r){
    Canvas *c=&a->screen;DropOrder *o=&a->drop;
    int x=r.x,y=r.y,w=r.w,h=r.h;
    int ah=o->land?h-LAND_CONTROLS:min_i(260,h-181);
    preview(a,(Rect){x,y,w,ah});
    y+=ah+10;
    int half=(w-8)/2;
    if(button(a,(Rect){x,y,half,34},"Solar field",GOLD,!o->fusion))o->fusion=false;
    if(button(a,(Rect){x+half+8,y,w-half-8,34},"Stellar ring",CYAN,o->fusion))o->fusion=true;
    if(o->land)return;
    y+=45;
    char buf[104];
    int s=a->in.ctrl?128:a->in.shift?16:1;
    text(c,x,y+7,BOLD,17,WHITE,"First sector");
    int begin=x+w-283;
    Pos sector=o->first;
    if(button(a,(Rect){begin,y,38,32},"-",WHITE,false))sector-=s;
    if(button(a,(Rect){x+w-38,y,38,32},"+",WHITE,false))sector+=s;
    snprintf(buf,sizeof buf,"%lld",(long long)o->first);
    if(button(a,(Rect){begin+44,y,195,32},buf,MUTED,false))sector=a->g->s.p.belt_sector;
    if(over(a,(Rect){begin,y,283,32}))tip(a,"Landing sector","Hold Shift to move by 16 or Ctrl to move by 128. Select the number to reset to the current belt sector.");
    o->first=sector< -BELT_SECTORS?-BELT_SECTORS:sector>BELT_SECTORS?BELT_SECTORS:sector;
    y+=42;
    snprintf(buf,sizeof buf,"Outposts   %d",o->count);
    fit(c,x,y+7,w-297,BOLD,17,WHITE,buf);
    if(button(a,(Rect){begin,y,38,32},"-",WHITE,false))o->count=max_i(o->second<0?1:2,o->count-1);
    if(button(a,(Rect){begin+44,y,38,32},"+",WHITE,false))o->count=min_i(MAX_MARKS,o->count+1);
    if(button(a,(Rect){begin+88,y,56,32},"Max",WHITE,false))o->count=MAX_MARKS;
    Rect spacing={begin+150,y,133,32};
    snprintf(buf,sizeof buf,"Spacing   %d",abs(o->stride));
    if(button(a,spacing,buf,CYAN,false))o->stride=abs(o->stride)>=32?(o->stride<0?-1:1):o->stride*2;
    if(over(a,spacing))tip(a,"Sector spacing","Sectors between landings. Leave space for crews to advance independently. A depot reaches about %d sectors in each direction.",wing_reach(a->g)/BELT_SECTOR);
    y+=42;
    Rect pins={x,y,half,32},dir={x+half+8,y,w-half-8,32};
    if(a->drop_crew>=0){
        center(c,pins,BOLD,16,MUTED,"Keep route clear");
    }else if(button(a,pins,o->reuse?"Reuse idle pins":o->mark?"Set mine pins":"No new pins",CYAN,o->mark)){
        o->mark=!o->mark;o->reuse=false;
    }
    if(over(a,pins))tip(a,"Mining waypoints","With pins on, Mine fleet can select these sites. Leave pins off when extending a route. Crews skip occupied waypoints.");
    if(button(a,dir,o->stride<0?"West   /   sector -":"East   /   sector +",BLUE,false))o->stride=-o->stride;
}

static void landing_list(App *a,Rect r,const DropPlan *p){
    Canvas *c=&a->screen;
    int x=r.x,w=r.w,y=r.y,right=x+w-24;
    text(c,x,y,BOLD,15,MUTED,"MINE");
    right_text(c,right-143,y,BOLD,15,MUTED,"SECTOR");
    right_text(c,right-77,y,BOLD,15,MUTED,"PIN");
    right_text(c,right,y,BOLD,15,MUTED,"SITE");
    y+=23;
    int pitch=bound((r.h-23)/p->order.count,33,49);
    int rows=(r.h-23)/pitch;
    scroll_bar(a,(Rect){x,y,w,r.h-23},p->order.count,rows,&a->scroll);
    for(int i=a->scroll;i<min_i(p->order.count,a->scroll+rows);i++){
        DropPad pad=p->pads[i];
        const Asteroid *rock=&asteroids[pad.site];
        Rect row={x,y+(i-a->scroll)*pitch,w-12,pitch-3};
        panel_box(c,row,over(a,row)?UI_HOVER:UI_DARK,pad.blocked?0x925348:UI_EDGE);
        int mid=row.y+row.h/2;
        icon(c,rock->ore,x+8,mid-11,22);
        fit(c,x+38,mid-10,w-316,BOLD,17,rock->tint,rock->name);
        char buf[77];snprintf(buf,sizeof buf,"%lld",(long long)pad.sector);
        right_text(c,right-143,mid-9,MONO,15,WHITE,buf);
        if(pad.mark<0)snprintf(buf,sizeof buf,"-");else snprintf(buf,sizeof buf,"%02d",pad.mark+1);
        right_text(c,right-77,mid-9,MONO,15,pad.previous.active?GOLD:MUTED,buf);
        right_text(c,right,mid-9,BOLD,15,pad.blocked?RED:pad.previous.active&&!a->drop_sent?GOLD:GREEN,
                   pad.blocked?"Check":a->drop_sent?"Sent":pad.previous.active?"Move":"Clear");
        if(over(a,row)){
            if(pad.previous.active&&!a->drop_sent)tip(a,"Move idle pin","Moves %s to the new mine. Its old depot will stay in place.",a->g->s.p.mark_name[pad.mark]);
            else tip(a,rock->name,"%s",pad.blocked?pad.blocked:"View the landing site. Move to return to your robot.");
        }
        if(pad.sector>=-BELT_SECTORS&&pad.sector<=BELT_SECTORS&&click(a,row)){
            Point dest=belt_site(a->g->w.seed,pad.site,pad.sector);
            focus_camera(a,dest.x,dest.y-40);open_panel(a,CLOSED);
            return;
        }
    }
}

static void price_list(App *a,Rect r,const DropPlan *p){
    Canvas *c=&a->screen;Game *g=a->g;
    int x=r.x,w=r.w,y=r.y,right=x+w-24;
    Id ids[ITEM_COUNT];int n=0;
    for(Id i=1;i<ITEM_COUNT;i++)if(p->cost[i])ids[n++]=i;
    // Installation may already have spent parts. Never report those as
    // new shortages by comparing live stock with the original bill.
    bool sent=a->drop_sent;
    text(c,x,y,BOLD,15,MUTED,sent?"ORDERED PARTS":"PARTS");
    int columns[]={sent?right:right-172,right-82,right};
    right_text(c,columns[0],y,BOLD,15,MUTED,"COST");
    if(!sent){
        right_text(c,columns[1],y,BOLD,15,MUTED,"STORED");
        right_text(c,columns[2],y,BOLD,15,MUTED,"SHORT");
    }
    int pitch=bound((r.h-23)/max_i(1,n),33,49),rows=(r.h-23)/pitch;
    y+=23;scroll_bar(a,(Rect){x,y,w,r.h-23},n,rows,&a->scroll);
    for(int j=a->scroll;j<min_i(n,a->scroll+rows);j++){
        Id id=ids[j];
        int stored=automation_stock(g,id);
        if(id==P_DRONE)stored=max_i(0,stored-p->drones);
        int need=p->cost[id];
        Rect row={x,y+(j-a->scroll)*pitch,w-12,pitch-3};
        panel_box(c,row,over(a,row)?UI_HOVER:UI_DARK,UI_EDGE);
        int mid=row.y+row.h/2;
        icon(c,id,x+8,mid-11,22);
        fit(c,x+38,mid-10,sent?w-104:w-276,BOLD,17,WHITE,name_of(id));
        int amount[]={need,stored,max_i(0,need-stored)};
        for(int i=0;i<(sent?1:3);i++){
            char num[24];snprintf(num,sizeof num,"%d",amount[i]);
            right_text(c,columns[i],mid-9,MONO,15,i==2?(amount[i]?GOLD:GREEN):WHITE,num);
        }
        if(over(a,row))tip(a,name_of(id),"%s",sent?"Original build cost. Open supplies for the remaining parts.":
            "Full build cost. Available stock excludes dispatch fees. Other jobs can use these parts before installation.");
        if(click(a,row)){pick_item(a,id);return;}
    }
}

static bool same_drop(DropOrder a,DropOrder b){
    return a.site==b.site&&a.second==b.second&&a.count==b.count&&a.stride==b.stride&&
        a.first==b.first&&a.fusion==b.fusion&&a.mark==b.mark&&a.reuse==b.reuse&&a.land==b.land;
}

static void receipt(App *a,Rect r,const DropPlan *p){
    Canvas *c=&a->screen;
    int ah=r.h-115;
    preview(a,(Rect){r.x,r.y,r.w,ah});
    int y=r.y+ah+17;
    char s[130];
    snprintf(s,sizeof s,"%d plans sent   /   %d packs and %d drone%s spent",p->machines,p->packs,p->drones,p->drones==1?"":"s");
    fit(c,r.x,y,r.w,BOLD,19,CYAN,s);
    wrap(c,r.x,y+31,r.w,REG,17,WHITE,p->order.land?
        "Construction uses parts as they arrive. Once the depot has power, send miners from Worlds.":
        "The construction queue spends parts as they arrive. Wait for the depots to power up before sending crews.");
}
void outpost_panel(App *a,Rect area){
    Canvas *c=&a->screen;Game *g=a->g;
    int x=area.x,y=area.y,w=area.w,left=w*48/100,bottom=y+area.h;
    int top=y+52,end=bottom-96,rx=x+left+24,rw=w-left-24;
    const char *back=a->drop.land?"<  Worlds":a->drop_crew>=0?"<  Crew":a->drop.second<0?"<  Belt":"<  Mine fleet";
    if(button(a,(Rect){x,y,132,36},back,CYAN,false)){close_outposts(a);return;}
    char s[188];
    DropOrder *o=&a->drop;
    if(o->land)snprintf(s,sizeof s,"%s outpost   /   System %lld",lands[o->site].name,(long long)o->first+1);
    else snprintf(s,sizeof s,"Outposts   /   %s%s%s",asteroids[o->site].name,o->second<0?"":" + ",o->second<0?"":asteroids[o->second].name);
    fit(c,x+150,y+2,w-429,BOLD,24,WHITE,s);
    if(!a->drop_sent&&o->land)right_text(c,x+w,y+7,BOLD,18,lands[o->site].tint,"WEST OF LANDING PAD");
    else if(!a->drop_sent){
        if(button(a,(Rect){x+w-266,y,132,36},"Landing sites",CYAN,!a->focus)){a->focus=0;a->scroll=0;}
        if(button(a,(Rect){x+w-126,y,126,36},"Build costs",GOLD,a->focus)){a->focus=1;a->scroll=0;}
    }else right_text(c,x+w,y+7,BOLD,19,GREEN,"ORDER SENT");
    Rect layout={x,top,left,end-top};
    DropPlan p;
    if(a->drop_sent){
        p=a->drop_review;
        receipt(a,layout,&p);
    }else{
        choose_layout(a,layout);
        drop_plan(g,*o,&p);
        if(o->land&&p.machines)land_power(a,layout,&p);
    }
    bool shown=same_drop(a->drop_review.order,*o);
    if(!shown)a->scroll=0;
    panel_box(c,(Rect){x,bottom-80,w,80},UI_SHEET,UI_EDGE);
    Rect send={x+w-211,bottom-61,194,42};
    if(p.machines){
        snprintf(s,sizeof s,"%d machines   /   %d W %sat night%s",p.machines,p.supply,o->land?"":"per site ",
                 o->land&&o->fusion?" with fuel":"");
        fit(c,rx,top,rw,BOLD,20,CYAN,s);
        const char *note=o->fusion?"Depot + starter array + terminal + heavy water ring":"Depot + seven arrays   /   Fully upgraded";
        fit(c,rx,top+28,rw,REG,17,MUTED,note);
        if(over(a,(Rect){rx,top,rw,49}))tip(a,"Estimated output per outpost","At full upgrade with clear sky%s. Crew draw and local demand reduce spare power.",o->fusion?" and a steady supply of heavy water":"");
        Rect list={rx,top+59,rw,end-top-99};
        if(o->land||(a->focus&&!a->drop_sent))price_list(a,list,&p);else landing_list(a,list,&p);
        if(a->panel!=ORBIT||a->sub!=3)return;
        int fuel=automation_stock(g,P_BATTERY),drones=inventory(g,P_DRONE);
        snprintf(s,sizeof s,"Available    /    %d spare packs    /    %d drones",fuel,drones);
        fit(c,rx,end-27,rw,BOLD,17,!a->drop_sent&&(fuel<p.packs||drones<p.drones)?GOLD:WHITE,s);
    }else{
        wrap(c,rx,top+12,rw,BOLD,21,GOLD,p.blocked?p.blocked:"No sites selected");
    }
    if(a->drop_sent){
        fit(c,x+15,bottom-68,w-245,BOLD,19,GREEN,o->land?"Outpost queued. Check supplies for missing parts.":
            o->mark?"Mine pins set. Check the build queue for missing parts.":"Route extended. Check the build queue for missing parts.");
        fit(c,x+15,bottom-39,w-245,REG,17,MUTED,o->fusion?"Keep heavy water in storage to run the rings.":"Output at night depends on your orbital mirrors.");
        if(action(a,send,"Open supplies",GOLD,true)){open_panel(a,SUPPLIES);a->tab=1;}
        return;
    }
    if(p.missing){
        bool possible=!o->reuse&&p.reusable>=p.missing;
        snprintf(s,sizeof s,"Need %d more waypoint%s",p.missing,p.missing==1?"":"s");
        fit(c,x+15,bottom-68,w-245,BOLD,19,GOLD,s);
        fit(c,x+15,bottom-39,w-245,REG,17,MUTED,possible?
            "Review idle mine pins to move. Named and active sites stay in place.":
            "Turn off mine pins or free waypoints in Survey. Crews keep their assignments.");
        if(action(a,send,possible?"Review idle pins":"No new pins",GOLD,true)){
            o->mark=possible;o->reuse=possible;a->focus=a->scroll=0;
        }
        a->drop_review=p;
        return;
    }
    snprintf(s,sizeof s,"Pay now    /    %d packs    /    %d drone%s    /    Drive busy %d s",p.packs,p.drones,p.drones==1?"":"s",p.cooldown/30);
    fit(c,x+15,bottom-68,w-245,BOLD,19,p.blocked?GOLD:CYAN,p.blocked?p.blocked:s);
    const char *info="Machines and upgrades cost extra. Construction waits for missing parts.";
    if(p.moving&&!p.blocked){
        snprintf(s,sizeof s,"Moves %d idle mine pin%s. Buildings and upgrades use parts as they arrive.",p.moving,p.moving==1?"":"s");
        info=s;
    }else if(p.blocked&&g->s.p.transport_cooldown){
        snprintf(s,sizeof s,"Fold drive ready in %d s. Construction spends parts as they arrive.",(g->s.p.transport_cooldown+29)/30);
        info=s;
    }
    fit(c,x+15,bottom-39,w-245,REG,17,MUTED,info);
    if(action(a,send,o->count==1?"Send outpost":"Send outposts",GOLD,!p.blocked&&shown&&!a->drop_review.blocked)){
        const char *why=send_drop(g,&a->drop_review);
        if(why)notice(g,GOLD,"%s",why);
        else{
            a->drop_sent=true;a->focus=a->scroll=0;
            if(o->second>=0&&o->mark)g->s.p.belt_sector=o->first;
        }
    }
    if(over(a,send))tip(a,"Fold delivery","Each outpost consumes a survey drone and two spare cell packs. The drive needs two seconds per site. Construction charges the build costs separately.");
    a->drop_review=p;
}
