#include "relay.h"
#include "sound.h"

const Relay relays[TIERS]={
    {"Raincatcher",
     "Fill the outlined tank with 16 drops of water. Collect it from the pond east of the Hub.",
     "Two cups under the leaking roof. One still warm. Both have my initials.",
     M_WATER,M_WATER,16,T_POTTERY,{{M_BRICK,8},{M_WOOD,4}},{M_CHAR,2}},
    {"Tin Whistle",
     "Trap 8 steam cells in the top half of the tank. Spray a boiler batch just under the lid.",
     "A voice in the whistle. Wait one day before you answer, it says. I already have.",
     M_STEAM,M_STEAM,8,T_STEAM,{{P_TUBE,4},{P_PLATE,3}},{M_STEAM,4}},
    {"Long Wave",
     "Bridge the yellow cell and the grey lamp with trace wire. One live pulse will wake the receiver.",
     "The signal takes sixteen ticks to cross the wire. The echo arrives in fifteen.",
     M_LAMP,M_WIRE,1,T_WIRING,{{P_CABLE,6},{P_COIL,2}},{M_STEAM,6}},
    {"Salt Cathedral",
     "Add rock salt to the flooded tank. The receiver needs 12 cells of brine.",
     "The sea here used to have tides. Every low tide exposed the hull of a different ship.",
     M_BRINE,M_SALT,12,T_REFINING,{{P_FILTER,4},{P_MOTOR,2}},{P_BATTERY,1}},
    {"Lumen Choir",
     "Grow 14 lumen crystals. Sprinkle crystal seeds into the brine at the bottom of the tank.",
     "The crystals play back the crash. In the last frame, my ship is waving me away.",
     M_CRYSTAL,M_CRYSTAL_SEED,14,T_OPTICS,{{P_LENS,6},{P_GUIDE,4}},{P_BATTERY,1}},
    {"Winter Engine",
     "Freeze 10 water cells in the tank. Pour cryogel across the pool or wire a bank of cold pixels.",
     "The clock ran backwards all winter. I wrote your name in the ice so it would reach you.",
     M_ICE,M_CRYO,10,T_CRYO,{{P_CONDENSATE,4},{P_COOLANT,8}},{P_BATTERY,1}},
    {"Reverse Falls",
     "Collect 8 grains of lift dust against the roof. Dust rises. Keep the top of the tank sealed.",
     "We have the same memories until the fall. After that I remember the sky below my feet.",
     M_LEVITATE,M_LEVITATE,8,T_FIELD,{{P_GYRO,4},{P_SAIL,4}},{P_BATTERY,1}},
    {"Afterimage",
     "Make 8 prisms in the tank. Drop stardust onto both quartz shelves and let the grains react.",
     "A second sunrise on the horizon. From up here I can see every shaft you sank. Leave a light on.",
     M_PRISM,M_STARDUST,8,T_RESONANCE,{{P_SPOOL,8},{P_SIGNAL,4}},{P_BATTERY,1}}
};

int link_count(const Game *g){
    unsigned n=(unsigned)g->s.p.beacon_mask;
    int count=0;
    while(n){n&=n-1;count++;}
    return count;
}
// Every sector has one replica per frequency. All anchors and station art
// depend on world coordinates alone, so a page boundary cannot cut a room.
Point relay_site(uint32_t seed,int k,Pos sector){
    uint32_t h=hash2(sector,k,seed^0x51ef12ab);
    Pos x=sector*SECTOR+((k&1)?-1:1)*(854+118*k+(int)(h%116));
    Pos y=k?depths[k]+87+(int)((h>>8)%81):surface(seed,x)-3;
    return (Point){x,y};
}
static Point nearest(const Game *g,int k){
    Pos x=(Pos)g->s.bot.x;
    Pos sector=div_floor(x+SECTOR/2,SECTOR);
    Point best=relay_site(g->w.seed,k,sector);
    Pos best_dist=LIMIT;
    for(int j=-1;j<=1;j++){
        Point q=relay_site(g->w.seed,k,sector+j);
        if(llabs(q.x)>LIMIT-8192)continue;
        Pos d=llabs(q.x-x);
        if(d<best_dist){best=q;best_dist=d;}
    }
    return best;
}
Point relay_target(const Game *g,int k){
    const Progress *p=&g->s.p;
    if(linked(g,k)||calibrated(g,k)||p->path_to==k+1)return p->relay[k];
    return nearest(g,k);
}
bool at_relay(const Game *g,Point q){
    return fabs(g->s.bot.x-q.x)<=53 && fabs(g->s.bot.y-q.y+10)<=40;
}
bool at_terminal(const Game *g){
    if(at_relay(g,(Point){38,0}))return true;
    for(int i=0;i<TIERS;i++)if(linked(g,i)&&at_relay(g,g->s.p.relay[i]))return true;
    return false;
}
void track_relay(Game *g,int k){
    Progress *p=&g->s.p;
    if(k<0||k>=TIERS||g->w.terrain!=PLANET){p->path_to=0;return;}
    p->relay[k]=relay_target(g,k);
    p->path_to=k+1;
}
int relay_sample(Game *g,int k){
    if(k<0||k>=TIERS||g->w.terrain!=PLANET)return 0;
    Point q=relay_target(g,k);
    if(!at_relay(g,q))return 0;  // Browsing the index must not load any remote terrain.
    if(k==2){
        Cell lamp=read_cell(&g->w,q.x+PORT_X+PORT_W,q.y-8);
        return lamp.id==M_LAMP && lamp.aux>0;
    }
    int n=0,rows=k==1?8:k==6?2:PORT_H;
    for(int j=0;j<rows;j++)for(int i=0;i<PORT_W;i++){
        Cell v=read_cell(&g->w,q.x+PORT_X+i,q.y+PORT_Y+j);
        if(v.id==relays[k].sample)n++;
    }
    return n;
}
void tick_relays(Game *g){
    Progress *p=&g->s.p;
    if(g->w.terrain!=PLANET || p->sandbox || p->beacon_mask==255)return;
    Pos by=(Pos)g->s.bot.y;
    if(by < -150 || by > depths[TIERS-1]+215)return;
    int k=layer(by);
    if(linked(g,k)||calibrated(g,k))return;
    if(k && (by<depths[k]+37 || by>depths[k]+200))return;
    Point q=relay_target(g,k);
    if(!at_relay(g,q))return;
    // The receiver latches the reading, including a transient electrical pulse.
    // Later use of the tank is unrestricted. Only paid links give a bonus.
    if(relay_sample(g,k)<relays[k].threshold)return;
    p->relay[k]=q;p->tuned_mask|=1<<k;
    notice(g,0x8af5db,"%s calibrated     /     J to connect",relays[k].name);
    chime(g,SND_SCAN);
}
bool link_relay(Game *g,int k){
    if(k<0||k>=TIERS||g->s.p.sandbox||g->w.terrain!=PLANET)return false;
    Progress *p=&g->s.p;const Relay *r=&relays[k];
    if(k>p->tier||!unlocked(g,r->tech)||linked(g,k)||!calibrated(g,k)||
       !at_relay(g,p->relay[k])||!afford(g,r->cost,2,1))return false;
    pay(g,r->cost,2,1);
    p->beacon_mask|=1<<k;
    if(p->path_to==k+1)p->path_to=0;
    Point q=p->relay[k];
    for(int i=0;i<40;i++){
        double t=i*6.2831853/40;
        effect(g,q.x+12*cos(t),q.y-20+12*sin(t),.75*cos(t),.75*sin(t),35,mat[r->sample].color,0);
    }
    chime(g,link_count(g)==TIERS?SND_WIN:SND_UNLOCK);
    notice(g,0xffcd74,"%s online     /     All bores gain 8 cells of reach",r->name);
    return true;
}
