#include "workshop.h"

#define CHECK(expr) do { if(!(expr)){ \
    fprintf(stderr,"%s tick %u, line %d: %s\n",workshop_names[i],w->tick,__LINE__,#expr); \
    return false; \
} } while(0)

static void run(Game *g,int ticks){
    while(ticks--)tick_game(g,0,0,false);
}
static int count(World *w,Id m,int x,int y,int u,int v){
    int n=0;
    for(int a=x;a<=u;a++)for(int b=y;b<=v;b++){
        Cell c=read_cell(w,a,b);
        if(c.id==m&&(m!=M_LAMP||c.aux))n++;
    }
    return n;
}
static Building *at_tile(Game *g,int x,int y){
    return building_at(g,x*TILE,y*TILE);
}
static bool exercise(Game *g,int i){
    World *w=&g->w;
    workshop(g,i);
    Id brush=workshop_materials[i];
    CHECK(brush&&workshop_names[i]&&workshop_hints[i]);
    CHECK(g->s.used>0);
    for(int j=0;j<g->s.used;j++){
        Building *b=g->s.buildings+j;
        CHECK(count(w,M_FRAME,b->x,b->y,b->x+15,b->y+15)==TILE*TILE);
    }
    run(g,76);
    switch(i){
    case 0:
    case 1:{
        int x=i?-104:-120;
        CHECK(spray(g,x,-54,2,brush));
        run(g,630);
        if(!i){
            CHECK(count(w,M_DUSK,65,0,159,59)==109);
            CHECK(count(w,M_SAND,65,0,159,59)==282);
        }else{
            CHECK(count(w,M_DUSK,78,0,162,62)==165);
            CHECK(count(w,M_STARDUST,-33,17,49,62)==123);
            CHECK(!count(w,M_DUSK,-33,17,49,62));
            CHECK(!count(w,M_STARDUST,78,0,162,62));
        }
        break;
    }
    case 2:
        CHECK(!at_tile(g,4,0)->signal);
        CHECK(spray(g,-88,-37,2,brush));
        run(g,240);
        CHECK(at_tile(g,-6,-1)->signal&&at_tile(g,4,0)->signal);
        CHECK(count(w,M_LUMEN,25,16,159,61)>40);
        break;
    case 3:{
        run(g,192);
        Building *slow=at_tile(g,2,-4),*fast=at_tile(g,2,1);
        CHECK(slow->made>0&&fast->made==slow->made);
        CHECK(spray(g,3,23,0,brush));
        run(g,256);
        CHECK(fast->made>2*slow->made);
        break;
    }
    case 4:{
        Building *b=at_tile(g,4,0);
        CHECK(room_check(g,b,NULL)==0&&!b->made);
        CHECK(count(w,M_BRICK,-80,0,-53,15)>100);
        for(int y=5;y<=10;y++)for(int x=108;x<=112;x++)spray(g,x,y,2,brush);
        CHECK(room_check(g,b,NULL)==1);
        run(g,60);
        CHECK(b->made==48&&count(w,M_BRICK,80,0,107,15)>100);
        break;
    }
    case 5:{
        for(int x=68;x<94;x+=5)CHECK(spray(g,x,10,2,brush));
        int steam=0,condensed=0;
        for(int t=0;t<170;t++){
            run(g,1);
            steam+=count(w,M_STEAM,64,-47,95,-15);
            condensed+=count(w,M_WATER,64,-47,95,-15);
        }
        CHECK(steam&&condensed);
        break;
    }
    case 6:{
        Building *b=at_tile(g,2,-2);
        Building *crate=at_tile(g,8,-2);
        CHECK(b->made);
        /* Try again after the original seam would have run dry. */
        for(int pass=0;pass<2;pass++){
            if(pass)run(g,900);
            CHECK(b->status==WORKING);
            CHECK(spray(g,-55,-24,2,brush));
            run(g,90);
            uint64_t made=b->made;
            run(g,70);
            CHECK(b->status==PAUSED&&b->made==made);
            int stored=stock_count(crate,M_CU_ORE);
            CHECK(dig(g,-55,-24,2));
            run(g,95);
            CHECK(b->made>made&&stock_count(crate,M_CU_ORE)>stored);
        }
        break;
    }
    case 7:{
        Building *magnet=at_tile(g,-1,-1);
        int iron=80;
        for(int pass=0;pass<2;pass++){
            /* One default tap, then a full brush after the sand clears. */
            CHECK(spray(g,8,-49,pass?8:2,brush));
            iron+=pass?197:13;
            run(g,500);
            CHECK(magnet->made==(uint64_t)iron);
            CHECK(count(w,M_FE_DUST,-159,16,-76,60)==iron);
            CHECK(count(w,M_SAND,76,32,159,60)==360);
            CHECK(!count(w,M_SAND,-159,16,-76,60));
            CHECK(!count(w,M_FE_DUST,76,32,159,60));
        }
        break;
    }
    case 8:
        CHECK(spray(g,-104,-41,2,brush));
        run(g,380);
        CHECK(g->s.p.folded==197);
        CHECK(count(w,M_SAND,70,16,138,50)==13);
        break;
    case 9:
        run(g,120);
        CHECK(count(w,M_LAMP,-65,-65,-1,65)>400);
        CHECK(!count(w,M_LAMP,1,-65,65,65));
        for(int x=124;x<139;x++)CHECK(spray(g,x,8,0,brush));
        run(g,200);
        CHECK(count(w,M_LAMP,1,-65,65,65)>400);
        break;
    }
    return true;
}
int test_workshop(void){
    Game *g=calloc(1,sizeof(*g));
    if(!g)return 1;
    int failed=0;
    for(int i=0;i<WORKSHOP_COUNT;i++){
        game_init(g,2177,EMPTY,true);
        g->silent=true;
        failed+=!exercise(g,i);
        game_free(g);
    }
    free(g);
    return failed!=0;
}
