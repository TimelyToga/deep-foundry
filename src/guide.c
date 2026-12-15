#include "industry_internal.h"
#include "sourcing.h"
#include "landmark.h"
#include "procure.h"

static int unmet(Game *g, const int req[3]) {
    for (int i = 0; i < 3; i++)
        if (req[i] > 0 && !unlocked(g, req[i])) return req[i];
    return 0;
}

const char *binding(App *a,const char *action) {
    for (int i=0;i<settings_key_count();i++) if (!strcmp(action_name(i),action)) {
        const char *key=key_name(a,i);
        if (key && *key) return key;
    }
    return action;
}

void plan_trip(App *a, Id item, int more, Point site) {
    Game *g=a->g;
    if(!item||item>=MAT_COUNT||more<=0||!diggable(item,rank_of(g)))return;
    int extra=min_i(free_space(g,item),more);
    if(extra<=0){notice(g,GOLD,"Make room for %s first.",name_of(item));return;}
    g->s.target_item=0;
    a->trip_goal=inventory(g,item)+extra;
    a->trip_item=item;
    select_tool(a,DRILL,0);
    drill_site(g,item,site,&site);
    focus_camera(a,site.x,site.y);
    notice(g,CYAN,"Gather %d more %s   /   Guide to stop tracking",extra,name_of(item));
}

// Age selector, shared between the Hub log and the research tree. The small
// cells below the age name record the eight individual technology unlocks.
Rect age_tabs(App *a, Rect r) {
    Game *g = a->g;
    Canvas *c = &a->screen;
    int h = r.h < 525 ? 45 : 53;
    for (int i = 0; i < TIERS; i++) {
        int x = r.x + i*(r.w+5)/TIERS;
        Rect slot = {x, r.y, r.x+(i+1)*(r.w+5)/TIERS-x-5, h};
        bool on = a->age == i, hot = over(a, slot);
        Color tint = on ? GOLD : i <= rank_of(g) ? CYAN : MUTED;
        panel_box(c, slot, hot ? UI_HOVER : on ? 0x2c3036 : UI_SHEET, on ? GOLD : UI_EDGE);
        int size = 17;
        while (size > 13 && width(BOLD,size,ages[i]) > slot.w-8) size--;
        center(c, (Rect){x,r.y,slot.w,h-9}, BOLD, size, tint, ages[i]);
        for (int t = 0; t < 8; t++) {
            int p = x+7+t*(slot.w-12)/8;
            box(c, p, r.y+h-9, x+5+(t+1)*(slot.w-12)/8-p, 3, unlocked(g,i*8+t) ? CYAN : 0x425568);
        }
        if (hot) tip(a,ages[i],"Age %d  /  %s. %s",i+1,stages[i].name,
                     i>rank_of(g) ? "Complete earlier Hub deliveries to enter this age." : "Select to inspect this age.");
        if (click(a,slot)) { a->age = i; a->detail = -1; a->scroll = 0; }
    }
    r.y += h+10;
    r.h -= h+10;
    return r;
}

static void check(Canvas *c,int x,int y,bool done,Color tint) {
    ring(c,x,y,8,tint);
    if (done) for (int d=0;d<=1;d++) {
        line(c,x-4,y+d,x-1,y+3+d,tint);
        line(c,x-1,y+3+d,x+4,y-3+d,tint);
    }
}

static void tech_link(App *a, Rect r, int t) {
    Canvas *c = &a->screen;
    bool ok = unlocked(a->g,t), hot = over(a,r);
    Color accent = ok ? CYAN : hot ? GOLD : MUTED;
    box(c,r.x,r.y,r.w,r.h,hot ? UI_HOVER : UI_DARK);
    bool compact=r.w<190;
    check(c,r.x+(compact?13:18),r.y+r.h/2,ok,accent);
    fit(c,r.x+(compact?26:35),r.y+(r.h-18)/2,r.w-(compact?30:57),BOLD,18,ok ? CYAN : WHITE,techs[t].name);
    if (!compact) text(c,r.x+r.w-18,r.y+(r.h-18)/2,BOLD,18,accent,">");
    if (hot) tip(a,techs[t].name,"%s",techs[t].info);
    if (click(a,r)) pick_tech(a,t);
}

static void delivery(App *a,Rect r,int age) {
    Canvas *c = &a->screen;
    Game *g = a->g;
    const Stage *m = &stages[age];
    bool past = g->s.p.won || age < rank_of(g);
    bool now = age == rank_of(g) && !past && !g->s.p.sandbox;
    bool ready = now && !unmet(g,m->requires) && afford(g,m->cost,4,1);
    int count = 0;
    for (int i=0;i<3;i++) count += m->requires[i] <= 0 || unlocked(g,m->requires[i]);
    for (int i=0;i<4;i++) count += past || afford(g,m->cost+i,1,1);
    panel_box(c,r,UI_SHEET,UI_EDGE);
    int x=r.x+15,w=r.w-30,y=r.y+11;
    text(c,x,y,BOLD,24,WHITE,"Hub delivery");
    char sum[32];
    snprintf(sum,sizeof sum,"%d / 7 ready",count);
    right_text(c,x+w,y+4,MONO,15,ready ? CYAN : MUTED,sum);
    bar(c,(Rect){x,y+34,w,4},count/7.f,CYAN);
    int bottom=r.y+r.h-13;
    int bh=bound(r.h/11,36,46);
    int row=(r.h-169-bh)/7;
    y+=48;
    text(c,x,y,BOLD,15,MUTED,"RESEARCH");
    y+=21;
    for (int i=0;i<3;i++,y+=row) {
        tech_link(a,(Rect){x,y,w,row-3},m->requires[i]);
        if (a->panel!=GUIDE) return;
    }
    y+=6;
    text(c,x,y,BOLD,15,MUTED,"CARGO");
    right_text(c,x+w,y,BOLD,15,MUTED,past?"DELIVERED":"HELD / NEEDED");
    y+=21;
    for (int i=0;i<4;i++,y+=row) {
        Rect slot={x,y,w,row-3};
        Stack cargo=m->cost[i];
        if (past) {
            int n=min_i(32,row-5);
            icon(c,cargo.id,x+4,y+1,n);
            textf(c,x+n+14,y+(slot.h-18)/2,REG,18,WHITE,"%d  %s",cargo.n,name_of(cargo.id));
            check(c,x+w-15,y+slot.h/2,true,CYAN);
            if (click(a,slot)) pick_item(a,cargo.id);
        } else stack_row(a,slot,cargo,true);
        if (a->panel!=GUIDE) return;
    }
    const char *reward=age<TIERS-1?ages[age+1]:"Orbital program";
    int spend=0;
    for(int i=0;i<4;i++)if(m->cost[i].id==P_BATTERY)spend+=m->cost[i].n;
    int remaining=inventory(g,P_BATTERY)-spend;
    bool reserve=ready&&spend&&remaining<g->s.p.reserve_packs;
    if(reserve){
        char s[104];snprintf(s,sizeof s,"After delivery   /   %d left   /   Reserve set to %d packs",remaining,g->s.p.reserve_packs);
        fit(c,x,bottom-bh-32,w,BOLD,18,GOLD,s);
    }else textf(c,x,bottom-bh-32,BOLD,18,CYAN,"%s  /  %s",past?"Unlocked":"Unlocks",reward);
    Rect submit={x,bottom-bh,w,bh};
    if(now&&!ready){
        Rect prepare={x,submit.y,w*44/100,bh};
        submit.x+=prepare.w+7;submit.w-=prepare.w+7;
        if(button(a,prepare,"Cargo list",CYAN,false)){prepare_manifest(a,MAN_HUB,age);return;}
        if(over(a,prepare))tip(a,"Supplies","See each material, where to get it and how much is missing.");
    }
    const char *caption=g->s.p.sandbox?"Sandbox  /  all ages open":past?"Delivered":
                        now?"Deliver cargo to Hub":"Complete earlier deliveries";
    if (over(a,submit) && reserve) tip(a,"This uses your reserve","This manual payment unlocks %s. Automatic orders wait until you have more than %d cell packs.",reward,g->s.p.reserve_packs);
    else if (over(a,submit) && now) tip(a,"Hub delivery","%s",ready ?
        "Spend the listed cargo to complete this age." :
        "Complete the research and gather all four cargo stacks. Click a row to inspect it.");
    if (action(a,submit,caption,GOLD,ready) && deliver(g)) {a->age=rank_of(g);a->last_study=0;}
}

// Small landscape behind the ship. Clip the beacon so its vertical signal
// stops at the edge of the log illustration, even after the last delivery.
static void landscape(App *a,Rect r,int age) {
    Canvas *c=&a->screen;
    Rect old=c->clip;
    clip(c,r);
    Color sky=mix(0x254155,LILAC,age*10);
    for (int y=0;y<r.h;y++)
        box(c,r.x,r.y+y,r.w,1,mix(UI_BG,sky,200*y/r.h));
    for (int i=0;i<96;i++) {
        uint32_t h=hash2(i,age,17);
        int px=r.x+(int)(h%r.w),py=r.y+(int)((h>>12)%r.h);
        dot(c,px,py,WHITE,60+h%136);
    }
    int base=r.y+r.h-10;
    int hub=r.x+r.w-64;
    glow(c,hub-36,base-51,57,BLUE,80);
    disk(c,hub-36,base-51,24,0x55738f);
    disk(c,hub-31,base-55,22,0x2d4966);
    for (int i=0;i<r.w;i++) {
        int h=(int)(6+5*sin(i*.124)+3*sin(i*.05));
        box(c,r.x+i,base-h,1,h+10,0x172b40);
        box(c,r.x+i,base+1,1,9,UI_DARK);
    }
    draw_hub(c,hub,base,age,a->prefs.reduced?0:a->time,age==TIERS-1&&a->g->s.p.won);
    for (int i=0;i<r.w-124;i++) shade(c,r.x+i,r.y,1,r.h,UI_BG,245-85*i/(r.w-124));
    for (int i=0;i<36;i++) shade(c,r.x+r.w-124+i,r.y,1,r.h,UI_BG,160-160*i/36);
    clip(c,old);
}

// The guide is a reference book. Opening it never chooses a tool, orders
// cargo, changes the camera or assigns a machine. The only persistent goal
// on the HUD is a material the player explicitly tracked in Pack or Trips.
enum { NOTES, MACHINES, HUB };

void hub_log(App *a){
    open_panel(a,GUIDE);
    a->guide_tab=HUB;
}

void guide_hint(App *a,char *label,int llen,char *hint,int hlen,Point *target){
    Game *g=a->g;
    Id id=g->s.target_item?g->s.target_item:a->trip_item;
    if(target)*target=(Point){LIMIT,LIMIT};
    if(!id){
        int age=rank_of(g);
        if(llen>0)snprintf(label,llen,"%s",stages[age].name);
        if(hlen>0){
            if(!age&&!g->s.used)snprintf(hint,hlen,"%s   Handbook and machines     %s   Research",
                binding(a,"Guide"),binding(a,"Research"));
            else{
                int studies=0,parts=0;
                for(int i=0;i<3;i++)studies+=unlocked(g,stages[age].requires[i]);
                for(int i=0;i<4;i++)parts+=afford(g,stages[age].cost+i,1,1);
                snprintf(hint,hlen,"%d/3 studies    %d/4 cargo    %s   Guide",studies,parts,binding(a,"Guide"));
            }
        }
        return;
    }
    if(llen>0){
        if(a->trip_item==id)snprintf(label,llen,"%s   %d / %d",name_of(id),inventory(g,id),a->trip_goal);
        else snprintf(label,llen,"%s   x%d",name_of(id),inventory(g,id));
    }
    Point p;
    if(g->w.terrain==PLANET&&id<MAT_COUNT&&guide_source(id,&p)){
        if(!diggable(id,rank_of(g))){
            if(hlen>0)snprintf(hint,hlen,"Drill upgrade needed. Check the field kit in %s.",binding(a,"Guide"));
        }else if(drill_site(g,id,p,&p)){
            if(target)*target=p;
            if(hlen>0)snprintf(hint,hlen,"X %lld   Y %lld     %s",(long long)p.x,(long long)p.y,
                    check_range(a,p.x,p.y)?"Hold left mouse with the drill.":"Move within drill range.");
        }else if(hlen>0)snprintf(hint,hlen,"Scout near Y %lld. No exposed deposit here.",(long long)p.y);
    }else if(hlen>0){
        int n=order_pending(g,id);
        if(n)snprintf(hint,hlen,"%d queued     %s   Craft",n,binding(a,"Craft"));
        else snprintf(hint,hlen,"%s   Pack for sources     %s   Craft for recipes",binding(a,"Inventory"),binding(a,"Craft"));
    }
}

// Negative entries draw machines. Positive entries draw items. The arrow
// between the two packs of a belt diagram follows the same direction as R.
typedef struct {
    const char *title;
    int machine, flow[5];
    const char *heading,*caption;
    struct { const char *key,*label,*body; } tips[3];
    int plan; // one-based process plan, zero for a general article
} Note;
static const Note notes[]={
    {"Firing a kiln",B_KILN,{M_WOOD,-B_KILN,M_CHAR},
     "Clay kiln","3 Heartwood and 1 Water produce 6 Charcoal and 1 Carbon dioxide.",
     {{"Research","Tech  /  Warm clay","Drill 14 red clay west of the Hub. Spend 6 on Warm clay. Get water for charcoal from the pond east of camp."},
      {"Craft","Craft  /  By hand","Find Fired brick under By hand. Shift-click twice to make 8 bricks. Each batch uses 2 clay and 1 Heartwood."},
      {"Build","Build  /  Clay kiln","Choose Clay kiln and Place building. Click a clear tile. Click the kiln, then Shift-click Charcoal to load it."}}},
    {"Using a machine",B_KILN,{M_SAND,-B_KILN,M_GLASS,-B_KILN,P_GLASS},
     "Glass and vials","One kiln can do both jobs. A second kiln can run alongside the first.",
     {{"Scan","Scan  /  Choose the site","Click a kiln or scan it. The number identifies this specific kiln. Pick Glass in Recipe."},
      {NULL,"Load a batch","Load pulls 3 Sun sand and 1 Charcoal from your pack, less any already here. Shift-click the recipe to add one batch."},
      {NULL,"Collect the glass","Take output collects glass and ash. In the world, Shift-click the machine to collect. A Glass vial batch uses 2 Glass."}}},
    {"Research",B_LAB,{P_GLASS,P_KIT0,-B_LAB},
     "Field science","Seal loam and clay in a glass vial to make Field notes. The bench supports later ages.",
     {{"Research","Tech  /  Read the tree","Follow the arrows from left to right. Select a study to see its cost and what it unlocks. Click a cost to see sources."},
      {"Guide","Guide  /  Hub log","Hub log shows the three required studies and four cargo stacks. Deliver spends the cargo and opens a new age."},
      {"Build","Research bench","Surface studies work in the field. Later studies need an active bench. A powered mainframe can run a program."}}},
    {"Metals",B_SMELTER,{M_CU_ORE,-B_SMELTER,M_BRONZE,-B_PRESS,P_BRONZE_GEAR},
     "Bronze casting","The furnace refines each metal and mixes them. The swing press shapes the alloy.",
     {{"Inventory","Pack  /  Find ore","Search for malachite or cassiterite and select Track. Green seams unlocks the ceramic furnace."},
      {NULL,"Refine and mix","Smelt each ore with charcoal. Take both outputs. Select Bronze on the furnace to mix 3 Copper, 1 Tin and 1 Charcoal."},
      {"Craft","Compare methods","You can shape gears by hand with clay. Compare the bronze gear recipes to see how much metal a press saves."}}},
    {"Hub lamp",B_KILN,{M_SLAG,-B_KILN,M_PHOSPHOR,-B_PRESS,M_PHOTON_GEL},
     "Light from furnace waste","Glass leaves ash. Smelting metal leaves slag. Save both for the Hub lamp.",
     {{"Research","Tech  /  Stamp mill","After Pattern casting, spend a bronze gear and 4 stone on Stamp mill. This also unlocks two ways to fire phosphor."},
      {NULL,"Clay kiln  /  Phosphor","Click your kiln. Pick the recipe with 2 Slag, 1 Ash and 1 Glass. Take the 6 Phosphor. The Hub needs 4. The second recipe uses fresh clay instead of slag."},
      {"Inventory","Pack  /  Contact","Select Phosphor and see what happens in water. In the next age, press the spare phosphor with Amber resin. You can also let them touch in the world."}},ASH_LIGHT+1},
    {"Belts and crates",B_CRUSHER,{-B_CRATE,-B_BELT,-B_CRUSHER,-B_BELT,-B_CRATE},
     "Ore crushing line","Line up five adjacent tiles. Point both belts to the right.",
     {{"Rotate","Belt direction","A belt takes from the tile behind it and feeds the tile ahead. A gap breaks the line."},
      {NULL,"Feed the left crate","Load raw malachite. Set the crusher to its copper grit recipe or leave From inputs on. A belt can keep it supplied."},
      {"Fleet","Check the line","Crushed ore collects in the right crate. Take it there, or add a powered construction depot later to return it to your pack."}}},
    {"Digging and flight",B_DRILL,{M_STEAM,-B_DRILL,-B_BELT,-B_CRATE},
     "Steam bore","Aim the bore into the seam. Place a belt beside the bore to take the ore away.",
     {{"Inventory","Pack limits","A field crate raises storage capacity. Field kit shows drill, cargo and jet upgrades and can leave loose rubble behind."},
      {"Jetpack","Return to the surface","Land to recharge your jets. Courier thrusters extend flight time. Later, cell packs can refill the jets in midair."},
      {"Survey","Long trips","Save a waypoint before digging down. Use Trips to set a collection target. The marker clears when you have enough."}}},
    {"Power grids",B_TURBINE,{-B_BOILER,-B_PIPE,-B_TURBINE,-B_POLE,-B_WIREMILL},
     "Steam power","Pipes move steam. The turbine supplies nearby electric machines.",
     {{"Build","Place the turbine","A boiler turns water and fuel into steam. Pipe it into a turbine. Keep the boiler's ash bin clear."},
      {NULL,"Extend the grid","Place machines within six tiles of a power source or grid pole. A buffer bank stores the surplus."},
      {"Fleet","Find a slowdown","Open the grid view to compare supply and load. A shaded silicon array or a dry turbine can slow the whole grid."}}},
    {"Paid automation",B_ASSEMBLER,{M_STEAM,-B_ASSEMBLER,P_DRONE,-B_DEPOT},
     "Dispatch and reserves","Stock targets cost materials, machine time and shipping fuel.",
     {{"Dispatch","Order a reserve","A moving line unlocks stock targets. Install a steam assembler and make the first steam yourself. Link a machine before setting a target."},
      {NULL,"Protect a line","Click an empty machine. Clear the filter and select Dispatch. Pick a recipe to review a target. From inputs unlinks the machine and reconnects its belts."},
      {"Construction supplies","Scale up","Drones and cell packs unlock paid orders for whole lists. Use Inputs to inspect the raw bill. Keep a fuel reserve for travel."}}},
    {"Wet circuits",B_ASSEMBLER,{M_PHOTON_GEL,-B_ASSEMBLER,M_ELECTRUM_GEL,-B_WIREMILL,P_RELAY},
     "Flux gel","Carry a signal in a fluid. One gel line can supply relays, circuits and cell packs.",
     {{"Research","Tech  /  Echo mapping","Melt gold and silver together in the ceramic furnace. Mix water and rock salt to make brine. The swing press supplies Sun jelly."},
      {NULL,"Steam assembler  /  Flux gel","Load 2 Electrum, 2 Sun jelly, 1 Brine and 1 Steam. One batch makes 6 Flux gel. The receiver takes two batches."},
      {"Craft","Craft  /  Compare","Compare the circuit recipes. The wet process uses flux gel, wafers and wire. In the world, chill flux gel below -24 C to freeze it into Echo glass."}},WET_LOGIC+1},
    {"Glass reef",B_WASHER,{M_LEAF,-B_WASHER,M_PLANKTON,-B_WASHER,M_CORAL},
     "Cultivate a reef","Grow a reef in a pond or run two sluice tables on a production line.",
     {{NULL,"Sluice table  /  Starlight plankton","After Charge storage, feed 3 Fan leaves, 1 Ash, 3 Water and 1 Carbon dioxide to a sluice. Save the spores to grow Glow moss."},
      {NULL,"Sluice table  /  Glass coral","Closed cycle lets you combine 3 plankton and 3 Rock salt into 6 coral. Feed a second sluice with a belt. Filter out the spores."},
      {"Inventory","Pack  /  An open pond","Let Glow moss touch water. Plankton spread into nearby water. Sprinkle salt in one corner to start a reef. Harvest coral for frames and lenses."}},CORAL_NURSERY+1},
    {"Living memory",B_SYNTH,{M_BIOGEL,-B_SYNTH,M_SHARD,-B_SYNTH,P_MATRIX},
     "Grow a memory matrix","Use culture gel and stardust to turn a colony into a record of the flight.",
     {{NULL,"Collect nectar","A vine in contact with water produces Nectar. A sluice table can also recover it from Fan leaves, Tailwater and Carbon dioxide."},
      {NULL,"Make culture gel","Mix Nectar with Starlight plankton. Add Stardust to form Memory shards and Hive amber. Both reactions work in the world."},
      {"Craft","Craft  /  Memory matrix","Compare the two routes. With a supply of shards and amber, you can make more matrices per processor. The same shards can carry the signal home."}},LIVING_MEMORY+1},
    {"Sun jelly",B_PUMP,{M_RESIN,M_PHOSPHOR,M_PHOTON_GEL,-B_PUMP,-B_CRATE},
     "Catch the light","A sloped tank can feed a pump. Let amber resin and phosphor touch inside the tank.",
     {{"Craft","Make amber resin","Find Heartwood and choose the Amberwood recipe. It leaves resin. After Amber resin research the swing press extracts more from each log."},
      {"Build","Filter a pump","Place a right-facing pump with its left edge against a shallow pool. Set its filter to Sun jelly. Add a pipe and a field crate on the right."},
      {"Inventory","Choose a method","Drop phosphor near the intake to make Sun jelly. A swing press gives the same yield in a closed machine. Water turns phosphor into Liquid light."}},AMBER_SPILL+1}
};
static void diagram(App *a,Rect r,const int flow[5]){
    Canvas *c=&a->screen;
    int count=0;
    while(count<5&&flow[count])count++;
    Rect old=c->clip;
    clip(c,r);
    for(int y=0;y<r.h;y++)box(c,r.x,r.y+y,r.w,1,mix(0x101d2c,0x20374a,180*y/r.h));
    for(int i=0;i<72;i++){
        uint32_t h=hash2(i,count,319);
        dot(c,r.x+h%r.w,r.y+((h>>13)%r.h),BLUE,45+h%110);
    }
    int pitch=(r.w-16)/count,size=min_i(84,min_i(r.h-43,pitch-36)),y=r.y+(r.h-23)/2;
    for(int i=0;i<count;i++){
        int obj=flow[i],x=r.x+8+i*pitch+pitch/2;
        if(i==0&&obj==M_RESIN&&flow[1]==M_PHOSPHOR){
            center(c,(Rect){x+pitch/2-13,y-13,26,26},BOLD,24,GOLD,"+");
        }else if(i<count-1){
            int u=x+size/2+4,v=x+pitch-size/2-6;
            box(c,u,y,v-u,2,0x446171);
            for(int j=0;j<6;j++)box(c,v-j,y-j,1,2*j+2,CYAN);
            int d=max_i(1,v-u-10);
            box(c,u+(a->prefs.reduced?d/2:(int)(a->time*45)%d),y-1,6,4,GOLD);
        }
        glow(c,x,y,size*3/4,obj<0?BLUE:tint_of(obj),85);
        if(obj<0)machine_art(c,-obj,x-size/2,y-size/2,size,0,0,a->time,!a->prefs.reduced,0);
        else icon(c,obj,x-size*3/8,y-size*3/8,size*3/4);
        const char *name=obj<0?machines[-obj].name:name_of(obj);
        int font=17;
        while(font>12&&width(BOLD,font,name)>pitch-3)font--;
        Rect tile={x-pitch/2,r.y,pitch,r.h};
        center(c,(Rect){tile.x,r.y+r.h-30,pitch,25},BOLD,font,obj<0?CYAN:WHITE,name);
        if(over(a,tile)){
            border(c,tile.x,tile.y,tile.w,tile.h,GOLD);
            tip(a,name,"%s",obj<0?"See this machine's page.":"Look up sources and uses in Pack.");
        }
        if(click(a,tile)){
            if(obj>0)pick_item(a,obj);
            else{a->guide_kind=-obj;a->guide_tab=MACHINES;a->scroll=a->filter=a->focus=0;}
        }
    }
    clip(c,old);
}

static void field_notes(App *a,Rect r){
    Canvas *c=&a->screen;
    int left=r.w*29/100;
    int n=bound(a->guide_note,0,COUNT(notes)-1);
    Grid list=industry_grid(a,(Rect){r.x,r.y,left,r.h},COUNT(notes),1,50,&a->scroll,a->focus?-1:n);
    a->focus=1;
    for(int i=list.first;i<list.last;i++){
        Rect row=industry_slot(list,i);
        int h=min_i(51,row.h-6);
        if(industry_tile(a,row,n==i))n=a->guide_note=i;
        machine_art(c,notes[i].machine,row.x+8,row.y+(row.h-h)/2,h,0,0,0,false,0);
        fit(c,row.x+h+18,row.y+(row.h-20)/2,row.w-h-29,BOLD,18,n==i?GOLD:WHITE,notes[i].title);
    }
    const Note *note=notes+n;
    int x=r.x+left+19,w=r.w-left-19;
    int art=bound(r.h*29/100,109,163);
    diagram(a,(Rect){x,r.y,w,art},note->flow);
    if(a->panel!=GUIDE||a->guide_tab!=NOTES)return;
    int y=r.y+art+10;
    fit(c,x,y,w-(note->plan?302:174),BOLD,25,WHITE,note->heading);
    if(note->plan){
        Rect plan={x+w-290,y,122,32};
        if(button(a,plan,"Blueprint  >",GOLD,false)){
            process_blueprint(a,note->plan-1);
            return;
        }
        if(over(a,plan))tip(a,processes[note->plan-1].name,"Review the layout and cost. Try it in Laboratory, trial %d.",FIRST_PROCESS+note->plan);
    }
    if(button(a,(Rect){x+w-160,y,160,32},"Machine page  >",CYAN,false)){
        a->guide_tab=MACHINES;a->guide_kind=note->machine;
        a->focus=a->filter=a->scroll=0;return;
    }
    fit(c,x,y+36,w,REG,17,MUTED,note->caption);
    y+=66;
    int pitch=(r.y+r.h-y)/3;
    for(int i=0;i<3;i++,y+=pitch){
        box(c,x,y,w,1,UI_EDGE);
        int u=x;
        if(note->tips[i].key){
            const char *key=binding(a,note->tips[i].key);
            int kw=bound(width(MONO,16,key)+16,28,118);
            panel_box(c,(Rect){u,y+8,kw,24},UI_SHEET,0x47758a);
            center(c,(Rect){u,y+8,kw,24},MONO,16,CYAN,key);
            u+=kw+10;
        }
        fit(c,u,y+9,x+w-u,BOLD,18,CYAN,note->tips[i].label);
        int font=18;
        while(font>14&&wrap(NULL,0,0,w,REG,font,0,note->tips[i].body)>pitch-37)font--;
        wrap(c,x,y+34,w,REG,font,WHITE,note->tips[i].body);
    }
}

static void machine_index(App *a,Rect r){
    Canvas *c=&a->screen;
    Game *g=a->g;
    // Rank direct names, products and then ingredients. Never move the list
    // under the pointer just because a building came online or ran out.
    int rank[B_COUNT],ids[B_COUNT],n=0,site[B_COUNT]={0},working[B_COUNT]={0},linked[B_COUNT]={0};
    for(int k=1;k<B_COUNT;k++)rank[k]=matches(machines[k].name,a->search)?0:3;
    for(int i=0;i<recipe_count;i++){
        const Recipe *q=&recipes[i];
        int k=q->machine;
        if(!k||rank[k]<2)continue;
        if(industry_recipe_match(i,a->search))rank[k]=1;
        else if(industry_input_match(i,a->search))rank[k]=2;
    }
    for(int i=0;i<g->s.used;i++){
        const Building *b=&g->s.buildings[i];
        if(!b->kind||b->ghost)continue;
        site[b->kind]++;
        if(b->recipe==STATION_DISPATCH)linked[b->kind]++;
        if(!b->disabled&&b->status==WORKING)working[b->kind]++;
    }
    for(int score=0;score<3;score++)for(int t=0;t<TECH_COUNT;t++)
        for(int k=1;k<B_COUNT;k++)if(rank[k]==score&&machines[k].tech==t&&(!a->sub||site[k]))ids[n++]=k;
    int left=r.w*34/100;
    if(button(a,(Rect){r.x,r.y,left/2-3,34},"All machines",WHITE,!a->sub)){
        a->sub=0;a->scroll=a->focus=0;
    }
    if(button(a,(Rect){r.x+left/2+3,r.y,left-left/2-3,34},"Placed",CYAN,a->sub)){
        a->sub=1;a->scroll=a->focus=0;
    }
    if(!n){
        industry_empty(a,(Rect){r.x,r.y+43,r.w,r.h-43},a->sub?"No matching machines placed. Try All machines.":"No machine or recipe matches this search.");
        return;
    }
    int pos=0;
    if(a->focus||!*a->search)for(int i=0;i<n;i++)if(ids[i]==a->guide_kind)pos=i;
    if(key(a,SDL_SCANCODE_DOWN))pos=min_i(pos+1,n-1);
    if(key(a,SDL_SCANCODE_UP))pos=max_i(0,pos-1);
    int kind=ids[pos];
    bool reveal=kind!=a->focus;
    Grid list=industry_grid(a,(Rect){r.x,r.y+43,left,r.h-43},n,1,60,&a->scroll,reveal?pos:-1);
    char line[174];
    for(int i=list.first;i<list.last;i++){
        int k=ids[i];
        Rect row=industry_slot(list,i);
        if(industry_tile(a,row,k==kind))kind=k;
        int y=row.y+row.h/2;
        machine_art(c,k,row.x+9,y-22,44,0,0,a->time,working[k]&&!a->prefs.reduced,0);
        fit(c,row.x+65,y-22,row.w-72,BOLD,18,k==kind?GOLD:WHITE,machines[k].name);
        int t=machines[k].tech;
        if(site[k])snprintf(line,sizeof line,"%d placed     %d working",site[k],working[k]);
        else if(unlocked(g,t))snprintf(line,sizeof line,"Available to build");
        else snprintf(line,sizeof line,"Requires %s",techs[t].name);
        fit(c,row.x+65,y+2,row.w-72,REG,16,site[k]?CYAN:MUTED,line);
    }
    if(kind!=a->focus)a->filter=0;
    a->guide_kind=a->focus=kind;
    int x=r.x+left+17,y=r.y,w=r.w-left-17,bottom=r.y+r.h;
    const Machine *m=&machines[kind];
    int ri[MAX_RECIPES],total=0;
    // Show what makes the searched item before things that consume it.
    // Preserve catalog order within each set of available/locked recipes.
    for(int pass=0;pass<(rank[kind]?4:2);pass++)for(int i=0;i<recipe_count;i++){
        Recipe *q=&recipes[i];
        if(q->machine!=kind||!!industry_lock(g,i)!=(pass&1))continue;
        if(rank[kind]){
            bool makes=industry_recipe_match(i,a->search);
            if((pass<2)!=makes||(!makes&&!industry_input_match(i,a->search)))continue;
        }
        ri[total++]=i;
    }
    int head=bound(r.h/4,103,135);
    panel_box(c,(Rect){x,y,w,head},UI_SHEET,UI_EDGE);
    glow(c,x+head/2,y+head/2,head/2,BLUE,105);
    machine_art(c,kind,x+12,y+12,head-24,0,0,a->time,!a->prefs.reduced,0);
    int tx=x+head+6,tw=w-head-20;
    fit(c,tx,y+11,tw-90,BOLD,24,WHITE,m->name);
    if(m->watts){snprintf(line,sizeof line,"%d W",m->watts);right_text(c,x+w-13,y+16,MONO,16,GOLD,line);}
    wrap(c,tx,y+43,tw,REG,17,MUTED,m->help);
    y+=head+10;
    if(total){
        textf(c,x,y,BOLD,15,CYAN,"%d %s",total,total==1?"RECIPE":"RECIPES");
        if(site[kind]){
            snprintf(line,sizeof line,"%d local     /     %d linked to Dispatch",site[kind]-linked[kind],linked[kind]);
            right_text(c,x+w,y,REG,16,MUTED,line);
        }else right_text(c,x+w,y,REG,16,MUTED,"Select a recipe to inspect its ingredients");
        y+=26;
        Grid rows=industry_grid(a,(Rect){x,y,w,bottom-y-57},total,1,63,&a->filter,-1);
        for(int j=rows.first;j<rows.last;j++){
            int i=ri[j];
            Recipe *q=recipes+i;
            int t=industry_lock(g,i);
            Rect row=industry_slot(rows,j);
            int cy=row.y+row.h/2;
            if(industry_tile(a,row,false)){pick_recipe(a,i);return;}
            icon(c,q->out.id,row.x+9,cy-21,42);
            snprintf(line,sizeof line,"%d x %s",q->out.n,name_of(q->out.id));
            if(q->by.n)snprintf(line,sizeof line,"%d x %s  +  %d %s",q->out.n,name_of(q->out.id),q->by.n,name_of(q->by.id));
            int note=t?min_i(row.w/3,width(REG,16,techs[t].name)+8):66;
            fit(c,row.x+62,cy-23,row.w-note-88,BOLD,18,WHITE,line);
            if(t)fit(c,row.x+row.w-note-10,cy-22,note,REG,16,GOLD,techs[t].name);
            else{snprintf(line,sizeof line,"%.1f s",q->ticks/30.);right_text(c,row.x+row.w-13,cy-23,MONO,16,CYAN,line);}
            industry_recipe_inputs(q,line,sizeof line);
            fit(c,row.x+62,cy+2,row.w-74,REG,16,MUTED,line);
            if(over(a,row))tip(a,name_of(q->out.id),"%s",t?"Locked. Inspect the recipe and its research.":"Open the recipe in Craft. To load it, click a machine in the world.");
        }
    }else{
        text(c,x,y+5,BOLD,16,CYAN,"CONSTRUCTION");
        y+=30;
        for(int i=0;i<3&&m->cost[i].n;i++,y+=43){
            stack_row(a,(Rect){x,y,w,39},m->cost[i],true);
            if(a->panel!=GUIDE)return;
        }
        if(bottom-y>105)wrap(c,x,y+12,w,REG,17,MUTED,
            kind==B_LAB?"Keep a bench active for studies after Surface. Use the Tech screen to choose what to research.":
            "Click an installed machine to inspect its settings, stored items and operating conditions.");
    }
    int half=(w-8)/2;
    Rect build={x,bottom-43,half,43},find={x+half+8,bottom-43,w-half-8,43};
    if(button(a,build,"Build costs",BLUE,false)){pick_building(a,kind);return;}
    if(!unlocked(g,m->tech)){
        snprintf(line,sizeof line,"Tech   /   %s",techs[m->tech].name);
        if(button(a,find,line,GOLD,false))pick_tech(a,m->tech);
    }else if(site[kind]){
        if(button(a,find,"Locate nearest",CYAN,false))locate_building(a,kind,-1,1);
        if(over(a,find))tip(a,m->name,"Highlight a nearby machine. Click it to inspect.");
    }else center(c,find,REG,17,MUTED,"None placed");
}

static void hub_page(App *a,Rect r){
    Canvas *c=&a->screen;
    Game *g=a->g;
    r=age_tabs(a,r);
    int age=a->age,left=r.w*49/100;
    int h=bound(r.h*38/100,128,190);
    landscape(a,(Rect){r.x,r.y,left,h},age);
    border(c,r.x,r.y,left,h,UI_EDGE);
    const Stage *m=stages+age;
    int x=r.x+15,y=r.y+(h-115)/2;
    textf(c,x,y,BOLD,15,CYAN,"HUB LOG   /   %02d",age+1);
    fit(c,x,y+20,left-142,BOLD,26,WHITE,m->name);
    int fs=18;
    while(fs>14&&wrap(NULL,0,0,left-140,REG,fs,0,m->story)>h-61-(h-115)/2)fs--;
    wrap(c,x,y+53,left-140,REG,fs,MUTED,m->story);
    x=r.x;y=r.y+h+12;
    text(c,x,y,BOLD,15,MUTED,"WORKSHOP   /   MACHINE PAGES");
    y+=24;
    int cell=(r.y+r.h-y+6)/2;
    for(int i=0;i<4;i++){
        int u=x+i%2*((left+6)/2),v=y+i/2*cell;
        int k=guide_stations[age][i];
        Rect row={u,v,(left-6)/2,cell-6};
        if(industry_tile(a,row,false)){
            a->guide_kind=k;a->guide_tab=MACHINES;a->focus=a->scroll=a->sub=0;
            return;
        }
        int size=min_i(row.h-34,63);
        machine_art(c,k,u+(row.w-size)/2,v+4+(row.h-32-size)/2,size,0,0,a->time,!a->prefs.reduced&&over(a,row),0);
        center(c,(Rect){u,v+row.h-27,row.w,21},BOLD,16,g->placed[k]?CYAN:WHITE,machines[k].name);
        if(over(a,row))tip(a,machines[k].name,"%s",machines[k].help);
    }
    delivery(a,(Rect){r.x+left+15,r.y,r.w-left-15,r.h},age);
}

void guide_panel(App *a,Rect area){
    if(a->sub==8){descent_panel(a,area);return;}
    int x=area.x,y=area.y,right=x+area.w;
    const char *labels[]={"Handbook","Machines","Hub log"};
    int tabs=bound(area.w*37/100,350,410);
    for(int i=0;i<COUNT(labels);i++){
        int u=x+i*tabs/3;
        Rect b={u,y,x+(i+1)*tabs/3-u-4,37};
        if(button(a,b,labels[i],i==a->guide_tab?GOLD:WHITE,i==a->guide_tab)){
            a->guide_tab=i;a->focus=a->scroll=a->filter=a->sub=0;
            a->search[0]=0;a->editing=false;
        }
    }
    int end=right;
    if(!a->g->s.p.sandbox){
        if(button(a,(Rect){end-97,y,97,37},"Field kit",BLUE,false)){a->sub=8;a->scroll=0;return;}
        end-=104;
        if(unlocked(a->g,T_BORE)){
            if(button(a,(Rect){end-100,y,100,37},"Bores",BLUE,false)){
                Id id=a->g->s.target_item?a->g->s.target_item:a->trip_item;
                bore_view(a,bore_item(id)?id:M_CU_ORE);return;
            }
            end-=107;
        }
        if(rank_of(a->g)>0&&!a->g->s.p.won){
            if(button(a,(Rect){end-74,y,74,37},"Trips",BLUE,false)){
                open_panel(a,SUPPLIES);a->focus=2;return;
            }
            end-=81;
        }
    }
    Rect search={x+tabs+12,y,end-x-tabs-16,37};
    search_field(a,search,search.w<245?"Find machine":"Machine or item");
    if(a->search[0]&&a->guide_tab!=MACHINES){
        a->guide_tab=MACHINES;a->focus=a->scroll=a->filter=a->sub=0;
    }
    if(strcmp(a->search,a->industry->query)){
        a->scroll=a->filter=a->focus=0;
        snprintf(a->industry->query,sizeof a->industry->query,"%s",a->search);
    }
    area.y+=49;area.h-=49;
    Id id=a->g->s.target_item?a->g->s.target_item:a->trip_item;
    if(id){
        int y=area.y+area.h-37;
        char label[128];snprintf(label,sizeof label,"Tracking   /   %s",name_of(id));
        if(button(a,(Rect){x,y,245,37},label,CYAN,false)){pick_item(a,id);return;}
        if(button(a,(Rect){x+253,y,159,37},a->trip_item?"End trip":"Stop tracking",WHITE,false)){
            a->trip_item=a->g->s.target_item=0;return;
        }
        area.h-=46;
    }
    if(a->guide_tab==HUB)hub_page(a,area);
    else if(a->guide_tab==MACHINES)machine_index(a,area);
    else field_notes(a,area);
}
