#include "labs.h"

#define CHECK(expr) do { if(!(expr)){ \
    fprintf(stderr,"%s at tick %u, line %d: %s\n",lab_names[index],w->tick,__LINE__,#expr); \
    return false; \
} } while(0)

static int run(World *w,int ticks){
    int flashes=0;
    for(int i=0;i<ticks;i++){
        tick_clock(w);
        sim_tick(w,0,0,300,200);
        flashes+=w->burst_count;
    }
    return flashes;
}

static int count(World *w,Id id,int x0,int y0,int x1,int y1){
    int n=0;
    for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
        Cell c=read_cell(w,x,y);
        if(c.id==id && (id!=M_LAMP||c.aux))n++;
    }
    return n;
}

/* Exercise the same pours and edits suggested by the lab prompts. */
static bool check_scene(Game *g,int index){
    World *w=&g->w;
    lab(g,index);
    CHECK(g->s.used==0);
    Id id=lab_materials[index];
    int flashes=run(w,120);
    switch(index){
    case 0:
        CHECK(count(w,M_CRYSTAL,-96,-25,-35,16)>10);
        CHECK(count(w,M_AMETHYST,35,-25,96,16)>10);
        for(int s=-1;s<=1;s+=2)line_cells(w,s*96-30,30,s*96+30,30,1,id);
        run(w,60);
        CHECK(count(w,M_CRYSTAL,-146,36,-46,60)>100);
        CHECK(count(w,M_AMETHYST,46,36,146,60)>100);
        break;
    case 1:
        CHECK(count(w,M_LAMP,83,-33,151,33)>100);
        line_cells(w,-26,-23,-26,23,2,id);
        run(w,170);
        CHECK(!count(w,M_LAMP,-165,-80,165,80));
        line_cells(w,-26,-23,-26,23,2,M_AIR);
        run(w,150);
        CHECK(count(w,M_LAMP,83,-33,151,33)>100);
        CHECK(count(w,M_LAMP,85,-80,165,-44)>0);
        CHECK(count(w,M_LAMP,-165,44,-85,80)>0);
        break;
    case 2:
        CHECK(count(w,M_CU_MELT,-121,21,-43,58)>10);
        CHECK(count(w,M_CU,43,21,121,58)>5);
        CHECK(!count(w,M_STEAM,-125,0,-40,58));
        rect_cells(w,-108,16,53,8,id);
        run(w,32);
        CHECK(count(w,M_STEAM,-125,0,-40,58)>5);
        break;
    case 3:{
        int strands=count(w,M_KELP,-157,6,157,64);
        line_cells(w,-130,-3,130,-3,1,id);
        run(w,80);
        CHECK(count(w,M_CORAL,-150,-6,150,10)>50);
        CHECK(count(w,M_KELP,-157,6,157,64)>strands);
        break;
    }
    case 4:
        for(int s=-1;s<=1;s+=2)rect_cells(w,s*131-20,0,41,10,id);
        run(w,60);
        CHECK(count(w,M_STEAM,-172,-82,-70,64)>40);
        CHECK(count(w,M_ICE,70,10,172,64)>40);
        CHECK(count(w,M_WATER,-24,-68,24,-49)>0);
        break;
    case 5:
        for(int i=-1;i<=1;i++)rect_cells(w,i*114-7,-26,15,12,id);
        run(w,55);
        CHECK(count(w,M_FERRO,-130,-9,-98,22)>0);
        CHECK(count(w,id,-14,-15,14,6)>30);
        CHECK(count(w,id,104,0,124,15)<10);
        CHECK(count(w,id,61,35,167,65)>100);
        break;
    case 6:
        for(int s=-1;s<=1;s+=2)rect_cells(w,s*85-7,-47,15,23,id);
        run(w,50);
        CHECK(count(w,id,-144,-39,-26,-1)>450);
        CHECK(count(w,id,26,1,144,62)>450);
        CHECK(count(w,M_WATER,-144,1,-26,62)>100);
        CHECK(count(w,M_WATER,26,-39,144,-1)>100);
        break;
    case 7:
        CHECK(flashes>0);
        CHECK(count(w,id,-164,-54,-100,-6)>500);
        line_cells(w,-139,-7,-125,-7,2,M_AIR);
        run(w,130);
        CHECK(count(w,id,-164,-54,-100,-6)<300);
        CHECK(count(w,id,100,-54,164,-6)>500);
        break;
    }
    return true;
}

int test_labs(void){
    Game *g=calloc(1,sizeof(*g));
    if(!g)return 1;
    g->s.p.sandbox=true;
    for(int i=0;i<COUNT(lab_names);i++){
        world_init(&g->w,42,EMPTY);
        bool ok=check_scene(g,i);
        world_free(&g->w);
        if(!ok){free(g);return 1;}
    }
    free(g);
    return 0;
}
