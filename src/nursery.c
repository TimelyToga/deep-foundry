#include "nursery.h"

const Nursery nurseries[LAND_COUNT]={
    [PELAGOS]={"Pearl Tide","Soak moss. Wait for green plankton before adding salt.",
        {{M_MOSS,24},{M_WATER,24},{M_SALT,16}},{{M_CORAL,16}}},
    [NIX]={"Still Star","Fill the eight cups with light. Drip cryogel onto it.",
        {{M_LUMEN,8},{M_CRYO,8}},{{M_STASIS,8},{M_ECHO,8}}},
    [VIRIDIA]={"Sky Orchard","Plant the four seeds. Water once and let the trees grow.",
        {{M_SEED,4},{M_WATER,4}},{{M_WOOD,48},{M_LEAF,300}}},
    [PYRA]={"Sun Forge","Pour tin and copper together. Quench after 1 second.",
        {{M_SN_MELT,16},{M_CU_MELT,16},{M_WATER,24}},{{M_BRONZE,16}}}
};

// Coordinates on the apparatus are measured from its vertical axis,
// in cells above the landing pad. Keep a passage under each vessel.
enum { AXIS=84 };
static int cup_x(int i){return 12*i-42;}
static int cup_h(int i){return 38+abs(cup_x(i))/2;}
static int pot_x(int i){return 22*i-33;}
static int pot_h(int i){return abs(pot_x(i))>20?40:62;}

static Point inlet(int k,int r,int i){
    switch(k){
    case PELAGOS:return (Point){r==2?i-8:i-12,r==2?68:r?40:36};
    case NIX:return (Point){cup_x(i),cup_h(i)+(r?10:1)};
    case VIRIDIA:return (Point){pot_x(i)+r,pot_h(i)+(r?7:1)};
    default:return (Point){i%16-8,r==2?75+i/16:r?48:40};
    }
}

static bool valid_site(Game *g,int k,Point site){
    Pos system;
    if(!g||(unsigned)k>=LAND_COUNT||g->w.terrain!=PLANET||
       land_at(g->w.seed,site.x,site.y,&system)!=k)return false;
    Point p=land_site(g->w.seed,k,system);
    return site.x==p.x&&site.y==p.y;
}

// A failed page load is neither an empty inlet nor a missing wall.
static Id read_site(World *w,Pos x,Pos y){
    Chunk *c=at(w,x,y);
    return c?c->c[index_in(x,y)].id:MAT_COUNT;
}

static bool occupied(Game *g,Pos x,Pos y){
    Robot *b=&g->s.bot;
    return building_at(g,x,y)||
        (!g->s.p.sandbox&&fabs(floor(b->x)-x)<=3&&y>=floor(b->y)-15&&y<floor(b->y));
}

const char *nursery_feed(Game *g,int k,Point site,int r){
    if(!valid_site(g,k,site)||(unsigned)r>=NURSERY_FEEDS)return "Invalid chamber or feed";
    Stack s=nurseries[k].feed[r];
    if(!s.id)return "No such feed";
    if(!g->s.p.sandbox&&!afford(g,&s,1,1))return "Not enough in the pack";
    for(int i=0;i<s.n;i++){
        Point p=inlet(k,r,i);
        Pos x=site.x+AXIS+p.x,y=site.y-p.y;
        Id old=read_site(&g->w,x,y);
        if(old==MAT_COUNT)return "Terrain unavailable";
        if(occupied(g,x,y)||old)return "Feed blocked. Wait or clear the inlet.";
    }
    if(g->w.io_error)return "Terrain unavailable";
    if(!g->s.p.sandbox)pay(g,&s,1,1);
    for(int i=0;i<s.n;i++){
        Point p=inlet(k,r,i);
        put(&g->w,site.x+AXIS+p.x,site.y-p.y,deposited(cell(s.id)));
    }
    return NULL;
}

// The sample window starts just above the floor. A flush also includes
// the floor, walls and the fall from the highest nozzle, never the facade.
typedef struct {int count,width,height,wall,rise;} Basin;
static const Basin basins[LAND_COUNT]={
    [PELAGOS]={1,24,15,1,33}, [NIX]={8,1,5,1,10},
    [VIRIDIA]={4,19,30,0,30}, [PYRA]={1,16,19,1,37}
};
static Point floor_at(int k,int i){
    Point p=inlet(k,0,i);
    if(k==VIRIDIA)p.x-=9; // room for the crown on both sides
    return (Point){p.x+AXIS,p.y-1};
}

bool nursery_sample(Game *g,int k,Point site,int counts[NURSERY_TARGETS]){
    int local[NURSERY_TARGETS];
    if(!counts)counts=local;
    counts[0]=counts[1]=0;
    if(!valid_site(g,k,site))return false;
    const Stack *goal=nurseries[k].target;
    Basin b=basins[k];
    for(int i=0;i<b.count;i++){
        Point p=floor_at(k,i);
        for(int j=1;j<=b.height;j++)for(int u=0;u<b.width;u++){
            Id id=read_site(&g->w,site.x+p.x+u,site.y-p.y-j);
            if(id==MAT_COUNT)return false;
            if(id==goal[0].id)counts[0]++;
            if(id&&id==goal[1].id)counts[1]++;
        }
    }
    return !g->w.io_error&&counts[0]>=goal[0].n&&counts[1]>=goal[1].n;
}

// Stage all changes before payment. One patch covers each individual
// basin. Only its silhouette is used, so repairs cannot mint rare matter.
typedef struct {uint8_t x,h; Id id;} Repair;
typedef struct {Repair cells[4*19*31]; int n;} Repairs;

static int quote(Game *g,int k,Point site,Repairs *plan){
    if(!valid_site(g,k,site))return -1;
    Basin b=basins[k];
    int glass=0;
    Cell original[AREA];
    for(int i=0;i<b.count;i++){
        Point p=floor_at(k,i);
        LandPatch patch={(int)p.x-b.wall,-(int)p.y-b.rise,0,original};
        nursery_generate(&patch,k);
        for(int h=(int)p.y;h<=p.y+b.rise;h++)
            for(int x=patch.x;x<p.x+b.width+b.wall;x++){
                Pos u=site.x+x,v=site.y-h;
                Id old=read_site(&g->w,u,v),target=land_cell(&patch,x,-h)->id;
                if(old==MAT_COUNT||old==M_FRAME||occupied(g,u,v))return -1;
                if(old==target||(target&&old==M_GLASS))continue;
                if(target)glass++;
                if(plan){
                    if(plan->n==COUNT(plan->cells))return -1;
                    plan->cells[plan->n++]=(Repair){x,h,target?M_GLASS:M_AIR};
                }
            }
    }
    return g->w.io_error?-1:glass;
}

int nursery_glass(Game *g,int k,Point site){
    return quote(g,k,site,NULL);
}

const char *nursery_rebuild(Game *g,int k,Point site,int quoted){
    Repairs plan={0};
    int glass=quote(g,k,site,&plan);
    if(glass<0)return "Check the site and move the robot and machines clear";
    if(glass!=quoted)return "Repair cost changed. Check the chamber again.";
    Stack bill[]={{P_BATTERY,1},{M_GLASS,glass}};
    if(!g->s.p.sandbox){
        if(!afford(g,bill,2,1))return "Need one cell pack and the quoted glass";
        pay(g,bill,2,1);
    }
    for(int i=0;i<plan.n;i++){
        Repair r=plan.cells[i];
        put(&g->w,site.x+r.x,site.y-r.h,cell(r.id));
    }
    return NULL;
}

// All ribs, lenses and fasteners are ordinary drillable materials.
static void dot(LandPatch *p,int x,int h,Id m){
    land_set(p,AXIS+x,-h,m);
}
static void gem(LandPatch *p,int x,int h,int w,int r,Id m){
    for(int j=-r;j<=r;j++){
        int b=w*(r-abs(j))/r;
        for(int i=-b;i<=b;i++)dot(p,x+i,h+j,m);
    }
}

static void shell(LandPatch *p){
    for(int x=-52;x<=52;x++){
        int d=abs(x),base=22+d*d/82;
        for(int h=base;h<=base+6;h++)dot(p,x,h,h==base?M_DEEPSTONE:h==base+5?M_CRYSTAL:M_GLIMMER);
        if(d<29)for(int h=base+6;h<=35;h++)
            dot(p,x,h,h==35?M_HULL_GLASS:d%8==4?M_GLASS:M_PINE);
        if(d>=16&&d<=44){
            int rim=74-(d-30)*(d-30)/10;
            for(int h=base+7;h<=rim;h++){
                int stripe=mod(d-(h-40)/3,11);
                if(stripe<4||h>=rim-2)dot(p,x,h,h==rim?M_CRYSTAL:stripe==0?M_PINE:M_GLASS);
            }
        }
    }
    for(int s=-1;s<=1;s+=2){
        for(int h=35;h<=50;h++)for(int i=0;i<3;i++)
            dot(p,(s<0?-13:12)+s*i,h,i==0?M_HULL_GLASS:M_GLIMMER);
        gem(p,14*s,50,3,4,M_CRYSTAL);
        gem(p,49*s,56,4,6,M_GLIMMER);
        gem(p,49*s,56,2,3,M_CRYSTAL);
        for(int i=0;i<3;i++)gem(p,(s*21)+s*10*i,78+(i==1?7:0),2,3,M_SHARD);
    }
    for(int y=-10;y<=10;y++)for(int x=-10;x<=10;x++){
        int rr=x*x+y*y;
        if(rr<=105)dot(p,x,y+87,rr>85?M_GLIMMER:(x+4)*(x+4)+(y-4)*(y-4)<10?M_MIRROR:
                     x-y>4?M_PRISM:x-y>0?M_HULL_GLASS:M_CERAMIC);
    }
}

static void star(LandPatch *p){
    for(int i=0;i<8;i++){
        int x=cup_x(i),h=cup_h(i);
        gem(p,x,h-4,5,9,M_GLIMMER);
        gem(p,x,h-5,3,7,M_AMETHYST);
        gem(p,x,h-4,1,4,M_CRYSTAL);
        for(int j=0;j<=5;j++)for(int u=-4;u<=4;u++)
            dot(p,x+u,h+j,(!u&&j)?M_AIR:abs(u)<2?M_DEEPSTONE:
                j==5?M_CRYSTAL:abs(u)==4?M_GLIMMER:M_GLASS);
        gem(p,x,h+19,4,7,M_GLIMMER);
        gem(p,x,h+19,2,5,M_PRISM);
        gem(p,x,h+18,1,3,M_MIRROR);
    }
    for(int j=-26;j<=26;j++)for(int i=-22;i<=22;i++){
        int d=abs(j)+abs(i);
        if(d<11||d>26)continue;
        if(abs(i)*abs(j)<40||d==16||d==17)
            dot(p,i,84+j,d==16?M_CRYSTAL:d==17?M_GLIMMER:M_HULL_GLASS);
    }
    gem(p,0,84,5,9,M_AMETHYST);
    gem(p,0,84,2,6,M_MIRROR);
}

static void orchard(LandPatch *p){
    for(int i=0;i<4;i++){
        int x=pot_x(i),h=pot_h(i);
        for(int u=-10;u<=10;u++){
            int d=abs(u),lo=h-12+d*d/8;
            for(int j=lo;j<=h;j++)
                dot(p,x+u,j,j==lo?M_DEEPSTONE:j==h?M_CERAMIC:j==h-2?M_SHARD:M_PINE);
            if(d>3)for(int j=0;j<4;j++)dot(p,x+u,h+d-4+j,j==2?M_MOSS:M_PINE);
        }
        for(int j=1;j<=3;j++){
            dot(p,x-1,h+j,M_HULL_GLASS);
            dot(p,x+2,h+j,M_HULL_GLASS);
        }
        gem(p,x,h-11,3,6,M_GLIMMER);
        gem(p,x,h-11,1,4,M_SHARD);
    }
    for(int s=-1;s<=1;s+=2)for(int i=0;i<=46;i++){
        int h=24+i*i/163;
        for(int j=-1;j<=2;j++)dot(p,s*i,h+j,j==1?M_MOSS:M_PINE);
        if(i%10==5)gem(p,s*i,h-5,1,3,M_SHARD);
    }
    // The arch curves around the *grown* crowns, with a hanging bud
    // at each side and a lens high above the two tallest trees.
    for(int s=-1;s<=1;s+=2){
        for(int i=0;i<=51;i++){
            int h=102-i*i/77;
            for(int j=0;j<=2;j++)dot(p,s*i,h+j,j==0?M_MOSS:M_PINE);
            if(i%9==6)gem(p,s*i,h+4,2,3,M_PETAL);
        }
        for(int i=0;i<=22;i++){
            dot(p,s*51,68-i,M_PINE);
            if(i%5==1)gem(p,s*(i%2?53:49),69-i,1,3,M_MOSS);
        }
        gem(p,s*51,44,3,6,M_PINE);
        gem(p,s*51,44,1,4,M_PETAL);
    }
    gem(p,0,103,8,10,M_PINE);
    gem(p,0,103,6,8,M_MOSS);
    gem(p,0,103,4,6,M_SHARD);
    gem(p,0,103,2,4,M_MIRROR);
    gem(p,0,33,5,12,M_PINE);
    gem(p,0,33,3,8,M_MOSS);
    gem(p,0,33,1,4,M_MIRROR);
}

static void forge(LandPatch *p){
    for(int x=-48;x<=48;x++){
        int d=abs(x),base=19+d/2;
        for(int h=base;h<=base+6;h++)
            dot(p,x,h,h==base+2?M_RUBY:h==base+5?M_FIREBRICK:M_OBSIDIAN);
        if(d<=20)for(int h=base+6;h<=39;h++)
            dot(p,x,h,h==39?M_INSULATOR:h==37?M_FIREBRICK:M_GRAPHITE);
        if(d>=15&&d<=39){
            int tip=86-abs(29-d)*2;
            for(int h=base+6;h<=tip;h++){
                int fin=mod(d,8);
                dot(p,x,h,h==tip?M_SHARD:h>tip-4?M_RUBY:fin==3?M_FIREBRICK:
                     fin<=1&&h>50?M_AIR:fin==5?M_GRAPHITE:M_OBSIDIAN);
            }
        }
    }
    for(int s=-1;s<=1;s+=2){
        for(int h=39;h<=58;h++)for(int i=0;i<=5;i++)
            dot(p,(s<0?-9:8)+s*i,h,!i?M_INSULATOR:i==3?M_SHARD:M_FIREBRICK);
        gem(p,45*s,50,5,12,M_OBSIDIAN);
        gem(p,45*s,50,3,8,M_RUBY);
        gem(p,45*s,50,1,5,M_SHARD);
    }
    gem(p,0,96,12,16,M_OBSIDIAN);
    gem(p,0,96,9,13,M_FIREBRICK);
    gem(p,0,96,7,11,M_RUBY);
    gem(p,0,96,4,8,M_SHARD);
    gem(p,0,96,2,5,M_MIRROR);
}

void nursery_generate(LandPatch *p,int k){
    if(!land_intersects(p,AXIS,-58,61,58)||(unsigned)k>=LAND_COUNT)return;
    for(int y=max_i(-116,p->y);y<min_i(0,p->y+CH);y++)
        for(int x=max_i(24,p->x);x<min_i(146,p->x+CH);x++)
            land_set(p,x,y,M_AIR);
    switch(k){
    case PELAGOS:shell(p);break;
    case NIX:star(p);break;
    case VIRIDIA:orchard(p);break;
    case PYRA:forge(p);break;
    }
}
