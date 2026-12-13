#include "probe_art.h"
#include <inttypes.h>

void probe_view(App *a,int mark,Id raw){
    open_panel(a,DISPATCHER);
    a->tab=6;a->detail=mark;a->selected=raw;a->sub=0;
    a->probe_review=(ProbePlan){0};
    a->probe_sent=false;
}

static void station_cost(App *a,Rect r,const ProbePlan *q){
    Canvas *c=&a->screen;
    Game *g=a->g;
    bool sent=a->probe_sent;
    int x=r.x,y=r.y,end=x+r.w;
    Id items[ITEM_COUNT];
    int n=0;
    // Keep freight, fuel and the delivery drone together at the top.
    items[n++]=P_BATTERY;items[n++]=P_DRONE;items[n++]=M_OIL;
    for(Id id=1;id<ITEM_COUNT;id++)
        if(q->cost[id]&&id!=P_BATTERY&&id!=P_DRONE&&id!=M_OIL)items[n++]=id;
    text(c,x+4,y,BOLD,18,CYAN,sent?"Station receipt":"One-time cost");
    int paid=sent?end-105:end-183;
    right_text(c,paid,y+3,BOLD,14,MUTED,sent?"PAID":"NEED");
    right_text(c,sent?end-22:end-87,y+3,BOLD,14,MUTED,"AVAILABLE");
    if(!sent)right_text(c,end-22,y+3,BOLD,14,MUTED,"SHORT");
    y+=29;
    int pitch=(r.h-29)/n;
    for(int j=0;j<n;j++){
        Id id=items[j];
        int cost=q->cost[id],stock=automation_stock(g,id),shortage=sent?0:max_i(0,cost-stock);
        Rect row={x,y+j*pitch,r.w,pitch-3};
        int mid=row.y+row.h/2,size=min_i(34,row.h-4);
        bool on=over(a,row);
        panel_box(c,row,on?UI_HOVER:shortage?0x362a29:UI_DARK,shortage?0x92613e:on?BLUE:UI_EDGE);
        icon(c,id,x+8,mid-size/2,size);
        fit(c,x+49,mid-10,paid-x-101,BOLD,18,WHITE,name_of(id));
        char buf[44];
        snprintf(buf,sizeof buf,"%d",cost);
        right_text(c,paid,mid-9,MONO,17,WHITE,buf);
        count_text(buf,sizeof buf,stock);
        right_text(c,sent?end-22:end-87,mid-9,MONO,17,shortage?GOLD:MUTED,buf);
        if(!sent){
            snprintf(buf,sizeof buf,"%d",shortage);
            right_text(c,end-22,mid-9,MONO,17,shortage?GOLD:GREEN,shortage?buf:"-");
        }
        right_text(c,end-7,mid-9,BOLD,16,on?WHITE:DIM,">");
        if(on){
            if(id==P_BATTERY)tip(a,name_of(id),"%d for delivery at one per 512 cells, plus 1 for excavation. %d packs held in reserve.",q->packs-1,g->s.p.reserve_packs);
            else if(id==P_DRONE)tip(a,name_of(id),"One drone delivers the station. The other becomes part of the depot. Mining crews are separate.");
            else if(id==M_OIL)tip(a,name_of(id),"The generator starts with %d oil. Refill it as it burns fuel.",q->oil);
            else tip(a,name_of(id),"Open the pack to find sources for this part. %d available.",stock);
        }
        if(click(a,row)){pick_item(a,id);return;}
    }
}

static void instructions(App *a,Rect r){
    Canvas *c=&a->screen;
    int x=r.x,y=r.y,step=(r.h-39)/3;
    text(c,x,y,BOLD,21,CYAN,"Prepare a delivery");
    const char *names[]={"Power a depot","Mark a deposit","Choose the mineral"};
    const char *notes[]={
        "Connect a construction depot to a working grid on the planet. It can send a station up to 2,048 cells away.",
        "Save an underground pin in Survey. Expand it to a mining region at least 64 cells wide.",
        "Select the region and its material in Drones. The station needs a safe site and a clear drill route."};
    for(int i=0;i<3;i++){
        int top=y+39+i*step;
        Rect b={x,top,r.w,34};
        panel_box(c,b,over(a,b)?UI_HOVER:UI_SHEET,UI_EDGE);
        textf(c,x+12,top+7,MONO,16,CYAN,"%02d",i+1);
        text(c,x+50,top+6,BOLD,18,WHITE,names[i]);
        right_text(c,x+r.w-14,top+7,BOLD,16,BLUE,">");
        wrap(c,x+3,top+39,r.w-5,REG,17,MUTED,notes[i]);
        if(click(a,b)){
            if(!i)pick_building(a,B_DEPOT);
            else if(i==1)open_panel(a,SURVEY);
            else choose_wing(a,a->detail,a->selected);
            return;
        }
    }
}

static void station_info(App *a,Rect r,const ProbePlan *q){
    Canvas *c=&a->screen;
    Game *g=a->g;
    bool sent=a->probe_sent;
    char s[160];
    int x=r.x,y=r.y;
    if(!q->routed){
        fit(c,x,y,r.w,BOLD,19,WHITE,"Construction depot  +  Gas generator");
        fit(c,x,y+29,r.w,REG,17,MUTED,"A delivery drone installs both machines and loads the fuel.");
        fit(c,x,y+55,r.w,REG,17,MUTED,"You can assign miners after installation.");
        return;
    }
    if(sent){
        Building *b=building_at(g,q->depot.x,q->depot.y);
        Building *gen=building_at(g,q->generator.x,q->generator.y);
        if(g->power_dirty)snprintf(s,sizeof s,"%s",a->paused?"Resume to power the new depot.":"Starting the generator...");
        else snprintf(s,sizeof s,"New depot    /    %d%% power    /    %d oil in tank",
            b&&b->kind==B_DEPOT?b->fraction:0,gen&&gen->kind==B_GENERATOR?stock_count(gen,M_OIL):0);
    }else{
        Building *b=building_at(g,q->origin.x,q->origin.y);
        snprintf(s,sizeof s,"Delivery    /    %d of %d cells    /    %d%% source power",
            q->distance,PROBE_RANGE,b?b->fraction:0);
    }
    fit(c,x,y,r.w,BOLD,19,CYAN,s);
    snprintf(s,sizeof s,"%d W generator    /    %d W depot    /    %d oil %s",
        machines[B_GENERATOR].watts,machines[B_DEPOT].watts,q->oil,sent?"loaded":"to load");
    fit(c,x,y+28,r.w,REG,18,WHITE,s);
    int n=0;s[0]=0;
    for(Id id=1;id<MAT_COUNT&&n<(int)sizeof s;id++)if(q->recovered[id])
        n+=snprintf(s+n,sizeof s-n,"%s%d %s",n?", ":"",q->recovered[id],name_of(id));
    char summary[256];
    snprintf(summary,sizeof summary,"%s %d cells    /    %s",sent?"Recovered":"Recover",q->cells,s);
    fit(c,x,y+55,r.w,REG,17,MUTED,summary);
    if(over(a,(Rect){x,y+50,r.w,28}))tip(a,"Excavation","%s. The cut covers both machine sites. The delivery route leaves the ground intact.",s);
}

static bool header(App *a,Rect r,const ProbePlan *q){
    Canvas *c=&a->screen;
    int x=r.x,y=r.y,end=x+r.w;
    if(button(a,(Rect){x,y,115,37},"<  Drones",CYAN,false)){
        choose_wing(a,a->detail,a->selected);return true;
    }
    text(c,x+135,y+1,BOLD,26,WHITE,"Deep station");
    if(ground_region(a->g,q->mark)){
        char s[120];
        Id raw=q->raw<MAT_COUNT?q->raw:0;
        snprintf(s,sizeof s,"Region %02d    /    %s",q->mark+1,raw?name_of(raw):"No material");
        if(raw)icon(c,raw,x+308,y+2,33);
        fit(c,x+350,y+8,r.w-638,BOLD,18,CYAN,s);
    }
    if(q->routed&&button(a,(Rect){end-267,y,130,37},"View source",BLUE,false)){
        select_tool(a,DRILL,0);focus_camera(a,q->origin.x+8,q->origin.y+8);return true;
    }
    if(q->located&&button(a,(Rect){end-128,y,128,37},"View site",CYAN,false)){
        select_tool(a,DRILL,0);focus_camera(a,q->depot.x+TILE,q->depot.y+8);return true;
    }
    return false;
}

void probe_panel(App *a,Rect r){
    Game *g=a->g;
    Canvas *c=&a->screen;
    int x=r.x,y=r.y+52,w=r.w,bottom=r.y+r.h,left=w*52/100,h=r.h-145;
    ProbePlan q;
    if(a->probe_sent)q=a->probe_review;
    else probe_plan(g,a->detail,a->selected,&q);
    if(header(a,r,&q))return;
    draw_probe_site(a,(Rect){x,y,left,h-90},&q);
    station_info(a,(Rect){x,y+h-78,left,78},&q);
    Rect bill={x+left+23,y,w-left-23,h};
    if(q.routed)station_cost(a,bill,&q);
    else instructions(a,bill);
    if(a->panel!=DISPATCHER||a->tab!=6)return;

    panel_box(c,(Rect){x,bottom-78,w,78},UI_SHEET,UI_EDGE);
    Rect send={x+w-220,bottom-61,203,44};
    char note[164];
    if(a->probe_sent){
        text(c,x+16,bottom-66,BOLD,20,GREEN,"Station installed");
        fit(c,x+16,bottom-37,w-252,REG,17,WHITE,"Manage this region in Drones. Refill the generator when fuel runs low.");
        if(action(a,send,"Manage crew",CYAN,true))choose_wing(a,q.mark,q.raw);
        return;
    }
    if(q.blocked){
        Id full=0;
        for(Id i=1;i<MAT_COUNT&&q.routed;i++)if(q.recovered[i]>free_space(g,i)){full=i;break;}
        fit(c,x+16,bottom-66,w-252,BOLD,19,GOLD,q.blocked);
        if(q.missing)snprintf(note,sizeof note,"Select a part to find supplies. %d cell packs held in reserve.",g->s.p.reserve_packs);
        else if(g->s.p.transport_cooldown&&q.routed)snprintf(note,sizeof note,"Drive ready in %d s.",(g->s.p.transport_cooldown+29)/30);
        else if(full)snprintf(note,sizeof note,"Make room for %d more %s before excavation.",q.recovered[full]-free_space(g,full),name_of(full));
        else snprintf(note,sizeof note,"Delivery requires a powered depot. No mining crew is needed.");
        if(!unlocked(g,T_DRONES)||!unlocked(g,T_ORGANIC)){
            if(action(a,send,"Research",GOLD,true))pick_tech(a,!unlocked(g,T_DRONES)?T_DRONES:T_ORGANIC);
        }else if(!ground_region(g,q.mark)){
            if(action(a,send,"Open Survey",GOLD,true))open_panel(a,SURVEY);
        }else if(!wing_material(g,q.raw)){
            if(action(a,send,"Choose material",GOLD,true)){
                choose_wing(a,q.mark,0);a->sub=1;a->editing=true;
            }
        }else if(q.missing){
            if(action(a,send,"Find supplies",GOLD,true))pick_item(a,q.missing);
        }else if(full){
            if(action(a,send,"Open pack",GOLD,true))pick_item(a,full);
        }else action(a,send,"Send station",GOLD,false);
    }else{
        snprintf(note,sizeof note,"Pay now    /    %d cell packs, %d drones, %d oil and listed parts",q.packs,q.cost[P_DRONE],q.oil);
        fit(c,x+16,bottom-66,w-252,BOLD,19,CYAN,note);
        Wing *crew=&g->s.p.wings[q.mark];
        bool need_drone=!crew->drones&&inventory(g,P_DRONE)==q.cost[P_DRONE];
        bool need_pack=!crew->charge&&automation_stock(g,P_BATTERY)==q.cost[P_BATTERY];
        const char *next=need_drone&&need_pack?"Mining still needs a drone and a spare pack.":
            need_drone?"Mining still needs a drone.":need_pack?"Mining still needs a spare pack.":"Assign miners separately.";
        snprintf(note,sizeof note,"Installs now. Drive recharges in %d s. %s",q.cooldown/30,next);
        // Submit the last visible estimate. The engine rejects stale sites or costs.
        if(action(a,send,"Send station",GOLD,a->probe_review.routed&&!a->probe_review.blocked)){
            const char *why=send_probe(g,&a->probe_review);
            if(why)notice(g,GOLD,"%s",why);
            else {a->probe_sent=true;a->focus=0;return;}
        }
    }
    fit(c,x+16,bottom-37,w-252,REG,17,MUTED,note);
    a->probe_review=q;
}
