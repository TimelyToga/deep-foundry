#include "studies.h"

// Only the requested goal is durable. Rebuild the list from the tech graph
// so a manual detour, an in-flight payment or a reload cannot charge twice.
int studies_age(int goal){
    if(goal<=T_FREE||goal>=STUDY_GOALS)return -1;
    return goal<TECH_COUNT?tech_tier(goal):(goal-STUDY_HUB)%TIERS;
}

static void append(const Progress *p,int id,bool *seen,Curriculum *out){
    if(id<=T_FREE||id>=TECH_COUNT||p->tech[id]||seen[id])return;
    seen[id]=true;
    const Tech *t=&techs[id];
    for(int j=0;j<COUNT(t->requires);j++)append(p,t->requires[j],seen,out);
    out->ids[out->count++]=id;
    if(id==p->research){
        out->seconds+=p->research_left/30+(p->research_left%30!=0);
        return;
    }
    for(int j=0;j<COUNT(t->cost);j++){
        Stack s=t->cost[j];
        out->cost[s.id]+=s.n;
    }
    out->seconds+=t->seconds;
}
void studies_plan(Game *g,int goal,Curriculum *out){
    memset(out,0,sizeof *out);
    int age=studies_age(goal);
    if(age<0)return;
    const Progress *p=&g->s.p;
    bool seen[TECH_COUNT]={0};
    if(goal<TECH_COUNT)append(p,goal,seen,out);
    else if(goal<STUDY_AGE){
        for(int j=0;j<COUNT(stages[age].requires);j++)append(p,stages[age].requires[j],seen,out);
    }else{
        for(int t=1;t<TECH_COUNT;t++)if(tech_tier(t)==age)append(p,t,seen,out);
    }
}

int studies_next(Game *g){
    Progress *p=&g->s.p;
    if(!p->studies.running)return 0;
    if(p->research)return p->research;
    Curriculum plan;
    studies_plan(g,p->studies.goal,&plan);
    return plan.ids[0];
}

bool studies_can_mine(const Game *g){
    const Progress *p=&g->s.p;
    return g->w.terrain==PLANET&&!p->sandbox&&p->tech[T_DRONES]&&p->tech[T_QUANTUM];
}

bool studies_valid(const Game *g){
    const Progress *p=&g->s.p;
    const Studies *s=&p->studies;
    if(p->study_mine&&(p->study_mine!=1||!s->running||!s->craft||!studies_can_mine(g)))return false;
    if(!s->running)return !s->goal&&!s->craft&&!s->managed&&!s->credit;
    int age=studies_age(s->goal);
    if(s->running!=1||p->sandbox||!p->tech[T_ELECTRIC]||!p->tech[T_STUDY]||age<0||age>p->tier)return false;
    if((unsigned)s->managed>1||(unsigned)s->craft>1||(unsigned)s->credit>=100)return false;
    return s->managed?p->research>0:!s->credit;
}

int studies_computer(const Game *g){
    int k=g->computer-1;
    if(g->power_dirty||k<0||k>=g->s.used||!g->study_rate)return -1;
    const Building *b=&g->s.buildings[k];
    return b->kind==B_COMPUTER&&!b->ghost&&!b->disabled&&b->fraction?k:-1;
}
int studies_speed(const Game *g){return studies_computer(g)<0?0:g->study_rate;}

const char *studies_block(Game *g,int goal){
    Progress *p=&g->s.p;
    if(p->sandbox)return "All studies are available in Sandbox";
    if(p->studies.running)return "Stop the current program first";
    int age=studies_age(goal);
    if(age<0)return "Choose a goal";
    if(age>p->tier)return "Advance the Hub to this age";
    if(!p->tech[T_ELECTRIC])return "Study A wheel of steam";
    if(!p->tech[T_STUDY]||!g->placed[B_LAB])return "Build a research bench";
    if(!g->placed[B_COMPUTER])return "Build a research mainframe";
    Curriculum plan;
    studies_plan(g,goal,&plan);
    return plan.count?NULL:"All studies complete";
}

static void clear_status(Game *g){
    g->study_status=D_IDLE;
    g->study_recipe=-1;
    g->study_hold=NULL;
    g->study_fix=g->study_item=g->study_station=0;
}
bool studies_start(Game *g,int goal,bool craft){
    if(studies_block(g,goal))return false;
    g->s.p.studies=(Studies){.goal=goal,.running=1,.craft=craft};
    g->s.p.study_mine=0;
    clear_status(g);
    return true;
}
bool studies_start_mining(Game *g,int goal){
    if(!studies_can_mine(g)||!studies_start(g,goal,true))return false;
    g->s.p.study_mine=1;
    return true;
}
void studies_stop(Game *g){
    g->s.p.studies=(Studies){0};
    g->s.p.study_mine=0;
    clear_status(g);
}

int studies_work(Game *g){
    Studies *s=&g->s.p.studies;
    if(!s->managed)return 1;
    int units=s->credit+studies_speed(g);
    s->credit=units%100;
    return units/100;
}
static bool funded(Game *g,int t){
    const Tech *tech=&techs[t];
    for(int i=0;i<COUNT(tech->cost);i++){
        Stack s=tech->cost[i];
        if(automation_stock(g,s.id)<s.n)return false;
    }
    return true;
}
const char *studies_status(Game *g){
    Progress *p=&g->s.p;
    if(!p->studies.running)return "No program active";
    if(p->research&&!p->studies.managed)return "Finishing manual study";
    if(!g->placed[B_COMPUTER])return "Rebuild the mainframe";
    if(!studies_speed(g))return "Power the mainframe";
    if(!has_lab(g))return first_machine(g,B_LAB)?"Waiting for a free bench":"Build or enable a research bench";
    if(p->research)return "Studying";
    int t=studies_next(g);
    if(!t)return "Program complete";
    if(funded(g,t))return "Waiting for a free bench";
    if(!p->studies.craft)return "Waiting for materials";
    if(p->study_mine&&g->study_hold)return g->study_hold;
    switch(g->study_status){
    case D_RUNNING:return "Preparing parts";
    case D_LINK:return "Select Dispatch on a machine";
    case D_BUSY:return "Waiting for a free station";
    case D_STATION:return "Build the missing station";
    case D_FUEL:return p->tech[T_NETWORK]?"Need spare cell packs":"Need steam for freight";
    case D_ASSEMBLER:return "Build or enable an assembler";
    case D_FULL:return "Make room in storage";
    case D_OFF:return "Check station power";
    default:return "Waiting for ingredients";
    }
}

void studies_tick(Game *g){
    Progress *p=&g->s.p;
    if(!p->studies.running||p->research)return;
    int t=studies_next(g);
    if(!t){
        studies_stop(g);
        notice(g,0x95ecaa,"Research program complete. Check the Hub or choose the next goal.");
        return;
    }
    if(!studies_speed(g)||!has_lab(g))return;
    if(funded(g,t)){
        if(research(g,t)){
            p->studies.managed=1;
            clear_status(g);
        }
    }else if(p->studies.craft&&p->elapsed%6==0){
        g->study_status=studies_order(g,t);
    }
}
