#include "nursery.h"

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"Nursery %s seed %u tick %u line %d: %s\n", \
        lands[k].name,g->w.seed,g->w.tick,__LINE__,#expr); return false; \
} } while (0)

static void run(Game *g,int ticks){
    while(ticks--)tick_game(g,0,0,false);
}

static bool chamber(Game *g,int k,Pos system,int delay,bool soak){
    Point site=land_site(g->w.seed,k,system);
    g->s.bot.x=site.x;
    g->s.bot.y=site.y;
    g->s.p.tier=TIERS-1;
    int counts[2];
    CHECK(!nursery_sample(g,k,site,counts)&&!counts[0]&&!counts[1]);
    CHECK(nursery_glass(g,k,site)==0);
    if(system==13){
        // An entirely drilled chamber can be rebuilt in ordinary glass.
        rect_cells(&g->w,site.x+24,site.y-116,122,116,M_AIR);
        int cost=nursery_glass(g,k,site);
        CHECK(cost>0);
        g->s.p.amount[M_GLASS]=cost;
        g->s.p.amount[P_BATTERY]=1;
        CHECK(!nursery_rebuild(g,k,site,cost));
        CHECK(!inventory(g,P_BATTERY)&&!inventory(g,M_GLASS));
        CHECK(nursery_glass(g,k,site)==0);
    }
    CHECK(!nursery_sample(g,-1,site,counts));
    CHECK(nursery_feed(g,k,site,-1)&&nursery_feed(g,k,site,NURSERY_FEEDS));
    for(int x=24;x<=145;x++)for(int j=1;j<=15;j++)
        CHECK(!matter(&g->w,site.x+x,site.y-j));

    const Nursery *n=&nurseries[k];
    for(int i=0;i<NURSERY_FEEDS;i++){
        Stack s=n->feed[i];
        if(!s.id){CHECK(nursery_feed(g,k,site,i));continue;}
        if(i)run(g,delay);
        if(k!=PYRA||i<2)CHECK(!nursery_sample(g,k,site,counts));
        uint64_t before=g->w.changed;
        g->s.p.amount[s.id]=s.n-1;
        CHECK(nursery_feed(g,k,site,i)&&inventory(g,s.id)==s.n-1);
        g->s.p.amount[s.id]=s.n;
        CHECK(nursery_feed(g,k,(Point){site.x+1,site.y},i));
        CHECK(nursery_feed(g,(k+1)%LAND_COUNT,site,i));
        CHECK(inventory(g,s.id)==s.n&&g->w.changed==before);
        CHECK(!nursery_feed(g,k,site,i));
        CHECK(!inventory(g,s.id)&&g->w.changed-before==(uint64_t)s.n);
    }

    run(g,210);
    CHECK(nursery_sample(g,k,site,counts));
    if(soak){
        for(int i=0;i<60;i++){
            run(g,30);
            CHECK(nursery_sample(g,k,site,NULL));
        }
        int cached[2];
        tick_clock(&g->w);
        world_trim(&g->w,1);
        uint64_t before=g->w.changed;
        CHECK(nursery_sample(g,k,site,cached)&&g->w.changed==before);
        CHECK(cached[0]>=counts[0]&&cached[1]>=counts[1]);
    }
    return true;
}

static bool maintenance(Game *g){
    const int k=PYRA;
    Point site=land_site(g->w.seed,k,0);
    Pos x=site.x+84,floor_y=site.y-39;
    World *w=&g->w;
    g->s.bot.x=site.x;
    g->s.bot.y=site.y;
    CHECK(nursery_glass(g,k,site)==0);
    CHECK(nursery_glass(g,k,(Point){site.x+TILE,site.y})<0);
    CHECK(dig(g,x,floor_y,0)==1&&inventory(g,M_INSULATOR)==1);
    CHECK(nursery_glass(g,k,site)==1);
    put(w,x,floor_y-1,cell(M_BRONZE));
    put(w,x,floor_y+1,cell(M_DIAMOND)); // immediately outside
    g->s.p.amount[P_BATTERY]=2;
    uint64_t before=w->changed;
    CHECK(nursery_rebuild(g,k,site,1)); // no glass
    g->s.p.amount[M_GLASS]=1;
    CHECK(nursery_rebuild(g,k,site,0)); // stale quote
    g->s.bot.x=x;
    g->s.bot.y=floor_y+1;
    CHECK(nursery_glass(g,k,site)<0&&nursery_rebuild(g,k,site,1));
    g->s.bot.x=site.x;
    g->s.bot.y=site.y;
    g->s.used=1;
    g->s.buildings[0]=(Building){.kind=B_BELT,.ghost=true,.x=snap(x),.y=snap(floor_y)};
    rebuild_sites(g);
    CHECK(nursery_glass(g,k,site)<0&&nursery_rebuild(g,k,site,1));
    g->s.used=0;
    rebuild_sites(g);
    CHECK(w->changed==before&&inventory(g,M_GLASS)==1&&inventory(g,P_BATTERY)==2);
    put(w,x,floor_y-2,cell(M_FRAME));
    CHECK(nursery_glass(g,k,site)<0&&nursery_rebuild(g,k,site,1));
    CHECK(matter(w,x,floor_y-2)==M_FRAME);
    put(w,x,floor_y-2,cell(M_AIR));
    CHECK(!nursery_rebuild(g,k,site,1));
    CHECK(!matter(w,x,floor_y-1)&&matter(w,x,floor_y+1)==M_DIAMOND);
    CHECK(matter(w,x,floor_y)==M_GLASS&&matter(w,x+1,floor_y)==M_INSULATOR);
    CHECK(!inventory(g,M_GLASS)&&inventory(g,P_BATTERY)==1&&!inventory(g,M_BRONZE));
    CHECK(nursery_glass(g,k,site)==0);
    put(w,x,floor_y-1,cell(M_BRONZE));
    CHECK(!nursery_rebuild(g,k,site,0)&&!inventory(g,P_BATTERY));
    CHECK(!matter(w,x,floor_y-1)&&matter(w,x,floor_y)==M_GLASS);
    CHECK(nursery_rebuild(g,k,site,0));
    return true;
}

static bool hand_cast(Game *g){
    const int k=PYRA;
    Point site=land_site(g->w.seed,k,0);
    Pos left=site.x+76,y=site.y-40;
    g->s.bot.x=site.x;
    g->s.bot.y=site.y;
    // One occupied cell at the far end should stop the whole pour.
    g->s.p.amount[M_SN_MELT]=16;
    put(&g->w,left+15,y,cell(M_STONE));
    uint64_t before=g->w.changed;
    CHECK(nursery_feed(g,k,site,0));
    CHECK(g->w.changed==before&&inventory(g,M_SN_MELT)==16);
    CHECK(dig(g,left+15,y,0)==1);

    // A premature quench produces solid tin. Recover it with the drill.
    g->s.p.amount[M_WATER]=24;
    CHECK(!nursery_feed(g,k,site,0)&&!nursery_feed(g,k,site,2));
    run(g,150);
    CHECK(!nursery_sample(g,k,site,NULL));
    for(int i=0;i<16;i++){
        CHECK(matter(&g->w,left+i,y)==M_SN);
        CHECK(dig(g,left+i,y,0)==1);
    }
    CHECK(inventory(g,M_SN)==16);
    for(int j=1;j<=18;j++)for(int i=0;i<16;i++)
        if(matter(&g->w,left+i,y-j))CHECK(dig(g,left+i,y-j,0)==1);

    // The same readout works on manually applied materials.
    for(int r=0;r<3;r++){
        Stack s=nurseries[k].feed[r];
        g->s.p.amount[s.id]=s.n;
        for(int i=0;i<s.n;i++)CHECK(spray(g,left+i%16,y-r*8-i/16,0,s.id));
        CHECK(!inventory(g,s.id));
        run(g,60);
    }
    CHECK(nursery_sample(g,k,site,NULL));
    for(int j=0;j<2;j++)for(int i=0;i<16;i++)dig(g,left+i,y-j,0);
    CHECK(!nursery_sample(g,k,site,NULL));
    return true;
}

static bool sandbox(Game *g){
    const int k=PYRA;
    Point site=land_site(g->w.seed,k,0);
    Pos x=site.x+84,y=site.y-39;
    g->s.bot.x=x;
    g->s.bot.y=y;
    // The sandbox cursor may overlap the pour. Stock stays untouched.
    g->s.p.amount[M_SN_MELT]=20;
    CHECK(!nursery_feed(g,k,site,0)&&inventory(g,M_SN_MELT)==20);
    CHECK(!nursery_feed(g,k,site,1)&&!inventory(g,M_CU_MELT));
    put(&g->w,x,y,cell(M_AIR));
    CHECK(nursery_glass(g,k,site)==1);
    CHECK(!nursery_rebuild(g,k,site,1)&&matter(&g->w,x,y)==M_GLASS);
    CHECK(!inventory(g,P_BATTERY)&&!inventory(g,M_GLASS));
    put(&g->w,x,y,cell(M_FRAME));
    CHECK(nursery_glass(g,k,site)<0);
    return true;
}

int test_nursery(void){
    Game *g=malloc(sizeof *g);
    if(!g)return 1;
    const uint32_t seeds[]={2177,1,UINT32_MAX};
    const Pos systems[]={0,-7,13};
    bool ok=true;
    for(int k=0;ok&&k<LAND_COUNT;k++)for(int i=0;ok&&i<COUNT(seeds);i++){
        game_init(g,seeds[i],PLANET,false);
        g->silent=true;
        ok=chamber(g,k,systems[i],60-i*15,!i);
        game_free(g);
    }
    if(ok){
        game_init(g,2177,PLANET,false);
        g->silent=true;
        ok=hand_cast(g);
        game_free(g);
    }
    if(ok){
        game_init(g,2177,PLANET,false);
        g->silent=true;
        ok=maintenance(g);
        game_free(g);
    }
    if(ok){
        game_init(g,2177,PLANET,true);
        g->silent=true;
        ok=sandbox(g);
        game_free(g);
    }
    free(g);
    return !ok;
}
