#include "app.h"
#include "contracts.h"
#include "foundry_art.h"
#include "drones.h"
#include "dawn.h"
#include "procure.h"

void stock_contracts(App *a,int plan){
    open_panel(a,DISPATCHER);
    a->tab=4;
    a->sub=plan==DRONE_FOUNDRY;
    a->recipe=-1;
    a->qty=a->sub?384:32;
    a->detail=0;
}

static void choose_count(App *a,Rect r){
    static const int targets[2][5]={{8,32,64,128},{384,1536,6144,24576,49152}};
    Canvas *c=&a->screen;
    text(c,r.x,r.y,BOLD,15,CYAN,a->sub?"FLEET TARGET":"CELL PACKS TO KEEP");
    bool extended=a->sub&&helios_on(a->g)&&wing_limit(a->g)*MAX_MARKS>49152;
    int count=extended?6:a->sub&&dawn_reward(a->g,PYRA)?5:4;
    int step=(r.w+6)/count;
    for(int i=0;i<count;i++){
        int amount=i==5?wing_limit(a->g)*MAX_MARKS:targets[a->sub][i];
        Rect at={r.x+i*step,r.y+23,i==count-1?r.w-i*step:step-6,36};
        char s[16];snprintf(s,sizeof s,"%d",amount);
        if(button(a,at,s,CYAN,a->qty==amount))a->qty=amount;
    }
}
static void overview(App *a,Rect r){
    Canvas *c=&a->screen;Game *g=a->g;
    int x=r.x,y=r.y,w=r.w,end=r.y+r.h;
    bool drones=a->sub==DRONE_FOUNDRY;
    int ah=bound(r.h-280,133,235);
    Rect art={x,y,w,ah};
    foundry_art(c,art,a->sub,a->prefs.reduced?0:a->time);
    int label=y+ah+12;
    fit(c,x,label,w,BOLD,24,WHITE,drones?"Drone foundry":"Cell refinery");
    wrap(c,x,label+34,w,REG,17,MUTED,drones?
        "Grow a starter fleet. The drone order pauses at the target. Packs and chips stay on order.":
        "Make cell packs from fresh deposits. Let the first batch arrive before sending large crews.");
    int info=end-147;
    int free=inventory(g,P_DRONE),packs=automation_stock(g,P_BATTERY);
    char s[120];
    snprintf(s,sizeof s,"%d drones ready     /     %d spare packs     /     %d reserved",free,packs,g->s.p.reserve_packs);
    fit(c,x,info,w,BOLD,17,!free||packs<2?GOLD:GREEN,s);
    if(over(a,(Rect){x,info,w,24}))tip(a,"Uncommitted stock","The layout costs parts and upgrades. Leave at least two extra cell packs after construction. One starts shipping and another starts drilling.");
    const char *guide=drones?"67 sites. Give the solar row clear sky. Use heliostats or a second power source overnight.":
        "8 sites. Load the stellar ring with heavy water and keep the construction depot powered.";
    wrap(c,x,info+29,w,REG,17,MUTED,guide);
    if(button(a,(Rect){x,end-43,w,42},"View layout in Blueprints",BLUE,false))
        factory_blueprint(a,a->sub);
}

static void order_row(App *a,Rect r,const FactoryLine *l){
    Canvas *c=&a->screen;Game *g=a->g;
    const Recipe *recipe=&recipes[l->job.recipe];
    Id id=recipe->out.id;
    panel_box(c,r,over(a,r)?UI_HOVER:UI_DARK,l->changed?GOLD:UI_EDGE);
    int x=r.x+54,y=r.y+6,w=r.w-66;
    icon(c,id,r.x+8,r.y+(r.h-38)/2,38);
    fit(c,x,y,w-148,BOLD,19,WHITE,name_of(id));
    char s[132];
    snprintf(s,sizeof s,"%s %d",l->rule.once?"Reach":"Keep",l->job.target);
    right_text(c,r.x+r.w-12,y,BOLD,18,CYAN,s);
    snprintf(s,sizeof s,"%s   /   %d per batch",machines[recipe->machine].name,recipe->out.n);
    fit(c,x,r.y+r.h-26,w-118,REG,16,MUTED,s);
    if(l->changed){
        snprintf(s,sizeof s,"Was %d",g->s.p.orders[l->index].target);
        right_text(c,r.x+r.w-12,r.y+r.h-26,BOLD,15,GOLD,s);
    }else right_text(c,r.x+r.w-12,r.y+r.h-26,BOLD,15,DIM,l->index<0?"New order":"Active");
    if(over(a,r))tip(a,name_of(id),"Select for ingredients. %d in stock. %s",inventory(g,id),
        l->changed?"Starting changes this target, replaces its recipe and mining settings and resumes it.":
        l->rule.once?"Pauses when the whole fleet returns.":"Reorders when stock runs low.");
    if(click(a,r))review_stock(a,l->job.recipe,l->job.target);
}

static const char *equipment(Game *g,int plan){
    if(!g->placed[B_DEPOT])return "Build a construction depot for deliveries";
    if(!g->placed[B_ASSEMBLER])return "Build a steam assembler to schedule work";
    if(plan&&(!g->placed[B_CHIP]||!g->placed[B_CRUSHER]))return "Add a photon foundry and stamp crusher";
    if(!inventory(g,P_DRONE))return "Keep spare drones in your pack";
    if(automation_stock(g,P_BATTERY)<1+!g->s.p.shipments_left)return "Keep packs above reserve for shipping and drilling";
    if(!plan&&!g->placed[B_FUSION])return "Check the power supply before starting";
    return NULL;
}

void factory_orders_panel(App *a,Rect area){
    Canvas *c=&a->screen;Game *g=a->g;
    int x=area.x,y=area.y,w=area.w,bottom=y+area.h;
    if(button(a,(Rect){x,y,142,36},"<  Dispatch",BLUE,false)){
        open_panel(a,DISPATCHER);a->tab=0;return;
    }
    if(button(a,(Rect){x+154,y,151,36},"Cell refinery",CYAN,!a->sub)&&a->sub)stock_contracts(a,0);
    if(button(a,(Rect){x+311,y,160,36},"Drone foundry",CYAN,a->sub)&&!a->sub)stock_contracts(a,1);
    right_text(c,x+w,y+7,BOLD,18,WHITE,"Factory orders");
    int left=w*46/100,h=area.h-54;
    y+=54;
    overview(a,(Rect){x,y,left,h});
    if(a->panel!=DISPATCHER)return;
    box(c,x+left+17,y,1,h,UI_EDGE);
    x+=left+35;w-=left+35;
    choose_count(a,(Rect){x,y,w,58});
    FactoryQuote q=quote_factory(g,a->sub,a->qty);
    int rh=bound((h-248)/3,58,77);
    int line_y=y+76;
    for(int i=0;i<q.count;i++){
        order_row(a,(Rect){x,line_y,w,rh-5},&q.lines[i]);
        if(a->panel!=DISPATCHER)return;
        line_y+=rh;
    }
    if(q.count==1){
        const Recipe *r=&recipes[q.lines[0].job.recipe];
        line_y+=6;
        text(c,x,line_y,BOLD,15,CYAN,"ONE BATCH");
        for(int j=0;j<4;j++){
            Stack stack=r->in[j];if(!stack.id)continue;
            int xx=x+(j%2)*(w/2),yy=line_y+24+j/2*34;
            icon(c,stack.id,xx,yy,29);
            char s[84];snprintf(s,sizeof s,"%d %s",stack.n,name_of(stack.id));
            fit(c,xx+36,yy+4,w/2-40,REG,17,WHITE,s);
        }
    }
    if(!q.count)return;
    MineRule rule=q.lines[0].rule;
    char s[180];
    snprintf(s,sizeof s,"Auto mining    /    up to %d drones per crew    /    East %d",rule.crew,rule.moves);
    fit(c,x,bottom-165,w,BOLD,17,CYAN,s);
    wrap(c,x,bottom-138,w,REG,17,MUTED,"Each move costs one pack. Crews use spare packs and depot power. Jobs spend ingredients and shipping fuel.");
    const char *warn=q.error?q.error:equipment(g,a->sub);
    if(q.research){snprintf(s,sizeof s,"Research %s   >",techs[q.research].name);warn=s;}
    if(q.changed&&!q.error){
        snprintf(s,sizeof s,"Replaces %d existing %s, including mining settings",q.changed,q.changed==1?"target":"targets");
        warn=s;
    }
    if(!warn)warn="Uses existing machines. The reserve stays unchanged.";
    fit(c,x,bottom-78,w,BOLD,16,q.error||q.changed?GOLD:MUTED,warn);
    if(q.research&&click(a,(Rect){x,bottom-83,w,30})){pick_tech(a,q.research);return;}
    bool same=!q.changed&&!q.created;
    if(q.error)snprintf(s,sizeof s,"Orders unavailable");
    else if(same)snprintf(s,sizeof s,"Orders already active");
    else if(q.changed)snprintf(s,sizeof s,"Replace targets and start mining");
    else snprintf(s,sizeof s,"Start %d %s and mining",q.count,q.count==1?"order":"orders");
    if(action(a,(Rect){x,bottom-44,w,44},s,GOLD,!q.error&&!same)){
        const char *error=start_factory(g,a->sub,a->qty);
        if(error)notice(g,RED,"%s",error);
        else{
            FactoryLine line=q.lines[q.count-1];
            pick_order(a,line.job.recipe,line.job.target);
            notice(g,CYAN,"Factory orders active. View Mining inputs for each crew.");
        }
    }
}
