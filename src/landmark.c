#include "landmark.h"

bool guide_source(Id id, Point *site) {
    if (id == M_SOIL) { *site = (Point){38, 3}; return true; }
    if (id == M_STONE) { *site = (Point){22, 58}; return true; }
    if (id == M_DEEPSTONE || id == M_CORESTONE || id == M_RIFTSTONE) {
        *site = (Point){0, depths[mat[id].hardness] + 122};
        return true;
    }
    return terrain_source(id, site);
}

// Keep a bounded list of nearby resident chunks. Skip the rest once even
// their nearest edge would be farther than the best surviving cell.
typedef struct {
    const Chunk *chunk;
    double distance;
} Candidate;

static double distance2(double dx,double dy){
    return dx*dx+dy*dy;
}

static bool closest(const Game *g,Id item,Point origin,Point *site){
    enum { MAX_HEADERS=1024, MAX_PAGES=96 };
    Candidate pages[MAX_PAGES];
    int n=0,seen=0;
    // Finish the original seam first. Outside it, prefer a site near the
    // robot so that exploring along the surface can reveal the next tree.
    bool wood=item==M_WOOD||item==M_RESIN_WOOD;
    double bx=g->s.bot.x,by=g->s.bot.y-8;
    for(const Chunk *c=g->w.head;c&&seen<MAX_HEADERS;c=c->next,seen++){
        Pos x=c->x*CH,y=c->y*CH;
        // Include treetops and floating islands, skip deep rock while
        // looking for timber. Keep the player's immediate area either way.
        if((wood ? y>=CH||y< -4*CH : llabs(y-origin.y)>4*CH)&&fabs(y-by)>CH)continue;
        double d=distance2(clamp(origin.x,x,x+CH-1)-origin.x,clamp(origin.y,y,y+CH-1)-origin.y);
        d=fmin(d,CH*CH+distance2(clamp(bx,x,x+CH-1)-bx,clamp(by,y,y+CH-1)-by));
        if(n==MAX_PAGES&&d>=pages[n-1].distance)continue;
        int j=n<MAX_PAGES?n++:n-1;
        while(j&&pages[j-1].distance>d){pages[j]=pages[j-1];j--;}
        pages[j]=(Candidate){c,d};
    }
    double best=INFINITY;
    for(int j=0;j<n&&pages[j].distance<=best;j++){
        const Chunk *c=pages[j].chunk;
        for(int i=0;i<AREA;i++){
            if(mined(c->c[i].id)!=item)continue;
            Pos x=c->x*CH+i%CH,y=c->y*CH+i/CH;
            double d=fmin(distance2(x-origin.x,y-origin.y),CH*CH+distance2(x-bx,y-by));
            if(d>best||(d==best&&(y>site->y||(y==site->y&&x>=site->x))))continue;
            best=d;
            *site=(Point){x,y};
        }
    }
    return best<INFINITY;
}

bool drill_site(const Game *g,Id item,Point origin,Point *site){
    // A supply row may contain a paid crew's last region. Keep hand mining
    // anchored at the same landing marks as the Guide.
    item=mined(item);
    guide_source(item,&origin);
    *site=origin;
    const Chunk *c=world_probe(&g->w,div_floor(origin.x,CH),div_floor(origin.y,CH));
    if(!c||(c->c&&mined(c->c[index_in(origin.x,origin.y)].id)==item))return true;
    if(closest(g,item,origin,site))return true;
    // An evicted, edited page is unknown. Let the player look there again
    // without reading the cache, generating terrain or waking any cells.
    if(!c->c)return false;
    Pos x=(Pos)floor(g->s.bot.x);
    site->x=(Pos)clamp(x+(x<0?-180:180),-LIMIT+8192,LIMIT-8192);
    if(item==M_WOOD||item==M_RESIN_WOOD||item==M_BARK||item==M_LEAF||item==M_PETAL)
        site->y=surface(g->w.seed,site->x)-16;
    else if(item==M_COAL||item==M_CLAY||item==M_CU_ORE||item==M_SN_ORE||item==M_GRAVEL||
            item==M_SAND||item==M_QUARTZ||item==M_WATER)
        site->y=122;
    return false;
}
