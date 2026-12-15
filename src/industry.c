#include "industry_internal.h"
#include "solar.h"
#include "lift.h"
#include "studies.h"

void industry_destroy(App *a){free(a->industry);a->industry=NULL;}
void industry_reset(App *a){
    if(!a->industry)a->industry=calloc(1,sizeof(Industry));
    Industry *p=a->industry;
    if(!p)return;
    if(!p->following)p->count=0;
    p->entered=false;p->card_count=0;
    p->study_hit=(StudyHit){0};
    p->query[0]=0;
    p->until=0;
}

void industry_report(App *a,const char *message,Color color){
    Industry *p=a->industry;
    snprintf(p->message,sizeof p->message,"%s",message);
    p->color=color;
    p->until=a->time+4;
}

void industry_message(App *a,Rect r,const char *fallback,Color color){
    Industry *p=a->industry;
    bool show=p->until>a->time;
    fit(&a->screen,r.x,r.y,r.w,REG,17,show?p->color:color,show?p->message:fallback);
}

void industry_browse(App *a,Panel panel,int id,int qty){
    Industry *p=a->industry;
    if(p->count==COUNT(p->history)){
        --p->count;
        memmove(p->history,p->history+1,p->count*sizeof(Visit));
    }
    Visit *v=p->history+p->count++;
    *v=(Visit){.panel=a->panel,.tab=a->tab,.scroll=a->scroll,.detail=a->detail,.sub=a->sub,
               .selected=a->selected,.filter=a->filter,.recipe=a->recipe,.qty=a->qty,
               .station_hint=a->station_hint,.study_hit=p->study_hit,.focus=a->focus};
    snprintf(v->search,sizeof v->search,"%s",a->search);
    p->following=true;
    open_panel(a,panel);
    p->following=false;
    if(panel==FABRICATE)a->recipe=id;
    else if(panel==STATION)a->selected=id;
    else a->detail=id;
    a->qty=bound(qty,1,BATCH);
}

static void back(App *a){
    Industry *p=a->industry;
    Visit v=p->history[--p->count];
    p->following=true;
    open_panel(a,v.panel);
    p->following=false;
    p->entered=true;
    a->tab=v.tab;a->scroll=v.scroll;a->detail=v.detail;
    a->sub=v.sub;a->selected=v.selected;a->filter=v.filter;
    a->recipe=v.recipe;a->qty=v.qty;a->station_hint=v.station_hint;
    p->study_hit=v.study_hit;
    if(v.panel==RESEARCH){a->focus=v.focus;a->age=tech_tier(v.detail);}
    snprintf(a->search,sizeof a->search,"%s",v.search);
    snprintf(p->query,sizeof p->query,"%s",v.search);
}

int industry_lock(Game *g,int ri){
    Recipe *r=&recipes[ri];
    if(!unlocked(g,r->tech))return r->tech;
    int t=machines[r->machine].tech;
    return unlocked(g,t)?0:t;
}

static int source_recipe(Game *g,Id id){
    int best=recipe_for(g,id,true);
    if(best<0)best=recipe_for(g,id,false);
    if(best>=0)return best;
    for(int i=0;i<recipe_count;i++)
        if(recipes[i].out.id==id)return i;
    return -1;
}

bool industry_tile(App *a,Rect r,bool selected){
    bool hot=over(a,r);
    Color base=selected?0x393337:hot?UI_HOVER:UI_SHEET;
    panel_box(&a->screen,r,base,selected?GOLD:hot?BLUE:UI_EDGE);
    if(selected)box(&a->screen,r.x,r.y+1,3,r.h-2,GOLD);
    return click(a,r);
}

static int tabs(App *a,Rect r,const char *names[],int n,int active){
    int answer=active;
    for(int i=0;i<n;i++){
        int x=r.x+r.w*i/n;
        Rect cell={x,r.y,r.x+r.w*(i+1)/n-x-3,r.h};
        bool on=i==active;
        Color color=on?GOLD:over(a,cell)?WHITE:MUTED;
        box(&a->screen,x,r.y,cell.w,cell.h,on?0x373237:over(a,cell)?UI_HOVER:UI_SHEET);
        box(&a->screen,x,r.y+r.h-2,cell.w,2,on?GOLD:UI_EDGE);
        int size=17;
        while(size>13&&width(BOLD,size,names[i])>cell.w-6)size--;
        center(&a->screen,cell,BOLD,size,color,names[i]);
        if(click(a,cell))answer=i;
    }
    return answer;
}

Grid industry_grid(App *a,Rect r,int count,int cols,int height,int *scroll,int reveal){
    int rows=max_i(1,r.h/height),n=(count+cols-1)/cols;
    if(reveal>=0)*scroll=(reveal/cols/rows)*rows;
    *scroll=bound(*scroll,0,max_i(0,n-rows));
    if(n>rows){
        scroll_bar(a,r,n,rows,scroll);
        r.w-=14;
    }
    return (Grid){r,cols,rows,*scroll*cols,min_i(count,(*scroll+rows)*cols)};
}
Rect industry_slot(Grid g,int i){
    int x=(i-g.first)%g.cols,y=(i-g.first)/g.cols;
    return (Rect){g.r.x+x*g.r.w/g.cols,g.r.y+y*g.r.h/g.rows,
        g.r.w/g.cols-5,g.r.h/g.rows-5};
}
void industry_empty(App *a,Rect r,const char *line){
    center(&a->screen,r,REG,18,MUTED,line);
}
static void art(App *a,int kind,int x,int y,int size,int dir,int level,bool run){
    machine_art(&a->screen,kind,x,y,size,dir,level,a->prefs.reduced?0:a->time,run&&!a->prefs.reduced,0);
}
static int shortcut(App *a,int tool,int id){
    for(int i=0;i<POINTS;i++)if(a->bar[i].tool==tool&&a->bar[i].id==id)return i;
    return -1;
}
static void shortcuts(App *a,Rect r,int tool,int id){
    Canvas *c=&a->screen;
    text(c,r.x,r.y,BOLD,15,MUTED,"ASSIGN TO HOTBAR");
    for(int i=0;i<POINTS;i++){
        Shortcut s=a->bar[i];
        int x=r.x+i*r.w/POINTS,w=r.w/POINTS-3;
        Rect cell={x,r.y+21,w,36};
        bool active=s.tool==tool&&s.id==id;
        if(active&&tool==PAINT&&circuit_modes(id))active=s.mode==a->paint_mode[id]&&s.turn==a->paint_turn[id];
        if(industry_tile(a,cell,active))assign_shortcut(a,i,tool,id);
        int left=x+w-24;
        if(s.tool==PAINT)icon(c,s.id,left,cell.y+7,22);
        else if(s.tool==BUILD)art(a,s.id,left,cell.y+7,22,0,0,false);
        else tool_icon(c,s.tool,left,cell.y+7,22,MUTED);
        textf(c,x+4,cell.y+4,MONO,14,active?GOLD:WHITE,"%d",(i+1)%10);
        if(over(a,cell))tip(a,"Assign shortcut","Replace %s in slot %d with %s.",
            s.tool==BUILD?machines[s.id].name:s.tool==PAINT?name_of(s.id):tool_name(s.tool),
            (i+1)%10,tool==BUILD?machines[id].name:name_of(id));
    }
}

static void item_card(App *a,Rect r,Id id){
    Canvas *c=&a->screen;
    bool selected=id==a->detail;
    if(industry_tile(a,r,selected)){
        a->detail=id;a->sub=a->filter=0;
    }
    int count=inventory(a->g,id),pin=shortcut(a,PAINT,id);
    int size=min_i(46,r.h-38);
    int x=r.x+(r.w-size)/2,y=r.y+(r.h-29-size)/2;
    glow(c,x+size/2,y+size/2,size/2+6,tint_of(id),58);
    icon(c,id,x,y,size);
    if(pin>=0)textf(c,r.x+5,r.y+4,MONO,14,GOLD,"%d",(pin+1)%10);
    if(count){
        char s[32];count_text(s,sizeof s,count);
        int w=width(MONO,14,s);
        box(c,r.x+r.w-7-w,r.y+3,w+5,17,UI_DARK);
        right_text(c,r.x+r.w-4,r.y+4,MONO,14,CYAN,s);
    }
    center(c,(Rect){r.x,r.y+r.h-27,r.w,23},BOLD,17,selected?GOLD:WHITE,name_of(id));
    if(over(a,r)){
        tip(a,name_of(id),"%s  /  %d stored. %s",id<MAT_COUNT?states[mat[id].state]:"Part",count,
            id<MAT_COUNT?"Right-click to equip.":"Click to see how to make and use it.");
        if(a->in.rc&&id<MAT_COUNT&&(count||a->g->s.p.sandbox)){
            a->in.rc=false;select_tool(a,PAINT,id);
        }
    }
}

// Click an ingredient to follow a production route. The icon always opens
// its complete entry, including alternate recipes and physical sources.
bool industry_cost_rows(App *a,Rect r,const Stack *cost,int len,int batches){
    Canvas *c=&a->screen;
    Game *g=a->g;
    int h=min_i(54,r.h/len);
    text(c,r.x,r.y-22,BOLD,15,MUTED,"INGREDIENTS");
    right_text(c,r.x+r.w-23,r.y-22,BOLD,15,MUTED,"STORED / NEED");
    for(int i=0;i<len;i++){
        Id id=cost[i].id;
        if(!id)continue;
        int n=batches*cost[i].n,have=inventory(g,id);
        Rect row={r.x,r.y+i*h,r.w,h-4};
        int y=row.y+row.h/2;
        bool pressed=industry_tile(a,row,false);
        icon(c,id,r.x+8,y-14,28);
        char qty[48];snprintf(qty,sizeof qty,"%d / %d",have,n);
        fit(c,r.x+44,y-10,r.w-76-width(MONO,15,qty),BOLD,18,WHITE,name_of(id));
        right_text(c,r.x+r.w-24,y-8,MONO,15,have>=n?CYAN:RED,qty);
        text(c,r.x+r.w-17,y-9,BOLD,18,GOLD,">");
        if(over(a,row)){
            int ri=a->in.mx<r.x+40?-1:source_recipe(g,id);
            if(ri>=0)tip(a,name_of(id),"Open a recipe for this ingredient. Click the icon for all sources.");
            else tip(a,name_of(id),"Inspect sources, uses and storage.");
            if(pressed){
                if(ri<0)industry_browse(a,PACK,id,1);
                else industry_browse(a,FABRICATE,ri,1+max_i(0,n-have-1)/recipes[ri].out.n);
                return true;
            }
        }
    }
    return false;
}

enum LinkKind { HEATING, COOLING, CONTACT, REACTANTS, MAKES, CONSUMES, BUILDS, RESEARCHES, SAME_METAL };
typedef struct {int kind,id;} Link;

static bool contains(const Stack *s,int n,Id id){
    for(int i=0;i<n;i++)if(s[i].id==id)return true;
    return false;
}

void industry_recipe_inputs(const Recipe *q,char *inputs,size_t size){
    inputs[0]=0;
    for(int j=0;j<4&&q->in[j].id;j++){
        size_t off=strlen(inputs);
        snprintf(inputs+off,size-off,"%s%d %s",j?" + ":"",q->in[j].n,name_of(q->in[j].id));
    }
}

static void related(App *a,Rect r,Id id){
    bool physical=id<MAT_COUNT;
    const char *names[]={"Sources","Uses","Heat","Contact"};
    int tab=tabs(a,(Rect){r.x,r.y,r.w,32},names,physical?4:2,a->sub);
    if(tab!=a->sub){a->filter=0;a->sub=tab;}
    r.y+=40;r.h-=40;

    Link links[MAX_RECIPES+MAT_COUNT*2+COUNT(reactions)+B_COUNT+TECH_COUNT];
    int n=0;
    if(tab<=1){
        for(int i=0;i<recipe_count;i++){
            Recipe *q=&recipes[i];
            if(!tab&&(q->out.id==id||(q->by.n&&q->by.id==id)))links[n++]=(Link){MAKES,i};
            if(tab&&contains(q->in,4,id))links[n++]=(Link){CONSUMES,i};
        }
        if(tab){
            for(int i=1;i<B_COUNT;i++)if(contains(machines[i].cost,3,id))links[n++]=(Link){BUILDS,i};
            for(int i=1;i<TECH_COUNT;i++)if(contains(techs[i].cost,3,id))links[n++]=(Link){RESEARCHES,i};
        }else if(physical){
            for(int i=2;i<MAT_COUNT;i++){
                if(mat[i].hot==id)links[n++]=(Link){HEATING,i};
                if(mat[i].cold==id)links[n++]=(Link){COOLING,i};
            }
            for(int i=0;i<reaction_count;i++)
                if(reactions[i].outA==id||reactions[i].outB==id)links[n++]=(Link){REACTANTS,i};
        }
    }else if(tab==2){
        if(mat[id].cold)links[n++]=(Link){COOLING,mat[id].cold};
        if(mat[id].hot)links[n++]=(Link){HEATING,mat[id].hot};
        if(mat[id].base)for(int i=2;i<MAT_COUNT;i++)
            if(i!=id&&i!=mat[id].cold&&i!=mat[id].hot&&mat[i].base==mat[id].base)
                links[n++]=(Link){SAME_METAL,i};
    }else{
        for(int i=0;i<reaction_count;i++)
            if(reactions[i].a==id||reactions[i].b==id)links[n++]=(Link){CONTACT,i};
    }
    if(!n){
        const char *info[]={"No production recipe. Try collecting it in the world.","No catalogued uses.",
            "No phase changes at fixed temperatures.","No listed contact reactions."};
        industry_empty(a,r,info[tab]);return;
    }
    bool variants=!tab&&n>1&&links[1].kind==MAKES;
    Grid g=industry_grid(a,r,n,1,variants?62:tab==3?51:40,&a->filter,-1);
    Canvas *c=&a->screen;
    for(int i=g.first;i<g.last;i++){
        Rect row=industry_slot(g,i);
        int y=row.y+row.h/2,x=row.x+7;
        Link l=links[i];
        int target=l.id;
        Panel panel=PACK;
        bool pressed=industry_tile(a,row,false);
        char s[192];
        Color tint=WHITE;
        if(l.kind==CONTACT||l.kind==REACTANTS){
            Reaction *mix=&reactions[l.id];
            bool source=l.kind==REACTANTS;
            Id left=source?mix->a:mix->a==id?mix->b:mix->a;
            Id right=source?mix->b:mix->outA;
            Id extra=source?0:mix->outB;
            if(!right){right=extra;extra=0;}
            target=left;
            icon(c,left,x,y-13,26);
            fit(c,x+33,y-10,row.w/2-56,BOLD,17,WHITE,name_of(left));
            x=row.x+row.w/2-16;
            text(c,x-10,y-10,BOLD,17,GOLD,source?"+":">");
            if(right){
                icon(c,right,x+8,y-12,24);
                fit(c,x+38,y-(extra?19:10),row.w/2-27,BOLD,17,CYAN,name_of(right));
                if(extra){
                    snprintf(s,sizeof s,"+ %s",name_of(extra));
                    fit(c,x+38,y+1,row.w/2-27,REG,16,MUTED,s);
                }
                if(a->in.mx>x)target=extra&&a->in.my>=y?extra:right;
            }
            if(over(a,row)){
                char temp[64]="Any temperature";
                if(mix->minimum> -273)snprintf(temp,sizeof temp,"At least %d C",mix->minimum);
                tip(a,name_of(target),"%s + %s -> %s + %s. %s. Heat %+d C.",name_of(mix->a),
                    name_of(mix->b),name_of(mix->outA),name_of(mix->outB),temp,mix->heat);
            }
        }else{
            if(l.kind==BUILDS){
                panel=CONSTRUCT;
                art(a,l.id,x,y-14,28,0,0,false);
                snprintf(s,sizeof s,"Build  /  %s",machines[l.id].name);
            }else if(l.kind==RESEARCHES){
                panel=RESEARCH;
                icon(c,id,x,y-13,26);
                snprintf(s,sizeof s,"Research  /  %s",techs[l.id].name);
            }else if(l.kind==MAKES||l.kind==CONSUMES){
                Recipe *q=&recipes[l.id];
                panel=FABRICATE;
                icon(c,q->out.id,x,y-13,26);
                snprintf(s,sizeof s,"%s  /  %s%s",name_of(q->out.id),machines[q->machine].name,
                    l.kind==MAKES&&q->out.id!=id?"  (byproduct)":"");
                tint=industry_lock(a->g,l.id)?MUTED:CYAN;
            }else{
                icon(c,target,x,y-13,26);
                if(l.kind==SAME_METAL)snprintf(s,sizeof s,"Related  /  %s",name_of(target));
                else{
                    bool heat=l.kind==HEATING;
                    Material *m=&mat[tab==2?id:target];
                    snprintf(s,sizeof s,"%s %s  /  %d C",heat?(tab?"Heat to form":"Heat"):(tab?"Cool to form":"Cool"),
                        name_of(target),heat?m->melt:m->freeze);
                    tint=heat?GOLD:BLUE;
                }
            }
            if(variants&&l.kind==MAKES){
                Recipe *q=&recipes[l.id];
                char inputs[192];industry_recipe_inputs(q,inputs,sizeof inputs);
                snprintf(s,sizeof s,"%d x %s   /   %s%s",q->out.id==id?q->out.n:q->by.n,name_of(id),
                    machines[q->machine].name,q->out.id==id?"":"   (byproduct)");
                fit(c,x+36,y-22,row.w-68,BOLD,17,tint,s);
                fit(c,x+36,y+2,row.w-68,REG,15,MUTED,inputs);
                if(over(a,row))tip(a,s,"%s",inputs);
            }else fit(c,x+36,y-10,row.w-68,BOLD,17,tint,s);
            text(c,row.x+row.w-18,y-10,BOLD,17,GOLD,">");
        }
        if(pressed&&target>=0){
            if(panel==RESEARCH)pick_tech(a,target);
            else industry_browse(a,panel,target,1);
            return;
        }
    }
}

static void item_detail(App *a,Rect r,Id id){
    Game *g=a->g;
    Canvas *c=&a->screen;
    bool physical=id<MAT_COUNT,track=g->s.target_item==id;
    int n=inventory(g,id),cap=storage_capacity(g,id),bottom=r.y+r.h;
    glow(c,r.x+31,r.y+31,32,tint_of(id),96);
    icon(c,id,r.x+1,r.y+1,60);
    fit(c,r.x+73,r.y,r.w-158,BOLD,27,WHITE,name_of(id));
    if(button(a,(Rect){r.x+r.w-76,r.y+3,76,32},track?"Untrack":"Track",GOLD,track))
        g->s.target_item=track?0:id;
    if(g->s.p.sandbox)textf(c,r.x+74,r.y+37,REG,18,CYAN,"Sandbox    /    %d in storage",n);
    else textf(c,r.x+74,r.y+37,REG,18,n>=cap?GOLD:CYAN,"%d / %d in storage",n,cap);
    bar(c,(Rect){r.x,r.y+68,r.w,4},(float)n/cap,n>=cap?GOLD:CYAN);
    int y=r.y+83;
    if(physical){
        Material m=mat[id];
        char s[160];
        snprintf(s,sizeof s,"%s    /    %d C    /    Density %d    /    Drill %d",states[m.state],m.temp,m.density,m.hardness);
        fit(c,r.x,y,r.w,BOLD,17,BLUE,s);
        y+=26;
        y+=wrap(c,r.x,y,r.w,REG,18,WHITE,behavior(id))+10;
    }else{
        text(c,r.x,y,BOLD,16,BLUE,id>=P_KIT0?"RESEARCH DATA":"FABRICATED PART");
        y+=27;
        textf(c,r.x,y,REG,18,MUTED,"Total made    %llu",(unsigned long long)g->s.p.made[id]);
        y+=32;
    }
    int footer=physical?117:0;
    if(physical){
        shortcuts(a,(Rect){r.x,bottom-106,r.w,57},PAINT,id);
        bool paint=n>0||g->s.p.sandbox;
        int brush_w=r.w;
        if(!g->s.p.sandbox){
            brush_w-=168;
            Rect toggle={r.x+brush_w+8,bottom-40,160,40};
            bool waste=g->s.p.discard_excess[id];
            if(button(a,toggle,waste?"Stop discarding":"Discard excess",waste?RED:CYAN,waste)){
                g->s.p.discard_excess[id]=!waste;
                notice(g,waste?CYAN:GOLD,waste?"%s beyond capacity stays in the world":"Extra %s discarded only while storage is full",name_of(id));
            }
            if(over(a,toggle))tip(a,"When storage is full",waste?"Drilling destroys excess %s. Click to leave it in the ground.":"More %s stays in the world. Click to discard excess when drilling.",name_of(id));
        }
        if(circuit_modes(id)){
            brush_w-=116;
            if(button(a,(Rect){r.x+brush_w+8,bottom-40,108,40},"Configure",CYAN,false)){
                choose_circuit(a,id);return;
            }
        }
        if(action(a,(Rect){r.x,bottom-40,brush_w,40},paint?"Equip brush":"No stock",GOLD,paint)){
            select_tool(a,PAINT,id);return;
        }
    }
    related(a,(Rect){r.x,y,r.w,bottom-footer-y},id);
}

static bool grid_machine(int k){return k>=B_TURBINE&&k<=B_FUSION;}
static bool logistics(int k){return k==B_ELEVATOR||k<=B_DRILL||(k>=B_DEPOT&&k<=B_WARP);}
static bool affordable(Game *g,int k){return g->s.p.sandbox||afford(g,machines[k].cost,3,1);}

static void building_card(App *a,Rect r,int k){
    Game *g=a->g;
    Canvas *c=&a->screen;
    const Machine *m=machines+k;
    bool selected=a->detail==k,known=unlocked(g,m->tech),ready=known&&affordable(g,k);
    if(industry_tile(a,r,selected)&&!selected){a->detail=k;a->modal=0;}
    int size=min_i(58,r.h-45);
    art(a,k,r.x+(r.w-size)/2,r.y+3,size,0,0,selected);
    if(g->placed[k])textf(c,r.x+6,r.y+6,MONO,14,CYAN,"%d",g->placed[k]);
    center(c,(Rect){r.x,r.y+r.h-43,r.w,21},BOLD,18,selected?GOLD:WHITE,m->name);
    center(c,(Rect){r.x,r.y+r.h-23,r.w,19},BOLD,15,!known?MUTED:ready?CYAN:GOLD,
        !known?techs[m->tech].name:ready?"Ready":"Plan only");
    if(over(a,r))tip(a,m->name,"%s",m->help);
}

static void machine_kits(App *a,Rect r,int k){
    Game *g=a->g;Canvas *c=&a->screen;
    int x=r.x,y=r.y,right=x+r.w,bottom=y+r.h;
    int level=bound(a->focus,0,min_i(3,(rank_of(g)+1)/2));
    char s[112];
    art(a,k,x,y,58,0,level,true);
    fit(c,x+72,y+4,r.w-74,BOLD,23,WHITE,machines[k].name);
    fit(c,x+72,y+35,r.w-74,REG,16,CYAN,"Order parts before choosing a site");
    y+=69;
    int step=a->in.shift?10:1;
    if(button(a,(Rect){right-256,y,37,34},"-",WHITE,false))a->qty-=step;
    if(button(a,(Rect){right-143,y,37,34},"+",WHITE,false))a->qty+=step;
    if(button(a,(Rect){right-100,y,42,34},"1",WHITE,false))a->qty=1;
    if(button(a,(Rect){right-52,y,52,34},"10x",CYAN,false))a->qty*=10;
    if(over(a,(Rect){x,y,r.w,34})){
        a->qty+=a->in.scroll*step;
        tip(a,"Number to build","Scroll or use + and -. Shift adjusts ten at a time. 10x multiplies the count by ten. Maximum %d.",MAX_BUILDINGS);
    }
    a->qty=bound(a->qty,1,MAX_BUILDINGS);
    snprintf(s,sizeof s,"%d",a->qty);
    fit(c,x,y+7,r.w-265,BOLD,17,WHITE,"Buildings");
    center(c,(Rect){right-218,y,74,34},MONO,18,GOLD,s);
    y+=41;
    fit(c,x,y+7,r.w-265,BOLD,17,WHITE,"Upgrades");
    const char *names[]={"Base","+1","+2","+3"};
    for(int i=0;i<4;i++){
        Rect b={right-256+65*i,y,61,34};
        if(rank_of(g)>=2*i-1){
            if(button(a,b,names[i],CYAN,level==i))level=i;
            if(over(a,b))tip(a,"Machine upgrades","Include %d extra metal plates per building. Upgrade each machine after construction.",i*(i+1));
        }else{
            action(a,b,names[i],MUTED,false);
            if(over(a,b))tip(a,"Upgrade locked","Reach Hub %d to install this level.",i*2);
        }
    }
    a->focus=level;y+=41;
    Stack starter=kit_fuel(k);
    if(starter.id){
        snprintf(s,sizeof s,"%s   /   %d %s each",a->filter?"Fuel included":"Add fuel",starter.n,name_of(starter.id));
        if(button(a,(Rect){x,y,r.w,34},s,GOLD,a->filter))a->filter=!a->filter;
        y+=42;
    }
    int id=kit_target((SiteKit){k,a->qty,level,starter.id&&a->filter});
    SupplyBill bill;
    if(!manifest_bill(g,MAN_SITE,id,&bill)){a->modal=0;return;}
    Stack cost[5]={0};
    bool space=true;
    for(int i=0;i<bill.count;i++){
        Id item=bill.ids[i];cost[i]=(Stack){item,bill.need[item]};
        if(bill.need[item]>storage_capacity(g,item))space=false;
    }
    y+=25;
    if(industry_cost_rows(a,(Rect){x,y,r.w,bottom-83-y},cost,bill.count,1))return;
    fit(c,x,bottom-70,r.w,REG,16,space?MUTED:GOLD,space?
        "Stored parts count. Building and upgrades spend them.":
        "Exceeds storage. Build crates or reduce the order.");
    if(button(a,(Rect){x,bottom-40,96,40},"Back",WHITE,false))a->modal=0;
    if(action(a,(Rect){x+104,bottom-40,r.w-104,40},"Review parts",CYAN,space))prepare_manifest(a,MAN_SITE,id);
}

static void construction(App *a,Rect r,int k){
    Game *g=a->g;
    Canvas *c=&a->screen;
    const Machine *m=machines+k;
    bool known=unlocked(g,m->tech),ready=affordable(g,k);
    if(a->panel==CONSTRUCT&&a->modal&&known&&!g->s.p.sandbox){
        machine_kits(a,r,k);return;
    }
    char s[128];
    int bottom=r.y+r.h;
    art(a,k,r.x,r.y,72,0,0,true);
    fit(c,r.x+84,r.y+6,r.w-86,BOLD,26,WHITE,m->name);
    snprintf(s,sizeof s,"%s   /   %d built",ages[tech_tier(m->tech)],g->placed[k]);
    fit(c,r.x+84,r.y+42,r.w-86,REG,18,BLUE,s);
    int y=r.y+84;
    y+=wrap(c,r.x,y,r.w,REG,18,WHITE,m->help)+10;
    int count=0;
    for(int i=0;i<recipe_count;i++)if(recipes[i].machine==k)count++;
    if(k==B_CRATE||k==B_DEPOT)snprintf(s,sizeof s,"+%d base storage per item",k==B_CRATE?256:1024);
    else if(m->watts)snprintf(s,sizeof s,"%s %d W",k==B_BATTERY?"Charge rate":grid_machine(k)?"Supplies up to":"Draws",m->watts);
    else snprintf(s,sizeof s,"No grid power needed");
    fit(c,r.x,y+7,r.w-(count?136:0),BOLD,17,CYAN,s);
    if(count){
        snprintf(s,sizeof s,"%d recipe%s",count,count==1?"":"s");
        if(button(a,(Rect){r.x+r.w-127,y,127,32},s,BLUE,false)){
            industry_browse(a,FABRICATE,-1,1);
            snprintf(a->search,sizeof a->search,"%s",m->name);
            return;
        }
    }
    y+=62;
    if(industry_cost_rows(a,(Rect){r.x,y,r.w,bottom-140-y},m->cost,3,1))return;
    if(!known){
        snprintf(s,sizeof s,"Research   /   %s",techs[m->tech].name);
        if(action(a,(Rect){r.x,bottom-40,r.w,40},s,GOLD,true))pick_tech(a,m->tech);
        wrap(c,r.x,bottom-103,r.w,REG,18,MUTED,"Select an ingredient to see how to make it. Research unlocks construction.");
        return;
    }
    bool plan=a->panel==STATION;
    fit(c,r.x,bottom-138,r.w,REG,17,ready?CYAN:GOLD,plan?
        (ready?"Building parts in storage.":"Waiting for building parts."):
        (ready?"Ready to build. Choose a site in the world.":"Plans finish when nearby and all parts are in storage."));
    shortcuts(a,(Rect){r.x,bottom-106,r.w,57},BUILD,k);
    int extra=plan||g->s.p.sandbox?0:153;
    if(extra&&button(a,(Rect){r.x+r.w-extra+8,bottom-40,extra-8,40},"Order parts",CYAN,false)){
        a->modal=1;a->qty=1;a->focus=a->filter=0;
    }
    if(action(a,(Rect){r.x,bottom-40,r.w-extra,40},plan?"Place another":ready?"Place building":"Place plan",plan?BLUE:GOLD,true))
        select_tool(a,BUILD,k);
}

bool industry_input_match(int ri,const char *query){
    const Recipe *q=recipes+ri;
    for(int j=0;j<COUNT(q->in);j++)
        if(q->in[j].n&&matches(name_of(q->in[j].id),query))return true;
    return false;
}

bool industry_recipe_match(int ri,const char *query){
    Recipe *q=recipes+ri;
    if(!*query||matches(name_of(q->out.id),query)||matches(machines[q->machine].name,query))return true;
    return q->by.n&&matches(name_of(q->by.id),query);
}

static int results(App *a,int ids[]){
    Game *g=a->g;
    int tab=a->tab,n=0;
    if(a->panel==CONSTRUCT){
        for(int i=1;i<B_COUNT;i++){
            const Machine *m=machines+i;
            bool known=unlocked(g,m->tech);
            if((tab==1&&!known)||(tab==2&&(!known||!affordable(g,i)))||
                (tab==3&&!processor(i))||(tab==4&&!grid_machine(i))||(tab==5&&!logistics(i)))continue;
            if(!*a->search||matches(m->name,a->search)||matches(techs[m->tech].name,a->search))ids[n++]=i;
        }
    }else{
        bool paint=a->panel==PALETTE;
        for(int i=1;i<(paint?MAT_COUNT:ITEM_COUNT);i++){
            if(i==M_FRAME||(*a->search&&!matches(name_of(i),a->search)))continue;
            if(paint){
                if(tab>0&&tab<=STATE_COUNT&&mat[i].state!=tab-1)continue;
                if(tab>STATE_COUNT&&shortcut(a,PAINT,i)<0)continue;
            }else if((tab==0&&!inventory(g,i))||(tab==1&&!g->s.p.seen[i])||
                     (tab==2&&i<MAT_COUNT)||(tab==4&&shortcut(a,PAINT,i)<0))continue;
            ids[n++]=i;
        }
    }
    return n;
}

static bool capacity_summary(App *a,Rect r){
    Canvas *c=&a->screen;
    Game *g=a->g;
    text(c,r.x,r.y,BOLD,15,MUTED,"STORAGE CAPACITY");
    int materials=storage_capacity(g,M_WOOD),parts_cap=storage_capacity(g,P_PLATE);
    char s[96];
    snprintf(s,sizeof s,"%d per material    /    %d per part",materials,parts_cap);
    fit(c,r.x,r.y+24,r.w,REG,19,WHITE,s);
    Rect row={r.x,r.y+58,r.w,60};
    bool pressed=industry_tile(a,row,false);
    art(a,B_CRATE,row.x+9,row.y+6,48,0,0,false);
    text(c,row.x+70,row.y+7,BOLD,18,CYAN,"Build a field crate");
    text(c,row.x+70,row.y+31,REG,17,MUTED,"Add 256 base storage per item");
    right_text(c,row.x+row.w-15,row.y+20,BOLD,18,GOLD,">");
    if(pressed)industry_browse(a,CONSTRUCT,B_CRATE,1);
    return pressed;
}

void industry_panel(App *a,Rect area){
    if(!a->industry)industry_reset(a);
    if(!a->industry)return;
    Industry *p=a->industry;
    Game *g=a->g;
    Canvas *c=&a->screen;
    bool craft=a->panel==FABRICATE,build=a->panel==CONSTRUCT,paint=a->panel==PALETTE;
    bool enter=!p->entered;
    p->entered=true;
    if(enter&&a->panel==PACK&&(g->s.p.sandbox||
        (a->detail>0&&a->detail<ITEM_COUNT&&!inventory(g,a->detail))))a->tab=3;
    if(enter&&paint&&!a->detail)a->detail=a->material;
    char q[24];snprintf(q,sizeof q,"Queue (%d)",g->s.job_count);
    const char *items[]={"Stored","Seen","Parts","All","Hotbar"};
    const char *brush[]={"All","Solid","Powder","Liquid","Gas","Energy","Hotbar"};
    const char *recipes_tab[]={"All","Unlocked","Hand ready","By hand",q};
    const char *buildings[]={"All","Unlocked","Ready","Process","Power","Transport"};
    const char **names=craft?recipes_tab:build?buildings:paint?brush:items;
    int ntabs=paint?COUNT(brush):build?COUNT(buildings):COUNT(items);
    int w=area.w*54/100;
    Rect list={area.x,area.y+90,w,area.h-90};
    Rect detail={area.x+w+12,area.y,area.w-w-12,area.h};
    panel_box(c,detail,UI_DARK,UI_EDGE);
    detail=(Rect){detail.x+15,detail.y+13,detail.w-30,detail.h-26};
    int left=area.x;
    if(p->count){
        if(button(a,(Rect){left,area.y,78,37},"< Back",GOLD,false)||
           (!a->editing&&key(a,SDL_SCANCODE_BACKSPACE))){back(a);return;}
        left+=86;
    }
    search_field(a,(Rect){left,area.y,area.x+w-left-68,37},craft?(a->tab==4?"Find order or station":"Find product, station or ingredient"):
        build?"Find building or technology":paint?"Find material":"Find material or part");
    bool changed=strcmp(p->query,a->search)!=0;
    if(changed){
        if(a->panel==PACK&&!a->tab&&*a->search&&!*p->query)a->tab=3;
        snprintf(p->query,sizeof p->query,"%s",a->search);
        a->scroll=0;
    }
    int tab=tabs(a,(Rect){area.x,area.y+45,w,35},names,ntabs,a->tab);
    if(tab!=a->tab){
        // A product search must never hide unrelated active orders.
        // Return to the exact recipe, quantity and filter after checking them.
        if(craft&&tab==4){
            industry_browse(a,FABRICATE,a->recipe,1);
            a->tab=4;return;
        }
        if(craft&&a->tab==4&&p->count&&p->history[p->count-1].panel==FABRICATE){
            back(a);
            if(a->tab!=tab){a->tab=tab;a->scroll=0;p->entered=false;}
            return;
        }
        a->scroll=0;
        a->tab=tab;changed=true;
    }
    if(craft){
        if(changed){a->modal=0;a->recipe=-1;a->qty=1;p->until=0;}
        crafting_panel(a,list,detail,enter||changed);
        return;
    }
    int ids[ITEM_COUNT+B_COUNT];
    int selected=a->detail;
    int n=results(a,ids);
    char s[16];snprintf(s,sizeof s,"%d",n);
    right_text(c,area.x+w-8,area.y+9,MONO,17,MUTED,s);
    int cols=build?3:max_i(4,w/103);
    if(a->panel==PACK&&a->tab==0&&!*a->search&&!g->s.p.sandbox&&
        (n+cols-1)/cols<=(list.h-145)/78){
        Rect summary={list.x,list.y+list.h-126,list.w-6,126};
        if(capacity_summary(a,summary))return;
        list.h-=145;
    }
    if(!n){
        industry_empty(a,list,a->panel==PACK&&!a->tab&&!*a->search?
            "Your pack is empty. Drill into the ground to collect materials.":
            "No matches. Try a different search or filter.");
        industry_empty(a,detail,build?"Select a building.":"Select a material or part.");
        return;
    }
    int pos=0;
    while(pos<n&&ids[pos]!=selected)pos++;
    if(pos==n){
        pos=0;selected=ids[0];
        a->detail=selected;
        a->sub=a->filter=0;p->until=0;
    }
    Grid gridview=industry_grid(a,list,n,cols,build?94:78,&a->scroll,enter?pos:-1);
    for(int i=gridview.first;i<gridview.last;i++){
        int id=ids[i];
        Rect r=industry_slot(gridview,i);
        if(build)building_card(a,r,id);
        else item_card(a,r,id);
        if(a->panel==CLOSED)return;
    }
    selected=a->detail;
    if(build)construction(a,detail,selected);
    else item_detail(a,detail,selected);
}

// Transfer exactly the selected slot. A material can appear among both
// ingredients and products. A pull by material alone could take the wrong one.
static bool can_transfer(App *a,Building *b){
    if(unlocked(a->g,T_DRONES)||check_range(a,b->x+8,b->y+8))return true;
    industry_report(a,"Move closer or research drones for remote transfers.",GOLD);
    return false;
}

static void extract(App *a,Building *b,Stack *s,int n){
    if(!s->id||!can_transfer(a,b))return;
    Game *g=a->g;
    int before=inventory(g,s->id);
    gain(g,s->id,min_i(s->n,min_i(n,free_space(g,s->id))));
    int moved=inventory(g,s->id)-before;
    if(!moved){industry_report(a,"Storage full. Build another field crate.",GOLD);return;}
    s->n-=moved;
    if(!s->n){
        *s=(Stack){0};
        if(s==&b->cargo)b->progress=0;
    }
}

static void load_item(App *a,Building *b,Id id,int n){
    Game *g=a->g;
    if(!can_transfer(a,b)||!station_accepts(g,b,id))return;
    if(reserved(g,b)){industry_report(a,"Wait for the paid order or cancel in Queue.",GOLD);return;}
    if(!g->s.p.sandbox)n=min_i(n,inventory(g,id));
    if(!n){industry_report(a,"No stock. Find or craft this item first.",GOLD);return;}
    int moved=stock_add(b,id,n);
    if(!moved){industry_report(a,"No room in the input slots.",GOLD);return;}
    if(!g->s.p.sandbox)g->s.p.amount[id]-=moved;
    a->industry->until=0;
}

static void bin_card(App *a,Rect r,Building *b,Stack *s,bool output){
    Canvas *c=&a->screen;
    if(!s->id){
        panel_box(c,r,output?0x122834:UI_BG,output?0x265059:0x263749);
        center(c,r,MONO,16,DIM,"-");
        return;
    }
    bool pressed=industry_tile(a,r,false);
    if(output)box(c,r.x+2,r.y+3,2,r.h-6,CYAN);
    int y=r.y+r.h/2;
    int size=min_i(38,r.h-5);
    icon(c,s->id,r.x+7,y-size/2,size);
    char s_qty[16];snprintf(s_qty,sizeof s_qty,"%d",s->n);
    right_text(c,r.x+r.w-8,y-10,MONO,18,output?CYAN:WHITE,s_qty);
    if(over(a,r))tip(a,name_of(s->id),"%d / %d. Click to take one. Shift-click for the stack.",s->n,BATCH);
    if(pressed)extract(a,b,s,a->in.shift?BATCH:1);
}

static void storage(App *a,Rect r,Building *b){
    bool lane=b->kind==B_BELT||b->kind==B_LIFT||b->kind==B_PIPE||b->kind==B_SPLITTER||b->kind==B_SORTER;
    Canvas *c=&a->screen;
    bool proc=processor(b->kind);
    int bottom=r.y+r.h;
    text(c,r.x,r.y,BOLD,15,MUTED,proc?"INPUT SLOTS":lane?"IN TRANSIT":"LOCAL STORAGE");
    right_text(c,r.x+r.w,r.y,BOLD,15,MUTED,"CLICK TO TAKE   /   SHIFT FOR STACK");
    int h=(r.h-94)/3;
    for(int i=0;i<(lane?2:STOCK);i++){
        bool out=proc&&i>=STATION_INPUTS_END;
        int y=r.y+25+i/4*h+(out?23:0);
        if(i==STATION_INPUTS_END&&out){
            text(c,r.x,y-21,BOLD,15,CYAN,"OUTPUT");
            // Name finished items. A pile of unfamiliar icons is a poor
            // signal that the product and its byproduct are both ready.
            char list[256]="";
            for(int j=STATION_INPUTS_END;j<STOCK;j++){
                Stack bin=b->slots[j];
                if(!bin.n)continue;
                size_t len=strlen(list);
                snprintf(list+len,sizeof list-len,"%s%d %s",len?"   +   ":"",bin.n,name_of(bin.id));
            }
            fit(c,r.x+79,y-21,r.w-82,REG,15,WHITE,list);
        }
        Rect cell={r.x+(i%4)*r.w/4,y,r.w/4-4,h-5};
        Stack *s=lane?i?b->slots:&b->cargo:&b->slots[i];
        bin_card(a,cell,b,s,out);
        if(lane)center(c,(Rect){cell.x,y+h,cell.w,22},BOLD,15,MUTED,i?"Waiting":"Moving");
    }
    if(lane)wrap(c,r.x,r.y+h+62,r.w,REG,18,MUTED,machines[b->kind].help);
    int w=(r.w-8)/2;
    if(proc&&action(a,(Rect){r.x,bottom-36,w,36},"Take output",CYAN,station_ready(b))){
        int moved;
        const char *why=station_collect(a->g,b,&moved);
        char note[88];
        snprintf(note,sizeof note,"Collected %d %s. Inputs kept in place.",moved,moved==1?"item":"items");
        industry_report(a,why?why:note,why?GOLD:CYAN);
    }
    if(proc&&over(a,(Rect){r.x,bottom-36,w,36}))
        tip(a,"Take output","You can also Shift-click the machine in the world to collect finished products.");
    if(button(a,(Rect){r.x+(proc?w+8:0),bottom-36,proc?w:r.w,36},"Take all",WHITE,false)){
        for(int i=0;i<STOCK;i++)extract(a,b,b->slots+i,BATCH);
        extract(a,b,&b->cargo,BATCH);
    }
}

static int station_job(Game *g,Building *b){
    for(int i=0;i<g->s.job_count;i++)if(g->s.jobs[i].station==b-g->s.buildings)return i;
    return -1;
}

static void array_status(App *a,Rect r,Building *b,SolarScan sky){
    Canvas *c=&a->screen;Game *g=a->g;
    int gap=5,w=(r.w-3*gap)/4;
    int y=r.y,bottom=y+r.h;
    char s[144];
    text(c,r.x,y,BOLD,15,MUTED,"SOLAR STRIPS");
    snprintf(s,sizeof s,"%d / 4 clear",sky.clear);
    right_text(c,r.x+r.w,y,MONO,15,sky.clear==4?GREEN:GOLD,s);
    int h=bound(r.h-165,64,104);
    for(int i=0;i<4;i++){
        int x=r.x+i*(w+gap);
        Rect ray={x,y+26,w,h};
        Id id=sky.shade[i];
        Color col=id?GOLD:CYAN;
        panel_box(c,ray,id?0x302b29:UI_SHEET,id?0x79553d:0x295760);
        int mid=x+w/2,cy=ray.y+(h-23)/2;
        if(id)icon(c,id,mid-14,cy-14,28);
        else{
            for(int j=-1;j<=1;j++){
                line(c,mid+9*j-4,cy-11,mid+9*j+2,cy+10,col);
                box(c,mid+9*j+1,cy+8,3,3,WHITE);
            }
        }
        center(c,(Rect){x,ray.y+h-25,w,19},BOLD,15,col,id?"Blocked":"Clear");
        if(over(a,ray)){
            if(id)tip(a,name_of(id),"Shade at X %lld, Y %lld. Clear the cells above this strip.",(long long)b->x+2+4*i,(long long)b->y-sky.height[i]);
            else tip(a,"Clear path","This part of the panel can collect sunlight.");
        }
    }
    int need=solar_glass(&g->w,b);
    int held=inventory(g,M_GLASS);
    bool enough=g->s.p.sandbox||held>=need;
    const char *help=b->y>64?"Move this array to the surface. It is too deep to collect light.":
        !need?"Glass fitted. Clear thick pools and solids to restore full output.":
        "One layer of glass protects the panel under up to three cells of rain or acid.";
    wrap(c,r.x,y+h+39,r.w,REG,17,MUTED,help);
    int half=(r.w-8)/2;
    Rect glass={r.x,bottom-38,half,38},install={glass.x+half+8,bottom-38,r.w-8-half,38};
    snprintf(s,sizeof s,"%d glass stored",held);
    if(button(a,glass,g->s.p.sandbox?"Glass":s,BLUE,false)){pick_item(a,M_GLASS);return;}
    if(need)snprintf(s,sizeof s,"Fit cover   /   %d glass",need);
    else snprintf(s,sizeof s,"Cover fitted");
    if(action(a,install,s,GOLD,need&&enough&&b->y<=64)){
        const char *why=cover_array(g,b,need);
        industry_report(a,why?why:"Glass fitted. Shallow rain can no longer stop this array.",why?GOLD:GREEN);
    }
    if(over(a,install))tip(a,"Glass cover","%s",need?"Adds glass pixels directly to the panel. A drill can recover them. Move close to install.":"The glass is part of the terrain. Drilling it leaves the array exposed.");
}
static void station_status(App *a,Rect r,Building *b){
    Game *g=a->g;
    Canvas *c=&a->screen;
    int k=b->kind;
    char s[160];
    int job=station_job(g,b);
    int current=processor(k)?(b->recipe>=0?b->recipe:b->counter-1):-1;
    int done=b->progress,ticks=b->target;
    if(job>=0){
        Job *j=g->s.jobs+job;
        current=j->steps[j->step].recipe;
        ticks=batch_ticks(g,b,current,j->count);
        done=ticks-j->ticks;
    }
    int status=b->disabled?PAUSED:b->status;
    Color tint=status==WORKING?CYAN:status==IDLE?MUTED:GOLD;
    art(a,k,r.x,r.y,67,b->dir,b->level,status==WORKING);
    snprintf(s,sizeof s,"%s  #%d",machines[k].name,a->selected+1);
    fit(c,r.x+80,r.y,r.w-80,BOLD,26,WHITE,s);
    snprintf(s,sizeof s,"%s    /    %dx    /    %llu made",status_name[status],1<<b->level,(unsigned long long)b->made);
    if(k==B_ELEVATOR){
        done=g->s.p.sandbox?LIFT_CHARGE:b->progress;ticks=LIFT_CHARGE;
        bool on=lift_linked(g,(int)(b-g->s.buildings));
        tint=on?CYAN:GOLD;
        snprintf(s,sizeof s,"%s    /    %d%% charged    /    %dx",on?(done==ticks?"Ready":"Charging"):b->disabled?"Paused":"No link",done*100/ticks,1<<b->level);
    }
    if((status==NO_INPUT||status==IDLE)&&station_ready(b)){
        tint=CYAN;
        snprintf(s,sizeof s,"Output ready    /    %dx    /    %llu made",1<<b->level,(unsigned long long)b->made);
    }
    if(b->recipe==STATION_DISPATCH&&job<0&&status==IDLE)
        snprintf(s,sizeof s,"Linked   /   %dx   /   %llu made",1<<b->level,(unsigned long long)b->made);
    if(k==B_COMPUTER){
        bool running=g->s.p.studies.managed&&studies_computer(g)==b-g->s.buildings;
        if(running){
            ticks=research_cost(g,g->s.p.research);
            done=ticks-g->s.p.research_left;
        }
        snprintf(s,sizeof s,"%s    /    %.2fx    /    %d W",running?"Studying":b->disabled?"Paused":
            !b->fraction?"No power":"Online",b->fraction*(2<<b->level)*.01,watts_used(b));
    }
    SolarScan sky={0};
    if(k==B_SOLAR){
        sky=solar_scan(&g->w,b);
        int output=status==PAUSED?0:solar_output(b,solar_light(g),b->counter-1);
        snprintf(s,sizeof s,"%s   /   %dx   /   %d W",solar_condition(g,b),1<<b->level,output);
    }
    fit(c,r.x+80,r.y+36,r.w-80,BOLD,17,tint,s);
    if(current>=0&&current<recipe_count){
        const char *mode=job>=0?"Paid order":b->recipe<0?"From inputs":"Local recipe";
        if(ticks&&status==WORKING)
            snprintf(s,sizeof s,"%s   /   %s   /   %.1f s left",mode,name_of(recipes[current].out.id),
                max_i(0,ticks-done)/30.*100/max_i(1,b->fraction));
        else snprintf(s,sizeof s,"%s   /   %s",mode,name_of(recipes[current].out.id));
    }else if(b->recipe==STATION_DISPATCH)snprintf(s,sizeof s,"Dispatch linked   /   Waiting for a paid order");
    else if(processor(k))snprintf(s,sizeof s,"Choose a recipe or feed ingredients by belt");
    else snprintf(s,sizeof s,"%s",machines[k].help);
    if(k==B_COMPUTER)snprintf(s,sizeof s,"%s",g->s.p.sandbox?"All technologies are available in Sandbox.":studies_status(g));
    if(k==B_ELEVATOR)snprintf(s,sizeof s,"Link two lifts on powered depot grids to travel.");
    if(k==B_SOLAR&&b->y<=64){
        for(int i=0;i<SOLAR_STRIPS;i++)if(sky.shade[i]){
            snprintf(s,sizeof s,"%s blocks strip %d, %d cell%s above the panel.",name_of(sky.shade[i]),i+1,sky.height[i],sky.height[i]==1?"":"s");break;
        }
    }
    fit(c,r.x,r.y+77,r.w,REG,18,WHITE,s);
    bar(c,(Rect){r.x,r.y+103,r.w,5},k==B_SOLAR?sky.clear/4.f:ticks?(float)done/ticks:0,CYAN);
    if(k>=B_KILN_ROOM&&k<=B_PLASMA_ROOM){
        int temp=0,ok=room_check(g,b,&temp);
        Id wall=k==B_KILN_ROOM?M_BRICK:k==B_BLAST_ROOM?M_FIREBRICK:M_CERAMIC;
        if(ok==1)snprintf(s,sizeof s,"Room sealed   /   %d C",temp);
        else snprintf(s,sizeof s,"%s   /   Enclose the front with %s",ok<0?"Wrong wall":"Open room",name_of(wall));
        tint=ok==1?CYAN:GOLD;
    }else if(b->network>0&&b->network<=g->network_count){
        Network *net=&g->networks[b->network];
        snprintf(s,sizeof s,"Grid %d    /    %d W generated    /    %d W load    /    %d%%",b->network,net->generated,net->demand,net->percent);
        tint=net->percent==100?CYAN:GOLD;
    }else{
        snprintf(s,sizeof s,"Filter    /    %s",b->filter?name_of(b->filter):"None");
        tint=MUTED;
    }
    fit(c,r.x,r.y+115,r.w,REG,17,tint,s);
    const char *directions[]={"Right","Down","Left","Up"};
    int w=(r.w-12)/3,y=r.y+145;
    if(button(a,(Rect){r.x,y,w,35},b->disabled?"Resume":"Pause",GOLD,b->disabled)){
        b->disabled=!b->disabled;g->power_dirty=true;
    }
    snprintf(s,sizeof s,"Rotate  /  %s",directions[b->dir]);
    if(button(a,(Rect){r.x+w+6,y,w,35},k==B_ELEVATOR?"Lifts":k==B_COMPUTER?"Program":k==B_SOLAR?"View roof":s,WHITE,false)){
        if(k==B_COMPUTER){study_view(a,0);return;}
        if(k==B_ELEVATOR){lift_view(a,(int)(b-g->s.buildings));return;}
        if(k==B_SOLAR){
            focus_camera(a,b->x+8,b->y-12);select_tool(a,DRILL,0);open_panel(a,CLOSED);return;
        }
        b->dir=(b->dir+1)&3;g->power_dirty=true;
    }
    Rect upgrade={r.x+2*w+12,y,w,35};
    if(over(a,upgrade)&&b->level<3)tip(a,"Upgrade","%d metal plates and %s required. Increases speed and power draw.",2*(1+b->level),ages[1+2*b->level]);
    if(b->level>=3)action(a,upgrade,"Max level",CYAN,false);
    else{
        snprintf(s,sizeof s,"Upgrade  %dx",2<<b->level);
        if(button(a,upgrade,s,CYAN,false)&&!upgrade_machine(g,b)){
            snprintf(s,sizeof s,"Needs %d metal plates and %s.",2*(1+b->level),ages[1+2*b->level]);
            industry_report(a,s,GOLD);
        }
    }
    Rect content={r.x,r.y+197,r.w,r.h-197};
    if(k==B_ELEVATOR){
        int from=(int)(b-g->s.buildings);
        text(c,content.x,content.y,BOLD,16,GOLD,"ORBITAL LINK");
        snprintf(s,sizeof s,"Station %d   /   %d W draw   /   +%d W Starport limit",from+1,watts_used(b),lift_capacity(b));
        fit(c,content.x,content.y+28,content.w,REG,18,WHITE,s);
        const char *why=!lift_linked(g,from)?"Connect this lift to a powered construction depot on the same grid.":
            !lift_in_range(g,from)?"Move within 112 cells of the station to board.":
            g->s.p.sandbox?"Select any other built lift to ride in Sandbox.":"Each trip uses all the charge at both stations. More power and higher grades shorten the wait.";
        wrap(c,content.x,content.y+61,content.w,REG,18,MUTED,why);
        if(button(a,(Rect){content.x,content.y+content.h-38,content.w,38},"Choose destination",CYAN,false))
            lift_view(a,from);
    }
    else if(k==B_COMPUTER){
        Progress *p=&g->s.p;
        int t=studies_next(g);
        text(c,content.x,content.y,BOLD,16,GOLD,"RESEARCH PROGRAM");
        fit(c,content.x,content.y+28,content.w,BOLD,20,WHITE,t?techs[t].name:"Choose a goal");
        const char *info=p->sandbox?"Every technology is already available.":
            p->studies.running?"The fastest powered mainframe runs one study at a time. Stop the program to finish the current study by hand.":
            "Pair with a research bench. Choose a technology, the studies for a Hub delivery or an entire age.";
        wrap(c,content.x,content.y+64,content.w,REG,18,MUTED,info);
        if(!p->sandbox&&button(a,(Rect){content.x,content.y+content.h-38,content.w,38},t?"View program":"Choose research",CYAN,false))
            study_view(a,0);
    }
    else if(k==B_SOLAR)array_status(a,content,b,sky);
    else storage(a,content,b);
}

// The displayed batch count is a target for this station's input bins.
// A second click during processing cannot silently double the order.
static void batch_dock(App *a,Rect r,Building *b){
    Canvas *c=&a->screen;
    Game *g=a->g;
    int x=r.x,y=r.y,w=r.w;
    box(c,x,y,w,1,UI_EDGE);
    if(a->station_hint&&a->station_hint!=b->recipe+1&&b->recipe!=STATION_DISPATCH){
        int ri=a->station_hint-1;
        Recipe *q=recipes+ri;
        icon(c,q->out.id,x+3,y+21,54);
        fit(c,x+68,y+15,w-78,BOLD,19,CYAN,name_of(q->out.id));
        char inputs[192];
        industry_recipe_inputs(q,inputs,sizeof inputs);
        fit(c,x+68,y+42,w-78,REG,17,WHITE,inputs);
        fit(c,x+3,y+86,w-6,BOLD,17,GOLD,"Select the outlined recipe above to use this machine.");
        return;
    }
    if(b->recipe==STATION_DISPATCH){
        machine_art(c,b->kind,x+3,y+23,62,b->dir,b->level,a->time,false,0);
        text(c,x+79,y+15,BOLD,18,CYAN,"Linked to Dispatch");
        if(button(a,(Rect){x+w-151,y+9,151,32},"Stock targets  >",CYAN,false))open_panel(a,DISPATCHER);
        fit(c,x+79,y+48,w-83,REG,17,WHITE,"Paid orders use your pack. Belts are off.");
        fit(c,x+79,y+76,w-83,REG,17,MUTED,"Pick a recipe for a target. From inputs unlinks.");
        return;
    }
    if(b->recipe<0){
        machine_art(c,b->kind,x+3,y+23,62,b->dir,b->level,a->time,false,0);
        text(c,x+79,y+18,BOLD,18,CYAN,"Belt feed");
        fit(c,x+79,y+45,w-83,REG,17,WHITE,"Supplied ingredients determine the recipe.");
        fit(c,x+79,y+71,w-83,REG,17,MUTED,"Choose a recipe above to load a batch by hand.");
        return;
    }
    Recipe *q=recipes+b->recipe;
    int dy=y+76;
    int step=a->in.shift?10:1;
    if(button(a,(Rect){x,dy,32,39},"-",WHITE,false))a->qty-=step;
    if(button(a,(Rect){x+83,dy,32,39},"+",WHITE,false))a->qty+=step;
    if(button(a,(Rect){x+120,dy,38,39},"1",WHITE,false))a->qty=1;
    Rect limit={x+163,dy,55,39};
    if(button(a,limit,"Max",WHITE,false))a->qty=station_limit(g,b);
    if(over(a,limit))tip(a,"Max","Load as many batches as your pack, input slots and output slots allow.");
    a->qty=bound(a->qty,1,BATCH);
    char str[152];
    snprintf(str,sizeof str,"%d",a->qty);
    center(c,(Rect){x+32,dy,51,39},MONO,16,GOLD,str);
    StationLoad bill;
    const char *why=station_load(g,b,a->qty,&bill,false);
    Rect pay={x+227,dy,w-227,39};
    snprintf(str,sizeof str,"Load %s%d %s",a->qty>1?"to ":"",a->qty,a->qty==1?"batch":"batches");
    if(why)snprintf(str,sizeof str,"%s",bill.missing?"Missing inputs":bill.loaded>=a->qty?"Loaded":"Cannot load");
    if(action(a,pay,str,GOLD,!why)){
        why=station_load(g,b,a->qty,&bill,true);
        if(why)industry_report(a,why,GOLD);
        else{
            snprintf(str,sizeof str,"Loaded %s. Collect the output here or use a belt.",machines[b->kind].name);
            industry_report(a,str,CYAN);
            if(!a->headless)chime(g,SND_CRAFT);
        }
    }
    if(over(a,pay))tip(a,"Load from pack","%s",why?why:"Moves only the missing inputs. This machine will run when powered.");
    int mid=y+35;
    icon(c,q->out.id,x,mid-21,43);
    snprintf(str,sizeof str,"%d x %s",q->out.n*a->qty,name_of(q->out.id));
    if(q->by.n)snprintf(str+strlen(str),sizeof str-strlen(str),"  +  %d %s",q->by.n*a->qty,name_of(q->by.id));
    fit(c,x+51,y+10,w-55,BOLD,18,WHITE,str);
    if(why&&bill.missing){
        int need=0;
        for(int i=0;i<bill.count;i++)if(bill.need[i].id==bill.missing)need=bill.need[i].n-inventory(g,bill.missing);
        snprintf(str,sizeof str,"%s%d more %s   >",station_ready(b)?"Next load needs ":"Need ",need,name_of(bill.missing));
        Rect shortage={x+48,y+33,w-52,35};
        if(over(a,shortage))tip(a,name_of(bill.missing),"See sources, recipes and deposits.");
        if(click(a,shortage)){industry_browse(a,PACK,bill.missing,1);return;}
    }
    else if(bill.loaded>=a->qty)snprintf(str,sizeof str,"%d %s supplied",bill.loaded,bill.loaded==1?"batch":"batches");
    else if(why)snprintf(str,sizeof str,"%s",why);
    else snprintf(str,sizeof str,"From pack");
    fit(c,x+53,y+40,why?w-54:100,REG,16,why&&bill.loaded<a->qty?GOLD:CYAN,str);
    if(why)return;
    int pitch=(w-150)/max_i(1,bill.count);
    for(int i=0;i<bill.count;i++){
        Stack line=bill.need[i];
        int u=x+150+i*pitch;
        Rect slot={u,y+35,pitch-4,29};
        icon(c,line.id,u,y+36,26);
        snprintf(str,sizeof str,"%d",line.n);
        fit(c,u+29,y+41,pitch-29,MONO,15,CYAN,str);
        if(over(a,slot))tip(a,name_of(line.id),"Load %d from %d in the pack. Click for sources.",line.n,inventory(g,line.id));
        if(click(a,slot)){industry_browse(a,PACK,line.id,1);return;}
    }
}

static void station_recipe(App *a,Rect r,Building *b){
    Game *g=a->g;
    Canvas *c=&a->screen;
    int ids[MAX_RECIPES],n=0;
    bool locked=false,quick=false;
    // Keep products first when, for example, Glass is also an input to vials.
    for(int rank=0;rank<2;rank++)for(int i=0;i<recipe_count;i++){
        if(recipes[i].machine!=b->kind)continue;
        if(industry_lock(g,i)){locked=true;continue;}
        bool direct=industry_recipe_match(i,a->search);
        if((!rank&&direct)||(rank&&!direct&&industry_input_match(i,a->search)))ids[n++]=i;
    }
    int next=b->recipe;
    Rect dock={r.x,r.y+r.h-119,r.w,119};
    r.h-=128;
    Rect automatic={r.x,r.y,126,36};
    if(button(a,automatic,"From inputs",GOLD,b->recipe==STATION_INPUTS))next=STATION_INPUTS;
    if(over(a,automatic))tip(a,"From inputs","Use the local bins or a belt to supply ingredients. Dispatch cannot operate this machine.");
    int off=138;
    if(order_limit(g)){
        Rect link={r.x+132,r.y,106,36};
        if(button(a,link,"Dispatch",CYAN,b->recipe==STATION_DISPATCH))next=STATION_DISPATCH;
        if(over(a,link))tip(a,"Link this machine","Allow paid orders to use your pack. Empty the slots and clear the filter first. This turns off belt input.");
        off=249;
    }
    fit(c,r.x+off,r.y+8,r.w-off-3,REG,18,WHITE,b->recipe==STATION_DISPATCH?"Orders only":
        b->recipe==STATION_INPUTS?"Belt or manual feed":name_of(recipes[b->recipe].out.id));
    r.y+=45;r.h-=45;
    if(!n)industry_empty(a,r,locked?"No matching unlocked recipes.":"No matching recipes.");
    int reveal=-1;
    int highlight=a->station_hint?a->station_hint:b->recipe+1;
    if(highlight&&a->focus!=highlight){
        for(int i=0;i<n;i++)if(ids[i]==highlight-1)reveal=i;
        a->focus=highlight;
    }
    Grid list=industry_grid(a,r,n,1,58,&a->scroll,reveal);
    for(int i=list.first;i<list.last;i++){
        int ri=ids[i];
        Recipe *q=&recipes[ri];
        Rect row=industry_slot(list,i);
        if(industry_tile(a,row,ri==b->recipe)){
            if(b->recipe==STATION_DISPATCH){
                int target=inventory(g,q->out.id)+max_i(1,a->qty)*q->out.n;
                for(int j=0;j<g->s.p.order_count;j++){
                    const Order *o=g->s.p.orders+j;
                    if(recipes[o->recipe].out.id==q->out.id)target=o->target;
                }
                pick_order(a,ri,min_i(target,storage_capacity(g,q->out.id)));
                return;
            }
            next=ri;
            quick=a->in.shift_click;
            if(ri==b->recipe)a->station_hint=0;
        }
        if(a->station_hint==ri+1&&ri!=b->recipe)border(c,row.x,row.y,row.w,row.h,CYAN);
        int y=row.y+row.h/2;
        icon(c,q->out.id,row.x+8,y-19,38);
        char head[96],inputs[192]="";
        snprintf(head,sizeof head,"%d x %s",q->out.n,name_of(q->out.id));
        if(q->by.n)snprintf(head+strlen(head),sizeof head-strlen(head),"  +  %d %s",q->by.n,name_of(q->by.id));
        fit(c,row.x+56,y-23,row.w-145,BOLD,18,ri==b->recipe?GOLD:WHITE,head);
        if(b->recipe==STATION_DISPATCH)snprintf(head,sizeof head,"Target >");
        else snprintf(head,sizeof head,"%.1f s",recipe_ticks(g,b,ri)/30.);
        right_text(c,row.x+row.w-10,y-22,MONO,15,CYAN,head);
        industry_recipe_inputs(q,inputs,sizeof inputs);
        fit(c,row.x+56,y+3,row.w-66,REG,16,MUTED,inputs);
        if(over(a,row))tip(a,name_of(q->out.id),b->recipe==STATION_DISPATCH?
            "%s. Review a stock target. Only confirming it in Dispatch starts orders.":
            "%s. Click to select. Shift-click to load one more batch here.",inputs);
    }
    if(next!=b->recipe||quick){
        const char *why=station_set(g,b,next,quick);
        if(why)industry_report(a,why,GOLD);
        else{
            if(quick||next+1!=a->station_hint)a->qty=1;
            a->station_hint=0;a->focus=max_i(0,next+1);
            a->industry->until=0;
            if(quick){
                industry_report(a,"One batch loaded here. Take the output when ready.",CYAN);
                if(!a->headless)chime(g,SND_CRAFT);
            }
        }
    }
    batch_dock(a,dock,b);
}

static void station_items(App *a,Rect r,Building *b,bool filter){
    Canvas *c=&a->screen;
    Game *g=a->g;
    int ids[ITEM_COUNT],n=0;
    bool fixed=!filter&&processor(b->kind)&&b->recipe>=0;
    if(filter){
        if(button(a,(Rect){r.x,r.y,114,35},"Clear filter",WHITE,false))b->filter=0;
        char s[96];snprintf(s,sizeof s,"Filter   /   %s",b->filter?name_of(b->filter):"None");
        fit(c,r.x+127,r.y+7,r.w-130,BOLD,18,b->filter?GOLD:MUTED,s);
    }else{
        const char *amounts[]={"1","10","64","Stack","Batch"};
        text(c,r.x,r.y+9,BOLD,15,MUTED,"LOAD AMOUNT");
        int choices=fixed?5:4;
        a->sub=tabs(a,(Rect){r.x+120,r.y,r.w-120,35},amounts,choices,bound(a->sub,0,choices-1));
        if(fixed&&over(a,(Rect){r.x+r.w-(r.w-120)/5,r.y,(r.w-120)/5,35}))
            tip(a,"One batch","Click each ingredient to load just the amount still needed for one batch.");
    }
    r.y+=45;r.h-=45;
    // Prefer available items, retaining zero-count entries to show what fits.
    for(int pass=0;pass<(filter||g->s.p.sandbox?1:2);pass++){
        for(int i=1;i<ITEM_COUNT;i++){
            if(i==M_FRAME||!matches(name_of(i),a->search))continue;
            if(!filter){
                if(!g->s.p.sandbox&&pass!=(!inventory(g,i)))continue;
                if(!station_accepts(g,b,i))continue;
            }
            ids[n++]=i;
        }
    }
    if(!n){
        industry_empty(a,r,*a->search?"No matching items.":b->filter?"No inputs match. Try clearing the filter.":"This device takes no manual input.");
        return;
    }
    Grid list=industry_grid(a,r,n,2,56,&a->scroll,-1);
    for(int i=list.first;i<list.last;i++){
        Id id=ids[i];
        Rect row=industry_slot(list,i);
        bool on=filter&&b->filter==id;
        bool pressed=industry_tile(a,row,on);
        int y=row.y+row.h/2,stock=inventory(g,id);
        icon(c,id,row.x+8,y-16,32);
        fit(c,row.x+48,y-19,row.w-54,BOLD,17,on?GOLD:WHITE,name_of(id));
        char s[72];
        int need=fixed?station_shortfall(b,id):0;
        if(g->s.p.sandbox&&!filter)snprintf(s,sizeof s,"Unlimited");
        else snprintf(s,sizeof s,"%d stored",stock);
        if(fixed){
            size_t used=strlen(s);
            if(need)snprintf(s+used,sizeof s-used,"  /  Need %d",need);
            else snprintf(s+used,sizeof s-used,"  /  Loaded");
        }
        fit(c,row.x+48,y+2,row.w-54,REG,16,stock||g->s.p.sandbox?CYAN:MUTED,s);
        if(over(a,row))tip(a,name_of(id),"%s",filter?"Click to filter by this item.":!stock&&!g->s.p.sandbox?
            "Click to find sources.":a->sub==4?"Load the amount missing for one batch.":"Click to load. Shift-click for a full stack.");
        if(pressed){
            if(filter)b->filter=on?0:id;
            else if(!stock&&!g->s.p.sandbox){industry_browse(a,PACK,id,1);return;}
            else{
                const int amounts[]={1,10,64,BATCH};
                int qty=a->in.shift_click?BATCH:a->sub==4?need:amounts[a->sub];
                if(qty)load_item(a,b,id,qty);
                else industry_report(a,"This ingredient is loaded for the next batch.",CYAN);
            }
        }
    }
}

static void overview(App *a,Rect r,Building *b){
    Canvas *c=&a->screen;
    Game *g=a->g;
    int k=b->kind;
    int y=r.y;
    text(c,r.x,y,BOLD,16,GOLD,"OPERATION");
    y+=26+wrap(c,r.x,y+26,r.w,REG,19,WHITE,machines[k].help)+16;
    int job=station_job(g,b);
    char signal[168];
    if(k==B_SENSOR||k==B_SWITCH){
        int back=b->dir^2;
        Pos u=b->x+8+dx[back]*(dx[back]<0?9:8),v=b->y+8+dy[back]*(dy[back]<0?9:8);
        snprintf(signal,sizeof signal,"%s. Connect trace wire at %lld, %lld. %s",b->signal?"Signal high":"Signal low",
                 (long long)u,(long long)v,k==B_SWITCH?"One pulse keeps the switch on for 20 ticks.":"Use Z to route pulses through a gate.");
    }
    const char *details=job>=0?"A queued order is using this station. It draws from your pack and returns products there.":
        b->recipe==STATION_DISPATCH?"This station accepts paid orders from Dispatch. Select From inputs to use local stock or feed it by belt.":
        k==B_COMPUTER?"The mainframe pays for each study at the start. Auto craft needs linked processors, a steam assembler and shipping fuel.":
        k==B_ELEVATOR?"Use Survey to ride between charged stations. Extra capacity lets depots draw more power to load and build ships.":
        k>=B_KILN_ROOM&&k<=B_PLASMA_ROOM?"Use the controller as one wall. Enclose 4 to 1024 cells at its front face. Keep every wall within 32 cells.":
        processor(k)?"Shift-click a recipe to load a batch. Choose From inputs to use ingredients from a belt. Take output leaves inputs in place.":
        k==B_DRILL?"Each unit of steam mines eight cells. An upgraded bore with electric power can also run without steam.":
        k==B_SENSOR||k==B_SWITCH?signal:
        k==B_CRATE?"Each field crate adds 256 units of base capacity per item, in addition to its local slots.":
        k==B_SOLAR?"Each clear strip supplies a quarter of the panel output. Connect a turbine and feed it steam for night power.":
        k==B_SUPPLY?"Set a filter to select the item. Put a belt or receiving machine in front of the terminal.":
        k==B_WARP?"The filter selects both the channel and the item sent. Clear it to send any cargo to an unfiltered gate.":
        k==B_DEPOT?"Each depot adds 1024 base storage per item. Empty incoming cargo into your pack automatically.":
        "Use the arrow on the machine to check which way it faces.";
    y+=wrap(c,r.x,y,r.w,REG,18,MUTED,details)+16;
    char s[144];
    snprintf(s,sizeof s,"Location    /    %lld, %lld",(long long)b->x,(long long)b->y);
    fit(c,r.x,y,r.w,REG,18,WHITE,s);y+=26;
    if(k==B_ELEVATOR)snprintf(s,sizeof s,"Full charge   /   %.1f seconds at full power",12./(1<<b->level));
    else if(k==B_COMPUTER)snprintf(s,sizeof s,"Research speed    /    %dx at full power",2<<b->level);
    else if(k==B_SOLAR)snprintf(s,sizeof s,"Light including orbital mirrors    /    %.0f%%",solar_light(g)*100);
    else snprintf(s,sizeof s,"Filter    /    %s",b->filter?name_of(b->filter):"None");
    fit(c,r.x,y,r.w,REG,18,WHITE,s);y+=33;
    text(c,r.x,y,BOLD,16,GOLD,"POWER");y+=25;
    if(b->network>0&&b->network<=g->network_count){
        Network *net=&g->networks[b->network];
        snprintf(s,sizeof s,"Network %d    /    %d W supply    /    %d W demand",b->network,net->generated,net->demand);
        fit(c,r.x,y,r.w,REG,18,WHITE,s);y+=27;
        snprintf(s,sizeof s,"%d W draw    /    %d%% supplied    /    Bank %d of %d",watts_used(b),b->fraction,net->battery,net->capacity);
        if(k==B_SOLAR)snprintf(s,sizeof s,"%d%% grid demand met    /    Bank %d of %d",net->percent,net->battery,net->capacity);
        fit(c,r.x,y,r.w,REG,17,net->percent<100?GOLD:CYAN,s);y+=26;
        bar(c,(Rect){r.x,y,r.w,5},net->percent/100.f,net->percent==100?CYAN:GOLD);
    }else text(c,r.x,y,REG,18,MUTED,machines[k].watts?"Disconnected from grid":"No grid power needed");
    bool bore=k==B_DRILL&&!g->s.p.sandbox;
    int wide=bore||b->network?r.w-158:r.w;
    if(button(a,(Rect){r.x,r.y+r.h-38,wide,38},"Building costs and recipes",BLUE,false)){
        industry_browse(a,CONSTRUCT,k,1);return;
    }
    if(bore){
        if(button(a,(Rect){r.x+r.w-150,r.y+r.h-38,150,38},"Steam bores",GOLD,false)){
            bore_view(a,b->filter);
            a->sub=1;a->detail=(int)(b-g->s.buildings);
        }
    }else if(b->network&&button(a,(Rect){r.x+r.w-150,r.y+r.h-38,150,38},"Forecast",CYAN,false)){
        grid_view(a,(int)(b-g->s.buildings));
    }
}

static void planned_station(App *a,Rect r,Building *b){
    Canvas *c=&a->screen;
    Game *g=a->g;
    bool cutting=excavating(b),remote=unlocked(g,T_DRONES);
    bool near=check_range(a,b->x+8,b->y+8);
    Id shortage;
    const char *why=plan_status(g,b,&shortage);
    int x=r.x+18,w=r.w-36,y=r.y+(r.h-404)/2;
    char s[160];
    snprintf(s,sizeof s,"%s    /    %lld, %lld",cutting?"Automatic excavation":"Planned building",
             (long long)b->x,(long long)b->y);
    center(c,(Rect){x,y,w,25},BOLD,18,BLUE,s);
    art(a,b->kind,x+w/2-50,y+40,100,b->dir,0,false);
    center(c,(Rect){x,y+155,w,32},BOLD,24,why?GOLD:CYAN,why?why:cutting?"Excavation queued":"Site clear");
    y+=201;
    if(cutting){
        snprintf(s,sizeof s,"%d awaiting clearance    /    %d sites per cell pack",g->excavations,excavation_batch(g));
        fit(c,x,y,w,BOLD,17,CYAN,s);y+=31;
        if(shortage){
            snprintf(s,sizeof s,"Open pack    /    %s",name_of(shortage));
            if(button(a,(Rect){x,y,w,36},s,GOLD,false))pick_item(a,shortage);
            y+=48;
        }
    }else if(why){
        const char *hold=order_clearance(g,b,false);
        if(!hold){
            snprintf(s,sizeof s,"One cell pack clears %d sites. %s",excavation_batch(g),
                     excavation_cost(g,1)?"This order needs one more pack above reserve.":"The current clearance budget covers this site.");
            wrap(c,x,y,w,REG,18,WHITE,s);
            if(action(a,(Rect){x,y+57,w,40},"Order excavation",GOLD,true))order_clearance(g,b,true);
        }else if(!unlocked(g,T_ROBOTICS)){
            wrap(c,x,y,w,REG,18,WHITE,"Research Servo control to let the crew excavate sites within your drill grade.");
            if(button(a,(Rect){x,y+57,w,40},"Research Servo control",BLUE,false))pick_tech(a,T_ROBOTICS);
        }else wrap(c,x,y,w,REG,18,WHITE,!remote&&!near?"Move closer to order excavation.":hold);
        wrap(c,x,y+115,w,REG,17,MUTED,"With a suitable drill, hold the left mouse button in open space just outside the plan and drag into it.");
    }
    if(cutting||!why)wrap(c,x,y,w,REG,18,MUTED,!remote&&!near?"Move closer to finish this plan.":
        cutting?"The crew uses cell packs above your reserve. It clears the site and installs the building together.":
        remote?"Construction starts automatically when all parts are in storage.":"Stay nearby with the required parts in storage.");
    int wanted=target_level(g,b);
    if(wanted)textf(c,x,r.y+r.h-25,BOLD,16,BLUE,"Planned speed   %dx     /     %d more plates",1<<wanted,wanted*(wanted+1));
}

void station_panel(App *a,Rect area){
    if(!a->industry)industry_reset(a);
    if(!a->industry)return;
    Game *g=a->g;
    if(a->selected<0||a->selected>=g->s.used||!g->s.buildings[a->selected].kind){
        industry_empty(a,area,"Station no longer available.");return;
    }
    Building *b=g->s.buildings+a->selected;
    int k=b->kind,w=(area.w-16)/2;
    Rect r={area.x+w+16,area.y,area.w-w-16,area.h};
    Rect left={area.x,area.y,w,area.h};
    panel_box(&a->screen,left,UI_DARK,UI_EDGE);
    left=(Rect){left.x+16,left.y+13,left.w-32,left.h-26};
    if(b->ghost){
        planned_station(a,left,b);
        if(a->panel==STATION)construction(a,(Rect){r.x+10,r.y+12,r.w-20,r.h-24},k);
        return;
    }
    station_status(a,left,b);
    if(a->panel!=STATION)return;
    bool recipes_here=false,load_here=false;
    for(int i=0;i<recipe_count;i++)if(recipes[i].machine==k){recipes_here=true;break;}
    for(int i=1;i<ITEM_COUNT;i++)if(station_accepts(g,b,i)){load_here=true;break;}
    // Keep Load visible even if an active filter temporarily rejects all items.
    if(!load_here&&b->filter){
        Building probe=*b;
        probe.filter=0;
        for(int i=1;i<ITEM_COUNT;i++)if(station_accepts(g,&probe,i)){load_here=true;break;}
    }
    const char *names[4];
    int n=0;
    if(recipes_here)names[n++]="Recipe";
    int load_tab=n;
    if(load_here)names[n++]="Load";
    int filter_tab=k==B_SOLAR||k==B_ELEVATOR||k==B_COMPUTER||b->recipe==STATION_DISPATCH?-1:n;
    if(filter_tab>=0)names[n++]="Filter";
    int overview_tab=n;
    names[n++]="Details";
    if(!a->industry->entered){
        a->industry->entered=true;
        if(!recipes_here&&!load_here&&k!=B_SUPPLY)a->tab=overview_tab;
    }
    int start=r.x;
    if(a->industry->count){
        if(button(a,(Rect){start,r.y,80,37},"< Back",GOLD,false)||
           (!a->editing&&key(a,SDL_SCANCODE_BACKSPACE))){back(a);return;}
        start+=87;
    }
    int tab=tabs(a,(Rect){start,r.y,r.w+r.x-start,37},names,n,bound(a->tab,0,n-1));
    if(tab!=a->tab){
        a->tab=tab;a->scroll=a->sub=a->focus=a->station_hint=0;a->search[0]=0;a->editing=false;
        a->industry->until=0;
    }
    int bottom=r.y+r.h;
    r.y+=52;r.h-=84;
    if(tab==overview_tab)overview(a,r,b);
    else{
        search_field(a,(Rect){r.x,r.y,r.w,36},tab<load_tab?"Find a product or ingredient":"Find material or part");
        if(strcmp(a->industry->query,a->search)){
            if(a->station_hint&&strcmp(name_of(recipes[a->station_hint-1].out.id),a->search))a->station_hint=0;
            snprintf(a->industry->query,sizeof a->industry->query,"%s",a->search);
            a->scroll=0;
        }
        r.y+=47;r.h-=47;
        if(recipes_here&&tab==0)station_recipe(a,r,b);
        else station_items(a,r,b,tab==filter_tab);
    }
    if(a->panel==STATION)industry_message(a,(Rect){r.x,bottom-22,r.w,20},
        tab==filter_tab?"Click an item to set or remove the filter.":
        tab==overview_tab?"":tab==load_tab?(b->recipe>=0&&processor(k)?
        "Batch fills the missing amount of each item you click.":"Click to load. Shift-click for a full stack."):
        b->recipe==STATION_DISPATCH?"Choose From inputs to use this machine by hand.":
        "Click to select. Shift-click to load one batch here.",MUTED);
}
