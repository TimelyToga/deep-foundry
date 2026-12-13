#include "landmark.h"

#define CHECK(expr) do { if(!(expr)){ \
    fprintf(stderr,"Landmark test failed at line %d: %s\n",__LINE__,#expr);return 1; \
} } while(0)

// Remove both western trees. The eastern trunk and its amber stripe are
// outside the old radius. Walking there must not make the target disappear.
static int trees(Game *g){
    game_init(g,2177,PLANET,false);
    World *w=&g->w;
    Point mark,q;
    CHECK(guide_source(M_WOOD,&mark));
    CHECK(drill_site(g,M_WOOD,mark,&q)&&q.x==mark.x&&q.y==mark.y);
    CHECK(!w->total);
    CHECK(matter(w,mark.x,mark.y)==M_WOOD);
    rect_cells(w,-192,-128,192,192,M_AIR);
    CHECK(!drill_site(g,M_WOOD,mark,&q));
    world_area(w,192,-64,64,128);
    CHECK(drill_site(g,M_WOOD,mark,&q)&&q.x>=192&&matter(w,q.x,q.y)==M_WOOD);
    CHECK(guide_source(M_RESIN_WOOD,&mark));
    CHECK(drill_site(g,M_RESIN_WOOD,mark,&q)&&q.x>=192&&matter(w,q.x,q.y)==M_RESIN_WOOD);

    // Simulate an old landing site with only one root remaining.
    world_area(w,-384,-320,768,640);
    for(Chunk *c=w->head;c;c=c->next)
        for(int i=0;i<AREA;i++)if(c->c[i].id==M_WOOD)c->c[i]=cell(M_AIR);
    put(w,231,2,cell(M_WOOD));
    g->s.bot.x=123;g->s.bot.y=-133;
    CHECK(guide_source(M_WOOD,&mark));
    CHECK(drill_site(g,M_WOOD,mark,&q)&&q.x==231&&q.y==2);
    int before=inventory(g,M_WOOD);
    CHECK(dig(g,q.x,q.y,0)==1&&inventory(g,M_WOOD)==before+1);
    CHECK(!drill_site(g,M_WOOD,mark,&q));
    game_free(g);
    return 0;
}

static int deposits(Game *g){
    game_init(g,2177,EMPTY,false);
    World *w=&g->w;
    const Id items[]={M_SOIL,M_STONE,M_CLAY,M_CU_ORE,M_SN_ORE,M_COAL,
                      M_QUARTZ,M_LIME_ROCK,M_WATER,M_SAND,M_GRAVEL,M_FE_ORE};
    g->s.p.tier=1;
    Point mark,q;
    for(int i=0;i<COUNT(items);i++){
        Id id=items[i],raw=id==M_COAL?M_COAL_SEAM:id;
        CHECK(guide_source(id,&mark));
        Point other={mark.x-310,mark.y+7};
        put(w,mark.x,mark.y,cell(raw));
        put(w,other.x,other.y,cell(raw));
        CHECK(drill_site(g,id,mark,&q)&&q.x==mark.x&&q.y==mark.y);
        put(w,mark.x,mark.y,cell(M_AIR));
        // A supply row can point at an automated crew's distant region.
        // Confirm a hand target without visiting that region.
        World snapshot=*w;
        CHECK(drill_site(g,id,(Point){9981,8123},&q)&&q.x==other.x&&q.y==other.y);
        CHECK(!memcmp(&snapshot,w,sizeof snapshot));
        CHECK(dig(g,q.x,q.y,0)==1&&inventory(g,id)==1);
        CHECK(!drill_site(g,id,mark,&q));
    }
    // Looking up an edited but evicted page must not load the page.
    w->frame++;
    put(w,1234,5678,cell(M_STONE));
    world_trim(w,1);
    const Chunk *evicted=world_probe(w,div_floor(mark.x,CH),div_floor(mark.y,CH));
    CHECK(evicted&&!evicted->c);
    CHECK(!drill_site(g,M_FE_ORE,mark,&q)&&!evicted->c&&w->resident==1&&!w->io_error);
    game_free(g);
    return 0;
}

int test_landmark(void){
    Game *g=calloc(1,sizeof(*g));
    CHECK(g);
    CHECK(!trees(g));
    CHECK(!deposits(g));
    free(g);
    return 0;
}
