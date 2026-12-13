#include "annex.h"
#include "circuit.h"

#define CHECK(expression) do { if(!(expression)){ \
    fprintf(stderr,"%s at tick %u, line %d: %s\n",annex_names[n],w->tick,__LINE__,#expression); \
    return false; \
} } while(0)

static void run(World *w,int ticks){
    for(int i=0;i<ticks;i++){
        tick_clock(w);
        sim_tick(w,0,0,300,200);
    }
}

static int count(World *w,Id id,int x,int y,int end_x,int end_y){
    int total=0;
    for(int v=y;v<=end_y;v++)for(int u=x;u<=end_x;u++){
        Cell c=read_cell(w,u,v);
        if(c.id==id&&(id!=M_LAMP||c.aux))total++;
    }
    return total;
}

/* Use the initial brush on the live exhibit and look for the response
 * downstream, after enough time for the previous signals to disappear. */
static bool exhibit(Game *g,int n){
    World *w=&g->w;
    annex(g,n);
    Id brush=annex_materials[n];
    CHECK(g->s.used==0);
    run(w,112);
    switch(n){
    case 0:
        CHECK(!count(w,M_LAMP,20,37,157,41));
        line_cells(w,-12,39,12,39,0,brush);
        run(w,177);
        CHECK(count(w,M_LAMP,20,37,157,41)>30);
        break;
    case 1:{
        int pulses[3]={0};
        for(int k=0;k<128;k++){
            run(w,1);
            for(int i=0;i<3;i++)pulses[i]+=read_cell(w,i*67,-10-15*i).aux==12;
        }
        CHECK(pulses[0]==8&&pulses[1]==4&&pulses[2]==2);
        put(w,134,-9,cell(brush));
        run(w,48);
        int fast=0;
        for(int k=0;k<64;k++){run(w,1);fast+=read_cell(w,135,-9).aux==12;}
        CHECK(fast==4);
        break;
    }
    case 2:{
        line_cells(w,150,-48,172,-48,0,brush);
        run(w,125);
        int hits=0;
        for(int k=0;k<48;k++){run(w,1);hits+=read_cell(w,171,-48).aux==12;}
        CHECK(hits==1);
        break;
    }
    case 3:
        CHECK(count(w,M_LAMP,46,-76,115,-15)>100);
        CHECK(!count(w,M_LAMP,46,15,115,76));
        line_cells(w,0,-13,0,13,2,brush);
        run(w,145);
        CHECK(!count(w,M_LAMP,46,-76,115,76));
        line_cells(w,0,-13,0,13,2,M_AIR);
        put(w,80,0,circuit_rotate(read_cell(w,80,0),1));
        run(w,130);
        CHECK(count(w,M_LAMP,46,15,115,76)>100);
        CHECK(!count(w,M_LAMP,46,-76,115,-15));
        break;
    case 4:
        CHECK(count(w,M_LAMP,15,-70,43,45)>100);
        CHECK(!count(w,M_LAMP,120,-70,160,45));
        rect_cells(w,74,-26,9,10,brush);
        run(w,100);
        rect_cells(w,68,-28,19,15,M_AIR);
        run(w,144);
        CHECK(count(w,M_LAMP,120,-70,160,45)>100);
        rect_cells(w,103,-25,11,8,M_WATER);
        rect_cells(w,-6,-25,11,8,M_WATER);
        run(w,144);
        CHECK(!count(w,M_LAMP,120,-70,160,45));
        CHECK(!count(w,M_LAMP,15,-70,43,45));
        rect_cells(w,-9,-28,19,15,M_AIR);
        run(w,120);
        CHECK(count(w,M_LAMP,15,-70,43,45)>100);
        break;
    case 5:
        run(w,250);
        CHECK(count(w,M_LAMP,106,-53,160,53)>0);
        line_cells(w,-132,-60,-132,60,2,brush);
        run(w,330);
        CHECK(!count(w,M_LAMP,106,-53,160,53));
        CHECK(count(w,M_LAMP,-110,54,110,74)>0);
        break;
    case 6:
        rect_cells(w,-25,-54,51,14,brush);
        run(w,66);
        CHECK(count(w,brush,-26,-61,26,-41)<680);
        CHECK(count(w,brush,28,-58,60,-33)>0);
        break;
    case 7:{
        int mist=count(w,M_MIST,-58,-45,58,45);
        CHECK(count(w,M_ANTIFLUID,-42,-39,42,39)>10);
        rect_cells(w,-45,-27,91,5,brush);
        run(w,10);
        CHECK(count(w,M_MIST,-58,-45,58,45)>mist);
        break;
    }
    case 8:
        CHECK(count(w,M_LUMEN,40,-45,158,50)>4000);
        CHECK(!count(w,M_LUMEN,-180,55,180,120));
        CHECK(count(w,M_BEAM,-164,-44,46,44)>10);
        rect_cells(w,85,-36,26,7,brush);
        run(w,40);
        CHECK(count(w,M_STASIS,48,-32,156,48)>0);
        break;
    case 9:{
        int stone=count(w,M_OBSIDIAN,-44,-15,44,40);
        CHECK(count(w,M_LAVA,-44,-15,44,40)>2000);
        rect_cells(w,-20,-39,41,17,brush);
        run(w,17);
        CHECK(count(w,M_OBSIDIAN,-44,-15,44,40)>stone+10);
        CHECK(count(w,M_STEAM,-53,-70,53,0)>100);
        break;
    }
    }
    return true;
}

int test_annex(void){
    Game *g=calloc(1,sizeof(*g));
    if(!g)return 1;
    g->s.p.sandbox=true;
    for(int i=0;i<ANNEX_COUNT;i++){
        world_init(&g->w,42,EMPTY);
        g->w.creative=true;
        bool ok=exhibit(g,i);
        world_free(&g->w);
        if(!ok){free(g);return 1;}
    }
    free(g);
    return 0;
}
