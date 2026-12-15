#include "app.h"
#include "procure.h"
#include "crown.h"
#include "port.h"
#include "dawn.h"
#include "sourcing.h"
#include "drones.h"
#include "landmark.h"

static const char *supply_states[]={"Checking","Gather or handcraft","Stocked","Ordered","Queue or station busy",
    "Station required","Check inputs and reserves","Need a spare cell pack","Need a steam assembler",
    "Make room in Pack","Check station power","Link station to Dispatch"};

static void open_bench(App *a){
    a->modal=1;
    a->bench_review.count=0;
    a->bench_cost_scroll=a->bench_product_scroll=0;
}

static void bench_items(App *a,Rect area,const SupplyBill *bill,const BenchOrder *q,bool costs){
    Canvas *c=&a->screen;
    Game *g=a->g;
    int64_t amount[ITEM_COUNT]={0};
    const Job *job=&q->job;
    if(costs){
        for(int i=1;i<ITEM_COUNT;i++)amount[i]=job->held[i];
    }else{
        for(int i=0;i<job->count;i++){
            const Recipe *r=&recipes[job->steps[i].recipe];
            int n=job->steps[i].batches;
            amount[r->out.id]+=(int64_t)n*r->out.n-job->steps[i].keep_out;
            amount[r->by.id]+=(int64_t)n*r->by.n-job->steps[i].keep_by;
        }
    }
    Id ids[ITEM_COUNT];int count=0;
    for(int pass=0;pass<2;pass++)for(Id i=1;i<ITEM_COUNT;i++){
        if(!amount[i]||((int)!bill->need[i])!=pass)continue;
        ids[count++]=i;
    }
    int x=area.x,y=area.y,w=area.w;
    int *scroll=costs?&a->bench_cost_scroll:&a->bench_product_scroll;
    text(c,x+9,y,BOLD,16,costs?GOLD:CYAN,costs?"PAY FROM PACK":"RETURN TO PACK");
    right_text(c,x+w-22,y,BOLD,15,MUTED,costs?"HELD     /     COST":"YIELD");
    area.h-=30;area.y+=30;
    int h=bound(area.h/8,40,52),rows=area.h/h;
    scroll_bar(a,area,count,rows,scroll);
    if(!count)center(c,area,REG,18,DIM,costs?"No payment":"No batch ready");
    for(int i=*scroll;i<min_i(count,*scroll+rows);i++){
        Id part=ids[i];
        bool full=!costs&&part==q->blocked;
        Rect row={x,area.y+(i-*scroll)*h,w-11,h-4};
        Color tint=full?RED:costs?GOLD:bill->need[part]?CYAN:MUTED;
        panel_box(c,row,over(a,row)?UI_HOVER:UI_DARK,full?RED:UI_EDGE);
        int mid=row.y+row.h/2;
        icon(c,part,x+8,mid-14,28);
        fit(c,x+46,mid-10,w-208,BOLD,18,WHITE,name_of(part));
        char value[56];
        if(costs)snprintf(value,sizeof value,"%d  /  %lld",inventory(g,part),(long long)amount[part]);
        else snprintf(value,sizeof value,"%s%lld",full?"Full   ":!bill->need[part]?"Extra   ":"",(long long)amount[part]);
        right_text(c,x+w-22,mid-10,MONO,16,tint,value);
        if(over(a,row))tip(a,name_of(part),"%s",costs?"Paid now. Cancelling returns the unused ingredients.":
            full?"Make room in this bin before you confirm the order.":bill->need[part]?
            "This material is on the list. Whole batches can yield extra units.":"Additional product from a whole batch. This needs room in your pack too.");
    }
}

void bench_panel(App *a,Rect area,const SupplyBill *bill){
    Game *g=a->g;Canvas *c=&a->screen;
    BenchOrder q;
    const char *why=bench_preview(g,bill,&q);
    int x=area.x,y=area.y,w=area.w,bottom=y+area.h;
    machine_art(c,B_LAB,x+4,y+4,52,0,0,a->time,false,0);
    text(c,x+70,y,BOLD,26,WHITE,"Research bench   /   Handwork");
    char line[160];
    snprintf(line,sizeof line,"One queue slot    /    %d of %d missing products    /    %d steps    /    %d batches",
             q.stacks,q.short_stacks,q.job.count,q.batches);
    fit(c,x+70,y+35,w-250,REG,17,MUTED,line);
    if(button(a,(Rect){x+w-151,y+8,151,40},"Back to list",BLUE,false)){
        a->modal=0;return;
    }
    box(c,x,y+72,w,1,UI_EDGE);
    int sw=(w-16)/2;
    bench_items(a,(Rect){x,y+86,sw,area.h-186},bill,&q,true);
    bench_items(a,(Rect){x+sw+16,y+86,sw,area.h-186},bill,&q,false);
    panel_box(c,(Rect){x,bottom-86,w,86},UI_SHEET,UI_EDGE);
    if(!why){
        int64_t sec=(q.ticks+29)/30;
        snprintf(line,sizeof line,"Base time   %lld min %02lld s    /    Runs once",(long long)(sec/60),(long long)(sec%60));
    }
    fit(c,x+16,bottom-72,w-373,BOLD,20,why?GOLD:CYAN,why?why:line);
    const char *note=q.blocked?"Make room in your pack or build a crate.":!q.job.count?
        "Choose a machine in the world for the remaining recipes.":q.stacks<q.short_stacks?
        "Only the products listed above will be made. Check Inputs for the rest.":
        "Only hand recipes use this queue. Machine ingredients must already be in your pack.";
    fit(c,x+16,bottom-42,w-373,REG,17,MUTED,note);
    Rect source={x+w-344,bottom-64,145,41},buy={x+w-189,bottom-64,173,41};
    if(button(a,source,q.blocked?"View item":a->panel==DISPATCHER?"Review line":"View inputs",BLUE,false)){
        if(q.blocked)pick_item(a,q.blocked);
        else if(a->panel==DISPATCHER)a->modal=0;
        else{a->modal=0;a->focus=1;a->scroll=a->detail=0;}
        return;
    }
    if(action(a,buy,"Make by hand",GOLD,!why&&a->bench_review.count)){
        const char *error=bench_queue(g,bill,&a->bench_review);
        if(error)notice(g,GOLD,"%s",error);
        else a->modal=0;
    }
    if(over(a,buy))tip(a,"Handwork","Make these items by hand. Cancel in Queue to recover unused ingredients.");
    a->bench_review=q.job;
}

// Inspect a few sites per frame. A large blueprint can cover thousands of
// unloaded chunks. Stay on the first blocked plan until it gets attention.
static int blocked_site(App *a,char *why,size_t len){
    Game *g=a->g;
    if(!g->plans||g->s.p.sandbox||!g->s.used)return -1;
    int checked=0;
    for(int step=0;step<g->s.used&&checked<6;step++){
        if(a->site_cursor>=g->s.used)a->site_cursor=0;
        int i=a->site_cursor++;
        const Building *b=&g->s.buildings[i];
        if(!b->kind||!b->ghost||!afford(g,machines[b->kind].cost,3,1))continue;
        // The sim checks far sites during installation. Inspecting the list
        // must not page in a remote factory while time is paused.
        const Chunk *page=world_probe(&g->w,div_floor(b->x,CH),div_floor(b->y,CH));
        if(!page||!page->c)continue;
        checked++;
        const char *reason=plan_obstruction(g,b);
        if(!reason)continue;
        a->site_cursor=i;
        snprintf(why,len,"%s   /   %s",machines[b->kind].name,reason);
        return i;
    }
    return -1;
}

static void automatic(App *a,Rect r,const SupplyBill *bill,int shortages){
    Game *g=a->g;Progress *p=&g->s.p;Canvas *c=&a->screen;
    bool on=p->auto_supply,ready=supply_unlocked(g);
    int x=r.x+16,y=r.y+11,w=r.w-32;
    panel_box(c,r,UI_SHEET,UI_EDGE);
    char title[112],info[152];
    snprintf(title,sizeof title,"Automatic supply  /  %s",on?"On":"Off");
    snprintf(info,sizeof info,"Fabricate missing parts at your stations. One cell pack pays for %d shipments.",shipment_size(g));
    Color col=on?CYAN:WHITE;
    int go=CLOSED;
    if(p->sandbox)snprintf(info,sizeof info,"Sandbox construction uses no parts.");
    else if(!ready)snprintf(info,sizeof info,"Research Remote construction to order parts automatically from your stations.");
    else if(on){
        int ri=g->supply_recipe;
        snprintf(info,sizeof info,"%d shipments left    /    %d per cell pack    /    %d cell packs stored",
                 p->shipments_left,shipment_size(g),inventory(g,P_BATTERY));
        const char *state=NULL;
        if(!bill->count)state="Waiting for plans";
        else if(!shortages)state="All parts stored or queued";
        else if(shortages==1&&bill->locked_plates&&shortfall(g,bill,P_PLATE)>0&&
                shortfall(g,bill,P_PLATE)<=bill->locked_plates)state="Upgrade requires a later age";
        else if(g->supply_status==D_HOLD)state="Gather or handcraft the remaining items";
        else if(!bill->online[B_ASSEMBLER]){state="Build or enable a steam assembler";go=CONSTRUCT;}
        else if(!p->shipments_left&&!automation_stock(g,P_BATTERY)){state="Add a spare cell pack for shipping";go=PACK;}
        else if(g->supply_status==D_IDLE||ri<0)state="Checking station recipes";
        else{
            snprintf(title,sizeof title,"Auto  /  %s  /  %s",name_of(recipes[ri].out.id),supply_states[g->supply_status]);
            if(g->supply_status!=D_RUNNING)col=GOLD;
        }
        if(state)snprintf(title,sizeof title,"Auto  /  %s",state);
        if(go!=CLOSED)col=GOLD;
    }
    int jam=!shortages?blocked_site(a,title,sizeof title):-1;
    if(jam>=0){
        const Building *b=&g->s.buildings[jam];
        go=STATION;col=GOLD;
        snprintf(info,sizeof info,"X %lld, Y %lld   /   Check the site before building.",(long long)b->x,(long long)b->y);
    }
    fit(c,x,y,w-336,BOLD,20,col,title);
    fit(c,x,y+29,w-336,REG,17,MUTED,info);
    Rect link={x+w-319,y+4,142,40},switcher={x+w-169,y+4,169,40};
    bool bench=!on&&shortages&&g->placed[B_LAB];
    if(bench&&over(a,link))tip(a,"Handwork","Review parts you can make by hand from your pack.");
    if(bench?action(a,link,"Handwork",GOLD,true):
       button(a,link,go==CONSTRUCT?"Assembler":go==PACK?"Cell pack":go==STATION?"Open station":"View queue",go==STATION?GOLD:BLUE,false)){
        if(bench){open_bench(a);return;}
        if(go==STATION){open_panel(a,STATION);a->selected=jam;}
        else if(go==CONSTRUCT)pick_building(a,B_ASSEMBLER);
        else if(go==PACK)pick_item(a,P_BATTERY);
        else{open_panel(a,FABRICATE);a->tab=4;}
        return;
    }
    if(!ready&&!p->sandbox){
        if(button(a,switcher,"Unlock auto orders",MUTED,false))pick_tech(a,T_DRONES);
    }else if(action(a,switcher,on?"Stop auto supply":"Start auto supply",on?CYAN:GOLD,ready)){
        p->auto_supply=!on;p->supply_cursor=0;
        g->supply_status=D_IDLE;g->supply_recipe=-1;
        notice(g,CYAN,"%s",on?"Automatic supply off. Paid jobs will finish.":"Automatic supply on. Orders spend pack materials and cell packs.");
    }
    if(ready&&over(a,switcher))tip(a,"Automatic supply","%s",on?
        "Stop new supply orders. Cancel paid jobs in Fabrication to recover unused ingredients.":
        "Spend pack materials and dispatch charges to supply all placed plans. Hand recipes and gathering stay manual.");
}

static void table(App *a,Rect r,const SupplyBill *bill){
    Game *g=a->g;Canvas *c=&a->screen;
    Id ids[ITEM_COUNT];int n=0;
    for(int i=0;i<bill->count;i++){
        Id id=bill->ids[i];
        if(!a->filter||shortfall(g,bill,id))ids[n++]=id;
    }
    int col=(r.w-24)/7,right=r.x+r.w-23;
    static const char *head[]={"Need","Pack","Queued","Short"};
    text(c,r.x+10,r.y,BOLD,16,MUTED,"MATERIAL");
    for(int j=0;j<4;j++)right_text(c,right-(3-j)*col,r.y,BOLD,16,j==3?GOLD:MUTED,head[j]);
    r.y+=29;r.h-=29;
    if(!n){
        center(c,r,REG,19,MUTED,"All parts stored or queued.");
        return;
    }
    int height=bound(r.h/(bill->manifest?4:9),45,55),rows=r.h/height;
    scroll_bar(a,r,n,rows,&a->scroll);
    if(!a->detail||!bill->need[a->detail]||(a->filter&&!shortfall(g,bill,a->detail))){
        a->detail=ids[0];
        for(int i=0;i<n;i++)if(shortfall(g,bill,ids[i])){a->detail=ids[i];break;}
    }
    for(int i=a->scroll;i<min_i(n,a->scroll+rows);i++){
        Id id=ids[i];
        int pack=inventory(g,id),shortage=shortfall(g,bill,id),need=supply_target(g,bill,id),queued=bill->pending[id];
        Rect row={r.x,r.y+(i-a->scroll)*height,r.w-11,height-4};
        bool selected=a->detail==id;
        panel_box(c,row,selected?0x203b49:over(a,row)?UI_HOVER:UI_DARK,selected?CYAN:UI_EDGE);
        int mid=row.y+row.h/2;
        icon(c,id,row.x+9,mid-15,30);
        fit(c,row.x+48,mid-11,row.w-60-4*col,BOLD,18,selected?CYAN:WHITE,name_of(id));
        int values[]={need,pack,queued,shortage};
        Color colors[]={WHITE,pack>=need?GREEN:MUTED,queued?CYAN:DIM,shortage?GOLD:GREEN};
        for(int j=0;j<4;j++){
            char num[24];count_text(num,sizeof num,values[j]);
            right_text(c,right-(3-j)*col,mid-10,MONO,16,colors[j],num);
        }
        if(over(a,row)&&need!=bill->need[id])tip(a,name_of(id),"%d for plans plus %d for your reserve. %d in the queue. Still short by %d.",
            bill->need[id],need-bill->need[id],queued,shortage);
        else if(over(a,row))tip(a,name_of(id),"%d needed, %d available, %d due from the queue. Still short by %d.",
            need,pack,queued,shortage);
        if(click(a,row))a->detail=id;
    }
}

// Choose an unlocked route with the station and materials at hand. The
// item record links every alternate route, including locked technologies.
static int route(Game *g,const SupplyBill *bill,Id id){
    int best=-1,score=-1;
    for(int i=0;i<recipe_count;i++){
        Recipe *r=&recipes[i];
        if(r->out.id!=id||!unlocked(g,r->tech)||!unlocked(g,machines[r->machine].tech))continue;
        int rank=0;
        if(!r->machine||bill->online[r->machine])rank=2+afford(g,r->in,COUNT(r->in),1);
        else if(g->placed[r->machine])rank=1;
        if(supply_automated(g,bill)&&bill->linked[r->machine])rank+=3;
        if(rank>score){best=i;score=rank;}
    }
    return best;
}

static void detail(App *a,Rect r,const SupplyBill *bill){
    Game *g=a->g;Canvas *c=&a->screen;Id id=a->detail;
    int x=r.x+15,w=r.w-30,y=r.y+13,bottom=r.y+r.h-14;
    int missing=shortfall(g,bill,id);
    panel_box(c,r,UI_DARK,UI_EDGE);
    icon(c,id,x,y,51);
    fit(c,x+63,y,w-152,BOLD,25,WHITE,name_of(id));
    char s[120];
    if(missing)snprintf(s,sizeof s,"%d more needed",missing);
    else snprintf(s,sizeof s,"%s",supply_stock(g,bill,id)>=bill->need[id]?"In stock":"Covered by queue");
    fit(c,x+64,y+31,w-154,BOLD,17,missing?GOLD:GREEN,s);
    if(button(a,(Rect){x+w-88,y+6,88,35},"Sources",BLUE,false)){pick_item(a,id);return;}
    int ri=route(g,bill,id);
    if(!bill->manifest&&id==P_BATTERY)snprintf(s,sizeof s,"%d for machines    /    %d for sites    /    %d reserved",bill->need[id]-bill->fuel,bill->fuel,g->s.p.reserve_packs);
    else if(!bill->manifest&&id==P_PLATE)snprintf(s,sizeof s,"%d for machines    /    %d for upgrades",bill->need[id]-bill->plates,bill->plates);
    else snprintf(s,sizeof s,"%d required    /    %d stored    /    %d queued",bill->need[id],inventory(g,id),bill->pending[id]);
    fit(c,x,y+60,w,REG,17,MUTED,s);
    box(c,x,y+89,w,1,UI_EDGE);
    int batches=1;
    if(ri>=0){
        Recipe *q=&recipes[ri];int k=q->machine;
        batches=bound((missing+q->out.n-1)/q->out.n,1,BATCH);
        Rect station={x,y+102,w,36};
        if(k){
            bool link=supply_automated(g,bill)&&!bill->linked[k];
            if(button(a,station,machines[k].name,bill->online[k]&&!link?CYAN:GOLD,false)){
                if(link)locate_dispatch(a,k);
                else locate_machine(a,ri,batches);
                return;
            }
            machine_art(c,k,x+8,y+107,26,0,0,a->time,false,0);
        }else if(id<MAT_COUNT){
            if(button(a,station,"Survey and mark a site",CYAN,false)){open_panel(a,SURVEY);return;}
        }else center(c,station,BOLD,18,CYAN,"Handwork");
        textf(c,x,y+150,BOLD,15,MUTED,"INPUTS FOR %d",q->out.n);
        right_text(c,x+w,y+150,BOLD,15,MUTED,"PACK / NEED");
        for(int i=0;i<COUNT(q->in);i++){
            stack_row(a,(Rect){x,y+174+31*i,w,30},q->in[i],true);
            if(a->panel!=SUPPLIES)return;
        }
        const char *hint=!k?(id<MAT_COUNT?"Craft by hand or gather in the field.":"Craft by hand in Fabrication."):
            !g->placed[k]?"Build this station first.":!bill->online[k]?"Enable and power this station.":
            supply_automated(g,bill)&&!bill->linked[k]?"Click an empty machine and choose Dispatch.":
            !afford(g,q->in,COUNT(q->in),1)?"Open an ingredient to trace its sources.":"One batch can use stored ingredients.";
        if(id==P_PLATE&&bill->locked_plates){
            snprintf(s,sizeof s,"%d upgrade plates require a later age.",bill->locked_plates);hint=s;
        }
        fit(c,x,bottom-69,w,REG,17,MUTED,hint);
    }else wrap(c,x,y+116,w,REG,18,MUTED,id<MAT_COUNT?
        "Gather this material or check Sources for other ways to obtain it.":
        "No unlocked recipe. Open Sources to check the research requirements.");
    int half=(w-9)/2;
    if(button(a,(Rect){x,bottom-41,half,41},id<MAT_COUNT?"Track on HUD":"Track item",BLUE,false)){
        g->s.target_item=id;open_panel(a,CLOSED);return;
    }
    Rect next={x+half+9,bottom-41,w-half-9,41};
    if(ri>=0){
        snprintf(s,sizeof s,"Recipe  /  %d units",batches*recipes[ri].out.n);
        if(action(a,next,s,GOLD,true)){pick_recipe(a,ri);a->qty=batches;return;}
        if(over(a,next))tip(a,"Fabrication","Inspect %d batches and locate the required machine or craft by hand.",batches);
    }else if(id<MAT_COUNT){
        if(action(a,next,"Survey",GOLD,true))open_panel(a,SURVEY);
    }else if(action(a,next,"View research",GOLD,true)){
        for(int i=0;i<recipe_count;i++)if(recipes[i].out.id==id){
            const Recipe *q=&recipes[i];
            pick_tech(a,!unlocked(g,q->tech)?q->tech:machines[q->machine].tech);
            return;
        }
        pick_item(a,id);
    }
}

static void construction(App *a,Rect area){
    Game *g=a->g;Canvas *c=&a->screen;
    SupplyBill bill;supply_bill(g,&bill);
    int shortages=0;
    for(int i=0;i<bill.count;i++)shortages+=shortfall(g,&bill,bill.ids[i])>0;
    int x=area.x,y=area.y,w=area.w,h=area.h-92;
    automatic(a,(Rect){x,y+h+14,w,78},&bill,shortages);
    if(a->panel!=SUPPLIES)return;
    if(!bill.count){
        int mid=y+h/2;
        machine_art(c,B_DEPOT,x+w/2-36,mid-102,72,0,0,a->time,true,0);
        center(c,(Rect){x,mid-16,w,32},BOLD,24,WHITE,g->s.p.sandbox?"Free construction":"No outstanding plans");
        center(c,(Rect){x,mid+20,w,26},REG,18,MUTED,g->s.p.sandbox?"Machines and upgrades are free in the sandbox.":
            "Place a blueprint or a machine you cannot afford to see its materials here.");
        if(button(a,(Rect){x+w/2-84,mid+66,168,42},"Blueprints",CYAN,false))open_panel(a,SCHEMATICS);
        return;
    }
    int left=w*56/100;
    char s[100];
    snprintf(s,sizeof s,"%d plans    /    %d upgrades    /    %d sites to clear",g->plans,g->upgrades,g->excavations);
    fit(c,x,y+45,left,BOLD,17,MUTED,s);
    snprintf(s,sizeof s,"Shortages (%d)",shortages);
    if(button(a,(Rect){x+left-139,y,139,35},s,GOLD,a->filter)){
        a->filter=!a->filter;a->scroll=0;
    }
    table(a,(Rect){x,y+80,left,h-80},&bill);
    Rect pane={x+left+15,y,w-left-15,h};
    if(a->filter&&!shortages)center(c,pane,REG,18,GREEN,"No shortages.");
    else detail(a,pane,&bill);
}

// A second preview must never silently replace an order already spending
// materials. In that case sub/selected hold only the candidate until chosen.
void prepare_manifest(App *a,int kind,int id){
    Game *g=a->g;Progress *p=&g->s.p;
    SupplyBill bill;
    if(!manifest_bill(g,kind,id,&bill)){
        notice(g,GOLD,"No outstanding cargo for this project.");
        return;
    }
    open_panel(a,SUPPLIES);
    if(p->manifest_auto&&(p->manifest_kind!=kind||p->manifest_id!=id)){
        a->sub=kind;
        a->selected=id;
    }else select_manifest(g,kind,id);
}

static void destination(App *a,int kind,int id){
    switch(kind){
    case MAN_STUDY:pick_tech(a,id);break;
    case MAN_HUB:hub_log(a);a->age=id;break;
    case MAN_MODULE:open_panel(a,ORBIT);a->tab=id;break;
    case MAN_CROWN:crown_view(a,id);break;
    case MAN_SHIP:port_view(a,id);break;
    case MAN_HELIOS:helios_view(a,id);break;
    case MAN_SITE:pick_building(a,site_kit(id).kind);break;
    case MAN_DAWN:case MAN_HABITAT:dawn_view(a,id);a->focus=kind==MAN_DAWN;break;
    }
}

static void order_bar(App *a,Rect r,int kind,int id,int missing,bool ready){
    Game *g=a->g;Progress *p=&g->s.p;Canvas *c=&a->screen;
    int x=r.x+16,y=r.y+11,w=r.w-32;
    panel_box(c,r,UI_SHEET,UI_EDGE);
    char headline[128],info[152];
    bool on=p->manifest_auto,replace=a->sub!=0;
    bool unlocked=supply_unlocked(g);
    const char *label=on?"Stop order":"Order once";
    Color col=WHITE;
    snprintf(headline,sizeof headline,"Prepare one set of materials");
    snprintf(info,sizeof info,"Uses pack ingredients and 1 shipment per job. Each cell pack covers %d jobs.",shipment_size(g));
    if(replace){
        snprintf(headline,sizeof headline,"Preview only");
        snprintf(info,sizeof info,"%s",on?"Your previous order is active. Replacing it stops new jobs for that order.":
            "Select this list before ordering parts.");
        label="Use this list";
    }else if(ready){
        snprintf(headline,sizeof headline,"Materials ready");
        snprintf(info,sizeof info,"Review the requirements and confirm the final payment yourself.");
        col=GREEN;
        label="In stock";
    }else if(!unlocked){
        snprintf(headline,sizeof headline,"%s",missing&&g->placed[B_LAB]?"Make a set from available materials":"Select a part to find its recipe or source");
        snprintf(info,sizeof info,"%s",g->placed[B_LAB]?"Handwork shows the cost before you pay. Remote construction unlocks automatic orders.":
            "Build a research bench to group hand recipes.");
        label="Unlock auto orders";
    }else if(on){
        int ri=g->manifest_recipe;
        const char *state=supply_states[g->manifest_status];
        if(!missing)state="Waiting for queued parts";
        if(ri>=0&&missing&&g->manifest_status!=D_IDLE)
            snprintf(headline,sizeof headline,"%s   /   %s",name_of(recipes[ri].out.id),state);
        else snprintf(headline,sizeof headline,"Order active   /   %s",state);
        snprintf(info,sizeof info,"%d shipments left    /    %d cell packs stored    /    %d reserved",
                 p->shipments_left,inventory(g,P_BATTERY),p->reserve_packs);
        if(p->manifest_mine)snprintf(info,sizeof info,"Mining on    /    %s    /    %d spare packs",
                g->mining_hold?g->mining_hold:p->manifest_mine==2?"128 minimum on land":"Estimated shortages",
                automation_stock(g,P_BATTERY));
        if(g->manifest_status==D_LINK&&ri>=0)
            snprintf(info,sizeof info,"Click %s and select Dispatch.",machines[recipes[ri].machine].name);
        col=missing&&g->manifest_status!=D_RUNNING?GOLD:CYAN;
    }else if(!missing){
        snprintf(headline,sizeof headline,"Waiting for queued parts");
        snprintf(info,sizeof info,"The current queue covers all shortages.");
        label="Queued";
    }
    fit(c,x,y,w-336,BOLD,20,col,headline);
    fit(c,x,y+29,w-336,REG,17,MUTED,info);
    Rect queue={x+w-319,y+4,142,40},order={x+w-169,y+4,169,40};
    bool assembler=on&&!replace&&missing&&g->manifest_status==D_ASSEMBLER;
    bool fuel=on&&!replace&&missing&&g->manifest_status==D_FUEL;
    bool bench=!on&&!replace&&missing&&g->placed[B_LAB];
    if(bench&&over(a,queue))tip(a,"Handwork","Group hand recipes. The bench keeps your completed delivery items separate.");
    if(bench&&!unlocked?action(a,queue,"Handwork",GOLD,true):
       button(a,queue,bench?"Handwork":assembler?"Assembler":fuel?"Cell pack":"View queue",bench?GOLD:BLUE,false)){
        if(bench){open_bench(a);return;}
        if(assembler)pick_building(a,B_ASSEMBLER);
        else if(fuel)pick_item(a,P_BATTERY);
        else{open_panel(a,FABRICATE);a->tab=4;}
        return;
    }
    if(!replace&&!ready&&!unlocked){
        if(button(a,order,label,MUTED,false))pick_tech(a,T_DRONES);
        if(over(a,order))tip(a,"Automatic orders","Remote construction unlocks automatic orders in a later age. Your bench can group hand recipes.");
        return;
    }
    if(action(a,order,label,on&&!replace?CYAN:GOLD,replace||(!ready&&(on||missing)))){
        if(replace){
            select_manifest(g,kind,id);a->sub=0;
            notice(g,CYAN,"List selected. Any paid jobs will finish.");
        }else{
            p->manifest_auto=!on;p->manifest_moves=p->manifest_mine=0;g->mining_hold=NULL;
            g->manifest_recipe=-1;g->manifest_status=D_IDLE;
            notice(g,CYAN,"%s",on?"Order stopped. Paid jobs will finish.":"Stations will prepare this list once. Confirm the final payment yourself.");
        }
        return;
    }
    if(over(a,order)&&!replace&&!ready&&unlocked)tip(a,"One-time order","%s",on?
        "Stop new jobs. Cancel paid jobs in Fabrication to recover their unused materials.":
        "Orders spend ingredients and shipping charges. Use Inputs to request mining. Orders stop when parts arrive.");
}

static void milestone(App *a,Rect area,int kind,int id,const SupplyBill *bill){
    Game *g=a->g;Canvas *c=&a->screen;
    int x=area.x,y=area.y,w=area.w,h=area.h-92,left=w*56/100;
    int missing=0,stored=0;
    for(int i=0;i<bill->count;i++){
        Id part=bill->ids[i];
        missing+=shortfall(g,bill,part)>0;
        stored+=inventory(g,part)>=bill->need[part];
    }
    bool ready=stored==bill->count;
    static const char *links[]={"","View study","View Hub","View orbit","View Crown","View ship","View colony","View habitat","View Helios","Build"};
    _Static_assert(COUNT(links)==MAN_SITE+1,"link for each cargo destination");
    if(button(a,(Rect){x+left-133,y,133,35},links[kind],ready?GREEN:BLUE,false)){
        destination(a,kind,id);return;
    }
    Rect clear={x+left-225,y,84,35};
    if(!a->sub&&over(a,clear))tip(a,"Clear list","Stop new jobs and remove this list. Paid jobs stay in Fabrication.");
    if(button(a,clear,a->sub?"Back":"Clear",MUTED,false)){
        if(!a->sub){
            if(g->s.p.manifest_auto)notice(g,CYAN,"List cleared. Paid jobs will finish.");
            select_manifest(g,MAN_NONE,0);
        }
        open_panel(a,SUPPLIES);return;
    }
    char title[112];
    switch(kind){
    case MAN_STUDY:snprintf(title,sizeof title,"Research   /   %s",techs[id].name);break;
    case MAN_HUB:snprintf(title,sizeof title,"Hub   /   %s",stages[id].name);break;
    case MAN_MODULE:snprintf(title,sizeof title,"%s   /   Module %d",module_name[id],g->s.p.orbital[id]+1);break;
    case MAN_HELIOS:snprintf(title,sizeof title,"Helios   /   %s",lands[id].name);break;
    case MAN_SITE:{
        SiteKit k=site_kit(id);
        snprintf(title,sizeof title,"%d x %s   /   +%d%s",k.count,machines[k.kind].name,k.level,k.fuel?" with fuel":"");
        break;
    }
    case MAN_SHIP:snprintf(title,sizeof title,"Starport   /   %s",ships[id].name);break;
    case MAN_DAWN:snprintf(title,sizeof title,"%s   /   Restoration",lands[id].name);break;
    case MAN_HABITAT:snprintf(title,sizeof title,"%s   /   %s",lands[id].name,nurseries[id].name);break;
    default:snprintf(title,sizeof title,"Crown   /   %s",crown[id].name);break;
    }
    bool crew=kind==MAN_HUB&&id==MINING_HUB&&!a->sub;
    if(crew){
        Rect keep={x+left-169,y+46,168,36};
        if(over(a,keep))tip(a,"First mining crew","Order 24 drones. The Hub takes 16. The extra 8 cost parts and time. A launched one-time crew counts toward the target.");
        if(button(a,keep,g->s.p.keep_hub_crew?"Keep 8 drones   On":"Keep 8 drones   Off",CYAN,g->s.p.keep_hub_crew)){
            keep_hub_crew(g,!g->s.p.keep_hub_crew);
            return;
        }
    }
    fit(c,x,y+50,left-(crew?182:0),BOLD,23,WHITE,title);
    table(a,(Rect){x,y+94,left,h-161},bill);
    int base=y+h-61;
    bar(c,(Rect){x,base,left-10,5},stored/(float)bill->count,CYAN);
    textf(c,x,base+15,BOLD,17,ready?GREEN:CYAN,"%d of %d stacks in pack",stored,bill->count);
    if(kind==MAN_CROWN){
        int cuts=g->s.p.belt_ore[id]<(uint64_t)crown[id].ore?(int)g->s.p.belt_ore[id]:crown[id].ore;
        snprintf(title,sizeof title,"Mine cuts   %d / %d",cuts,crown[id].ore);
        right_text(c,x+left-10,base+15,BOLD,17,cuts<crown[id].ore?GOLD:GREEN,title);
    }
    fit(c,x,base+40,left-10,REG,16,MUTED,crew?
        (g->s.p.keep_hub_crew?"Target 24 drones. The Hub takes 16. Keep 8 for mining.":"The Hub takes 16 drones. Order 8 extra to start mining."):kind==MAN_CROWN?
        "Only bores and drones at this asteroid count toward mine cuts.":kind==MAN_SHIP?
        "The dock takes parts as they arrive. Order ore from the ship screen.":kind==MAN_DAWN?
        "Use Worlds to mine the ore and deliver the parts.":kind==MAN_HABITAT?
        "Return to the habitat to add each material in sequence.":kind==MAN_HELIOS?
        "Order both belt ores in Helios. Install the relay to spend the parts.":kind==MAN_SITE?
        "Build and upgrade the machines to spend the parts. Load fuel on site.":
        "You can still use these parts for other projects.");
    order_bar(a,(Rect){x,y+h+14,w,78},kind,id,missing,ready);
    if(a->panel!=SUPPLIES)return;
    detail(a,(Rect){x+left+15,y,w-left-15,h},bill);
}

static const char *source_kind[]={"Mine","Station","Study","Craft","Sources"};

static void input_table(App *a,Rect r,const Sourcing *s){
    Canvas *c=&a->screen;
    int x=r.x,y=r.y,right=x+r.w-21;
    text(c,x+10,y,BOLD,16,MUTED,"MATERIAL");
    text(c,right-230,y,BOLD,16,MUTED,"ACTION");
    right_text(c,right-82,y,BOLD,16,MUTED,"Ordered");
    right_text(c,right,y,BOLD,16,GOLD,"Short");
    r.y+=26;r.h-=26;
    if(!s->count){
        center(c,r,REG,18,MUTED,"No extra inputs needed right now.");
        return;
    }
    int pitch=bound(r.h/7,40,53),rows=r.h/pitch;
    scroll_bar(a,r,s->count,rows,&a->scroll);
    for(int j=a->scroll;j<min_i(s->count,a->scroll+rows);j++){
        const SourceRow *v=&s->rows[j];
        Rect row={x,r.y+(j-a->scroll)*pitch,r.w-11,pitch-3};
        bool selected=a->detail==v->id;
        panel_box(c,row,selected?0x203b49:over(a,row)?UI_HOVER:UI_DARK,selected?CYAN:UI_EDGE);
        int mid=row.y+row.h/2;
        icon(c,v->id,x+9,mid-14,28);
        fit(c,x+46,mid-11,right-285-x,BOLD,18,selected?CYAN:WHITE,name_of(v->id));
        text(c,right-230,mid-10,BOLD,16,v->kind==SRC_MINE?BLUE:LILAC,source_kind[v->kind]);
        char buf[32];count_text(buf,sizeof buf,v->incoming);
        right_text(c,right-82,mid-10,MONO,16,v->incoming?CYAN:DIM,buf);
        count_text(buf,sizeof buf,v->missing);
        right_text(c,right,mid-10,MONO,16,v->missing?GOLD:GREEN,buf);
        if(click(a,row))a->detail=v->id;
        if(over(a,row))tip(a,name_of(v->id),"%d more needed. %d covered by crews and depot loads. Check Dispatch if deliveries stop.",v->missing,v->incoming);
    }
}

static void input_source(App *a,Rect r,const SourceRow *row,int kind,int id){
    Game *g=a->g;Canvas *c=&a->screen;
    int x=r.x+15,y=r.y+14,w=r.w-30,half=(w-8)/2;
    panel_box(c,r,UI_DARK,UI_EDGE);
    if(!row){
        center(c,(Rect){x,y,w,r.h/2-5},BOLD,21,GREEN,"No outstanding inputs");
        wrap(c,x,y+r.h/2-4,w,REG,17,MUTED,"Check the order for parts still in fabrication. This estimate excludes power, shipping and travel costs.");
        return;
    }
    char info[160];
    Id part=row->id;
    icon(c,part,x,y,48);
    fit(c,x+59,y,w-151,BOLD,24,WHITE,name_of(part));
    snprintf(info,sizeof info,"%d short   /   %d ordered",row->missing,row->incoming);
    fit(c,x+59,y+31,w-151,BOLD,17,row->missing?GOLD:GREEN,info);
    if(button(a,(Rect){x+w-84,y+5,84,36},"Sources",BLUE,false)){pick_item(a,part);return;}
    box(c,x,y+63,w,1,UI_EDGE);
    Rect go={x,r.y+r.h-54,half,40},next={x+half+8,go.y,w-half-8,40};
    if(row->kind==SRC_MINE){
        bool belt=kind==MAN_CROWN&&part==asteroids[id].ore;
        Point site=belt?belt_site(g->w.seed,id,g->s.p.belt_sector):row->site;
        int crew=-1;
        for(int i=0;i<MAX_MARKS;i++)
            if(g->s.p.wings[i].drones&&mined(g->s.p.wings[i].raw)==part){crew=i;break;}
        Point view=site;
        bool known=belt||drill_site(g,part,site,&view);
        snprintf(info,sizeof info,"%s    /    %lld, %lld",belt?asteroids[id].name:known?"Deposit":"Scout nearby",(long long)view.x,(long long)view.y);
        fit(c,x,y+77,w,BOLD,19,CYAN,info);
        if(crew>=0)snprintf(info,sizeof info,"Crew %02d    /    %s    /    %d drones",crew+1,wing_states[g->wing_status[crew]],g->s.p.wings[crew].drones);
        else if(row->incoming&&!row->missing)snprintf(info,sizeof info,"Check the depot for the incoming load.");
        else if(!belt&&g->s.p.ground_radius[part])
            snprintf(info,sizeof info,"Drones resume at X %lld, Y %lld.",(long long)site.x,(long long)site.y);
        else snprintf(info,sizeof info,"%s",known?"Check for ore before travelling. Veins can run dry.":"Known site depleted. Check the Guide for alternatives.");
        fit(c,x,y+106,w,REG,17,MUTED,info);
        if(crew>=0&&go.y-y>=201){
            int height=min_i(98,go.y-y-144);
            drone_run(a,(Rect){x,y+137+(go.y-y-144-height)/2,w,height},crew);
        }
        if(button(a,go,"View site",BLUE,false)){
            select_tool(a,DRILL,0);focus_camera(a,view.x,view.y);return;
        }
        if(crew>=0){
            if(action(a,next,"View crew",CYAN,true))choose_wing(a,crew,0);
        }else if(row->missing&&row->drone&&unlocked(g,T_DRONES)){
            if(action(a,next,"Send drones",GOLD,true)){
                Point mine=ground_origin(g,part,known?view:site);
                int mark=belt?belt_mark(g,id,true):guide_mine(g,mine,part,true);
                if(mark<0){open_panel(a,SURVEY);notice(g,GOLD,"Free a waypoint to mark this mine.");}
                else mine_lot(a,mark,part,row->missing);
            }
            if(over(a,next))tip(a,"Mine once","Preview %d units. This can reuse an idle Guide waypoint. Confirm the crew and costs in Dispatch.",row->missing);
        }else if(button(a,next,"Track on HUD",CYAN,false)){
            g->s.target_item=part;open_panel(a,CLOSED);
        }
        return;
    }
    int recipe=row->recipe;
    const char *step=row->kind==SRC_STATION?"Build or power this station":row->kind==SRC_TECH?"Research required":
        row->kind==SRC_HAND?"Order this batch yourself":"Check alternate recipes";
    fit(c,x,y+77,w,BOLD,19,LILAC,step);
    if(row->kind==SRC_STATION)snprintf(info,sizeof info,"%s",machines[row->machine].name);
    else if(row->kind==SRC_TECH)snprintf(info,sizeof info,"%s",techs[row->tech].name);
    else if(recipe>=0)snprintf(info,sizeof info,"%s    /    %s",name_of(recipes[recipe].out.id),row->machine?machines[row->machine].name:"Handwork");
    else snprintf(info,sizeof info,"The estimate stops here.");
    fit(c,x,y+106,w,REG,17,WHITE,info);
    if(button(a,go,"Track on HUD",BLUE,false)){
        g->s.target_item=part;open_panel(a,CLOSED);return;
    }
    const char *label=row->kind==SRC_STATION?"View station":row->kind==SRC_TECH?"View research":recipe>=0?"View recipe":"Item record";
    if(action(a,next,label,GOLD,true)){
        if(row->kind==SRC_STATION)pick_building(a,row->machine);
        else if(row->kind==SRC_TECH)pick_tech(a,row->tech);
        else if(recipe>=0){
            Recipe *q=&recipes[recipe];
            int n=q->out.id==part?q->out.n:q->by.n;
            pick_recipe(a,recipe);a->qty=bound(1+(row->missing-1)/n,1,BATCH);
        }else pick_item(a,part);
    }
}

static void travel_limit(App *a,Rect rect,int *moves){
    const int choices[]={0,4,-4,16,-16,64,-64};
    const char *labels[]={"Stay here","East 4","West 4","East 16","West 16","East 64","West 64"};
    int selected=0;
    for(int i=1;i<COUNT(choices);i++)if(choices[i]==*moves)selected=i;
    if(button(a,rect,labels[selected],GOLD,*moves!=0))
        *moves=choices[(selected+1)%COUNT(choices)];
    if(over(a,rect))tip(a,"Ground travel per new crew","Each new Guide crew can move that many times after depletion. Moves cost one spare pack each. Active crews keep their limit. Named pins stay put.");
}
static void mining_option(App *a,Rect r,int kind){
    Game *g=a->g;Progress *p=&g->s.p;Canvas *c=&a->screen;
    bool enabled=kind&&p->manifest_auto&&!a->sub;
    bool unlocked_now=unlocked(g,T_QUANTUM)&&supply_unlocked(g)&&g->w.terrain==PLANET;
    bool on=enabled&&p->manifest_mine;
    int x=r.x+15,y=r.y+12,w=r.w-30;
    panel_box(c,r,UI_SHEET,UI_EDGE);
    fit(c,x,y,w,BOLD,20,on?CYAN:WHITE,on?"Automatic mining   /   On":"Automatic mining");
    if(!kind||!unlocked_now||!enabled){
        const char *note=!kind?"Send individual crews for building materials. Automatic mining runs with one-time milestone orders.":
            !unlocked_now?"Research Quantum memory and Remote construction to let crews mine for a paid order.":
            a->sub?"Use this list and start a one-time order before assigning crews.":
            "Start a one-time order below to let spare drones mine for this list. Mining stays off until you enable it.";
        wrap(c,x,y+33,w,REG,17,MUTED,note);
        if(kind&&!unlocked_now&&button(a,(Rect){x,r.y+r.h-48,w,36},"View research",BLUE,false))
            pick_tech(a,!supply_unlocked(g)?T_DRONES:T_QUANTUM);
        return;
    }
    char info[124];
    snprintf(info,sizeof info,"Up to %d drones per crew. One cell pack pays for %d cuts.",min_i(32,wing_limit(g)),wing_pack(g));
    fit(c,x,y+32,w,REG,17,MUTED,info);
    fit(c,x,y+55,w,REG,17,on&&g->mining_hold?GOLD:MUTED,on&&g->mining_hold?g->mining_hold:"Crews use depot power and return after delivery.");
    int third=(w-12)/3,bottom=r.y+r.h-50;
    Rect mode={x,bottom,third,38},move={x+third+6,bottom,third,38};
    Rect toggle={move.x+third+6,bottom,w-2*third-12,38};
    // Set a per-crew limit before spending any packs. Existing crews keep
    // their original limits, including after the order is switched off.
    travel_limit(a,move,&p->manifest_moves);
    if(on){
        if(button(a,mode,p->manifest_mine==2?"Min. 128":"Exact amount",BLUE,false))
            p->manifest_mine=3-p->manifest_mine;
        if(over(a,mode))tip(a,"Order size","Switch between the estimated shortage and a minimum of 128 per ground run. Larger runs use more power, packs and storage. Active crews finish their current run.");
    }else if(button(a,mode,"Fuel reserve",BLUE,false))choose_wing(a,-1,0);
    if(action(a,toggle,on?"Stop mining":"Start mining",on?CYAN:GOLD,true)){
        p->manifest_mine=!on;g->mining_hold=NULL;
        notice(g,CYAN,"%s",on?"Mining off. Assigned crews will finish.":"Mining on. Spare drones will spend power and cell packs for this order.");
    }
    if(over(a,toggle))tip(a,"Automatic mining","%s",on?"Stop new runs. Recall existing crews in Dispatch.":
        "Uses available drones, reusable Guide marks and charged depots. The reserve set in Dispatch is protected. Change batch size after starting.");
}

static bool missing_link(App *a,Rect r,const Sourcing *src){
    int k=src->link_machine;
    char label[120];
    if(src->links==1)snprintf(label,sizeof label,"Link %s to Dispatch    /    Locate  >",machines[k].name);
    else snprintf(label,sizeof label,"%d links needed    /    Locate %s  >",src->links,machines[k].name);
    if(button(a,r,label,GOLD,false)){
        locate_dispatch(a,k);
        return true;
    }
    if(over(a,r))tip(a,"Dispatch needs a machine","Click an empty %s and choose Dispatch. Local machines keep their belts and inputs.",machines[k].name);
    return false;
}

static void inputs(App *a,Rect area,int kind,int id,const SupplyBill *bill){
    Game *g=a->g;Canvas *c=&a->screen;
    int x=area.x,y=area.y,w=area.w,h=area.h-92,left=w*56/100;
    int missing=0,stored=0;
    for(int i=0;i<bill->count;i++){
        Id part=bill->ids[i];
        missing+=shortfall(g,bill,part)>0;
        stored+=supply_stock(g,bill,part)>=bill->need[part];
    }
    Sourcing s;sourcing(g,bill,&s);
    char buf[140];
    snprintf(buf,sizeof buf,"%s    /    %d %s",kind?"Milestone inputs":"Construction inputs",s.count,s.count==1?"material":"materials");
    fit(c,x,y+47,left,BOLD,21,WHITE,buf);
    if(s.links){
        if(missing_link(a,(Rect){x,y+70,left-6,34},&s))return;
    }else fit(c,x,y+75,left-6,REG,16,s.partial?GOLD:MUTED,s.partial?
        "Partial estimate. Check Sources for alternate recipes.":"Estimated from available recipes. Shipping and fuel cost extra.");
    input_table(a,(Rect){x,y+109,left,h-109},&s);
    const SourceRow *row=s.count?&s.rows[0]:NULL;
    for(int i=0;i<s.count;i++)if(s.rows[i].id==a->detail)row=&s.rows[i];
    a->detail=row?row->id:0;
    Rect side={x+left+15,y,w-left-15,h-163};
    input_source(a,side,row,kind,id);
    if(a->panel!=SUPPLIES)return;
    mining_option(a,(Rect){side.x,y+h-150,side.w,150},kind);
    if(a->panel!=SUPPLIES)return;
    Rect strip={x,y+h+14,w,78};
    if(kind)order_bar(a,strip,kind,id,missing,stored==bill->count);
    else automatic(a,strip,bill,missing);
}

static void age_inputs(App *a,Rect area){
    Game *g=a->g;Canvas *c=&a->screen;
    int x=area.x,y=area.y,w=area.w,h=area.h-92,left=w*56/100;
    Sourcing s;age_sourcing(g,&s);
    for(int j=1;j<s.count;j++){
        SourceRow row=s.rows[j];
        int i=j;
        while(i>0&&s.rows[i-1].missing<row.missing){s.rows[i]=s.rows[i-1];--i;}
        s.rows[i]=row;
    }
    char buf[144];
    snprintf(buf,sizeof buf,"%s    /    %d materials",ages[rank_of(g)],s.count);
    fit(c,x,y+47,left,BOLD,21,WHITE,buf);
    fit(c,x,y+75,left-6,REG,16,s.partial?GOLD:MUTED,s.partial?
        "Partial forecast. Some recipes need more research.":"Remaining studies, Hub delivery and new workshop stations.");
    input_table(a,(Rect){x,y+109,left,h-109},&s);
    const SourceRow *row=s.count?&s.rows[0]:NULL;
    for(int i=0;i<s.count;i++)if(s.rows[i].id==a->detail)row=&s.rows[i];
    a->detail=row?row->id:0;
    Rect side={x+left+15,y,w-left-15,h-163};
    input_source(a,side,row,0,0);
    if(a->panel!=SUPPLIES)return;
    Rect stock={side.x,y+h-150,side.w,150};
    panel_box(c,stock,UI_SHEET,UI_EDGE);
    int tx=stock.x+15,ty=stock.y+13,tw=stock.w-30;
    int more=row?min_i(row->missing,free_space(g,row->id)):0;
    if(row){
        int held=inventory(g,row->id),capacity=storage_capacity(g,row->id);
        snprintf(buf,sizeof buf,"Pack    /    %d of %d",held,capacity);
        fit(c,tx,ty,tw,BOLD,19,WHITE,buf);
        bar(c,(Rect){tx,ty+33,tw,6},held/(float)max_i(1,capacity),BLUE);
        if(more)snprintf(buf,sizeof buf,"Collect %d more to carry %d.",more,held+more);
        else snprintf(buf,sizeof buf,"%s",row->missing?"No space for a new load.":"Already covered by deliveries.");
        fit(c,tx,ty+51,tw,REG,17,MUTED,buf);
        if(more<row->missing)snprintf(buf,sizeof buf,"%d will still be needed. Use a crate for more room.",row->missing-more);
        else snprintf(buf,sizeof buf,"The forecast uses recipes from the whole age.");
        fit(c,tx,ty+77,tw,REG,17,MUTED,buf);
        fit(c,tx,ty+103,tw,REG,17,CYAN,"Stock and recipe changes can shift these amounts.");
    }else center(c,stock,BOLD,18,CYAN,"No more gathering in this estimate.");
    Rect strip={x,y+h+14,w,78};
    panel_box(c,strip,UI_SHEET,UI_EDGE);
    if(a->trip_item)snprintf(buf,sizeof buf,"%s    /    %d of %d",name_of(a->trip_item),inventory(g,a->trip_item),a->trip_goal);
    else snprintf(buf,sizeof buf,"Plan one supply trip");
    fit(c,x+16,strip.y+11,w-368,BOLD,20,WHITE,buf);
    fit(c,x+16,strip.y+40,w-368,REG,17,MUTED,"Track a pack target until you finish, end the trip or leave this world.");
    Rect back={x+w-340,strip.y+15,143,40},go={x+w-188,strip.y+15,172,40};
    if(button(a,back,a->trip_item?"End trip":"View Guide",BLUE,false)){
        if(a->trip_item)a->trip_item=0;
        else open_panel(a,GUIDE);
        return;
    }
    if(row&&row->missing&&!more){
        if(action(a,go,"View crate",GOLD,true))pick_building(a,B_CRATE);
    }else{
        if(more)snprintf(buf,sizeof buf,"Track %d more",more);
        else snprintf(buf,sizeof buf,"No shortage");
        if(action(a,go,buf,GOLD,more>0))plan_trip(a,row->id,more,row->site);
    }
}

static int exact_target(const Progress *p,int recipe,int target){
    for(int i=0;i<p->order_count;i++)
        if(p->orders[i].recipe==recipe&&p->orders[i].target==target)return i;
    return -1;
}

void review_stock(App *a,int recipe,int target){
    if(recipe<0||recipe>=recipe_count||!recipes[recipe].machine||target<1||target>100000000)return;
    a->stock_back=a->panel==DISPATCHER&&a->tab==4?(a->sub?a->qty:-a->qty):0;
    open_panel(a,SUPPLIES);
    a->focus=3;a->recipe=recipe;a->qty=target;
    int k=exact_target(&a->g->s.p,recipe,target);
    a->stock_draft=(MineRule){min_i(32,wing_limit(a->g)),0};
    if(k>=0&&a->g->s.p.mine_rules[k].crew)a->stock_draft=a->g->s.p.mine_rules[k];
}

void close_stock_inputs(App *a){
    if(a->stock_back){
        int n=a->stock_back;
        stock_contracts(a,n>0);a->qty=abs(n);
    }else{
        bool once=a->stock_once;
        pick_order(a,a->recipe,a->qty);
        a->stock_once=once;
    }
}

static void stock_mining(App *a,Rect rect,int ri,int target,const SupplyBill *bill){
    Game *g=a->g;Progress *p=&g->s.p;Canvas *c=&a->screen;
    Id id=recipes[ri].out.id;
    int k=exact_target(p,ri,target);
    bool available=unlocked(g,T_QUANTUM)&&supply_unlocked(g)&&g->w.terrain==PLANET;
    bool on=k>=0&&p->mine_rules[k].crew,paused=k>=0&&p->orders[k].paused;
    int x=rect.x+14,y=rect.y+10,w=rect.w-28,bottom=rect.y+rect.h-52;
    panel_box(c,rect,UI_SHEET,on&&!paused?CYAN:UI_EDGE);
    char s[144];
    icon(c,id,x,y,36);
    fit(c,x+46,y,w-174,BOLD,19,WHITE,name_of(id));
    right_text(c,x+w,y+3,BOLD,14,on&&!paused?CYAN:DIM,paused?"PAUSED":on?"MINING ON":"STOCK TARGET");
    int short_n=shortfall(g,bill,id);
    snprintf(s,sizeof s,"%d stored    /    %d due    /    %d short",inventory(g,id),bill->pending[id],short_n);
    fit(c,x+46,y+23,w-46,REG,16,MUTED,s);
    bar(c,(Rect){x,y+50,w,5},(float)(target-short_n)/target,GREEN);
    if(id==P_DRONE&&on&&over(a,(Rect){x,y,w,60}))
        tip(a,"Incoming drones","Includes %d on one-time mining runs. Crews maintaining stock stay deployed.",returning_drones(g));
    if(k<0||!available||(paused&&!on)){
        const char *info=k<0?"Set this target in Dispatch before assigning crews.":
            paused?"Resume the order in Dispatch to start mining.":
            p->sandbox?"Ingredient mining requires an expedition.":"Research Quantum memory and Remote construction to auto-mine.";
        wrap(c,x,y+70,w,REG,17,MUTED,info);
        if(button(a,(Rect){x,bottom,w,40},k<0?"Review target":"View order",GOLD,false))pick_order(a,ri,target);
        return;
    }
    int packs=automation_stock(g,P_BATTERY);
    int fee=!p->shipments_left;
    if(fee)snprintf(s,sizeof s,"%d spare packs    /    1 to ship    /    %d cuts per pack",packs,wing_pack(g));
    else snprintf(s,sizeof s,"%d spare packs    /    %d shipments    /    %d cuts per pack",packs,p->shipments_left,wing_pack(g));
    fit(c,x,y+65,w,BOLD,16,packs<=fee?GOLD:CYAN,s);
    MineRule *rule=&a->stock_draft;
    if(on){
        MineRule m=p->mine_rules[k];
        if(m.moves)snprintf(s,sizeof s,"Up to %d drones per crew    /    %d moves %s",m.crew,abs(m.moves),m.moves>0?"east":"west");
        else snprintf(s,sizeof s,"Up to %d drones per crew    /    Stay at each deposit",m.crew);
        const char *hold=paused?"Paused. Deployed crews finish their current runs.":g->stock_hold[k];
        fit(c,x,y+90,w,REG,16,hold?GOLD:MUTED,hold?hold:s);
        Rect crews={x,bottom,(w-6)/2,40},stop={x+(w-6)/2+6,bottom,w-(w-6)/2-6,40};
        if(button(a,crews,"Dispatch",BLUE,false)){choose_wing(a,-1,0);return;}
        if(button(a,stop,"Stop mining",CYAN,false)){
            mine_order(g,k,0,0);
            notice(g,CYAN,"No new crews. Existing runs and stock orders continue.");
        }
        if(over(a,stop))tip(a,"Stop assigning crews","Current setting is %d drones per crew and %d moves. Stop to change it. Paid flights finish.",m.crew,abs(m.moves));
        return;
    }
    fit(c,x,y+90,w,REG,16,MUTED,rule->moves?"Each move costs 1 pack. Your reserve stays protected.":
         "Crews use depot power and spare packs when stock drops.");
    int third=(w-12)/3;
    Rect size={x,bottom,third,40},move={x+third+6,bottom,third,40},start={x+2*third+12,bottom,w-2*third-12,40};
    snprintf(s,sizeof s,"%d / crew",rule->crew);
    if(button(a,size,s,BLUE,false)){
        int cap=wing_limit(g);
        rule->crew=rule->crew>=cap?min_i(8,cap):min_i(4*rule->crew,cap);
    }
    if(over(a,size))tip(a,"Crew limit","Borrow up to %d drones per run. Drones share the available fleet between materials. Each active crew adds up to %d W.",rule->crew,wing_watts(rule->crew));
    travel_limit(a,move,&rule->moves);
    if(action(a,start,"Start mining",GOLD,true)){
        const char *why=mine_order(g,k,rule->crew,rule->moves);
        if(why)notice(g,RED,"%s",why);
        else notice(g,CYAN,"Mining on. Drones spend spare packs until stock recovers.");
    }
    if(over(a,start))tip(a,"Mine ingredients as needed","Use idle drones, Guide waypoints and powered depots for as long as this order is active. Changing the target stops mining. Dispatch protects your reserve of %d packs.",p->reserve_packs);
}
static void stock_inputs(App *a,Rect r){
    Game *g=a->g;Canvas *c=&a->screen;SupplyBill bill;Sourcing src;
    int x=r.x,y=r.y,w=r.w,h=r.h,left=w*56/100,ri=a->recipe,n=a->qty;
    if(!order_bill(g,ri,n,&bill)){open_panel(a,DISPATCHER);return;}
    const Recipe *q=&recipes[ri];Id id=q->out.id;
    sourcing(g,&bill,&src);
    char s[192];
    if(button(a,(Rect){x,y,150,35},a->stock_back?"<  Factory orders":"<  Stock orders",CYAN,false)){close_stock_inputs(a);return;}
    snprintf(s,sizeof s,"%s   /   Target %d",name_of(id),n);
    fit(c,x+165,y+3,left-170,BOLD,21,WHITE,s);
    snprintf(s,sizeof s,"%s    /    %d per batch",machines[q->machine].name,q->out.n);
    fit(c,x,y+48,left-5,BOLD,19,GOLD,s);
    if(src.links){
        if(missing_link(a,(Rect){x,y+70,left-6,34},&src))return;
    }else fit(c,x,y+76,left-7,REG,16,src.partial?GOLD:MUTED,src.partial?
        "Partial estimate. Check Sources for missing inputs.":"Estimates change with batch size. Shipping and power cost extra.");
    input_table(a,(Rect){x,y+110,left,h-110},&src);
    const SourceRow *row=src.count?&src.rows[0]:NULL;
    for(int i=0;i<src.count;i++)if(src.rows[i].id==a->detail)row=&src.rows[i];
    a->detail=row?row->id:0;
    Rect side={x+left+15,y,w-left-15,h-194};
    input_source(a,side,row,0,0);
    if(a->panel!=SUPPLIES)return;
    stock_mining(a,(Rect){side.x,y+h-182,side.w,182},ri,n,&bill);
}
void supply_panel(App *a,Rect area){
    Game *g=a->g;Progress *p=&g->s.p;
    if(a->focus==3){stock_inputs(a,area);return;}
    if(p->sandbox){construction(a,area);return;}
    int kind=a->sub?a->sub:p->manifest_kind,id=a->sub?a->selected:p->manifest_id;
    bool showing=kind&&!a->tab;
    if(a->modal){
        SupplyBill current;
        if(!showing)supply_bill(g,&current);
        else if(!manifest_bill(g,kind,id,&current)){a->modal=0;return;}
        bench_panel(a,area,&current);return;
    }
    const char *plans=p->auto_supply?"Plans  On":"Plans";
    const char *list=kind?(p->manifest_auto&&!a->sub?"Order active":"Milestone"):p->won?"Orbit":"Hub delivery";
    int x=area.x,y=area.y;
    if(button(a,(Rect){x,y,82,35},plans,CYAN,!showing&&!a->focus)&&(showing||a->focus)){
        a->tab=1;a->focus=a->detail=a->scroll=a->filter=0;
        return;
    }
    if(button(a,(Rect){x+88,y,116,35},list,CYAN,showing&&!a->focus)&&(!showing||a->focus)){
        if(!kind){
            if(p->won)open_panel(a,ORBIT);
            else prepare_manifest(a,MAN_HUB,p->tier);
            return;
        }
        a->tab=0;a->focus=a->detail=a->scroll=a->filter=0;
        return;
    }
    Rect link={x+210,y,84,35};
    if(button(a,link,"Inputs",GOLD,a->focus==1)){
        a->focus=a->focus==1?0:1;a->detail=a->scroll=a->filter=0;
        return;
    }
    if(over(a,link))tip(a,"Raw inputs","Estimate missing ore, research and stations. Send mining crews for the selected materials.");
    if(a->focus&&!p->won&&g->w.terrain==PLANET){
        if(button(a,(Rect){x+302,y,113,35},"This age",CYAN,a->focus==2)){
            a->focus=a->focus==2?1:2;a->detail=a->scroll=a->filter=0;
            return;
        }
        if(a->focus==2){age_inputs(a,area);return;}
    }
    SupplyBill bill;
    if(!showing){
        if(a->focus){supply_bill(g,&bill);inputs(a,area,0,0,&bill);}
        else construction(a,area);
        return;
    }
    if(manifest_bill(g,kind,id,&bill)){
        if(a->focus)inputs(a,area,kind,id,&bill);
        else milestone(a,area,kind,id,&bill);
    }else{
        if(!a->sub)select_manifest(g,MAN_NONE,0);
        open_panel(a,SUPPLIES);
    }
}
