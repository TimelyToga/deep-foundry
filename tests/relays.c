#define _POSIX_C_SOURCE 200809L
#include "relay.h"
#include <unistd.h>

#define CHECK(condition) do {if(!(condition)){fprintf(stderr,"Signal %d line %d: %s\n",k,__LINE__,#condition);return false;}}while(0)

static bool experiment(Game *g,int k,Point q){
    const Relay *r=&relays[k];
    Pos x=q.x+PORT_X,y=q.y+PORT_Y;
    // Bring stock to the sensor and use the same paid brush as the UI.
    int quantity[]={18,12,16,9,6,16,9,14};
    gain(g,r->tool,quantity[k]);
    bool painted=false;
    switch(k){
    case 0:case 1:case 3:case 4:case 5:case 6:
        for(int i=0;i<quantity[k];i++){
            int row=k==1?1:k==5?11:6;
            painted|=spray(g,x+i%16,y+row-i/16,0,r->tool);
        }
        break;
    case 2:
        for(int i=0;i<16;i++)painted|=spray(g,x+i,y+7,0,M_WIRE);
        break;
    case 7:
        for(int i=0;i<14;i++)painted|=spray(g,x+i,y+3,0,M_STARDUST);
        break;
    }
    CHECK(painted&&!inventory(g,r->tool));
    int t=0;
    while(!calibrated(g,k)&&t++<240)tick_game(g,0,0,false);
    printf("  %s / sensor %d of %d after %d ticks\n",r->name,relay_sample(g,k),r->threshold,t);
    CHECK(calibrated(g,k)&&!linked(g,k));
    return true;
}
static bool journey(Game *g,const char *path){
    game_init(g,2177,PLANET,false);g->silent=true;
    g->focus_rx=100;g->focus_ry=80;
    for(int k=0;k<TIERS;k++){
        const Relay *r=&relays[k];
        g->s.p.tier=k;
        g->s.p.tech[r->tech]=true;
        int chunks=g->w.total;
        track_relay(g,k);
        Point q=relay_target(g,k);
        CHECK(q.x==relay_site(g->w.seed,k,0).x && layer(q.y)==k);
        CHECK(!at_relay(g,q)&&!relay_sample(g,k)&&g->w.total==chunks);
        CHECK(!ride(g,k)&&!link_relay(g,k));
        // Travel to the vault is excluded here. Each experiment runs on a
        // real generated site with normal gravity, heat, charge and collision.
        warp(g,q.x,q.y);
        for(int i=0;i<12;i++)tick_game(g,0,0,false);
        CHECK(g->s.bot.hp==100&&g->s.bot.grounded);
        CHECK(!relay_sample(g,k)&&!calibrated(g,k));
        CHECK(experiment(g,k,q));
        CHECK(!link_relay(g,k));
        if(k==2){
            for(int i=0;i<60;i++)tick_game(g,0,0,false);
            CHECK(save_game(g,path)&&load_game(g,path));
            CHECK(calibrated(g,k)&&g->s.p.path_to==k+1);
        }
        int initial[2];
        for(int j=0;j<2;j++){
            initial[j]=inventory(g,r->cost[j].id);
            gain(g,r->cost[j].id,r->cost[j].n);
        }
        g->s.p.tech[r->tech]=false;
        CHECK(!link_relay(g,k));
        g->s.p.tech[r->tech]=true;
        CHECK(link_relay(g,k)&&!link_relay(g,k)&&linked(g,k)&&!g->s.p.path_to);
        for(int j=0;j<2;j++)CHECK(inventory(g,r->cost[j].id)==initial[j]);
        Building example={.kind=B_DRILL};
        CHECK(drill_depth(g,&example)==64+8*(k+1));
        CHECK(!ride(g,k));
        g->s.p.transport_cooldown=0;
        CHECK(travel(g,38,0)&&at_terminal(g));
        CHECK(!ride(g,k));
        gain(g,r->fare.id,r->fare.n);
        CHECK(!ride(g,k));
        g->s.p.transport_cooldown=0;
        put(&g->w,q.x,q.y-8,cell(M_STONE));
        CHECK(!ride(g,k)&&inventory(g,r->fare.id)==r->fare.n);
        put(&g->w,q.x,q.y-8,cell(M_AIR));
        world_trim(&g->w,4);
        CHECK(ride(g,k)&&!inventory(g,r->fare.id)&&g->s.p.rides==(unsigned)(k+1));
        CHECK(g->s.bot.x==q.x&&g->s.bot.y==q.y&&g->s.bot.jet==0);
        CHECK(g->s.p.transport_cooldown==(k==7?45:90));
        warp(g,38,0);
    }
    int k=7;
    CHECK(save_game(g,path)&&load_game(g,path));
    CHECK(link_count(g)==TIERS&&g->s.p.rides==TIERS);
    return true;
}

static bool generations(Game *g){
    const Pos sectors[]={0,-1,1,-82001,31927,-((Pos)1<<34)};
    for(int i=0;i<COUNT(sectors);i++){
        game_free(g);game_init(g,713+i*3113,PLANET,false);g->silent=true;
        g->s.bot.x=sectors[i]*SECTOR;
        for(int k=0;k<TIERS;k++){
            Point q=relay_site(g->w.seed,k,sectors[i]);
            Point t=relay_target(g,k);
            CHECK(t.x==q.x&&t.y==q.y);
            CHECK(matter(&g->w,q.x,q.y)==M_CERAMIC);
            for(int x=-3;x<=3;x++)for(int y=-15;y<0;y++)CHECK(!matter(&g->w,q.x+x,q.y+y));
            for(int x=0;x<PORT_W;x++)CHECK(matter(&g->w,q.x+x+PORT_X,q.y+PORT_Y-1)==M_GLASS);
            CHECK(matter(&g->w,q.x+14,q.y-8)==(k==2?M_CELL:M_GLASS));
            CHECK(matter(&g->w,q.x+31,q.y-8)==(k==2?M_LAMP:M_GLASS));
        }
    }
    return true;
}
int test_relays(void){
    char path[]="/tmp/starfall-signals-XXXXXX";int fd=mkstemp(path);
    if(fd<0)return 1;
    close(fd);
    Game *g=calloc(1,sizeof *g);
    bool ok=g&&journey(g,path)&&generations(g);
    if(g)game_free(g);
    free(g);unlink(path);return !ok;
}
