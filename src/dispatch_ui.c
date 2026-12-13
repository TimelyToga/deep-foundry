#include "app.h"
#include "procure.h"
#include "relay.h"

static const char *status[]={"Checking","Paused","Stocked","On order","Station busy","Build station",
    "Need inputs","Refuel","Need assembler","Storage full","No power"};
static const char *steps[]={
    "Load copper ore in a crate. Send it into an automatic crusher with a belt. The First crusher blueprint has the full layout.",
    "Face two bores into a seam. Use steam at first. Belts and lifts extract their cargo from the opposite side.",
    "Belts count items as they leave the tile. Place a buffer bank within six tiles of a generator to keep lines running at dusk.",
    "Supply a pressure reactor with the ingredients shown in Fabrication. Dedicate an output to the waste stream.",
    "Power a construction depot and run a belt into it. It transfers finished goods into your pack while space remains.",
    "Build two powered fold gates. Give them the same filter and put a receiving crate in front of the far gate.",
    "Deploy the sixteen-bore mine and upgrade each cutter. Extend its power grid and set ore filters from Fleet.",
    "Build orbital modules after the last Hub repair. Use the extra drill range to sink longer shafts under the mine."
};
static const int kinds[]={B_CRUSHER,B_DRILL,B_BELT,B_CHEM,B_DEPOT,B_WARP,B_DRILL,B_FUSION};
static int find_order(App *a,int recipe){
    Progress *p=&a->g->s.p;
    if(recipe<0)return -1;
    for(int j=0;j<p->order_count;j++)
        if(recipes[p->orders[j].recipe].out.id==recipes[recipe].out.id)return j;
    return -1;
}
// The picker keeps its product search while the amount has keyboard focus.
// Leave qty untouched until Enter or a click so Escape can discard the edit.
enum { EDIT_TARGET=-1 };
bool stock_input(App *a){
    if(a->tab||a->modal||a->focus!=EDIT_TARGET)return false;
    int cap=storage_capacity(a->g,recipes[a->recipe].out.id);
    int n=a->selected;
    if(key(a,SDL_SCANCODE_BACKSPACE))n=a->in.ctrl?0:n/10;
    for(const char *s=a->in.typed;*s;s++)
        if(*s>='0'&&*s<='9')n=min_i(cap,n*10+(*s-'0'));
    a->selected=n;
    bool cancel=key(a,SDL_SCANCODE_ESCAPE);
    if(cancel||a->in.lc||key(a,SDL_SCANCODE_RETURN)||key(a,SDL_SCANCODE_KP_ENTER)){
        if(n&&!cancel)a->qty=n;
        a->focus=0;a->selected=0;
    }
    return true;
}

void pick_order(App *a,int recipe,int units){
    if(recipe<0||recipe>=recipe_count||!recipes[recipe].machine)return;
    open_panel(a,DISPATCHER);
    a->tab=0;a->sub=1;a->recipe=recipe;a->qty=units;
    int index=find_order(a,recipe);
    if(index>=0&&a->g->s.p.orders[index].recipe==recipe&&a->g->s.p.orders[index].target==units){
        a->sub=0;a->editing=false;a->search[0]=0;a->scroll=max_i(0,index-2);
        return;
    }
    snprintf(a->search,sizeof a->search,"%s",name_of(recipes[recipe].out.id));
}
static void view_target(App *a,int index){
    Progress *p=&a->g->s.p;
    a->sub=0;a->recipe=-1;a->editing=false;a->search[0]=0;
    if(index>=0&&index<p->order_count){
        a->recipe=p->orders[index].recipe;a->qty=p->orders[index].target;
    }
}
static void project_list(App *a,Rect l,Rect r){
    Canvas *c=&a->screen;Game *g=a->g;
    int k=bound(a->detail,0,PROJECTS-1),row=l.h/PROJECTS;
    for(int i=0;i<PROJECTS;i++){
        const Project *p=&projects[i];
        Rect q={l.x,l.y+i*row,l.w,row-5};
        bool won=project_done(g,i),current=i<=rank_of(g);
        bool met=project_amount(g,i)>=p->goal&&project_extra(g,i)>=p->extra;
        Color col=won?GREEN:!current?DIM:met?GOLD:CYAN;
        int y=q.y+(q.h-37)/2;
        panel_box(c,q,i==k?mix(UI_SHEET,col,26):over(a,q)?UI_HOVER:UI_DARK,i==k?col:UI_EDGE);
        machine_art(c,kinds[i],l.x+12,y,36,0,0,a->time,won,0);
        fit(c,q.x+62,y,q.w-185,BOLD,19,current?WHITE:MUTED,p->name);
        right_text(c,q.x+q.w-15,y+2,BOLD,16,col,won?"Complete":current?met?"Ready":"Active":ages[i]);
        bar(c,(Rect){q.x+62,y+28,q.w-78,4},won?1.f:(float)project_amount(g,i)/p->goal,col);
        if(click(a,q))a->detail=k=i;
    }
    const Project *p=&projects[k];
    bool won=project_done(g,k),current=k<=rank_of(g),met=project_amount(g,k)>=p->goal&&project_extra(g,k)>=p->extra;
    int x=r.x,y=r.y,w=r.w,bottom=y+r.h;
    textf(c,x,y,BOLD,15,GOLD,"PROJECT %02d   /   %s",k+1,ages[k]);
    text(c,x,y+21,BOLD,29,WHITE,p->name);
    wrap(c,x,y+67,w,REG,18,WHITE,p->task);
    char progress[108];
    int n=project_amount(g,k);
    snprintf(progress,sizeof progress,"%d / %d",n,p->goal);
    if(p->extra)snprintf(progress,sizeof progress,"%d / %d       Sites %d / %d",n,p->goal,project_extra(g,k),p->extra);
    fit(c,x,y+113,w,MONO,16,CYAN,progress);
    bar(c,(Rect){x,y+137,w,5},(float)n/p->goal,CYAN);
    wrap(c,x,y+153,w,REG,17,MUTED,steps[k]);
    int rewards=bottom-211;
    text(c,x,rewards,BOLD,15,GREEN,won?"ONLINE":"UPGRADE");
    wrap(c,x,rewards+20,w,BOLD,18,WHITE,p->reward);
    for(int i=0;i<2&&!won;i++){
        stack_row(a,(Rect){x,rewards+69+i*34,w,33},p->cost[i],true);
        if(a->panel!=DISPATCHER)return;
    }
    Rect go={x,bottom-45,w-147,45};
    if(action(a,go,g->s.p.sandbox?"Expeditions only":won?"Commissioned":!current?"Reach this age first":met?"Pay and commission":"In progress",
        GOLD,!g->s.p.sandbox&&!won&&current&&met&&afford(g,p->cost,2,1)))commission(g,k);
    if(button(a,(Rect){x+w-139,bottom-45,139,45},k==7?"Orbital link":k==3?"Recipe":"Blueprints",CYAN,false)){
        if(k==3){int recipe=recipe_for(g,P_COOLANT,false);if(recipe>=0)pick_recipe(a,recipe);else pick_tech(a,T_FLUIDS);}
        else open_panel(a,k==7?ORBIT:SCHEMATICS);
    }
}

static void product_list(App *a,Rect r,bool fuel_queued){
    Game *g=a->g;Progress *p=&g->s.p;Canvas *c=&a->screen;
    bool picker=a->sub==1;
    int ids[MAX_RECIPES],n=0;
    if(picker){
        Rect search={r.x,r.y,r.w-96,38};
        search_field(a,search,"Find an unlocked station recipe");
        if(button(a,(Rect){r.x+r.w-90,r.y,90,38},"Orders",MUTED,false)){
            view_target(a,0);a->scroll=0;return;
        }
        for(int i=0;i<recipe_count;i++){
            Recipe *q=&recipes[i];
            if(q->machine&&unlocked(g,q->tech)&&unlocked(g,machines[q->machine].tech)&&
               (matches(name_of(q->out.id),a->search)||matches(machines[q->machine].name,a->search)))ids[n++]=i;
        }
    }else{
        textf(c,r.x,r.y+7,BOLD,19,WHITE,"%d / %d stock targets",p->order_count,order_limit(g));
        if(button(a,(Rect){r.x+r.w-148,r.y,148,38},"+ New target",CYAN,false)){
            a->modal=0;a->sub=1;a->recipe=-1;a->scroll=0;a->editing=true;return;
        }
        for(int i=0;i<p->order_count;i++)ids[n++]=p->orders[i].recipe;
    }
    r.y+=49;r.h-=49;
    if(!n){
        wrap(c,r.x,r.y+22,r.w,REG,19,MUTED,!picker?"Select New target to keep an item in stock.":!order_limit(g)?
            "Unlock station recipes and research A moving line to automate your pack.":"No matching station recipe.");
        return;
    }
    int rows=max_i(1,r.h/60);
    scroll_bar(a,r,n,rows,&a->scroll);
    for(int i=a->scroll;i<min_i(n,a->scroll+rows);i++){
        int ri=ids[i];
        Recipe *recipe=&recipes[ri];
        Id id=recipe->out.id;
        Rect row={r.x,r.y+60*(i-a->scroll),r.w-11,54};
        bool active=a->recipe==ri;
        panel_box(c,row,active?0x203b49:over(a,row)?UI_HOVER:UI_DARK,active?CYAN:UI_EDGE);
        icon(c,id,row.x+10,row.y+9,36);
        int x=row.x+57,right=row.x+row.w-12;
        fit(c,x,row.y+5,row.w-190,BOLD,18,WHITE,name_of(id));
        if(picker){
            fit(c,x,row.y+28,row.w-156,REG,16,MUTED,machines[recipe->machine].name);
            char sz[32];snprintf(sz,sizeof sz,"x %d",recipe->out.n);
            right_text(c,right,row.y+9,BOLD,18,GOLD,sz);
            right_text(c,right,row.y+30,BOLD,14,DIM,find_order(a,ri)<0?"":"Target set");
        }else{
            Order *o=&p->orders[i];
            int state=o->paused?D_HOLD:g->order_status[i];
            Color col=state==D_HOLD?DIM:state==D_RUNNING?CYAN:state==D_STOCKED?GREEN:state==D_IDLE?MUTED:GOLD;
            if(state==D_FUEL&&fuel_queued)right_text(c,right,row.y+7,BOLD,16,CYAN,"Fuel ordered");
            else if(state==D_FULL&&g->order_blocked[i]){
                char why[84];snprintf(why,sizeof why,"%s full",name_of(g->order_blocked[i]));
                fit(c,right-116,row.y+7,116,BOLD,16,GOLD,why);
                if(over(a,row))tip(a,"No room for output","Make space for %s or build a crate. New orders pause before spending fuel.",name_of(g->order_blocked[i]));
            }else right_text(c,right,row.y+7,BOLD,16,col,status[state]);
            char sz[62];snprintf(sz,sizeof sz,"%d / %d",inventory(g,id),o->target);
            right_text(c,right,row.y+30,MONO,14,MUTED,sz);
            bool auto_mine=p->mine_rules[i].crew>0;
            int back=auto_mine&&id==P_DRONE?returning_drones(g):0;
            int bx=x+(auto_mine?27:0);
            bar(c,(Rect){bx,row.y+34,row.w-226-(bx-x),5},(float)(inventory(g,id)+back)/o->target,col);
            if(auto_mine){
                icon(c,P_DRONE,x,row.y+25,22);
                if(over(a,(Rect){x,row.y+23,27,26}))
                    tip(a,"Ingredient mining","%s. Up to %d drones per crew. Select Inputs to change mining orders.",
                        o->paused?"Paused":g->stock_hold[i]?g->stock_hold[i]:"Active",p->mine_rules[i].crew);
            }
        }
        if(click(a,row)){
            a->modal=0;a->recipe=ri;
            int k=find_order(a,ri);
            a->qty=k>=0?p->orders[k].target:recipe->out.n*4;
        }
    }
}



// Prefer one direct batch to spending extra parts on a chain. Recheck the
// live bill before confirmation, including storage for intermediate outputs.
static int starter_recipe(Game *g,Id fuel,Job *job,Id *full){
    for(int pass=0;pass<2;pass++)for(int i=0;i<recipe_count;i++){
        const Recipe *r=&recipes[i];
        if(r->out.id!=fuel||!g->placed[r->machine]||!unlocked(g,r->tech)||
           !unlocked(g,machines[r->machine].tech))continue;
        if(afford(g,r->in,COUNT(r->in),1)!=(pass==0))continue;
        if(preview_chain(g,i,r->out.n,job)||job->held[P_BATTERY]>automation_stock(g,P_BATTERY))continue;
        *full=job_overflow(g,job);
        if(!*full)return i;
    }
    return -1;
}

static void starter_batch(App *a,Rect r,Id fuel){
    Canvas *c=&a->screen;Game *g=a->g;
    int x=r.x,y=r.y,w=r.w,bottom=y+r.h;
    bool pack=fuel==P_BATTERY;
    icon(c,fuel,x,y,50);
    text(c,x+62,y,BOLD,25,WHITE,pack?"Make cell packs":"Make steam");
    text(c,x+62,y+31,REG,17,CYAN,"One manual batch   /   No shipping fee");
    // Keep confirmation above Pause and Remove when the panel switches back.
    Rect back={x,bottom-97,116,45},buy={x+124,bottom-97,w-124,45};
    if(button(a,back,"Back",BLUE,false)){a->modal=0;return;}
    Job job;
    Id full=0;
    int ri=starter_recipe(g,fuel,&job,&full);
    if(ri<0){
        a->selected=-1;
        char info[148];
        if(full)snprintf(info,sizeof info,"Make room for %s or build another crate.",name_of(full));
        else if(g->s.job_count>=MAX_TASKS)snprintf(info,sizeof info,"The fabrication queue is full.");
        else snprintf(info,sizeof info,"Check %s and the ingredients for one batch.",pack?"the steam assembler":"the boiler");
        wrap(c,x,y+76,w,REG,19,GOLD,info);
        bool queue=g->s.job_count>=MAX_TASKS;
        if(button(a,buy,queue?"View queue":full?"View storage":"View recipes",CYAN,false)){
            if(queue){open_panel(a,FABRICATE);a->tab=4;}
            else pick_item(a,full?full:fuel);
        }
        return;
    }
    const Recipe *q=&recipes[ri];
    textf(c,x,y+70,BOLD,18,WHITE,"%s   /   %d %s",machines[q->machine].name,
          job.count,job.count==1?"step":"steps");
    text(c,x,y+107,BOLD,15,MUTED,"PAY FROM PACK");
    right_text(c,x+w,y+107,BOLD,15,MUTED,"HELD / COST");
    Stack cost[ITEM_COUNT];int count=0;
    // A running factory can change a chain's inputs between drawing and clicking.
    uint32_t quote=ri;
    for(Id id=1;id<ITEM_COUNT;id++)if(job.held[id]){
        cost[count++]=(Stack){id,job.held[id]};
        quote=scramble(scramble(quote^id)^job.held[id]);
    }
    Rect list={x,y+130,w,r.h-240};
    int rows=list.h/34;
    scroll_bar(a,list,count,rows,&a->focus);
    for(int i=a->focus;i<min_i(count,a->focus+rows);i++)
        stack_row(a,(Rect){x,list.y+(i-a->focus)*34,w-12,33},cost[i],false);
    char info[128];
    if(pack&&inventory(g,fuel)+q->out.n<=g->s.p.reserve_packs)
        snprintf(info,sizeof info,"All %d go to reserve. Dispatch still needs a spare pack.",q->out.n);
    else if(pack)snprintf(info,sizeof info,"%d reserved   /   %d shipments per spare pack",g->s.p.reserve_packs,shipment_size(g));
    else snprintf(info,sizeof info,"Dispatch spends one steam per order.");
    fit(c,x,bottom-34,w,REG,17,CYAN,info);
    snprintf(info,sizeof info,"Craft %d %s",q->out.n,pack?"cell packs":"steam");
    int previous=a->selected;
    a->selected=(int)(quote&INT_MAX);
    if(action(a,buy,info,GOLD,true)){
        if(previous!=a->selected){notice(g,GOLD,"Cost changed. Review the new ingredients.");return;}
        const char *error=plan_job(g,ri,q->out.n);
        if(error)notice(g,GOLD,"%s",error);
        else a->modal=0;
    }
}

static void target_detail(App *a,Rect r,bool fuel_queued){
    Game *g=a->g;Canvas *c=&a->screen;Progress *p=&g->s.p;
    int x=r.x,y=r.y,w=r.w,bottom=y+r.h,ri=a->recipe;
    bool network=unlocked(g,T_NETWORK),drones=unlocked(g,T_DRONES);
    if(ri<0||ri>=recipe_count||!order_limit(g)){
        text(c,x,y,BOLD,26,WHITE,"Keep a reserve");
        int yy=y+55;
        static const int techs_needed[]={T_LOGISTICS,T_NETWORK,T_DRONES,T_QUANTUM};
        static const char *notes[]={
            "Two targets. An active steam assembler schedules work at your stations. Each order consumes one steam.",
            "Six targets. A cell pack replaces steam and powers 32 orders. Each order can now contain eight batches.",
            "Twelve targets. Drones can also queue missing ingredients. One cell pack covers 128 orders.",
            "Twenty-four targets. One cell pack covers 512 orders."
        };
        for(int i=0;i<4;i++){
            int t=techs_needed[i];
            Rect link={x,yy,w,29};
            if(over(a,link))box(c,x,yy,w,29,UI_HOVER);
            textf(c,x+4,yy+2,BOLD,18,unlocked(g,t)?CYAN:GOLD,"%s   >",techs[t].name);
            if(click(a,link)){pick_tech(a,t);return;}
            yy+=31+wrap(c,x+4,yy+31,w-8,REG,17,MUTED,notes[i])+11;
        }
        if(button(a,(Rect){x,bottom-42,w,42},"View steam assembler",CYAN,false))pick_building(a,B_ASSEMBLER);
        return;
    }
    Recipe *q=&recipes[ri];
    Id id=q->out.id;int k=find_order(a,ri);
    Id fuel=network?P_BATTERY:M_STEAM;
    bool refuel=!a->sub&&k>=0&&!p->sandbox&&!p->orders[k].paused&&g->order_status[k]==D_FUEL&&
                !p->shipments_left&&!automation_stock(g,fuel);
    bool pending=refuel&&fuel_queued;
    if(a->modal){
        if(refuel&&!pending){starter_batch(a,r,fuel);return;}
        a->modal=0;
        return;
    }
    icon(c,id,x+2,y+2,50);
    fit(c,x+64,y,w-70,BOLD,25,WHITE,name_of(id));
    textf(c,x+64,y+31,REG,17,MUTED,"%d in storage     %d ordered",inventory(g,id),order_pending(g,id));
    int cap=storage_capacity(g,id),batch=q->out.n;
    a->qty=bound(a->qty,1,cap);
    bool typing=a->focus==EDIT_TARGET;
    char buf[160];
    Rect station={x,y+61,w-192,36},inputs={x+w-184,y+61,184,36};
    if(button(a,station,machines[q->machine].name,BLUE,false)){pick_building(a,q->machine);return;}
    machine_art(c,q->machine,x+9,y+66,26,0,0,a->time,false,0);
    bool mining=k>=0&&p->mine_rules[k].crew;
    bool same=mining&&p->orders[k].recipe==ri&&p->orders[k].target==a->qty;
    if(same&&!typing)snprintf(buf,sizeof buf,"%s",p->orders[k].paused?"Mining paused":"Mining inputs");
    else snprintf(buf,sizeof buf,"Inputs for %d",typing&&a->selected?a->selected:a->qty);
    if(button(a,inputs,buf,CYAN,true)){review_stock(a,ri,a->qty);return;}
    if(over(a,inputs))tip(a,"Estimate inputs","See materials and stations needed to reach this target. Opening the estimate leaves orders unchanged.");
    bool live=k>=0&&p->orders[k].recipe==ri&&p->orders[k].target==a->qty;
    if(live){
        int *once=&p->mine_rules[k].once;
        Rect behavior={x,y+102,138,27};
        if(button(a,behavior,*once?"Pause at target":"Keep stocked",*once?GOLD:CYAN,false))*once=!*once;
        if(over(a,behavior))tip(a,"When the target is reached","%s",*once?
            "Pause when all units are in the pack. Click to keep replacing items you use.":
            "Replace items you use. Click to pause automatically when the target is in your pack.");
    }else text(c,x,y+110,BOLD,15,CYAN,"STOCK TARGET");
    snprintf(buf,sizeof buf,"%s    /    Max %d",typing?"Enter to apply, Esc to cancel":"Click the number to type",cap);
    int help_width=w-148;
    fit(c,x+w-min_i(help_width,width(REG,15,buf)),y+110,help_width,REG,15,typing?CYAN:MUTED,buf);
    Rect sel={x,y+133,w,36};
    int increment=batch*(a->in.shift?10:1);
    if(button(a,(Rect){sel.x,sel.y,46,36},"-",WHITE,false))a->qty=max_i(1,a->qty-increment);
    Rect value={sel.x+51,sel.y,104,36};
    if(click(a,value)){
        a->focus=EDIT_TARGET;a->selected=0;a->editing=false;typing=true;
    }
    panel_box(c,value,UI_DARK,typing?CYAN:over(a,value)?BLUE:UI_EDGE);
    snprintf(buf,sizeof buf,"%d%s",typing?a->selected:a->qty,typing?"|":"");
    center(c,value,MONO,19,GOLD,typing&&!a->selected?"|":buf);
    if(button(a,(Rect){sel.x+160,sel.y,46,36},"+",WHITE,false))a->qty=min_i(cap,a->qty+increment);
    if(button(a,(Rect){sel.x+212,sel.y,64,36},"x 2",WHITE,false))a->qty=min_i(cap,a->qty*2);
    if(button(a,(Rect){sel.x+282,sel.y,64,36},"Half",WHITE,false))a->qty=max_i(1,a->qty/2);
    if(button(a,(Rect){sel.x+352,sel.y,w-352,36},"Max",WHITE,false))a->qty=max_i(batch,cap/batch*batch);
    if(over(a,sel)&&!over(a,value))tip(a,"Target in units","Adjust by one batch. Shift adjusts by ten. Production stops when stored and queued stock reach this target.");
    textf(c,x,y+182,BOLD,15,MUTED,"ONE BATCH    /    %d UNITS",batch);
    for(int i=0;i<4;i++){
        stack_row(a,(Rect){x,y+205+30*i,w,29},q->in[i],true);
        if(a->panel!=DISPATCHER)return;
    }
    int info=bottom-116;
    if(!first_machine(g,B_ASSEMBLER)){
        if(button(a,(Rect){x,info,w,33},"Build or enable a steam assembler",GOLD,false)){pick_building(a,B_ASSEMBLER);return;}
    }else if(refuel){
        const char *label=pending?"View queue":network?"Prepare cell packs":"Prepare steam";
        const char *why=pending?"Fuel ordered":network?"No spare cell packs":"No steam for shipping";
        fit(c,x,info+7,w-195,BOLD,18,pending?CYAN:GOLD,why);
        if(button(a,(Rect){x+w-186,info,186,34},label,pending?BLUE:GOLD,true)){
            if(pending){open_panel(a,FABRICATE);a->tab=4;}
            else{a->modal=1;a->focus=0;a->selected=-1;}
            return;
        }
    }else{
        if(p->sandbox)snprintf(buf,sizeof buf,"Sandbox   /   No dispatch fee");
        else if(network)snprintf(buf,sizeof buf,"Shipments left   %d    /    %d per cell pack",p->shipments_left,shipment_size(g));
        else snprintf(buf,sizeof buf,"One steam per order    /    %d stored",inventory(g,M_STEAM));
        fit(c,x,info,w,BOLD,17,CYAN,buf);
    }
    const char *hint=refuel?(pending?"Orders resume when spare fuel reaches your pack.":"Review the cost of a manual batch before crafting."):
        drones?"Drones can craft missing ingredients from stored supplies.":"Keep inputs in your pack. The station works at its normal speed.";
    if(mining&&!refuel){
        if(!same)hint="Changing the target turns off mining. Existing crews finish.";
        else if(p->orders[k].paused)hint="Paused. Existing crews will finish their runs.";
        else if(g->stock_hold[k])hint=g->stock_hold[k];
        else if(id==P_DRONE&&returning_drones(g)){
            snprintf(buf,sizeof buf,"%d returning drones count toward this target.",returning_drones(g));
            hint=buf;
        }else hint="Spare drones gather ingredients. Select Mining inputs for controls.";
    }
    fit(c,x,info+38,w,REG,17,MUTED,hint);
    Rect accept={x,bottom-45,w,45};
    if(k>=0){
        accept.w=w-200;
        Order *o=&p->orders[k];
        if(button(a,(Rect){x+w-192,bottom-45,90,45},o->paused?"Resume":"Pause",BLUE,false)){
            o->paused=!o->paused;g->order_status[k]=o->paused?D_HOLD:D_IDLE;
        }
        if(button(a,(Rect){x+w-95,bottom-45,95,45},"Remove",RED,false)){
            order_clear(g,k);view_target(a,0);a->scroll=0;
            notice(g,GOLD,"Target removed. Existing jobs will finish.");return;
        }
    }
    if(action(a,accept,k>=0?"Update target":"Set target",GOLD,k>=0||p->order_count<order_limit(g))){
        const char *error=order_set(g,ri,a->qty);
        if(error)notice(g,RED,"%s",error);
        else{
            view_target(a,find_order(a,ri));notice(g,CYAN,"Maintaining %d %s",a->qty,name_of(id));
            a->scroll=max_i(0,find_order(a,ri)-2);
        }
    }
}

void dispatch_panel(App *a,Rect area){
    if(a->tab==8){service_panel(a,area);return;}
    if(a->tab==7){bore_panel(a,area);return;}
    if(a->tab==6){probe_panel(a,area);return;}
    if(a->tab==5){routes_panel(a,area);return;}
    if(a->tab==4){factory_orders_panel(a,area);return;}
    Canvas *c=&a->screen;Game *g=a->g;
    const char *names[]={"Stock orders","Projects","Signals","Drones"};
    bool planet=g->w.terrain==PLANET&&!g->s.p.sandbox;
    int tab=tab_buttons(a,(Rect){area.x,area.y,planet?540:385,38},names,planet?4:2,a->tab);
    if(tab!=a->tab){
        a->tab=tab;a->scroll=0;a->editing=false;a->modal=0;
        if(tab==3){a->sub=0;a->detail=-1;a->search[0]=0;}
        else if(tab==2)a->detail=g->s.p.path_to?g->s.p.path_to-1:rank_of(g);
        else if(tab)a->detail=rank_of(g);
        else{view_target(a,0);if(!g->s.p.order_count)a->sub=1;}
    }
    char sum[116];int done=0;
    for(int i=0;i<PROJECTS;i++)done+=project_done(g,i);
    if(a->tab==3){
        int crews=0;
        for(int i=0;i<MAX_MARKS;i++)crews+=g->s.p.wings[i].drones;
        snprintf(sum,sizeof sum,"%d deployed    /    %llu cells mined",crews,(unsigned long long)g->s.p.drone_ore);
    }else if(a->tab==2)snprintf(sum,sizeof sum,"%d / 8 linked    /    +%d bore reach",link_count(g),link_count(g)*8);
    else if(a->tab)snprintf(sum,sizeof sum,"%d / 8 commissioned    /    Only automatic lines count",done);
    else snprintf(sum,sizeof sum,"%llu shipments    /    %d %s in progress",
        (unsigned long long)g->s.p.shipments,g->s.job_count,g->s.job_count==1?"order":"orders");
    int start=area.x+(planet?554:399),end=area.x+area.w;
    bool packs=unlocked(g,T_CELLS);
    if(!g->s.p.sandbox&&((!a->tab&&order_limit(g))||(packs&&a->tab==3))){
        Rect hold={end-206,area.y,206,38};
        bool steam=!packs||(!a->tab&&a->steam_control);
        int *n=steam?&g->s.p.reserve_steam:&g->s.p.reserve_packs;
        Id fuel=steam?M_STEAM:P_BATTERY;
        int delta=steam?(a->in.ctrl?1:a->in.shift?32:8):(a->in.ctrl?100:a->in.shift?10:1);
        if(button(a,(Rect){hold.x,area.y,34,38},"-",MUTED,false))*n=max_i(0,*n-delta);
        if(button(a,(Rect){end-34,area.y,34,38},"+",CYAN,false))*n=min_i(storage_capacity(g,fuel),*n+delta);
        Rect selector={end-168,area.y,130,38};
        bool both=packs&&!a->tab;
        if(both){
            panel_box(c,selector,over(a,selector)?UI_HOVER:UI_SHEET,UI_EDGE);
            if(click(a,selector))a->steam_control=!steam;
        }
        char label[44];snprintf(label,sizeof label,"Reserve  %d",*n);
        icon(c,fuel,end-164,area.y+6,26);
        fit(c,end-135,area.y+10,93,BOLD,16,*n?GOLD:WHITE,label);
        if(over(a,hold)){
            if(steam)tip(a,"Steam for shipping","Protect %d steam from recipes, bores and turbine loads. Freight can use it. Shift changes 32. Ctrl changes 1.%s",
                    *n,both?" Click the number to switch to packs.":"");
            else tip(a,"Cell packs for personal use","Automation leaves %d packs. Shift changes 10. Ctrl changes 100.%s",
                    *n,both?" Click the number to switch to steam.":" Flight and manual payments can use them.");
        }
        end=hold.x-12;
        if(a->tab==3){
            int n=0;for(int i=0;i<MAX_MARKS;i++)n+=g->s.p.wings[i].drones;
            snprintf(sum,sizeof sum,"%d drones deployed",n);
        }else snprintf(sum,sizeof sum,"%llu shipments",(unsigned long long)g->s.p.shipments);
    }
    if(a->tab==3&&planet){
        bool service=unlocked(g,T_DRONES)&&unlocked(g,T_ORGANIC);
        int routes=service?min_i(126,(end-start-6)/2):min_i(126,end-start);
        if(button(a,(Rect){start,area.y,routes,38},"Routes",CYAN,false)){
            routes_view(a,a->detail);return;
        }
        start+=routes+6;
        if(service){
            Rect fuel={start,area.y,min_i(115,end-start),38};
            if(button(a,fuel,g->stranded?"Fuel !":"Fuel",g->stranded?GOLD:BLUE,g->stranded>0)){
                service_view(a,a->detail);return;
            }
            if(over(a,fuel))tip(a,"Fuel service","Check depots for stranded cargo. Fit automatic oil delivery by site or across a region.");
            start+=fuel.w+8;
        }
    }
    if(!a->tab&&planet){
        int bw=min_i(132,end-start-94);
        if(button(a,(Rect){start,area.y,bw,38},"Factory orders",BLUE,false)){
            stock_contracts(a,0);return;
        }
        start+=bw+6;
        int minew=min_i(113,end-start);
        if(button(a,(Rect){start,area.y,minew,38},minew<104?"Bores":"Steam bores",GOLD,false)){
            bore_view(a,M_CU_ORE);return;
        }
        start+=minew+8;
    }
    if(end-start>88)fit(c,start,area.y+11,end-start,BOLD,16,MUTED,sum);
    int w=(area.w-40)/2,y=area.y+57,h=area.h-57;
    Rect l={area.x,y,w,h},r={area.x+area.w-w,y,w,h};
    box(c,area.x+w+19,y,1,h,UI_EDGE);
    if(a->tab==3)drone_panel(a,l,r);
    else if(a->tab==2)relay_panel(a,l,r);
    else if(a->tab)project_list(a,l,r);
    else{
        bool queued=order_pending(g,unlocked(g,T_NETWORK)?P_BATTERY:M_STEAM)>0;
        product_list(a,l,queued);target_detail(a,r,queued);
    }
}
