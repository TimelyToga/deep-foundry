#define _POSIX_C_SOURCE 200809L
#include "freight.h"
#include "boreline.h"
#include <time.h>
#include <unistd.h>

#define CHECK(t) do{if(!(t)){fprintf(stderr,"Freight line %d: %s\n",__LINE__,#t);return false;}}while(0)

static void fresh(Game *g){
    game_free(g);
    game_init(g,2177,EMPTY,false);
    g->silent=true;
    g->s.p.tier=1;
    memset(g->s.p.tech,1,T_BORE+1);
}
static Building *site(Game *g,int kind,int tile,int dir){
    for(int i=0;i<3;i++){
        Stack part=machines[kind].cost[i];
        if(part.id)gain(g,part.id,part.n);
    }
    return place(g,kind,tile*TILE,0,dir,false);
}
static void run(Game *g,int ticks){
    while(ticks--)tick_freight(g);
}

// Pay the normal costs, cut real cells, transport on the belt and deliver
// through tick_game. Two available steam must suffice for 65 units of ore.
static bool production(Game *g,const char *path){
    fresh(g);
    Building *b=site(g,B_DRILL,5,0),*belt=site(g,B_BELT,4,2),*box=site(g,B_CRATE,3,2);
    CHECK(b&&belt&&box&&site(g,B_ASSEMBLER,0,0));
    b->filter=belt->filter=box->filter=M_CU_ORE;
    rect_cells(&g->w,96,7,32,2,M_CU_ORE);
    put(&g->w,128,8,cell(M_CU_ORE));
    rect_cells(&g->w,20,0,28,2,M_STONE);
    CHECK(stock_add(b,M_STEAM,9)==9);
    Progress *p=&g->s.p;
    gain(g,M_STEAM,2);
    p->reserve_steam=8;
    CHECK(!spare_steam(g)&&!freight_enabled(g));
    set_freight(g,true);
    for(int i=0;i<240;i++)tick_game(g,0,0,false);
    CHECK(freight_waiting(g,M_CU_ORE)>0&&!inventory(g,M_CU_ORE));
    CHECK(inventory(g,M_STEAM)==2&&!p->bore_shipping_steam);
    CHECK(save_game(g,path)&&load_game(g,path));
    CHECK(freight_enabled(g)&&p->reserve_steam==8);
    for(int i=0;i<400;i++)tick_game(g,0,0,false);
    CHECK(p->drilled==65&&p->conveyed==65&&p->harvested[M_CU_ORE]==65);
    CHECK(!p->made[M_CU_ORE]&&!p->delivered&&!freight_waiting(g,0));
    CHECK(p->bore_shipped==65&&p->bore_shipping_steam==2);
    CHECK(!inventory(g,M_STEAM)&&inventory(g,M_CU_ORE)==65);
    CHECK(save_game(g,path)&&load_game(g,path));
    CHECK(p->bore_shipped==65&&p->bore_shipping_steam==2);
    return true;
}

static bool gates(Game *g){
    fresh(g);
    Progress *p=&g->s.p;
    Building *b=site(g,B_DRILL,5,0),*belt=site(g,B_BELT,4,2),*box=site(g,B_CRATE,3,2);
    Building *other=site(g,B_CRATE,6,0);
    CHECK(b&&belt&&box&&other);
    b->filter=belt->filter=M_COAL;
    CHECK(stock_add(box,M_COAL,64)==64&&stock_add(box,M_WOOD,5)==5);
    CHECK(stock_add(other,M_COAL,80)==80);
    CHECK(stock_add(b,M_COAL,3)==3&&stock_add(belt,M_COAL,4)==4);
    gain(g,M_STEAM,1);
    p->tech[T_LOGISTICS]=false;set_freight(g,true);CHECK(!p->bore_freight);
    p->tech[T_LOGISTICS]=true;p->sandbox=true;set_freight(g,true);CHECK(!p->bore_freight);
    p->sandbox=false;run(g,100);CHECK(!p->bore_shipped);
    set_freight(g,true);run(g,100);
    CHECK(freight_enabled(g)&&!p->bore_shipped&&strstr(freight_status(g),"assembler"));
    Building *a=site(g,B_ASSEMBLER,0,0);
    CHECK(a);
    a->fraction=0;run(g,80);CHECK(!p->bore_shipped);
    a->fraction=100;
    Building *all[]={a,b,belt,box};
    for(int i=0;i<COUNT(all);i++){
        Building *m=all[i];
        run(g,29);
        m->status=PAUSED;run(g,60);m->status=IDLE;
        m->ghost=true;run(g,60);m->ghost=false;
        m->disabled=true;run(g,60);m->disabled=false;
        CHECK(!p->bore_shipped&&inventory(g,M_STEAM)==1);
    }
    belt->dir=1;run(g,50);belt->dir=2;
    box->filter=M_WOOD;run(g,50);box->filter=0;
    belt->filter=0;run(g,50);belt->filter=M_COAL;
    b->filter=0;run(g,50);b->filter=M_COAL;
    CHECK(!p->bore_shipped&&freight_waiting(g,0)==64&&!freight_waiting(g,M_WOOD));
    run(g,29);set_freight(g,false);run(g,100);
    CHECK(!p->bore_shipped&&stock_count(box,M_COAL)==64);
    set_freight(g,true);run(g,29);CHECK(!p->bore_shipped);
    run(g,1);
    CHECK(p->bore_shipped==64&&!inventory(g,M_STEAM)&&!stock_count(box,M_COAL));
    CHECK(stock_count(box,M_WOOD)==5&&stock_count(other,M_COAL)==80);
    CHECK(stock_count(b,M_COAL)==3&&stock_count(belt,M_COAL)==4);
    CHECK(stock_add(box,M_COAL,1)==1);
    run(g,600);CHECK(p->bore_shipped==64&&stock_count(box,M_COAL)==1);
    gain(g,M_STEAM,1);run(g,29);
    CHECK(stock_take(box,M_COAL,1)==1);
    run(g,300);CHECK(inventory(g,M_STEAM)==1&&p->bore_shipped==64);
    return true;
}

static bool mixed(Game *g){
    fresh(g);
    Building *b=site(g,B_DRILL,5,0),*belt=site(g,B_BELT,4,2),*box=site(g,B_CRATE,3,2);
    Building *c=site(g,B_DRILL,1,2),*lane=site(g,B_BELT,2,0),*a=site(g,B_ASSEMBLER,0,0);
    CHECK(b&&belt&&box&&c&&lane&&a);
    a->fraction=100;
    b->filter=belt->filter=c->filter=lane->filter=M_COAL;
    CHECK(stock_add(box,M_COAL,46)==46&&stock_add(box,M_CU_ORE,40)==40);
    CHECK(freight_waiting(g,0)==46);
    c->filter=lane->filter=M_CU_ORE;
    CHECK(freight_waiting(g,0)==86&&freight_waiting(g,M_CU_ORE)==40);
    Progress *p=&g->s.p;
    gain(g,M_STEAM,2);
    gain(g,M_COAL,storage_capacity(g,M_COAL)-24);
    set_freight(g,true);
    run(g,30);
    CHECK(p->bore_shipped==64&&inventory(g,M_CU_ORE)==40&&inventory(g,M_STEAM)==1);
    CHECK(!free_space(g,M_COAL)&&freight_waiting(g,0)==22);
    run(g,600);CHECK(p->bore_shipped==64&&inventory(g,M_STEAM)==1);
    p->amount[M_COAL]-=22;
    run(g,31);
    CHECK(!freight_waiting(g,0)&&!inventory(g,M_STEAM)&&p->bore_shipped==86);
    // Slow arrivals should neither pay per unit nor wait forever. Even at
    // one unit every 20 ticks, the partial load leaves after 18 seconds.
    gain(g,M_STEAM,1);
    for(int i=0;i<539;i++){
        if(!(i%20))CHECK(stock_add(box,M_CU_ORE,1)==1);
        tick_freight(g);
    }
    CHECK(freight_waiting(g,M_CU_ORE)==27&&inventory(g,M_STEAM)==1);
    tick_freight(g);
    CHECK(!freight_waiting(g,0)&&!inventory(g,M_STEAM)&&p->bore_shipped==113);
    return true;
}

static bool scale(Game *g){
    fresh(g);
    g->s.used=MAX_BUILDINGS;
    Building *sites=g->s.buildings;
    for(int i=0;i<MAX_BUILDINGS;i++)sites[i]=(Building){
        .x=i*TILE,.kind=B_CRATE,.recipe=-1,.fraction=100};
    sites[MAX_BUILDINGS-1].kind=B_ASSEMBLER;
    for(int j=0;j<64;j++){
        Building *b=sites+1024*j;
        b->kind=B_DRILL;b->dir=2;
        b[1].kind=B_BELT;
        b->filter=b[1].filter=M_COAL;
        CHECK(stock_add(&b[2],M_COAL,1)==1);
    }
    rebuild_sites(g);
    gain(g,M_STEAM,2);
    set_freight(g,true);
    run(g,1);
    CHECK(g->freight_assembler==1024&&!g->freight_count);
    run(g,62);
    CHECK(!g->freight_count&&freight_waiting(g,0)==64);
    run(g,1);
    CHECK(g->freight_count==1&&g->s.p.freight_cursor==1024);
    run(g,63);
    CHECK(g->s.p.bore_shipped==64&&!freight_waiting(g,0)&&inventory(g,M_STEAM)==1);
    clock_t start=clock();
    run(g,1000);
    printf("Freight: %d sites, %.3f CPU ms per idle tick.\n",MAX_BUILDINGS,1000.*(clock()-start)/CLOCKS_PER_SEC/1000);
    CHECK(inventory(g,M_STEAM)==1);
    return true;
}

int test_freight(void){
    char path[]="/tmp/starfall-freight-XXXXXX";
    int f=mkstemp(path);
    if(f<0)return 1;
    close(f);
    Game *g=calloc(1,sizeof *g);
    bool ok=g&&production(g,path)&&gates(g)&&mixed(g)&&scale(g);
    if(g)game_free(g);
    free(g);unlink(path);
    return !ok;
}
