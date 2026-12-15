#include "industry_internal.h"
#include <ctype.h>

// One pass over the sites, one over the recipes. Machine recipes are
// references. A product shortcut never commissions a machine or a chain.
typedef struct {
    int first,online,local,linked; // first is a 1-based index
} Stations;
typedef enum {READY,SHORT,LINKED,OFFLINE,UNBUILT,LOCKED} RecipeState;
typedef struct {
    int recipe,rank,count,first,last;
} Product;
typedef struct {
    Stations sites[B_COUNT];
    RecipeState state[MAX_RECIPES];
    int next[MAX_RECIPES];
    Product by_id[ITEM_COUNT];
    Id ids[ITEM_COUNT];
    int count;
} Catalog;

static void index_sites(Game *g,Catalog *book){
    for(int i=0;i<g->s.used;i++){
        Building *b=g->s.buildings+i;
        if(!b->kind||b->ghost)continue;
        Stations *s=&book->sites[b->kind];
        if(!s->first)s->first=i+1;
        if(b->recipe==STATION_DISPATCH){s->linked++;continue;}
        s->local++;
        if(!s->online&&station_online(g,b))s->online=i+1;
    }
}

static RecipeState recipe_state(Game *g,Catalog *book,int ri){
    const Recipe *q=recipes+ri;
    Stations sites=book->sites[q->machine];
    if(industry_lock(g,ri))return LOCKED;
    if(q->machine&&!sites.first)return UNBUILT;
    if(q->machine&&!sites.local)return LINKED;
    if(q->machine&&!sites.online)return OFFLINE;
    return afford(g,q->in,COUNT(q->in),1)?READY:SHORT;
}

enum {EXACT,PREFIX,PRODUCT,BYPRODUCT,STATION_NAME,INGREDIENT,NO_MATCH};
static int match_rank(const Recipe *q,const char *query){
    if(!*query)return EXACT;
    const char *name=name_of(q->out.id);
    int n=0;
    while(query[n]&&tolower((unsigned char)query[n])==tolower((unsigned char)name[n]))n++;
    if(!query[n])return name[n]?PREFIX:EXACT;
    if(matches(name,query))return PRODUCT;
    if(q->by.n&&matches(name_of(q->by.id),query))return BYPRODUCT;
    if(matches(machines[q->machine].name,query))return STATION_NAME;
    for(int i=0;i<COUNT(q->in);i++)
        if(q->in[i].id&&matches(name_of(q->in[i].id),query))return INGREDIENT;
    return NO_MATCH;
}

// Prefer an exact match to an ingredient match, then the route that can
// actually run. Keep a player's explicit choice even after stock changes.
static int catalog(App *a,Catalog *book){
    Game *g=a->g;
    Id order[ITEM_COUNT];
    int n=0,selected=-1;
    index_sites(g,book);
    for(int i=0;i<recipe_count;i++){
        const Recipe *q=recipes+i;
        if(a->tab==3&&q->machine)continue;
        int rank=match_rank(q,a->search);
        if(rank==NO_MATCH)continue;
        RecipeState state=book->state[i]=recipe_state(g,book,i);
        if((a->tab==1&&state==LOCKED)||(a->tab==2&&(q->machine||state!=READY||g->s.job_count==MAX_TASKS)))continue;
        Id id=q->out.id;
        Product *p=&book->by_id[id];
        if(!p->count){
            order[n++]=id;
            p->first=p->recipe=i;p->rank=rank;
        }else{
            book->next[p->last]=i;
            if(p->recipe!=a->recipe&&(rank<p->rank||(rank==p->rank&&
                (state<book->state[p->recipe]||(state==book->state[p->recipe]&&!q->machine&&recipes[p->recipe].machine)))))
                p->recipe=i;
            p->rank=min_i(p->rank,rank);
        }
        if(i==a->recipe)p->recipe=i;
        p->last=i;
        p->count++;
        book->next[i]=p->first;
    }
    for(int rank=EXACT;rank<NO_MATCH;rank++)for(int i=0;i<n;i++){
        Product *p=&book->by_id[order[i]];
        if(p->rank!=rank)continue;
        if(p->recipe==a->recipe)selected=book->count;
        book->ids[book->count++]=order[i];
    }
    return selected;
}

static void select_recipe(App *a,int ri){
    a->recipe=ri;
    a->qty=1;
    a->modal=0;
    a->industry->until=0;
}

// Some recipes use the same ingredient in multiple slots. Present the
// combined bill that production will actually take from the pack.
static int costs(const Recipe *q,Stack out[4]){
    int n=0;
    for(int i=0;i<COUNT(q->in);i++){
        Stack s=q->in[i];
        if(!s.id)continue;
        int j=0;
        while(j<n&&out[j].id!=s.id)j++;
        if(j==n)out[n++]=s;
        else out[j].n+=s.n;
    }
    return n;
}

static void shortage(Game *g,const Recipe *q,int batches,char *s,size_t size){
    Stack bill[4];
    int n=costs(q,bill);
    for(int i=0;i<n;i++){
        int missing=bill[i].n*batches-inventory(g,bill[i].id);
        if(missing>0){
            snprintf(s,size,"Need %d %s",missing,name_of(bill[i].id));
            return;
        }
    }
    snprintf(s,size,"Ready");
}

static void state_text(Game *g,int ri,RecipeState state,int batches,char *s,size_t size){
    const Recipe *q=&recipes[ri];
    if(!q->machine&&g->s.job_count==MAX_TASKS){snprintf(s,size,"Queue full");return;}
    switch(state){
    case LOCKED:snprintf(s,size,"Research %s",techs[industry_lock(g,ri)].name);break;
    case UNBUILT:snprintf(s,size,"Build %s",machines[q->machine].name);break;
    case LINKED:snprintf(s,size,"Dispatch linked");break;
    case OFFLINE:snprintf(s,size,"Station offline");break;
    case SHORT:case READY:
        shortage(g,q,batches,s,size);
        if(q->machine&&!strcmp(s,"Ready"))snprintf(s,size,"Load at machine");
        break;
    }
}

static void direct_order(App *a,int ri,int batches,RecipeState state){
    Game *g=a->g;
    const Recipe *q=recipes+ri;
    char note[144];
    if(q->machine){
        if(state==LINKED)snprintf(note,sizeof note,"Click a %s and select From inputs for local work.",machines[q->machine].name);
        else snprintf(note,sizeof note,"Click a %s in the world to load this recipe.",machines[q->machine].name);
        industry_report(a,note,GOLD);
        return;
    }
    const char *error=queue_handwork(g,ri,q->out.n*batches);
    if(!error){
        snprintf(note,sizeof note,"Making %d %s by hand",batches*q->out.n,name_of(q->out.id));
        industry_report(a,note,CYAN);
        a->modal=0;
        return;
    }
    state_text(g,ri,state,batches,note,sizeof note);
    industry_report(a,strcmp(note,"Ready")?note:error,GOLD);
}

static bool product_card(App *a,Rect r,const Product *p,RecipeState state){
    Game *g=a->g;
    int ri=p->recipe;
    const Recipe *q=recipes+ri;
    bool selected=ri==a->recipe;
    bool pressed=industry_tile(a,r,selected);
    Canvas *c=&a->screen;
    int x=r.x+54,end=r.x+r.w-9,y=r.y+r.h/2;
    int gap=bound((r.h-22)/2,20,24);
    icon(c,q->out.id,r.x+8,y-19,38);
    char s[128],status[96];
    snprintf(s,sizeof s,"x%d",q->out.n);
    fit(c,x,y-gap-12,end-x-5-width(MONO,14,s),BOLD,18,selected?GOLD:WHITE,name_of(q->out.id));
    right_text(c,end,y-gap-10,MONO,14,CYAN,s);
    snprintf(s,sizeof s,"%s",machines[q->machine].name);
    if(p->count>1){
        char count[24];snprintf(count,sizeof count,"%d ways",p->count);
        right_text(c,end,y-8,BOLD,14,BLUE,count);
        end-=width(BOLD,14,count)+7;
    }
    fit(c,x,y-10,end-x,REG,16,MUTED,s);
    state_text(g,ri,state,1,status,sizeof status);
    bool ready=state==READY&&(q->machine||g->s.job_count<MAX_TASKS);
    Color tint=ready?CYAN:state==LOCKED?MUTED:GOLD;
    disk(c,x+3,y+gap,3,tint);
    end=r.x+r.w-8;
    if(ready){
        for(int i=COUNT(q->in)-1;i>=0;i--)if(q->in[i].id){
            end-=19;icon(c,q->in[i].id,end,y+gap-9,18);
        }
    }
    fit(c,x+13,y+gap-10,end-x-15,BOLD,15,tint,status);
    if(over(a,r)){
        char inputs[192];industry_recipe_inputs(q,inputs,sizeof inputs);
        tip(a,name_of(q->out.id),"%s. %s.",inputs,ready&&!q->machine?"Shift-click for one hand batch":status);
    }
    return pressed;
}

static bool inspect_station(App *a,int index,int ri){
    Building *b=a->g->s.buildings+index;
    if(!check_range(a,b->x+8,b->y+8)&&!unlocked(a->g,T_DRONES)){
        industry_report(a,"Move closer or research Remote construction.",GOLD);
        return false;
    }
    industry_browse(a,STATION,index,1);
    highlight_station_recipe(a,ri);
    return true;
}

static bool batch_control(App *a,Rect r,int maximum){
    Canvas *c=&a->screen;
    int old=a->qty;
    text(c,r.x,r.y+8,BOLD,16,MUTED,"BATCHES");
    int x=r.x+r.w-267;
    Rect minus={x,r.y,38,34},plus={x+111,r.y,38,34};
    if(button(a,minus,"-",WHITE,false))a->qty-=a->in.shift?10:1;
    if(button(a,plus,"+",WHITE,false))a->qty+=a->in.shift?10:1;
    if(button(a,(Rect){x+155,r.y,48,34},"1",WHITE,false))a->qty=1;
    if(button(a,(Rect){x+209,r.y,58,34},"Max",WHITE,false))a->qty=max_i(maximum,1);
    if(over(a,r)){
        a->qty+=a->in.scroll*(a->in.shift?10:1);
        tip(a,"Batch size","Scroll to adjust. Shift changes ten at once. Max uses ingredients in storage.");
    }
    a->qty=bound(a->qty,1,BATCH);
    char s[16];snprintf(s,sizeof s,"%d",a->qty);
    center(c,(Rect){x+38,r.y,73,34},MONO,18,GOLD,s);
    return old!=a->qty;
}

// Link to the building plan. The locator highlights a site in the world.
static bool method_card(App *a,Rect r,Catalog *book,Product *p){
    Canvas *c=&a->screen;
    int ri=a->recipe,k=recipes[ri].machine;
    Stations sites=book->sites[k];
    int machine=sites.first-1;
    bool routes=p->count>1;
    int right=r.x+r.w;
    Rect left={r.x,r.y,r.w-(routes?115:0),r.h};
    int y=r.y+r.h/2;
    char name[96],note[144];
    if(!k){
        snprintf(name,sizeof name,"Handwork");
        snprintf(note,sizeof note,"Uses your pack. One batch at a time.");
    }else if(machine<0){
        snprintf(name,sizeof name,"%s",machines[k].name);
        snprintf(note,sizeof note,"Open Build to see the cost  >");
    }else{
        snprintf(name,sizeof name,"%s",machines[k].name);
        if(sites.linked)snprintf(note,sizeof note,"%d local   /   %d Dispatch",sites.local,sites.linked);
        else snprintf(note,sizeof note,"%d built   /   View building  >",sites.local);
    }
    bool hit=industry_tile(a,left,false);
    if(k)machine_art(c,k,r.x+8,y-19,38,0,0,0,false,0);
    else tool_icon(c,DRILL,r.x+11,y-15,30,GOLD);
    fit(c,r.x+55,y-22,left.w-61,BOLD,18,WHITE,name);
    fit(c,r.x+55,y+1,left.w-61,REG,16,k&&!sites.online?GOLD:CYAN,note);
    if(k&&over(a,left))tip(a,name,"View the building, its cost and research.");
    if(hit&&k){industry_browse(a,CONSTRUCT,k,1);return true;}
    if(!routes)return false;
    int prev=p->first,number=1;
    for(int i=p->first;i!=ri;i=book->next[i])number++;
    while(book->next[prev]!=ri)prev=book->next[prev];
    char s[32];snprintf(s,sizeof s,"Compare %d/%d",number,p->count);
    Rect compare={right-109,r.y,109,23};
    if(button(a,compare,s,BLUE,false)){
        a->modal=CRAFT_COMPARE;a->filter=0;a->industry->until=0;
        return true;
    }
    if(over(a,compare))tip(a,"Compare recipes","See the inputs, output and station for each method.");
    Rect l={right-109,r.y+24,51,r.h-24},h={right-51,l.y,51,l.h};
    bool back=button(a,l,"<",BLUE,false);
    bool next=button(a,h,">",BLUE,false);
    if(over(a,l)||over(a,h)){
        const Recipe *q=&recipes[over(a,l)?prev:book->next[ri]];
        industry_recipe_inputs(q,note,sizeof note);
        tip(a,machines[q->machine].name,"Makes %d from %s.",q->out.n,note);
    }
    if(back||next){
        select_recipe(a,back?prev:book->next[ri]);
        return true;
    }
    return false;
}

static void step_rows(App *a,Rect r,const Job *job,int *scroll){
    int n=job->count-job->step;
    Canvas *c=&a->screen;
    Grid list=industry_grid(a,r,n,1,42,scroll,-1);
    for(int i=list.first;i<list.last;i++){
        int j=i+job->step;
        const Recipe *q=recipes+job->steps[j].recipe;
        Rect row=industry_slot(list,i);
        row.h=min_i(row.h,51);
        int y=row.y+row.h/2;
        box(c,row.x,row.y,row.w,row.h,UI_SHEET);
        textf(c,row.x+9,y-9,MONO,15,MUTED,"%d",j+1);
        icon(c,q->out.id,row.x+46,y-14,28);
        char s[128];snprintf(s,sizeof s,"%d x %s",job->steps[j].batches*q->out.n,name_of(q->out.id));
        int w=min_i(row.w*38/100,width(REG,16,machines[q->machine].name));
        fit(c,row.x+83,y-10,row.w-w-103,BOLD,17,WHITE,s);
        fit(c,row.x+row.w-10-w,y-10,w,REG,16,CYAN,machines[q->machine].name);
        if(over(a,row)){
            industry_recipe_inputs(q,s,sizeof s);
            tip(a,name_of(q->out.id),"%d batches. Each batch takes %s.",job->steps[j].batches,s);
        }
    }
}

// Keep selection and payment separate here as well. One row is one
// recipe, including a method's distinct yield, inputs and secondary output.
static void compare_recipes(App *a,Rect r,Catalog *book){
    Canvas *c=&a->screen;
    Game *g=a->g;
    Id id=recipes[a->recipe].out.id;
    Product *p=&book->by_id[id];
    int bottom=r.y+r.h;
    char s[192];
    snprintf(s,sizeof s,"%s   /   %d recipes",name_of(id),p->count);
    fit(c,r.x,r.y,r.w,BOLD,24,WHITE,s);
    fit(c,r.x,r.y+34,r.w,REG,17,MUTED,"Shift-click makes one hand batch. Click machines in the world.");
    Grid list=industry_grid(a,(Rect){r.x,r.y+67,r.w,r.h-127},p->count,1,104,&a->filter,-1);
    int ri=p->first;
    for(int i=0;i<list.first;i++)ri=book->next[ri];
    for(int i=list.first;i<list.last;i++,ri=book->next[ri]){
        const Recipe *q=recipes+ri;
        RecipeState state=book->state[ri];
        Rect card=industry_slot(list,i);card.h=min_i(card.h,126);
        int y=card.y+(card.h-94)/2,x=card.x+12;
        bool pressed=industry_tile(a,card,ri==a->recipe);
        if(q->machine)machine_art(c,q->machine,x,y+3,34,0,0,0,false,0);
        else tool_icon(c,DRILL,x+2,y+4,30,GOLD);
        fit(c,x+44,y,card.w-170,BOLD,18,ri==a->recipe?GOLD:WHITE,machines[q->machine].name);
        snprintf(s,sizeof s,"x%d   %.1f s",q->out.n,batch_ticks(g,NULL,ri,1)/30.);
        right_text(c,card.x+card.w-12,y+1,MONO,15,CYAN,s);
        state_text(g,ri,state,1,s,sizeof s);
        fit(c,x+44,y+22,card.w-68,REG,16,state==READY?CYAN:GOLD,s);
        industry_recipe_inputs(q,s,sizeof s);
        fit(c,x,y+45,card.w-24,BOLD,16,WHITE,s);
        if(q->by.n)snprintf(s,sizeof s,"Also makes %d %s",q->by.n,name_of(q->by.id));
        else snprintf(s,sizeof s,"%d per batch",q->out.n);
        fit(c,x,y+68,card.w-24,REG,15,MUTED,s);
        if(pressed){
            select_recipe(a,ri);
            if(a->in.shift_click)direct_order(a,ri,1,state);
            return;
        }
    }
    if(button(a,(Rect){r.x,bottom-40,r.w,40},"Back to recipe",WHITE,false))a->modal=CRAFT_BROWSE;
}

static void show_queue(App *a,int ri){
    industry_browse(a,FABRICATE,ri,1);
    a->tab=4;
}

static void recipe_detail(App *a,Rect r,Catalog *book){
    Game *g=a->g;
    Canvas *c=&a->screen;
    Industry *ui=a->industry;
    int ri=a->recipe;
    const Recipe *q=recipes+ri;
    Product *p=&book->by_id[q->out.id];
    RecipeState state=book->state[ri];
    int k=q->machine,bottom=r.y+r.h;
    Stations sites=book->sites[k];
    int max_batches=craftable(g,ri);
    if(batch_control(a,(Rect){r.x,bottom-116,r.w,34},max_batches))ui->until=0;
    int total=a->qty*q->out.n;
    int ticks=batch_ticks(g,NULL,ri,1);
    int pending=order_pending(g,q->out.id);
    char s[144];
    Rect product={r.x,r.y,r.w,55};
    if(over(a,product))tip(a,name_of(q->out.id),"Open Pack for all sources, other methods and uses.");
    if(click(a,product)){industry_browse(a,PACK,q->out.id,1);return;}
    icon(c,q->out.id,r.x,r.y,54);
    snprintf(s,sizeof s,"%d x %s",total,name_of(q->out.id));
    fit(c,r.x+66,r.y-2,r.w-68,BOLD,26,WHITE,s);
    snprintf(s,sizeof s,"%d stored    /    %d queued    /    %.1f s at full speed",inventory(g,q->out.id),pending,ticks*a->qty/30.);
    fit(c,r.x+66,r.y+31,r.w-67,REG,17,MUTED,s);
    int y=r.y+64;
    if(method_card(a,(Rect){r.x,y,r.w,56},book,p))return;
    y+=56;
    if(q->by.n){
        Rect extra={r.x,y+4,r.w,30};
        if(click(a,extra)){industry_browse(a,PACK,q->by.id,1);return;}
        icon(c,q->by.id,r.x+2,y+6,26);
        snprintf(s,sizeof s,"Also makes   %d x %s",q->by.n*a->qty,name_of(q->by.id));
        fit(c,r.x+36,y+9,r.w-39,BOLD,17,CYAN,s);
        y+=32;
    }
    Stack bill[4];
    int count=costs(q,bill);
    y+=34;
    int free_h=bottom-126-y;
    if(industry_cost_rows(a,(Rect){r.x,y,r.w,free_h},bill,count,a->qty))return;
    int help=y+54*count+9;
    if(bottom-126-help>=52){
        if(k)snprintf(s,sizeof s,"Click a %s in the world. Choose %s, load the ingredients and take the output.",
                      machines[k].name,name_of(q->out.id));
        else snprintf(s,sizeof s,"Click an ingredient for its recipe or its icon for all sources.");
        int h=bottom-126-help;
        int font=17;
        while(font>14&&wrap(NULL,0,0,r.w-14,REG,font,0,s)>h)font--;
        if(wrap(NULL,0,0,r.w-14,REG,font,0,s)<=h){
            box(c,r.x,help+3,2,min_i(38,h-3),UI_EDGE);
            wrap(c,r.x+13,help,r.w-14,REG,font,MUTED,s);
        }
    }
    Rect status={r.x,bottom-71,r.w,20};
    Rect bar={r.x,bottom-40,r.w,40};
    if(state==LOCKED){
        int tech=industry_lock(g,ri);
        snprintf(s,sizeof s,"Research   /   %s",techs[tech].name);
        if(action(a,bar,s,GOLD,true))pick_tech(a,tech);
        industry_message(a,status,ages[tech_tier(tech)],MUTED);return;
    }
    if(k){
        int w=sites.first?min_i(145,r.w/3):0;
        if(w&&button(a,(Rect){bar.x+bar.w-w,bar.y,w,bar.h},"Build more",BLUE,false)){
            industry_browse(a,CONSTRUCT,k,1);return;
        }
        if(w)bar.w-=w+7;
        snprintf(s,sizeof s,"%s %s",sites.first?"Locate":"Build",machines[k].name);
        if(action(a,bar,s,GOLD,true)){
            if(sites.first)locate_machine(a,ri,a->qty);
            else industry_browse(a,CONSTRUCT,k,1);
            return;
        }
        if(over(a,bar)&&sites.first)tip(a,s,"Highlight the nearest machine. Click any %s to choose its recipe.",machines[k].name);
        industry_message(a,status,!sites.first?"Place the machine to use this recipe.":
            !sites.local?"Select From inputs at a station for local work.":
            !sites.online?"Check power, pause or room walls.":"Load at the machine. Output stays there.",sites.online?CYAN:GOLD);
        return;
    }
    bool full=g->s.job_count==MAX_TASKS;
    bool ready=max_batches>=a->qty&&!full;
    if(full){
        if(action(a,bar,"View queue",GOLD,true)){show_queue(a,ri);return;}
        snprintf(s,sizeof s,"Queue full. Finish or cancel an order.");
    }else{
        snprintf(s,sizeof s,"Craft %d by hand",total);
        if(action(a,bar,s,GOLD,ready))direct_order(a,ri,a->qty,state);
        if(over(a,bar))tip(a,"Handwork","Uses only the listed ingredients. Shift-click a product to make one batch.");
        if(!ready)shortage(g,q,a->qty,s,sizeof s);
        else if(free_space(g,q->out.id)<total+pending)snprintf(s,sizeof s,"Low storage. Clear space or build a crate.");
        else snprintf(s,sizeof s,"%d %s available    /    %d per batch",max_batches,max_batches==1?"batch":"batches",q->out.n);
    }
    industry_message(a,status,s,ready&&free_space(g,q->out.id)>=total+pending?CYAN:GOLD);
}

static void queue_panel(App *a,Rect list,Rect detail){
    Game *g=a->g;
    Canvas *c=&a->screen;
    int ids[MAX_TASKS],n=0;
    int selected=-1;
    for(int i=0;i<g->s.job_count;i++){
        const Job *j=g->s.jobs+i;
        if(!industry_recipe_match(j->recipe,a->search)&&!industry_recipe_match(j->steps[j->step].recipe,a->search))continue;
        if((selected<0||i==a->selected)&&j->recipe==a->recipe)selected=i;
        ids[n++]=i;
    }
    if(!n){
        industry_empty(a,list,g->s.job_count?"No matching orders":"Your crafting queue is empty.");
        industry_empty(a,detail,"Shift-click a hand recipe to make one batch.");
        return;
    }
    if(selected<0){selected=ids[0];a->filter=0;}
    Grid view=industry_grid(a,list,n,1,76,&a->scroll,-1);
    for(int i=view.first;i<view.last;i++){
        int index=ids[i];
        Job *job=g->s.jobs+index;
        int ri=job->steps[job->step].recipe;
        Recipe *step=recipes+ri;
        Recipe *final=recipes+job->recipe;
        Rect card=industry_slot(view,i);
        Rect cancel={card.x+card.w-86,card.y+(card.h-34)/2,80,34};
        if(button(a,cancel,"Cancel",RED,false)){
            cancel_job(g,index);
            industry_report(a,"Cancelled. Unused parts returned to storage.",GOLD);
            return;
        }
        if(over(a,cancel))tip(a,"Cancel order","Returns unused ingredients and completed parts to storage.");
        card.w-=92;
        Id full=job->ticks==1?blocked_output(g,step):0;
        if(industry_tile(a,card,index==selected)){
            if(full){pick_item(a,full);return;}
            selected=index;a->filter=0;a->industry->until=0;
        }
        int x=card.x+55,y=card.y+card.h/2;
        icon(c,final->out.id,card.x+9,y-19,38);
        char s[160];
        snprintf(s,sizeof s,"%d x %s",job->remaining*final->out.n,name_of(final->out.id));
        fit(c,x,y-29,card.w-64,BOLD,19,WHITE,s);
        Building *b=job->station<0?NULL:g->s.buildings+job->station;
        int ticks=batch_ticks(g,b,ri,job->count);
        bool hand_wait=false;
        if(!step->machine)for(int j=0;j<index;j++){
            Job *earlier=&g->s.jobs[j];
            if(!recipes[earlier->steps[earlier->step].recipe].machine){hand_wait=true;break;}
        }
        char location[88];
        if(b)snprintf(location,sizeof location,"%s #%d   /   %s",machines[b->kind].name,
            job->station+1,a->paused?"Time paused":b->disabled?"Paused":status_name[b->status]);
        else snprintf(location,sizeof location,"%s%s",hand_wait||step->machine?"Waiting for ":"",machines[step->machine].name);
        snprintf(s,sizeof s,"Step %d/%d    /    %s",job->step+1,job->count,location);
        if(full)snprintf(s,sizeof s,"%s full   /   Open pack  >",name_of(full));
        fit(c,x,y-4,card.w-64,REG,16,full||hand_wait||(step->machine&&(!b||b->status!=WORKING))?GOLD:CYAN,s);
        bar(c,(Rect){x,y+21,card.w-68,4},(float)(ticks-job->ticks)/max_i(1,ticks),CYAN);
        if(full&&over(a,card))tip(a,"No room for output","Make space for %s or build another crate. The order resumes automatically.",name_of(full));
        else if(over(a,card))tip(a,name_of(final->out.id),"Step %d of %d. %d batches of %s left in this step.",
            job->step+1,job->count,job->steps[job->step].batches,name_of(step->out.id));
    }
    const Job *j=&g->s.jobs[selected];
    a->selected=selected;a->recipe=j->recipe;
    const Recipe *q=recipes+a->recipe;
    char s[128];
    snprintf(s,sizeof s,"%d x %s",j->remaining*q->out.n,name_of(q->out.id));
    icon(c,q->out.id,detail.x,detail.y,54);
    fit(c,detail.x+64,detail.y,detail.w-64,BOLD,25,WHITE,s);
    textf(c,detail.x+64,detail.y+32,REG,16,CYAN,"Paid    /    %d stored    /    %d queued",inventory(g,q->out.id),order_pending(g,q->out.id));
    Rect method={detail.x,detail.y+67,detail.w,59};
    int k=recipes[j->steps[j->step].recipe].machine;
    if(j->station>=0){
        Building *b=&g->s.buildings[j->station];
        if(industry_tile(a,method,false)&&inspect_station(a,j->station,-1))return;
        machine_art(c,k,detail.x+9,method.y+8,43,b->dir,b->level,a->time,b->status==WORKING,0);
        textf(c,detail.x+62,method.y+6,BOLD,18,WHITE,"%s #%d",machines[k].name,j->station+1);
        textf(c,detail.x+62,method.y+31,REG,16,CYAN,"%lld, %lld    /    Inspect station  >",(long long)b->x,(long long)b->y);
    }else{
        snprintf(s,sizeof s,k?(order_limit(g)?"Find or link %s  >":"Research A moving line  >"):"%s   /   One order at a time",machines[k].name);
        if(k){
            if(button(a,method,s,GOLD,false)){
                if(order_limit(g))locate_dispatch(a,k);
                else pick_tech(a,T_LOGISTICS);
                return;
            }
            if(over(a,method))tip(a,machines[k].name,"Orders wait for a free, linked machine. Click an empty machine and choose Dispatch.");
        }else{
            panel_box(c,method,UI_SHEET,UI_EDGE);center(c,method,BOLD,18,WHITE,s);
        }
    }
    int y=detail.y+144;
    text(c,detail.x,y,BOLD,15,MUTED,"REMAINING STEPS");
    step_rows(a,(Rect){detail.x,y+24,detail.w,detail.h-250},j,&a->filter);
    industry_message(a,(Rect){detail.x,detail.y+detail.h-68,detail.w,22},
        k&&j->station<0?"Cancel to return unused materials and parts.":"Finished products return to your pack.",CYAN);
    if(button(a,(Rect){detail.x,detail.y+detail.h-40,detail.w,40},"View recipe",BLUE,false))
        industry_browse(a,FABRICATE,j->recipe,1);
}

static int move_selection(App *a,int pos,int n){
    if(a->in.ctrl||a->in.alt||a->modal)return pos;
    int delta=key(a,SDL_SCANCODE_UP)?-2:key(a,SDL_SCANCODE_DOWN)?2:
              key(a,SDL_SCANCODE_LEFT)?-1:key(a,SDL_SCANCODE_RIGHT)?1:0;
    return bound(pos+delta,0,n-1);
}

void crafting_panel(App *a,Rect list,Rect detail,bool reveal){
    Industry *ui=a->industry;
    Canvas *c=&a->screen;
    if(a->tab==4){
        ui->card_count=0;
        queue_panel(a,list,detail);return;
    }
    Catalog book={0};
    int pos=catalog(a,&book);
    char count[24];snprintf(count,sizeof count,"%d",book.count);
    right_text(c,list.x+list.w-8,list.y-81,MONO,17,MUTED,count);
    if(!book.count){
        ui->card_count=0;
        industry_empty(a,list,a->tab==2?"No hand batches ready. Check All for machine recipes.":"No matching products. Try another search or filter.");
        industry_empty(a,detail,"Select a product to see its recipe.");
        if(ui->until>a->time)industry_message(a,(Rect){detail.x,detail.y+detail.h-27,detail.w,22},"",CYAN);
        return;
    }
    if(pos<0){
        pos=0;
        select_recipe(a,book.by_id[book.ids[0]].recipe);
    }
    int moved=move_selection(a,pos,book.count);
    if(moved!=pos){
        pos=moved;reveal=true;
        select_recipe(a,book.by_id[book.ids[pos]].recipe);
    }
    text(c,list.x,list.y,BOLD,15,MUTED,"PRODUCTS");
    right_text(c,list.x+list.w-6,list.y,BOLD,15,CYAN,"Shift-click or Shift+Enter    /    By hand only");
    list.y+=26;list.h-=26;
    int previous=-1;
    if(a->in.shift_click)for(int i=0;i<ui->card_count;i++){
        if(over(a,ui->cards[i].rect))previous=ui->cards[i].recipe;
    }
    ui->card_count=0;
    Grid grid=industry_grid(a,list,book.count,2,75,&a->scroll,reveal?pos:-1);
    int quick=-1;
    for(int i=grid.first;i<grid.last;i++){
        Product *p=&book.by_id[book.ids[i]];
        Rect r=industry_slot(grid,i);
        int ri=p->recipe;
        if(ui->card_count<COUNT(ui->cards)){
            ui->cards[ui->card_count].rect=r;ui->cards[ui->card_count++].recipe=ri;
        }
        if(!product_card(a,r,p,book.state[ri]))continue;
        if(ri!=a->recipe||a->modal)select_recipe(a,ri);
        if(a->in.shift_click){
            if(previous==ri)quick=ri;
            else industry_report(a,"Results changed. Check the recipe and try again.",GOLD);
        }
    }
    if(!a->in.consumed&&!a->modal&&a->in.quick_enter){
        quick=a->recipe;a->in.consumed=true;
    }
    if(quick>=0)direct_order(a,quick,1,book.state[quick]);
    if(a->modal==CRAFT_COMPARE)compare_recipes(a,detail,&book);
    else recipe_detail(a,detail,&book);
}
