#include "contracts.h"
#include "procure.h"
#include "drones.h"

static void line(Game *g,FactoryQuote *q,Id id,int machine,int batch,int target,int crew,int moves,int once){
    Progress *p=&g->s.p;
    int ri=-1,index=-1;
    for(int i=0;i<recipe_count;i++){
        Recipe *r=&recipes[i];
        if(r->out.id==id&&r->machine==machine&&r->out.n==batch){ri=i;break;}
    }
    if(ri<0){q->error="No matching factory recipe";return;}
    for(int i=0;i<p->order_count;i++)
        if(recipes[p->orders[i].recipe].out.id==id){index=i;break;}
    MineRule rule={min_i(wing_limit(g),crew),moves,once};
    bool changed=false;
    if(index<0)q->created++;
    else{
        Order previous=p->orders[index];
        MineRule old=p->mine_rules[index];
        changed=previous.recipe!=ri||previous.target!=target||previous.paused||
            old.crew!=rule.crew||old.moves!=rule.moves||old.once!=rule.once;
        q->changed+=changed;
    }
    q->lines[q->count++]=(FactoryLine){{ri,target,0},rule,index,changed};
    if(!q->research){
        if(!unlocked(g,recipes[ri].tech))q->research=recipes[ri].tech;
        else if(!unlocked(g,machines[machine].tech))q->research=machines[machine].tech;
    }
    if(target>storage_capacity(g,id))q->error="Add storage or choose a smaller target";
}

FactoryQuote quote_factory(Game *g,int plan,int quantity){
    FactoryQuote q={0};
    if(plan<0||plan>=FACTORY_COUNT||quantity<1||quantity>100000000){
        q.error="Choose a valid factory and target";
        return q;
    }
    int tech[]={T_LOGISTICS,T_NETWORK,T_DRONES,T_QUANTUM};
    for(int i=0;i<COUNT(tech);i++)if(!unlocked(g,tech[i])){q.research=tech[i];break;}
    if(plan==PACK_REFINERY)line(g,&q,P_BATTERY,B_ASSEMBLER,20,quantity,32,16,0);
    else{
        line(g,&q,P_BATTERY,B_ASSEMBLER,20,64,256,64,0);
        line(g,&q,M_SAWDUST,B_CRUSHER,10,320,256,64,0);
        line(g,&q,P_DRONE,B_CHIP,12,quantity,256,64,1);
    }
    if(g->s.p.sandbox||g->w.terrain!=PLANET)q.error="Available in a planetary expedition";
    else if(q.research)q.error="Research required";
    else if(g->s.p.order_count+q.created>order_limit(g))q.error="Free a stock order slot in Dispatch";
    return q;
}

const char *start_factory(Game *g,int plan,int quantity){
    FactoryQuote q=quote_factory(g,plan,quantity);
    if(q.error)return q.error;
    // Nothing can advance between this preflight and the last assignment.
    // Preserve every unrelated rule, queue entry and reserve setting.
    Progress *p=&g->s.p;
    Order original[MAX_TARGETS];
    MineRule rules[MAX_TARGETS];
    int count=p->order_count;
    memcpy(original,p->orders,sizeof original);
    memcpy(rules,p->mine_rules,sizeof rules);
    for(int i=0;i<q.count;i++){
        FactoryLine l=q.lines[i];
        const char *error=order_set(g,l.job.recipe,l.job.target);
        int slot=l.index<0?p->order_count-1:l.index;
        if(!error)error=mine_order(g,slot,l.rule.crew,l.rule.moves);
        if(error){
            memcpy(p->orders,original,sizeof original);
            memcpy(p->mine_rules,rules,sizeof rules);
            p->order_count=count;
            return error;
        }
        p->mine_rules[slot].once=l.rule.once;
    }
    return NULL;
}
