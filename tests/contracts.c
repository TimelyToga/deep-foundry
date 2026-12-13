#define _POSIX_C_SOURCE 200809L
#include "contracts.h"
#include "drones.h"
#include "procure.h"
#include <unistd.h>

#define CHECK(ok) do{if(!(ok)){fprintf(stderr,"Factory orders line %d: %s\n",__LINE__,#ok);return false;}}while(0)

static bool orders(Game *g){
    game_init(g,2177,PLANET,false);
    g->silent=true;
    Progress *p=&g->s.p;
    CHECK(start_factory(g,-1,5)&&start_factory(g,PACK_REFINERY,0));
    FactoryQuote q=quote_factory(g,DRONE_FOUNDRY,384);
    CHECK(q.error&&q.research&&!p->order_count&&q.count==3);
    p->tier=TIERS-1;memset(p->tech,1,sizeof p->tech);p->reserve_packs=4;
    gain(g,P_DRONE,24);gain(g,P_BATTERY,6);
    Progress prior=*p;
    CHECK(start_factory(g,DRONE_FOUNDRY,24576));
    CHECK(!memcmp(p,&prior,sizeof prior)); // Too little storage
    q=quote_factory(g,DRONE_FOUNDRY,384);
    CHECK(!q.error&&q.created==3&&!q.changed&&q.count==3);
    CHECK(!memcmp(p,&prior,sizeof prior)&&!start_factory(g,PACK_REFINERY,32));
    CHECK(p->order_count==1&&p->orders[0].target==32&&p->mine_rules[0].moves==16);
    CHECK(mine_order(g,-1,8,4)&&mine_order(g,1,8,4)&&mine_order(g,0,-1,0));
    CHECK(mine_order(g,0,8,65)&&mine_order(g,0,wing_limit(g)+1,0));
    CHECK(!mine_order(g,0,8,-64));
    p->orders[0].paused=1;
    CHECK(mine_order(g,0,12,0)&&p->mine_rules[0].moves==-64);
    q=quote_factory(g,DRONE_FOUNDRY,384);
    CHECK(q.changed==1&&q.created==2&&q.lines[0].changed);
    CHECK(!start_factory(g,DRONE_FOUNDRY,384));
    CHECK(p->order_count==3&&!p->orders[0].paused&&p->orders[0].target==64);
    CHECK(p->mine_rules[0].moves==64&&p->mine_rules[2].once&&p->orders[2].target==384);
    CHECK(inventory(g,P_DRONE)==24&&inventory(g,P_BATTERY)==6&&!g->s.job_count&&!p->shipments);
    q=quote_factory(g,DRONE_FOUNDRY,384);
    CHECK(!q.changed&&!q.created&&!q.error);
    CHECK(!mine_order(g,2,32,-4));
    g->stock_hold[2]="Waiting";
    order_clear(g,1);
    CHECK(p->order_count==2&&p->orders[1].target==384&&p->mine_rules[1].crew==32&&p->mine_rules[1].once);
    CHECK(p->mine_rules[1].moves==-4&&!p->mine_rules[2].moves&&!p->mine_rules[2].crew);
    CHECK(g->stock_hold[1]&&!g->stock_hold[2]&&dispatch_valid(g));
    int ri=p->orders[1].recipe;
    CHECK(!order_set(g,ri,384)&&p->mine_rules[1].crew==32);
    CHECK(!order_set(g,ri,768)&&!p->mine_rules[1].crew&&!p->mine_rules[1].moves&&!p->mine_rules[1].once);
    CHECK(!mine_order(g,1,8,16));
    p->mine_rules[1].moves=65;CHECK(!dispatch_valid(g));
    p->mine_rules[1].moves=-4;p->mine_rules[1].once=2;CHECK(!dispatch_valid(g));
    p->mine_rules[1].once=1;
    p->mine_rules[2].crew=1;CHECK(!dispatch_valid(g));p->mine_rules[2].crew=0;
    // A held pack counts towards stock, and cannot be spent on a job.
    CHECK(!order_set(g,p->orders[0].recipe,6)&&p->reserve_packs==4);
    CHECK(dispatch_issue(g,p->orders[0])==D_STOCKED&&!p->shipments);
    CHECK(!start_factory(g,DRONE_FOUNDRY,384));
    p->mine_next=2;
    char path[]="/tmp/starfall-contracts-XXXXXX";
    int fd=mkstemp(path);CHECK(fd>=0);close(fd);
    prior=*p;
    bool ok=save_game(g,path)&&load_game(g,path);
    unlink(path);
    CHECK(ok&&!memcmp(p,&prior,sizeof prior));
    // Paused stock orders must not schedule new jobs or crews.
    for(int i=0;i<p->order_count;i++)p->orders[i].paused=1;
    for(int i=0;i<24;i++)tick_game(g,0,0,false);
    CHECK(!p->shipments&&!g->s.job_count&&!returning_drones(g)&&!g->stock_hold[1]);
    order_clear(g,0);
    CHECK(p->order_count==2&&p->mine_rules[0].once);
    p->orders[0].paused=0;
    gain(g,P_DRONE,360);
    tick_dispatch(g);
    CHECK(p->orders[0].paused&&!g->s.job_count);
    p->amount[P_DRONE]--;
    tick_dispatch(g);tick_dispatch(g);
    CHECK(p->orders[0].paused&&g->order_status[0]==D_HOLD);
    // A full order list must leave the old measurement and targets alone.
    for(int i=0;i<recipe_count&&p->order_count<MAX_TARGETS;i++)
        if(recipes[i].machine&&recipes[i].out.id!=P_BATTERY&&recipes[i].out.id!=P_DRONE)
            CHECK(!order_set(g,i,8));
    CHECK(p->order_count==MAX_TARGETS);
    prior=*p;
    CHECK(start_factory(g,DRONE_FOUNDRY,384)&&!memcmp(p,&prior,sizeof prior));
    return true;
}

int test_contracts(void){
    Game *g=calloc(1,sizeof *g);
    bool ok=g&&orders(g);
    if(g)game_free(g);
    free(g);
    return !ok;
}
