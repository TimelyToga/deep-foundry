#define _POSIX_C_SOURCE 200809L
#include "boreline.h"
#include <unistd.h>

#define CHECK(x) do{if(!(x)){fprintf(stderr,"Bore line %d: %s\n",__LINE__,#x);return false;}}while(0)

static void start(Game *g,int terrain,int steam){
    game_init(g,2177,terrain,false);
    g->silent=true;
    memset(g->s.p.tech,1,T_BORE+1);
    g->s.p.tier=1;
    gain(g,P_GUIDE,3);gain(g,P_PUMP,3);gain(g,P_PISTON,6);
    gain(g,M_WOOD,10);gain(g,M_STEAM,steam);
}
static void run(Game *g,int ticks){while(ticks--)tick_factory(g);}

static bool starter(Game *g,const char *path){
    start(g,PLANET,128);
    Id ores[]={M_CU_ORE,M_COAL,M_SN_ORE};
    int expected[]={38,47,37};
    BorePlan p[3];
    g->s.p.tech[T_BORE]=false;
    bore_plan(g,M_CU_ORE,p);
    CHECK(p->blocked&&bore_build(g,p)&&!g->s.used);
    g->s.p.tech[T_BORE]=true;
    g->view_x=123456;g->view_y=333;g->remote_view=true;
    for(int i=0;i<3;i++){
        uint64_t changed=g->w.changed;
        int steam=inventory(g,M_STEAM);
        bore_plan(g,ores[i],p+i);
        CHECK(!p[i].blocked&&p[i].ore==expected[i]&&changed==g->w.changed);
        CHECK(p[i].fuel==(p[i].ore+7)/8&&p[i].dig==(i==2?96:0));
        CHECK(mined(matter(&g->w,p[i].first.x,p[i].first.y))==ores[i]);
        CHECK(!bore_build(g,p+i)&&inventory(g,M_STEAM)==steam-p[i].fuel-p[i].dig);
        CHECK(inventory(g,M_WOOD)==14*(2-i)&&inventory(g,P_PUMP)==2-i);
        CHECK(inventory(g,P_GUIDE)==2-i&&inventory(g,P_PISTON)==2*(2-i));
        Building *b=building_at(g,p[i].x,p[i].y);
        CHECK(b&&b->filter==ores[i]&&b->dir==p[i].dir&&bore_crate(g,b));
        CHECK(stock_count(b,M_STEAM)==p[i].fuel&&!inventory(g,ores[i]));
        for(int j=0;j<3;j++){
            Building *site=building_at(g,b->x-j*TILE*dx[b->dir],b->y-j*TILE*dy[b->dir]);
            CHECK(site&&hypot(site->x+8-g->s.bot.x,site->y+16-g->s.bot.y)<=reach(g));
        }
    }
    CHECK(!g->s.p.drilled&&inventory(g,M_STEAM)==16);
    g->s.bot.x=2000;
    run(g,83); // Keep a partially consumed steam unit and moving cargo.
    CHECK(g->s.p.drilled>0&&g->s.p.drilled<122);
    CHECK(save_game(g,path)&&load_game(g,path));
    run(g,440);
    BoreFleet f;
    bore_fleet(g,0,0,&f);
    CHECK(f.lines==3&&!f.ore&&f.stored==122&&f.collect==122&&f.shipping==2);
    CHECK(g->s.p.drilled==122&&g->s.p.conveyed==122);
    f.shipping=1;
    CHECK(bore_collect(g,&f)&&inventory(g,M_STEAM)==16);
    f.shipping=2;
    CHECK(!bore_collect(g,&f)&&inventory(g,M_STEAM)==14);
    CHECK(bore_collect(g,&f)&&inventory(g,M_STEAM)==14);
    for(int i=0;i<3;i++){
        CHECK(inventory(g,ores[i])==expected[i]);
        CHECK(g->s.p.harvested[ores[i]]==(uint64_t)expected[i]);
    }
    CHECK(save_game(g,path)&&load_game(g,path));
    bore_fleet(g,0,0,&f);
    CHECK(!f.stored&&!f.refill&&!f.collect&&f.lines==3);
    game_free(g);
    return true;
}

static bool same_seam(Game *g){
    start(g,PLANET,512);
    BorePlan p;
    bore_plan(g,M_CU_ORE,&p);
    CHECK(!p.blocked&&!p.dig&&p.ore==38&&!bore_build(g,&p));
    // Before any ticks the same 38 cells are still visible from below.
    // Use a neighbouring pair of lanes instead of buying those cuts twice.
    bore_plan(g,M_CU_ORE,&p);
    CHECK(!p.blocked&&!p.dig&&p.ore==36&&!bore_build(g,&p));
    bore_plan(g,M_CU_ORE,&p);
    CHECK(p.blocked&&inventory(g,M_STEAM)==502);
    run(g,450);
    BoreFleet f;
    bore_fleet(g,M_CU_ORE,0,&f);
    CHECK(f.lines==2&&f.stored==74&&f.collect==74&&!f.ore);
    game_free(g);
    return true;
}

static bool excavation(Game *g){
    start(g,EMPTY,96);
    g->s.bot.x=0;
    World *w=&g->w;
    // Only a horizontal bore at (96,32) can reach this cell. Tin outside
    // its cutting lanes prevents putting the next tile on top of the vein.
    rect_cells(w,64,32,3*TILE,TILE,M_STONE);
    put(w,112,32,cell(M_SN_ORE));put(w,163,40,cell(M_CU_ORE));
    BorePlan p;
    bore_plan(g,M_CU_ORE,&p);
    CHECK(p.blocked&&p.x==96&&p.y==32&&p.dir==0&&p.dig==96&&p.stone==768);
    CHECK(bore_build(g,&p)&&inventory(g,M_STEAM)==96);
    gain(g,M_STEAM,1);
    gain(g,M_STONE,storage_capacity(g,M_STONE)-100);
    bore_plan(g,M_CU_ORE,&p);
    CHECK(p.blocked&&p.full==M_STONE);
    g->s.p.discard_excess[M_STONE]=true;
    bore_plan(g,M_CU_ORE,&p);
    CHECK(!p.blocked&&p.discard==668&&p.fuel==1);
    put(w,65,32,cell(M_FE_ORE));
    CHECK(bore_build(g,&p)&&!g->s.used&&matter(w,65,32)==M_FE_ORE);
    put(w,65,32,cell(M_STONE));
    Building *ghost=queue_plan_site(g,B_CRATE,64,32,0,0,false);
    CHECK(ghost&&bore_build(g,&p)&&remove_building(g,ghost));
    ghost=queue_plan_site(g,B_KILN_ROOM,80,16,1,0,false);
    CHECK(ghost&&bore_build(g,&p)&&remove_building(g,ghost));
    g->s.bot.x=75;g->s.bot.y=45;
    CHECK(bore_build(g,&p)&&!g->s.used);
    g->s.bot.x=0;g->s.bot.y=0;
    g->s.p.amount[M_WOOD]=13;
    CHECK(bore_build(g,&p)&&inventory(g,M_WOOD)==13&&!g->s.used&&inventory(g,M_STEAM)==97);
    gain(g,M_WOOD,1);
    CHECK(!bore_build(g,&p)&&g->s.used==3&&!inventory(g,M_STEAM));
    CHECK(g->s.p.harvested[M_STONE]==100&&matter(w,112,32)==M_SN_ORE);
    CHECK(matter(w,64,32)==M_FRAME&&!inventory(g,M_CU_ORE));
    run(g,40);
    CHECK(g->s.p.drilled==1&&!matter(w,163,40)&&stock_count(building_at(g,64,32),M_CU_ORE)==1);
    game_free(g);
    return true;
}

static bool service(Game *g){
    start(g,PLANET,1);
    BorePlan p;
    bore_plan(g,M_COAL,&p);
    CHECK(!p.blocked&&p.fuel==1&&p.ore==47);
    CHECK(!bore_build(g,&p));
    run(g,100);
    BoreFleet f;
    bore_fleet(g,M_COAL,0,&f);
    CHECK(f.ore==39&&f.stored==8&&!f.refill&&!f.collect&&f.need==5);
    CHECK(bore_refill(g,&f)&&bore_collect(g,&f));
    g->s.bot.x=-4000;
    gain(g,M_STEAM,10);
    bore_fleet(g,M_COAL,0,&f);
    CHECK(f.refill==5&&f.collect==8&&f.shipping==1);
    Building *b=building_at(g,p.x,p.y),*box=bore_crate(g,b);
    CHECK(box);
    box->disabled=true;
    CHECK(bore_refill(g,&f)&&bore_collect(g,&f)&&inventory(g,M_STEAM)==10);
    box->disabled=false;
    g->s.p.tech[T_NETWORK]=true;
    for(int i=0;i<3;i++){
        Stack s=machines[B_SWITCH].cost[i];
        if(s.id)gain(g,s.id,s.n);
    }
    int dir=(b->dir+1)&3;
    Building *gate=place(g,B_SWITCH,box->x-dx[dir]*TILE,box->y-dy[dir]*TILE,dir,false);
    CHECK(gate);
    run(g,1);
    CHECK(box->status==PAUSED&&bore_refill(g,&f)&&bore_collect(g,&f));
    CHECK(inventory(g,M_STEAM)==10);
    gate->disabled=g->power_dirty=true;
    run(g,1);
    CHECK(box->status!=PAUSED);
    CHECK(!bore_refill(g,&f)&&inventory(g,M_STEAM)==5);
    CHECK(bore_refill(g,&f)&&inventory(g,M_STEAM)==5);
    run(g,500);
    CHECK(!bore_collect(g,&f)&&stock_count(box,M_COAL)==39&&inventory(g,M_COAL)==8);
    CHECK(inventory(g,M_STEAM)==4);
    gain(g,M_COAL,storage_capacity(g,M_COAL));
    bore_fleet(g,M_COAL,0,&f);
    CHECK(!f.room&&!f.collect&&bore_collect(g,&f)&&inventory(g,M_STEAM)==4);
    g->s.p.amount[M_COAL]-=2;
    bore_fleet(g,M_COAL,0,&f);
    CHECK(f.room==2&&f.collect==2&&!bore_collect(g,&f)&&stock_count(box,M_COAL)==37);
    CHECK(inventory(g,M_STEAM)==3);
    game_free(g);
    return true;
}

static bool lanes(Game *g){
    start(g,EMPTY,8);
    Building *b=place(g,B_DRILL,0,0,2,false);
    CHECK(b);
    b->filter=M_CU_ORE;
    put(&g->w,-1,6,cell(M_CU_ORE)); // outside width 2
    put(&g->w,-1,8,cell(M_COAL_SEAM));
    put(&g->w,-64,7,cell(M_CU_ORE));
    put(&g->w,-65,7,cell(M_CU_ORE));
    Point first;
    CHECK(bore_remaining(g,b,&first)==1&&first.x==-64&&first.y==7);
    b->level=1;
    CHECK(bore_remaining(g,b,&first)==3&&first.x==-1&&first.y==6);
    b->level=0;
    put(&g->w,-3,8,cell(M_GRANITE));put(&g->w,-3,7,cell(M_CU_ORE));
    CHECK(bore_remaining(g,b,&first)==1&&first.x==-3);
    CHECK(stock_add(b,M_STEAM,1)==1);
    run(g,100);
    CHECK(b->made==1&&b->status==WRONG_MATERIAL&&b->fuel==7&&!bore_remaining(g,b,NULL));
    CHECK(matter(&g->w,-1,8)==M_COAL_SEAM&&matter(&g->w,-64,7)==M_CU_ORE);
    game_free(g);
    return true;
}

static bool shared_crate(Game *g){
    start(g,EMPTY,1);
    Building *box=place(g,B_CRATE,0,0,0,false);
    CHECK(box&&stock_add(box,M_FE_ORE,72)==72);
    for(int d=0;d<=2;d+=2){
        Building *belt=place(g,B_BELT,dx[d]*TILE,0,d^2,false);
        Building *b=place(g,B_DRILL,dx[d]*2*TILE,0,d,false);
        CHECK(belt&&b);
        b->filter=belt->filter=M_FE_ORE;
        CHECK(bore_crate(g,b)==box);
    }
    BoreFleet f;
    bore_fleet(g,0,0,&f);
    CHECK(f.lines==2&&f.stored==72&&f.room==72&&f.collect==64);
    CHECK(!bore_collect(g,&f)&&!inventory(g,M_STEAM)&&inventory(g,M_FE_ORE)==64);
    CHECK(stock_count(box,M_FE_ORE)==8);
    game_free(g);
    return true;
}

static bool large_fleet(Game *g,int count){
    start(g,EMPTY,8);
    g->s.p.orbital[1]=16;
    for(int i=0;i<count;i++){
        int x=i*TILE;
        gain(g,M_WOOD,14);gain(g,P_GUIDE,1);gain(g,P_PUMP,1);gain(g,P_PISTON,2);
        Building *b=place(g,B_DRILL,x,0,1,false);
        Building *belt=place(g,B_BELT,x,-16,3,false);
        Building *box=place(g,B_CRATE,x,-32,3,false);
        CHECK(b&&belt&&box&&stock_add(box,M_CU_ORE,1)==1);
        b->level=3;b->filter=belt->filter=M_CU_ORE;
    }
    BoreFleet f;
    Building *last=building_at(g,(count-1)*TILE,0);
    CHECK(last);
    put(&g->w,last->x+8,TILE+drill_depth(g,last)-1,cell(M_CU_ORE));
    int pages=g->w.total;
    bore_fleet(g,0,0,&f);
    CHECK(f.lines==count&&f.partial&&!f.start&&!f.ore&&f.next&&g->w.total-pages<=1024);
    CHECK(f.collect==count&&f.shipping==(count+63)/64);
    pages=g->w.total;
    CHECK(!bore_collect(g,&f)&&inventory(g,M_CU_ORE)==count&&g->w.total==pages);
    for(int i=0;i<12&&!f.ore;i++){
        int next=f.next;
        g->s.p.elapsed+=90;
        bore_fleet(g,0,next,&f);
        CHECK(f.start==next&&!f.stored);
    }
    CHECK(f.ore==1&&f.refill==1&&!bore_refill(g,&f)&&stock_count(last,M_STEAM)==1);
    game_free(g);
    return true;
}

int test_boreline(void){
    char path[]="/tmp/starfall-boreline-XXXXXX";
    int fd=mkstemp(path);
    if(fd<0)return 1;
    close(fd);
    Game *g=calloc(1,sizeof *g);
    bool ok=g&&starter(g,path)&&same_seam(g)&&excavation(g)&&service(g)&&lanes(g)&&shared_crate(g)&&large_fleet(g,80)&&large_fleet(g,137);
    if(g)game_free(g);
    free(g);unlink(path);return !ok;
}
