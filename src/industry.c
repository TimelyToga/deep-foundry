#include "app.h"
#include "solar.h"
#include "lift.h"
#include "studies.h"

// Browser history lives only as long as a panel is open. The snapshot contains
// selections, never game data. Returning to a recipe rechecks today's stock.
typedef struct {
    Panel panel;
    int tab,scroll,detail,sub,selected,filter,recipe,qty;
    char search[96];
} Visit;
typedef struct Industry {
    Visit history[32];
    int count;
    bool following,entered;
    char query[96];
    char message[144];
    Color color;
    double until;
} Industry;

void industry_destroy(App *a){free(a->industry);a->industry=NULL;}
void industry_reset(App *a){
    if(!a->industry)a->industry=calloc(1,sizeof(Industry));
    Industry *p=a->industry;
    if(!p)return;
    if(!p->following)p->count=0;
    p->entered=false;
    p->query[0]=0;
    p->until=0;
}

static void report(App *a,const char *message,Color color){
    Industry *p=a->industry;
    snprintf(p->message,sizeof p->message,"%s",message);
    p->color=color;
    p->until=a->time+4;
}

static void message(App *a,Rect r,const char *fallback,Color color){
    Industry *p=a->industry;
    bool show=p->until>a->time;
    fit(&a->screen,r.x,r.y,r.w,REG,17,show?p->color:color,show?p->message:fallback);
}

static void browse(App *a,Panel panel,int id,int qty){
    Industry *p=a->industry;
    if(p->count==COUNT(p->history)){
        --p->count;
        memmove(p->history,p->history+1,p->count*sizeof(Visit));
    }
    Visit *v=p->history+p->count++;
    *v=(Visit){a->panel,a->tab,a->scroll,a->detail,a->sub,a->selected,a->filter,a->recipe,a->qty,{0}};
    snprintf(v->search,sizeof v->search,"%s",a->search);
    p->following=true;
    open_panel(a,panel);
    p->following=false;
    if(panel==FABRICATE)a->recipe=id;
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
    a->recipe=v.recipe;a->qty=v.qty;
    snprintf(a->search,sizeof a->search,"%s",v.search);
    snprintf(p->query,sizeof p->query,"%s",v.search);
}

static int lock(Game *g,int ri){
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

static bool tile(App *a,Rect r,bool selected){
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

typedef struct {Rect r;int cols,rows,first,last;} Grid;
static Grid grid(App *a,Rect r,int count,int cols,int height,int *scroll,int reveal){
    int rows=max_i(1,r.h/height),n=(count+cols-1)/cols;
    if(reveal>=0)*scroll=(reveal/cols/rows)*rows;
    *scroll=bound(*scroll,0,max_i(0,n-rows));
    if(n>rows){
        scroll_bar(a,r,n,rows,scroll);
        r.w-=14;
    }
    return (Grid){r,cols,rows,*scroll*cols,min_i(count,(*scroll+rows)*cols)};
}
static Rect slot(Grid g,int i){
    int x=(i-g.first)%g.cols,y=(i-g.first)/g.cols;
    return (Rect){g.r.x+x*g.r.w/g.cols,g.r.y+y*g.r.h/g.rows,
        g.r.w/g.cols-5,g.r.h/g.rows-5};
}
static void empty(App *a,Rect r,const char *line){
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
        if(tile(a,cell,active))assign_shortcut(a,i,tool,id);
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
    if(tile(a,r,selected)){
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

static bool recipe_card(App *a,Rect r,int ri,bool selected,bool available){
    Recipe *recipe=&recipes[ri];
    int t=lock(a->g,ri);
    bool pressed=tile(a,r,selected);
    Canvas *c=&a->screen;
    int y=r.y+r.h/2;
    icon(c,recipe->out.id,r.x+9,y-19,38);
    int x=r.x+55;
    char out[16];
    snprintf(out,sizeof out,"x%d",recipe->out.n);
    fit(c,x,y-23,r.w-72-width(MONO,14,out),BOLD,19,selected?GOLD:WHITE,name_of(recipe->out.id));
    right_text(c,r.x+r.w-8,y-21,MONO,14,CYAN,out);
    disk(c,x+4,y+12,3,t?DIM:available?CYAN:GOLD);
    int end=r.x+r.w-6;
    if(!t){
        int count=0;
        while(count<4&&recipe->in[count].n)count++;
        end-=19*count;
        for(int i=0;i<count;i++)icon(c,recipe->in[i].id,end+i*19,y+3,18);
    }
    fit(c,x+14,y+3,end-x-17,REG,16,t?MUTED:available?CYAN:WHITE,
        t?techs[t].name:machines[recipe->machine].name);
    if(over(a,r))tip(a,name_of(recipe->out.id),"%s  /  %s",machines[recipe->machine].name,
        t?"Research required":available?"Ready":"Click for ingredients");
    return pressed;
}

// Click an ingredient to follow a production route. The icon always opens
// its complete entry, including alternate recipes and physical sources.
static bool cost_rows(App *a,Rect r,const Stack *cost,int len,int batches){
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
        bool pressed=tile(a,row,false);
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
                if(ri<0)browse(a,PACK,id,1);
                else browse(a,FABRICATE,ri,1+max_i(0,n-have-1)/recipes[ri].out.n);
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

static void recipe_inputs(const Recipe *q,char *inputs,size_t size){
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
        empty(a,r,info[tab]);return;
    }
    bool variants=!tab&&n>1&&links[1].kind==MAKES;
    Grid g=grid(a,r,n,1,variants?62:tab==3?51:40,&a->filter,-1);
    Canvas *c=&a->screen;
    for(int i=g.first;i<g.last;i++){
        Rect row=slot(g,i);
        int y=row.y+row.h/2,x=row.x+7;
        Link l=links[i];
        int target=l.id;
        Panel panel=PACK;
        bool pressed=tile(a,row,false);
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
                tint=lock(a->g,l.id)?MUTED:CYAN;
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
                char inputs[192];recipe_inputs(q,inputs,sizeof inputs);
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
            else browse(a,panel,target,1);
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

static void fabricate(App *a,Rect r,int ri){
    Game *g=a->g;
    Canvas *c=&a->screen;
    Recipe *q=&recipes[ri];
    int k=q->machine,t=lock(g,ri),bottom=r.y+r.h;
    int max_batches=craftable(g,ri);
    if(batch_control(a,(Rect){r.x,bottom-113,r.w,34},max_batches))a->industry->until=0;
    int total=a->qty*q->out.n;
    Rect product={r.x,r.y,r.w,61};
    if(over(a,product))tip(a,name_of(q->out.id),"View all sources and uses.");
    if(click(a,product)){browse(a,PACK,q->out.id,1);return;}
    icon(c,q->out.id,r.x,r.y,58);
    char s[128];
    snprintf(s,sizeof s,"%d x %s",total,name_of(q->out.id));
    fit(c,r.x+70,r.y,r.w-70,BOLD,27,WHITE,s);
    int ticks=q->ticks+(!k?(q->ticks+2)/3:0);
    snprintf(s,sizeof s,"%d stored    /    %.1f s per batch at base speed",inventory(g,q->out.id),ticks/30.);
    fit(c,r.x+70,r.y+35,r.w-70,REG,17,MUTED,s);
    int y=r.y+68;
    if(q->by.n){
        Rect secondary={r.x,y,r.w,31};
        icon(c,q->by.id,r.x+3,y+2,26);
        snprintf(s,sizeof s,"Also makes   %d x %s",q->by.n*a->qty,name_of(q->by.id));
        fit(c,r.x+38,y+5,r.w-40,BOLD,17,CYAN,s);
        if(click(a,secondary)){browse(a,PACK,q->by.id,1);return;}
        y+=38;
    }
    bool placed=!k||g->placed[k];
    Rect machine={r.x,y,r.w,40};
    if(tile(a,machine,false)&&k){browse(a,CONSTRUCT,k,1);return;}
    if(k)art(a,k,r.x+6,y+4,32,0,0,false);
    else tool_icon(c,DRILL,r.x+9,y+7,26,GOLD);
    fit(c,r.x+45,y+9,r.w-145,BOLD,18,WHITE,machines[k].name);
    right_text(c,r.x+r.w-12,y+11,BOLD,15,placed?CYAN:GOLD,k?(placed?"View  >":"Build  >"):"Portable");
    y+=71;
    if(cost_rows(a,(Rect){r.x,y,r.w,bottom-118-y},q->in,4,a->qty))return;
    if(t){
        snprintf(s,sizeof s,"Research   /   %s",techs[t].name);
        if(action(a,(Rect){r.x,bottom-40,r.w,40},s,GOLD,true))pick_tech(a,t);
        fit(c,r.x,bottom-68,r.w,REG,17,MUTED,ages[tech_tier(t)]);
        return;
    }
    bool can_schedule=k&&unlocked(g,T_LOGISTICS);
    int w=(r.w-(can_schedule?16:8))/(can_schedule?3:2);
    Rect direct={r.x,bottom-40,w,40},chain={r.x+w+8,bottom-40,w,40};
    if(can_schedule){
        Rect schedule={r.x+2*w+16,bottom-40,w,40};
        if(button(a,schedule,"Maintain",BLUE,false)){pick_order(a,ri,total);return;}
        if(over(a,schedule))tip(a,"Dispatch","Keep this many units in stock using your stations and supplies.");
    }
    bool ready=max_batches>=a->qty;
    if(over(a,direct))tip(a,"Craft","Use stored ingredients. Completed products go to storage.");
    if(over(a,chain))tip(a,"Craft chain","Make missing ingredients first. Needs unlocked recipes and working stations.");
    bool single=action(a,direct,"Craft",GOLD,ready);
    bool recursive=action(a,chain,"Craft chain",CYAN,placed);
    if(single||recursive){
        const char *error=single?queue_job(g,ri,total):plan_job(g,ri,total);
        if(error)report(a,error,RED);
        else{
            snprintf(s,sizeof s,"Queued %d x %s",total,name_of(q->out.id));
            report(a,s,CYAN);
        }
    }
    const char *status=ready?"Ready. Craft uses only the ingredients shown.":!placed?"Build the station above first.":
        afford(g,q->in,4,a->qty)?"Check station power, pause and room walls.":"Open an ingredient or use Craft chain.";
    message(a,(Rect){r.x,bottom-68,r.w,19},status,ready?CYAN:GOLD);
}

static bool grid_machine(int k){return k>=B_TURBINE&&k<=B_FUSION;}
static bool logistics(int k){return k==B_ELEVATOR||k<=B_DRILL||(k>=B_DEPOT&&k<=B_WARP);}
static bool affordable(Game *g,int k){return g->s.p.sandbox||afford(g,machines[k].cost,3,1);}

static void building_card(App *a,Rect r,int k){
    Game *g=a->g;
    Canvas *c=&a->screen;
    const Machine *m=machines+k;
    bool selected=a->detail==k,known=unlocked(g,m->tech),ready=known&&affordable(g,k);
    if(tile(a,r,selected)&&!selected){a->detail=k;a->modal=0;}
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
    if(cost_rows(a,(Rect){x,y,r.w,bottom-83-y},cost,bill.count,1))return;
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
            browse(a,FABRICATE,-1,1);
            snprintf(a->search,sizeof a->search,"%s",m->name);
            return;
        }
    }
    y+=62;
    if(cost_rows(a,(Rect){r.x,y,r.w,bottom-140-y},m->cost,3,1))return;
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

static bool recipe_match(int ri,const char *query){
    Recipe *q=recipes+ri;
    if(!*query||matches(name_of(q->out.id),query)||matches(machines[q->machine].name,query))return true;
    return q->by.n&&matches(name_of(q->by.id),query);
}

static void queue_list(App *a,Rect r){
    Game *g=a->g;
    Canvas *c=&a->screen;
    int ids[MAX_TASKS],n=0;
    for(int i=0;i<g->s.job_count;i++)
        if(recipe_match(g->s.jobs[i].recipe,a->search))ids[n++]=i;
    if(!n){empty(a,r,g->s.job_count?"No matching orders":"Your fabrication queue is empty.");return;}
    Grid gridview=grid(a,r,n,1,73,&a->scroll,-1);
    for(int i=gridview.first;i<gridview.last;i++){
        int index=ids[i];
        Job *job=g->s.jobs+index;
        int ri=job->steps[job->step].recipe;
        Recipe *step=recipes+ri;
        Recipe *final=recipes+job->recipe;
        Rect card=slot(gridview,i);
        Rect cancel={card.x+card.w-86,card.y+(card.h-34)/2,80,34};
        if(button(a,cancel,"Cancel",RED,false)){
            cancel_job(g,index);
            report(a,"Cancelled. Unused parts returned to storage.",GOLD);
            return;
        }
        if(over(a,cancel))tip(a,"Cancel order","Returns unused ingredients and completed parts to storage.");
        card.w-=92;
        Id full=job->ticks==1?blocked_output(g,step):0;
        if(tile(a,card,a->recipe==job->recipe)){
            if(full){pick_item(a,full);return;}
            a->recipe=job->recipe;a->qty=1;a->industry->until=0;
        }
        int x=card.x+55,y=card.y+card.h/2;
        icon(c,final->out.id,card.x+9,y-19,38);
        char s[160];
        snprintf(s,sizeof s,"%d x %s",job->remaining*final->out.n,name_of(final->out.id));
        fit(c,x,y-26,card.w-64,BOLD,19,WHITE,s);
        Building *b=job->station<0?NULL:g->s.buildings+job->station;
        int base=recipe_ticks(g,b,ri);
        int ticks=base+((base+2)/3)*((!step->machine)+(job->count>1));
        bool wait=step->machine&&(!b||b->status!=WORKING);
        bool hand_wait=false;
        if(!step->machine)for(int j=0;j<index;j++){
            Job *earlier=&g->s.jobs[j];
            if(!recipes[earlier->steps[earlier->step].recipe].machine){hand_wait=true;break;}
        }
        snprintf(s,sizeof s,"%d/%d   %s   /   %s",job->step+1,job->count,name_of(step->out.id),
            hand_wait?"Waiting for handwork":wait?b?status_name[b->status]:"Waiting for station":machines[step->machine].name);
        if(full)snprintf(s,sizeof s,"%s full   /   Open pack  >",name_of(full));
        fit(c,x,y-3,card.w-64,REG,16,full||wait||hand_wait?GOLD:CYAN,s);
        bar(c,(Rect){x,y+20,card.w-68,4},(float)(ticks-job->ticks)/max_i(1,ticks),CYAN);
        if(full&&over(a,card))tip(a,"No room for output","Make space for %s or build another crate. The job will resume automatically.",name_of(full));
        else if(over(a,card))tip(a,name_of(final->out.id),"Step %d of %d. %d batches of %s left in this step.",
            job->step+1,job->count,job->steps[job->step].batches,name_of(step->out.id));
    }
}

static int results(App *a,int ids[],bool available[]){
    Game *g=a->g;
    int tab=a->tab,n=0;
    if(a->panel==FABRICATE){
        int stations[B_COUNT]={0};
        for(int i=0;i<recipe_count;i++){
            Recipe *q=recipes+i;
            if((tab==1&&lock(g,i))||(tab==3&&q->machine)||!recipe_match(i,a->search))continue;
            available[i]=false;
            if(tab==2){
                // A powered station can serve more than one recipe. Probe
                // each type at most once, even in very large factories.
                int k=q->machine;
                if(lock(g,i)||!afford(g,q->in,4,1)||(k&&!g->placed[k]))continue;
                if(!stations[k])stations[k]=craftable(g,i)?1:-1;
                if(stations[k]<0)continue;
                available[i]=true;
            }
            ids[n++]=i;
        }
    }else if(a->panel==CONSTRUCT){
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
    bool pressed=tile(a,row,false);
    art(a,B_CRATE,row.x+9,row.y+6,48,0,0,false);
    text(c,row.x+70,row.y+7,BOLD,18,CYAN,"Build a field crate");
    text(c,row.x+70,row.y+31,REG,17,MUTED,"Add 256 base storage per item");
    right_text(c,row.x+row.w-15,row.y+20,BOLD,18,GOLD,">");
    if(pressed)browse(a,CONSTRUCT,B_CRATE,1);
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
    const char *recipes_tab[]={"All","Unlocked","Ready","By hand",q};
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
    search_field(a,(Rect){left,area.y,area.x+w-left-68,37},craft?"Find product or station":
        build?"Find building or technology":paint?"Find material":"Find material or part");
    if(strcmp(p->query,a->search)){
        if(a->panel==PACK&&!a->tab&&*a->search&&!*p->query)a->tab=3;
        snprintf(p->query,sizeof p->query,"%s",a->search);
        a->scroll=0;
    }
    int tab=tabs(a,(Rect){area.x,area.y+45,w,35},names,ntabs,a->tab);
    if(tab!=a->tab){
        a->scroll=0;
        a->tab=tab;
    }
    int ids[MAX_RECIPES+ITEM_COUNT+B_COUNT];
    bool available[MAX_RECIPES];
    int selected=craft?a->recipe:a->detail;
    if(craft&&a->tab==4){
        queue_list(a,list);
        selected=a->recipe;
    }else{
        int n=results(a,ids,available);
        char s[16];snprintf(s,sizeof s,"%d",n);
        right_text(c,area.x+w-8,area.y+9,MONO,17,MUTED,s);
        int cols=craft?2:build?3:max_i(4,w/103);
        if(a->panel==PACK&&a->tab==0&&!*a->search&&!g->s.p.sandbox&&
            (n+cols-1)/cols<=(list.h-145)/78){
            Rect summary={list.x,list.y+list.h-126,list.w-6,126};
            if(capacity_summary(a,summary))return;
            list.h-=145;
        }
        if(!n){
            empty(a,list,a->panel==PACK&&!a->tab&&!*a->search?
                "Your pack is empty. Drill into the ground to collect materials.":
                "No matches. Try a different search or filter.");
            empty(a,detail,craft?"Select a recipe to inspect its ingredients.":build?"Select a building.":"Select a material or part.");
            return;
        }
        int pos=0;
        while(pos<n&&ids[pos]!=selected)pos++;
        if(pos==n){
            pos=0;selected=ids[0];
            if(craft){a->recipe=selected;a->qty=1;}
            else a->detail=selected;
            a->sub=a->filter=0;p->until=0;
        }
        Grid gridview=grid(a,list,n,cols,craft?62:build?94:78,&a->scroll,enter?pos:-1);
        for(int i=gridview.first;i<gridview.last;i++){
            int id=ids[i];
            Rect r=slot(gridview,i);
            if(craft){
                bool ready=available[id]||(afford(g,recipes[id].in,4,1)&&craftable(g,id));
                if(recipe_card(a,r,id,id==a->recipe,ready)&&id!=a->recipe){
                    a->recipe=id;a->qty=1;p->until=0;
                }
            }else if(build)building_card(a,r,id);
            else item_card(a,r,id);
            if(a->panel==CLOSED)return;
        }
        selected=craft?a->recipe:a->detail;
    }
    if(craft){
        if(selected>=0&&selected<recipe_count)fabricate(a,detail,selected);
        else empty(a,detail,"Select an order to view the recipe.");
    }else if(build)construction(a,detail,selected);
    else item_detail(a,detail,selected);
}

// Transfer exactly the selected slot. A material can appear among both
// ingredients and products. A pull by material alone could take the wrong one.
static bool can_transfer(App *a,Building *b){
    if(unlocked(a->g,T_DRONES)||check_range(a,b->x+8,b->y+8))return true;
    report(a,"Move closer or research drones for remote transfers.",GOLD);
    return false;
}

static void extract(App *a,Building *b,Stack *s,int n){
    if(!s->id||!can_transfer(a,b))return;
    Game *g=a->g;
    int before=inventory(g,s->id);
    gain(g,s->id,min_i(s->n,min_i(n,free_space(g,s->id))));
    int moved=inventory(g,s->id)-before;
    if(!moved){report(a,"Storage full. Build another field crate.",GOLD);return;}
    s->n-=moved;
    if(!s->n){
        *s=(Stack){0};
        if(s==&b->cargo)b->progress=0;
    }
}

static void load_item(App *a,Building *b,Id id,int n){
    Game *g=a->g;
    if(!can_transfer(a,b)||!station_accepts(g,b,id))return;
    if(!g->s.p.sandbox)n=min_i(n,inventory(g,id));
    if(!n){report(a,"No stock. Find or craft this item first.",GOLD);return;}
    int moved=stock_add(b,id,n);
    if(!moved){report(a,"No room in the input slots.",GOLD);return;}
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
    bool pressed=tile(a,r,false);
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
        bool out=proc&&i>=8;
        int y=r.y+25+i/4*h+(out?23:0);
        if(i==8&&out)text(c,r.x,y-21,BOLD,15,CYAN,"AUTOMATIC OUTPUT");
        Rect cell={r.x+(i%4)*r.w/4,y,r.w/4-4,h-5};
        Stack *s=lane?i?b->slots:&b->cargo:&b->slots[i];
        bin_card(a,cell,b,s,out);
        if(lane)center(c,(Rect){cell.x,y+h,cell.w,22},BOLD,15,MUTED,i?"Waiting":"Moving");
    }
    if(lane)wrap(c,r.x,r.y+h+62,r.w,REG,18,MUTED,machines[b->kind].help);
    int w=(r.w-8)/2;
    if(proc&&button(a,(Rect){r.x,bottom-36,w,36},"Take output",CYAN,false)){
        for(int i=8;i<STOCK;i++)extract(a,b,b->slots+i,BATCH);
    }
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
        report(a,why?why:"Glass fitted. Shallow rain can no longer stop this array.",why?GOLD:GREEN);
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
        ticks=recipe_ticks(g,b,current);
        if(j->count>1)ticks+=(ticks+2)/3;
        done=ticks-j->ticks;
    }
    int status=b->disabled?PAUSED:b->status;
    Color tint=status==WORKING?CYAN:status==IDLE?MUTED:GOLD;
    art(a,k,r.x,r.y,67,b->dir,b->level,status==WORKING);
    fit(c,r.x+80,r.y,r.w-80,BOLD,26,WHITE,machines[k].name);
    snprintf(s,sizeof s,"%s    /    %dx    /    %llu made",status_name[status],1<<b->level,(unsigned long long)b->made);
    if(k==B_ELEVATOR){
        done=g->s.p.sandbox?LIFT_CHARGE:b->progress;ticks=LIFT_CHARGE;
        bool on=lift_linked(g,(int)(b-g->s.buildings));
        tint=on?CYAN:GOLD;
        snprintf(s,sizeof s,"%s    /    %d%% charged    /    %dx",on?(done==ticks?"Ready":"Charging"):b->disabled?"Paused":"No link",done*100/ticks,1<<b->level);
    }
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
        const char *mode=job>=0?"Queue":b->recipe<0?"Auto":"Fixed";
        if(ticks&&status==WORKING)
            snprintf(s,sizeof s,"%s   /   %s   /   %.1f s left",mode,name_of(recipes[current].out.id),
                max_i(0,ticks-done)/30.*100/max_i(1,b->fraction));
        else snprintf(s,sizeof s,"%s   /   %s",mode,name_of(recipes[current].out.id));
    }else if(processor(k))snprintf(s,sizeof s,"Automatic   /   Waiting for ingredients");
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
            report(a,s,GOLD);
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

static void station_recipe(App *a,Rect r,Building *b){
    Game *g=a->g;
    Canvas *c=&a->screen;
    int ids[MAX_RECIPES],n=0;
    bool locked=false;
    for(int i=0;i<recipe_count;i++){
        if(recipes[i].machine!=b->kind)continue;
        if(lock(g,i)){locked=true;continue;}
        if(recipe_match(i,a->search))ids[n++]=i;
    }
    int next=b->recipe;
    Rect automatic={r.x,r.y,126,36};
    if(button(a,automatic,"Automatic",GOLD,b->recipe<0))next=-1;
    if(over(a,automatic))tip(a,"Automatic","Choose a recipe from available inputs. Changing mode resets progress.");
    fit(c,r.x+138,r.y+8,r.w-141,REG,18,WHITE,b->recipe<0?"Choose from available inputs":name_of(recipes[b->recipe].out.id));
    r.y+=45;r.h-=45;
    if(!n)empty(a,r,locked?"No matching unlocked recipes.":"No matching recipes.");
    Grid list=grid(a,r,n,1,59,&a->scroll,-1);
    for(int i=list.first;i<list.last;i++){
        int ri=ids[i];
        Recipe *q=&recipes[ri];
        Rect row=slot(list,i);
        if(tile(a,row,ri==b->recipe))next=ri;
        int y=row.y+row.h/2;
        icon(c,q->out.id,row.x+8,y-19,38);
        char head[96],inputs[192]="";
        snprintf(head,sizeof head,"%d x %s",q->out.n,name_of(q->out.id));
        fit(c,row.x+56,y-23,row.w-145,BOLD,18,ri==b->recipe?GOLD:WHITE,head);
        snprintf(head,sizeof head,"%.1f s",recipe_ticks(g,b,ri)/30.);
        right_text(c,row.x+row.w-10,y-22,MONO,15,CYAN,head);
        recipe_inputs(q,inputs,sizeof inputs);
        fit(c,row.x+56,y+3,row.w-66,REG,16,MUTED,inputs);
        if(over(a,row))tip(a,name_of(q->out.id),"%s. Click to set this recipe. Changing the recipe resets automatic progress.",inputs);
    }
    if(next!=b->recipe){
        b->recipe=next;
        b->progress=b->counter=b->energy=b->target=0;
        report(a,next<0?"Automatic recipe selection enabled.":"Recipe set. Open Load to supply ingredients.",CYAN);
    }
}

static void station_items(App *a,Rect r,Building *b,bool filter){
    Canvas *c=&a->screen;
    Game *g=a->g;
    int ids[ITEM_COUNT],n=0;
    if(filter){
        if(button(a,(Rect){r.x,r.y,114,35},"Clear filter",WHITE,false))b->filter=0;
        char s[96];snprintf(s,sizeof s,"Filter   /   %s",b->filter?name_of(b->filter):"None");
        fit(c,r.x+127,r.y+7,r.w-130,BOLD,18,b->filter?GOLD:MUTED,s);
    }else{
        const char *amounts[]={"1","10","64","Stack"};
        text(c,r.x,r.y+9,BOLD,15,MUTED,"LOAD AMOUNT");
        a->sub=tabs(a,(Rect){r.x+120,r.y,r.w-120,35},amounts,COUNT(amounts),a->sub);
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
        empty(a,r,*a->search?"No matching items.":b->filter?"No inputs match. Try clearing the filter.":"This device takes no manual input.");
        return;
    }
    Grid list=grid(a,r,n,2,56,&a->scroll,-1);
    for(int i=list.first;i<list.last;i++){
        Id id=ids[i];
        Rect row=slot(list,i);
        bool on=filter&&b->filter==id;
        bool pressed=tile(a,row,on);
        int y=row.y+row.h/2,stock=inventory(g,id);
        icon(c,id,row.x+8,y-16,32);
        fit(c,row.x+48,y-19,row.w-54,BOLD,17,on?GOLD:WHITE,name_of(id));
        char s[72];
        if(g->s.p.sandbox&&!filter)snprintf(s,sizeof s,"Unlimited");
        else snprintf(s,sizeof s,"%d stored",stock);
        fit(c,row.x+48,y+2,row.w-54,REG,16,stock||g->s.p.sandbox?CYAN:MUTED,s);
        if(over(a,row))tip(a,name_of(id),"%s",filter?"Click to filter by this item.":stock||g->s.p.sandbox?
            "Click to load. Shift-click for a full stack.":"Click to find sources.");
        if(pressed){
            if(filter)b->filter=on?0:id;
            else if(!stock&&!g->s.p.sandbox){browse(a,PACK,id,1);return;}
            else{
                const int amounts[]={1,10,64,BATCH};
                load_item(a,b,id,a->in.shift?BATCH:amounts[a->sub]);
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
        k==B_COMPUTER?"The mainframe pays for each study at the start. Auto craft can prepare its parts with a steam assembler and enough fuel.":
        k==B_ELEVATOR?"Use Survey to ride between charged stations. Extra capacity lets depots draw more power to load and build ships.":
        k>=B_KILN_ROOM&&k<=B_PLASMA_ROOM?"Use the controller as one wall. Enclose 4 to 1024 cells at its front face. Keep every wall within 32 cells.":
        processor(k)?"Pick a recipe or leave it on automatic. Supply the input slots by hand or from a belt. Collect products from the last four slots.":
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
        browse(a,CONSTRUCT,k,1);return;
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
        empty(a,area,"Station no longer available.");return;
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
    int filter_tab=k==B_SOLAR||k==B_ELEVATOR||k==B_COMPUTER?-1:n;
    if(filter_tab>=0)names[n++]="Filter";
    int overview_tab=n;
    names[n++]="Details";
    if(!a->industry->entered){
        a->industry->entered=true;
        if(!recipes_here&&!load_here&&k!=B_SUPPLY)a->tab=overview_tab;
    }
    int tab=tabs(a,(Rect){r.x,r.y,r.w,37},names,n,bound(a->tab,0,n-1));
    if(tab!=a->tab){
        a->tab=tab;a->scroll=a->sub=0;a->search[0]=0;a->editing=false;
        a->industry->until=0;
    }
    int bottom=r.y+r.h;
    r.y+=52;r.h-=84;
    if(tab==overview_tab)overview(a,r,b);
    else{
        search_field(a,(Rect){r.x,r.y,r.w,36},tab<load_tab?"Find a product":"Find material or part");
        r.y+=47;r.h-=47;
        if(recipes_here&&tab==0)station_recipe(a,r,b);
        else station_items(a,r,b,tab==filter_tab);
    }
    if(a->panel==STATION)message(a,(Rect){r.x,bottom-22,r.w,20},
        tab==filter_tab?"Click an item to set or remove the filter.":
        tab==overview_tab?"":tab==load_tab?"Click to load. Shift-click for a full stack.":
        "Selecting a new recipe resets automatic progress.",MUTED);
}
