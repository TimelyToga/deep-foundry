#include "labs.h"

#define CHECK(expr) do { if(!(expr)){ \
    fprintf(stderr,"%s tick %u, line %d: %s\n",loom_names[i],w->tick,__LINE__,#expr); \
    return false; \
} } while(0)

static void run(Game *g,int n){
    while(n--)tick_game(g,0,0,false);
}
static int count(World *w,Id id,int x,int y,int u,int v){
    int n=0;
    for(int b=y;b<=v;b++)for(int a=x;a<=u;a++)n+=matter(w,a,b)==id;
    return n;
}
static bool exercise(Game *g,int i){
    World *w=&g->w;
    lab(g,37+i);
    Id brush=lab_brush(37+i);
    CHECK(brush&&brush==loom_materials[i]);
    CHECK(!strcmp(lab_title(37+i),loom_names[i])&&!strcmp(lab_note(37+i),loom_hints[i]));
    run(g,76);
    switch(i){
    case 0:{
        for(int j=-4;j<=4;j++)CHECK(!read_cell(w,j*7,-6).age);
        CHECK(spray(g,0,-24,0,brush));
        run(g,320);
        int grains=0;
        for(int j=-4;j<=4;j++){
            for(int k=-1;k<=1;k++){
                Cell nozzle=read_cell(w,80*k+j*7,-6);
                CHECK(nozzle.id==M_COPY&&circuit_setting(nozzle)==LOOM_PULSE);
                CHECK(nozzle.age>=16);
                if(!k)grains+=nozzle.age;
            }
        }
        CHECK(count(w,M_DUSK,-39,-5,39,58)==grains);
        CHECK(count(w,M_STARDUST,-39,-5,39,58)==0);
        break;
    }
    case 1:{
        CHECK(read_cell(w,-110,-40).age&&read_cell(w,110,-40).age);
        CHECK(!read_cell(w,0,-54).age);
        CHECK(spray(g,1,-61,0,brush));
        run(g,320);
        Cell loom=read_cell(w,0,-54);
        CHECK(circuit_setting(loom)==LOOM_PAIR&&loom.age>=16);
        CHECK(matter(w,0,-62)==M_STASIS);
        CHECK(matter(w,-2,-61)==M_SAND&&matter(w,-1,-61)==M_DUSK);
        CHECK(matter(w,1,-61)==M_LUMEN&&matter(w,2,-61)==M_PHOTON_GEL);
        CHECK(count(w,M_LUMEN,-48,-54,48,54)==loom.age);
        CHECK(count(w,M_PHOTON_GEL,-48,-54,48,54)==loom.age);
        break;
    }
    case 2:{
        CHECK(read_cell(w,-85,0).age&&!read_cell(w,85,0).age);
        CHECK(!read_cell(w,55,0).aux);
        CHECK(spray(g,59,-46,2,brush));
        bool lit=false,steam=false;
        for(int t=0;t<128;t++){
            run(g,1);
            lit|=read_cell(w,55,0).aux!=0;
            steam|=matter(w,86,-2)==M_STEAM;
        }
        CHECK(lit&&steam);
        run(g,300);
        Cell loom=read_cell(w,85,0);
        CHECK(circuit_setting(loom)==LOOM_REACT&&loom.age==13);
        CHECK(count(w,M_SALT,25,34,116,58)==13);
        CHECK(!count(w,M_ACID,30,-62,84,0)&&!read_cell(w,55,0).aux);
        CHECK(read_cell(w,-85,0).age>=26);
        break;
    }
    }
    return true;
}
int test_loom_labs(void){
    Game *g=calloc(1,sizeof(*g));
    if(!g)return 1;
    int failed=0;
    for(int i=0;i<3;i++){
        game_init(g,2177,EMPTY,true);
        g->silent=true;
        failed+=!exercise(g,i);
        game_free(g);
    }
    free(g);
    return failed!=0;
}
