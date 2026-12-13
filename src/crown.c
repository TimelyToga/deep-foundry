#include "crown.h"
#include "dawn.h"
#include "sound.h"

// The orbital ring is built in eight sections. Mining is measured at the
// actual cut. A second, independent check pays for the payload from storage.
const Crown crown[BELT_COUNT]={
    [C_FREIGHT]={"Cargo rail","Exposed iron cliffs with green copper seams.",
        "Belts, pipes, arms and supply terminals carry four times as much per packet.",
        1,512,80,18,{{P_PLATE,96},{P_MOTOR,16},{P_RELAY,8}}},
    [C_RECYCLE]={"Recovery dock","Lithium beneath a cold lake. Keep the shelf intact.",
        "Mining drones recover charge. One cell pack now powers four times as many cuts.",
        1,768,100,22,{{P_BATTERY,48},{P_COOLANT,24},{P_VALVE,12}}},
    [C_VAULT]={"Ice vault","Titanium between the teeth of a frozen sea.",
        "Every crate and construction depot contributes four times its normal storage.",
        2,1024,160,26,{{P_FRAME,32},{P_CUBE,8},{P_CONDENSATE,16}}},
    [C_HEAT]={"Heat exchanger","Tungsten ridges hold back three lava reservoirs.",
        "Turbines, gas generators and reactors convert each fuel load into twice the energy.",
        2,1280,200,30,{{P_TURBINE,8},{P_RADIATOR,24},{P_SUPERCONDUCTOR,32}}},
    [C_CORRIDOR]={"Fold corridor","Iridium veins wind around a buried observatory.",
        "Quadruples the depot range and cruise speed of mining drones. Shortens fold cooldown to two seconds.",
        3,1536,280,36,{{P_ANCHOR,12},{P_MATRIX,12},{P_GYRO,8}}},
    [C_SUN]={"Solar lens","A hive of Solarium with pockets of gold.",
        "Doubles the output of illuminated solar arrays, including light from heliostats.",
        4,2048,360,40,{{P_SAIL,64},{P_LENS,48},{P_FUSION,16}}},
    [C_YARD]={"Assembly yard","Twin rings of Umbrium and bright Axion.",
        "Construction crews fit four times as many machines per pass. Cell packs clear four times as many sites.",
        5,2560,480,46,{{P_PROCESSOR,32},{P_DRONE,64},{P_SPOOL,24}}},
    [C_SWARM]={"Crown control","Aetherium fills the heart of a derelict station.",
        "Each mine can field four times as many drones. With all resonators that gives 2,048 before restoring Pyra.",
        6,4096,640,60,{{P_SINGULARITY,6},{P_SIGNAL,48},{P_BEACON,2}}}
};
_Static_assert(C_SWARM+1==BELT_COUNT,"One orbital section per body");

int satellites(const Game *g){
    const int *n=g->s.p.orbital;
    return n[0]+n[1]+n[2]+n[3];
}
int crown_count(const Game *g){
    int count=0;
    for(int i=0;i<BELT_COUNT;i++)count+=installed(g,i);
    return count;
}
bool belt_unlocked(const Game *g){
    return g->w.terrain==PLANET&&(g->s.p.sandbox||(g->s.p.won&&satellites(g)>0));
}
static bool valid_sector(Pos sector){
    return sector>=-BELT_SECTORS&&sector<=BELT_SECTORS;
}
bool crown_valid(Game *g){
    const Progress *p=&g->s.p;
    if(!valid_sector(p->belt_sector)||!valid_sector(p->crown_sector)||
       p->belt_target<0||p->belt_target>=BELT_COUNT||p->crown_mask<0||p->crown_mask>=1<<BELT_COUNT||
       p->crown_project<0||p->crown_project>BELT_COUNT||p->crown_left<0||
       (!!p->crown_project!=!!p->crown_left))return false;
    if(!p->crown_mask&&!p->crown_project)return true;
    if(!belt_unlocked(g)||p->sandbox)return false;
    for(int i=0;i<BELT_COUNT;i++){
        bool building=p->crown_project==i+1;
        if(!building&&!installed(g,i))continue;
        if(building&&(installed(g,i)||p->crown_left>crown[i].seconds*3000))return false;
        if(p->belt_ore[i]<(uint64_t)crown[i].ore||satellites(g)<crown[i].modules)return false;
        if(i==C_SWARM && (p->crown_mask&127)!=127)return false;
    }
    return true;
}
void crown_extract(Game *g,Pos x,Pos y,Cell raw){
    if(y>=LAND_TOP&&y<LAND_BOTTOM){dawn_extract(g,x,y,raw);return;}
    if(y<BELT_TOP||y>=BELT_BOTTOM||g->w.terrain!=PLANET||g->s.p.sandbox)return;
    int i=belt_at(g->w.seed,x,y,NULL);
    if(i<0||raw.id!=asteroids[i].ore||raw.age==REDEPOSITED_ORE)return;
    uint64_t *n=&g->s.p.belt_ore[i];
    if(*n<UINT64_MAX)++*n;
}
static bool dock_in_region(const Game *g,int index,int site,Pos sector){
    if(index<0||index>=g->s.used)return false;
    const Building *b=&g->s.buildings[index];
    if(b->kind!=B_DEPOT||b->ghost||b->disabled)return false;
    Pos s;
    return belt_at(g->w.seed,b->x+8,b->y+8,&s)==site&&s==sector;
}
int crown_depot(const Game *g,int site,Pos sector){
    if(!g->placed[B_DEPOT]||site<0||site>=BELT_COUNT)return -1;
    int best=-1;
    for(int j=0;j<g->s.used;j++){
        if(!dock_in_region(g,j,site,sector))continue;
        const Building *b=&g->s.buildings[j];
        if(b->network&&b->fraction)return j;
        if(best<0||b->network)best=j;
    }
    return best;
}
void crown_bill(int i,Stack bill[4]){
    bill[0]=(Stack){mined(asteroids[i].ore),crown[i].ore};
    for(int j=0;j<3;j++)bill[j+1]=crown[i].parts[j];
}
const char *crown_block(Game *g,int i){
    Progress *p=&g->s.p;
    if(i<0||i>=BELT_COUNT)return "Select a destination";
    if(p->sandbox)return "Expedition project";
    if(!belt_unlocked(g))return "Launch an orbital module first";
    if(installed(g,i))return "Section online";
    if(p->crown_project)return "Shipyard busy";
    if(i==C_SWARM&&crown_count(g)!=7)return "Complete the other seven sections";
    if(satellites(g)<crown[i].modules)return "Launch more orbital modules";
    if(p->belt_ore[i]<(uint64_t)crown[i].ore)return "Mine the ore with bores or drones";
    if(crown_depot(g,i,p->belt_sector)<0)return "Build a depot at this mine";
    Stack bill[4];crown_bill(i,bill);
    if(!afford(g,bill,4,1))return "Gather the remaining cargo";
    return NULL;
}
bool crown_start(Game *g,int i){
    if(crown_block(g,i))return false;
    Progress *p=&g->s.p;
    Stack bill[4];crown_bill(i,bill);
    pay(g,bill,4,1);
    for(int j=0;j<4;j++)p->cargo_sent+=bill[j].n;
    p->crown_project=i+1;p->crown_left=3000*crown[i].seconds;
    p->crown_sector=p->belt_sector;
    g->crown_depot=crown_depot(g,i,p->crown_sector);
    notice(g,asteroids[i].tint,"%s cargo committed",crown[i].name);
    chime(g,SND_WARP);
    return true;
}
// Include the shipyard before the grid allocates fuel and bank discharge.
// A local construction depot remains necessary even when the player leaves.
void crown_power(Game *g){
    Progress *p=&g->s.p;
    int i=p->crown_project-1;
    if(i<0)return;
    int j=g->crown_depot;
    if(!dock_in_region(g,j,i,p->crown_sector)){
        if(j<0&&g->w.tick%15)return;
        j=g->crown_depot=crown_depot(g,i,p->crown_sector);
    }
    if(j<0)return;
    Building *b=&g->s.buildings[j];
    if(!b->network){g->crown_depot=-1;return;}
    g->networks[b->network].demand+=crown[i].watts;
}
void crown_tick(Game *g){
    Progress *p=&g->s.p;
    int i=p->crown_project-1,j=g->crown_depot;
    if(i<0||!dock_in_region(g,j,i,p->crown_sector))return;
    Building *b=&g->s.buildings[j];
    if(!b->network||!b->fraction){
        // Only move the load on the following tick. This tick the backup
        // grid has not yet paid for a single unit of shipyard work.
        if(g->w.tick%12==0)g->crown_depot=crown_depot(g,i,p->crown_sector);
        return;
    }
    p->crown_left=max_i(0,p->crown_left-b->fraction);
    if(p->crown_left)return;
    p->crown_mask|=1<<i;p->crown_project=0;g->crown_depot=-1;
    notice(g,asteroids[i].tint,"%s online   /   Crown %d of 8",crown[i].name,crown_count(g));
    chime(g,i==C_SWARM?SND_WIN:SND_UNLOCK);
    burst(&g->w,b->x+8,b->y,18,asteroids[i].tint);
}
// Creating a mark must never move an existing crew or overwrite a player name.
int belt_mark(Game *g,int i,bool add){
    Progress *p=&g->s.p;
    if(!belt_unlocked(g)||i<0||i>=BELT_COUNT)return -1;
    Point q=belt_site(g->w.seed,i,p->belt_sector);
    int empty=-1;
    for(int j=0;j<MAX_MARKS;j++){
        Mark m=g->s.marks[j];
        if(m.active&&m.x==q.x&&m.y==q.y){
            if(add&&!p->mark_radius[j])p->mark_radius[j]=512;
            return j;
        }
        if(!m.active&&empty<0)empty=j;
    }
    if(empty<0||!add)return -1;
    g->s.marks[empty]=(Mark){q.x,q.y,true};
    p->mark_radius[empty]=512;
    snprintf(p->mark_name[empty],sizeof p->mark_name[empty],"%s %lld",asteroids[i].name,(long long)p->belt_sector);
    return empty;
}
static bool berth(Game *g,Pos x,Pos y){
    int support=0;
    for(int i=-3;i<=3;i++){
        Cell land=read_cell(&g->w,x+i,y);
        if(rigid(land.id)&&land.id!=M_FRAME&&land.t<175)++support;
        for(int j=1;j<=15;j++){
            Cell v=read_cell(&g->w,x+i,y-j);
            if(v.id&&(mat[v.id].state!=GAS||has(v.id,TOXIC|HOT)||v.t>170||v.t< -65))return false;
        }
    }
    return support>=3;
}
bool belt_land(Game *g,int i){
    Progress *p=&g->s.p;
    if(!belt_unlocked(g)||i<0||i>=BELT_COUNT)return false;
    Point q=belt_site(g->w.seed,i,p->belt_sector);
    if(!p->sandbox){
        int slot=0;
        // Try both sides when the player has put a machine on the pad.
        for(;slot<25;slot++){
            int delta=((slot+1)/2)*(slot%2?8:-8);
            if(berth(g,q.x+delta,q.y)){q.x+=delta;break;}
        }
        if(slot==25){notice(g,0xff9679,"Landing shelf blocked. Clear a space or try the next sector.");return false;}
    }
    if(!travel(g,q.x,q.y))return false;
    ++p->belt_flights;
    return true;
}
