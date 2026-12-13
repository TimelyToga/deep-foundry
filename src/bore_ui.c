#include "bore_art.h"
#include "landmark.h"
#include <inttypes.h>

enum { PLAN, SERVICE, PICK };

void bore_view(App *a,Id raw){
    open_panel(a,DISPATCHER);
    a->tab=7;a->sub=PLAN;a->detail=-1;
    a->selected=bore_item(mined(raw))?mined(raw):M_CU_ORE;
    a->bore_review=(BorePlan){0};
    a->bore_service=(BoreFleet){0};
}

static void switch_page(App *a,int page){
    a->focus=a->sub;
    a->sub=page;a->modal=a->scroll=0;
    a->search[0]=0;a->editing=false;
    a->bore_review=(BorePlan){0};
    a->bore_service=(BoreFleet){0};
    if(page==PLAN&&!a->selected)a->selected=M_CU_ORE;
}

static void picker(App *a,Rect r){
    Game *g=a->g;
    Canvas *c=&a->screen;
    int x=r.x,y=r.y,end=x+r.w;
    bool live=a->focus==SERVICE;
    if(button(a,(Rect){x,y,126,38},"<  Steam bores",BLUE,false)){
        switch_page(a,a->focus);return;
    }
    text(c,x+147,y+3,BOLD,24,WHITE,live?"Filter live lines":"Choose a material");
    search_field(a,(Rect){end-300,y,300,38},"Search materials");
    int lines[MAT_COUNT]={0};
    if(live)for(int i=0;i<g->s.used;i++){
        Building *b=g->s.buildings+i;
        if(b->kind==B_DRILL&&bore_crate(g,b))lines[b->filter]++;
    }
    Id items[MAT_COUNT];
    int n=0;
    if(live&&matches("All materials",a->search))items[n++]=0;
    // Show metals and coal before common building materials.
    for(int k=0;k<2;k++)for(Id id=1;id<MAT_COUNT;id++){
        if(!bore_item(id)||(live&&!lines[id])||!matches(name_of(id),a->search))continue;
        bool ore=has(id,VEIN)||id==M_COAL;
        if(ore==(k==0))items[n++]=id;
    }
    fit(c,x,y+53,r.w,REG,18,MUTED,live?"Collection and refueling apply to every line in the filter.":
        "The bore collects one material. Choose a filter to check for a site within building range.");
    Rect list={x,y+92,r.w,r.h-92};
    int rows=list.h/58,colw=(list.w-7)/3,pitch=list.h/rows;
    scroll_bar(a,list,(n+2)/3,rows,&a->scroll);
    for(int j=0;j<rows*3&&3*a->scroll+j<n;j++){
        Id id=items[3*a->scroll+j];
        Rect row={x+(j%3)*colw,list.y+(j/3)*pitch,colw-7,pitch-6};
        int mid=row.y+row.h/2;
        bool active=id==a->selected;
        panel_box(c,row,over(a,row)?UI_HOVER:active?0x173c47:UI_SHEET,active?CYAN:UI_EDGE);
        icon(c,id?id:P_GUIDE,row.x+9,mid-18,36);
        fit(c,row.x+55,mid-20,row.w-82,BOLD,18,active?CYAN:WHITE,id?name_of(id):"All materials");
        char s[72];
        if(!id)snprintf(s,sizeof s,"All connected lines");
        else if(live)snprintf(s,sizeof s,"%d %s",lines[id],lines[id]==1?"line":"lines");
        else if(!diggable(id,rank_of(g)))snprintf(s,sizeof s,"Requires %s",ages[bound(mat[id].hardness,0,TIERS-1)]);
        else snprintf(s,sizeof s,"%d in pack",inventory(g,id));
        text(c,row.x+55,mid+2,REG,15,MUTED,s);
        text(c,row.x+row.w-22,mid-9,BOLD,16,BLUE,">");
        if(click(a,row)){
            a->selected=id;a->detail=-1;
            switch_page(a,a->focus);return;
        }
    }
    if(!n)text(c,x,list.y,BOLD,18,GOLD,"No matching materials");
}

static bool header(App *a,Rect r){
    Canvas *c=&a->screen;
    int x=r.x,y=r.y,end=x+r.w;
    if(button(a,(Rect){x,y,110,38},"<  Dispatch",BLUE,false)){
        open_panel(a,DISPATCHER);return true;
    }
    text(c,x+127,y+2,BOLD,25,WHITE,"Steam bores");
    const char *names[]={"Plan a line","Live lines"};
    int page=tab_buttons(a,(Rect){x+294,y,260,38},names,2,a->sub);
    if(page!=a->sub){
        switch_page(a,page);
        if(page==SERVICE){a->selected=0;a->detail=-1;}
        return true;
    }
    Rect filter={x+572,y,end-x-705,38};
    panel_box(c,filter,over(a,filter)?UI_HOVER:UI_SHEET,BLUE);
    Id id=a->selected;
    icon(c,id?id:P_GUIDE,filter.x+8,y+4,30);
    fit(c,filter.x+45,y+8,filter.w-79,BOLD,18,WHITE,id?name_of(id):"All materials");
    text(c,end-158,y+8,BOLD,18,BLUE,"v");
    if(over(a,filter))tip(a,"Choose material",a->sub==PLAN?"Look for a compatible site near the robot.":"Choose which lines to collect from or refuel.");
    if(click(a,filter)){switch_page(a,PICK);return true;}
    return false;
}

static bool camera_link(App *a,Rect r,const BorePlan *q){
    Point p={q->x+TILE/2,q->y+TILE/2};
    bool scout=!q->ore&&a->sub==PLAN;
    if(scout&&!guide_source(q->item,&p))return false;
    if(button(a,(Rect){r.x+r.w-123,r.y,123,38},scout?"Scout area":"View site",BLUE,false)){
        select_tool(a,DRILL,0);focus_camera(a,p.x,p.y);return true;
    }
    return false;
}

static Id bill(App *a,Rect r,const BorePlan *q){
    Canvas *c=&a->screen;
    Game *g=a->g;
    int x=r.x,y=r.y,end=x+r.w,pitch=(r.h-87)/5;
    text(c,x,y,BOLD,20,CYAN,"Build cost");
    right_text(c,end-161,y+4,BOLD,14,MUTED,"NEED");
    right_text(c,end-83,y+4,BOLD,14,MUTED,"PACK");
    right_text(c,end-24,y+4,BOLD,14,MUTED,"SHORT");
    Id missing=0;
    for(int i=0;i<5;i++){
        Stack cost=i?q->parts[i-1]:(Stack){M_STEAM,q->dig+(q->ore?max_i(1,q->fuel):0)};
        if(!cost.id)continue;
        Rect row={x,y+31+i*pitch,r.w,pitch-5};
        int mid=row.y+row.h/2,have=inventory(g,cost.id),lack=max_i(0,cost.n-have);
        int sz=min_i(row.h-6,35);
        bool on=over(a,row);
        panel_box(c,row,on?UI_HOVER:lack?0x362a29:UI_SHEET,lack?0x91633e:on?BLUE:UI_EDGE);
        icon(c,cost.id,x+9,mid-sz/2,sz);
        fit(c,x+52,mid-10,r.w-262,BOLD,18,WHITE,name_of(cost.id));
        char s[40];
        snprintf(s,sizeof s,"%d",cost.n);
        right_text(c,end-161,mid-9,MONO,17,WHITE,!i&&!q->ore?"-":s);
        count_text(s,sizeof s,have);
        right_text(c,end-83,mid-9,MONO,17,lack?GOLD:MUTED,s);
        snprintf(s,sizeof s,"%d",lack);
        right_text(c,end-24,mid-9,MONO,17,lack?GOLD:GREEN,lack?s:"-");
        text(c,end-16,mid-9,BOLD,16,on?WHITE:DIM,">");
        if(lack&&!missing)missing=cost.id;
        if(on)tip(a,name_of(cost.id),"Open the pack to find sources. You have %d and need %d more.",have,lack);
        if(click(a,row)){pick_item(a,cost.id);return 0;}
    }
    char s[128];
    if(q->ore)snprintf(s,sizeof s,"Steam     %d to excavate    +    %d to run the bore",q->dig,max_i(1,q->fuel));
    else snprintf(s,sizeof s,"Steam cost depends on the site.");
    fit(c,x,y+r.h-50,r.w,BOLD,17,WHITE,s);
    snprintf(s,sizeof s,"One steam mines %d cells. Shipping costs extra.",BORE_CUTS);
    fit(c,x,y+r.h-24,r.w,REG,17,MUTED,s);
    return missing;
}

static void planner(App *a,Rect r,Rect site,Rect costs){
    Game *g=a->g;
    Canvas *c=&a->screen;
    int x=r.x,bottom=r.y+r.h,end=x+r.w;
    BorePlan *review=&a->bore_review;
    // Keep the displayed survey stable between updates. Build validates
    // that exact quote, including the site, before taking any parts.
    bool seen=review->item==a->selected;
    if(!seen||(!a->in.lc&&g->s.p.elapsed-a->quoted_tick>=(a->paused?1:10))){
        bore_plan(g,a->selected,review);
        a->quoted_tick=g->s.p.elapsed;
    }
    if(camera_link(a,r,review))return;
    draw_bore_line(a,site,review,NULL);
    Id missing=bill(a,costs,review);
    if(a->panel!=DISPATCHER)return;
    int y=site.y+site.h+11;
    char s[140];
    if(review->ore){
        snprintf(s,sizeof s,"%s    /    %d in reach    /    %d with this fuel",name_of(review->item),
                 review->ore,min_i(review->ore,review->fuel*BORE_CUTS));
        fit(c,x,y,site.w,BOLD,21,CYAN,s);
        if(!review->stone)snprintf(s,sizeof s,"Clear site. The belt carries the material straight to the crate.");
        else if(review->full)snprintf(s,sizeof s,"Excavation needs room for %s.",name_of(review->full));
        else snprintf(s,sizeof s,"Excavation clears %d cells.   %d recovered,   %d discarded.",
                 review->stone,review->stone-review->discard,review->discard);
        fit(c,x,y+31,site.w,REG,17,review->discard||review->full?GOLD:MUTED,s);
    }else{
        text(c,x,y,BOLD,20,CYAN,"Bore   >   Wooden belt   >   Field crate");
        fit(c,x,y+31,site.w,REG,17,MUTED,"Place all three machines at once. Only matching cells enter the crate.");
    }
    panel_box(c,(Rect){x,bottom-78,r.w,78},UI_SHEET,UI_EDGE);
    Rect build={end-219,bottom-62,202,46};
    bool locked=!unlocked(g,T_BORE);
    if(review->blocked){
        fit(c,x+16,bottom-67,r.w-254,BOLD,20,GOLD,review->blocked);
        if(locked){
            snprintf(s,sizeof s,"The bore runs on steam and works while you explore.");
            if(action(a,build,"Research",GOLD,true))pick_tech(a,T_BORE);
        }else if(!review->ore){
            snprintf(s,sizeof s,"Choose another material or move closer. Search range is %d cells.",min_i(reach(g),BORE_RADIUS));
            if(action(a,build,"Change material",GOLD,true))switch_page(a,PICK);
        }else if(missing){
            snprintf(s,sizeof s,"Select a missing part to see where to get it.");
            if(action(a,build,"Find supplies",GOLD,true))pick_item(a,missing);
        }else if(review->full){
            snprintf(s,sizeof s,"Make room for %s before digging.",name_of(review->full));
            if(action(a,build,"Open pack",GOLD,true))pick_item(a,review->full);
        }else{
            snprintf(s,sizeof s,"Choose another material or check the site.");
            action(a,build,"Build line",GOLD,false);
        }
    }else{
        snprintf(s,sizeof s,"Pay %d steam and the listed parts",review->dig+review->fuel);
        fit(c,x+16,bottom-67,r.w-254,BOLD,20,CYAN,s);
        snprintf(s,sizeof s,"Collect from Live lines for 1 steam per %d units, rounded up.",BORE_FREIGHT);
        if(action(a,build,"Build line",CYAN,true)&&seen){
            const char *error=bore_build(g,review);
            if(error){notice(g,GOLD,"%s",error);*review=(BorePlan){0};return;}
            Building *b=building_at(g,review->x,review->y);
            a->detail=b?(int)(b-g->s.buildings):-1;
            switch_page(a,SERVICE);
            return;
        }
    }
    fit(c,x+16,bottom-37,r.w-254,REG,17,MUTED,s);
}

static Building *line_list(App *a,Rect r,BoreFleet *f,bool reveal){
    Game *g=a->g;
    Canvas *c=&a->screen;
    int x=r.x,y=r.y,end=x+r.w;
    textf(c,x,y,BOLD,20,CYAN,"%d connected %s",f->lines,f->lines==1?"line":"lines");
    right_text(c,end-96,y+4,BOLD,14,MUTED,"STEAM");
    right_text(c,end-24,y+4,BOLD,14,MUTED,"CRATE");
    Rect list={x,y+32,r.w,r.h-32};
    int rows=list.h/56,pitch=list.h/rows;
    // Keep only visible rows. Scrolling should not scan each shaft or
    // require an array as large as the building limit.
    if(reveal&&a->detail>=0){
        int before=0;
        for(int j=0;j<min_i(g->s.used,a->detail);j++){
            Building *b=&g->s.buildings[j];
            if(b->kind==B_DRILL&&(!f->item||b->filter==f->item)&&bore_crate(g,b))before++;
        }
        a->scroll=max_i(0,before-rows/2);
    }
    scroll_bar(a,list,f->lines,rows,&a->scroll);
    Building *selected=NULL;
    int seen=0;
    for(int j=0;j<g->s.used;j++){
        Building *b=&g->s.buildings[j];
        if(b->kind!=B_DRILL||(f->item&&b->filter!=f->item))continue;
        Building *crate=bore_crate(g,b);
        if(!crate)continue;
        if(!selected||j==a->detail)selected=b;
        int i=seen++-a->scroll;
        if(i<0)continue;
        if(i>=rows){
            if(j>=a->detail)break;
            continue;
        }
        Rect row={x,list.y+i*pitch,r.w-11,pitch-5};
        bool active=j==a->detail||(a->detail<0&&seen==1);
        panel_box(c,row,over(a,row)?UI_HOVER:active?0x143946:UI_SHEET,active?CYAN:UI_EDGE);
        int mid=row.y+row.h/2;
        icon(c,b->filter,x+8,mid-17,34);
        fit(c,x+50,mid-20,r.w-199,BOLD,18,active?CYAN:WHITE,name_of(b->filter));
        char s[74];
        snprintf(s,sizeof s,"X %" PRId64 "    Y %" PRId64,b->x,b->y);
        fit(c,x+50,mid+2,r.w-199,MONO,14,MUTED,s);
        int fuel=stock_count(b,M_STEAM),stock=stock_count(crate,b->filter);
        snprintf(s,sizeof s,"%d",fuel);
        right_text(c,end-96,mid-9,MONO,17,fuel||b->fuel?WHITE:GOLD,s);
        snprintf(s,sizeof s,"%d",stock);
        right_text(c,end-24,mid-9,MONO,17,stock?GREEN:DIM,s);
        if(over(a,row))tip(a,name_of(b->filter),"Inspect the shaft at X %" PRId64 ", Y %" PRId64 ". Collection and refueling apply to all lines in the filter.",b->x,b->y);
        if(click(a,row)){
            selected=b;a->detail=j;a->modal=0;
            if(f->partial){
                bore_fleet(g,f->item,j,f);
                a->quoted_tick=g->s.p.elapsed;
            }
        }
    }
    if(selected)a->detail=(int)(selected-g->s.buildings);
    return selected;
}

static void service(App *a,Rect r,Rect site,Rect list){
    Game *g=a->g;
    Canvas *c=&a->screen;
    int x=r.x,bottom=r.y+r.h,end=x+r.w;
    BoreFleet *f=&a->bore_service;
    bool first=!f->lines||f->item!=a->selected;
    int period=a->paused?1:f->partial?90:f->lines<32?1:10;
    if(first||(!a->in.lc&&g->s.p.elapsed-a->quoted_tick>=(unsigned)period)){
        int start=first?a->detail:f->partial?f->next:f->start;
        bore_fleet(g,a->selected,start,f);
        a->quoted_tick=g->s.p.elapsed;
    }
    Rect rows=list;
    if(f->lines)rows.h-=104;
    Building *b=line_list(a,rows,f,first);
    BorePlan q={.item=a->selected};
    if(b){
        q.item=b->filter;q.x=b->x;q.y=b->y;q.dir=b->dir;
        q.depth=drill_depth(g,b);
        q.ore=bore_remaining(g,b,&q.first);
        if(camera_link(a,r,&q))return;
    }
    draw_bore_line(a,site,&q,b);
    int y=site.y+site.h+11;
    char s[156];
    if(!b){
        text(c,x,y,BOLD,21,CYAN,"No connected lines");
        fit(c,list.x,list.y+49,list.w,BOLD,19,WHITE,"Use a filtered bore, belt and field crate.");
        wrap(c,list.x,list.y+85,list.w,REG,17,MUTED,"The belt must carry the selected material away from the bore. Keep all three machines enabled.");
        if(action(a,(Rect){list.x,list.y+list.h-48,list.w,44},"Plan a line",CYAN,true))switch_page(a,PLAN);
    }else{
        snprintf(s,sizeof s,"%s    /    %d left in shaft    /    %" PRIu64 " mined",name_of(b->filter),q.ore,b->made);
        fit(c,x,y,site.w,BOLD,20,CYAN,s);
        const char *state=!q.ore?"No targets left in this shaft.":b->status==FULL?"Output full. Check the belt and crate.":
            !b->fuel&&!stock_count(b,M_STEAM)&&!b->level?"Out of steam. Refill the tank below.":
            a->paused?"Resume to mine.":b->status==WORKING?"Mining into the field crate.":"Waiting for the next cut.";
        fit(c,x,y+31,site.w,REG,17,MUTED,state);

        int top=rows.y+rows.h+7;
        box(c,list.x,top,list.w,1,UI_EDGE);
        snprintf(s,sizeof s,f->partial?"Partial survey   /   %d cuts found   /   %d steam in tanks":
            "%d left to mine    /    %d steam in tanks",f->ore,f->fuel);
        fit(c,list.x,top+11,list.w,BOLD,18,WHITE,s);
        if(f->partial)snprintf(s,sizeof s,"Select any line to scan it first. Survey advances every 3s.");
        else if(f->need)snprintf(s,sizeof s,"Refill needs %d steam. You can load %d now.",f->need,f->refill);
        else snprintf(s,sizeof s,"%s",f->ore?"The tanks have enough steam for the remaining cuts.":"No more fuel needed.");
        fit(c,list.x,top+41,list.w,REG,17,f->need?GOLD:MUTED,s);
        snprintf(s,sizeof s,"Shipping costs 1 steam per %d units, rounded up.",BORE_FREIGHT);
        fit(c,list.x,top+67,list.w,REG,17,MUTED,s);
    }
    panel_box(c,(Rect){x,bottom-78,r.w,78},UI_SHEET,UI_EDGE);
    int steam=inventory(g,M_STEAM);
    Rect collect={x+14,bottom-62,223,46},refill={x+247,bottom-62,205,46};
    snprintf(s,sizeof s,"Collect %d for %d steam",f->collect,f->shipping);
    bool take=action(a,collect,f->collect?s:"Collect",CYAN,f->collect>0);
    if(over(a,collect))tip(a,"Ship to pack","One steam per %d units, rounded up. %d stored. Your pack can take %d.",BORE_FREIGHT,f->stored,f->room);
    snprintf(s,sizeof s,"Refuel for %d steam",f->refill);
    bool fill=action(a,refill,f->refill?s:"Refuel",GOLD,f->refill>0);
    if(over(a,refill))tip(a,"Top up connected bores","Fill the tanks for surveyed cuts. %d steam needed. Each steam mines %d cells.",f->need,BORE_CUTS);
    snprintf(s,sizeof s,"%d %s    /    %d in crates    /    %d steam in pack",f->lines,f->lines==1?"line":"lines",f->stored,steam);
    fit(c,x+473,bottom-66,r.w-606,BOLD,18,WHITE,s);
    const char *hint=!f->lines?"Plan a line or change the filter.":f->stored>f->room?"Make room in the pack for the remaining cargo.":
        !steam&&(f->need||f->stored)?"Get steam to collect or refuel.":f->lines>=128&&!a->paused?"Pause to hold prices for all matching lines.":"Both actions apply to all lines in this filter.";
    fit(c,x+473,bottom-37,r.w-606,REG,17,MUTED,hint);
    if(button(a,(Rect){end-120,bottom-58,106,38},"Steam",BLUE,false)){pick_item(a,M_STEAM);return;}
    if(take||fill){
        const char *error=take?bore_collect(g,f):bore_refill(g,f);
        if(error)notice(g,GOLD,"%s",error);
        *f=(BoreFleet){0};
    }
}

void bore_panel(App *a,Rect area){
    if(a->sub==PICK){picker(a,area);return;}
    if(header(a,area))return;
    Rect site={area.x,area.y+54,area.w*54/100,area.h-213};
    Rect side={site.x+site.w+21,site.y,area.w-site.w-21,area.h-147};
    if(a->sub==SERVICE)service(a,area,site,side);
    else planner(a,area,site,side);
}
