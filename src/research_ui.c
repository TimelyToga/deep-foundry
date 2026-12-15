#include "industry_internal.h"
#include "studies.h"
#include "procure.h"

static int unmet(Game *g, const int req[3]) {
    for (int i = 0; i < 3; i++)
        if (req[i] > 0 && !unlocked(g, req[i])) return req[i];
    return 0;
}

// Opening the graph restores the study last inspected in this session.
// A new age starts on its first visible researchable node.
static int first_study(Game *g,int age){
    int current=g->s.p.research;
    if(current&&tech_tier(current)==age)return current;
    int start=age*8;
    for(int i=start;i<start+8;i++)if(!unlocked(g,i)&&!unmet(g,techs[i].requires))return i;
    for(int i=start;i<start+8;i++)if(!unlocked(g,i))return i;
    return start;
}

static int research_seconds(Game *g){
    const Progress *p=&g->s.p;
    int rate=p->studies.managed?studies_speed(g):100;
    if(!rate)return 0;
    int64_t work=(int64_t)p->research_left*100-p->studies.credit;
    return (int)((work+30*rate-1)/(30*rate));
}

static Stack missing(Game *g, const Stack *cost, int count, int batches) {
    for (int i = 0; i < count; i++) {
        Stack s = cost[i];
        if (!s.id) continue;
        for (int j = 0; j < i; j++)
            if (cost[j].id == s.id) s.n += cost[j].n;
        s.n *= batches;
        if (inventory(g, s.id) < s.n) return s;
    }
    return (Stack){0};
}

static const char *benefit(int tech) {
    switch (tech) {
    case T_HARVEST: return "Drill a wider tunnel, gain 24 cells of reach, expand storage and build moss lanterns.";
    case T_JETS: return "Fly faster and more than twice as long. Jets recharge on landing.";
    case T_LOGISTICS: return "Expand storage. Use steam and an assembler to maintain two stock targets in Dispatch.";
    case T_CELLS: return "Store power in banks. Enable Use cell packs for flight in Settings to refill low jets.";
    case T_MOTORS: return "Move faster on foot. Draw more wire from each copper bar.";
    case T_NETWORK: return "Gain 45 cells of reach, more storage and six Dispatch targets. Cell packs replace steam.";
    case T_SUIT: return "Raise the heat limit from 175 to 700 C and resist toxic gases and cold.";
    case T_DRONES: return "Gain 170 cells of reach and more storage. Send drones from a powered depot to mine ore with cell packs.";
    case T_QUANTUM: return "Expand storage and Dispatch capacity. Let drones collect missing materials in Supplies.";
    case T_FIELD: return "Extend your reach by 340 cells and build a plasma crucible.";
    case T_GRAVITY: return "Hover when idle, fly farther and move faster. Hold Descend to land.";
    default: return techs[tech].info;
    }
}

static void research_action(App *a,Rect r,int t) {
    Canvas *c=&a->screen;
    Game *g=a->g;
    Progress *p=&g->s.p;
    const Tech *node=&techs[t];
    int dep=unmet(g,node->requires);
    char title[96];
    if (unlocked(g,t)) {
        center(c,r,BOLD,19,CYAN,"Research complete");
    } else if (tech_tier(t)>rank_of(g)) {
        snprintf(title,sizeof title,"Hub delivery  /  %s",stages[rank_of(g)].name);
        if (button(a,r,title,GOLD,false)) hub_log(a);
    } else if (p->research>0 && p->research!=t) {
        snprintf(title,sizeof title,"Studying  /  %s",techs[p->research].name);
        if (button(a,r,title,BLUE,false)) pick_tech(a,p->research);
    } else if (dep) {
        snprintf(title,sizeof title,"Requires  /  %s",techs[dep].name);
        if (button(a,r,title,GOLD,false)) pick_tech(a,dep);
    } else if (tech_tier(t)>0 && !first_machine(g,B_LAB)) {
        if (button(a,r,"Build or enable a research bench",GOLD,false)) pick_building(a,B_LAB);
    } else if (p->research==t) {
        if(p->studies.managed&&!studies_speed(g))snprintf(title,sizeof title,"Waiting for mainframe power");
        else snprintf(title,sizeof title,"Studying   /   %ds left",research_seconds(g));
        bar(c,(Rect){r.x,r.y+r.h-6,r.w,6},1-p->research_left/(float)research_cost(g,t),CYAN);
        center(c,(Rect){r.x,r.y,r.w,r.h-6},BOLD,18,BLUE,title);
    } else if (!afford(g,node->cost,3,1)) {
        Stack need=missing(g,node->cost,3,1);
        snprintf(title,sizeof title,"Find %s",name_of(need.id));
        Rect prep={r.x+r.w/2+4,r.y,r.w-r.w/2-4,r.h};
        r.w=r.w/2-4;
        if (button(a,r,title,GOLD,false)) pick_item(a,need.id);
        if (button(a,prep,"Materials list",CYAN,false)) prepare_manifest(a,MAN_STUDY,t);
    } else if (!can_research(g,t)) {
        if (button(a,r,"Research bench busy  /  View fleet",MUTED,false)) open_panel(a,FLEET);
    } else {
        snprintf(title,sizeof title,"Start research   /   %ds",node->seconds);
        if (action(a,r,title,GOLD,true))research(g,t);
    }
}

// One screen per age. Columns always run from prerequisites to unlocks.
// Coordinates are local to an age, but dependencies come from the catalog.
// A negative illustration is a machine, a positive one a material or part.
typedef struct {int col, row, art;} Node;
static const Node layout[TIERS][8]={
    {{0,2,-B_CRATE},{1,2,-B_KILN},{2,2,-B_SMELTER},{3,2,-B_PRESS},{4,2,-B_CRUSHER},
        {2,0,-B_LAB},{2,4,-B_LAMP},{4,4,P_ROTOR}},
    {{0,0,-B_BOILER},{1,0,-B_ASSEMBLER},{0,2,-B_WASHER},{1,2,-B_BLAST_ROOM},{2,3,M_STEEL},
        {2,0,P_PLATE},{0,4,P_RUBBER},{3,1,-B_DRILL}},
    {{0,2,-B_TURBINE},{1,1,-B_POLE},{1,4,-B_SOLAR},{2,0,-B_BATTERY},{2,3,P_CIRCUIT},
        {3,1,P_MOTOR},{4,1,-B_SWITCH},{3,4,P_SENSOR}},
    {{0,2,-B_ELECTROLYZER},{1,0,-B_REFINERY},{1,2,M_AL},{2,4,M_STAINLESS},{2,1,-B_CHEM},
        {3,0,P_ARM},{3,2,-B_GEO},{3,4,P_SHIELD}},
    {{0,2,-B_ARC},{1,0,M_TI},{2,0,M_CARBIDE},{1,4,P_LENS},{2,4,-B_CHIP},
        {2,2,-B_MAGNET},{3,4,P_DRONE},{3,1,P_SHIELD}},
    {{0,1,-B_CRYO},{0,3,-B_REACTOR},{1,1,P_PLASMA},{2,4,-B_FUSION},{1,3,P_SUPERCONDUCTOR},
        {2,2,P_PROCESSOR},{2,0,-B_EMITTER},{3,1,-B_WARP}},
    {{0,2,-B_TAP},{1,0,P_SAIL},{1,2,P_SINGULARITY},{2,1,-B_PLASMA_ROOM},{3,1,-B_SYNTH},
        {1,4,-B_ACCEL},{4,2,P_LATTICE},{5,2,P_GYRO}},
    {{0,2,M_RIFTSTONE},{1,2,P_LASER},{2,4,P_ANTIMATTER},{2,0,P_ANCHOR},{2,2,P_MATRIX},
        {3,1,P_SAIL},{3,3,P_SIGNAL},{4,2,P_BEACON}}
};
static void tech_image(App *a,int t,int x,int y,int n){
    int id=layout[t/8][t%8].art;
    if(id<0)machine_art(&a->screen,-id,x,y,n,0,0,a->time,false,0);
    else icon(&a->screen,id,x,y,n);
}

typedef enum { KNOWN,STUDYING,READY,PARTS,BENCH,BUSY,LOCKED } NodeState;
static const char *states_text[]={"Known","Studying","Ready","Need parts","Need bench","Busy","Locked"};
static const Color accents[]={CYAN,BLUE,GREEN,GOLD,GOLD,BLUE,MUTED};

static NodeState state(App *a,int t){
    Game *g=a->g;
    if(unlocked(g,t))return KNOWN;
    if(g->s.p.research==t)return STUDYING;
    if(tech_tier(t)>rank_of(g)||unmet(g,techs[t].requires))return LOCKED;
    if(g->s.p.research)return BUSY;
    if(tech_tier(t)&&!first_machine(g,B_LAB))return BENCH;
    return can_research(g,t)?READY:PARTS;
}

static void select_node(App *a,int t){
    a->age=tech_tier(t);
    a->detail=t;a->last_study=t+1;
    a->industry->study_hit=(StudyHit){0};
    a->scroll=a->filter=a->focus=0;
    a->industry->query[0]=0;
    a->editing=a->search_selected=a->search_focus=false;
    a->search[0]=0;
}

static void branch(int age,int t,bool seen[8]){
    if(t<0||tech_tier(t)!=age||seen[t%8])return;
    seen[t%8]=true;
    for(int i=0;i<3;i++)branch(age,techs[t].requires[i],seen);
}

// A shared junction means every branch that enters it is needed. The one
// indirect dependency (storage -> control via motors) stays in the details.
static void connector(Canvas *c,Rect src,Rect dst,int bend,Color color){
    int x=src.x+src.w,y=src.y+src.h/2,x2=dst.x,y2=dst.y+dst.h/2;
    box(c,x,y-1,bend-x+1,2,color);
    box(c,bend-1,min_i(y,y2)-1,2,abs(y2-y)+2,color);
    box(c,bend,y2-1,x2-bend-3,2,color);
    for(int i=0;i<5;i++)box(c,x2-1-i,y2-i-1,1,i*2+2,color);
}

static void node_name(Canvas *c,Rect r,const char *name,Color col){
    char one[48],two[48]="";
    snprintf(one,sizeof one,"%s",name);
    int best=width(BOLD,17,one),cut=-1;
    if(best>r.w-9)for(int i=0;name[i];i++)if(name[i]==' '){
        char part[48];snprintf(part,sizeof part,"%.*s",i,name);
        int w=max_i(width(BOLD,17,part),width(BOLD,17,name+i+1));
        if(w<best){cut=i;best=w;}
    }
    if(cut>=0){
        snprintf(two,sizeof two,"%s",one+cut+1);one[cut]=0;
        int fs=17;
        while(fs>13&&max_i(width(BOLD,fs,one),width(BOLD,fs,two))>r.w-9)fs--;
        int h=fs+1;
        center(c,(Rect){r.x,r.y+r.h/2-h,r.w,h},BOLD,fs,col,one);
        center(c,(Rect){r.x,r.y+r.h/2,r.w,h},BOLD,fs,col,two);
    }else center(c,r,BOLD,17,col,one);
}

static void node_card(App *a,Rect r,int t,bool path){
    bool hot=over(a,r),selected=t==a->detail;
    Canvas *c=&a->screen;
    NodeState s=state(a,t);
    Color accent=accents[s],edge=selected?GOLD:hot?WHITE:path?mix(UI_EDGE,GOLD,126):s==LOCKED?UI_EDGE:accent;
    Color bg=s==KNOWN?0x123540:s==READY?0x173735:s==LOCKED?0x162536:0x24323c;
    panel_box(c,r,selected?0x373236:hot?UI_HOVER:bg,edge);
    if(selected)border(c,r.x+1,r.y+1,r.w-2,r.h-2,edge);
    int n=min_i(r.w-18,r.h-66),x=r.x+(r.w-n)/2,y=r.y+5;
    if(s!=LOCKED)glow(c,r.x+r.w/2,y+n/2,n*2/3,accent,55);
    tech_image(a,t,x,y,n);
    if(s==LOCKED&&!hot&&!selected)shade(c,x,y,n,n,0x102035,58);
    node_name(c,(Rect){r.x,y+n+2,r.w,36},techs[t].name,selected?GOLD:WHITE);
    Rect status={r.x+3,r.y+r.h-22,r.w-6,19};
    center(c,status,REG,15,accent,states_text[s]);
    if(s==STUDYING)bar(c,(Rect){r.x+3,r.y+r.h-5,r.w-6,3},
        1-a->g->s.p.research_left/(float)research_cost(a->g,t),BLUE);
    if(hot)tip(a,techs[t].name,"%s",benefit(t));
    if(click(a,r))select_node(a,t);
}

static void graph(App *a,Rect r){
    int age=a->age,base=age*8;
    const Node *nodes=layout[age];
    Canvas *c=&a->screen;
    int columns=1;
    for(int i=0;i<8;i++)columns=max_i(columns,nodes[i].col+1);
    int gap=columns==6?19:columns==5?26:31;
    int w=(r.w-16-gap*(columns-1))/columns,h=bound((r.h-46)/3,92,124);
    int left=r.x+(r.w-columns*w-(columns-1)*gap)/2;
    panel_box(c,r,0x0a1523,UI_EDGE);
    for(int y=r.y+12;y<r.y+r.h-6;y+=18)
        for(int x=r.x+12;x<r.x+r.w-6;x+=18)dot(c,x,y,0x6785a4,92);
    Rect rects[8];
    for(int i=0;i<8;i++){
        const Node *n=nodes+i;
        rects[i]=(Rect){left+n->col*(w+gap),r.y+12+n->row*(r.h-24-h)/4,w,h};
    }
    int dx=key(a,SDL_SCANCODE_RIGHT)-key(a,SDL_SCANCODE_LEFT);
    int dy=key(a,SDL_SCANCODE_DOWN)-key(a,SDL_SCANCODE_UP);
    if(dx||dy){
        const Node *n=nodes+a->detail%8;
        int best=INT_MAX,id=-1;
        for(int i=0;i<8;i++){
            int x=nodes[i].col-n->col,y=nodes[i].row-n->row;
            if((dx&&x*dx<=0)||(dy&&y*dy<=0))continue;
            int score=dx?abs(x)*5+abs(y):abs(y)+abs(x)*7;
            if(score<best){id=i;best=score;}
        }
        if(id>=0)select_node(a,base+id);
    }
    bool path[8]={0};
    branch(age,a->detail,path);
    int sel=a->detail%8;
    for(int pass=0;pass<3;pass++)for(int i=0;i<8;i++){
        for(int j=0;j<3;j++){
            int p=techs[base+i].requires[j];
            if(p<0||tech_tier(p)!=age||(base+i==T_NETWORK&&p==T_CELLS))continue;
            int from=p%8;
            int layer=path[i]?2:from==sel?1:0;
            if(pass!=layer)continue;
            Color col=layer==2?GOLD:layer?CYAN:unlocked(a->g,base+i)?0x41888e:0x47617b;
            int bend=rects[from].x+w+gap/2;
            if(base+i==T_LATTICE&&p==T_SPIN)bend=rects[i].x-gap/2;
            connector(c,rects[from],rects[i],bend,col);
        }
    }
    for(int i=0;i<8;i++)node_card(a,rects[i],base+i,path[i]);
}

static void grants(App *a,Rect r,int t,StudyHit hit){
    int ids[ITEM_COUNT+B_COUNT],n=0;
    bool seen[ITEM_COUNT]={0};
    // Keep the search result first even if another route to the same
    // product appears earlier in the catalog or the list needs scrolling.
    if(hit.item&&recipes[hit.id].tech==t){
        ids[n++]=hit.id;
        seen[recipes[hit.id].out.id]=true;
    }else if(!hit.item&&hit.id&&machines[hit.id].tech==t)ids[n++]=-hit.id;
    bool pinned=n!=0;
    for(int k=1;k<B_COUNT;k++)if(machines[k].tech==t&&(!pinned||ids[0]!=-k))ids[n++]=-k;
    for(int i=0;i<recipe_count;i++){
        Id item=recipes[i].out.id;
        if(recipes[i].tech!=t||seen[item])continue;
        seen[item]=true;
        ids[n++]=i;
    }
    Canvas *c=&a->screen;
    if(!n){
        fit(c,r.x,r.y,r.w,BOLD,16,CYAN,"Upgrade applied when research finishes");
        return;
    }
    textf(c,r.x,r.y,BOLD,15,CYAN,"UNLOCKS   /   %d",n);
    r.y+=23;r.h-=23;
    int cols=r.w>=311&&!(pinned&&hit.item)?2:1;
    // Retain a 24 px icon, padding, gap and scrollbar before deciding
    // whether two columns will fit without truncating the names.
    for(int i=0;i<n;i++){
        int id=ids[i];
        const char *name=id<0?machines[-id].name:name_of(recipes[id].out.id);
        if(width(BOLD,13,name)>(r.w-14)/2-44){cols=1;break;}
    }
    Grid grid=industry_grid(a,r,n,cols,36,&a->scroll,-1);
    for(int i=grid.first;i<grid.last;i++){
        int id=ids[i];
        Rect row=industry_slot(grid,i);
        row.h=min_i(row.h,53);
        bool machine=id<0,match=pinned&&i==0;
        Id item=machine?0:match?hit.item:recipes[id].out.id;
        const char *name=machine?machines[-id].name:name_of(item);
        char source[128];
        if(match&&!machine){
            const Recipe *q=recipes+id;
            const char *station=machines[q->machine].name;
            if(item!=q->out.id)
                snprintf(source,sizeof source,"%s + %s   /   %s",name_of(q->out.id),name,station);
            if(item==q->out.id||width(BOLD,13,source)>row.w-39)
                snprintf(source,sizeof source,"%s   /   %s",name,station);
            name=source;
        }
        int size=min_i(min_i(row.h-3,36),max_i(24,row.w-width(BOLD,13,name)-15));
        int x=row.x+4,y=row.y+(row.h-size)/2;
        box(c,row.x,row.y,row.w,row.h,over(a,row)?UI_HOVER:match?0x34312c:UI_DARK);
        if(match)border(c,row.x,row.y,row.w,row.h,GOLD);
        if(machine)machine_art(c,-id,x,y,size,0,0,0,false,0);
        else icon(c,item,x,y,size);
        fit(c,x+size+7,row.y+(row.h-16)/2,row.w-size-15,BOLD,16,match?GOLD:machine?CYAN:WHITE,name);
        if(over(a,row)){
            if(machine)tip(a,name,"%s Click for build costs.",machines[-id].help);
            else if(item!=recipes[id].out.id)
                tip(a,name,"%s is a byproduct of %s. Click to see both outputs in Craft.",name_of(item),name_of(recipes[id].out.id));
            else tip(a,name_of(item),"Inspect the %s recipe in Craft.",machines[recipes[id].machine].name);
        }
        if(click(a,row)){
            industry_browse(a,machine?CONSTRUCT:FABRICATE,machine?-id:id,1);
            return;
        }
    }
}

static void study_detail(App *a,Rect r,int t,StudyHit hit){
    const Tech *tech=techs+t;
    Game *g=a->g;
    Canvas *c=&a->screen;
    panel_box(c,r,UI_SHEET,UI_EDGE);
    int x=r.x+14,y=r.y+11,w=r.w-28,bottom=r.y+r.h-13;
    char label[72];
    if(tech->seconds){
        snprintf(label,sizeof label,"%d s",tech->seconds);
        right_text(c,x+w,y+4,MONO,16,GOLD,label);
    }
    fit(c,x,y,w-48,BOLD,23,WHITE,tech->name);
    y+=33;
    int font=17;
    while(font>14&&wrap(NULL,0,0,w,REG,font,0,benefit(t))>64)font--;
    y+=wrap(c,x,y,w,REG,font,MUTED,benefit(t))+12;
    int deps=0,cost=0;
    for(int i=0;i<3;i++){
        if(tech->requires[i]>=0)deps++;
        if(tech->cost[i].n)cost++;
    }
    if(deps){
        text(c,x,y,BOLD,15,MUTED,"REQUIRES");
        y+=22;
        for(int i=0;i<deps;i++){
            int parent=tech->requires[i];
            int u=x+i*(w+4)/deps;
            Rect slot={u,y,x+(i+1)*(w+4)/deps-u-4,deps==3?42:34};
            Color col=unlocked(g,parent)?CYAN:WHITE;
            panel_box(c,slot,over(a,slot)?UI_HOVER:UI_DARK,over(a,slot)?GOLD:UI_EDGE);
            node_name(c,slot,techs[parent].name,col);
            if(over(a,slot))tip(a,techs[parent].name,"%s. %s",ages[tech_tier(parent)],benefit(parent));
            if(click(a,slot)){select_node(a,parent);return;}
        }
        y+=deps==3?54:46;
    }
    if(cost&&!unlocked(g,t)&&g->s.p.research!=t){
        text(c,x,y,BOLD,15,MUTED,"RESEARCH COST");
        right_text(c,x+w,y,BOLD,15,MUTED,"HELD / NEEDED");
        y+=20;
        int pitch=bound((bottom-y-131)/cost,29,41);
        for(int i=0;i<cost;i++){
            Rect row={x,y,w,pitch-1};
            stack_row(a,row,tech->cost[i],true);
            if(a->panel!=RESEARCH)return;
            y+=pitch;
        }
        y+=9;
    }
    int bh=r.h<480?39:44;
    grants(a,(Rect){x,y,w,bottom-bh-y-10},t,hit);
    if(a->panel==RESEARCH)research_action(a,(Rect){x,bottom-bh,w,bh},t);
}

enum {STUDY_NAME,BUILDING_NAME,PRODUCT_NAME,SECONDARY_NAME,PARTIAL_NAME,NO_STUDY=2*PARTIAL_NAME};
typedef struct {int rank; StudyHit hit;} StudyResult;

static void consider_study(StudyResult *best,const char *query,const char *name,int kind,StudyHit hit){
    int rank=kind+(strlen(query)==strlen(name)?0:PARTIAL_NAME);
    if(rank<best->rank&&matches(name,query))*best=(StudyResult){rank,hit};
}

// A study can unlock several recipes for the same material. List it once,
// prioritizing an exact match, then a primary output over a byproduct.
static int search_studies(App *a,Rect r,StudyHit *preview){
    StudyResult result[TECH_COUNT];
    int ids[TECH_COUNT],n=0;
    for(int t=0;t<TECH_COUNT;t++){
        result[t]=(StudyResult){.rank=NO_STUDY};
        consider_study(&result[t],a->search,techs[t].name,STUDY_NAME,(StudyHit){0});
    }
    for(int k=1;k<B_COUNT;k++)
        consider_study(&result[machines[k].tech],a->search,machines[k].name,BUILDING_NAME,(StudyHit){k,0});
    for(int i=0;i<recipe_count;i++){
        const Recipe *q=recipes+i;
        StudyResult *best=&result[q->tech];
        consider_study(best,a->search,name_of(q->out.id),PRODUCT_NAME,(StudyHit){i,q->out.id});
        if(q->by.n)consider_study(best,a->search,name_of(q->by.id),SECONDARY_NAME,(StudyHit){i,q->by.id});
    }
    for(int score=0;score<NO_STUDY;score++)
        for(int t=0;t<TECH_COUNT;t++)if(result[t].rank==score)ids[n++]=t;
    if(!n){industry_empty(a,r,"No matching study, machine or product.");return -1;}
    int delta=key(a,SDL_SCANCODE_DOWN)-key(a,SDL_SCANCODE_UP);
    bool changed=strcmp(a->industry->query,a->search)!=0;
    if(changed){
        snprintf(a->industry->query,sizeof a->industry->query,"%s",a->search);
        a->focus=a->filter=0;
    }
    int prior=a->focus;
    a->focus=bound(a->focus+delta,0,n-1);
    if(changed||prior!=a->focus)a->scroll=0;
    int pick=(key(a,SDL_SCANCODE_RETURN)||key(a,SDL_SCANCODE_KP_ENTER))?a->focus:-1;
    Canvas *c=&a->screen;
    Grid g=industry_grid(a,r,n,1,56,&a->filter,delta||changed?a->focus:-1);
    for(int j=g.first;j<g.last;j++){
        Rect row=industry_slot(g,j);
        int t=ids[j],y=row.y+row.h/2;
        if(industry_tile(a,row,j==a->focus))pick=j;
        tech_image(a,t,row.x+7,y-20,40);
        fit(c,row.x+61,y-22,row.w-166,BOLD,18,WHITE,techs[t].name);
        StudyHit hit=result[t].hit;
        const char *age=ages[tech_tier(t)];
        char note[168];
        if(hit.item){
            const Recipe *q=recipes+hit.id;
            snprintf(note,sizeof note,"%s   /   %s   /   %s%s",age,machines[q->machine].name,
                     name_of(hit.item),hit.item==q->out.id?"":" (byproduct)");
            if(over(a,row)&&hit.item!=q->out.id)
                tip(a,name_of(hit.item),"%s produces %d %s with %d %s.",machines[q->machine].name,
                    q->by.n,name_of(hit.item),q->out.n,name_of(q->out.id));
        }else if(hit.id)snprintf(note,sizeof note,"%s   /   %s",age,machines[hit.id].name);
        else snprintf(note,sizeof note,"%s",age);
        fit(c,row.x+61,y+2,row.w-166,REG,16,MUTED,note);
        NodeState s=state(a,t);
        right_text(c,row.x+row.w-13,y-10,BOLD,16,accents[s],states_text[s]);
    }
    int t=ids[pick>=0?pick:a->focus];
    *preview=result[t].hit;
    if(pick>=0){
        select_node(a,t);
        a->industry->study_hit=*preview;
    }
    return t;
}

void research_panel(App *a,Rect area){
    if(a->sub==7){study_panel(a,area);return;}
    int age=a->age;
    Rect r=age_tabs(a,area);
    if(age!=a->age||a->detail<0||a->detail>=TECH_COUNT||tech_tier(a->detail)!=a->age)
        select_node(a,first_study(a->g,a->age));
    a->last_study=a->detail+1;
    int left=r.w*63/100;
    Canvas *c=&a->screen;
    bool program=!a->g->s.p.sandbox&&(unlocked(a->g,T_ELECTRIC)||a->age>=2);
    int end=r.x+left;
    if(program){
        if(button(a,(Rect){end-106,r.y,106,36},"Program",CYAN,a->g->s.p.studies.running)){
            study_view(a,a->detail);return;
        }
        end-=114;
    }
    if(*a->search){
        if(button(a,(Rect){end-92,r.y,92,36},"Tree",GOLD,false))select_node(a,a->detail);
        end-=100;
    }else{
        int known=0;
        for(int i=0;i<8;i++)known+=unlocked(a->g,8*a->age+i);
        char number[40];snprintf(number,sizeof number,"%d / 8 known",known);
        right_text(c,end-9,r.y+10,MONO,15,CYAN,number);
        end-=124;
    }
    search_field(a,(Rect){r.x,r.y,end-r.x-4,36},"Study, machine or product");
    Rect map={r.x,r.y+47,left,r.h-47};
    Rect info={r.x+left+13,r.y,r.w-left-13,r.h};
    if(a->search[0]){
        StudyHit preview={0};
        int t=search_studies(a,map,&preview);
        if(t>=0)study_detail(a,info,t,preview);
        else industry_empty(a,info,"Try a product or a byproduct such as Ash.");
    }else{
        graph(a,map);
        study_detail(a,info,a->detail,a->industry->study_hit);
    }
}
