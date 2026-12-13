#include "app.h"
#include "drones.h"
#include "sourcing.h"
#include <inttypes.h>

static bool region(Game *g,int i){
    return i>=0&&i<MAX_MARKS&&g->s.marks[i].active&&g->s.p.mark_radius[i]>0;
}
static void select_region(App *a,int i,Id suggested){
    Game *g=a->g;
    Wing *w=&g->s.p.wings[i];
    a->detail=i;
    a->selected=suggested&&wing_material(g,suggested)?suggested:w->raw;
    a->qty=a->selected==w->raw?w->goal:0;
    a->wing_once=a->selected==w->raw&&g->s.p.wing_lot[i];
    a->wing_step=a->selected==w->raw?g->s.p.wing_step[i]:0;
    a->ground_original=a->ground_moves=a->selected==w->raw?g->s.p.ground_moves[i]:0;
    a->quoted_ore=0;
    a->recipe=max_i(1,w->drones);
    a->editing=false;a->search[0]=0;a->sub=0;a->focus=0;
}
void choose_wing(App *a,int mark,Id suggested){
    open_panel(a,DISPATCHER);
    a->tab=3;a->detail=-1;a->sub=0;
    if(region(a->g,mark)){
        select_region(a,mark,suggested);
        for(int i=0;i<mark;i++)a->filter+=region(a->g,i);
    }
}

void mine_lot(App *a,int mark,Id raw,int amount){
    Game *g=a->g;
    if(mark<0||!region(g,mark))return;
    Wing *w=&g->s.p.wings[mark];
    choose_wing(a,mark,w->drones?0:raw);
    if(w->drones)return; // Never reconfigure a crew behind the player's back.
    int cap=storage_capacity(g,mined(raw));
    a->wing_once=true;a->qty=bound(amount,1,cap);
    a->recipe=bound(min_i(inventory(g,P_DRONE),a->qty),1,min_i(32,wing_limit(g)));
}
static void material_name(char *s,int size,Id id){
    if(has(id,VEIN))snprintf(s,size,"%s  /  %s",name_of(mat[id].base),name_of(id));
    else snprintf(s,size,"%s",name_of(id));
}
static void materials(App *a,Rect r){
    Game *g=a->g;Canvas *c=&a->screen;
    search_field(a,(Rect){r.x,r.y,r.w-96,38},"Find metal, ore or mineral");
    if(button(a,(Rect){r.x+r.w-90,r.y,90,38},"Back",MUTED,false)){
        a->sub=0;a->editing=false;a->search[0]=0;return;
    }
    Id ids[MAT_COUNT];int n=0;
    for(int pass=0;pass<2;pass++)for(Id id=1;id<MAT_COUNT;id++){
        if(has(id,VEIN)!=(pass==0)||!wing_material(g,id))continue;
        if(matches(name_of(id),a->search)||(has(id,VEIN)&&matches(name_of(mat[id].base),a->search)))ids[n++]=id;
    }
    textf(c,r.x,r.y+49,BOLD,15,CYAN,"%d MATERIALS",n);
    right_text(c,r.x+r.w-12,r.y+49,BOLD,15,MUTED,"IN PACK");
    if(!n){text(c,r.x,r.y+84,REG,18,MUTED,"No matching material at this research level.");return;}
    r.y+=76;r.h-=76;
    int rows=r.h/46;
    scroll_bar(a,r,n,rows,&a->scroll);
    for(int j=a->scroll;j<min_i(n,a->scroll+rows);j++){
        Id id=ids[j];bool current=a->selected==id;
        Rect b={r.x,r.y+46*(j-a->scroll),r.w-11,41};
        char s[96];material_name(s,sizeof s,id);
        panel_box(c,b,current?0x203b49:over(a,b)?UI_HOVER:UI_DARK,current?CYAN:UI_EDGE);
        icon(c,id,b.x+9,b.y+5,31);
        fit(c,b.x+53,b.y+10,b.w-170,BOLD,18,current?CYAN:WHITE,s);
        snprintf(s,sizeof s,"%d",inventory(g,mined(id)));
        right_text(c,b.x+b.w-10,b.y+12,MONO,16,MUTED,s);
        if(click(a,b)){
            if(a->selected!=id){
                Wing *w=&g->s.p.wings[a->detail];
                if(a->selected){
                    a->qty=id==w->raw?w->goal:0;
                    a->wing_once=id==w->raw&&g->s.p.wing_lot[a->detail];
                }
                a->wing_step=id==w->raw?g->s.p.wing_step[a->detail]:0;
                a->ground_original=a->ground_moves=id==w->raw?g->s.p.ground_moves[a->detail]:0;
                a->selected=id;
            }
            a->sub=0;a->editing=false;a->search[0]=0;return;
        }
    }
}
static Color signal_color(int status){
    if(status==W_PAUSED||status==W_READY)return MUTED;
    if(status==W_STOCK)return GREEN;
    if(status==W_FLY||status==W_MINING||status==W_SEARCH)return CYAN;
    return GOLD;
}
static void regions(App *a,Rect r,int *ids,int n){
    Game *g=a->g;Canvas *c=&a->screen;
    text(c,r.x,r.y+4,BOLD,23,WHITE,"Mining regions");
    if(button(a,(Rect){r.x+r.w-123,r.y,123,36},"M   Survey",BLUE,false)){
        open_panel(a,SURVEY);return;
    }
    r.y+=48;r.h-=48;
    // Text entry resets a->scroll. Keep the region list independent of searches.
    int rows=r.h/55,step=min_i(66,r.h/rows);
    scroll_bar(a,r,n,rows,&a->filter);
    for(int j=a->filter;j<min_i(n,a->filter+rows);j++){
        int i=ids[j];Wing *w=&g->s.p.wings[i];
        bool selected=i==a->detail;
        int status=w->hold&&!w->cargo?W_PAUSED:g->wing_status[i];
        Rect b={r.x,r.y+step*(j-a->filter),r.w-(n>rows?11:0),step-5};
        panel_box(c,b,selected?0x203b49:over(a,b)?UI_HOVER:UI_DARK,selected?CYAN:UI_EDGE);
        char s[100];
        snprintf(s,sizeof s,"%02d   %s",i+1,*g->s.p.mark_name[i]?g->s.p.mark_name[i]:"Mine");
        fit(c,b.x+59,b.y+6,b.w-204,BOLD,19,WHITE,s);
        int end=b.x+b.w-13;
        if(w->drones){
            icon(c,w->raw,b.x+10,b.y+9,38);
            right_text(c,end,b.y+7,BOLD,16,signal_color(status),wing_states[status]);
            int left=g->s.p.wing_lot[i];
            if(left>0&&!w->cargo)snprintf(s,sizeof s,"%d left",left);
            else if(left<0)snprintf(s,sizeof s,"Recall pending");
            else snprintf(s,sizeof s,"%d in transit",w->cargo);
            right_text(c,end,b.y+31,REG,15,MUTED,s);
            snprintf(s,sizeof s,"%d drone%s    /    %s",w->drones,w->drones==1?"":"s",name_of(w->raw));
        }else{
            icon(c,P_DRONE,b.x+10,b.y+9,38);
            right_text(c,end,b.y+16,BOLD,17,BLUE,"Unassigned");
            snprintf(s,sizeof s,"%d cells wide",2*wing_radius(g,i));
        }
        fit(c,b.x+59,b.y+29,b.w-190,REG,17,MUTED,s);
        if(click(a,b))select_region(a,i,0);
    }
}

// Horizontal position shows the fraction of the actual return trip completed.
static void route(Canvas *c,Rect r,Id ore,double progress,Color co,bool powered,double time){
    panel_box(c,r,UI_DARK,UI_EDGE);
    int left=r.x+46,right=r.x+r.w-46,y=r.y+r.h/2;
    for(int x=r.x+16;x<r.x+r.w-8;x+=16)
        for(int j=y-r.h/2+12;j<r.y+r.h-7;j+=16)px(c,x,j,UI_EDGE);
    int start=left+58,finish=right-58;
    int u=start+(int)((finish-start)*clamp(progress,0,1));
    for(int x=left+29;x<right-30;x+=9)box(c,x,y,5,2,x<u?co:UI_EDGE);
    if(ore){
        glow(c,left,y,33,tint_of(ore),63);
        icon(c,ore,left-20,y-20,40);
    }else{
        ring(c,left,y,13,MUTED);
        line(c,left-18,y,left+18,y,BLUE);
        line(c,left,y-18,left,y+18,BLUE);
    }
    glow(c,u,y,27,co,68);
    icon(c,P_DRONE,u-23,y-23,46);
    machine_art(c,B_DEPOT,right-22,y-22,44,0,0,time,powered,0);
}
static double progress_of(Game *g,int i,int power,double *remaining){
    Wing *w=&g->s.p.wings[i];
    int ticks=(g->s.p.elapsed+MAX_MARKS-i)%MAX_MARKS;
    *remaining=w->travel;
    if(w->travel&&power==100)*remaining-=(double)ticks/MAX_MARKS;
    return w->cargo&&w->flight?1.-*remaining/w->flight:0;
}

void drone_run(App *a,Rect rect,int i){
    Game *g=a->g;
    int dock=g->wing_dock[i];
    int power=dock>=0&&dock<g->s.used?g->s.buildings[dock].fraction:0;
    double remaining;
    double f=progress_of(g,i,power,&remaining);
    route(&a->screen,rect,g->s.p.wings[i].raw,f,signal_color(g->wing_status[i]),power>0,a->time);
}

static void telemetry(App *a,Rect r,int depot){
    Game *g=a->g;Canvas *c=&a->screen;int i=a->detail;
    Wing *w=&g->s.p.wings[i];Mark m=g->s.marks[i];
    int side=wing_radius(g,i)*2,area=side*side;
    int x=r.x,y=r.y,end=x+r.w;
    char s[128];
    snprintf(s,sizeof s,"REGION %02d    /    %d x %d",i+1,side,side);
    fit(c,x,y,r.w/2,BOLD,16,CYAN,s);
    snprintf(s,sizeof s,"X %" PRId64 "    Y %" PRId64,m.x,m.y);
    right_text(c,end,y,MONO,width(MONO,15,s)>r.w/2?11:15,MUTED,s);
    int state=g->wing_status[i];
    Color co=signal_color(state);
    int power=depot>=0?g->s.buildings[depot].fraction:0;
    // Interpolate between simulation cycles so even a single-cycle trip is visible.
    double remaining;
    double f=progress_of(g,i,power,&remaining);
    route(c,(Rect){x,y+27,r.w,r.h-94},w->drones?w->raw:a->selected,f,co,power>0,a->time);
    y+=r.h-56;
    if(w->cargo){
        snprintf(s,sizeof s,"%d %s in transit",w->cargo,name_of(mined(w->raw)));
        fit(c,x,y,r.w-160,BOLD,17,WHITE,s);
        snprintf(s,sizeof s,"%.1f s at full power",remaining*MAX_MARKS/30.);
        right_text(c,end,y,BOLD,16,co,s);
    }else{
        snprintf(s,sizeof s,"%d / %d cells in scan",w->scanned,area);
        fit(c,x,y,r.w-146,BOLD,17,WHITE,s);
        right_text(c,end,y,BOLD,16,co,w->drones?wing_states[w->hold?W_PAUSED:state]:"Standby");
    }
    bar(c,(Rect){x,y+24,r.w,4},w->cargo?(float)f:(float)w->scanned/area,co);
    int lot=g->s.p.wing_lot[i];
    if(lot)snprintf(s,sizeof s,"Delivered   %d / %d",w->goal-max_i(0,lot),w->goal);
    else if(w->drones)snprintf(s,sizeof s,"Recovered   %" PRIu64,w->recovered);
    else snprintf(s,sizeof s,"No crew assigned");
    fit(c,x,y+36,r.w/2,REG,16,MUTED,s);
    snprintf(s,sizeof s,"Charge   %d cuts",w->charge);
    right_text(c,end,y+36,REG,16,MUTED,s);
    if(over(a,r))tip(a,"Region coverage","Search resets after each hit. Drones scan the central %d cells of this %lld-cell wide region. Maximum depot range is %d cells.",side,2LL*g->s.p.mark_radius[i],wing_reach(g));
}

static void briefing(App *a,Rect l,Rect r,bool unlocked_drones){
    Canvas *c=&a->screen;Game *g=a->g;
    int x=l.x,y=l.y,w=l.w,gap=(l.h-440)/5;
    text(c,x,y,BOLD,28,WHITE,"Remote mining");
    wrap(c,x,y+44,w,REG,19,MUTED,"Send survey drones to a deposit. Each drone cuts real cells and carries the material to a powered construction depot.");
    route(c,(Rect){x,y+131+gap,w,94+gap},M_CU_ORE,.51,CYAN,true,a->time);
    text(c,x,y+250+3*gap,BOLD,16,CYAN,"MARK A REGION");
    wrap(c,x,y+276+3*gap,w,REG,18,WHITE,unlocked_drones?
         "Click a deposit in Survey. Save the pin in an empty waypoint slot. Press + beside Point to set the width.":
         "In Survey, an empty waypoint slot saves your robot's position. Press + beside Point to set the width. Research lets you mark distant deposits.");
    if(button(a,(Rect){x,y+l.h-44,w,44},"M    Open Survey",BLUE,false)){
        open_panel(a,SURVEY);return;
    }
    x=r.x;y=r.y;w=r.w;
    text(c,x,y+5,BOLD,21,WHITE,"Flight requirements");
    const char *titles[]={techs[T_DRONES].name,machines[B_DEPOT].name,name_of(P_DRONE),name_of(P_BATTERY)};
    char dock[108],crew[108],pack[108];
    snprintf(dock,sizeof dock,"Build and power a depot within %d cells of the centre of your region.",wing_reach(g));
    if(unlocked_drones)snprintf(crew,sizeof crew,"Assign up to %d drones per region. Recall them to use them elsewhere.",wing_limit(g));
    else snprintf(crew,sizeof crew,"Fabricate survey drones. Assign them to one material in each region.");
    snprintf(pack,sizeof pack,"Drones use one cell pack automatically for every %d cuts. Unused charge stays with the region.",wing_pack(g));
    const char *notes[]={"Unlock mining flights and construction depots.",dock,crew,pack};
    for(int j=0;j<4;j++){
        int yy=y+46+(r.h-46)*j/4;
        int n=j==1?g->placed[B_DEPOT]:inventory(g,j==2?P_DRONE:P_BATTERY);
        bool ready=j?n>0:unlocked_drones;
        Rect b={x,yy,w,39};
        panel_box(c,b,over(a,b)?UI_HOVER:UI_SHEET,UI_EDGE);
        if(j==1)machine_art(c,B_DEPOT,x+7,yy+5,29,0,0,a->time,false,0);
        else icon(c,j==0?P_CHIP:j==2?P_DRONE:P_BATTERY,x+7,yy+5,29);
        fit(c,x+47,yy+9,w-191,BOLD,18,WHITE,titles[j]);
        char s[64];
        if(!j)snprintf(s,sizeof s,"%s   >",ready?"Unlocked":"Research");
        else snprintf(s,sizeof s,"%d %s   >",n,j==1?"built":"in pack");
        right_text(c,x+w-12,yy+10,BOLD,16,ready?GREEN:GOLD,s);
        wrap(c,x+3,yy+46,w-6,REG,17,MUTED,notes[j]);
        if(click(a,b)){
            if(!j)pick_tech(a,T_DRONES);
            else if(j==1)pick_building(a,B_DEPOT);
            else pick_item(a,j==2?P_DRONE:P_BATTERY);
            return;
        }
    }
}

static void crew_size(App *a,Rect r){
    Game *g=a->g;Canvas *c=&a->screen;
    Wing *w=&g->s.p.wings[a->detail];
    int x=r.x,y=r.y,limit=wing_limit(g),n=a->recipe;
    int available=min_i(limit,w->drones+inventory(g,P_DRONE));
    textf(c,x,y,BOLD,15,CYAN,"DRONES    /    MAX %d",limit);
    int step=a->in.shift?10:1;
    y+=23;
    if(button(a,(Rect){x,y,46,35},"-",WHITE,false))n-=step;
    if(button(a,(Rect){x+r.w-286,y,46,35},"+",WHITE,false))n+=step;
    if(button(a,(Rect){x+r.w-232,y,70,35},"x 2",WHITE,false))n*=2;
    if(button(a,(Rect){x+r.w-155,y,70,35},"Half",WHITE,false))n/=2;
    if(button(a,(Rect){x+r.w-78,y,78,35},"All",BLUE,false))n=available;
    a->recipe=bound(n,1,limit);
    char s[96];
    snprintf(s,sizeof s,"%d",a->recipe);
    center(c,(Rect){x+46,y,r.w-332,35},MONO,20,GOLD,s);
    snprintf(s,sizeof s,"+%d W on depot grid",wing_watts(a->recipe));
    right_text(c,x+r.w,r.y,BOLD,16,BLUE,s);
    if(over(a,r))tip(a,"Total drones on this route","Shift changes the count by ten. All assigns every available drone up to %d. Lower the count to return drones to your pack.",limit);
}
static int age_shortage(App *a,Id id){
    Game *g=a->g;
    if(!id||!a->wing_once||g->s.p.won||g->s.p.wings[a->detail].drones)return 0;
    if(id!=a->quoted_ore||g->s.p.elapsed-a->quoted_tick>=30){
        Sourcing sources;age_sourcing(g,&sources);
        a->age_lot=0;
        for(int i=0;i<sources.count;i++)if(sources.rows[i].id==id){
            a->age_lot=sources.rows[i].missing;
            break;
        }
        a->quoted_tick=g->s.p.elapsed;a->quoted_ore=id;
    }
    return a->age_lot;
}
static void ground_controls(App *a,int x,int y,int w,const char *stock){
    Game *g=a->g;
    int i=a->detail;
    // Show the live balance as a route advances. Never restore a spent move
    // when the player changes only the lot size or crew count.
    int live=g->s.p.wings[i].raw==a->selected?g->s.p.ground_moves[i]:0;
    if(a->ground_moves==a->ground_original)a->ground_moves=live;
    a->ground_original=live;
    int m=a->ground_moves;
    Rect dir={x,y,105,24},cap={x+111,y,w-111,24};
    if(button(a,dir,m>0?"East  >":m<0?"<  West":"Stay here",GOLD,m!=0))
        a->ground_moves=m>0?-m:m<0?0:4;
    if(over(a,dir))tip(a,"Move when empty","Move this pin east or west after a full search. Each move needs a powered depot and consumes one spare pack. Set the limit beside the direction.");
    if(m){
        int count=abs(m);
        char s[44];
        snprintf(s,sizeof s,"%d move%s",count,count==1?"":"s");
        if(button(a,cap,s,GOLD,false)){
            int n=count<4?4:count<16?16:count<64?64:1;
            a->ground_moves=m<0?-n:n;
        }
        if(over(a,cap))tip(a,"Limit for this crew","Choose 1, 4, 16 or 64 moves. One pack per move, plus cutting costs. Unused moves cost nothing. %s.",stock);
    }else fit(&a->screen,cap.x+1,y+4,cap.w-1,BOLD,15,MUTED,stock);
}
static void stock_target(App *a,Rect r){
    Canvas *c=&a->screen;Game *g=a->g;
    int x=r.x,y=r.y,w=r.w;
    Id id=mined(a->selected);
    int cap=storage_capacity(g,id),stock=inventory(g,id);
    Rect once={x,y-4,103,24},standing={x+109,y-4,98,24};
    if(button(a,once,"Mine once",CYAN,a->wing_once)&&!a->wing_once){
        a->wing_once=true;
        if(!a->qty)a->qty=min_i(cap,128);
    }
    if(button(a,standing,"Restock",BLUE,!a->wing_once))a->wing_once=false;
    if(over(a,once))tip(a,"Mine once","Gather this many new units regardless of stock. Drones return to your pack after unloading.");
    if(over(a,standing))tip(a,"Restock","Keep this many units available. Drones stay deployed and resume when stock falls.");
    char s[96];
    if(id)snprintf(s,sizeof s,"%d / %d in pack",stock,cap);
    else snprintf(s,sizeof s,"Optional");
    Pos sector;
    if(wing_belt(g,a->detail,a->selected,&sector)>=0){
        Rect move={x+213,y-4,115,24};
        if(button(a,move,a->wing_step>0?"Sector +":a->wing_step<0?"Sector -":"Stay here",GOLD,a->wing_step!=0))
            a->wing_step=a->wing_step==0?1:a->wing_step==1?-1:0;
        if(over(a,move))tip(a,"Follow the belt","After depletion, move this waypoint to the next unmarked sector for one pack. Requires a powered depot in range. Click to change direction.");
        fit(c,x+337,y,w-337,BOLD,15,MUTED,s);
    }else if(ground_region(g,a->detail)){
        a->wing_step=0;
        ground_controls(a,x+213,y-4,w-213,s);
    }else{
        a->wing_step=a->ground_moves=0;
        fit(c,x+220,y,w-220,BOLD,16,MUTED,s);
    }
    y+=23;
    int n=a->qty,step=a->in.shift?100:1;
    Rect input={x+51,y,w-342,35};
    if(!a->sub){
        if(click(a,input)){a->search[0]=0;a->focus=1;a->editing=true;}
        else if(a->editing&&a->in.lc&&!over(a,input))a->editing=false;
        if(a->focus){
            int k=0;
            for(int j=0;a->search[j]&&k<9;j++){
                if(a->search[j]>='0'&&a->search[j]<='9')a->search[k++]=a->search[j];
            }
            a->search[k]=0;
            if(k)n=atoi(a->search);
            if(n>cap)snprintf(a->search,sizeof a->search,"%d",cap);
            if(!a->editing)a->focus=0;
        }
    }
    if(button(a,(Rect){x,y,46,35},"-",WHITE,false))n-=step;
    if(button(a,(Rect){x+w-286,y,46,35},"+",WHITE,false))n+=step;
    if(button(a,(Rect){x+w-232,y,70,35},"+100",WHITE,false))n+=100;
    int forecast=age_shortage(a,id);
    Rect bigger={x+w-155,y,70,35};
    if(forecast>0){
        char count[20];count_text(count,sizeof count,forecast);
        snprintf(s,sizeof s,"Age %s",count);
        if(button(a,bigger,s,CYAN,false))n=min_i(forecast,max_i(1,free_space(g,id)));
        if(over(a,bigger))tip(a,"Gather for this age","Estimate for remaining studies, machines and Hub delivery. %d more %s. Capped at free storage. Click to set the lot.",forecast,name_of(id));
    }else if(button(a,bigger,"+1k",WHITE,false))n+=1000;
    if(button(a,(Rect){x+w-78,y,78,35},a->wing_once?"x 2":"Fill",BLUE,n==0))
        n=a->wing_once?min_i(cap,n*2):0;
    a->qty=bound(n,a->wing_once,cap);
    bool edit=a->editing&&!a->sub;
    panel_box(c,input,UI_DARK,edit?CYAN:over(a,input)?BLUE:UI_EDGE);
    if(edit)snprintf(s,sizeof s,"%.9s|",a->search);
    else if(a->qty)snprintf(s,sizeof s,"%d",a->qty);
    else snprintf(s,sizeof s,"Fill pack");
    center(c,input,MONO,18,GOLD,s);
    int lot=g->s.p.wing_lot[a->detail];
    Wing *wing=&g->s.p.wings[a->detail];
    int have=a->wing_once?(lot&&wing->raw==a->selected?wing->goal-max_i(lot,0):0):stock;
    bar(c,(Rect){x,y+43,w,5},(float)have/(a->qty?a->qty:cap),GREEN);
    if(over(a,input))tip(a,"Set quantity","Click the number to type an exact quantity. Hold Shift to adjust by 100.");
}

static bool supply(App *a,Rect r,Id item,const char *name,bool missing){
    char s[72];
    snprintf(s,sizeof s,"%d %s  >",inventory(a->g,item),name);
    bool hit=button(a,r,"",missing?GOLD:BLUE,false);
    icon(&a->screen,item,r.x+7,r.y+4,26);
    center(&a->screen,(Rect){r.x+34,r.y,r.w-39,r.h},BOLD,16,missing?GOLD:WHITE,s);
    if(hit)pick_item(a,item);
    return hit;
}
static void controls_for_region(App *a,Rect r,int depot){
    Game *g=a->g;Canvas *c=&a->screen;
    int i=a->detail,x=r.x,y=r.y,width=r.w,bottom=y+r.h;
    Wing *w=&g->s.p.wings[i];
    int gap=(r.h-440)/6;
    char s[144];
    Rect target={x,y,width,60};
    panel_box(c,target,over(a,target)?UI_HOVER:UI_SHEET,a->sub?CYAN:UI_EDGE);
    if(a->selected)material_name(s,sizeof s,a->selected);
    else snprintf(s,sizeof s,"Choose material");
    icon(c,a->selected?a->selected:P_DRONE,x+10,y+9,42);
    textf(c,x+65,y+5,BOLD,14,CYAN,"REGION %02d    /    MATERIAL",i+1);
    fit(c,x+65,y+24,width-174,BOLD,22,WHITE,s);
    right_text(c,x+width-14,y+19,BOLD,17,BLUE,a->sub?"Back":a->selected?"Change  >":"Search  >");
    if(click(a,target)){
        a->sub=!a->sub;a->editing=a->sub;a->scroll=0;a->focus=0;a->search[0]=0;
    }
    crew_size(a,(Rect){x,y+73+gap,width,58});
    stock_target(a,(Rect){x,y+143+gap*2,width,72});
    int in_pack=inventory(g,P_DRONE),packs=automation_stock(g,P_BATTERY);
    bool short_crew=a->recipe>w->drones+in_pack;
    Rect drones={x,y+226+gap*3,width/2-4,34};
    Rect cells={x+width/2+4,drones.y,width/2-4,34};
    if(supply(a,drones,P_DRONE,"drones in pack",short_crew))return;
    if(supply(a,cells,P_BATTERY,"cell packs",!packs&&!w->charge))return;
    if(over(a,cells))tip(a,"Automatic refills","One cell pack pays for %d cuts. Spare charge stays in this region after recall.",wing_pack(g));
    Rect dock={x,y+268+gap*4,width,34};
    bool deep=ground_region(g,i)&&unlocked(g,T_DRONES);
    if(deep){
        dock.w-=154;
        Rect drop={x+width-146,dock.y,146,34};
        if(button(a,drop,"Deep station",BLUE,false)){probe_view(a,i,a->selected);return;}
        if(over(a,drop))tip(a,"Build near this waypoint","Review the site and cost of sending a depot and generator underground.");
    }
    Building *b=depot<0?NULL:&g->s.buildings[depot];
    if(b){
        Mark m=g->s.marks[i];
        snprintf(s,sizeof s,deep?"Depot %d   /   %.0f of %d   /   %d%%":"Depot %d    /    %.0f of %d cells    /    %d%% power",depot+1,
                 hypot(b->x+8-m.x,b->y+8-m.y),wing_reach(g),b->fraction);
        if(over(a,dock))tip(a,"Nearest powered depot","X %" PRId64 "    Y %" PRId64 "    /    The depot moves cargo into your pack.",b->x,b->y);
    }else snprintf(s,sizeof s,deep?"Depot needed within %d":"Build a depot within %d cells  >",wing_reach(g));
    if(button(a,dock,s,b&&b->fraction?GREEN:GOLD,false)){
        if(b){open_panel(a,STATION);a->selected=depot;}
        else pick_building(a,B_DEPOT);
        return;
    }
    machine_art(c,B_DEPOT,x+8,dock.y+4,26,0,0,a->time,b&&b->fraction,0);
    int radius=wing_radius(g,i);
    bool exhausted=w->scanned==4*radius*radius;
    bool switching=w->drones&&a->selected!=w->raw;
    bool once=g->s.p.wing_lot[i]!=0;
    bool new_goal=once!=a->wing_once||a->qty!=w->goal;
    bool changed=a->recipe!=w->drones||new_goal||switching||a->wing_step!=g->s.p.wing_step[i]||
        a->ground_moves!=g->s.p.ground_moves[i];
    bool need_return=w->cargo&&(switching||a->recipe<w->cargo||(a->wing_once&&new_goal));
    const char *hint=NULL;
    if(!b)hint="Build or enable a construction depot near the pin.";
    else if(!b->fraction)hint="Connect the depot to a working power grid.";
    else if(g->s.p.wing_lot[i]<0)hint="Delivery complete. Make room for the returning drones.";
    else if(g->wing_status[i]==W_FULL)hint="Make room in your pack or unload the depot.";
    else if(need_return)hint="Pause and unload before changing material or recalling carriers.";
    else if(w->cargo&&w->hold)hint="Paused. Drones will unload before you can recall them.";
    else if(short_crew)hint="Fabricate more survey drones or reduce the crew.";
    else if(g->wing_status[i]==W_FUEL&&(g->s.p.refinery_guard&(1<<i)))
        hint="Waiting for packs. This crew leaves two spare for the refinery.";
    else if(g->wing_status[i]==W_RANGE)hint=g->s.p.ground_moves[i]?
        "Route blocked. Power a depot near the next region.":"Route blocked. Power a depot near the next unmarked sector.";
    else if(exhausted&&!switching&&!a->wing_step&&!a->ground_moves)hint=ground_region(g,i)?
        "Empty. Choose East or West above and apply to keep mining.":"No matches left. Rescan or choose another material.";
    else if(exhausted&&a->ground_moves&&!packs)hint="A move needs a cell pack above your reserve.";
    else if(!packs&&!w->charge)hint=g->s.p.reserve_packs?"Only reserve packs left. Lower the reserve or make more.":"Fabricate a cell pack to power the cutters.";
    else if(w->hold)hint="Paused. Resume to start cutting again.";
    if(!hint&&a->ground_moves){
        Point dest;
        if(ground_next(g,i,a->ground_moves,&dest))
            snprintf(s,sizeof s,"Next X %lld   /   1 spare pack per move   /   %d cuts per pack",(long long)dest.x,wing_pack(g));
        else hint="No open region in this direction.";
    }else if(!hint&&a->wing_step){
        snprintf(s,sizeof s,"Move this mark %s on depletion. Costs 1 pack per move.",a->wing_step>0?"east":"west");
    }else if(!hint&&a->wing_once){
        int left=once&&!new_goal&&!switching?g->s.p.wing_lot[i]:a->qty;
        int need=max_i(0,left-w->cargo-w->charge);
        int fuel=(need+wing_pack(g)-1)/wing_pack(g);
        snprintf(s,sizeof s,"%d more pack%s for this batch. Drones return after delivery.",fuel,fuel==1?"":"s");
    }else if(!hint)snprintf(s,sizeof s,"Each cell pack powers %d cuts. Drones refill automatically.",wing_pack(g));
    fit(c,x,y+314+gap*5,width,REG,17,hint?GOLD:MUTED,hint?hint:s);
    if(w->drones){
        int span=(width+6)/3;
        Rect pause={x,bottom-89,span-6,36},scan={x+span,pause.y,span-6,36},recall={x+2*span,pause.y,span-6,36};
        if(button(a,pause,w->hold?"Resume":"Pause",BLUE,w->hold))w->hold=!w->hold;
        if(over(a,pause))tip(a,"Pause mining","Loaded drones still fly back and unload.");
        Pos next;
        int site=g->wing_status[i]==W_RANGE?wing_destination(g,i,&next):-1;
        if(site>=0){
            if(action(a,scan,"Add outpost",GOLD,true)){open_outposts(a,site,next,i);return;}
            if(over(a,scan))tip(a,"Extend this route","Build a depot at %s sector %lld. Crews in range resume as soon as the new grid comes online.",asteroids[site].name,(long long)next);
        }else if(g->wing_status[i]==W_RANGE&&g->s.p.ground_moves[i]){
            Point q;
            if(ground_next(g,i,g->s.p.ground_moves[i],&q)){
                if(action(a,scan,"View next",GOLD,true)){
                    select_tool(a,DRILL,0);focus_camera(a,q.x,q.y);return;
                }
                if(over(a,scan))tip(a,"Next region","Center the view on %lld, %lld. Bring a depot online in range to resume.",(long long)q.x,(long long)q.y);
            }
        }else{
            if(action(a,scan,"Rescan",CYAN,exhausted))wing_rescan(g,i);
            if(over(a,scan))tip(a,"Rescan exhausted region","Restart the search if new material has moved into the region.");
        }
        if(button(a,recall,"Recall",RED,false)){
            if(w->cargo)w->hold=1;
            const char *error=wing_recall(g,i);
            if(error)notice(g,GOLD,"%s",error);
            else {notice(g,CYAN,"Drones returned to pack.");select_region(a,i,a->selected);}
            return;
        }
        if(over(a,recall))tip(a,"Return drones to pack","If drones are carrying cargo, Recall pauses mining. Select Recall again after unloading.");
    }else{
        snprintf(s,sizeof s,"One drone carries one unit per trip. Maximum range is %d cells.",wing_reach(g));
        fit(c,x,bottom-81,width,REG,17,MUTED,s);
    }
    if(!a->selected)snprintf(s,sizeof s,"Choose material");
    else if(!b&&!w->drones)snprintf(s,sizeof s,"Build depot");
    else if(short_crew)snprintf(s,sizeof s,"Find survey drones");
    else if(need_return)snprintf(s,sizeof s,"Waiting for cargo");
    else if(w->drones)snprintf(s,sizeof s,"%s",changed?"Apply changes":"Up to date");
    else snprintf(s,sizeof s,"Deploy %d drone%s",a->recipe,a->recipe==1?"":"s");
    if(action(a,(Rect){x,bottom-44,width,44},s,GOLD,changed&&!need_return&&!a->sub)){
        if(!a->selected){a->sub=1;a->scroll=0;a->editing=true;a->search[0]=0;return;}
        if(!b&&!w->drones){pick_building(a,B_DEPOT);return;}
        if(short_crew){pick_item(a,P_DRONE);return;}
        const char *error=wing_order(g,i,a->selected,a->recipe,a->qty,a->wing_once);
        if(error)notice(g,RED,"%s",error);
        else{
            g->s.p.wing_step[i]=a->wing_step;
            const char *err=wing_roam(g,i,a->ground_moves);
            if(err){notice(g,GOLD,"%s",err);return;}
            a->ground_original=a->ground_moves;
            notice(g,CYAN,"Region %02d    /    %d assigned    /    %s",i+1,w->drones,name_of(w->raw));
        }
    }
}
void drone_panel(App *a,Rect l,Rect r){
    Game *g=a->g;
    int ids[MAX_MARKS],n=0;
    for(int i=0;i<MAX_MARKS;i++)if(region(g,i))ids[n++]=i;
    if(!n||!unlocked(g,T_DRONES)){
        briefing(a,l,r,unlocked(g,T_DRONES));return;
    }
    if(!region(g,a->detail)){select_region(a,ids[0],0);a->filter=0;}
    int h=158+(l.h-440)/3;
    bool picking=a->sub;
    if(picking)materials(a,l);
    else regions(a,(Rect){l.x,l.y,l.w,l.h-h-12},ids,n);
    if(a->panel!=DISPATCHER)return;
    int depot=wing_depot(g,a->detail);
    if(!picking)telemetry(a,(Rect){l.x,l.y+l.h-h,l.w,h},depot);
    controls_for_region(a,r,depot);
}
