#include "hologram.h"
#include "studies.h"

// Probe only the six tiles around the projection. In a tight space a
// smaller model fits in one tile. A sealed rack still shows progress.
enum { HEIGHT=26, HALF=12, SIZE=2*HALF+1 };
static int clearance(Game *g,Pos x,Pos y,int width){
    const Chunk *chunk=NULL;
    for(int h=0;h<HEIGHT;h++){
        y--;
        if(h%TILE==0){
            if(building_at(g,x,y))return h;
            chunk=world_probe(&g->w,div_floor(x,CH),div_floor(y,CH));
            if(!chunk||!chunk->c)return h;
        }
        const Cell *row=chunk->c+index_in(x,y);
        for(int j=0;j<width;j++)if(mat[row[j].id].state!=GAS)return h;
    }
    return HEIGHT;
}

enum { BRIGHT=0xcbffff, ICE=0x48fbff, INDIGO=0x8987fd, GOLDEN=0xffcd63 };
typedef struct {int x,y;double depth;} Vertex;

// Orthographic projection, looking slightly down at the rotating model.
static Vertex project(double angle,double radius,double height){
    double z=radius*sin(angle);
    return (Vertex){HALF+(int)round(radius*cos(angle)),
                    HALF+(int)round(.42*z-.91*height),.91*z+.42*height};
}

static void edge(Canvas *model,Vertex a,Vertex b,bool front){
    double z=a.depth+b.depth;
    if((z>=0)!=front)return;
    Color light=front?mix(ICE,BRIGHT,(int)(18*z)):mix(ICE,INDIGO,(int)(-36*z));
    line(model,a.x,a.y,b.x,b.y,light);
}

static void solid(Canvas *model,double angle,int radius,bool crystal){
    Vertex top[4],bottom[4];
    for(int i=0;i<4;i++){
        double t=angle+1.57079633*i;
        top[i]=project(t,radius,crystal?0:.71*radius);
        bottom[i]=project(t,radius,-.71*radius);
    }
    for(int side=0;side<2;side++){
        for(int i=0;i<4;i++){
            int j=(i+1)%4;
            edge(model,top[i],top[j],side);
            if(crystal){
                edge(model,top[i],project(0,0,1.25*radius),side);
                edge(model,top[i],project(0,0,-1.25*radius),side);
            }else{
                edge(model,top[i],bottom[i],side);
                edge(model,bottom[i],bottom[j],side);
            }
        }
    }
    disk(model,HALF,HALF,1,GOLDEN);
    px(model,HALF,HALF,0xffffff);
}

static void atom(Canvas *model,double time,int radius){
    Point electron[3];
    for(int i=0;i<3;i++){
        double a=time*.085+i*2.0943951;
        double dx=cos(a),dy=sin(a);
        int x=0,y=0;
        for(int j=0;j<=32;j++){
            double t=j*6.28318531/32;
            double u=radius*cos(t),v=.38*radius*sin(t);
            int xx=HALF+(int)round(dx*u-dy*v),yy=HALF+(int)round(dy*u+dx*v);
            if(j)line(model,x,y,xx,yy,j>16?INDIGO:ICE);
            x=xx;y=yy;
        }
        double phase=time*1.9+i*1.2;
        double u=radius*cos(phase),v=.38*radius*sin(phase);
        x=HALF+(int)round(dx*u-dy*v);
        y=HALF+(int)round(dy*u+dx*v);
        electron[i]=(Point){x,y};
    }
    for(int i=0;i<3;i++)disk(model,electron[i].x,electron[i].y,radius>=9,BRIGHT);
    if(radius>=9)disk(model,HALF,HALF,2,0xf48246);
    disk(model,HALF,HALF,1,GOLDEN);
    px(model,HALF,HALF,0xffffff);
}

// Composite the wireframe over a translucent field. Lit scanlines rise
// with study progress, independent of animation speed.
static void project_study(Canvas *c,int x,int y,int radius,int tech,double time,double done){
    Color pixels[SIZE*SIZE]={0};
    Canvas model={pixels,SIZE,SIZE,{0,0,SIZE,SIZE}};
    bool orbits=false;
    switch(tech){
    case T_ARC: case T_CELLS: case T_SOLAR: case T_GEOTHERMAL: case T_MAGNETS:
    case T_ISOTOPES: case T_CONTAIN: case T_FUSION: case T_SUPER: case T_STARS:
    case T_FIELD: case T_SPIN: case T_GRAVITY: case T_NEGATIVE: case T_ORBIT:
        orbits=true;
        atom(&model,time,radius+1);
        break;
    case T_OPTICS: case T_CARBIDE: case T_TITANIUM: case T_ALUMINIUM: case T_ALLOYS:
    case T_REFINING: case T_CRYO: case T_BEAMS: case T_CORE: case T_PHASE: case T_PRISM:
        solid(&model,time*.78-.30,radius,true);
        break;
    default:
        solid(&model,time*.78-.30,radius,false);
        break;
    }
    int center=y-radius-5;
    for(int j=1;j<=y-center;j++){
        int width=1+j/3;
        shade(c,x-width,y-j,2*width,1,ICE,j%3?56:83);
        dot(c,x-width,y-j,ICE,143);
        dot(c,x+width-1,y-j,ICE,143);
    }
    glow(c,x,center,radius+3,0x251960,220);
    for(int j=0;j<SIZE;j++){
        const Color *row=pixels+j*SIZE;
        int left=SIZE,right=-1;
        for(int i=0;i<SIZE;i++)if(row[i]){
            left=min_i(left,i);
            right=i;
        }
        if(left>right)continue;
        int v=center+j-HALF;
        shade(c,x-HALF+left-1,v,right-left+3,1,0x101949,orbits?116:162);
        bool lit=j>=HALF+radius*(1-2*done);
        shade(c,x-HALF+left,v,right-left+1,1,lit?ICE:INDIGO,j%2?25:68);
        for(int i=left;i<=right;i++)if(row[i])px(c,x-HALF+i,v,row[i]);
    }
    glow(c,x,y-1,5,ICE,112);
}

void hologram_draw(App *a){
    Game *g=a->g;
    const Progress *p=&g->s.p;
    if(!p->studies.managed||p->research<=0||p->research_left<=0)return;
    int index=studies_computer(g);
    if(index<0)return;
    const Building *b=&g->s.buildings[index];
    Canvas c=a->view;
    Pos u=b->x-a->cam.left,v=b->y-a->cam.top;
    if(u<=-TILE-4||u>=c.w+4||v<=-TILE||v>=c.h+HEIGHT)return;
    int x=(int)u+8,y=(int)v;
    double done=clamp(1.-(double)p->research_left/max_i(1,research_cost(g,p->research)),0.,1.);
    box(&c,x-5,y+13,(int)round(10*done),1,ICE);
    if(y<=0)return;
    int h=clearance(g,b->x,b->y,TILE);
    if(h<TILE)return;
    bool wide=h==HEIGHT&&clearance(g,b->x-4,b->y,4)==HEIGHT&&clearance(g,b->x+TILE,b->y,4)==HEIGHT;
    int width=wide?HALF:8;
    if(!wide)h=TILE;
    clip(&c,(Rect){x-width,y-h,2*width,h});
    double time=a->prefs.reduced?0:(g->w.tick+(a->paused?0:clamp(a->accum,0,1)))/30.;
    project_study(&c,x,y,wide?9:5,p->research,time,done);
}
