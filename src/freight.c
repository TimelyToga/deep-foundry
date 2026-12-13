#include "freight.h"
#include "boreline.h"

// One trip at a time. A steady level-zero drill cuts once in eight ticks,
// so it can fill a complete load before the 18 second deadline.
enum { SEARCH=1024, TRIP=30, MAX_WAIT=18*TRIP };
_Static_assert(COUNT(((Game *)0)->freight_stops)>=BORE_FREIGHT,"Allow one stop per unit");
typedef struct {
    int units,packed[MAT_COUNT];
    Building *box[BORE_FREIGHT];
    Stack cargo[BORE_FREIGHT];
    bool full;
} Load;

static bool available(Game *g){
    return !g->s.p.sandbox&&unlocked(g,T_BORE)&&order_limit(g)>0;
}

bool freight_enabled(Game *g){
    return g->s.p.bore_freight&&available(g);
}

static void reset_trip(Game *g,const char *status){
    g->freight_count=g->freight_ticks=g->freight_last=g->freight_idle=g->freight_scan=0;
    g->freight_hold=status;
}

void set_freight(Game *g,bool enabled){
    if(enabled&&!available(g)){
        notice(g,0xffc373,"Research Shale auger and A moving line in campaign.");
        return;
    }
    if(!!g->s.p.bore_freight==enabled)return;
    g->s.p.bore_freight=enabled;
    reset_trip(g,NULL);
    notice(g,0x65ebe0,enabled?"Auto freight on   /   1 steam per load of up to 64":"Auto freight off");
}

const char *freight_status(Game *g){
    if(!available(g))return "Dispatch locked";
    if(!g->s.p.bore_freight)return "Freight off";
    if(!g->placed[B_ASSEMBLER])return "Need live assembler";
    if(!inventory(g,M_STEAM))return "Need 1 steam";
    return g->freight_hold?g->freight_hold:"Starting freight";
}

// A read-only physical count for the UI. In-flight belt cargo and alternate
// feeds of the same material to a shared crate do not count.
int freight_waiting(Game *g,Id item){
    if(!available(g)||(item&&!bore_item(item)))return 0;
    int n=0;
    for(int i=0;i<g->s.used;i++){
        Building *b=&g->s.buildings[i];
        if(item&&b->filter!=item)continue;
        Building *box=bore_crate(g,b);
        if(box&&bore_first_feed(g,b,box))
            n+=min_i(INT_MAX-n,stock_count(box,b->filter));
    }
    return n;
}

// Remember a working assembler, but recheck it every tick. If it goes
// offline, search only a slice of the factory for a replacement.
static bool staffed(Game *g){
    if(!g->placed[B_ASSEMBLER])return false;
    for(int j=0;j<min_i(SEARCH,g->s.used);j++){
        if(g->freight_assembler>=g->s.used)g->freight_assembler=0;
        Building *b=&g->s.buildings[g->freight_assembler];
        if(b->kind==B_ASSEMBLER&&!b->ghost&&!b->disabled&&b->status!=PAUSED&&b->fraction>0)
            return true;
        g->freight_assembler++;
    }
    return false;
}

// Rebuild the quote from live slots each tick. Only site indices are kept
// between ticks. No cargo leaves a crate until its paid trip completes.
static void visit(Game *g,Load *load,int index){
    if(index>=g->s.used)return;
    Building *b=&g->s.buildings[index],*box=bore_crate(g,b);
    if(!box)return;
    Id id=b->filter;
    int n=stock_count(box,id);
    if(!n||!bore_first_feed(g,b,box))return;
    for(int j=0;j<g->freight_count;j++)if(g->freight_stops[j]==index)return;
    n=min_i(n,free_space(g,id)-load->packed[id]);
    if(n<=0){load->full=true;return;}
    n=min_i(n,BORE_FREIGHT-load->units);
    int j=g->freight_count++;
    g->freight_stops[j]=index;
    load->box[j]=box;
    load->cargo[j]=(Stack){id,n};
    load->packed[id]+=n;
    load->units+=n;
}

void tick_freight(Game *g){
    if(!freight_enabled(g))return;
    if(!staffed(g)){reset_trip(g,"Need live assembler");return;}
    if(!inventory(g,M_STEAM)){reset_trip(g,"Need 1 steam");return;}
    Progress *p=&g->s.p;
    Load load={0};
    int old=g->freight_count;
    g->freight_count=0;
    for(int i=0;i<old&&load.units<BORE_FREIGHT;i++)visit(g,&load,g->freight_stops[i]);
    for(int j=0;j<min_i(SEARCH,g->s.used)&&load.units<BORE_FREIGHT;j++){
        if(p->freight_cursor>=g->s.used)p->freight_cursor=0;
        visit(g,&load,p->freight_cursor);
        p->freight_cursor=(p->freight_cursor+1)%g->s.used;
        if(g->freight_scan<g->s.used)g->freight_scan++;
    }
    if(!load.units){reset_trip(g,load.full?"Pack full":"Waiting for ore");return;}
    g->freight_idle=load.units==g->freight_last?g->freight_idle+1:0;
    g->freight_last=load.units;
    g->freight_ticks++;
    bool partial=load.units<BORE_FREIGHT;
    bool wait=partial&&g->freight_ticks<MAX_WAIT&&(g->freight_idle<TRIP||g->freight_scan<g->s.used);
    if(wait||g->freight_ticks<TRIP){
        g->freight_hold=partial?"Combining loads":"Shipping 64";
        return;
    }

    int moved=0;
    for(int i=0;i<g->freight_count;i++){
        Stack s=load.cargo[i];
        int n=stock_take(load.box[i],s.id,s.n);
        gain(g,s.id,n);
        if(n)effect(g,load.box[i]->x+8,load.box[i]->y+4,0,-.4f,20,0x7efed8,2);
        moved+=n;
    }
    if(moved){
        p->amount[M_STEAM]--;
        if(p->bore_shipping_steam<UINT64_MAX)p->bore_shipping_steam++;
        p->bore_shipped=UINT64_MAX-p->bore_shipped<(uint64_t)moved?UINT64_MAX:p->bore_shipped+moved;
    }
    reset_trip(g,"Load delivered");
}
