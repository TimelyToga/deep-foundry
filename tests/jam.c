#define _POSIX_C_SOURCE 200809L
#include "procure.h"
#include <unistd.h>

#define CHECK(t) do{if(!(t)){fprintf(stderr,"Jam line %d: %s\n",__LINE__,#t);return false;}}while(0)

static void step(Game *g){
    for(int i=0;i<12;i++)tick_game(g,0,0,false);
}

static bool blocked(Game *g,const Building *b,const char *text){
    const char *why=plan_obstruction(g,b);
    return why&&strstr(why,text);
}

static bool recover(Game *g,const char *path){
    game_init(g,2177,EMPTY,false);
    g->silent=true;
    g->focus_rx=g->focus_ry=48;
    Progress *p=&g->s.p;
    p->tier=4;
    memset(p->tech,1,T_DRONES+1);
    // A remote depot was clear when placed. Obsidian arrived before its parts.
    Building *b=place(g,B_DEPOT,-16,1328,2,true);
    CHECK(b&&b->ghost&&!plan_obstruction(g,b)&&order_clearance(g,b,true));
    b->filter=M_CU_ORE;
    CHECK(want_level(g,b,2));
    rect_cells(&g->w,-16,1328,7,1,M_OBSIDIAN);
    gain(g,P_DRONE,1);gain(g,P_BOARD,2);gain(g,P_FRAME,2);
    gain(g,P_BATTERY,4);p->reserve_packs=4;
    step(g);
    CHECK(b->ghost&&!excavating(b)&&!g->excavations);
    uint64_t changed=g->w.changed;
    Building before=*b;
    CHECK(blocked(g,b,"Obsidian")&&!order_clearance(g,b,false));
    CHECK(!memcmp(&before,b,sizeof before)&&changed==g->w.changed&&!g->excavations);
    CHECK(!order_clearance(g,b,true)&&order_clearance(g,b,true));
    CHECK(g->plans==1&&g->excavations==1&&g->upgrades==1&&changed==g->w.changed);
    CHECK(save_game(g,path)&&load_game(g,path));
    b=building_at(g,-16,1328);
    CHECK(excavating(b)&&g->excavations==1&&target_level(g,b)==2);
    SupplyBill bill;
    supply_bill(g,&bill);
    CHECK(bill.fuel==1&&shortfall(g,&bill,P_BATTERY)==1);
    step(g);
    CHECK(blocked(g,b,"reserve")&&inventory(g,P_BATTERY)==4&&!inventory(g,M_OBSIDIAN));
    gain(g,P_BATTERY,1);
    gain(g,M_OBSIDIAN,storage_capacity(g,M_OBSIDIAN)-6);
    Id shortage;
    CHECK(plan_status(g,b,&shortage)&&shortage==M_OBSIDIAN&&b->progress==P_BATTERY);
    CHECK(blocked(g,b,"room"));
    step(g);
    CHECK(b->progress==M_OBSIDIAN&&inventory(g,P_BATTERY)==5&&!p->harvested[M_OBSIDIAN]);
    CHECK(matter(&g->w,-16,1328)==M_OBSIDIAN&&inventory(g,P_DRONE)==1);
    p->amount[M_OBSIDIAN]--;
    CHECK(!plan_obstruction(g,b));
    step(g);
    CHECK(!b->ghost&&b->dir==2&&b->filter==M_CU_ORE&&target_level(g,b)==2);
    CHECK(g->placed[B_DEPOT]==1&&!g->plans&&!g->excavations&&!plan_obstruction(g,b));
    CHECK(!inventory(g,P_DRONE)&&!inventory(g,P_BOARD)&&!inventory(g,P_FRAME));
    CHECK(inventory(g,P_BATTERY)==4&&p->excavation_credit==3&&p->cleared_sites==1);
    CHECK(p->harvested[M_OBSIDIAN]==7&&matter(&g->w,-16,1328)==M_FRAME);
    CHECK(order_clearance(g,b,true)&&save_game(g,path)&&load_game(g,path));
    CHECK(!g->excavations&&g->upgrades==1&&p->excavation_credit==3);
    return true;
}

static bool limits(Game *g){
    game_free(g);
    game_init(g,2177,EMPTY,false);
    g->silent=true;
    Progress *p=&g->s.p;
    p->tech[T_LOGISTICS]=true;
    Building *b=queue_plan_site(g,B_BELT,32,16,0,0,false);
    CHECK(b);
    put(&g->w,32,16,cell(M_WATER));
    CHECK(!plan_obstruction(g,b)&&order_clearance(g,b,true)); // fits on the roof
    put(&g->w,33,16,cell(M_OBSIDIAN));
    p->tier=3;
    CHECK(blocked(g,b,"Obsidian")&&order_clearance(g,b,true)); // no Servo control
    p->tech[T_ROBOTICS]=true;
    p->tier=2;
    CHECK(blocked(g,b,"grade 3")&&order_clearance(g,b,true)); // out of grade
    p->tier=3;
    g->s.bot.x=800;
    CHECK(order_clearance(g,b,true)); // out of reach
    g->s.bot.x=38;
    Building copy=*b;
    CHECK(order_clearance(g,&copy,true)&&!g->excavations);
    CHECK(!order_clearance(g,b,true)&&remove_building(g,b));
    CHECK(!g->plans&&!g->excavations&&!p->cleared_sites&&!inventory(g,M_OBSIDIAN));
    CHECK(matter(&g->w,33,16)==M_OBSIDIAN&&inventory(g,M_WOOD)==32);
    return true;
}

int test_jam(void){
    char path[]="/tmp/starfall-jam-XXXXXX";
    int fd=mkstemp(path);
    if(fd<0)return 1;
    close(fd);
    Game *g=calloc(1,sizeof *g);
    bool ok=g&&recover(g,path)&&limits(g);
    if(g)game_free(g);
    free(g);unlink(path);
    return !ok;
}
