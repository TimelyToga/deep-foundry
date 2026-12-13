#include "solar.h"
#include "crown.h"
#include "dawn.h"
#include "sound.h"

static bool glass(Id id){return id==M_GLASS||id==M_HULL_GLASS;}
static bool rain(Id id){
    return id==M_WATER||id==M_ACID||id==M_BRINE||id==M_DIRTY;
}
float solar_light(const Game *g){
    float light=fmaxf(sky_daylight(g->w.tick),.0625f*g->s.p.orbital[0]);
    return light*(1+installed(g,C_SUN))*dawn_solar(g);
}
int solar_output(const Building *b,float light,int clear){
    if(b->y>64||b->disabled||b->ghost)return 0;
    return (int)(light*machines[B_SOLAR].watts*(1<<b->level)*bound(clear,0,SOLAR_STRIPS)/SOLAR_STRIPS);
}
const char *solar_condition(const Game *g,const Building *b){
    if(b->disabled||b->status==PAUSED)return "Paused";
    if(b->y>64)return "Too deep";
    if(!solar_output(b,solar_light(g),SOLAR_STRIPS))return "Night";
    if(!b->counter)return "Updating";
    return b->counter==1?"Roof blocked":b->counter>1&&b->counter<5?"Partial shade":"In sunlight";
}
SolarScan solar_scan(World *w,const Building *b){
    SolarScan scan={0};
    for(int i=0;i<SOLAR_STRIPS;i++){
        Pos x=b->x+2+i*4;
        bool sealed=false;
        for(int d=1;d<=SOLAR_DEPTH;d++){
            Id id=matter(w,x,b->y-d);
            if(d==1&&glass(id)){sealed=true;scan.covered++;}
            if(!id||mat[id].state==GAS||has(id,WINDOW))continue;
            if(sealed&&d<=1+SOLAR_FILM&&rain(id))continue;
            scan.shade[i]=id;scan.height[i]=d;
            break;
        }
        scan.clear+=!scan.shade[i];
    }
    return scan;
}
int solar_glass(World *w,const Building *b){
    int n=0;
    for(int i=0;i<TILE;i++)n+=!glass(matter(w,b->x+i,b->y-1));
    return n;
}
const char *cover_array(Game *g,Building *b,int quoted){
    if(!b||b->kind!=B_SOLAR||b->ghost)return "Select a built array.";
    if(b->y>64)return "Move the array to the surface first.";
    const Robot *bot=&g->s.bot;
    World *w=&g->w;
    if(!g->s.p.sandbox&&hypot(b->x+8-bot->x,b->y-bot->y)>reach(g))
        return "Move closer to fit the cover.";
    int n=solar_glass(w,b);
    if(!n)return "Glass cover already fitted.";
    if(n!=quoted)return "The roof changed. Check the price again.";
    if(!g->s.p.sandbox&&inventory(g,M_GLASS)<n)return "Make more glass at the kiln.";
    int depth[TILE];
    for(int i=0;i<TILE;i++){
        Pos x=b->x+i;
        depth[i]=-1;
        if(glass(matter(w,x,b->y-1)))continue;
        if(!g->s.p.sandbox&&llabs(x-(Pos)floor(bot->x))<=3&&
           b->y<=(Pos)floor(bot->y)&&b->y+14>=(Pos)floor(bot->y))
            return "Step off the array to fit the cover.";
        int d=0;
        while(d<SOLAR_FILM&&rain(matter(w,x,b->y-1-d)))d++;
        if(matter(w,x,b->y-1-d))return "Clear the roof or drain the deep liquid first.";
        depth[i]=d;
    }
    if(w->io_error)return "Cannot read the array site.";
    for(int i=0;i<TILE;i++)if(depth[i]>=0){
        Pos x=b->x+i;
        for(int d=depth[i];d>0;d--)put(w,x,b->y-1-d,read_cell(w,x,b->y-d));
        put(w,x,b->y-1,cell(M_GLASS));
    }
    if(!g->s.p.sandbox)g->s.p.amount[M_GLASS]-=n;
    b->counter=0;
    chime(g,SND_BUILD);
    return NULL;
}
