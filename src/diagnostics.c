#define _POSIX_C_SOURCE 200809L
#include "app.h"
#include "experiment.h"
#include "relay.h"
#include "drones.h"
#include "crown.h"
#include "procure.h"
#include "freight.h"
#include "service.h"
#include "contracts.h"
#include "convoy.h"
#include "studies.h"
#include "solar.h"
#include "dawn.h"
#include "helios.h"
#include <sys/stat.h>
#include <errno.h>
#include <inttypes.h>

static void render(App *a,double dt){
    begin_input(a);
    frame(a,dt);
}
static void simulate(App *a,int ticks){
    for(int j=0;j<ticks;j++){
        tick_game(a->g,0,0,false);
        experiment_tick(a);
        fleet_tick(a);
    }
    a->time=ticks/30.;
}
static void district(App *a,int rows){
    new_game(a,2177,true,EMPTY,-1);
    Game *g=a->g;
    for(int y=0;y<rows;y++){
        Building *line=&g->s.buildings[g->s.used];
        for(int j=0;j<20;j++)line[j]=(Building){.x=j*TILE,.y=2*y*TILE,.kind=B_BELT,.recipe=-1};
        g->s.used+=20;
        line[0].kind=B_DRILL;line[0].level=1;line[0].dir=2;
        line[18].kind=B_CRATE;
        line[19].kind=B_TURBINE;line[19].x=0;line[19].y+=TILE;
        stock_add(&line[19],M_STEAM,50);
        rect_cells(&g->w,-32,line[0].y+6,32,4,M_CU_ORE);
    }
    if(rows==MAX_BUILDINGS/20)while(g->s.used<MAX_BUILDINGS){
        int i=g->s.used++;
        g->s.buildings[i]=(Building){.x=(i-rows*20)*TILE,.y=-TILE,.kind=B_CRATE,.recipe=-1};
    }
    rebuild_sites(g);
    focus_camera(a,132,96);
    a->cam.zoom=3;
}
static void drone_scene(App *a,const char *name){
    new_game(a,2177,false,PLANET,-1);
    Game *g=a->g;Progress *p=&g->s.p;
    if(!strcmp(name,"drones")){open_panel(a,DISPATCHER);a->tab=3;a->detail=-1;return;}
    p->tier=5;p->elapsed=660;
    memset(p->tech,1,T_TELEPORT+1);
    int kinds[]={B_DEPOT,B_SOLAR,B_SOLAR,B_SOLAR,B_BATTERY};
    for(int i=0;i<COUNT(kinds);i++){
        int kind=kinds[i];Pos x=48+i*TILE;
        for(int j=0;j<3;j++){Stack part=machines[kind].cost[j];if(part.id)gain(g,part.id,part.n);}
        rect_cells(&g->w,x,-16,TILE,TILE,M_AIR);
        place(g,kind,x,-16,0,false);
    }
    gain(g,P_BATTERY,12);gain(g,P_DRONE,64);
    Id ore[]={M_CU_ORE,M_FE_ORE,M_AU_ORE,M_TI_ORE,M_LI_ORE};
    const char *sites[]={"Western banks","Iron galleries","Orchid fault","Titan pit","High salt"};
    for(int i=0;i<COUNT(sites);i++){
        Point q;terrain_source(ore[i],&q);g->s.marks[i]=(Mark){q.x,q.y,true};
        p->mark_radius[i]=64<<min_i(2,i);
        snprintf(p->mark_name[i],24,"%s",sites[i]);
        if(strcmp(name,"wings")&&i!=4)wing_assign(g,i,ore[i],i==0?20:i==2?4:8,i?1024:400);
    }
    if(strcmp(name,"wings")){p->wings[2].hold=1;simulate(a,!strcmp(name,"working")?113:112);}
    else simulate(a,2);
    if(!strcmp(name,"dronefield")){a->cam.zoom=4;a->cam.x=12;a->cam.y=6;return;}
    choose_wing(a,0,M_CU_ORE);
}
static void colonists(App *a){
    Game *g=a->g;Progress *p=&g->s.p;
    p->crown_mask=255;
    for(int i=0;i<4;i++)p->orbital[i]=16;
    for(int k=0;k<SHIP_TYPES;k++){
        p->port.commissioned[k]=1;
        for(int i=0;i<2;i++){
            int b=ships[k].site[i];p->belt_ore[b]=crown[b].ore+(8192>>i);
        }
        for(int i=0;i<3;i++){
            Stack s=nurseries[k].feed[i];if(s.id)gain(g,s.id,s.n*3);
        }
        Stack bill[4];dawn_bill(g,k,bill);
        for(int i=1;i<4;i++)gain(g,bill[i].id,bill[i].n);
    }
    gain(g,P_DRONE,4096);gain(g,P_BATTERY,32);gain(g,P_PLATE,140);
    const int facilities[]={B_DEPOT,B_SOLAR,B_SUPPLY,B_FUSION};
    for(int k=0;k<COUNT(facilities);k++){
        for(int i=0;i<3;i++){
            Stack s=machines[facilities[k]].cost[i];if(s.id)gain(g,s.id,s.n*12);
        }
    }
    place(g,B_DEPOT,48,-16,0,false);place(g,B_SOLAR,64,-16,0,false);
}
static Building *example_machine(Game *g,int k,Pos x){
    for(int j=0;j<3;j++){
        Stack s=machines[k].cost[j];
        if(s.id)gain(g,s.id,s.n);
    }
    rect_cells(&g->w,x,-16,TILE,TILE,M_AIR);
    return place(g,k,x,-16,0,false);
}
static bool descent_scene(App *a,const char *name){
    new_game(a,2177,false,PLANET,-1);
    Game *g=a->g;
    Progress *p=&g->s.p;
    if(strstr(name,"ready")||strstr(name,"built")){
        memset(p->tech,1,T_CAST+1);
        gain(g,M_SAND,4);gain(g,P_TUBE,2);gain(g,P_WIRE,3);
    }
    if(strstr(name,"built")){
        p->tech[T_HARVEST]=p->tech[T_JETS]=true;
        if(!example_machine(g,B_CRATE,48))return false;
        gain(g,M_STONE,storage_capacity(g,M_STONE));
        set_rubble_trip(g,true);
    }
    open_panel(a,GUIDE);a->sub=8;
    return true;
}
static bool bore_scene(App *a,const char *name){
    new_game(a,2177,false,PLANET,-1);
    Game *g=a->g;Progress *p=&g->s.p;
    p->tier=1;p->elapsed=800;
    memset(p->tech,1,strstr(name,"locked")?T_BORE:T_BORE+1);
    gain(g,M_STEAM,18);
    if(!strstr(name,"low")){
        for(int j=0;j<3;j++){
            Stack s=machines[B_DRILL].cost[j];
            if(s.id)gain(g,s.id,s.n);
        }
    }
    if(strstr(name,"live")){
        BorePlan q;
        bore_plan(g,M_CU_ORE,&q);
        const char *err=bore_build(g,&q);
        if(err){fprintf(stderr,"Bore scene: %s\n",err);return false;}
        simulate(a,142);
        if(strstr(name,"freight")){
            p->tech[T_LOGISTICS]=true;
            if(!example_machine(g,B_ASSEMBLER,80))return false;
            set_freight(g,true);simulate(a,5);
        }
        bore_view(a,0);a->selected=0;a->sub=1;
    }else if(strstr(name,"wide")){
        p->tier=3;memset(p->tech,1,T_ROBOTICS+1);
        gain(g,P_PLATE,2);gain(g,P_BATTERY,2);
        gain(g,M_STEAM,16);p->reserve_steam=8;
        bore_view(a,M_SN_ORE);a->bore_review.level=1;a->bore_review.packs=true;
    }else{
        bore_view(a,M_CU_ORE);
        if(strstr(name,"pick")){a->sub=2;a->focus=0;}
    }
    return true;
}
static bool power_scene(App *a,const char *name){
    new_game(a,2177,false,PLANET,-1);
    Game *g=a->g;Progress *p=&g->s.p;
    p->tier=4;p->elapsed=1200;
    g->w.tick=1200;
    memset(p->tech,1,T_DRONES+1);
    if(strstr(name,"empty")){simulate(a,3);grid_view(a,-1);return true;}
    int count=strstr(name,"large")?128:4;
    for(int i=0;i<count;i++){
        Pos x=48+i*288;
        rect_cells(&g->w,x,-48,112,48,M_AIR);
        for(int k=0;k<(i%4==1?1:2);k++)if(!example_machine(g,B_SOLAR,x+k*16))return false;
        Building *cpu=example_machine(g,B_COMPUTER,x+32);
        if(!cpu)return false;
        cpu->level=i%4==1?2:i%4==3?0:1;
        if(i%4==1)continue;
        Building *b=example_machine(g,B_TURBINE,x+48);
        if(!b)return false;
        if(i%4==2)stock_add(b,M_STEAM,384);
        Building *bank=example_machine(g,B_BATTERY,x+64);
        if(!bank)return false;
        bank->energy=6300+i%4*1800;
    }
    gain(g,M_STEAM,112);
    simulate(a,3);
    grid_view(a,strstr(name,"large")?-1:0);
    return true;
}
static bool service_regions(App *a){
    Game *g=a->g;
    for(int j=0;j<12;j++){
        bool land=j>=BELT_COUNT;
        Point q=land?land_site(g->w.seed,j-BELT_COUNT,0):belt_site(g->w.seed,j,0);
        for(int i=0;i<2;i++){
            int kind=i?B_GENERATOR:B_DEPOT;
            for(int n=0;n<3;n++){
                Stack cost=machines[kind].cost[n];
                if(cost.id)gain(g,cost.id,cost.n);
            }
            Building *b=place(g,kind,q.x+TILE*(i?(land?-3:1):-2),q.y-TILE,0,false);
            if(!b)return false;
            if(!i&&(j==4||j==5)){
                if(stock_add(b,j==4?M_FE_ORE:M_CU_ORE,j==4?1216:1450)!=(j==4?1216:1450))return false;
            }
        }
    }
    gain(g,M_OIL,320);gain(g,P_BATTERY,43);gain(g,P_DRONE,8);
    simulate(a,62);
    service_view(a,-1);a->sub=1;
    return true;
}

static bool probe_scene(App *a,const char *name){
    new_game(a,2177,false,PLANET,-1);
    Game *g=a->g;Progress *p=&g->s.p;
    p->tier=4;p->elapsed=2400;
    memset(p->tech,1,T_DRONES+1);
    if(!example_machine(g,B_DEPOT,48)||!example_machine(g,B_SOLAR,64))return false;
    simulate(a,3);
    if(strstr(name,"empty")){probe_view(a,-1,0);return true;}
    Point q;
    if(!terrain_source(M_TI_ORE,&q))return false;
    g->s.marks[0]=(Mark){q.x,q.y,true};
    p->mark_radius[0]=128;
    snprintf(p->mark_name[0],24,"Titan pit");
    ProbePlan plan;
    probe_plan(g,0,M_TI_ORE,&plan);
    if(!plan.routed)return false;
    for(Id id=1;id<ITEM_COUNT;id++){
        if(id==P_BATTERY&&strstr(name,"low"))continue;
        if(plan.cost[id])gain(g,id,plan.cost[id]);
    }
    if(strstr(name,"fuel")){
        probe_plan(g,0,M_TI_ORE,&plan);
        if(send_probe(g,&plan))return false;
        simulate(a,3);
        Building *gen=building_at(g,plan.generator.x,plan.generator.y);
        Building *b=building_at(g,plan.depot.x,plan.depot.y);
        if(!b||!gen||stock_add(b,M_TI_ORE,3)!=3)return false;
        stock_take(gen,M_OIL,32);
        gen->fuel=0;
        gain(g,P_BATTERY,5);p->reserve_packs=2;
        if(strstr(name,"regions"))return service_regions(a);
        gain(g,M_OIL,64);gain(g,P_DRONE,1);
        simulate(a,60);
        if(strstr(name,"auto")){
            if(set_tender(g,(int)(b-g->s.buildings),true))return false;
            simulate(a,70);
        }
        if(strstr(name,"done"))simulate(a,120);
        service_view(a,0);
    }else probe_view(a,0,M_TI_ORE);
    return true;
}
static bool study_scene(App *a,const char *name){
    new_game(a,2177,false,PLANET,-1);
    Game *g=a->g;Progress *p=&g->s.p;
    p->tier=2;p->elapsed=2400;
    memset(p->tech,1,T_ELECTRIC+1);
    if(!example_machine(g,B_LAB,48))return false;
    Building *b=example_machine(g,B_TURBINE,64);
    if(!b||!stock_add(b,M_STEAM,100))return false;
    if(!strstr(name,"empty")&&!example_machine(g,B_COMPUTER,80))return false;
    for(int j=0;j<3;j++){
        Stack s=techs[T_WIRING].cost[j];
        gain(g,s.id,s.n);
    }
    gain(g,M_QUARTZ,5);gain(g,M_GLASS,4);gain(g,P_KIT1,3);
    simulate(a,3);
    if(strstr(name,"mine")){
        p->tier=5;memset(p->tech,1,T_TELEPORT+1);p->tech[T_ALUMINIUM]=false;
        if(!example_machine(g,B_ASSEMBLER,96)||!example_machine(g,B_DEPOT,112))return false;
        gain(g,P_KIT2,3);gain(g,M_GRAPHITE,3);gain(g,P_DRONE,4);gain(g,P_BATTERY,6);
        p->reserve_packs=2;simulate(a,4);
        if(!studies_start_mining(g,T_ALUMINIUM))return false;
        simulate(a,76);study_view(a,T_ALUMINIUM);return true;
    }
    if(strstr(name,"run")||strstr(name,"low")||strstr(name,"bay")){
        if(!studies_start(g,STUDY_AGE+2,true))return false;
        simulate(a,63);
        if(strstr(name,"low")){b->disabled=g->power_dirty=true;simulate(a,3);}
    }
    if(strstr(name,"bay")){
        focus_camera(a,64,-36);a->cam.zoom=strstr(name,"wide")?3:5;
        a->ui_off=true;
    }else if(strstr(name,"station")){
        open_panel(a,STATION);a->selected=(int)(first_machine(g,B_COMPUTER)-g->s.buildings);
    }else if(strstr(name,"tree"))pick_tech(a,T_NETWORK);
    else study_view(a,T_NETWORK);
    return true;
}
static bool lift_scene(App *a,const char *name){
    new_game(a,2177,false,PLANET,-1);
    Game *g=a->g;Progress *p=&g->s.p;
    p->won=true;p->tier=TIERS-1;p->elapsed=2400;
    memset(p->tech,1,sizeof p->tech);colonists(a);
    if(strstr(name,"empty")){lift_view(a,-1);return true;}
    for(int j=0;j<3;j++){
        Stack s=machines[B_ELEVATOR].cost[j];gain(g,s.id,10*s.n);
    }
    Building *home=place(g,B_ELEVATOR,80,-16,0,false);
    if(!home)return false;
    for(int j=0;j<LAND_COUNT;j++){
        Point q=land_site(g->w.seed,j,0);
        Pos x=q.x-80,y=q.y-16;
        rect_cells(&g->w,x,y,48,16,M_AIR);
        Building *solar=place(g,B_SOLAR,x,y,0,false);
        Building *dock=place(g,B_DEPOT,x+16,y,0,false);
        Building *b=place(g,B_ELEVATOR,x+32,y,0,false);
        if(!b||!solar||!dock)return false;
        b->level=j;solar->level=3;
        if(!j&&strstr(name,"low")){
            solar->disabled=true;
            for(int k=0;k<3;k++){
                Stack cost=machines[B_POLE].cost[k];if(cost.id)gain(g,cost.id,cost.n);
            }
            if(!place(g,B_POLE,x+16,y-16,0,false))return false;
        }
    }
    simulate(a,366);
    if(strstr(name,"station")){
        open_panel(a,STATION);a->selected=(int)(home-g->s.buildings);
    }else if(strstr(name,"bay")){
        focus_camera(a,64,-39);a->cam.zoom=strstr(name,"wide")?3:5;
        a->ui_off=true;
    }else lift_view(a,(int)(home-g->s.buildings));
    return true;
}
static bool convoy_scene(App *a,const char *name){
    if(!lift_scene(a,strstr(name,"empty")?"liftempty":"lifts"))return false;
    Game *g=a->g;Progress *p=&g->s.p;
    p->reserve_packs=8;
    if(!strstr(name,"empty")){
        const int sizes[]={1,2,2,1};
        for(int t=0;t<SHIP_TYPES;t++){
            if(!convoy_set(g,t,sizes[t]))return false;
            Stack bill[4];ship_bill(g,t,bill);
            for(int j=0;j<4;j++){
                int units=t?bill[j].n/2:bill[j].n;
                gain(g,bill[j].id,units);
                if(j<2)p->belt_ore[ships[t].site[j]]+=units;
            }
        }
        bool low=strstr(name,"low")!=NULL;
        if(low||strstr(name,"run")){
            if(low)p->reserve_packs=p->amount[P_BATTERY];
            if(!convoy_start(g))return false;
            simulate(a,low?1360:120);
            if(low&&p->port.work[0]!=ship_energy(g,0))return false;
        }
    }
    convoy_view(a,0);
    if(strstr(name,"supply")){
        p->dawn.primed=p->dawn.paid=p->dawn.restored=DAWN_ALL;
        if(!example_machine(g,B_COMPUTER,128)||!example_machine(g,B_ASSEMBLER,112)||
           !example_machine(g,B_FUSION,96))return false;
        Building *plant=building_at(g,96,-16);
        if(!plant||!stock_add(plant,M_DEUTERIUM,4))return false;
        simulate(a,2);
        if(!convoy_relays(g,DAWN_ALL)||!yard_configure(g,YARD_ALL,2,128,false))return false;
        a->modal=strstr(name,"route")?2:1;
        if(a->modal==2&&!yard_allow_outposts(g,4))return false;
    }
    return true;
}
static bool helios_scene(App *a,const char *name){
    new_game(a,2177,false,PLANET,-1);
    Game *g=a->g;Progress *p=&g->s.p;
    p->won=true;p->tier=TIERS-1;p->elapsed=2400;
    memset(p->tech,1,sizeof p->tech);colonists(a);
    p->dawn=(Dawn){.primed=15,.paid=15,.restored=15};
    p->reserve_packs=2;gain(g,P_BATTERY,108);simulate(a,3);
    bool picture=strstr(name,"sky")!=NULL;
    bool live=strstr(name,"online")||picture;
    bool ready=live||strstr(name,"grid");
    int rank=live?8:2;
    for(int k=0;k<SHIP_TYPES;k++){
        p->port.commissioned[k]=rank;
        Stack bill[4];relay_bill(k,bill);
        bool cargo=ready||k!=FORGE||!strstr(name,"short");
        for(int j=0;j<2;j++){
            int site=ships[k].site[j];
            int supplied=cargo?HELIOS_ORE:j?9320:18769;
            p->belt_ore[site]=crown[site].ore+((1<<rank)-1)*(8192>>j)+supplied;
            gain(g,bill[j].id,supplied);
        }
        for(int j=2;j<4;j++)gain(g,bill[j].id,bill[j].n);
        if(k!=FORGE||ready)if(!install_relay(g,k))return false;
        if(ready&&!picture){
            DropOrder o={.site=k,.land=true,.count=1,.second=-1,.stride=1};
            DropPlan drop;drop_plan(g,o,&drop);
            if(drop.blocked)return false;
            for(int j=1;j<ITEM_COUNT;j++)if(drop.cost[j])gain(g,j,drop.cost[j]);
            if(send_drop(g,&drop))return false;
            simulate(a,150);
        }
    }
    if(live)p->helios.work=HELIOS_WORK;
    else if(ready){
        if(helios_start(g))return false;
        p->helios.work=HELIOS_WORK*61/100;
    }
    if(picture){
        a->cam.x=26;a->cam.y=-36;a->cam.zoom=3;
        a->ui_off=true;g->w.tick=strstr(name,"night")?5200:0;
    }else helios_view(a,FORGE);
    simulate(a,18);
    a->time=3.9;
    return true;
}
static bool traffic_scene(App *a,const char *name){
    bool field=!strncmp(name,"flotilla",8),crowded=strstr(name,"busy")||strstr(name,"low");
    int n=field?1:crowded?12:4;
    new_game(a,2177,false,PLANET,-1);
    Game *g=a->g;Progress *p=&g->s.p;
    p->won=true;p->tier=TIERS-1;p->elapsed=2400;
    memset(p->tech,1,sizeof p->tech);colonists(a);
    p->dawn=(Dawn){.primed=15,.paid=15,.restored=15};
    if(strstr(name,"helios")){
        for(int k=0;k<4;k++){
            p->port.commissioned[k]=8;
            for(int j=0;j<2;j++)p->belt_ore[ships[k].site[j]]+=254*(8192>>j)+HELIOS_ORE;
        }
        p->helios=(Helios){.paid=15,.work=HELIOS_WORK};
    }
    gain(g,P_DRONE,MAX_MARKS*wing_limit(g));gain(g,P_BATTERY,168);p->reserve_packs=8;
    simulate(a,3);
    if(strstr(name,"empty")){routes_view(a,-1);return true;}
    DropOrder order={.site=field?PELAGOS:0,.first=0,.second=field?-1:2,.count=n,.stride=16,.mark=!field,.land=field};
    DropPlan plan;drop_plan(g,order,&plan);
    if(plan.blocked){fprintf(stderr,"%s\n",plan.blocked);return false;}
    for(int i=1;i<ITEM_COUNT;i++)if(plan.cost[i])gain(g,i,plan.cost[i]);
    if(send_drop(g,&plan))return false;
    simulate(a,144);
    Point q=plan.pads[0].origin;
    if(field){
        if(name[8]<'0'||name[8]>'4')return false;
        const int sizes[]={1,8,64,512,4096};
        int size=sizes[name[8]-'0'];
        if(!dawn_land(g,PELAGOS))return false;
        int m=guide_mine(g,q,M_PT_ORE,true);
        if(m<0||wing_assign(g,m,M_PT_ORE,size,0))return false;
        Wing *w=&p->wings[m];
        for(int j=0;j<300&&!w->cargo;j++)simulate(a,1);
        if(!w->cargo)return false;
        simulate(a,strstr(name,"launch")?0:strstr(name,"dock")?10:5);
        focus_camera(a,q.x-37,q.y+7);a->cam.zoom=strstr(name,"wide")?2:4;
        a->ui_off=true;
        return true;
    }
    for(int i=0;i<n;i++){
        int k=plan.pads[i].site;
        int size=crowded?wing_limit(g):32<<(i*2);
        int m=plan.pads[i].mark;
        if(wing_order(g,m,asteroids[k].ore,size,i%2?65536:0,i%2))return false;
        if(crowded)p->wing_step[m]=1;
        if(!crowded&&i==n-1)p->wings[m].hold=1;
    }
    simulate(a,73);
    if(strstr(name,"low")){
        int dock=g->wing_dock[0],network=g->s.buildings[dock].network;
        for(int j=0;j<g->s.used;j++){
            Building *b=&g->s.buildings[j];
            if(b->kind==B_SOLAR&&b->network==network)b->disabled=true;
        }
        g->power_dirty=true;simulate(a,16);
    }
    routes_view(a,0);return true;
}
static bool scene(App *a,const char *name){
    uint32_t seed=a->seed;
    a->time=3.2;a->in.mx=a->screen.w-14;a->in.my=a->screen.h/2;
    if(!strncmp(name,"sitekit",7)){
        new_game(a,2177,false,PLANET,-1);
        Game *g=a->g;
        memset(g->s.p.tech,1,sizeof g->s.p.tech);g->s.p.tier=TIERS-1;
        gain(g,P_TURBINE,7);gain(g,P_FUSION,3);gain(g,P_SHIELD,28);gain(g,P_PLATE,12);
        if(strstr(name,"list"))prepare_manifest(a,MAN_SITE,kit_target((SiteKit){B_FUSION,4,1,true}));
        else{
            pick_building(a,B_FUSION);
            if(!strstr(name,"start")){a->modal=1;a->qty=4;a->focus=a->filter=1;}
        }
    }else if(!strncmp(name,"helios",6)){
        if(!helios_scene(a,name))return false;
    }else if(!strncmp(name,"descent",7)){
        if(!descent_scene(a,name))return false;
    }else if(!strncmp(name,"lamp",4)){
        new_game(a,2177,false,PLANET,-1);
        Game *g=a->g;
        memset(g->s.p.tech,1,T_CAST+1);
        if(!strstr(name,"off"))g->s.p.tech[T_HARVEST]=true;
        rect_cells(&g->w,-80,240,140,40,M_AIR);
        rect_cells(&g->w,-90,280,160,4,M_STONE);
        warp(g,-36,280);g->s.bot.facing=1;g->s.bot.grounded=true;
        a->cam.x=0;a->cam.y=255;a->cam.zoom=6;a->ui_off=true;
    }else if(!strncmp(name,"bore",4)){
        if(!bore_scene(a,name))return false;
    }else if(!strncmp(name,"power",5)&&strcmp(name,"powerloss")){
        if(!power_scene(a,name))return false;
    }else if(!strncmp(name,"program",7)){
        if(!study_scene(a,name))return false;
    }else if(!strncmp(name,"probe",5)){
        if(!probe_scene(a,name))return false;
    }else if(!strncmp(name,"convoy",6)){
        if(!convoy_scene(a,name))return false;
    }else if(!strncmp(name,"lift",4)){
        if(!lift_scene(a,name))return false;
    }else if(!strncmp(name,"traffic",7)||!strncmp(name,"flotilla",8)){
        if(!traffic_scene(a,name))return false;
    }else if(!strcmp(name,"title")||!strcmp(name,"choose")||!strcmp(name,"settings")||!strcmp(name,"soundtrack")||!strcmp(name,"labs")||!strcmp(name,"annex")||!strcmp(name,"workshop")||!strcmp(name,"mechanisms")||!strcmp(name,"trials")){
        if(a->page!=START)exit_to_title(a);
        if(!strcmp(name,"choose")){
            push_page(a,CHOOSE);a->mode=0;snprintf(a->seed_edit,sizeof a->seed_edit,"%u",seed);
        }
        if(!strcmp(name,"settings")||!strcmp(name,"soundtrack")){
            push_page(a,SETTINGS);a->settings_tab=!strcmp(name,"soundtrack")?2:0;
            if(a->settings_tab==2&&!a->has_music)return false;
        }
        if(!strcmp(name,"labs")||!strcmp(name,"annex")||!strcmp(name,"workshop")||!strcmp(name,"mechanisms")||!strcmp(name,"trials")){
            push_page(a,EXPERIMENTS);a->lab_page=!strcmp(name,"trials")?4:!strcmp(name,"mechanisms")?3:!strcmp(name,"workshop")?2:!strcmp(name,"annex");
        }
    }else if(!strcmp(name,"scope")||!strcmp(name,"traces")||!strcmp(name,"casting")||!strcmp(name,"monitor")){
        int index=!strcmp(name,"scope")?22:!strcmp(name,"traces")?23:!strcmp(name,"casting")?2:26;
        new_game(a,2177,true,EMPTY,index);
        scope_show(a,true);
        if(!experiment_set(a))return false;
        if(index==22)spray(a->g,-88,-37,2,M_WATER);
        if(index==23){
            simulate(a,275);
            if(!experiment_reset(a,false))return false;
            spray(a->g,3,23,0,M_CELL);
        }
        if(index==2)a->experiment->span=2;
        simulate(a,index==2?900:index==22?212:224);
        a->paused=false;
    }else if(!strncmp(name,"lab",3)&&name[3]>='0'&&name[3]<='9'){
        char *end=NULL;long lab_id=strtol(name+3,&end,10);
        if(*end||lab_id<0||lab_id>=LAB_COUNT)return false;
        int terrain=lab_terrain((int)lab_id);
        new_game(a,seed,true,terrain,(int)lab_id);simulate(a,terrain==FLAT?287:76);
    }else if(!strcmp(name,"drones")||!strcmp(name,"wings")||!strcmp(name,"working")||!strcmp(name,"dronefield")){
        drone_scene(a,name);
    }else if(!strncmp(name,"relay",5)&&name[5]>='0'&&name[5]<='7'){
        int k=name[5]-'0';new_game(a,seed,false,PLANET,-1);
        Point q=relay_site(a->g->w.seed,k,0);
        Game *g=a->g;g->s.p.tier=k;g->s.p.elapsed=900;
        for(int i=0;i<=k*8+7;i++)g->s.p.tech[i]=true;
        g->s.bot.x=q.x;g->s.bot.y=q.y;
        track_relay(g,k);
        a->cam.x=q.x;a->cam.y=q.y-21;a->cam.zoom=bound(a->screen.w/208,3,9);
        a->in.mx=a->screen.w-9;a->in.my=32;
        simulate(a,15);
        if(strstr(name,"online")){
            for(int i=0;i<2;i++)gain(g,relays[k].cost[i].id,relays[k].cost[i].n);
            g->s.p.tuned_mask=1<<k;link_relay(g,k);
            warp(g,38,0);a->cam.x=24;a->cam.y=-13;
            open_panel(a,DISPATCHER);a->tab=2;a->detail=k;
        }
    }else if(!strcmp(name,"crown")||!strcmp(name,"ring")||!strcmp(name,"crownready")||!strcmp(name,"shipyard")){
        new_game(a,seed,false,PLANET,-1);
        Game *g=a->g;Progress *p=&g->s.p;
        p->won=true;p->tier=TIERS-1;p->elapsed=3800;memset(p->tech,1,sizeof p->tech);
        for(int j=0;j<4;j++)p->orbital[j]=j+1;
        p->crown_mask=!strcmp(name,"ring")?255:7;
        for(int j=0;j<8;j++)if(installed(g,j))p->belt_ore[j]=crown[j].ore;
        int i=!strcmp(name,"ring")?7:!strcmp(name,"crownready")?5:4;
        gain(g,P_BATTERY,13);gain(g,P_DRONE,48);
        if(!strcmp(name,"crownready")){
            Point q=belt_site(seed,i,0);Stack bill[4];crown_bill(i,bill);
            for(int j=0;j<4;j++)gain(g,bill[j].id,bill[j].n);
            p->belt_ore[i]=crown[i].ore;
            int list[]={B_DEPOT,B_SOLAR,B_SOLAR};
            for(int j=0;j<COUNT(list);j++){
                int kind=list[j];
                for(int k=0;k<3;k++){Stack s=machines[kind].cost[k];if(s.id)gain(g,s.id,s.n);}
                place(g,kind,q.x+16*(j+1),q.y-16,0,false);
            }
            simulate(a,1);
        }else p->belt_ore[i]+=768;
        if(!strcmp(name,"shipyard"))open_panel(a,ORBIT);
        else crown_view(a,i);
    }else if(!strcmp(name,"redeploy")){
        if(!scene(a,"outposts"))return false;
        Game *g=a->g;
        for(int i=0;i<BELT_COUNT;i++)if(belt_mark(g,i,true)!=i)return false;
    }else if(!strcmp(name,"outposts")||!strcmp(name,"ringdrop")){
        if(!scene(a,"portship3fleet"))return false;
        Game *g=a->g;
        g->s.p.orbital[0]=16;
        open_outposts(a,ships[FORGE].site[0],16,-1);
        a->drop.fusion=!strcmp(name,"ringdrop");
        if(a->drop.fusion){
            a->focus=1;
            gain(g,P_PLATE,80);gain(g,P_WIRE,96);gain(g,M_GLASS,360);
        }
    }else if(!strncmp(name,"portship",8)&&name[8]>='0'&&name[8]<='3'){
        int t=name[8]-'0';bool ready=strstr(name,"ready")!=NULL,launch=strstr(name,"launch")!=NULL;
        new_game(a,seed,false,PLANET,-1);
        Game *g=a->g;Progress *p=&g->s.p;
        p->won=true;p->tier=TIERS-1;p->elapsed=3800;memset(p->tech,1,sizeof p->tech);
        for(int j=0;j<4;j++)p->orbital[j]=j+1;
        p->crown_mask=255;
        for(int j=0;j<8;j++)p->belt_ore[j]=crown[j].ore;
        for(int j=0;j<3;j++){
            int k=j?B_SOLAR:B_DEPOT;
            for(int i=0;i<3;i++){Stack s=machines[k].cost[i];if(s.id)gain(g,s.id,s.n);}
            place(g,k,48+16*j,-16,0,false);
        }
        gain(g,P_DRONE,64);gain(g,P_BATTERY,16);
        Stack bill[4];ship_bill(g,t,bill);
        for(int j=0;j<4;j++){
            int n=ready||launch?bill[j].n:(j==0?bill[j].n*3/4:j==2?bill[j].n/3:0);
            p->port.cargo[t][j]=n;
            if(j<2)p->belt_ore[ships[t].site[j]]+=n;
        }
        if(ready||launch){
            p->port.work[t]=ship_energy(g,t);
            if(launch)ship_launch(g,t);
        }
        simulate(a,launch?60:2);
        port_view(a,t);
        if(strstr(name,"fleet")){
            p->orbital[1]=16;
            gain(g,P_DRONE,16320);gain(g,P_BATTERY,384);
            for(int j=0;j<4;j++){
                p->port.commissioned[j]=7;
                for(int k=0;k<2;k++)p->belt_ore[ships[j].site[k]]+=127*(8192>>k);
            }
            open_mining_plan(a);a->qty=8;a->recipe=2048;a->wing_step=1;
            if(strstr(name,"guardfleet")){
                gain(g,P_DRONE,8192);p->amount[P_BATTERY]=38;p->reserve_packs=2;
                if(start_factory(g,PACK_REFINERY,32))return false;
                a->qty=12;a->group_review.guard=true;
            }
        }
    }else if(!strcmp(name,"rain")||!strcmp(name,"covered")||!strcmp(name,"cells")){
        new_game(a,2177,false,PLANET,-1);
        Game *g=a->g;g->s.p.tier=2;g->s.p.elapsed=900;
        memset(g->s.p.tech,1,T_MOTORS+1);
        for(int i=0;i<2;i++){
            int k=i?B_WIREMILL:B_SOLAR;
            for(int j=0;j<3;j++){Stack s=machines[k].cost[j];if(s.n)gain(g,s.id,s.n);}
            rect_cells(&g->w,48+TILE*i,-48,TILE,48,M_AIR);
            if(!place(g,k,48+TILE*i,-16,0,false))return false;
        }
        g->w.tick=1460;rect_cells(&g->w,48,-17,TILE,1,M_ACID);
        gain(g,M_GLASS,18);
        if(!strcmp(name,"covered")&&cover_array(g,g->s.buildings,16))return false;
        tick_factory(g);
        a->paused=true;
        if(!strcmp(name,"cells")){
            gain(g,P_BATTERY,4);open_panel(a,PACK);a->detail=P_BATTERY;
        }else{open_panel(a,STATION);a->selected=0;}
    }else if(!strcmp(name,"powerloss")){
        new_game(a,seed,false,PLANET,-1);
        Game *g=a->g;g->s.p.tier=3;g->s.p.elapsed=900;memset(g->s.p.tech,1,T_ORGANIC+1);
        for(int i=0;i<2;i++){
            int kind=i?B_WIREMILL:B_SOLAR;
            for(int j=0;j<3;j++){Stack s=machines[kind].cost[j];if(s.id)gain(g,s.id,s.n);}
            place(g,kind,48+16*i,-16,0,false);
        }
        g->w.tick=5200;simulate(a,4);
    }else if(!strncmp(name,"twin",4)){
        new_game(a,seed,false,PLANET,-1);
        a->g->s.p.dawn.restored=15;a->g->s.p.elapsed=2400;
        a->cam.x=26;a->cam.y=-36;a->cam.zoom=3;
        a->ui_off=!strstr(name,"hud");
        a->g->w.tick=strstr(name,"night")?5200:0;
        simulate(a,18);
    }else if(!strncmp(name,"land",4)&&name[4]>='0'&&name[4]<='3'){
        int k=name[4]-'0';
        new_game(a,seed,false,PLANET,-1);
        Progress *p=&a->g->s.p;p->tier=TIERS-1;p->won=true;p->elapsed=2400;
        memset(p->tech,1,sizeof p->tech);
        colonists(a);
        Point q=land_site(seed,k,0);
        a->g->s.bot.x=q.x;a->g->s.bot.y=q.y;
        a->cam.x=q.x+16;a->cam.y=q.y-30;
        a->cam.zoom=3;a->ui_off=true;
        if(strstr(name,"wide")){a->cam.zoom=1;a->cam.y=q.y+33;}
        if(strstr(name,"east")){a->cam.x=q.x+415;a->cam.y=q.y-34;a->cam.zoom=2;}
        if(strstr(name,"west")){a->cam.x=q.x-460;a->cam.y=q.y-34;a->cam.zoom=2;}
        if(strstr(name,"deep")){a->cam.zoom=2;a->cam.y=q.y+360;}
        if(strstr(name,"moon")){a->cam.zoom=3;a->cam.y=q.y+665;}
        if(strstr(name,"ruins")){a->cam.zoom=3;a->cam.x=q.x+((hash2(k,k,seed+3321)&1)?1045:-1045);a->cam.y=q.y-128;}
        simulate(a,24);
        if(strstr(name,"sprout")||strstr(name,"colony")){
            for(int i=0;i<3&&nurseries[k].feed[i].n;i++){
                if(dawn_feed(a->g,k,i))return false;
                simulate(a,60);
            }
            simulate(a,120);
        }
        if(strstr(name,"online")){
            p->dawn.primed=p->dawn.paid=p->dawn.restored=15;
        }
        if(strstr(name,"hud"))a->ui_off=false;
        if(strstr(name,"panel")){
            a->ui_off=false;dawn_view(a,k);
            if(strstr(name,"sprout"))a->focus=0;
            if(strstr(name,"colony"))a->focus=1;
            if(strstr(name,"reset"))a->modal=1;
            if(strstr(name,"next"))a->modal=2;
            if(strstr(name,"history")){p->dawn.system=1;a->selected=0;}
        }else if(strstr(name,"drop")||strstr(name,"fusion")){
            a->ui_off=false;open_land_outpost(a,k);
            a->drop.fusion=strstr(name,"fusion")!=NULL;
        }
    }else if(!strncmp(name,"belt",4)||!strncmp(name,"port",4)||!strcmp(name,"constellation")){
        bool crown=!strcmp(name,"constellation"),close=!strncmp(name,"port",4);
        if(!crown&&(name[4]<'0'||name[4]>='0'+BELT_COUNT||name[5]))return false;
        int i=crown?7:name[4]-'0';
        new_game(a,seed,false,PLANET,-1);
        Progress *p=&a->g->s.p;
        p->won=true;p->tier=TIERS-1;p->elapsed=1200;
        memset(p->tech,1,sizeof p->tech);p->crown_mask=crown?255:0;
        Point q=belt_site(seed,i,0);
        a->g->s.bot.x=q.x;a->g->s.bot.y=q.y;
        a->cam.x=q.x;a->cam.y=q.y+(close?-28:crown?-140:148);
        a->cam.zoom=close?4:1;a->ui_off=!close;
        simulate(a,22);
    }else if(!strcmp(name,"samples")||!strcmp(name,"reference")||!strcmp(name,"fieldrack")){
        bool pair=!strcmp(name,"samples"),lab=strcmp(name,"fieldrack")!=0;
        new_game(a,seed,lab,EMPTY,lab?(pair?38:36):-1);
        Point p=pair?(Point){0,-54}:lab?(Point){1,-10}:(Point){42,-10};
        if(!lab){
            put(&a->g->w,p.x,p.y,circuit_cell(M_PUMP,PUMP_FAMILY,1));
            gain(a->g,M_STASIS,2);gain(a->g,M_CU_DUST,5);
            gain(a->g,M_FE_ORE,22);gain(a->g,M_LAVA,1);gain(a->g,M_STARDUST,9);
        }
        open_stencil(a,p,read_cell(&a->g->w,p.x,p.y));
        if(pair){a->stencil.samples[2]=cell(M_LUMEN);a->stencil.slot=2;}
    }else if(!strcmp(name,"piston")||!strcmp(name,"sorter")||!strcmp(name,"pair")||!strcmp(name,"catalyst")){
        new_game(a,seed,true,EMPTY,14);simulate(a,76);
        Id id=!strcmp(name,"piston")||!strcmp(name,"sorter")?M_PUMP:M_COPY;
        int mode=id==M_PUMP?(!strcmp(name,"piston")?PUMP_SHUTTLE:PUMP_FAMILY):
                            (!strcmp(name,"pair")?LOOM_PAIR:LOOM_REACT);
        a->paint_mode[id]=mode;a->paint_turn[id]=id==M_PUMP;
        select_tool(a,PAINT,id);choose_circuit(a,id);
    }else if(!strcmp(name,"circuit")||!strcmp(name,"switches")||!strcmp(name,"sensor")){
        new_game(a,seed,true,EMPTY,14);simulate(a,76);
        a->paint_mode[M_DIODE]=GATE_LATCH;
        a->paint_mode[M_SOLAR]=2;
        select_tool(a,PAINT,M_DIODE);
        if(!strcmp(name,"circuit"))choose_circuit(a,M_DIODE);
        if(!strcmp(name,"sensor"))choose_circuit(a,M_SOLAR);
    }else if(!strcmp(name,"keys")){
        if(a->page!=START)exit_to_title(a);
        push_page(a,SETTINGS);a->settings_tab=1;
    }else if(!strcmp(name,"keepcrew")){
        new_game(a,seed,false,PLANET,-1);
        Game *g=a->g;Progress *p=&g->s.p;
        p->tier=MINING_HUB;p->elapsed=8500;memset(p->tech,1,T_SHIELDS+1);
        if(!example_machine(g,B_LAB,48)||!example_machine(g,B_ASSEMBLER,64))return false;
        for(int i=0;i<4;i++){Stack s=stages[MINING_HUB].cost[i];gain(g,s.id,s.n);}
        gain(g,M_STEAM,18);gain(g,P_CORE,2);gain(g,P_ARM,4);gain(g,P_ARRAY,2);
        simulate(a,4);keep_hub_crew(g,true);prepare_manifest(a,MAN_HUB,MINING_HUB);
    }else if(!strcmp(name,"supplies")||!strcmp(name,"manifest")||!strcmp(name,"inputs")){
        new_game(a,seed,false,PLANET,-1);
        Game *g=a->g;Progress *p=&g->s.p;p->tier=5;p->elapsed=2400;
        memset(p->tech,1,T_TELEPORT+1);
        int kinds[]={B_DRILL,B_DEPOT,B_BATTERY,B_WASHER,B_SPLITTER,B_POLE,B_BELT,B_ARM};
        for(int j=0;j<4;j++)for(int i=0;i<COUNT(kinds);i++){
            int x=64+TILE*i,y=-16-j*TILE;
            rect_cells(&g->w,x,y,TILE,TILE,M_AIR);
            Building *b=place(g,kinds[i],x,y,0,true);
            if(b&&i<4)want_level(g,b,1+(j&1));
        }
        for(int i=0;i<2;i++){
            int k=i?B_PRESS:B_ASSEMBLER;
            for(int j=0;j<3;j++){Stack part=machines[k].cost[j];if(part.id)gain(g,part.id,part.n);}
            rect_cells(&g->w,32,-16-16*i,TILE,TILE,M_AIR);place(g,k,32,-16-16*i,0,false);
        }
        gain(g,P_BATTERY,4);gain(g,P_PLATE,11);gain(g,P_WIRE,4);gain(g,M_BRICK,30);
        gain(g,P_BOARD,2);gain(g,P_MOTOR,3);gain(g,M_CU,7);gain(g,P_FRAME,1);
        int wire=recipe_for(g,P_WIRE,true);if(wire>=0)queue_job(g,wire,6);
        p->auto_supply=1;open_panel(a,SUPPLIES);
        if(strcmp(name,"supplies")){
            gain(g,P_ANCHOR,16);gain(g,P_PROCESSOR,8);gain(g,P_SUPERCONDUCTOR,4);
            prepare_manifest(a,MAN_HUB,5);
        }
        if(!strcmp(name,"inputs")){
            int shop[]={B_KILN,B_SMELTER,B_CRUSHER,B_LAB,B_WASHER,B_BOILER,B_WIREMILL,
                B_ELECTROLYZER,B_CENTRIFUGE,B_CHEM,B_REFINERY,B_ARC,B_CHIP,B_CRYO,B_TAP,B_SYNTH,B_DEPOT,B_SOLAR};
            for(int j=0;j<COUNT(shop);j++){
                int k=shop[j],x=-16*(j+2);
                for(int i=0;i<3;i++){Stack item=machines[k].cost[i];if(item.id)gain(g,item.id,item.n);}
                rect_cells(&g->w,x,-16,TILE,TILE,M_AIR);
                if(unlocked(g,machines[k].tech))place(g,k,x,-16,0,false);
            }
            for(int j=0;j<g->s.used;j++)g->s.buildings[j].fraction=100;
            gain(g,P_DRONE,32);p->manifest_auto=p->manifest_mine=1;
            tick_manifest(g);
            a->focus=1;
        }
    }else if(!strcmp(name,"refinery")||!strcmp(name,"foundry")||!strcmp(name,"millplan")||!strcmp(name,"fuelplan")){
        drone_scene(a,"wings");
        Game *g=a->g;
        g->s.p.tier=TIERS-1;memset(g->s.p.tech,1,sizeof g->s.p.tech);
        g->s.p.reserve_packs=2;
        g->s.p.amount[P_BATTERY]=4;g->s.p.amount[P_DRONE]=24;
        if(!strcmp(name,"millplan")||!strcmp(name,"fuelplan"))factory_blueprint(a,!strcmp(name,"millplan"));
        else{
            stock_contracts(a,!strcmp(name,"foundry"));
            if(a->sub)a->qty=24576;
        }
        a->paused=true;
    }else if(!strcmp(name,"ground")||!strcmp(name,"agelot")||!strcmp(name,"stockinputs")||!strcmp(name,"minestock")||!strcmp(name,"jam")){
        Game *g=a->g;
        drone_scene(a,"wings");
        if(!strcmp(name,"stockinputs")||!strcmp(name,"minestock")){
            g->s.p.tier=TIERS-1;
            memset(g->s.p.tech,1,sizeof g->s.p.tech);
            g->s.p.orbital[2]=16;
            for(int i=1;i<B_COUNT;i++)if(machines[i].name&&machines[i].tech){
                int x=256+i*16;
                for(int j=0;j<3;j++){Stack s=machines[i].cost[j];if(s.id)gain(g,s.id,s.n);}
                rect_cells(&g->w,x,-16,TILE,TILE,M_AIR);
                Building *b=place(g,i,x,-16,0,false);if(b)b->fraction=100;
            }
            for(int i=0;i<recipe_count;i++)if(recipes[i].out.id==P_DRONE&&recipes[i].out.n==12){
                if(!strcmp(name,"minestock")){
                    g->s.p.reserve_packs=2;
                    if(order_set(g,i,24576)||mine_order(g,0,128,16))return false;
                    if(wing_order(g,0,M_CU_ORE,16,384,true)||wing_roam(g,0,16))return false;
                }
                review_stock(a,i,24576);break;
            }
        }else if(!strcmp(name,"jam")){
            g->s.p.amount[P_DRONE]=0;
            rect_cells(&g->w,192,-16,TILE,TILE,M_AIR);
            Building *b=place(g,B_DEPOT,192,-16,0,true);
            if(!b||!b->ghost)return false;
            for(int j=0;j<3;j++){Stack s=machines[B_DEPOT].cost[j];if(s.id)gain(g,s.id,s.n);}
            rect_cells(&g->w,198,-6,7,1,M_OBSIDIAN);g->s.p.auto_supply=1;
            open_panel(a,SUPPLIES);
        }else if(!strcmp(name,"ground")){
            g->s.p.mark_radius[0]=256;
            if(wing_order(g,0,M_CU_ORE,32,18000,true)||wing_roam(g,0,16))return false;
            simulate(a,136);choose_wing(a,0,M_CU_ORE);
        }else{
            g->s.p.tier=4;
            for(int i=32;i<TECH_COUNT;i++)g->s.p.tech[i]=i==T_DRONES||i==T_CHIPS||i==T_OPTICS||i==T_ARC;
            for(int i=0;i<2;i++){
                int k=i?B_GENERATOR:B_DEPOT;
                for(int j=0;j<3;j++){Stack s=machines[k].cost[j];if(s.id)gain(g,s.id,s.n);}
                rect_cells(&g->w,i*TILE,1136,TILE,TILE,M_AIR);
                Building *b=place(g,k,i*TILE,1136,0,false);
                if(!b)return false;
                if(i)stock_add(b,M_OIL,32);
            }
            simulate(a,8);
            g->s.p.amount[P_DRONE]=3;
            g->s.p.reserve_packs=4;
            mine_lot(a,3,M_TI_ORE,6);
        }
        a->paused=true;
    }else if(!strcmp(name,"workorder")){
        new_game(a,2177,false,PLANET,-1);
        Game *g=a->g;g->s.p.tier=1;
        memset(g->s.p.tech,1,T_LOGISTICS+1);
        int parts[]={B_LAB,B_PRESS,B_ASSEMBLER,B_SPLITTER,B_CRUSHER};
        for(int i=0;i<COUNT(parts);i++){
            int k=parts[i],sx=48+i*TILE;
            if(i<2)for(int j=0;j<3;j++){Stack s=machines[k].cost[j];if(s.n)gain(g,s.id,s.n);}
            rect_cells(&g->w,sx,-16,TILE,TILE,M_AIR);
            if(!place(g,k,sx,-16,0,i>=2))return false;
        }
        gain(g,M_BRONZE,14);gain(g,M_CLAY,8);gain(g,P_BRICK_MOLD,4);gain(g,P_TUBE,3);
        open_panel(a,SUPPLIES);a->modal=1;
    }else if(!strcmp(name,"fieldsite")){
        new_game(a,123,false,EMPTY,-1);
        Game *g=a->g;Progress *p=&g->s.p;p->tier=4;
        memset(p->tech,1,T_DRONES+1);
        int parts[]={B_DEPOT,B_SOLAR,B_BELT};
        int offset[]={4032,4016,64};
        for(int i=0;i<COUNT(parts);i++){
            int k=parts[i];
            for(int j=0;j<3;j++){Stack s=machines[k].cost[j];if(s.id)gain(g,s.id,s.n);}
            if(!place(g,k,offset[i],0,0,false))return false;
        }
        gain(g,P_BATTERY,5);tick_factory(g);
        select_tool(a,SELECT,0);
        a->in=(Input){.lc=true,.lu=true};a->wx=64;a->wy=0;
        world_tools(a);
        a->dir=1;focus_camera(a,4096,0);a->cam.zoom=4;
        put(&g->w,4096,0,cell(M_STONE));
        a->in=(Input){.ctrl=true,.shift=true,.mx=a->screen.w/2+20,.my=a->screen.h/2+20};
        frame(a,0);
        a->in=(Input){0};
        return true;
    }else if(!strcmp(name,"district")){
        district(a,1000);simulate(a,134);
    }else if(!strcmp(name,"mine")||!strcmp(name,"fleet")||!strcmp(name,"station")||!strcmp(name,"plans")){
        new_game(a,seed,true,FLAT,9);simulate(a,374);
        if(!strcmp(name,"fleet"))open_panel(a,FLEET);
        if(!strcmp(name,"station")){
            open_panel(a,STATION);
            a->selected=(int)(first_machine(a->g,B_DRILL)-a->g->s.buildings);
        }
        if(!strcmp(name,"plans"))open_panel(a,SCHEMATICS);
    }else{
        bool free_view=!strcmp(name,"deep")||!strcmp(name,"core")||!strcmp(name,"islands")||!strcmp(name,"palette")||!strcmp(name,"sandbox");
        new_game(a,seed,free_view,PLANET,-1);
        if(!strcmp(name,"deep")){focus_camera(a,220,1890);a->cam.zoom=2;}
        else if(!strcmp(name,"core")){focus_camera(a,220,3050);a->cam.zoom=2;}
        else if(!strcmp(name,"islands")){focus_camera(a,-336,-366);a->cam.zoom=2;}
        else if(!strcmp(name,"guide")||!strcmp(name,"lineguide")||!strcmp(name,"assemblyguide")||!strcmp(name,"glassguide")||
                !strcmp(name,"ashguide")||!strcmp(name,"gelguide")||!strcmp(name,"reefguide")||!strcmp(name,"memoryguide")||!strcmp(name,"amberguide")||!strcmp(name,"ashplan")){
            open_panel(a,GUIDE);
            if(!strcmp(name,"lineguide"))a->guide_note=5;
            if(!strcmp(name,"assemblyguide"))a->guide_note=8;
            if(!strcmp(name,"glassguide"))a->guide_note=1;
            if(!strcmp(name,"ashguide"))a->guide_note=4;
            if(!strcmp(name,"gelguide"))a->guide_note=9;
            if(!strcmp(name,"reefguide"))a->guide_note=10;
            if(!strcmp(name,"memoryguide"))a->guide_note=11;
            if(!strcmp(name,"amberguide"))a->guide_note=12;
            if(!strcmp(name,"ashplan"))process_blueprint(a,ASH_LIGHT);
        }else if(!strcmp(name,"hublog")||!strcmp(name,"tracklog")){
            hub_log(a);
            if(!strcmp(name,"tracklog"))a->g->s.target_item=M_CLAY;
        }else if(!strcmp(name,"machines")||!strcmp(name,"indexglass")||!strcmp(name,"placed")){
            Game *g=a->g;g->s.p.tech[T_POTTERY]=true;
            if(!example_machine(g,B_KILN,80))return false;
            open_panel(a,GUIDE);a->guide_tab=1;
            if(!strcmp(name,"indexglass"))snprintf(a->search,sizeof a->search,"glass");
            if(!strcmp(name,"placed"))a->sub=1;
        }
        else if(!strcmp(name,"steam")||!strcmp(name,"trips")){
            a->g->s.p.tier=1;memset(a->g->s.p.tech,1,T_STUDY+1);
            open_panel(a,GUIDE);
            if(!strcmp(name,"trips")){open_panel(a,SUPPLIES);a->focus=2;a->detail=M_FE_ORE;}
        }
        else if(!strcmp(name,"projects"))open_panel(a,DISPATCHER);
        else if(!strcmp(name,"signals")){open_panel(a,DISPATCHER);a->tab=2;a->detail=0;}
        else if(!strcmp(name,"orders")||!strcmp(name,"restock")){
            new_game(a,seed,true,FLAT,9);simulate(a,280);
            for(int i=0;i<recipe_count;i++)if(recipes[i].machine==B_WIREMILL&&recipes[i].out.id==P_WIRE){
                if(!strcmp(name,"orders"))pick_order(a,i,300);
                else {order_set(a->g,i,4800);open_panel(a,DISPATCHER);simulate(a,30);}
                break;
            }
        }
        else if(!strcmp(name,"tech"))open_panel(a,RESEARCH);
        else if(!strcmp(name,"techfind")){open_panel(a,RESEARCH);snprintf(a->search,sizeof a->search,"steam");}
        else if(!strcmp(name,"techready")){gain(a->g,M_CLAY,24);open_panel(a,RESEARCH);}
        else if(!strncmp(name,"tech",4)&&name[4]>='0'&&name[4]<='7'){
            int tier=name[4]-'0';
            a->g->s.p.tier=tier;
            memset(a->g->s.p.tech,1,tier*8+1);
            pick_tech(a,tier*8+(name[5]>='0'&&name[5]<='7'?name[5]-'0':1));
        }else if(!strcmp(name,"kiln")||!strcmp(name,"firing")||!strcmp(name,"glassrecipe")||!strcmp(name,"locate")){
            Game *g=a->g;g->s.p.tech[T_POTTERY]=true;
            Building *b=example_machine(g,B_KILN,80);
            gain(g,M_SAND,16);gain(g,M_CHAR,5);
            if(!b)return false;
            int ri=recipe_for(g,M_GLASS,true);if(ri<0)return false;
            if(!strcmp(name,"glassrecipe"))pick_recipe(a,ri);
            else if(!strcmp(name,"locate"))locate_machine(a,ri,1);
            else{
                inspect_machine(a,b);
                b->recipe=ri;
                if(!strcmp(name,"firing")){
                    if(station_load(g,b,4,NULL,true))return false;
                    simulate(a,recipes[ri].ticks*3/2);
                }
            }
        }
        else if(!strcmp(name,"pack"))open_panel(a,PACK);
        else if(!strcmp(name,"craft"))open_panel(a,FABRICATE);
        else if(!strcmp(name,"build"))open_panel(a,CONSTRUCT);
        else if(!strcmp(name,"palette"))open_panel(a,PALETTE);
        else if(!strcmp(name,"survey"))open_panel(a,SURVEY);
        else if(!strcmp(name,"controls"))open_panel(a,HELP);
        else if(!strcmp(name,"pause"))push_page(a,PAUSE);
        else if(!strcmp(name,"locked"))open_panel(a,ORBIT);
        else if(!strcmp(name,"night")){a->time=64.75;a->g->w.tick=5400;}
        else if(!strcmp(name,"orbit")||!strcmp(name,"ending")||!strcmp(name,"beacon")){
            Progress *p=&a->g->s.p;
            p->won=true;p->tier=TIERS-1;
            memset(p->tech,1,sizeof(p->tech));
            for(int i=0;i<4;i++)p->orbital[i]=7-i;
            a->g->w.tick=5200;
            if(!strcmp(name,"orbit"))open_panel(a,ORBIT);
            if(!strcmp(name,"ending"))push_page(a,ENDING);
        }else if(strcmp(name,"game")&&strcmp(name,"sandbox"))return false;
        if(!free_view){a->in.mx=sx(a,-107);a->in.my=sy(a,12);}
    }
    render(a,0);
    if(a->panel==CLOSED&&a->page==RUNNING&&!a->g->s.p.sandbox&&strncmp(name,"relay",5)){
        a->in.mx=sx(a,-107);a->in.my=sy(a,12);
    }else {a->in.mx=a->screen.w-9;a->in.my=a->screen.h/2;}
    render(a,0);
    return true;
}

static int capture_scene(App *a,const char *name,const char *path){
    if(!strcmp(name,"labcatalog"))return lab_catalog(a,path)?0:1;
    if(!scene(a,name)){fprintf(stderr,"Unknown scene %s.\n",name);return 2;}
    int pixels=a->screen.w*a->screen.h;
    int different=0;
    for(int j=0;j<pixels&&different<64;j+=97)different+=a->screen.pixels[j]!=a->screen.pixels[0];
    if(different<64){fprintf(stderr,"Blank capture %s.\n",name);return 1;}
    if(!save_png(&a->screen,path)){fprintf(stderr,"Could not write %s.\n",path);return 1;}
    printf("%s\n",path);return 0;
}
static int cmp_ms(const void *a,const void *b){
    double x=*(const double *)a,y=*(const double *)b;return (x>y)-(x<y);
}
static int benchmark(App *a){
    const char *labels[]={"Nacre","Deep","Solar mine","20,000 sites","Crystal lab","65,536 sites","Craft 65,536","49,152 drones","98,304 drones"};
    int failed=0;
    enum {SAMPLES=180};
    double ms[SAMPLES],hz=SDL_GetPerformanceFrequency();
    printf("Full CPU game loop, %dx%d, one 30 Hz physics step per frame, %d frames. No display or audio.\n",
        a->screen.w,a->screen.h,SAMPLES);
    for(int k=0;k<COUNT(labels);k++){
        if(k==0)scene(a,"game");
        if(k==1)scene(a,"deep");
        if(k==2)new_game(a,2177,true,FLAT,9);
        if(k==3)district(a,1000);
        if(k==4)new_game(a,2177,true,EMPTY,0);
        if(k==5||k==6)district(a,MAX_BUILDINGS/20);
        if(k==6){
            open_panel(a,FABRICATE);
            snprintf(a->search,sizeof a->search,"ore");
        }
        if(k==7&&!traffic_scene(a,"trafficbusy"))return 1;
        if(k==8&&!traffic_scene(a,"trafficbusyhelios"))return 1;
        a->g->silent=false;
        for(int i=0;i<24;i++)render(a,1./30.);
        uint64_t before=k>=7?a->g->s.p.drone_ore:a->g->s.p.harvested[M_CU_ORE];
        double sum=0;
        for(int i=0;i<SAMPLES;i++){
            uint64_t t=SDL_GetPerformanceCounter();render(a,1./30.);
            ms[i]=(SDL_GetPerformanceCounter()-t)*1000./hz;sum+=ms[i];
        }
        uint64_t ore=(k>=7?a->g->s.p.drone_ore:a->g->s.p.harvested[M_CU_ORE])-before;
        qsort(ms,SAMPLES,sizeof(double),cmp_ms);
        printf("%-15s  mean %6.2f  median %6.2f  p95 %6.2f  max %6.2f ms  %5d sites  %6" PRIu64 " ore\n",
               labels[k],sum/SAMPLES,ms[SAMPLES/2],ms[SAMPLES*95/100],ms[SAMPLES-1],a->g->s.used,ore);
        fflush(stdout);
        if(k==3&&ore!=1000*SAMPLES/4)failed=1;
        if((k==5||k==6)&&ore!=(MAX_BUILDINGS/20)*SAMPLES/4)failed=1;
        if(k>=7&&!ore)failed=1;
    }
    return failed;
}
static void send_key(App *a,SDL_Scancode code,bool down){
    SDL_Event e={0};e.type=down?SDL_KEYDOWN:SDL_KEYUP;e.key.keysym.scancode=code;
    handle_input(a,&e);
}
static void tap(App *a,SDL_Scancode k){
    begin_input(a);send_key(a,k,true);send_key(a,k,false);frame(a,0);
}
static void modified(App *a,SDL_Scancode k,Uint16 modifier){
    SDL_Event e={0};
    e.type=SDL_KEYDOWN;e.key.keysym.scancode=k;e.key.keysym.mod=modifier;
    begin_input(a);handle_input(a,&e);frame(a,0);
    begin_input(a);send_key(a,k,false);frame(a,0);
}
static void hold_for(App *a,SDL_Scancode k,int ticks){
    begin_input(a);send_key(a,k,true);frame(a,1./30.);
    for(int i=1;i<ticks;i++)render(a,1./30.);
    begin_input(a);send_key(a,k,false);frame(a,0);
}
static void pointer(App *a,int mx,int my,bool down){
    SDL_Event e={0};e.type=down?SDL_MOUSEBUTTONDOWN:SDL_MOUSEBUTTONUP;
    e.button.x=mx;e.button.y=my;e.button.button=SDL_BUTTON_LEFT;
    begin_input(a);handle_input(a,&e);frame(a,1./30.);
}
static void cell_tap(App *a,Pos x,Pos y){
    int u=sx(a,x),v=sy(a,y);
    pointer(a,u,v,true);pointer(a,u,v,false);
}
#define VERIFY(x) do{if(!(x)){fprintf(stderr,"Input check failed at %s:%d: %s\n",__FILE__,__LINE__,#x);return 1;}}while(0)
static int circuit_input(App *a){
    Game *g=a->g;
    new_game(a,2177,true,EMPTY,-1);render(a,0);
    tap(a,SDL_SCANCODE_P);
    tap(a,SDL_SCANCODE_Z);VERIFY(a->panel==CIRCUITS&&a->detail==M_DIODE);
    tap(a,SDL_SCANCODE_DOWN);tap(a,SDL_SCANCODE_R);tap(a,SDL_SCANCODE_3);
    VERIFY(a->bar[2].id==M_DIODE&&a->bar[2].mode==GATE_AND&&a->bar[2].turn==1);
    tap(a,SDL_SCANCODE_RETURN);VERIFY(a->panel==CLOSED&&a->tool==PAINT&&!a->radius);
    cell_tap(a,12,0);
    Cell v=read_cell(&g->w,12,0);
    VERIFY(v.id==M_DIODE&&circuit_setting(v)==GATE_AND&&circuit_turn(v)==1);
    modified(a,SDL_SCANCODE_R,KMOD_SHIFT);
    VERIFY(circuit_setting(brush_sample(a))==GATE_XOR);
    tap(a,SDL_SCANCODE_Q);VERIFY(circuit_setting(brush_sample(a))==GATE_AND);
    modified(a,SDL_SCANCODE_C,KMOD_GUI);cell_tap(a,12,0);VERIFY(a->tool==PASTE);
    tap(a,SDL_SCANCODE_R);cell_tap(a,25,10);
    v=read_cell(&g->w,25,10);
    VERIFY(v.id==M_DIODE&&circuit_setting(v)==GATE_AND&&circuit_turn(v)==2);
    modified(a,SDL_SCANCODE_Z,KMOD_GUI);VERIFY(!matter(&g->w,25,10));
    modified(a,SDL_SCANCODE_Y,KMOD_CTRL);VERIFY(matter(&g->w,25,10)==M_DIODE);
    tap(a,SDL_SCANCODE_F);VERIFY(a->panel==CIRCUITS&&a->detail==M_DIODE);
    tap(a,SDL_SCANCODE_4);tap(a,SDL_SCANCODE_ESCAPE);
    VERIFY(save_slot(a,3));VERIFY(load_slot(a,3));tap(a,SDL_SCANCODE_P);
    tap(a,SDL_SCANCODE_3);VERIFY(circuit_turn(brush_sample(a))==1);
    tap(a,SDL_SCANCODE_4);VERIFY(circuit_turn(brush_sample(a))==2);
    VERIFY(circuit_setting(read_cell(&g->w,25,10))==GATE_AND);
    push_page(a,EXPERIMENTS);tap(a,SDL_SCANCODE_TAB);tap(a,SDL_SCANCODE_RIGHT);
    tap(a,SDL_SCANCODE_RETURN);VERIFY(a->page==RUNNING&&a->lab==11);
    VERIFY(save_slot(a,4)&&load_slot(a,4)&&a->lab==11);
    restart_lab(a);VERIFY(a->lab==11&&a->g->w.tick==0);
    push_page(a,EXPERIMENTS);tap(a,SDL_SCANCODE_TAB);tap(a,SDL_SCANCODE_RETURN);
    VERIFY(a->page==RUNNING&&a->lab==20&&save_slot(a,4)&&load_slot(a,4)&&a->lab==20);
    new_game(a,2177,false,EMPTY,-1);focus_camera(a,0,0);tap(a,SDL_SCANCODE_P);
    gain(g,M_DIODE,1);
    tap(a,SDL_SCANCODE_Z);tap(a,SDL_SCANCODE_DOWN);tap(a,SDL_SCANCODE_RETURN);
    cell_tap(a,11,0);
    tap(a,SDL_SCANCODE_PERIOD);tap(a,SDL_SCANCODE_PERIOD);cell_tap(a,12,0);
    VERIFY(!inventory(g,M_DIODE)&&matter(&g->w,11,0)==M_DIODE&&!matter(&g->w,12,0));
    VERIFY(circuit_setting(read_cell(&g->w,11,0))==GATE_AND);
    g->s.bot.x=4000000;g->s.bot.hp=0;a->cam.x=g->s.bot.x;
    tap(a,SDL_SCANCODE_PERIOD);VERIFY(fabs(g->s.bot.x-38)<1&&fabs(a->cam.x-24)<1);
    puts("Circuit selection, rotation, saved presets, paid placement, laboratory restart and emergency recall passed.");
    return 0;
}
static void tap_at(App *a,int x,int y){
    pointer(a,x,y,true);pointer(a,x,y,false);
}
static void workshop_action(App *a){
    int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
    tap_at(a,(a->screen.w-w)/2+w*70/100,(a->screen.h+h)/2-78);
}
#include "../tests/creative_plans.h"
#include "../tests/experiment_input.h"
#include "../tests/kinetic_input.h"
#include "../tests/stencil_input.h"
#include "../tests/order_inputs.h"
#include "../tests/crafting_input.h"
#include "../tests/process_input.h"
#include "../tests/mining_input.h"
#include "../tests/night_shift.h"
#include "../tests/flow_view.h"
#include "../tests/mill_plans.h"
#include "../tests/contract_input.h"
#include "../tests/dawn_input.h"
#include "../tests/traffic_input.h"
#include "../tests/helios_input.h"
#include "../tests/lift_input.h"
#include "../tests/probe_input.h"
#include "../tests/service_input.h"
#include "../tests/study_input.h"
#include "../tests/grid_input.h"
#include "../tests/descent_input.h"
#include "../tests/bore_input.h"
#include "../tests/industry_input.h"
#include "../tests/convoy_input.h"
static int orbit_input(App *a){
    Game *g=a->g;
    int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
    int x=(a->screen.w-w)/2+22,y=(a->screen.h-h)/2+74;
    int right=x+w-44,bottom=y+h-119,center=x+(w-44)/2;
    VERIFY(scene(a,"powerloss"));render(a,0);
    tap_at(a,a->screen.w-128,a->screen.h-116);
    VERIFY(a->panel==FLEET&&a->tab==2&&a->filter==1);
    VERIFY(scene(a,"crownready"));render(a,0);
    VERIFY(a->panel==ORBIT&&a->sub&&g->s.p.belt_target==C_SUN);
    VERIFY(!crown_block(g,C_SUN));
    Stack bill[4];crown_bill(C_SUN,bill);
    int before=inventory(g,bill[0].id);
    tap_at(a,right-60,bottom-20);
    VERIFY(g->s.p.crown_project==C_SUN+1&&inventory(g,bill[0].id)==before-bill[0].n);
    int left=g->s.p.crown_left;
    simulate(a,20);VERIFY(g->s.p.crown_left<left);
    left=g->s.p.crown_left;
    VERIFY(save_slot(a,4)&&load_slot(a,4)&&g->s.p.crown_left==left);
    tap(a,SDL_SCANCODE_O);VERIFY(a->panel==ORBIT&&!a->sub);
    tap_at(a,x+(w-44)*48/100-80,y+22);
    VERIFY(a->sub&&g->s.p.belt_target==C_SUN);
    tap_at(a,center-18,y+16);VERIFY(g->s.p.belt_sector==1);
    tap_at(a,center-128,y+16);VERIFY(!g->s.p.belt_sector);
    Point q=belt_site(g->w.seed,C_SUN,0);
    int packs=inventory(g,P_BATTERY);
    tap_at(a,center-56,bottom-20);
    VERIFY(a->panel==CLOSED&&g->s.p.belt_flights==1&&inventory(g,P_BATTERY)==packs-1);
    VERIFY(fabs(g->s.bot.x-q.x)<100&&fabs(g->s.bot.y-q.y)<4);
    tap(a,SDL_SCANCODE_O);
    tap_at(a,x+(w-44)*48/100-80,y+22);
    tap_at(a,(x+center)/2,bottom-20);
    VERIFY(a->panel==DISPATCHER&&a->tab==3&&a->selected==asteroids[C_SUN].ore);
    int m=a->detail;
    VERIFY(m>=0&&m<MAX_MARKS&&g->s.marks[m].x==q.x&&g->s.marks[m].y==q.y);
    int crew=inventory(g,P_DRONE);
    tap_at(a,right-65,bottom-20);
    VERIFY(g->s.p.wings[m].drones>0&&inventory(g,P_DRONE)==crew-g->s.p.wings[m].drones);
    puts("Low power, paid orbital construction, resume, asteroid travel and crew deployment passed.");
    return 0;
}
static int supply_input(App *a){
    Game *g=a->g;
    int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
    int x=(a->screen.w-w)/2+22,y=(a->screen.h-h)/2+74;
    int right=x+w-44,bottom=y+h-119;
    new_game(a,2177,false,PLANET,-1);a->paused=true;
    gain(g,M_STONE,free_space(g,M_STONE));
    put(&g->w,34,2,cell(M_STONE));
    VERIFY(dig(g,34,2,0)==0&&blocked_drill(g)==M_STONE);
    VERIFY(matter(&g->w,34,2)==M_STONE);
    render(a,0);tap(a,SDL_SCANCODE_E);
    VERIFY(a->panel==PACK&&a->detail==M_STONE);
    tap_at(a,right-80,bottom-20);
    VERIFY(g->s.p.discard_excess[M_STONE]&&!blocked_drill(g));
    tap(a,SDL_SCANCODE_ESCAPE);
    VERIFY(dig(g,34,2,0)==1&&!matter(&g->w,34,2));
    VERIFY(scene(a,"rain"));
    Building *panel=g->s.buildings;
    VERIFY(!solar_scan(&g->w,panel).clear&&!g->networks[panel->network].generated);
    int sx=x+(w-60)/2;
    tap_at(a,sx-105,bottom-32);tick_factory(g);render(a,0);
    VERIFY(inventory(g,M_GLASS)==2&&solar_scan(&g->w,panel).clear==4);
    VERIFY(g->networks[panel->network].generated>20&&matter(&g->w,51,-18)==M_ACID);
    tap_at(a,x+(w-60)/4,y+175);VERIFY(!a->panel&&a->cam.detached&&a->tool==DRILL);
    VERIFY(scene(a,"workorder"));a->paused=true;
    prepare_manifest(a,MAN_HUB,1);render(a,0);
    VERIFY(a->panel==SUPPLIES&&!a->modal&&!supply_unlocked(g));
    tap_at(a,right-265,bottom-40);
    VERIFY(a->panel==SUPPLIES&&a->modal);
    VERIFY(scene(a,"portship3fleet"));a->paused=true;
    tap_at(a,right-195,y+16);render(a,0);
    VERIFY(a->panel==ORBIT&&a->sub==3&&a->drop.count==8&&a->drop.fusion&&a->drop.stride==16);
    tap(a,SDL_SCANCODE_ESCAPE);VERIFY(a->sub==2&&a->modal&&a->qty==8&&a->recipe==2048);
    tap_at(a,right-195,y+16);render(a,0);
    tap_at(a,right-65,y+17);
    VERIFY(a->focus==1&&a->drop_review.cost[P_PLATE]==144);
    tap_at(a,x+112,y+52+min_i(260,bottom-y-52-96-181)+25);
    if(a->drop_review.blocked)fprintf(stderr,"Landing blocked: %s\n",a->drop_review.blocked);
    VERIFY(!a->drop.fusion&&a->drop_review.machines==64&&!a->drop_review.blocked);
    int fuel=inventory(g,P_BATTERY),drones=inventory(g,P_DRONE);
    tap_at(a,right-95,bottom-41);
    VERIFY(a->drop_sent&&!a->focus&&g->plans==64&&g->s.p.transport_cooldown==480);
    VERIFY(inventory(g,P_BATTERY)==fuel-16&&inventory(g,P_DRONE)==drones-8);
    tap_at(a,right-95,bottom-41);
    VERIFY(a->panel==SUPPLIES&&a->tab==1&&inventory(g,P_BATTERY)==fuel-16);
    VERIFY(scene(a,"redeploy"));a->paused=true;
    VERIFY(a->drop_review.blocked&&a->drop_review.missing==4);
    int stock=inventory(g,P_BATTERY);
    tap_at(a,right-95,bottom-41);
    VERIFY(!a->drop_sent&&a->drop.reuse&&a->drop_review.moving==4&&!a->drop_review.blocked);
    VERIFY(inventory(g,P_BATTERY)==stock&&!g->plans);
    tap_at(a,right-95,bottom-41);
    VERIFY(a->drop_sent&&g->plans==64&&g->s.p.belt_sector==16);
    tap(a,SDL_SCANCODE_ESCAPE);
    VERIFY(a->panel==ORBIT&&a->sub==2&&a->modal&&a->qty==8&&a->recipe==2048);
    // Put one crew at the eastern edge of the first depot network.
    VERIFY(scene(a,"portship0"));a->paused=true;
    Progress *p=&g->s.p;
    p->orbital[0]=16;p->belt_sector=2;
    int i=belt_mark(g,C_YARD,true);
    VERIFY(i==0&&!wing_order(g,i,asteroids[C_YARD].ore,8,31,true));
    p->wing_step[i]=1;p->wings[i].scanned=4*512*512;
    simulate(a,60);VERIFY(g->wing_status[i]==W_RANGE);
    choose_wing(a,i,0);render(a,0);
    tap_at(a,right-(w-84)/4,bottom-72);render(a,0);
    VERIFY(a->panel==ORBIT&&a->sub==3&&!a->drop.mark&&a->drop.first==3&&a->drop_crew==i);
    VERIFY(!a->drop_review.blocked&&!a->drop.fusion);
    for(int j=1;j<ITEM_COUNT;j++)if(a->drop_review.cost[j])gain(g,j,a->drop_review.cost[j]);
    fuel=inventory(g,P_BATTERY);drones=inventory(g,P_DRONE);
    tap_at(a,right-95,bottom-41);
    VERIFY(a->drop_sent&&inventory(g,P_BATTERY)==fuel-2&&inventory(g,P_DRONE)==drones-1);
    tap(a,SDL_SCANCODE_ESCAPE);
    VERIFY(a->panel==DISPATCHER&&a->tab==3&&a->detail==i);
    for(int t=0;t<400&&p->wings[i].drones;t++)simulate(a,12);
    Pos sector=0;
    VERIFY(!p->wings[i].drones&&wing_belt(g,i,asteroids[C_YARD].ore,&sector)==C_YARD&&sector==3);
    // One drone ferries the order, another goes into the depot, eight come home.
    VERIFY(p->drone_ore==31&&inventory(g,P_BATTERY)==fuel-4&&inventory(g,P_DRONE)==drones+6);
    puts("Drill overflow, Hub sets, eight orbital depots and paid recovery of a stranded crew passed.");
    return 0;
}
static int bench_input(App *a){
    Game *g=a->g;
    int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
    int right=(a->screen.w+w)/2-22,bottom=(a->screen.h+h)/2-45;
    VERIFY(scene(a,"trips"));a->paused=true;
    VERIFY(a->panel==SUPPLIES&&a->focus==2&&a->detail==M_FE_ORE);
    tap_at(a,right-90,bottom-41);
    VERIFY(a->panel==CLOSED&&a->cam.detached&&a->trip_item==M_FE_ORE&&a->trip_goal==52);
    tap(a,SDL_SCANCODE_G);VERIFY(a->panel==GUIDE);
    tap(a,SDL_SCANCODE_ESCAPE);VERIFY(!a->panel&&a->trip_item==M_FE_ORE);
    gain(g,M_FE_ORE,52);render(a,0);
    VERIFY(!a->trip_item&&!g->s.target_item&&inventory(g,M_FE_ORE)==52);
    tap(a,SDL_SCANCODE_LEFTBRACKET);
    VERIFY(a->radius==2);
    gain(g,M_SAND,4);VERIFY(research(g,T_HARVEST));
    a->paused=false;
    for(int i=0;i<140&&g->s.p.research;i++)render(a,1./15.);
    VERIFY(!g->s.p.research&&brush_limit(a)==5&&a->radius==2);
    VERIFY(scene(a,"workorder"));a->paused=true;
    tap(a,SDL_SCANCODE_ESCAPE);VERIFY(!a->modal&&a->panel==SUPPLIES);
    tap_at(a,right-265,bottom-40);render(a,0);
    VERIFY(a->modal&&a->bench_review.count==4&&inventory(g,M_BRONZE)==14&&!g->s.job_count);
    tap_at(a,right-100,bottom-42);
    VERIFY(!a->modal&&g->s.job_count==1&&inventory(g,M_BRONZE)==2&&inventory(g,P_TUBE)==3);
    simulate(a,480);
    VERIFY(!g->plans&&!g->s.job_count&&g->placed[B_ASSEMBLER]&&g->placed[B_CRUSHER]&&g->placed[B_SPLITTER]);
    for(int cells=0;cells<2;cells++){
        new_game(a,2177,false,PLANET,-1);
        Progress *p=&g->s.p;
        p->tier=cells?2:1;memset(p->tech,1,(p->tier+1)*8);
        const int types[]={B_BOILER,B_ASSEMBLER};
        for(int j=0;j<2;j++){
            int k=types[j];
            for(int t=0;t<3;t++){Stack s=machines[k].cost[t];if(s.n)gain(g,s.id,s.n);}
            VERIFY(place(g,k,j*TILE,-64,0,false));
        }
        gain(g,M_WATER,64);gain(g,M_COAL,16);
        if(cells){
            gain(g,P_BATTERY,2);p->reserve_packs=2;
            gain(g,M_LI,3);gain(g,M_MG,2);gain(g,P_CABLE,3);
        }
        simulate(a,1);
        int ri=recipe_for(g,M_STEAM,false);
        VERIFY(ri>=0&&!order_set(g,ri,16));simulate(a,80);
        VERIFY(g->order_status[0]==D_LINK&&!p->shipments&&!g->s.job_count);
        Building *steam=first_machine(g,B_BOILER);
        a->paused=true;render(a,0);
        cell_tap(a,steam->x+8,steam->y+8);
        VERIFY(a->panel==STATION&&steam->recipe==STATION_INPUTS);
        tap_at(a,a->screen.w/2+187,(a->screen.h-h)/2+184);
        VERIFY(steam->recipe==STATION_DISPATCH);
        tap(a,SDL_SCANCODE_ESCAPE);simulate(a,80);
        VERIFY(g->order_status[0]==D_FUEL);
        a->paused=true;tap(a,SDL_SCANCODE_J);
        VERIFY(a->panel==DISPATCHER&&!a->sub&&a->recipe==ri);
        tap_at(a,right-93,bottom-99);render(a,0);
        VERIFY(a->panel==FABRICATE&&!a->modal&&!g->s.job_count&&!p->shipments&&inventory(g,M_WATER)==64);
        VERIFY(recipes[a->recipe].out.id==(cells?P_BATTERY:M_STEAM));
        // Boot the factory by loading the boiler and, later, the assembler.
        // Dispatch cannot issue its first order until we take the local output.
        for(int j=0;j<=cells;j++){
            Building *b=first_machine(g,types[j]);
            VERIFY(b&&b->recipe==(j?STATION_INPUTS:STATION_DISPATCH)&&b->made==0);
            tap(a,SDL_SCANCODE_ESCAPE);
            cell_tap(a,b->x+8,b->y+8);
            VERIFY(a->panel==STATION&& &g->s.buildings[a->selected]==b);
            VERIFY(!station_set(g,b,STATION_INPUTS,false));
            b->recipe=ri;
            if(j){
                b->recipe=0;
                while(b->recipe<recipe_count&&(recipes[b->recipe].out.id!=P_BATTERY||
                      recipes[b->recipe].in[0].id!=M_LI))b->recipe++;
                VERIFY(b->recipe<recipe_count);
            }
            render(a,0);tap_at(a,right-91,bottom-54);
            simulate(a,52);
            VERIFY(b->made==8&&!p->shipments&&!g->s.job_count);
            VERIFY(inventory(g,P_BATTERY)==p->reserve_packs&&inventory(g,M_WATER)==60);
            tap_at(a,(a->screen.w-w)/2+100,bottom-32);
            VERIFY(!stock_count(b,recipes[b->recipe].out.id));
            tap_at(a,a->screen.w/2+187,(a->screen.h-h)/2+184);
            VERIFY(b->recipe==STATION_DISPATCH);
            if(!j&&cells)pick_recipe(a,ri);
        }
        simulate(a,300);
        VERIFY(p->shipments&&inventory(g,M_STEAM)>=16&&inventory(g,P_BATTERY)>=p->reserve_packs);
    }
    a->paused=false;
    puts("Bench payment, three plan installations, steam startup and reserved pack startup passed.");
    return 0;
}

static int logistics_input(App *a){
    Game *g=a->g;
    int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
    int x=(a->screen.w-w)/2+22,y=(a->screen.h-h)/2+74;
    int right=x+w-44,bottom=y+h-119,top=y+(h-119<550?134:146);
    int pitch=bound((bottom-top-145)/4,50,78);
    VERIFY(scene(a,"inputs"));a->paused=true;
    VERIFY(a->panel==SUPPLIES&&a->focus&&g->s.p.manifest_mine==1);
    int controls=(w-44)-(w-44)*56/100-15;
    tap_at(a,right-controls*5/6,bottom-126);
    VERIFY(g->s.p.manifest_mine==2);
    tap_at(a,right-controls/2,bottom-126);
    VERIFY(g->s.p.manifest_moves==4);
    tap_at(a,right-controls/2,bottom-126);
    VERIFY(g->s.p.manifest_moves==-4);
    tap_at(a,right-90,bottom-126);
    VERIFY(!g->s.p.manifest_mine&&g->s.p.manifest_auto);
    tap_at(a,right-90,bottom-126);
    VERIFY(g->s.p.manifest_mine==1);
    tap_at(a,right-90,bottom-40);
    VERIFY(!g->s.p.manifest_mine&&!g->s.p.manifest_auto&&!g->s.p.manifest_moves&&manifest_valid(g));
    tap_at(a,right-90,bottom-40);
    VERIFY(!g->s.p.manifest_mine&&g->s.p.manifest_auto);
    tap_at(a,x+135,y+16);VERIFY(!a->focus&&!a->tab);
    tap_at(a,x+251,y+16);VERIFY(a->focus);
    tap_at(a,right-85,bottom-287);
    VERIFY(a->panel==DISPATCHER&&a->tab==3&&a->detail==0);a->paused=false;
    VERIFY(scene(a,"fieldsite"));
    a->in=(Input){.lc=true,.lu=true,.ctrl=true,.shift=true};world_tools(a);
    VERIFY(g->plans==1&&g->excavations==1&&inventory(g,P_BATTERY)==4);
    edit_undo(a,false);VERIFY(g->plans==1);
    g->s.bot.x=4096;edit_undo(a,false);VERIFY(!g->plans&&inventory(g,P_BATTERY)==4);
    a->in=(Input){0};
    VERIFY(scene(a,"portship0"));a->paused=true;
    Progress *p=&g->s.p;
    p->reserve_packs=14;
    g->s.marks[0]=(Mark){320,160,true};p->mark_radius[0]=64;
    snprintf(p->mark_name[0],sizeof p->mark_name[0],"Pilot mine");
    tap_at(a,x+305,y+15);render(a,0);
    VERIFY(a->modal&&a->group_review.count==2&&a->group_review.blocked);
    tap_at(a,right-106,bottom-42);
    VERIFY(!p->wings[1].drones&&inventory(g,P_BATTERY)==16&&inventory(g,P_DRONE)==64);
    p->reserve_packs=13;render(a,0);
    VERIFY(!a->group_review.blocked&&a->group_review.assigned==64);
    VERIFY(a->group_review.scheduled[0]==2048&&a->group_review.scheduled[1]==4096);
    tap_at(a,x+(w-44)*21/100,bottom-111);render(a,0);
    VERIFY(a->wing_step==1);
    tap_at(a,right-106,bottom-42);
    VERIFY(a->panel==ORBIT&&!a->modal&&p->wings[1].drones==32&&p->wings[2].drones==32);
    VERIFY(inventory(g,P_BATTERY)==15&&!inventory(g,P_DRONE)&&p->wing_step[1]&&p->wing_step[2]);
    VERIFY(!p->wings[0].drones&&!strcmp(p->mark_name[0],"Pilot mine")&&wings_valid(g));
    tap_at(a,x+305,y+15);render(a,0);
    VERIFY(a->group_review.blocked&&!a->group_review.count);
    VERIFY(a->group_review.incoming[0]==2048&&a->group_review.incoming[1]==4096);
    tap_at(a,right-106,bottom-42);VERIFY(inventory(g,P_BATTERY)==15);
    tap(a,SDL_SCANCODE_ESCAPE);VERIFY(!a->modal&&a->panel==ORBIT);
    VERIFY(save_slot(a,4)&&load_slot(a,4)&&p->wing_step[1]==1&&inventory(g,P_BATTERY)==15);
    VERIFY(scene(a,"portship0"));
    tap_at(a,right-91,top+42+pitch*2);
    VERIFY(a->panel==SUPPLIES&&g->s.p.manifest_kind==MAN_SHIP&&!g->s.p.manifest_auto);
    tap_at(a,x+(w-44)*56/100-51,y+16);
    VERIFY(a->panel==ORBIT&&a->sub==2&&a->tab==0);
    tap_at(a,right-91,top+42);
    VERIFY(a->panel==DISPATCHER&&a->tab==3&&a->wing_once&&a->qty==2048);
    tap_at(a,right-18,y+18);VERIFY(g->s.p.reserve_packs==1);
    tap_at(a,right-72,bottom-20);
    VERIFY(g->s.p.wing_lot[0]==2048&&g->s.p.wings[0].drones==32);
    VERIFY(save_slot(a,4)&&load_slot(a,4)&&g->s.p.reserve_packs==1&&g->s.p.wing_lot[0]==2048);
    VERIFY(scene(a,"portship1ready"));
    tap_at(a,right-91,bottom-20);
    VERIFY(g->s.p.port.flight==PROSPECTOR+1);
    simulate(a,42);
    int delay=g->s.p.port.launch_left;
    VERIFY(delay>0&&save_slot(a,4)&&load_slot(a,4)&&g->s.p.port.launch_left==delay);
    simulate(a,delay);
    VERIFY(ship_rank(g,PROSPECTOR)==1&&!g->s.p.port.flight);
    tap(a,SDL_SCANCODE_O);
    tap_at(a,x+(w-44)*48/100-70,bottom-230);
    VERIFY(a->panel==ORBIT&&a->sub==2);
    puts("Remote plans, paid dismantling rules, ship parts, one-time ore lots, reserves and launch resume passed.");
    return 0;
}
static int music_input(App *a){
    if(!a->has_music)return 0;
    const int cue[]={0,28,75,78,20,85};
    int h=min_i(690,a->screen.h-44),left=a->screen.w/2-410;
    int top=(a->screen.h-h)/2+81;
    int pitch=(h-103-102-39)/6;
    push_page(a,SETTINGS);render(a,0);
    tap_at(a,left+665,top+16);
    VERIFY(a->settings_tab==2);
    for(int i=1;i<=THEME_COUNT;i++){
        int y=top+102+i*pitch+(pitch-5)/2;
        tap_at(a,left+742,y);
        VERIFY(a->theme==i&&sound_playing().id==i&&sound_playing().elapsed==cue[i]);
        if(i==2)craft_proof(a,"music-cue");
        tap_at(a,left+662,y);
        VERIFY(a->theme==i&&sound_playing().id==i&&sound_playing().elapsed==0);
    }
    tap_at(a,left+645,top+102+pitch/2);
    VERIFY(!a->theme&&!sound_playing().id&&!a->theme_error);
    leave_menu(a);a->settings_tab=0;
    puts("Played and restarted all five music cues. Restored the adaptive score.");
    return 0;
}
static int selftest(App *a){
    Game *g=a->g;
    render(a,0);VERIFY(a->page==START);
    VERIFY(!music_input(a));
    tap(a,SDL_SCANCODE_RETURN);VERIFY(a->page==CHOOSE);
    tap(a,SDL_SCANCODE_RETURN);VERIFY(a->page==RUNNING&&!g->s.p.sandbox);
    hold_for(a,SDL_SCANCODE_A,29);
    printf("Walking from spawn to x %.1f, y %.1f\n",g->s.bot.x,g->s.bot.y);
    VERIFY(g->s.bot.x<0);
    Point clay;VERIFY(terrain_source(M_CLAY,&clay));
    VERIFY(check_range(a,clay.x,clay.y));
    cell_tap(a,clay.x,clay.y);
    int collected=inventory(g,M_CLAY);
    printf("Gathered %d clay through the drill tool\n",collected);
    VERIFY(collected>=6);
    const struct {SDL_Scancode key;Panel panel;} routes[]={
        {SDL_SCANCODE_E,PACK},{SDL_SCANCODE_C,FABRICATE},{SDL_SCANCODE_B,CONSTRUCT},
        {SDL_SCANCODE_T,RESEARCH},{SDL_SCANCODE_G,GUIDE},{SDL_SCANCODE_M,SURVEY},
        {SDL_SCANCODE_N,FLEET},{SDL_SCANCODE_L,SCHEMATICS},{SDL_SCANCODE_O,ORBIT},
        {SDL_SCANCODE_F1,HELP},{SDL_SCANCODE_J,DISPATCHER},
        {SDL_SCANCODE_Z,CIRCUITS},{SDL_SCANCODE_U,SUPPLIES}};
    for(int i=0;i<COUNT(routes);i++){
        tap(a,routes[i].key);VERIFY(a->panel==routes[i].panel);
        tap(a,SDL_SCANCODE_ESCAPE);VERIFY(a->panel==CLOSED&&a->page==RUNNING);
    }
    tap(a,SDL_SCANCODE_G);tap(a,SDL_SCANCODE_T);
    VERIFY(a->panel==RESEARCH&&a->detail==T_POTTERY&&!g->s.p.research);
    VERIFY(inventory(g,M_CLAY)==collected);
    workshop_action(a);
    VERIFY(g->s.p.research==T_POTTERY);tap(a,SDL_SCANCODE_ESCAPE);
    VERIFY(inventory(g,M_CLAY)==collected-6);
    simulate(a,95);VERIFY(unlocked(g,T_POTTERY));
    hold_for(a,SDL_SCANCODE_SPACE,12);VERIFY(g->s.bot.y< -9&&g->s.bot.jet<100);
    tap(a,SDL_SCANCODE_P);uint32_t tick=g->w.tick;render(a,.10);VERIFY(g->w.tick==tick);
    tap(a,SDL_SCANCODE_PERIOD);VERIFY(g->w.tick==tick+1);
    tap(a,SDL_SCANCODE_F5);VERIFY(a->slots[0].present);
    new_game(a,941,true,EMPTY,-1);render(a,0);
    tap(a,SDL_SCANCODE_X);VERIFY(a->panel==PALETTE);tap(a,SDL_SCANCODE_ESCAPE);
    tap(a,SDL_SCANCODE_P);cell_tap(a,12,0);VERIFY(matter(&g->w,12,0)==M_SAND);
    edit_undo(a,false);VERIFY(!matter(&g->w,12,0));edit_undo(a,true);VERIFY(matter(&g->w,12,0)==M_SAND);
    VERIFY(save_slot(a,1));VERIFY(load_slot(a,0));
    VERIFY(g->w.tick==tick+1&&g->s.p.tech[T_POTTERY]&&g->w.seed==2177&&inventory(g,M_CLAY)==collected-6);
    VERIFY(load_slot(a,1));VERIFY(matter(&g->w,12,0)==M_SAND);
    new_game(a,2177,true,FLAT,9);simulate(a,380);VERIFY(inventory(g,P_WIRE)>0);
    VERIFY(save_slot(a,2));simulate(a,25);
    VERIFY(load_slot(a,2));VERIFY(g->s.used==237&&g->w.tick==380);
    // Run the 90-second autosave boundary on the live application path.
    int auto_id=a->slot;
    a->prefs.auto_save=true;
    g->s.p.elapsed=a->last_saved+2700;
    uint64_t elapsed=g->s.p.elapsed;
    render(a,0);
    VERIFY(g->saving&&a->last_saved<elapsed&&a->pending_slot.played==elapsed);
    simulate(a,40);
    VERIFY(load_slot(a,auto_id)&&!g->saving&&g->s.p.elapsed==elapsed&&g->w.tick==380);
    VERIFY(a->slots[auto_id].played==elapsed&&a->slots[auto_id].seed==2177);
    VERIFY(autosave_slot(a));simulate(a,2);
    VERIFY(save_slot(a,auto_id)&&!g->saving&&load_slot(a,auto_id)&&g->w.tick==382);
    a->prefs.auto_save=false;
    puts("Periodic save captured the correct tick. Manual save while writing took precedence.");
    tap(a,SDL_SCANCODE_N);VERIFY(a->panel==FLEET);
    render(a,.04);
    VERIFY(!circuit_input(a));
    VERIFY(!experiment_input(a));
    VERIFY(!kinetic_input(a));
    VERIFY(!stencil_input(a));
    VERIFY(!order_inputs_input(a));
    VERIFY(!crafting_input(a));
    VERIFY(!process_input(a));
    VERIFY(!mining_input(a));
    VERIFY(!night_shift_input(a));
    VERIFY(!flow_view_input(a));
    VERIFY(!mill_plans_input(a));
    VERIFY(!contract_input(a));
    VERIFY(!creative_plans_input(a));
    VERIFY(!orbit_input(a));
    VERIFY(!dawn_input(a));
    VERIFY(!traffic_input(a));
    VERIFY(!helios_input(a));
    VERIFY(!lift_input(a));
    VERIFY(!probe_input(a));
    VERIFY(!service_input(a));
    VERIFY(!study_input(a));
    VERIFY(!grid_input(a));
    VERIFY(!descent_input(a));
    VERIFY(!bore_input(a));
    VERIFY(!industry_input(a));
    VERIFY(!convoy_input(a));
    VERIFY(!logistics_input(a));
    VERIFY(!supply_input(a));
    VERIFY(!bench_input(a));
    printf("Native input, panels, flight, timing, research, drawing, undo, redo and five saves passed.\n");
    return 0;
}

int game_diagnostics(App *a,const char *capture,const char *image,const char *gallery,bool bench,bool test){
    a->prefs.auto_save=false;
    if(test&&selftest(a))return 1;
    if(bench&&benchmark(a))return 1;
    if(capture&&capture_scene(a,capture,image))return 1;
    if(gallery){
        if(mkdir(gallery,0755)<0&&errno!=EEXIST)return 1;
        const char *scenes[]={"title","choose","labs","settings","game","guide","steam","trips","tech","pack","craft","build",
            "palette","controls","survey","mine","station","fleet","plans","night","beacon","deep","islands","projects","orders","restock",
            "lab0","lab1","lab2","lab3","lab4","lab5","lab6","lab7","lab8","lab9","scope","traces","casting","monitor","annex","belt0","belt2","belt4","belt7","port1","constellation","circuit","switches","sensor","keys","supplies","manifest","inputs","powerloss","crown","crownready","ring","shipyard",
            "lab10","lab11","lab12","lab13","lab14","lab15","lab16","lab17","lab18","lab19",
            "mechanisms","lab30","lab31","lab32","lab33","lab34","lab35","lab36","lab37","lab38","lab39","piston","sorter","pair","catalyst","samples","reference","fieldrack",
            "workshop","lab20","lab21","lab22","lab23","lab24","lab25","lab26","lab27","lab28","lab29","district","pause","orbit","ending","ground","agelot","stockinputs","minestock","jam","refinery","foundry","millplan","fuelplan",
            "portship0","portship1ready","portship2","portship3launch","portship3fleet","outposts","ringdrop","redeploy","rain","covered","cells","workorder","fieldsite",
            "land0","land1","land2","land3","land0hud","land0panel","land1panel","land2panelsprout","land3panelcolony","land0drop","land3fusion",
            "flotilla0","flotilla1","flotilla2","flotilla3","flotilla4","flotilla4wide","traffic","trafficbusy","trafficbusyhelios","trafficlow","trafficempty",
            "descent","descentready","descentbuilt","lampon","lampoff",
            "borewide","borelivefreight","programmine","portship0guardfleet","keepcrew",
            "heliosshort","helios","heliosgrid","heliosonline","heliossky","heliosskynight",
            "bore","borelive","borepick","borelow","borelocked","power","powerempty","powerlarge","programtree","programstation",
            "probe","probelow","probeempty","probefuel","probefuelauto","probefuelautodone","probefuelregions","program","programrun","programlow","programempty","programbay","programbaywide",
            "lifts","liftstation","liftbay","liftbaywide","liftlow","liftempty","convoy","convoyrun","convoylow","convoyempty",
            "convoysupply","convoysupplyroute","sitekitstart","sitekit","sitekitlist",
            "land2moon","land2ruins","land3panelonline","land0panelreset","land1panelonlinenext","twin","twinnight",
            "relay0","relay2","relay7","signals","relay2online","drones","wings","working","dronefield"};
        for(int j=0;j<COUNT(scenes);j++){
            char path[4096];snprintf(path,sizeof(path),"%s/%s.png",gallery,scenes[j]);
            if(capture_scene(a,scenes[j],path))return 1;
        }
    }
    return 0;
}
