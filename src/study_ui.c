#include "app.h"
#include "procure.h"
#include "studies.h"
#include "study_art.h"
#include "drones.h"

// The panel holds a draft goal and a selection within its cost preview.
// Only Start and Stop change the active program.
static void choose_goal(App *a,int goal){
    a->selected=goal;
    a->age=studies_age(goal);
    a->detail=goal<TECH_COUNT?goal:a->age*8;
    a->focus=a->scroll=a->tab=a->modal=0;
}

void study_view(App *a,int tech){
    const Studies *s=&a->g->s.p.studies;
    open_panel(a,RESEARCH);
    a->sub=7;
    a->age=rank_of(a->g);
    choose_goal(a,s->running?s->goal:tech>0&&tech<TECH_COUNT?tech:STUDY_HUB+a->age);
}

static const char *goal_name(int goal){
    return goal<TECH_COUNT?techs[goal].name:goal<STUDY_AGE?stages[studies_age(goal)].name:"Entire age";
}

// A disabled station can be inspected to turn it back on.
static int station(Game *g,int kind){
    int site=kind==B_COMPUTER?studies_computer(g):-1;
    if(site>=0||!g->placed[kind])return site;
    for(int i=0;i<g->s.used;i++){
        Building *b=&g->s.buildings[i];
        if(b->kind!=kind||b->ghost)continue;
        if(!b->disabled)return i;
        if(site<0)site=i;
    }
    return site;
}

static void visit(App *a,int kind,int site){
    if(site>=0){open_panel(a,STATION);a->selected=site;}
    else if(!unlocked(a->g,machines[kind].tech))pick_tech(a,machines[kind].tech);
    else pick_building(a,kind);
}

static void hardware(App *a,Rect r,int kind){
    Game *g=a->g;
    Canvas *c=&a->screen;
    int i=station(g,kind),n=min_i(r.h-6,42),cy=r.y+r.h/2;
    Building *b=i>=0?&g->s.buildings[i]:NULL;
    bool cpu=kind==B_COMPUTER,ok=b&&!b->disabled&&(!cpu||studies_speed(g));
    Color ink=ok?CYAN:GOLD;
    char state[64];
    if(!b)snprintf(state,sizeof state,"%s",unlocked(g,machines[kind].tech)?"Build":"Unlock");
    else if(b->disabled)snprintf(state,sizeof state,"Off");
    else if(cpu)snprintf(state,sizeof state,"%d W   %d%%",watts_used(b),b->fraction);
    else snprintf(state,sizeof state,"Online");
    panel_box(c,r,over(a,r)?UI_HOVER:UI_SHEET,over(a,r)?ink:UI_EDGE);
    machine_art(c,kind,r.x+6,cy-n/2,n,0,b?b->level:0,a->prefs.reduced?0:a->time,ok,0);
    fit(c,r.x+n+14,cy-10,r.w-n-50-width(BOLD,16,state),BOLD,18,WHITE,cpu?"Mainframe":"Research bench");
    right_text(c,r.x+r.w-27,cy-9,BOLD,16,ink,state);
    right_text(c,r.x+r.w-9,cy-10,BOLD,18,MUTED,">");
    if(over(a,r)){
        if(!b&&!unlocked(g,machines[kind].tech))tip(a,machines[kind].name,"First study %s.",techs[machines[kind].tech].name);
        else if(cpu)tip(a,b?"Inspect mainframe":"Build mainframe","The fastest powered unit runs one study. At full power grades 0 to 3 give 2x, 4x, 8x and 16x speed for 32, 64, 128 and 256 W.");
        else tip(a,b?"Inspect bench":"Build bench","Keep a research bench enabled while the program runs.");
    }
    if(click(a,r))visit(a,kind,i);
}

static int study_wing(Game *g){
    for(int i=0;i<MAX_MARKS;i++){
        const Wing *wing=&g->s.p.wings[i];
        if(wing->drones&&mined(wing->raw)==g->study_item)return i;
    }
    return -1;
}

static bool mine_status(Game *g){
    return g->s.p.study_mine&&!g->s.p.research&&g->study_hold&&studies_speed(g)&&has_lab(g);
}

static void dashboard(App *a,Rect r,int left,int right,const char *block){
    Game *g=a->g;
    Progress *p=&g->s.p;
    Canvas *c=&a->screen;
    bool running=p->studies.running;
    int t=p->research,speed=studies_speed(g);
    bool busy=t&&running&&p->studies.managed&&speed&&first_machine(g,B_LAB);
    panel_box(c,r,0x0a1524,0x365676);
    study_art(c,(Rect){r.x+2,r.y+2,left-3,r.h-4},a->prefs.reduced?0:a->time,speed,busy);
    int x=r.x+left+14,w=r.w-left-right-32,y=r.y+r.h/2;
    char s[128];
    Color lamp=running?CYAN:MUTED;
    disk(c,x+5,y-32,4,lamp);
    if(running)glow(c,x+5,y-32,14,lamp,76);
    snprintf(s,sizeof s,"RESEARCH MAINFRAME   /   PROGRAM %s",running?"ON":"OFF");
    fit(c,x+17,y-41,w-17,BOLD,15,lamp,s);
    snprintf(s,sizeof s,"%.2fx",speed/100.);
    right_text(c,x+w,y-19,MONO,22,speed?CYAN:DIM,s);
    if(over(a,(Rect){x+w-81,y-22,81,30}))tip(a,"Mainframe speed","The fastest powered mainframe runs one automatic study at a time. Low power reduces speed. Manual studies run at 1x.");
    int next=running?studies_next(g):0;
    fit(c,x,y-22,w-width(MONO,22,s)-12,BOLD,26,WHITE,
        t?techs[t].name:next?techs[next].name:goal_name(a->selected));
    const char *state=running?studies_status(g):block?block:t?"Manual study in progress":
        !speed?"Supply power to run the program":"Choose a goal, then start the program";
    char hold[120];
    if(mine_status(g)){
        int i=study_wing(g);
        if(g->study_fix==STUDY_STATION){
            int kind=g->study_station;
            snprintf(hold,sizeof hold,"%s %s",g->placed[kind]?"Power":"Build",machines[kind].name);
        }else if(g->study_fix==STUDY_MINE&&i>=0&&p->wing_lot[i]>0){
            const Wing *wing=&p->wings[i];
            snprintf(hold,sizeof hold,"%s %s   %d / %d",state,name_of(g->study_item),wing->goal-p->wing_lot[i],wing->goal);
        }else snprintf(hold,sizeof hold,"%s   /   %s",state,name_of(g->study_item));
        state=hold;
    }else if(running&&!busy&&!t&&speed&&has_lab(g)&&g->study_recipe>=0&&g->study_recipe<recipe_count){
        const Recipe *recipe=&recipes[g->study_recipe];
        if(g->study_status==D_STATION||g->study_status==D_OFF||g->study_status==D_LINK){
            snprintf(hold,sizeof hold,"%s %s",g->study_status==D_STATION?"Build":g->study_status==D_LINK?"Link Dispatch on":"Enable or power",machines[recipe->machine].name);
            state=hold;
        }else if(g->study_status==D_MISSING||g->study_status==D_RUNNING){
            snprintf(hold,sizeof hold,"%s   /   %s",state,name_of(recipe->out.id));
            state=hold;
        }
    }
    if(t){
        float done=1-p->research_left/(float)max_i(1,research_cost(g,t));
        bar(c,(Rect){x,y+36,w,4},done,BLUE);
        snprintf(s,sizeof s,"%d%%",(int)(100*done));
        right_text(c,x+w,y+10,MONO,16,BLUE,s);
        w-=50;
    }
    fit(c,x,y+10,w,BOLD,17,busy?GREEN:mine_status(g)&&g->study_fix==STUDY_MINE?CYAN:block||!speed||running?GOLD:MUTED,state);
    int h=(r.h-22)/2;
    hardware(a,(Rect){r.x+r.w-right,r.y+8,right-9,h},B_COMPUTER);
    if(a->panel==RESEARCH&&a->sub==7)hardware(a,(Rect){r.x+r.w-right,r.y+14+h,right-9,h},B_LAB);
}

static void goals(App *a,Rect r){
    Canvas *c=&a->screen;
    Game *g=a->g;
    bool locked=g->s.p.studies.running;
    int x=r.x,y=r.y,w=r.w;
    Rect prev={x,y,34,32},next={x+w-34,y,34,32};
    bool back=button(a,prev,"<",MUTED,false)||key(a,SDL_SCANCODE_LEFT);
    bool forward=button(a,next,">",MUTED,false)||key(a,SDL_SCANCODE_RIGHT);
    if(!locked&&(back||forward)){
        int age=(a->age+TIERS+forward-back)%TIERS;
        choose_goal(a,(a->selected>=STUDY_AGE?STUDY_AGE:STUDY_HUB)+age);
    }
    center(c,(Rect){x+37,y,w-74,32},BOLD,20,a->age>rank_of(g)?GOLD:WHITE,ages[a->age]);
    for(int i=0;i<2;i++){
        int goal=(i?STUDY_AGE:STUDY_HUB)+a->age;
        Rect b={x+i*(w+5)/2,y+38,(w+5)/2-5,32};
        if(button(a,b,i?"Entire age":"Hub studies",GOLD,a->selected==goal)&&!locked)choose_goal(a,goal);
        if(over(a,b)&&!locked)tip(a,goal_name(goal),"%s",i?"Learn all eight technologies and their prerequisites.":"Learn only the studies needed for this Hub delivery. You still deliver the cargo yourself.");
    }
    for(int i=0;i<8;i++){
        int t=a->age*8+i;
        int h=r.h-76;
        Rect b={x,y+76+h*i/8,w,h*(i+1)/8-h*i/8-2};
        bool known=unlocked(g,t),selected=a->selected==t;
        int cy=b.y+b.h/2,n=min_i(32,b.h-3);
        Color ink=selected?GOLD:known?MUTED:WHITE;
        box(c,x,b.y,w,b.h,selected?0x3b3330:over(a,b)?UI_HOVER:UI_SHEET);
        if(selected)box(c,x,b.y,3,b.h,GOLD);
        Id sample=techs[t].cost[1].id?techs[t].cost[1].id:techs[t].cost[0].id;
        if(sample)icon(c,sample,x+9,cy-n/2,n);
        fit(c,x+n+17,cy-10,w-n-53,BOLD,18,ink,techs[t].name);
        if(known){
            line(c,x+w-22,cy,x+w-18,cy+4,CYAN);
            line(c,x+w-18,cy+4,x+w-11,cy-4,CYAN);
        }else textf(c,x+w-21,cy-8,MONO,15,selected?GOLD:DIM,"%d",i+1);
        if(over(a,b))tip(a,techs[t].name,"%s%s",known?"Known. ":"",techs[t].info);
        if((click(a,b)||key(a,SDL_SCANCODE_1+i))&&!locked&&t)choose_goal(a,t);
    }
    if(locked&&over(a,r))tip(a,"Goal locked","Stop the program to change goals. A paid study continues at normal speed.");
}

static void sequence(App *a,Rect r,const Curriculum *plan){
    Canvas *c=&a->screen;
    Game *g=a->g;
    int x=r.x+11,y=r.y+9,w=r.w-22;
    panel_box(c,r,UI_DARK,UI_EDGE);
    char s[64];
    text(c,x,y,BOLD,20,WHITE,"Study order");
    snprintf(s,sizeof s,"%d left",plan->count);
    right_text(c,x+w,y+2,MONO,16,CYAN,s);
    if(!plan->count){
        center(c,r,BOLD,19,CYAN,"All studies complete");
        a->focus=0;
        return;
    }
    snprintf(s,sizeof s,"%d s at 1x",plan->seconds);
    text(c,x,y+26,REG,16,MUTED,s);
    right_text(c,x+w,y+26,BOLD,15,MUTED,"PARTS");
    Rect list={x-3,y+51,w+6,r.h-68};
    int rows=min_i(8,list.h/32),pitch=list.h/rows;
    scroll_bar(a,list,plan->count,rows,&a->scroll);
    if(rows<plan->count)list.w-=12;
    bool found=false;
    for(int i=0;i<plan->count;i++)found|=plan->ids[i]==a->focus;
    if(!found)a->focus=plan->ids[0];
    int need[ITEM_COUNT]={0};
    for(int i=0;i<plan->count;i++){
        int t=plan->ids[i];
        bool paid=t==g->s.p.research,ready=true;
        if(!paid)for(int j=0;j<3;j++){
            Stack k=techs[t].cost[j];
            need[k.id]+=k.n;
            if(need[k.id]>automation_stock(g,k.id))ready=false;
        }
        if(i<a->scroll||i>=a->scroll+rows)continue;
        Rect b={list.x,list.y+(i-a->scroll)*pitch,list.w,pitch-2};
        int cy=b.y+b.h/2;
        bool sel=t==a->focus&&!a->tab;
        Color color=paid?BLUE:ready?GREEN:GOLD;
        if(sel||over(a,b))panel_box(c,b,sel?0x17373f:UI_HOVER,sel?CYAN:UI_EDGE);
        if(i>a->scroll)box(c,x+13,b.y-2,1,b.h/2,0x315169);
        if(i<plan->count-1)box(c,x+13,cy,1,b.h/2,0x315169);
        disk(c,x+13,cy,12,sel?CYAN:0x203347);
        snprintf(s,sizeof s,"%d",i+1);
        center(c,(Rect){x,cy-13,26,26},BOLD,15,sel?UI_DARK:WHITE,s);
        fit(c,x+34,cy-10,b.w-103,BOLD,18,sel?CYAN:WHITE,techs[t].name);
        right_text(c,b.x+b.w-8,cy-9,BOLD,16,color,paid?"Paid":ready?"Ready":"Short");
        if(over(a,b))tip(a,techs[t].name,"%ds at normal speed. %s",techs[t].seconds,paid?"Already paid.":ready?"Enough parts after earlier studies.":"Missing parts after earlier studies.");
        if(click(a,b)){a->focus=t;a->tab=0;}
    }
}

static void part(App *a,Rect r,Stack k,int before,bool paid){
    Canvas *c=&a->screen;
    Game *g=a->g;
    int cy=r.y+r.h/2,n=min_i(29,r.h-4),stock=automation_stock(g,k.id);
    int free=max_i(0,stock-before);
    char s[64];
    if(paid)snprintf(s,sizeof s,"%d paid",k.n);
    else snprintf(s,sizeof s,"%d / %d",free,k.n);
    box(c,r.x,r.y,r.w,r.h-2,over(a,r)?UI_HOVER:UI_DARK);
    icon(c,k.id,r.x+4,cy-n/2,n);
    fit(c,r.x+n+12,cy-9,r.w-n-30-width(MONO,16,s),BOLD,17,WHITE,name_of(k.id));
    right_text(c,r.x+r.w-8,cy-9,MONO,16,paid?BLUE:free>=k.n?GREEN:GOLD,s);
    if(over(a,r)&&!paid)tip(a,name_of(k.id),"%d in stock, %d reserved, %d needed earlier. %d short. Select to open your pack.",
        inventory(g,k.id),inventory(g,k.id)-stock,before,max_i(0,k.n-free));
    if(click(a,r))pick_item(a,k.id);
}

static void totals(App *a,Rect r,const Curriculum *plan){
    Game *g=a->g;
    Canvas *c=&a->screen;
    int rows=0,shortage=0;
    for(int i=1;i<ITEM_COUNT;i++)if(plan->cost[i]){
        rows++;
        if(automation_stock(g,i)<plan->cost[i])shortage++;
    }
    if(!rows){
        center(c,r,BOLD,18,CYAN,"All studies paid for");
        return;
    }
    char s[64];
    if(shortage)snprintf(s,sizeof s,"%d item%s short",shortage,shortage==1?"":"s");
    else snprintf(s,sizeof s,"Stock ready");
    text(c,r.x,r.y,BOLD,17,shortage?GOLD:GREEN,s);
    right_text(c,r.x+r.w,r.y+1,BOLD,15,MUTED,"FREE / NEEDED");
    Rect list={r.x,r.y+28,r.w,r.h-54};
    int visible=list.h/34,h=list.h/visible;
    scroll_bar(a,list,rows,visible,&a->modal);
    if(visible<rows)list.w-=12;
    int row=-a->modal;
    for(int pass=0;pass<2;pass++)for(int i=1;i<ITEM_COUNT;i++){
        int cost=plan->cost[i];
        if(!cost||(automation_stock(g,i)>=cost)!=pass)continue;
        if(row>=0&&row<visible)part(a,(Rect){list.x,list.y+row*h,list.w,h},(Stack){i,cost},0,false);
        if(a->panel!=RESEARCH)return;
        row++;
    }
    fit(c,r.x,r.y+r.h-19,r.w,REG,16,MUTED,"Excludes reserves, shipping and Hub cargo.");
}

static void details(App *a,Rect r,const Curriculum *plan){
    Canvas *c=&a->screen;
    Game *g=a->g;
    panel_box(c,r,UI_SHEET,UI_EDGE);
    int x=r.x+12,y=r.y+10,w=r.w-24,bottom=r.y+r.h-12;
    const char *tabs[]={"Study","Program cost"};
    a->tab=tab_buttons(a,(Rect){x,y,w,32},tabs,2,a->tab);
    y+=43;
    if(a->tab){
        totals(a,(Rect){x,y,w,bottom-y},plan);
        return;
    }
    int t=a->focus;
    if(!t){
        center(c,r,BOLD,19,WHITE,"Choose another goal");
        if(button(a,(Rect){x,bottom-36,w,36},"Back to tree",CYAN,false))pick_tech(a,a->detail);
        return;
    }
    const Tech *tech=&techs[t];
    Rect title={x,y,w,26};
    fit(c,x,y,w-53,BOLD,23,over(a,title)?CYAN:WHITE,tech->name);
    if(over(a,title))tip(a,tech->name,"Select to view this study in the research tree.");
    if(click(a,title)){pick_tech(a,t);return;}
    char duration[24];
    snprintf(duration,sizeof duration,"%d s",tech->seconds);
    right_text(c,x+w,y+4,MONO,16,LILAC,duration);
    int size=17;
    while(size>13&&wrap(NULL,0,0,w,REG,size,0,tech->info)>2*(size+4))size--;
    wrap(c,x,y+30,w,REG,size,MUTED,tech->info);
    int h=min_i(48,(bottom-y-140)/3),top=bottom-44-3*h;
    if(top-y>=153&&tech->requires[0]>=0){
        int n=1;
        while(n<3&&tech->requires[n]>=0)n++;
        int v=y+75+(top-y-153)/2;
        text(c,x,v,BOLD,15,MUTED,"PREREQUISITES");
        for(int i=0;i<n;i++){
            int id=tech->requires[i];
            Rect slot={x+i*(w+5)/n,v+21,(w+5)/n-5,31};
            bool known=unlocked(g,id);
            panel_box(c,slot,over(a,slot)?UI_HOVER:UI_DARK,UI_EDGE);
            center(c,slot,BOLD,16,known?CYAN:GOLD,techs[id].name);
            if(over(a,slot))tip(a,techs[id].name,"%s. Select to view the research tree.",known?"Known":"Included in this program");
            if(click(a,slot)){pick_tech(a,id);return;}
        }
    }
    bool paid=g->s.p.research==t;
    text(c,x,top-21,BOLD,15,MUTED,"PARTS");
    if(paid){
        int speed=g->s.p.studies.managed?studies_speed(g):100;
        char timing[56];
        if(speed&&first_machine(g,B_LAB))snprintf(timing,sizeof timing,"%.1f s left at %.2fx",g->s.p.research_left*100./(30*speed),speed/100.);
        else snprintf(timing,sizeof timing,"Study on hold");
        right_text(c,x+w,top-21,BOLD,16,BLUE,timing);
    }else right_text(c,x+w,top-21,BOLD,15,MUTED,"FREE / NEEDED");
    for(int i=0;i<3;i++){
        Stack k=tech->cost[i];
        if(!k.id)continue;
        int before=0;
        for(int j=0;j<plan->count&&plan->ids[j]!=t;j++){
            int id=plan->ids[j];
            if(id==g->s.p.research)continue;
            for(int n=0;n<3;n++)if(techs[id].cost[n].id==k.id)before+=techs[id].cost[n].n;
        }
        part(a,(Rect){x,top+i*h,w,h},k,before,paid);
        if(a->panel!=RESEARCH)return;
    }
    if(button(a,(Rect){x,bottom-36,w/3-3,36},"Back to tree",MUTED,false)){pick_tech(a,a->detail);return;}
    Rect prep={x+w/3+3,bottom-36,w-w/3-3,36};
    if(paid){
        int next=0;
        for(int i=0;i<plan->count&&!next;i++)if(plan->ids[i]!=t)next=plan->ids[i];
        if(next){
            if(button(a,prep,"Inspect next study",CYAN,false)){a->focus=next;a->scroll=0;}
        }else center(c,prep,BOLD,17,BLUE,"Final study");
        return;
    }
    if(over(a,prep))tip(a,"Prepare parts","Open Supplies for this study alone. Supplies uses current stock and does not plan for earlier studies.");
    if(button(a,prep,"Prepare parts",CYAN,false))prepare_manifest(a,MAN_STUDY,t);
}

static void mine_link(App *a,Rect link){
    Game *g=a->g;
    int kind=g->study_station;
    switch(g->study_fix){
    case STUDY_RANGE:
        if(button(a,link,"Build depot",GOLD,false))pick_building(a,B_DEPOT);
        if(over(a,link))tip(a,"Depot range","Build a powered depot within %d cells of the %s deposit.",wing_reach(g),name_of(g->study_item));
        break;
    case STUDY_STATION:{
        int site=station(g,kind);
        if(button(a,link,site<0?"Build station":"View station",GOLD,false))visit(a,kind,site);
        break;
    }
    case STUDY_PACK:
        if(button(a,link,"Get cell packs",GOLD,false))pick_item(a,P_BATTERY);
        break;
    case STUDY_DRONE:
        if(button(a,link,"Get drones",GOLD,false))pick_item(a,P_DRONE);
        break;
    case STUDY_ITEM:
        if(button(a,link,"View sources",GOLD,false))pick_item(a,g->study_item);
        break;
    default:{
        int i=study_wing(g);
        if(button(a,link,i<0?"View crews":"View crew",g->study_fix==STUDY_MINE?CYAN:GOLD,false))choose_wing(a,i,0);
    }
    }
}

static void controls_row(App *a,Rect r,const char *block){
    Game *g=a->g;
    Canvas *c=&a->screen;
    bool running=g->s.p.studies.running,craft=running?g->s.p.studies.craft:a->filter!=0;
    bool available=studies_can_mine(g),mine=running?g->s.p.study_mine:a->filter==2;
    int cy=r.y+r.h/2,right=r.x+r.w;
    box(c,r.x,r.y,r.w,1,UI_EDGE);
    Rect toggle={r.x,cy-20,available?150:171,42};
    if(button(a,toggle,craft?"Auto craft    ON":"Auto craft    OFF",CYAN,craft)&&!running)a->filter=!craft;
    if(over(a,toggle))tip(a,"Auto craft","%sOrder missing parts from a Steam assembler. Standard freight applies. Turning this off also disables mining.",running?"Stop to change this setting. ":"");
    int x=toggle.x+toggle.w+14;
    if(available){
        Rect mining={x-6,cy-20,211,42};
        if(button(a,mining,mine?"Mine missing inputs   ON":"Mine missing inputs   OFF",CYAN,mine)&&!running)
            a->filter=mine?1:2;
        if(over(a,mining))tip(a,"Mine missing inputs","%sIncludes Auto craft. A powered depot sends spare drones for up to 32 units at a time. Mining uses grid power and spare cell packs. Existing orders stay in place.",running?"Stop to change this setting. ":"");
        x=mining.x+mining.w+12;
    }
    int w=right-x-365;
    char freight[96],cuts[64];
    snprintf(cuts,sizeof cuts,"1 pack per %d cuts",wing_pack(g));
    if(unlocked(g,T_NETWORK))snprintf(freight,sizeof freight,"1 pack per %d shipments",shipment_size(g));
    else snprintf(freight,sizeof freight,"1 steam per shipment");
    fit(c,x,cy-20,w,BOLD,16,WHITE,mine?cuts:craft?"Craft from stock":"Use parts from stock");
    fit(c,x,cy+2,w,REG,16,MUTED,craft?freight:"Reserves stay in stock.");
    Rect link={right-354,cy-19,140,40},run={right-202,cy-21,202,44};
    if(!running&&a->age>rank_of(g)){
        if(button(a,link,"Hub delivery",GOLD,false))hub_log(a);
    }else if(!running&&!unlocked(g,T_ELECTRIC)){
        if(button(a,link,"Learn electricity",GOLD,false))pick_tech(a,T_ELECTRIC);
    }else if(mine_status(g)){
        mine_link(a,link);
    }else if(running&&craft&&!g->s.p.research&&g->study_status==D_FUEL){
        bool packs=unlocked(g,T_NETWORK);
        if(button(a,link,packs?"Get cell packs":"Get steam",GOLD,false))pick_item(a,packs?P_BATTERY:M_STEAM);
    }else if(running&&craft&&!g->s.p.research&&g->study_recipe>=0&&g->study_recipe<recipe_count&&
            (g->study_status==D_MISSING||g->study_status==D_OFF||g->study_status==D_STATION||g->study_status==D_LINK)){
        int kind=recipes[g->study_recipe].machine;
        if(g->study_status==D_MISSING){
            if(button(a,link,"View recipe",GOLD,false))pick_recipe(a,g->study_recipe);
        }else if(button(a,link,g->study_status==D_STATION?"Build station":"View station",GOLD,false))visit(a,kind,station(g,kind));
    }else if(mine&&g->placed[B_ASSEMBLER]&&g->study_status!=D_ASSEMBLER){
        int site=station(g,B_DEPOT);
        if(button(a,link,site<0?"Build depot":"View depot",site<0?GOLD:CYAN,false))visit(a,B_DEPOT,site);
    }else if(craft){
        int site=station(g,B_ASSEMBLER);
        if(button(a,link,site<0?"Build assembler":"View assembler",site<0?GOLD:CYAN,false))visit(a,B_ASSEMBLER,site);
    }else if(unlocked(g,T_CELLS)&&!g->s.p.sandbox){
        if(button(a,link,"Fuel reserve",MUTED,false))choose_wing(a,-1,0);
    }else if(button(a,link,"Hub guide",MUTED,false))hub_log(a);
    if(running){
        if(over(a,run))tip(a,"Stop program","A paid study continues by hand. Existing craft jobs and mining orders finish normally.");
        if(action(a,run,"Stop program",RED,true))studies_stop(g);
    }else{
        if(over(a,run))tip(a,"Start program","%s",block?block:"Learn prerequisites first. Each study spends its normal price. Hub deliveries stay manual.");
        if(action(a,run,"Start program",CYAN,!block)&&
           (mine?studies_start_mining(g,a->selected):studies_start(g,a->selected,craft))){
            a->filter=a->focus=a->scroll=a->tab=a->modal=0;
        }
    }
}

void study_panel(App *a,Rect r){
    int head=r.h/5,foot=59,left=r.w*28/100,right=r.w*38/100;
    int y=r.y+head+10,h=r.h-head-foot-20;
    goals(a,(Rect){r.x,y,left,h});
    Curriculum plan;
    studies_plan(a->g,a->selected,&plan);
    const char *block=a->g->s.p.studies.running?NULL:studies_block(a->g,a->selected);
    dashboard(a,(Rect){r.x,r.y,r.w,head},left,right,block);
    if(a->panel!=RESEARCH||a->sub!=7)return;
    sequence(a,(Rect){r.x+left+10,y,r.w-left-right-20,h},&plan);
    details(a,(Rect){r.x+r.w-right,y,right,h},&plan);
    if(a->panel==RESEARCH&&a->sub==7)controls_row(a,(Rect){r.x,r.y+r.h-foot,r.w,foot},block);
}
