// Uses the same equipped asteroid dock as the manual Starport tests.
#include "mining_plan.h"
#include "helios.h"
#include "procure.h"
#include "studies.h"
#include "outpost.h"

static bool kits(Game *g){
    SupplyBill bill;
    CHECK(!kit_target((SiteKit){B_NONE,1,0,false}));
    CHECK(!kit_target((SiteKit){B_CRATE,1,0,true}));
    CHECK(!kit_target((SiteKit){B_ASSEMBLER,MAX_BUILDINGS+1,0,false}));
    CHECK(!select_manifest(g,MAN_SITE,INT_MAX)&&!manifest_bill(g,MAN_SITE,-1,&bill));
    for(int b=1;b<B_COUNT;b++){
        Stack fuel=kit_fuel(b);
        if(fuel.id)CHECK(burn_time(b,fuel.id)>0);
        for(int level=0;level<4;level++)for(int n=1;n<=MAX_BUILDINGS;n*=16){
            int id=kit_target((SiteKit){b,n,level,!!fuel.id});
            CHECK(id&&manifest_bill(g,MAN_SITE,id,&bill));
            SiteKit k=site_kit(id);
            CHECK(k.kind==b&&k.level==level&&k.count==n&&k.fuel==!!fuel.id);
            int expected[ITEM_COUNT]={0};
            expected[P_PLATE]=n*level*(level+1);
            expected[fuel.id]+=n*fuel.n;
            for(int j=0;j<3;j++){
                Stack s=machines[b].cost[j];expected[s.id]+=s.n*n;
            }
            CHECK(bill.count>0&&bill.count<=5);
            for(int j=1;j<ITEM_COUNT;j++)CHECK(bill.need[j]==expected[j]);
        }
    }
    int id=kit_target((SiteKit){B_FUSION,4,1,true});
    CHECK(select_manifest(g,MAN_SITE,id)&&manifest_valid(g));
    CHECK(reload(g)&&g->s.p.manifest_kind==MAN_SITE&&g->s.p.manifest_id==id);
    return true;
}

static bool autonomous(Game *g){
    Progress *p=&g->s.p;YardSupply *y=&p->yard;
    int manifest=p->manifest_id;
    CHECK(convoy_set(g,CARRIER,1));
    CHECK(!yard_configure(g,YARD_INPUTS,2,64,false)&&!yard_configure(g,YARD_ALL,13,64,false));
    CHECK(!yard_configure(g,YARD_ALL,2,wing_limit(g)+1,false)&&!convoy_relays(g,1));
    CHECK(yard_configure(g,YARD_ALL,2,128,false));
    p->reserve_packs=5;p->reserve_steam=3;
    gain(g,P_BATTERY,5);gain(g,P_DRONE,256);
    gain(g,P_FRAME,42);gain(g,P_MOTOR,64);
    gain(g,M_INVAR,4);gain(g,P_PLATE,4);gain(g,P_TUBE,2);gain(g,M_STEAM,5);
    g->s.marks[0]=(Mark){9,500,true};p->mark_radius[0]=128;
    snprintf(p->mark_name[0],sizeof p->mark_name[0],"Keep this mark");
    CHECK(convoy_start(g));
    play(g,60);
    CHECK(yard_block(g)&&!y->groups&&!y->jobs&&!y->inputs);
    CHECK(install(g,B_COMPUTER,2)&&install(g,B_ASSEMBLER,3));
    play(g,60);
    CHECK(studies_computer(g)>=0&&!yard_block(g));
    CHECK(!y->groups&&!y->jobs&&!y->inputs&&inventory(g,P_BATTERY)==5);
    CHECK(inventory(g,M_STEAM)==5&&inventory(g,M_INVAR)==4);
    gain(g,P_BATTERY,1);
    play(g,60);
    CHECK(!y->groups&&y->jobs==1&&inventory(g,P_BATTERY)==5);
    CHECK(inventory(g,M_STEAM)==3&&inventory(g,M_INVAR)==0&&inventory(g,P_PLATE)==0);
    CHECK(p->port.cargo[0][2]==48&&p->port.cargo[0][3]==64);
    convoy_pause(g);
    gain(g,P_BATTERY,5);play(g,45);
    CHECK(!y->groups&&y->mode==YARD_ALL&&inventory(g,P_BATTERY)==10);
    CHECK(reload(g)&&convoy_start(g));
    play(g,90);
    CHECK(y->groups==1&&y->ore_marks);
    CHECK(p->drone_ore>0);
    CHECK(reload(g));
    CHECK(y->groups==1&&y->ore_marks&&inventory(g,P_DRONE)==0);
    CHECK(p->manifest_kind==MAN_SITE&&p->manifest_id==manifest&&!p->manifest_auto);
    int mask=y->ore_marks;
    y->input_marks=mask;CHECK(!convoy_valid(g));y->input_marks=0;
    convoy_pause(g);
    int limit=16000;
    while(y->ore_marks&&--limit)play(g,1);
    CHECK(limit&&inventory(g,P_DRONE)==256);
    CHECK(p->drone_ore==12288&&inventory(g,P_BATTERY)==6&&y->groups==1);
    CHECK(convoy_start(g));
    while((convoy_total(g)||p->port.flight)&&--limit)play(g,1);
    CHECK(limit&&ship_rank(g,CARRIER)==1&&p->cargo_sent==12400);
    CHECK(!p->convoy.running&&!y->mode&&p->delivered==p->drone_ore&&inventory(g,P_BATTERY)==5);
    CHECK(g->s.marks[0].x==9&&g->s.marks[0].y==500&&!strcmp("Keep this mark",p->mark_name[0]));
    CHECK(wing_limit(g)&&wings_valid(g)&&convoy_valid(g)&&port_valid(g)&&reload(g));
    printf("Queue: 1 shipment, 1 crew order, 12,288 cuts, 1 launch. 5 protected packs and 3 steam left.\n");
    return true;
}

static bool relay_orders(Game *g){
    Progress *p=&g->s.p;
    CHECK(!convoy_relays(g,1)&&!convoy_total(g));
    for(int i=0;i<4;i++){
        if(!i)continue;
        p->port.commissioned[i]=1;
        for(int j=0;j<2;j++)p->belt_ore[ships[i].site[j]]+=8192>>j;
    }
    p->dawn.primed=p->dawn.paid=p->dawn.restored=DAWN_ALL;
    CHECK(port_valid(g)&&dawn_valid(g)&&!convoy_eligible(g));
    CHECK(convoy_set(g,CARRIER,1)&&convoy_eligible(g)==1&&convoy_relays(g,1)&&convoy_total(g)==2);
    CHECK(convoy_set(g,CARRIER,0)&&!convoy_total(g)&&!p->yard.relays);
    p->port.commissioned[0]=2;
    for(int j=0;j<2;j++)p->belt_ore[ships[0].site[j]]+=16384>>j;
    CHECK(port_valid(g)&&convoy_relays(g,1)&&convoy_relay(g)==0);
    CHECK(yard_configure(g,YARD_ORE,2,128,false));
    Stack bill[4];relay_bill(CARRIER,bill);
    for(int j=0;j<4;j++){
        gain(g,bill[j].id,bill[j].n-(j==0?16:0));
        if(j<2)p->belt_ore[ships[0].site[j]]+=bill[j].n;
    }
    Building *dock=&g->s.buildings[0];
    CHECK(stock_add(dock,bill[0].id,16)==16);
    dock->disabled=true;g->power_dirty=true;
    gain(g,P_BATTERY,4);
    CHECK(convoy_start(g)&&reload(g));
    play(g,120);
    CHECK(strstr(g->yard_ore,"depot 1")&&p->yard.groups==1&&inventory(g,P_BATTERY)==9);
    CHECK(!p->helios.paid&&stock_count(dock,bill[0].id)==16&&convoy_valid(g));
    dock->disabled=false;g->power_dirty=true;
    p->reserve_packs=9;
    play(g,500);
    CHECK(!p->helios.paid&&!stock_count(dock,bill[0].id)&&convoy_lift(g)>=0&&!p->yard.ore_marks);
    CHECK(!relay_block(g,CARRIER)&&reload(g));
    p->reserve_packs=8;
    play(g,4);
    CHECK(inventory(g,P_BATTERY)==8&&!convoy_total(g)&&!p->yard.mode&&!p->convoy.running);
    CHECK(p->helios.paid==1&&!ship_credit(g,CARRIER,0)&&!ship_credit(g,CARRIER,1));
    CHECK(!convoy_relays(g,1)&&!install_relay(g,0)&&!p->yard.relays&&convoy_valid(g));
    CHECK(helios_valid(g)&&port_valid(g)&&reload(g));
    puts("Queue: saved stranded cargo, recovered 16 ore, no replacement crew. One paid relay.");
    return true;
}

static bool extend_range(Game *g){
    game_free(g);
    CHECK(prepare(g)&&install(g,B_COMPUTER,2));
    Progress *p=&g->s.p;
    CHECK(!yard_allow_outposts(g,1));
    CHECK(yard_configure(g,YARD_ORE,1,8,false));
    CHECK(!yard_allow_outposts(g,-1)&&!yard_allow_outposts(g,33));
    p->reserve_packs=7;
    gain(g,P_BATTERY,10);gain(g,P_DRONE,8);
    gain(g,P_FRAME,48); // The first freight carrier takes its own frames.
    play(g,4);
    int cost[ITEM_COUNT];
    solar_outpost_parts(cost);
    CHECK(cost[P_DRONE]==2&&cost[P_PLATE]==96);
    for(int id=1;id<ITEM_COUNT;id++)if(cost[id])gain(g,id,cost[id]-(id==M_GLASS));
    // At this rank, sector two is the last one the local depot can reach.
    Point stop=belt_site(g->w.seed,0,2);
    g->s.marks[0]=(Mark){stop.x,stop.y,true};
    p->mark_radius[0]=512;
    CHECK(!wing_order(g,0,asteroids[0].ore,8,8,true));
    p->wing_step[0]=1;
    p->wings[0].scanned=4*512*512;
    p->yard.ore_marks=1;
    CHECK(convoy_start(g)&&!yard_allow_outposts(g,1));
    play(g,100);
    CHECK(yard_stranded(g)==0&&strstr(g->yard_ore,"needs a depot"));
    CHECK(!g->plans&&inventory(g,P_BATTERY)==10&&inventory(g,P_DRONE)==2);
    convoy_pause(g);
    CHECK(yard_allow_outposts(g,1)&&reload(g)&&p->yard.outposts==1);
    play(g,60);CHECK(!g->plans&&p->yard.outposts==1);
    CHECK(convoy_start(g));
    play(g,90);
    CHECK(!g->plans&&p->yard.outposts==1&&strstr(g->yard_ore,"Glass"));
    gain(g,M_GLASS,1);
    p->reserve_packs=8;
    play(g,60);
    CHECK(!g->plans&&p->yard.outposts==1&&inventory(g,P_BATTERY)==10);
    p->reserve_packs=7;
    for(int i=0;i<40&&p->yard.outposts;i++)play(g,1);
    CHECK(g->plans==8&&!p->yard.outposts&&inventory(g,P_BATTERY)==8);
    CHECK(inventory(g,P_DRONE)==1&&reload(g));
    play(g,480);
    CHECK(g->placed[B_DEPOT]==2&&g->placed[B_SOLAR]==7);
    CHECK(!g->plans&&!g->upgrades&&!p->yard.outposts&&inventory(g,P_DRONE)==0);
    CHECK(crown_depot(g,0,3)>=0&&inventory(g,P_BATTERY)==7);
    CHECK(!inventory(g,P_PLATE)&&!inventory(g,M_GLASS));
    CHECK(convoy_valid(g)&&reload(g));
    puts("Route extension: waited for a permit, glass and the reserve. Paid for one depot, seven arrays and the move.");
    return true;
}

int test_yard(void){
    Game *g=calloc(1,sizeof *g);
    if(!g)return 1;
    bool ok=prepare(g)&&kits(g)&&autonomous(g)&&relay_orders(g)&&extend_range(g);
    game_free(g);free(g);
    return !ok;
}
