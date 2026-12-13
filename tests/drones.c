#define _POSIX_C_SOURCE 200809L
#include "drones.h"
#include <unistd.h>

#define CHECK(test) do{if(!(test)){fprintf(stderr,"Drones line %d: %s\n",__LINE__,#test);return false;}}while(0)
static void tick(Game *g,int n){for(int k=0;k<n;k++)tick_game(g,0,0,false);}
static void init(Game *g,int tier){
    game_free(g);game_init(g,2177,EMPTY,false);
    g->silent=true;g->focus_rx=g->focus_ry=64;
    g->s.p.tier=tier;memset(g->s.p.tech,1,8*(tier+1));
    rect_cells(&g->w,32,0,16,1,M_STONE);
}
static Building *build(Game *g,int kind,Pos x,Pos y){
    for(int j=0;j<3;j++){
        Stack s=machines[kind].cost[j];if(s.id)gain(g,s.id,s.n);
    }
    return place(g,kind,x,y,0,false);
}
static void region(Game *g,int i,Pos x,Pos y,int radius){
    g->s.marks[i]=(Mark){x,y,true};g->s.p.mark_radius[i]=radius;
}
static bool flight(Game *g,const char *path){
    init(g,4);
    Progress *p=&g->s.p;
    Wing *w=p->wings;
    region(g,0,304,-1,32);
    rect_cells(&g->w,272,-33,32,4,M_CU_ORE);
    rect_cells(&g->w,304,-33,32,4,M_SN_ORE);
    gain(g,P_DRONE,8);
    CHECK(wing_assign(g,0,M_CU_ORE,8,0)); // no depot
    Building *b=build(g,B_DEPOT,64,0);CHECK(b);
    CHECK(wing_limit(g)==8&&wing_pack(g)==96);
    CHECK(wing_assign(g,0,M_AE_ORE,8,0)&&wing_assign(g,0,M_CU_ORE,9,0));
    CHECK(!wing_assign(g,0,M_CU_ORE,8,13)&&!inventory(g,P_DRONE));
    tick(g,24);
    CHECK(!p->drone_ore&&g->wing_status[0]==W_FUEL);
    gain(g,P_BATTERY,1);tick(g,24);
    CHECK(!p->drone_ore&&g->wing_status[0]==W_POWER&&inventory(g,P_BATTERY)==1);
    CHECK(build(g,B_SOLAR,80,0));
    tick(g,12);
    CHECK(g->networks[b->network].demand==wing_watts(8)+watts_used(b));
    CHECK(w->cargo==8&&w->charge==88&&!inventory(g,P_BATTERY)&&!inventory(g,M_CU_ORE));
    CHECK(wing_assign(g,0,M_SN_ORE,8,0)&&wing_recall(g,0));
    CHECK(save_game(g,path)&&load_game(g,path));
    g->focus_rx=g->focus_ry=64;
    CHECK(w->cargo==8&&w->charge==88&&!inventory(g,P_DRONE));
    g->w.tick=5400;tick(g,36);CHECK(w->cargo==8&&!inventory(g,M_CU_ORE));
    b=building_at(g,64,0);CHECK(b&&remove_building(g,b));
    g->w.tick=40;tick(g,24);
    CHECK(g->wing_status[0]==W_PORT&&w->cargo==8);
    CHECK(build(g,B_DEPOT,96,0));tick(g,96);
    CHECK(w->recovered==13&&inventory(g,M_CU_ORE)==13&&g->wing_status[0]==W_STOCK);
    CHECK(w->charge==83&&p->delivered==13&&p->harvested[M_CU_ORE]==13);
    CHECK(!wing_assign(g,0,M_CU_ORE,4,0)&&inventory(g,P_DRONE)==5);
    tick(g,700);
    CHECK(w->charge==0&&inventory(g,M_CU_ORE)==96&&g->wing_status[0]==W_FUEL);
    gain(g,P_BATTERY,1);tick(g,400);
    CHECK(w->charge==64&&inventory(g,M_CU_ORE)==128&&g->wing_status[0]==W_EMPTY);
    CHECK(!inventory(g,M_SN_ORE)&&matter(&g->w,308,-33)==M_SN_ORE);
    put(&g->w,335,30,cell(M_CU_ORE));tick(g,60);
    CHECK(matter(&g->w,335,30)==M_CU_ORE);
    wing_rescan(g,0);tick(g,100);
    CHECK(inventory(g,M_CU_ORE)==129&&g->wing_status[0]==W_EMPTY);
    CHECK(!wing_recall(g,0)&&inventory(g,P_DRONE)==9&&!w->drones&&w->charge==63);
    CHECK(save_game(g,path)&&load_game(g,path)&&w->charge==63);
    return true;
}
static bool batches(Game *g,const char *path){
    init(g,4);
    Progress *p=&g->s.p;
    region(g,0,304,-1,32);
    CHECK(build(g,B_DEPOT,64,0)&&build(g,B_SOLAR,80,0));
    rect_cells(&g->w,272,-33,32,4,M_CU_ORE);
    gain(g,M_CU_ORE,80);gain(g,P_DRONE,8);gain(g,P_BATTERY,3);
    p->reserve_packs=3;
    CHECK(wing_order(g,0,M_CU_ORE,8,0,true));
    CHECK(!wing_order(g,0,M_CU_ORE,8,13,true));
    tick(g,36);CHECK(g->wing_status[0]==W_FUEL&&inventory(g,P_BATTERY)==3);
    p->reserve_packs=2;
    tick(g,24);
    Wing *w=&p->wings[0];
    CHECK(w->cargo==8&&w->drones==8&&inventory(g,M_CU_ORE)==80);
    CHECK(wing_order(g,0,M_CU_ORE,8,17,true)); // never relabel loaded cargo
    CHECK(save_game(g,path)&&load_game(g,path));
    CHECK(p->reserve_packs==2&&p->wing_lot[0]==13);
    tick(g,24);
    CHECK(p->wing_lot[0]==5&&w->cargo==5);
    CHECK(!wing_order(g,0,M_CU_ORE,6,13,true)&&p->wing_lot[0]==5); // resize, keep progress
    gain(g,P_DRONE,free_space(g,P_DRONE));
    tick(g,60);CHECK(p->wing_lot[0]==-1&&!w->cargo&&w->drones==6);
    CHECK(p->drone_ore==13&&inventory(g,M_CU_ORE)==93&&g->wing_status[0]==W_FULL);
    CHECK(save_game(g,path)&&load_game(g,path));
    p->amount[P_DRONE]-=6;
    tick(g,36);
    CHECK(!w->drones&&!free_space(g,P_DRONE)&&!p->wing_lot[0]&&w->charge==83);
    CHECK(p->drone_ore==13&&inventory(g,P_BATTERY)==2);
    // A more distant powered depot takes over when the closest loses power.
    CHECK(build(g,B_DEPOT,272,0));
    tick(g,2);
    CHECK(wing_depot(g,0)==0);
    CHECK(!wing_order(g,0,M_CU_ORE,2,4,true));
    tick(g,96);
    CHECK(!w->drones&&inventory(g,M_CU_ORE)==97&&w->charge==79);
    init(g,4);
    g->w.terrain=PLANET;
    Point site={250,-384};
    CHECK(guide_mine(g,site,M_CU_ORE,false)==0&&!g->s.marks[0].active);
    CHECK(guide_mine(g,site,M_CU_ORE,true)==0&&p->guide_marks==1);
    CHECK(guide_mine(g,(Point){450,220},M_FE_ORE,true)==0&&g->s.marks[0].x==450);
    p->guide_marks=0; // a named pin is permanent
    CHECK(guide_mine(g,site,M_CU_ORE,true)==1&&g->s.marks[0].x==450);
    CHECK(save_game(g,path)&&load_game(g,path)&&p->guide_marks==2);
    return true;
}
static bool limits(Game *g){
    init(g,7);
    Progress *p=&g->s.p;
    p->orbital[1]=16;
    CHECK(wing_limit(g)==512);
    gain(g,P_DRONE,512);gain(g,P_BATTERY,2);
    Pos x=-((Pos)1<<42);
    CHECK(build(g,B_DEPOT,x,-64));
    for(int i=0;i<20;i++)CHECK(build(g,B_SOLAR,x+16*(i%10+1),-64-(i/10)*64));
    region(g,0,x+250,-133,2048);
    rect_cells(&g->w,x+218,-165,32,32,M_AE_ORE);
    CHECK(!wing_assign(g,0,M_AE_ORE,512,530));
    tick(g,180);
    CHECK(inventory(g,M_AE_ORE)==530&&p->drone_ore==530);
    CHECK(g->wing_status[0]==W_STOCK&&inventory(g,P_BATTERY)==1);
    CHECK(!wing_recall(g,0));
    // A second operation overlaps the first. Never issue cargo twice, even
    // when the two groups share both the deposit and the exact same depot.
    region(g,0,x+250,-133,64);region(g,1,x+250,-133,64);
    CHECK(!wing_assign(g,0,M_AE_ORE,256,0)&&!wing_assign(g,1,M_AE_ORE,256,0));
    tick(g,500);
    CHECK(inventory(g,M_AE_ORE)==1024&&p->drone_ore==1024);
    CHECK(g->wing_status[0]==W_EMPTY&&g->wing_status[1]==W_EMPTY);
    CHECK(p->harvested[M_AE_ORE]==1024&&p->delivered==1024);
    CHECK(!wing_recall(g,0)&&!wing_recall(g,1));
    CHECK(inventory(g,P_DRONE)==512);
    return true;
}
int test_drones(void){
    char path[]="/tmp/starfall-drones-XXXXXX";int fd=mkstemp(path);if(fd<0)return 1;
    close(fd);Game *g=calloc(1,sizeof *g);
    bool ok=g&&flight(g,path)&&batches(g,path)&&limits(g);
    if(g)game_free(g);
    free(g);unlink(path);return !ok;
}
