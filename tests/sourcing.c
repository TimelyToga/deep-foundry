#include "sourcing.h"
#include "drones.h"
#include "port.h"

#define CHECK(t) do{if(!(t)){fprintf(stderr,"Sourcing %s line %d: %s\n",__func__,__LINE__,#t);return false;}}while(0)

static void start(Game *g,int tier){
    game_free(g);
    game_init(g,129,PLANET,false);
    g->silent=true;
    g->s.p.tier=tier;
    memset(g->s.p.tech,1,(tier+1)*8);
    memset(g->s.p.amount,0,sizeof g->s.p.amount);
}

static const SourceRow *find(const Sourcing *s,Id id){
    for(int i=0;i<s->count;i++)if(s->rows[i].id==id)return &s->rows[i];
    return NULL;
}

static int missing(const Sourcing *s,Id id){
    const SourceRow *r=find(s,id);
    return r?r->missing:0;
}

static int station_recipe(Id id,int yield){
    for(int i=0;i<recipe_count;i++)
        if(recipes[i].machine&&recipes[i].out.id==id&&recipes[i].out.n==yield)return i;
    return -1;
}

static bool drone_quote(Game *g){
    start(g,4);
    SupplyBill b;Sourcing s;
    Progress *p=&g->s.p;
    int small=station_recipe(P_DRONE,4),large=station_recipe(P_DRONE,12);
    CHECK(small>=0&&large>=0);
    CHECK(!order_bill(g,-1,12,&b)&&!order_bill(g,recipe_count,12,&b));
    CHECK(!order_bill(g,large,-1,&b)&&!order_bill(g,large,0,&b));
    CHECK(order_bill(g,large,100000000,&b)&&!order_bill(g,large,100000001,&b));
    CHECK(!b.count&&!order_bill(g,recipe_for(g,M_SAWDUST,false),12,&b));

    // Three assembler batches are ready. The foundry needs two extra chips.
    g->s.used=3;
    g->s.buildings[0]=(Building){.recipe=STATION_DISPATCH,.kind=B_ASSEMBLER,.fraction=100};
    g->s.buildings[1]=(Building){.recipe=-1,.kind=B_ARC,.fraction=100};
    g->s.buildings[2]=(Building){.recipe=-1,.kind=B_CHIP,.fraction=100,.disabled=true};
    p->amount[P_ARM]=6;p->amount[P_ARRAY]=3;p->amount[P_CORE]=3;p->amount[M_STEAM]=9;
    p->amount[P_WAFER]=3;p->amount[P_CIRCUIT]=2;p->amount[M_ELECTRUM]=2;p->amount[M_GRAPHITE]=1;
    CHECK(!order_set(g,small,24));
    CHECK(order_bill(g,large,12,&b));
    CHECK(b.count==1&&b.ids[0]==P_DRONE&&b.need[P_DRONE]==12&&!b.online[B_CHIP]);
    sourcing(g,&b,&s);
    CHECK(s.count==1&&s.rows[0].kind==SRC_STATION&&s.rows[0].recipe==large);
    g->s.buildings[2].disabled=false;
    p->tech[T_CHIPS]=false;
    CHECK(order_bill(g,large,12,&b));
    sourcing(g,&b,&s);
    CHECK(s.count==1&&s.rows[0].kind==SRC_TECH&&s.rows[0].tech==T_CHIPS);
    p->tech[T_CHIPS]=true;

    Game *copy=malloc(sizeof *copy);CHECK(copy);
    memcpy(copy,g,sizeof *g);
    bool valid=order_bill(g,large,12,&b);
    sourcing(g,&b,&s);
    bool unchanged=!memcmp(copy,g,sizeof *g);
    free(copy);
    CHECK(valid&&unchanged&&!s.partial&&s.count==1&&missing(&s,M_PT_ORE)==14);
    CHECK(order_bill(g,small,12,&b));
    sourcing(g,&b,&s);
    CHECK(!s.count);
    // A different active target and a crew in the field do not change
    // the requested stock level. Actual queued products still count.
    p->amount[P_DRONE]=8;
    p->wings[0]=(Wing){.raw=M_PT_ORE,.drones=4};
    p->wing_lot[0]=14;
    CHECK(order_bill(g,large,12,&b)&&shortfall(g,&b,P_DRONE)==4);
    CHECK(!queue_job(g,small,4));
    CHECK(order_bill(g,large,12,&b));
    sourcing(g,&b,&s);
    CHECK(b.pending[P_DRONE]==4&&!s.count);
    CHECK(manifest_bill(g,MAN_HUB,4,&b)&&!b.order_recipe);
    return true;
}

static bool stock_quote(Game *g){
    start(g,4);
    SupplyBill b;Sourcing s;
    Progress *p=&g->s.p;
    int gravel=station_recipe(M_GRAVEL,5),sand=station_recipe(M_SAND,6);
    CHECK(gravel>=0&&sand>=0);
    g->s.used=g->placed[B_CRUSHER]=1;
    g->s.buildings[0]=(Building){.recipe=STATION_DISPATCH,.kind=B_CRUSHER,.fraction=100};
    p->amount[M_STONE]=5;
    CHECK(!queue_job(g,gravel,5));
    // Count both outputs. The remaining six sand use the five incoming
    // gravel unless another active stock target protects that gravel.
    CHECK(order_bill(g,sand,8,&b));
    CHECK(b.pending[M_GRAVEL]==5&&b.pending[M_SAND]==2&&shortfall(g,&b,M_SAND)==6);
    sourcing(g,&b,&s);
    CHECK(!s.count);
    CHECK(!order_set(g,gravel,5));
    p->ground_radius[M_GRAVEL]=512;
    p->ground_site[M_GRAVEL]=(Point){-314,88};
    sourcing(g,&b,&s);
    CHECK(s.count==1&&missing(&s,M_GRAVEL)==5&&s.rows[0].kind==SRC_MINE);
    CHECK(s.rows[0].site.x==-314&&s.rows[0].site.y==88);
    p->orders[0].paused=1;
    sourcing(g,&b,&s);
    CHECK(!s.count);
    CHECK(order_bill(g,sand,2,&b));
    sourcing(g,&b,&s);
    CHECK(!s.count);

    int packs=station_recipe(P_BATTERY,4),cores=station_recipe(P_CORE,5);
    p->amount[P_BATTERY]=30;p->reserve_packs=30;
    CHECK(order_bill(g,packs,32,&b)&&shortfall(g,&b,P_BATTERY)==2);
    sourcing(g,&b,&s);
    CHECK(s.count==1&&missing(&s,P_BATTERY)==2);
    g->s.buildings[g->s.used++]=(Building){.recipe=STATION_DISPATCH,.kind=B_ASSEMBLER,.fraction=100};
    p->amount[P_RADIATOR]=1;p->amount[M_CO]=2;p->amount[M_STEAM]=2;
    CHECK(order_bill(g,cores,5,&b));
    sourcing(g,&b,&s);
    CHECK(s.count);
    p->amount[P_BATTERY]=32;
    sourcing(g,&b,&s);
    CHECK(!s.count);

    // Refinery steam requires light oil. Its two steam can come from a
    // boiler, even though the final product must use the refinery.
    start(g,3);
    g->s.used=2;
    g->s.buildings[0]=(Building){.recipe=STATION_DISPATCH,.kind=B_REFINERY,.fraction=100};
    g->s.buildings[1]=(Building){.recipe=STATION_DISPATCH,.kind=B_BOILER,.fraction=100};
    int steam=station_recipe(M_STEAM,48);
    CHECK(order_bill(g,steam,48,&b));
    sourcing(g,&b,&s);
    CHECK(!s.partial&&s.count==3&&missing(&s,M_WATER)==28&&missing(&s,M_OIL)==8&&missing(&s,M_COAL)==1);
    for(int i=0;i<s.count;i++)p->amount[s.rows[i].id]=s.rows[i].missing;
    CHECK(can_plan(g,steam,48)&&!s.links);
    p->tech[T_DRONES]=true;
    g->s.buildings[1].recipe=STATION_INPUTS;
    CHECK(order_bill(g,steam,48,&b)&&b.online[B_BOILER]&&!b.linked[B_BOILER]);
    sourcing(g,&b,&s);
    CHECK(!can_plan(g,steam,48)&&s.link_machine==B_BOILER&&s.links==1);
    CHECK(!s.count); // All raw ingredients are already present.
    g->s.buildings[1].recipe=STATION_DISPATCH;
    CHECK(order_bill(g,steam,48,&b));
    sourcing(g,&b,&s);
    CHECK(!s.count&&!s.links&&can_plan(g,steam,48));
    return true;
}

static bool batch(Game *g){
    start(g,0);
    SupplyBill b={0};Sourcing s;
    b.online[B_KILN]=true;
    b.need[M_GLASS]=3;
    b.need[P_GLASS]=8;
    b.need[M_ASH]=1;
    b.pending[P_GLASS]=4;
    b.pending[M_GLASS]=1;
    // Two loose glass plus two for vials. A single batch also covers ash.
    sourcing(g,&b,&s);
    CHECK(!s.partial&&s.count==3&&missing(&s,M_SAND)==3);
    CHECK(missing(&s,M_WOOD)==3&&missing(&s,M_WATER)==1);
    b.need[M_GLASS]++;
    sourcing(g,&b,&s);
    CHECK(s.count==3&&missing(&s,M_SAND)==6&&missing(&s,M_WOOD)==3);
    // The pack's sand serves the bill first, then the vials.
    b.need[M_SAND]=3;
    g->s.p.amount[M_SAND]=4;
    g->s.p.amount[M_CHAR]=2;
    sourcing(g,&b,&s);
    CHECK(s.count==1&&missing(&s,M_SAND)==5);
    b.pending[M_SAND]=5;
    sourcing(g,&b,&s);
    CHECK(!s.count);
    return true;
}

static bool reserves(Game *g){
    start(g,4);
    SupplyBill b={0};Sourcing s;
    Progress *p=&g->s.p;
    b.online[B_KILN]=true;
    b.need[P_GLASS]=4;
    p->amount[M_GLASS]=3;
    p->amount[M_CHAR]=1;
    int recipe=recipe_for(g,M_GLASS,false);
    CHECK(recipe>=0&&!order_set(g,recipe,2));
    sourcing(g,&b,&s);
    CHECK(s.count==1&&missing(&s,M_SAND)==3);
    p->orders[0].paused=1;
    sourcing(g,&b,&s);
    CHECK(!s.count);
    p->reserve_packs=p->amount[P_BATTERY]=2;
    b.need[P_BATTERY]=2;
    sourcing(g,&b,&s);
    CHECK(s.count==1&&missing(&s,P_BATTERY)==2&&s.rows[0].kind==SRC_STATION);
    p->reserve_packs=5;
    b.pending[P_BATTERY]=1;
    sourcing(g,&b,&s);
    CHECK(missing(&s,P_BATTERY)==4);
    b.pending[P_BATTERY]=0;
    b.manifest=true;
    sourcing(g,&b,&s);
    CHECK(!s.count);
    // A manual milestone may spend its own packs. Automation may not
    // spend the protected packs on power cores for that milestone.
    b.need[P_BATTERY]=0;
    b.need[P_CORE]=1;
    b.online[B_ASSEMBLER]=true;
    p->amount[P_RADIATOR]=1;
    p->amount[M_CO]=2;
    p->amount[M_STEAM]=2;
    sourcing(g,&b,&s);
    CHECK(s.count>0);
    p->reserve_packs=0;
    sourcing(g,&b,&s);
    CHECK(!s.count);
    return true;
}

static bool mining(Game *g){
    start(g,5);
    SupplyBill b={0};Sourcing s;
    Progress *p=&g->s.p;
    p->amount[M_COAL]=5;
    b.need[M_COAL]=25;
    p->wings[1]=(Wing){.raw=M_COAL_SEAM,.drones=8,.cargo=4,.goal=14};
    p->wing_lot[1]=10;
    sourcing(g,&b,&s);
    Point mark;
    CHECK(terrain_source(M_COAL,&mark)&&s.count==1);
    SourceRow r=s.rows[0];
    CHECK(r.id==M_COAL&&r.kind==SRC_MINE&&r.drone&&r.site.x==mark.x&&r.site.y==mark.y);
    CHECK(r.missing==10&&r.incoming==10);
    g->s.used=g->placed[B_DEPOT]=1;
    Building *dock=&g->s.buildings[0];
    *dock=(Building){.recipe=-1,.kind=B_DEPOT,.fraction=100};
    CHECK(stock_add(dock,M_COAL,2)==2);
    sourcing(g,&b,&s);
    CHECK(s.rows[0].missing==8&&s.rows[0].incoming==12);
    dock->disabled=true;
    p->wings[1].hold=1;
    sourcing(g,&b,&s);
    CHECK(s.rows[0].missing==16&&s.rows[0].incoming==4);
    p->wings[1].hold=0;
    g->wing_status[1]=W_EMPTY;
    sourcing(g,&b,&s);
    CHECK(s.rows[0].missing==16);
    p->wings[2]=(Wing){.raw=M_COAL,.drones=2,.goal=21};
    p->wings[3]=p->wings[2];
    sourcing(g,&b,&s);
    CHECK(s.rows[0].missing==4&&s.rows[0].incoming==16);
    b.pending[M_COAL]=5;
    sourcing(g,&b,&s);
    CHECK(s.rows[0].missing==4&&s.rows[0].incoming==11);
    b.pending[M_COAL]=0;
    p->wings[3].goal=100;
    sourcing(g,&b,&s);
    CHECK(s.count==1&&!s.rows[0].missing&&s.rows[0].incoming==20);
    return true;
}

static bool orchard(Game *g){
    start(g,7);
    SupplyBill bill={0};
    Sourcing source;
    bill.need[M_SEED]=4;bill.need[M_WATER]=4;
    bill.online[B_WASHER]=bill.linked[B_WASHER]=true;
    Progress *p=&g->s.p;
    // A hand batch is affordable. A staffed line should still quote the
    // sluice and leave four additional water for the Sky Orchard itself.
    p->amount[M_LEAF]=4;p->amount[M_SOIL]=1;p->amount[M_WATER]=4;
    sourcing(g,&bill,&source);
    CHECK(source.count==1&&find(&source,M_SEED)&&find(&source,M_SEED)->kind==SRC_HAND);
    p->auto_supply=1;
    sourcing(g,&bill,&source);
    CHECK(!source.partial&&!source.links&&source.count==3&&!find(&source,M_SEED));
    CHECK(missing(&source,M_MOSS)==2&&missing(&source,M_SOIL)==1&&missing(&source,M_WATER)==2);
    for(int i=0;i<source.count;i++)CHECK(source.rows[i].kind==SRC_MINE&&source.rows[i].drone);
    CHECK(p->amount[M_LEAF]==4&&p->amount[M_SOIL]==1&&p->amount[M_WATER]==4);
    return true;
}

static bool routes(Game *g){
    start(g,0);
    SupplyBill b={0};Sourcing s;
    b.need[P_GLASS]=2;
    sourcing(g,&b,&s);
    CHECK(s.count==1&&s.rows[0].kind==SRC_STATION&&s.rows[0].machine==B_KILN);
    g->s.p.tech[T_POTTERY]=false;
    sourcing(g,&b,&s);
    CHECK(s.count==1&&s.rows[0].kind==SRC_TECH&&s.rows[0].tech==T_POTTERY);
    b.need[P_GLASS]=0;b.need[P_WIRE]=6;
    g->s.p.amount[M_CU]=2;
    sourcing(g,&b,&s);
    CHECK(s.count==1&&s.rows[0].kind==SRC_HAND&&s.rows[0].missing==6);
    // The later iron route can supply plates from stock without bronze.
    start(g,2);
    b.need[P_WIRE]=0;b.need[P_PLATE]=8;b.online[B_PRESS]=true;
    g->s.p.amount[M_FE]=2;
    sourcing(g,&b,&s);
    CHECK(!s.count);
    // A cycle between glass and crushed glass must use fresh material.
    b.need[P_PLATE]=0;b.need[M_GLASS_DUST]=4;
    b.online[B_CRUSHER]=b.online[B_KILN]=true;
    sourcing(g,&b,&s);
    CHECK(!s.partial&&missing(&s,M_SAND)==3);
    b.need[M_GLASS_DUST]=0;b.need[M_AE_ORE]=10;
    sourcing(g,&b,&s);
    CHECK(s.partial&&s.count==1&&s.rows[0].kind==SRC_UNKNOWN&&!s.rows[0].drone);
    return true;
}

static bool live(Game *g){
    start(g,0);
    Progress *p=&g->s.p;
    p->amount[M_WOOD]=2;
    int saw=recipe_for(g,M_SAWDUST,false);
    CHECK(saw>=0&&!queue_job(g,saw,3)&&inventory(g,M_WOOD)==1);
    CHECK(queue_plan_site(g,B_BELT,128,-128,0,0,false));
    SupplyBill b;Sourcing s,again;
    supply_bill(g,&b);
    CHECK(b.need[M_WOOD]==2&&b.pending[M_SAWDUST]==3);
    Game *copy=malloc(sizeof *copy);CHECK(copy);
    memcpy(copy,g,sizeof *g);
    sourcing(g,&b,&s);
    sourcing(g,&b,&again);
    bool unchanged=!memcmp(copy,g,sizeof *g)&&!memcmp(&s,&again,sizeof s);
    free(copy);
    CHECK(unchanged&&s.count==1&&missing(&s,M_WOOD)==1);
    return true;
}

static bool campaign(Game *g){
    for(int tier=0;tier<TIERS;tier++){
        start(g,tier);
        SupplyBill b;Sourcing s;
        for(int i=max_i(1,tier*8);i<(tier+1)*8;i++){
            g->s.p.tech[i]=false;
            CHECK(manifest_bill(g,MAN_STUDY,i,&b));
            memset(b.online,1,sizeof b.online);
            sourcing(g,&b,&s);
            CHECK(s.count>0&&!s.partial);
            for(int j=0;j<s.count;j++)CHECK(s.rows[j].kind==SRC_MINE||s.rows[j].kind==SRC_HAND);
            g->s.p.tech[i]=true;
        }
        CHECK(manifest_bill(g,MAN_HUB,tier,&b));
        memset(b.online,1,sizeof b.online);
        sourcing(g,&b,&s);
        CHECK(s.count>0&&!s.partial);
        bool hand=false;
        for(int i=0;i<s.count;i++){
            SourceRow r=s.rows[i];
            CHECK(r.missing>0&&!r.incoming&&find(&s,r.id)==s.rows+i);
            if(r.kind==SRC_HAND){hand=true;CHECK(tier==0&&r.recipe>=0);continue;}
            CHECK(!hand&&r.kind==SRC_MINE&&r.drone==wing_material(g,r.id));
        }
    }
    SupplyBill all={0};Sourcing estimate;
    for(int i=1;i<B_COUNT;i++)for(int j=0;j<COUNT(machines[i].cost);j++){
        Stack s=machines[i].cost[j];
        all.need[s.id]+=s.n*1024;
    }
    memset(all.online,1,sizeof all.online);
    sourcing(g,&all,&estimate);
    CHECK(estimate.count>0&&!estimate.partial);
    g->s.p.won=true;
    g->s.p.orbital[0]=1;
    for(int kind=MAN_MODULE;kind<=MAN_SHIP;kind++){
        if(kind==MAN_SHIP)g->s.p.crown_mask=255;
        for(int i=0;i<(kind==MAN_CROWN?BELT_COUNT:4);i++){
            SupplyBill b;Sourcing s;
            CHECK(manifest_bill(g,kind,i,&b));
            memset(b.online,1,sizeof b.online);
            sourcing(g,&b,&s);
            CHECK(s.count>0&&!s.partial);
            for(int j=0;j<s.count;j++)CHECK(s.rows[j].kind==SRC_MINE);
        }
    }
    return true;
}

static bool forecast(Game *g){
    Sourcing s,again;
    for(int age=0;age<TIERS;age++){
        start(g,age);
        memset(&g->s.p.tech[age*8],0,8);
        g->s.p.tech[T_FREE]=true;
        age_sourcing(g,&s);
        CHECK(s.count>0&&!s.partial);
        for(int i=0;i<s.count;i++){
            SourceRow r=s.rows[i];
            CHECK(r.kind==SRC_MINE&&r.missing>0&&r.id<MAT_COUNT&&diggable(r.id,age));
        }
    }
    g->s.p.won=true;
    age_sourcing(g,&s);
    CHECK(!s.count&&!s.partial);

    start(g,1);
    Progress *p=&g->s.p;
    memset(&p->tech[T_STEAM],0,8);
    Game *copy=malloc(sizeof *copy);CHECK(copy);
    memcpy(copy,g,sizeof *g);
    age_sourcing(g,&s);
    age_sourcing(g,&again);
    bool unchanged=!memcmp(g,copy,sizeof *g)&&!memcmp(&s,&again,sizeof s);
    free(copy);
    CHECK(unchanged&&missing(&s,M_FE_ORE)==52);
    // Enough aluminium for plates must not introduce a later-age recipe.
    p->amount[M_AL]=40;
    age_sourcing(g,&again);
    CHECK(!memcmp(&s,&again,sizeof s));
    p->amount[M_AL]=0;
    // A missing lab is budgeted once, even after leaving Surface craft.
    g->placed[B_LAB]=1;
    age_sourcing(g,&again);
    CHECK(missing(&again,M_WOOD)==missing(&s,M_WOOD)-4);
    g->placed[B_CRATE]=1;
    age_sourcing(g,&again);
    CHECK(missing(&again,M_WOOD)==missing(&s,M_WOOD)-16);
    p->amount[M_FE_ORE]=7;
    age_sourcing(g,&again);
    CHECK(missing(&again,M_FE_ORE)==45);
    p->research=T_IRON;
    age_sourcing(g,&again);
    CHECK(missing(&again,M_FE_ORE)==41);
    p->research=0;p->tech[T_IRON]=true;
    age_sourcing(g,&s);
    CHECK(!memcmp(&s,&again,sizeof s));

    // Paid smelting releases four bars. The ore it holds is already gone.
    p->tech[T_LOGISTICS]=true;
    g->s.used=g->placed[B_SMELTER]=1;
    g->s.buildings[0]=(Building){.recipe=STATION_DISPATCH,.kind=B_SMELTER,.fraction=100};
    p->amount[M_CHAR]=1;
    int recipe=recipe_for(g,M_FE,false);
    CHECK(recipe>=0&&!queue_job(g,recipe,4)&&inventory(g,M_FE_ORE)==3);
    age_sourcing(g,&s);
    CHECK(missing(&s,M_FE_ORE)==41);
    CHECK(!order_set(g,recipe,4));
    age_sourcing(g,&again);
    CHECK(missing(&again,M_FE_ORE)==45);
    p->orders[0].paused=1;
    age_sourcing(g,&again);
    CHECK(missing(&again,M_FE_ORE)==41);
    // A live bill must still flag unfinished research and missing stations.
    SupplyBill b={0};b.need[M_STEEL]=20;
    sourcing(g,&b,&s);
    CHECK(s.count==1&&s.rows[0].kind==SRC_TECH&&s.rows[0].tech==T_STEEL);

    start(g,2);
    age_sourcing(g,&s);
    p->amount[P_BATTERY]=p->reserve_packs=16;
    age_sourcing(g,&again);
    CHECK(!memcmp(&s,&again,sizeof s));
    p->reserve_packs=0;
    age_sourcing(g,&again);
    CHECK(missing(&again,M_PB_ORE)<missing(&s,M_PB_ORE));

    start(g,4);
    age_sourcing(g,&s);
    CHECK(missing(&s,M_TI_ORE)>10);
    p->ground_radius[M_TI_ORE]=512;
    p->ground_site[M_TI_ORE]=(Point){88,1000};
    age_sourcing(g,&again);
    CHECK(!memcmp(&s,&again,sizeof s));
    p->wings[1]=(Wing){.raw=M_TI_ORE,.drones=2,.cargo=1,.goal=10};
    p->wing_lot[1]=10;
    age_sourcing(g,&again);
    CHECK(missing(&again,M_TI_ORE)==missing(&s,M_TI_ORE)-10);
    CHECK(find(&again,M_TI_ORE)->incoming==10);
    p->sandbox=true;
    age_sourcing(g,&s);
    CHECK(!s.count);
    return true;
}

int test_sourcing(void){
    Game *g=calloc(1,sizeof *g);
    bool ok=g&&drone_quote(g)&&stock_quote(g)&&batch(g)&&reserves(g)&&mining(g)&&
        routes(g)&&orchard(g)&&live(g)&&campaign(g)&&forecast(g);
    if(g)game_free(g);
    free(g);
    return !ok;
}
