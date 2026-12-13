#include "lift.h"

static bool station(const Game *g,int i){
    if(i<0||i>=g->s.used)return false;
    const Building *b=&g->s.buildings[i];
    return b->kind==B_ELEVATOR&&!b->ghost;
}
static double distance_sq(const Game *g,int i){
    const Building *b=&g->s.buildings[i];
    double dx=b->x+TILE/2-g->s.bot.x,dy=b->y+TILE-g->s.bot.y;
    return dx*dx+dy*dy;
}
bool lift_in_range(const Game *g,int i){
    return station(g,i)&&distance_sq(g,i)<=112*112;
}
int lift_nearest(const Game *g){
    if(!g->placed[B_ELEVATOR])return -1;
    int first=-1;
    double best=112*112;
    for(int i=0;i<g->s.used;i++)if(station(g,i)){
        double d=distance_sq(g,i);
        if(d<=best){first=i;best=d;}
    }
    return first;
}
int lift_capacity(const Building *b){
    return 1024<<bound(b->level,0,3);
}
bool lift_linked(const Game *g,int i){
    if(!station(g,i))return false;
    const Building *b=&g->s.buildings[i];
    if(b->disabled)return false;
    if(g->s.p.sandbox)return true;
    if(g->power_dirty||b->network<=0||b->network>g->network_count||b->status==PAUSED)return false;
    const Network *net=&g->networks[b->network];
    return net->links&&net->energized;
}
static const char *blocked(const Game *g,int i,bool to){
    if(!station(g,i))return to?"Select a destination lift":"Build a lift near your robot";
    const Building *b=&g->s.buildings[i];
    if(b->disabled)return to?"Enable the arrival lift":"Enable the departure lift";
    if(g->s.p.sandbox)return NULL;
    if(g->power_dirty)return "Waiting for the power grid";
    if(b->network<=0||b->network>g->network_count||!g->networks[b->network].links)
        return to?"Link the arrival lift to a depot":"Link the departure lift to a depot";
    if(!lift_linked(g,i))return to?"Power the arrival lift":"Power the departure lift";
    if(b->progress<LIFT_CHARGE)return to?"Arrival lift charging":"Departure lift charging";
    return NULL;
}
const char *lift_block(Game *g,int from,int to){
    if(!unlocked(g,T_TELEPORT))return "Research A paired fold";
    if(!lift_in_range(g,from))return "Move within 112 cells of a lift";
    if(from==to)return "Select another lift";
    if(!g->s.p.sandbox&&g->s.p.transport_cooldown)return "Drive charging";
    const char *why=blocked(g,from,false);
    if(!why)why=blocked(g,to,true);
    if(why)return why;
    const Building *dest=&g->s.buildings[to];
    if(llabs(dest->x+TILE/2)>LIMIT-8192||llabs(dest->y+TILE)>LIMIT-8192)
        return "Arrival outside survey range";
    return NULL;
}
bool lift_ride(Game *g,int from,int to){
    if(lift_block(g,from,to))return false;
    Building *bay=&g->s.buildings[to];
    // The player fits inside a machine's permeable casing. This keeps
    // arrival safe even when the next site is packed against the roof.
    warp(g,bay->x+TILE/2,bay->y+TILE);
    if(!g->s.p.sandbox){
        g->s.buildings[from].progress=bay->progress=0;
        g->s.p.transport_cooldown=30;
        g->s.bot.jet=0;
    }
    g->remote_view=false;
    notice(g,0x8ee8ff,"Orbital lift   /   Arrived at station %d",to+1);
    return true;
}
