#include "labs.h"

#define CHECK(expr) do { if(!(expr)){ \
    fprintf(stderr,"%s tick %u line %d: %s\n",p->name,g->w.tick,__LINE__,#expr); \
    for(int k=0;k<g->s.used;k++){Building *b=g->s.buildings+k; \
        fprintf(stderr,"  %s (%lld,%lld) %s made %llu",machines[b->kind].name,(long long)b->x,(long long)b->y, \
                status_name[b->status],(unsigned long long)b->made); \
        for(int j=0;j<STOCK;j++)if(b->slots[j].id)fprintf(stderr," %dx%s",b->slots[j].n,name_of(b->slots[j].id)); \
        fputc('\n',stderr);}return false; \
} } while(0)

static bool trial(Game *g,int n,uint32_t seed,int delay){
    const ProcessLab *p=processes+n;
    int index=FIRST_PROCESS+n;
    game_init(g,seed,lab_terrain(index),true);
    g->s.p.scenario=index;
    g->silent=true;
    lab(g,index);
    CHECK(g->s.used==p->count-(n==ASH_LIGHT));
    CHECK(!strcmp(lab_title(index),p->name)&&!strcmp(lab_note(index),p->task)&&lab_brush(index)==p->brush);
    for(int i=0;i<p->count;i++){
        const ProcessSite *s=p->sites+i;
        if(s->product)CHECK(process_recipe(s)>=0);
        if(n==ASH_LIGHT&&i==1)continue;
        Pos x=(p->x+s->x)*TILE,y=(p->y+s->y)*TILE;
        Building *b=building_at(g,x,y);
        CHECK(b&&b->kind==s->kind&&!b->ghost&&!accepts_orders(b));
        for(int r=0;r<TILE;r++)for(int j=0;j<TILE;j++)CHECK(matter(&g->w,x+j,y+r)==M_FRAME);
    }
    for(int i=0;i<delay;i++)tick_game(g,0,0,false);
    CHECK(!process_output(g,n));
    int start=g->w.tick;
    switch(n){
    case ASH_LIGHT:CHECK(place(g,B_BELT,-32,16,0,false));break;
    case AMBER_SPILL:
        for(int x=-39;x<=-3;x+=4)CHECK(spray(g,x,1,2,lab_brush(index)));
        break;
    case CORAL_NURSERY:
        CHECK(spray(g,24,-24,2,lab_brush(index)));
        break;
    case WET_LOGIC:{
        Building *b=building_at(g,32,16);
        CHECK(b&&b->kind==B_ASSEMBLER&&recipes[b->recipe].in[0].id==P_WAFER);
        CHECK(!station_set(g,b,process_recipe(&p->sites[6]),false));
        break;
    }
    case LIVING_MEMORY:{
        Building *b=first_machine(g,B_FUSION);
        CHECK(b&&station_accepts(g,b,M_DEUTERIUM)&&stock_add(b,M_DEUTERIUM,1)==1);
        break;
    }
    }
    for(int i=0;i<1200&&process_output(g,n)<p->goal;i++)tick_game(g,0,0,false);
    CHECK(process_output(g,n)>=p->goal);
    CHECK(!g->s.job_count&&!g->s.p.shipments);
    if(n==AMBER_SPILL)CHECK(g->s.p.harvested[M_PHOTON_GEL]>=48);
    if(n==CORAL_NURSERY)CHECK(g->s.p.harvested[M_PLANKTON]>=12&&g->s.p.harvested[M_SALT]>=12);
    if(n==LIVING_MEMORY)CHECK(g->s.p.line_made[M_HIVE]>=4);
    printf("%s seed %u, %d ticks idle, %d %s delivered after %u ticks.\n",
           p->name,seed,delay,process_output(g,n),name_of(p->product),g->w.tick-start);
    return true;
}
int test_process_labs(void){
    Game *g=calloc(1,sizeof *g);
    if(!g)return 1;
    bool ok=true;
    for(int i=0;i<2;i++)for(int n=0;n<PROCESS_COUNT;n++){
        ok=trial(g,n,i?771:2177,i?550:75)&&ok;
        game_free(g);
    }
    free(g);
    return !ok;
}
