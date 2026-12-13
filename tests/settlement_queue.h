// After deployment, give this scale fixture the ingredients for a long
// run. Every cut, shipment, recipe, machine, relocation and launch still
// goes through the ordinary game. No player actions once the queue starts.
#include "convoy.h"

static bool stock_ingredients(Game *g,Id id,int amount,int batches){
    for(int i=0;i<recipe_count;i++){
        const Recipe *r=&recipes[i];
        if(r->out.id!=id||r->out.n!=amount)continue;
        for(int j=0;j<COUNT(r->in);j++)if(r->in[j].n){
            int delta=batches*r->in[j].n,old=inventory(g,r->in[j].id);
            gain(g,r->in[j].id,delta);
            CHECK(inventory(g,r->in[j].id)==old+delta);
        }
        return true;
    }
    return false;
}

static bool launch_eight(Game *g,const Stack bill[4],const DropPlan *drop){
    Progress *p=&g->s.p;
    int kinds[]={B_ELEVATOR,B_COMPUTER,B_ARC,B_CHIP,B_SOLAR,B_SOLAR,B_SOLAR,B_PRESS};
    for(int i=0;i<COUNT(kinds);i++)CHECK(install(g,i+3,kinds[i],3));
    CHECK(stock_ingredients(g,P_BATTERY,20,180));
    CHECK(stock_ingredients(g,P_FUSION,5,308));
    CHECK(stock_ingredients(g,P_ANCHOR,4,128));
    int cost[ITEM_COUNT];
    solar_outpost_parts(cost);
    for(int id=1;id<ITEM_COUNT;id++)if(cost[id]&&id!=P_PLATE)gain(g,id,cost[id]*YARD_OUTPOSTS);
    CHECK(stock_ingredients(g,P_PLATE,12,8*YARD_OUTPOSTS));
    for(int i=0;i<30;i++)CHECK(advance(g));
    CHECK(!inventory(g,P_PLATE)&&!p->made[P_PLATE]);
    int solar=g->placed[B_SOLAR],ports=g->placed[B_DEPOT],initial=p->port.commissioned[FORGE];
    int held[ITEM_COUNT];
    memcpy(held,p->amount,sizeof held);
    CHECK(convoy_set(g,FORGE,8)&&yard_configure(g,YARD_ORE|YARD_PARTS,12,8192,false));
    CHECK(yard_allow_outposts(g,YARD_OUTPOSTS)&&convoy_start(g));
    uint64_t start=p->elapsed,drone_packs=0,freight=0;
    int low=INT_MAX,peak=0,flights=0;
    bool saved=false;
    while(p->port.commissioned[FORGE]<initial+8&&p->elapsed-start<350000){
        CHECK(advance(g));
        int out=p->port.commissioned[FORGE]-initial;
        int working=0,cargo=0;
        for(int j=0;j<MAX_MARKS;j++){
            working+=p->wings[j].drones;
            cargo+=p->wings[j].cargo;
        }
        peak=max_i(peak,working);
        low=min_i(low,inventory(g,P_BATTERY));
        CHECK(p->delivered+ (uint64_t)cargo<=p->drone_ore);
        if(out!=flights){
            CHECK(out==flights+1);
            flights=out;
            printf("Forge %d at %" PRIu64 " ticks, %" PRIu64 " ore cut, %d route extensions.\n",
                   out,p->elapsed-start,p->drone_ore,g->placed[B_DEPOT]-ports);
            fflush(stdout);
        }
        if(!saved&&out>=3&&cargo&&p->yard.ore_marks){
            drone_packs=g->drone_packs;
            freight=g->shipping_packs;
            CHECK(checkpoint(g));
            saved=true;
        }
    }
    drone_packs+=g->drone_packs;
    freight+=g->shipping_packs;
    int added=g->placed[B_DEPOT]-ports;
    uint64_t target=8*(bill[0].n+bill[1].n);
    if(flights<8)fprintf(stderr,"Queue stopped. %s, %s, %s\n",convoy_status(g),g->yard_ore,g->yard_parts);
    CHECK(saved&&flights==8&&peak==98304&&added>0&&added<=YARD_OUTPOSTS);
    CHECK(!p->convoy.running&&!p->yard.mode&&!p->yard.outposts&&!p->yard.ore_marks);
    CHECK(!g->plans&&!g->upgrades&&p->yard.groups==8&&g->placed[B_SOLAR]==solar+7*added);
    CHECK(p->drone_ore==target&&p->delivered==target);
    CHECK(p->cargo_sent==target+8*(bill[2].n+bill[3].n));
    CHECK(!g->s.job_count&&p->made[P_PLATE]==(uint64_t)added*cost[P_PLATE]);
    CHECK(inventory(g,M_STEEL)==held[M_STEEL]-16*added);
    for(int id=1;id<ITEM_COUNT;id++)if(cost[id]&&id!=P_PLATE)
        CHECK(inventory(g,id)==held[id]-added*cost[id]);
    for(int j=0;j<2;j++){
        CHECK(p->harvested[bill[j].id]==(uint64_t)8*bill[j].n);
        CHECK(!inventory(g,bill[j].id)&&!ship_credit(g,FORGE,j));
    }
    int left=inventory(g,P_BATTERY);
    CHECK(INITIAL+p->made[P_BATTERY]==drone_packs+freight+drop->packs+2*added+p->yard.groups+left);
    CHECK(port_valid(g)&&wings_valid(g)&&convoy_valid(g));
    printf("Queue: %d flights, %d drones at peak, %" PRIu64 " ore, %" PRIu64 " cargo, "
           "%" PRIu64 " jobs, %d new depots, %" PRIu64 " ticks.\n",
           flights,peak,p->drone_ore,p->cargo_sent,p->yard.jobs,added,p->elapsed-start);
    printf("Packs: %d initial + %" PRIu64 " made, %" PRIu64 " mining and moves, %" PRIu64 " freight and launches, "
           "%d drops, %" PRIu64 " groups, %d left. Low %d.\n",
           INITIAL,p->made[P_BATTERY],drone_packs,freight,drop->packs+2*added,p->yard.groups,left,low);
    return true;
}
