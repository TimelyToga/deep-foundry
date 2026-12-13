#include "outpost.h"
#include "dawn.h"
#include "drones.h"
#include "solar.h"
#include "sound.h"

// Keep the robot's arrival point clear. Dawn worlds also need room
// for the experiment east of the pad. Both layouts use the same parts.
typedef struct { int kind, belt, land, level; Id filter; } Module;
static const Module solar[] = {
    {B_DEPOT,-2,-4,3}, {B_SOLAR,-5,-11,3}, {B_SOLAR,-4,-10,3}, {B_SOLAR,-3,-9,3},
    {B_SOLAR,1,-8,3}, {B_SOLAR,2,-7,3}, {B_SOLAR,3,-6,3}, {B_SOLAR,4,-5,3}
};
static const Module stellar[] = {
    {B_DEPOT,-2,-4,3}, {B_SOLAR,-3,-7,0}, {B_SUPPLY,1,-6,0,M_DEUTERIUM}, {B_FUSION,2,-5,2}
};
static Point module_site(Point origin,Module m,bool land){
    return (Point){origin.x+TILE*(land?m.land:m.belt),origin.y-TILE};
}
static void pin_name(char name[24],DropPad pad){
    snprintf(name,24,"%s %lld",asteroids[pad.site].name,(long long)pad.sector);
}
// Existing public mine names are shared with the Starport. Custom names,
// changed radii, player waypoints and working crews are never reassigned.
static bool idle_pin(const Game *g,int k){
    const Progress *p=&g->s.p;
    Mark m=g->s.marks[k];
    if(!m.active||p->wings[k].drones||p->mark_radius[k]!=512)return false;
    if((p->guide_marks&(1<<k))&&!strncmp(p->mark_name[k],"Guide  ",7))return true;
    Pos sector;
    int site=belt_at(g->w.seed,m.x,m.y,&sector);
    if(site<0)return false;
    Point q=belt_site(g->w.seed,site,sector);
    char name[24];
    pin_name(name,(DropPad){.site=site,.sector=sector});
    return m.x==q.x&&m.y==q.y&&!strcmp(name,p->mark_name[k]);
}
static void plan_pins(const Game *g,DropPlan *out){
    unsigned used=0;
    // First keep every exact match, including matches late in the order.
    for(int i=0;i<out->order.count;i++){
        DropPad *pad=&out->pads[i];
        if(pad->blocked)continue;
        Point q=belt_site(g->w.seed,pad->site,pad->sector);
        for(int k=0;k<MAX_MARKS;k++){
            Mark m=g->s.marks[k];
            if(!m.active||m.x!=q.x||m.y!=q.y)continue;
            if(!idle_pin(g,k))pad->blocked="Waypoint in use. Turn off mine pins or select another sector.";
            else{pad->mark=k;used|=1u<<k;}
            break;
        }
    }
    // Empty slots come before any movable mark. Reusing a mark needs a
    // second review and does not dismantle the old depot.
    int slots[MAX_MARKS],n=0;
    for(int k=0;k<MAX_MARKS;k++)if(!g->s.marks[k].active)slots[n++]=k;
    for(int k=0;k<MAX_MARKS;k++)if(!(used&(1u<<k))&&idle_pin(g,k)){
        out->reusable++;
        if(out->order.reuse)slots[n++]=k;
    }
    int j=0;
    for(int i=0;i<out->order.count;i++){
        DropPad *pad=&out->pads[i];
        if(pad->blocked||pad->mark>=0)continue;
        if(j==n){
            out->missing++;
            pad->blocked="No spare waypoint. Free a pin in Survey or turn off mine pins.";
            continue;
        }
        pad->mark=slots[j++];
        pad->previous=g->s.marks[pad->mark];
        if(pad->previous.active)out->moving++;
    }
}
static bool powered_origin(Game *g){
    if(!g->placed[B_DEPOT]||g->power_dirty)return false;
    for(int i=0;i<g->s.used;i++){
        Building *b=&g->s.buildings[i];
        if(b->kind==B_DEPOT&&depot_powered(g,b))return true;
    }
    return false;
}
static const char *clearance(Game *g,DropOrder o){
    Progress *p=&g->s.p;
    if(p->sandbox||!p->won||g->w.terrain!=PLANET||!belt_unlocked(g)||!installed(g,C_YARD))
        return "Complete the Penumbra section of the Crown.";
    if(rank_of(g)<7||!p->tech[T_GRAVITY]||!p->tech[T_DRONES]||!p->tech[T_NETWORK]||!p->tech[T_FOLD])
        return "Research fold gates, gravity and remote construction.";
    if(o.land){
        if(!dawn_open(g,o.site))return "Commission the matching ship first.";
        if(o.count!=1||o.second!=-1||o.mark||o.reuse||o.first!=p->dawn.system)
            return "Choose one world in the current system.";
        return NULL;
    }
    if(o.count<1||o.count>MAX_MARKS||o.site<0||o.site>=BELT_COUNT||
       o.second< -1||o.second>=BELT_COUNT||o.second==o.site||
       o.stride< -32||o.stride>32||!o.stride||
       o.first< -BELT_SECTORS||o.first>BELT_SECTORS)
        return "Select a mine and a valid sector range.";
    return NULL;
}

static void module_parts(int cost[ITEM_COUNT],Module m,int count){
    const Machine *type=&machines[m.kind];
    for(int j=0;j<COUNT(type->cost);j++){
        Stack s=type->cost[j];
        if(s.id)cost[s.id]+=s.n*count;
    }
    cost[P_PLATE]+=m.level*(m.level+1)*count;
}
void solar_outpost_parts(int cost[ITEM_COUNT]){
    memset(cost,0,sizeof(int)*ITEM_COUNT);
    for(int i=0;i<COUNT(solar);i++)module_parts(cost,solar[i],1);
    cost[P_DRONE]++;
}

void drop_plan(Game *g,DropOrder o,DropPlan *out){
    *out=(DropPlan){.order=o,.blocked=clearance(g,o)};
    if(out->blocked)return;
    const Module *layout=o.fusion?stellar:solar;
    int count=o.fusion?COUNT(stellar):COUNT(solar);
    out->packs=2*o.count;
    out->drones=o.count;
    out->cooldown=60*o.count;
    float night=g->s.p.orbital[0]*(1+installed(g,C_SUN))*dawn_solar(g)/16;
    for(int i=0;i<count;i++){
        Module m=layout[i];
        const Machine *type=&machines[m.kind];
        if(!unlocked(g,type->tech)){out->blocked="Research the machines for this layout.";return;}
        Building b={.kind=m.kind,.level=m.level};
        out->demand+=watts_used(&b);
        if(m.kind==B_SOLAR)out->supply+=solar_output(&b,night,SOLAR_STRIPS);
        else if(m.kind==B_FUSION)out->supply+=type->watts*(1<<m.level);
        module_parts(out->cost,m,o.count);
    }
    out->machines=count*o.count;
    for(int i=0;i<o.count;i++){
        DropPad *pad=&out->pads[i];
        pad->mark=-1;
        pad->site=o.second>=0&&i%2?o.second:o.site;
        pad->sector=o.first+(i/(o.second>=0?2:1))*o.stride;
        if(pad->sector< -BELT_SECTORS||pad->sector>BELT_SECTORS){
            pad->blocked="A landing is outside survey range.";
        }else{
            pad->origin=o.land?land_site(g->w.seed,pad->site,pad->sector):belt_site(g->w.seed,pad->site,pad->sector);
            for(int j=0;!pad->blocked&&j<count;j++){
                Module m=layout[j];
                Point q=module_site(pad->origin,m,o.land);
                bool cut=false;
                const char *why=check_plan_site(g,m.kind,q.x,q.y,false,&cut);
                if(why)pad->blocked=o.land?"Clear the building site west of the landing pad.":"Landing site occupied. Choose a clear sector.";
            }
        }
    }
    if(o.mark)plan_pins(g,out);
    for(int i=0;i<o.count;i++)if(out->pads[i].blocked){out->blocked=out->pads[i].blocked;return;}
    int room=MAX_BUILDINGS-g->s.used;
    for(int i=g->free_hint;i<g->s.used&&room<out->machines;i++)room+=!g->s.buildings[i].kind;
    if(g->w.io_error)out->blocked="Could not load the landing site.";
    else if(room<out->machines)out->blocked="Machine limit reached.";
    else if(g->s.p.transport_cooldown)out->blocked="Wait for the fold drive to recharge.";
    else if(!powered_origin(g))out->blocked=g->power_dirty?"Resume to update depot power.":"Connect a depot to a working power grid.";
    else if(automation_stock(g,P_BATTERY)<out->packs)out->blocked="Need two spare packs per outpost above your reserve.";
    else if(inventory(g,P_DRONE)<out->drones)out->blocked="Need a survey drone for each delivery.";
}

const char *send_drop(Game *g,const DropPlan *review){
    if(!review||review->blocked)return "Review the outposts before sending.";
    DropOrder o=review->order;
    DropPlan q;drop_plan(g,o,&q);
    if(q.blocked)return q.blocked;
    const char *stale="The outpost order changed. Review it again.";
    if(q.drones!=review->drones||q.packs!=review->packs||q.machines!=review->machines||
       q.cooldown!=review->cooldown||q.supply!=review->supply||memcmp(q.cost,review->cost,sizeof q.cost))return stale;
    for(int i=0;i<o.count;i++){
        const DropPad *a=&q.pads[i],*b=&review->pads[i];
        if(a->mark!=b->mark||a->site!=b->site||a->sector!=b->sector||
           a->origin.x!=b->origin.x||a->origin.y!=b->origin.y||
           a->previous.active!=b->previous.active||a->previous.x!=b->previous.x||a->previous.y!=b->previous.y)return stale;
    }

    const Module *layout=o.fusion?stellar:solar;
    int count=o.fusion?COUNT(stellar):COUNT(solar);
    Building *queued[MAX_MARKS*COUNT(solar)];
    int n=0;
    for(int i=0;i<o.count;i++){
        DropPad pad=q.pads[i];
        for(int j=0;j<count;j++){
            Module m=layout[j];
            Point p=module_site(pad.origin,m,o.land);
            Building *b=queue_plan_site(g,m.kind,p.x,p.y,0,m.level,false);
            if(!b){
                while(n)remove_building(g,queued[--n]);
                return "Could not reserve all landing sites.";
            }
            b->filter=m.filter;
            queued[n++]=b;
        }
    }
    Progress *p=&g->s.p;
    p->amount[P_BATTERY]-=q.packs;
    p->amount[P_DRONE]-=q.drones;
    p->transport_cooldown=q.cooldown;
    for(int i=0;i<o.count;i++){
        DropPad pad=q.pads[i];
        int k=pad.mark;
        if(k<0)continue;
        if(g->s.marks[k].active&&!pad.previous.active){
            if(p->guide_marks&(1<<k))pin_name(p->mark_name[k],pad);
            continue;
        }
        Point site=belt_site(g->w.seed,pad.site,pad.sector);
        g->s.marks[k]=(Mark){site.x,site.y,true};
        p->mark_radius[k]=512;p->guide_marks|=1<<k;
        pin_name(p->mark_name[k],pad);
    }
    chime(g,SND_WARP);
    notice(g,0x82e4d5,"Sent %d outpost%s   /   %d plans   /   U for supplies",o.count,o.count==1?"":"s",n);
    return NULL;
}
