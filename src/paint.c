#include "app.h"
#include "drones.h"
#include "flotilla.h"
#include "lift_fx.h"
#include "hologram.h"
#include "belt_sky.h"
#include "land_sky.h"
#include "dawn.h"
#if defined(__APPLE__) && !defined(TIMTECH_SERIAL_PAINT)
#include <dispatch/dispatch.h>
#endif

typedef struct {uint8_t r,g,b,loss;} Light;
// Terrain and the sky scroll at different speeds. A world cell can straddle
// two sky columns. Only their shared edge needs a second background colour.
typedef struct { int column; Color original,behind; } SkyEdge;
typedef struct Painter {
    Cell *cells;
    const Cell **chunks;
    int columns;
    Light *lights;
    int pitch,lw,lh,lx,ly;
    int *edge_count;
    SkyEdge *edges;
    bool split_sky;
    Color *robot;
    int rw,rh;
} Painter;

// The main thread resolves chunks. Workers read resident cells until the pass ends.
// dispatch_apply_f waits for every band, so the next pass sees complete rows.
enum { BAND_ROWS=8, PARALLEL_PIXELS=96*1024 };
_Static_assert(BAND_ROWS%4==0,"Adjacent bands must not write the same 4x4 light block");
typedef struct {
    Painter *p;
    Canvas view;
    Pos left,top;
    unsigned tick;
    int terrain,overlay;
    float night;
} PaintPass;
static void paint_bands(PaintPass *pass,void (*work)(void *,size_t)){
    int count=(pass->view.h+pass->p->ly+BAND_ROWS-1)/BAND_ROWS;
#if defined(__APPLE__) && !defined(TIMTECH_SERIAL_PAINT)
    if((size_t)pass->view.w*pass->view.h>=PARALLEL_PIXELS){
        dispatch_apply_f(count,dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT,0),pass,work);
        return;
    }
#endif
    for(int i=0;i<count;i++)work(pass,i);
}
static Painter *prepare_paint(App *a){
    Painter *p=a->painter;
    if(!p){
        a->painter=p=calloc(1,sizeof(*p));
        char path[4096];snprintf(path,sizeof(path),"%s/sprites/robot.png",a->assets);
        if(!load_png(path,&p->robot,&p->rw,&p->rh)||p->rw!=256||p->rh!=220){
            fprintf(stderr,"Cannot read the TimTech robot at %s\n",path);exit(1);
        }
    }
    int z=a->cam.zoom;
    // A partially visible cell on either side. Keep the buffer size stable
    // across the whole pan so crossing a pixel never reallocates a layer.
    int w=(a->screen.w+2*z-2)/z,h=(a->screen.h+2*z-2)/z;
    if(w!=a->view.w||h!=a->view.h){
        dispose(&a->view);a->view=canvas(w,h);
        free(p->cells);free(p->lights);free(p->chunks);
        free(p->edges);free(p->edge_count);
        p->pitch=w+4;p->lw=(w+6)/4+2;p->lh=(h+6)/4+2;
        p->edges=z>1?malloc((size_t)w*h*sizeof(SkyEdge)):NULL;
        p->edge_count=malloc((size_t)h*sizeof(int));
        p->cells=malloc((size_t)p->pitch*(h+4)*sizeof(Cell));
        // A partial chunk can appear on both edges of the padded view.
        p->columns=(p->pitch+CH-1)/CH+1;
        int rows=(h+4+CH-1)/CH+1;
        p->chunks=malloc((size_t)p->columns*rows*sizeof(*p->chunks));
        p->lights=malloc((size_t)p->lw*p->lh*sizeof(Light));
        if(!p->cells||!p->chunks||!p->lights||!p->edge_count||(z>1&&!p->edges)){fprintf(stderr,"Out of render memory\n");abort();}
    }
    // Align 4x4 light samples to the world, even across zero. Each parallel
    // band starts on a sample boundary so adjacent workers never share one.
    p->lx=mod(a->cam.left,4);p->ly=mod(a->cam.top,4);
    p->split_sky=a->cam.crop_x&&a->g->w.terrain!=EMPTY;
    return p;
}
void painter_destroy(App *a){
    Painter *p=a->painter;if(!p)return;
    free(p->edges);free(p->edge_count);free(p->robot);free(p->cells);free(p->lights);free(p->chunks);free(p);a->painter=NULL;dispose(&a->view);
}
static inline Color factor(Color c,int n){
    n=bound(n,0,256);
    return ((((c&0xff00ff)*n)>>8)&0xff00ff)|((((c&0xff00)*n)>>8)&0xff00);
}
static inline Color tint(Color c,int n){
    return n<0?factor(c,256+n):mix(c,0xfff1d5,n);
}
static inline void light_at(Light *p,Color color,int power){
    p->r=max_i(p->r,((color>>16)&255)*power/255);
    p->g=max_i(p->g,((color>>8)&255)*power/255);
    p->b=max_i(p->b,(color&255)*power/255);
}
// Compute the diagonal and vertical contributions together. Only the
// final comparison depends on the preceding pixel in the current row.
static inline int propagate(int current,int left,int right,int prev,int side,int d){
    int incoming=max_i(max_i(left,right)-d*7/5,prev-d);
    return max_i(max_i(current,incoming),side-d);
}
static inline int channels(Light light){return light.r|light.g|light.b;}
static void radiance(Painter *p,int x,int y,Color color,int power){
    x+=p->lx;y+=p->ly;
    if(x<0||y<0||x/4+1>=p->lw-1||y/4+1>=p->lh-1)return;
    light_at(&p->lights[(y/4+1)*p->lw+1+x/4],color,power);
}
// Resolve in the original row-major order: at() can load terrain and update
// the world's resident list. No world mutation runs during the worker passes.
static void resolve_chunks(App *a,Painter *p){
    Pos left=a->cam.left-2,top=a->cam.top-2;
    Pos x0=div_floor(left,CH)*CH,y0=div_floor(top,CH)*CH;
    for(int j=0;y0+j*CH<top+a->view.h+4;j++)
        for(int i=0;x0+i*CH<left+p->pitch;i++){
            Chunk *c=at(&a->g->w,x0+i*CH,y0+j*CH);
            p->chunks[j*p->columns+i]=c?c->c:NULL;
        }
}
// Each worker owns complete rows, including the two padding rows at
// either outer edge. Neighbour sampling starts after all bands finish.
static void copy_band(const PaintPass *pass,int first,int end){
    const Painter *p=pass->p;
    int dx=mod(pass->left-2,CH),dy=mod(pass->top-2,CH);
    int j=first?first+2:0,stop=end==pass->view.h?end+4:end+2;
    while(j<stop){
        int y=(j+dy)%CH,h=min_i(stop-j,CH-y);
        const Cell *const *chunks=p->chunks+((j+dy)/CH)*p->columns;
        for(int i=0;i<p->pitch;){
            int x=(i+dx)%CH,w=min_i(p->pitch-i,CH-x);
            const Cell *src=chunks[(i+dx)/CH];
            for(int k=0;k<h;k++){
                Cell *dest=p->cells+(j+k)*p->pitch+i;
                if(src)memcpy(dest,src+(y+k)*CH+x,w*sizeof(Cell));
                else memset(dest,0,w*sizeof(Cell));
            }
            i+=w;
        }
        j+=h;
    }
}
static void lab_band(const PaintPass *pass,int first,int end){
    Canvas c=pass->view;
    int w=c.w,h=c.h;
    clip(&c,(Rect){0,first,w,end-first});
    for(int j=first;j<end;j++)box(&c,0,j,w,1,mix(0x0c1427,0x132339,j*180/h));
    for(int j=first+mod(-pass->top-first,16);j<end;j+=16)
        for(int i=mod(-pass->left,16);i<w;i+=16)
            px(&c,i,j,((pass->left+i)%64==0&&(pass->top+j)%64==0)?0x536170:0x27364c);
    glow(&c,w/2,h/3,w/3,0x463971,32);
}
static void light_sources(void *context,size_t band){
    const PaintPass *pass=context;
    const Painter *p=pass->p;
    int pitch=p->pitch,lw=p->lw;
    int start=(int)band*BAND_ROWS-p->ly;
    int first=max_i(0,start),end=min_i(start+BAND_ROWS,pass->view.h);
    if(pass->terrain==EMPTY)lab_band(pass,first,end);
    copy_band(pass,first,end);
    for(int j=first;j<end;j++){
        const Cell *row=p->cells+(j+2)*pitch+2;
        Light *l=p->lights+((j+p->ly)/4+1)*lw+1;
        int red_hot=max_i(460,ambient(pass->top+j)+35);
        for(int i=0;i<pass->view.w;i++){
            Cell v=row[i];
            if(v.id==M_AIR)continue;
            Light *f=&l[(i+p->lx)/4];
            int flags=mat[v.id].flags;
            if(rigid(v.id)&&!(flags&(PLANT|WINDOW)))f->loss++;
            if(flags&LIT){
                Color h=mat[v.id].color;
                if(flags&HOT)h=v.id==M_PLASMA?0xff86f3:0xff773c;
                int power=v.id==M_MOSS||v.id==M_PETAL||v.id==M_CRYSTAL?138:220;
                light_at(f,h,power);
            }else if(v.aux&&(flags&WIRE))light_at(f,v.id==M_LAMP?0xffdb71:0x69bdff,v.id==M_LAMP?254:170);
            else if(v.t>(rigid(v.id)?red_hot:460))light_at(f,0xff5522,min_i(250,(v.t-430)/4));
        }
    }
}
static void lighting(App *a,PaintPass *frame){
    Painter *p=frame->p;
    Canvas *c=&a->view;int lw=p->lw;
    memset(p->lights,0,(size_t)lw*p->lh*sizeof(Light));
    paint_bands(frame,light_sources);
    Game *g=a->g;
    const Robot *r=display_robot(a);
    if(!g->s.p.sandbox&&fabs(r->x-a->cam.x)<c->w&&fabs(r->y-a->cam.y)<c->h)
        radiance(p,(int)round(r->x-a->cam.left),(int)round(r->y-a->cam.top)-11,0xffebc7,245);
    if(g->s.used){
        for(Pos y=snap(a->cam.top);y<a->cam.top+c->h;y+=TILE)
        for(Pos x=snap(a->cam.left);x<a->cam.left+c->w;x+=TILE){
            Building *b=building_at(g,x,y);
            if(!b||b->ghost||b->disabled)continue;
            int xx=(int)(x-a->cam.left),yy=(int)(y-a->cam.top);
            if(b->kind==B_LAMP)radiance(p,xx+8,yy+8,0xfff2bd,255);
            else if(b->status==WORKING)radiance(p,xx+8,yy+8,0x79e6ff,153);
        }
    }
    for(int pass=0;pass<2;pass++){
        int s=pass?-1:1;
        for(int j=pass?p->lh-2:1;j>0&&j<p->lh-1;j+=s){
            Light *l=p->lights+j*lw;
            Light side=l[pass?lw-1:0];
            for(int i=pass?lw-2:1;i>0&&i<lw-1;i+=s){
                Light f=l[i];
                const Light *prev=l+i-s*lw;
                if(channels(side)|channels(prev[0])|channels(prev[-1])|channels(prev[1])){
                    int d=13+f.loss;
                    f.r=propagate(f.r,prev[-1].r,prev[1].r,prev[0].r,side.r,d);
                    f.g=propagate(f.g,prev[-1].g,prev[1].g,prev[0].g,side.g,d);
                    f.b=propagate(f.b,prev[-1].b,prev[1].b,prev[0].b,side.b,d);
                    l[i]=f;
                }
                side=f;
            }
        }
    }
}
static inline Color lit_color(Color base,Light l,int amount){
    int r=base>>16,g=(base>>8)&255,b=base&255;
    return rgb(r+(l.r*(r+amount)>>9),g+(l.g*(g+amount)>>9),b+(l.b*(b+amount)>>9));
}
static Color heat_color(int t){
    if(t<0)return mix(0x46b6eb,0x565af2,-t*2);
    if(t<35)return mix(0x184c72,0x38645d,t*5);
    if(t<150)return mix(0x69bd6d,0xffba4c,(t-35)*2);
    if(t<780)return mix(0xffba4c,0xf23448,(t-150)*2/5);
    return mix(0xf23448,0xffebff,(t-780)/5);
}
static inline Color shade_cell(const Cell *p,int pitch,int x,int y,Color bg,Light light,int dark,unsigned tick,int overlay,int red_hot){
    Id id=p->id;
    if(!id)return channels(light)?lit_color(bg,light,90):bg;
    if(id==M_FRAME)return 0x172034;
    Material *m=&mat[id];int flags=m->flags;
    uint32_t hash=scramble((unsigned)x*35317u+(unsigned)y*67727u);
    uint32_t broad=scramble((unsigned)(x>>2)*36277u+(unsigned)(y>>2)*7171u);
    int value=(int)(hash&31)-18+(int)((broad&7)*2)-7;
    Color c=m->color;
    Id above=p[-pitch].id;
    bool top=!above||mat[above].state==GAS;
    if(overlay==TEMP)return heat_color(p->t);
    if(overlay==ELECTRIC)return flags&(WIRE|PULSE)?p->aux?0xfff091:0x48bcca:factor(c,60);
    if(overlay==GEOLOGY){
        if((flags&VEIN)||id==M_COAL_SEAM||id==M_CRYSTAL||id==M_SHARD||id==M_CLAY||id==M_SAND||id==M_CORE)return tint(c,60);
        return factor(c,72);
    }
    if(flags&VEIN){
        // Dense rock matrix interleaved with facets of the metal deposit.
        unsigned j=scramble(((unsigned)x+(unsigned)(y/3))/3*971u+(unsigned)(y>>1)*98u);
        int grain=(int)(j&63)+(int)(hash&15);
        if(grain<21)c=mix(c,0x242032,180);
        else if(grain<34)c=mix(c,0x2e243a,86);
        else if(grain>60)value+=60;
        if(above!=id||p[-1].id!=id)value-=23;
    }else if(flags&PLANT){
        if(id==M_WOOD||id==M_BARK||id==M_RESIN_WOOD){
            value+=(int)(scramble((unsigned)(x+y/13))&63)-32;
            if(p[-1].id!=id)value+=45;
            if(p[1].id!=id)value-=45;
        }else{
            if(top)value+=48;
            if(p[pitch].id!=id&&!top)value-=37;
            if(above==id&&p[-pitch*2].id==id)value-=16;
        }
    }else if(m->state==LIQUID&&(flags&METAL)){
        // Shade relative to each metal's freezing point. Streaks follow the
        // stream while the rim stays bright even when the bath is at rest.
        int heat=bound(p->t-m->freeze,0,540);
        Color glow=mix(0xc4391b,0xffb63c,heat/2);
        c=mix(c,glow,bound((p->t-300)/3,0,230));
        value/=3;
        if(p->vy){
            unsigned phase=(unsigned)y-tick*(unsigned)p->vy+scramble((unsigned)x);
            value+=(phase&31)<7?49:-8;
        }
        if(top)value+=107;
        else if(p[-1].id!=id)value+=76;
        else if(p[1].id!=id||p[pitch].id!=id)value-=36;
    }else if(m->state==LIQUID){
        unsigned wave=scramble((unsigned)(x+(int)(tick/5))*17u+(unsigned)y*311u);
        value=value/3+(int)((wave>>6)&7)-4;
        if(id==M_WATER||id==M_BRINE||id==M_PLANKTON||id==M_LUMEN||id==M_CRYO){
            c=mix(c,bg,66);
            value-=((y&7)==2)?13:0;
            if(above!=id)value+=36;
        }
        if(top){
            if(!has(id,HOT))c=mix(c,0xadfbff,141);
            value+=41;
        }else if((wave&63)==1)value+=31;
        if(flags&HOT){
            c=mix(c,id==M_CORIUM?0xabff44:0xff5326,112);
            value+=(int)(wave%28);
            if(top||p[-1].id!=id)value+=95;
        }
    }else if(m->state==GAS){
        return mix(bg,tint(c,value),max_i(58,141+(int)(hash&31)-(has(id,FADES)?p->age:0)));
    }else if(m->state==ENERGY){
        c=mix(c,0xfff9cf,bound((18-p->age)*12,0,230));
        return tint(c,value);
    }else if(m->state==POWDER){
        value+=top?42:-4;
    }else if(flags&WINDOW){
        c=mix(bg,c,top||p[-1].id!=id?205:95);
        if(((x+y)&15)<2)value+=30;
    }else if(flags&LIT){
        if(p[-1].id==id && above==id)value-=34;
        if(top||p[1].id!=id)value+=62;
    }else{
        int stripe=(y+(x>>3)+((x>>5)&3))&15;
        if(stripe<2)value-=12;
        if((hash&255)<7)value-=28;
        if(top)value+=38;
        if(p[pitch].id!=id&&!top)value-=24;
        if(p[1].id!=id)value-=12;
        if(p[-1].id!=id)value+=13;
    }
    if(top&&id==M_GRASS)value+=54;
    if(p->t>(rigid(id)&&!(flags&HOT)?red_hot:460)){
        if((flags&METAL)&&rigid(id)){
            c=mix(c,0xa22a27,bound((p->t-460)/2,0,229));
            if(above==m->hot)value+=43;
        }else if(!(flags&METAL)||m->state!=LIQUID)
            c=mix(c,0xff642b,bound((p->t-460)/4,0,214));
    }
    if((flags&WIRE)&&p->aux)c=mix(c,id==M_LAMP?0xffef87:0x77f3ff,220);
    c=tint(c,value);
    int shadow=dark;
    if(flags&LIT)shadow/=5;
    else if(flags&VEIN)shadow=shadow*2/3;
    c=factor(c,256-shadow);
    return channels(light)?lit_color(c,light,flags&LIT?46:24):c;
}
static void shade_band(void *context,size_t band){
    const PaintPass *pass=context;
    const Painter *p=pass->p;
    int w=pass->view.w,s=p->pitch;
    Pos left=pass->left,top=pass->top;
    int start=(int)band*BAND_ROWS-p->ly;
    int first=max_i(0,start),end=min_i(start+BAND_ROWS,pass->view.h);
    for(int j=first;j<end;j++){
        const Cell *row=p->cells+(j+2)*s+2;
        Color *dest=pass->view.pixels+j*w;
        const Light *l=p->lights+(1+(j+p->ly)/4)*p->lw+1;
        int depth=(int)clamp(top+j-(pass->terrain==FLAT?64:0),0,160);
        int dark=pass->terrain==EMPTY?0:bound((int)(pass->night*46)+depth*3/4,0,129);
        int red_hot=max_i(460,ambient(top+j)+35);
        int count=0;
        Color prev=dest[0];
        for(int i=0;i<w;i++){
            Light f=l[(i+p->lx)/4];
            Color bg=dest[i];
            dest[i]=shade_cell(row+i,s,(int)((left+i)&0x7fffff),(int)((top+j)&0x7fffff),bg,f,dark,pass->tick,pass->overlay,red_hot);
            if(p->split_sky&&!row[i].id&&prev!=bg){
                Color behind=channels(f)?lit_color(prev,f,90):prev;
                p->edges[j*w+count++]=(SkyEdge){i,dest[i],behind};
            }
            prev=bg;
        }
        p->edge_count[j]=count;
    }
}
static void sprite(Canvas *c,Painter *p,int x,int y,int z,int row,int frame,bool flip,bool flash,int step){
    const Color *src=p->robot+frame*16+row*20*p->rw;
    // These four poses lower the whole helmet by a cell. Keep the torso
    // anchored and let the knees and feet absorb the stride instead.
    bool low=(row==1&&(frame==1||frame==4))||(!row&&(frame==2||frame==3));
    for(int j=0;j<20;j++)for(int i=0;i<16;i++){
        Color v=src[(j+(low&&j<15))*p->rw+(flip?15-i:i)];
        if(!(v>>24))continue;
        int start=j*z+step*max_i(0,j-15)/5;
        int end=(j+1)*z+step*max_i(0,j-14)/5;
        box(c,x+i*z,y+start,z,end-start,flash?mix(v,0xff6157,150):v&0xffffff);
    }
}
// Both the beam and sprite use the same continuous pointer coordinates.
// A two-cell dead zone prevents rapid reversals while drilling vertically.
// Only a stroke that started in the world can turn the robot.
static void aim_robot(App *a){
    Camera *c=&a->cam;
    const Robot *r=display_robot(a);
    bool aim=a->page==RUNNING&&a->panel==CLOSED&&!a->g->s.p.sandbox&&
             !a->in.middle&&(r->tool||(a->dragging&&(a->in.left||a->in.right)));
    if(!aim||!c->aiming)c->aim_face=r->facing?1:-1;
    c->aiming=aim;
    if(!aim)return;
    double dx=(a->in.mx-c->center_x)/c->zoom-(r->x-c->x);
    if(fabs(dx)>2)c->aim_face=dx<0?-1:1;
}
// Work in the already-resolved cell buffer so a headlamp never loads chunks
// or reveals a cave on the other side of a solid wall. One ray for each
// pixel at the far edge. Windows transmit the beam, fluids scatter it.
static void headlamp(App *a,Painter *p){
    Game *g=a->g;
    const Robot *r=display_robot(a);
    Canvas *c=&a->view;
    if(g->s.p.sandbox||!unlocked(g,T_HARVEST)||a->overlay!=NORMAL||
       fabs(r->x-a->cam.x)>c->w||fabs(r->y-a->cam.y)>c->h)return;
    int dir=a->cam.aim_face;
    int x=(int)round(r->x-a->cam.left)+dir*3,y=(int)round(r->y-a->cam.top)-15;
    if(x<0||x>=c->w||y<0||y>=c->h)return;
    double dx=(a->in.mx-a->cam.center_x)/a->cam.zoom-(r->x-a->cam.x);
    double dy=(a->in.my-a->screen.h*.5)/a->cam.zoom-(r->y-a->cam.y)+15;
    double angle=a->cam.aiming&&dx*dx+dy*dy>4?atan2(dy,dx):atan2(.18+clamp(r->vy*.10,-.7,.8),dir);
    double ux=cos(angle),uy=sin(angle);
    enum { SPREAD=39, RANGE=106 };
    int power=bound((int)clamp(r->y*2,0,100)+(int)(100*(1-sky_daylight(g->w.tick))),12,100);
    // The short depth buffer gives an unbroken edge when the beam hits
    // a sloped floor. Each visible pixel receives at most one contribution.
    int stop[2*SPREAD+1];
    for(int i=-SPREAD;i<=SPREAD;i++){
        double vx=ux-uy*i/RANGE,vy=uy+ux*i/RANGE;
        int j=1;
        for(;j<RANGE;j++){
            int u=x+(int)round(vx*j),v=y+(int)round(vy*j);
            if((unsigned)u>=(unsigned)c->w||(unsigned)v>=(unsigned)c->h)break;
            Id id=p->cells[(v+2)*p->pitch+u+2].id;
            if(rigid(id)&&!has(id,WINDOW|PLANT))break;
        }
        stop[SPREAD+i]=j;
    }
    int farX=x+(int)round(ux*RANGE),farY=y+(int)round(uy*RANGE);
    int padX=(int)(fabs(uy)*SPREAD)+2,padY=(int)(fabs(ux)*SPREAD)+2;
    int x0=max_i(0,min_i(x,farX-padX)-1),x1=min_i(c->w-1,max_i(x,farX+padX)+1);
    int y0=max_i(0,min_i(y,farY-padY)-1),y1=min_i(c->h-1,max_i(y,farY+padY)+1);
    for(int v=y0;v<=y1;v++)for(int u=x0;u<=x1;u++){
        double d=(u-x)*ux+(v-y)*uy;
        if(d<1||d>=RANGE)continue;
        double side=(v-y)*ux-(u-x)*uy;
        if(fabs(side)*RANGE>d*SPREAD)continue;
        int i=(int)round(side*RANGE/d);
        int hit=stop[SPREAD+i];
        if(d>hit+.65)continue;
        Id id=p->cells[(v+2)*p->pitch+u+2].id;
        int light=power*(SPREAD*SPREAD-i*i)/(SPREAD*SPREAD);
        int fade=(int)(light*(RANGE-d)/RANGE);
        int opacity=fade*(id?76:49)/100;
        if(rigid(id)&&!has(id,WINDOW|PLANT))opacity=light+fade/2;
        else if((hash2(a->cam.left+u,a->cam.top+v,1)&511)==0)opacity+=fade;
        dot(c,u,v,0xffeda9,min_i(175,opacity));
    }
}
static void robot(App *a,Painter *p){
    Game *g=a->g;
    const Robot *r=display_robot(a);
    if(g->s.p.sandbox||fabs(r->x-a->cam.x)>a->view.w+32||fabs(r->y-a->cam.y)>a->view.h+32)return;
    Canvas *c=&a->screen;
    int z=a->cam.zoom;
    // Round the difference once. Two independently rounded world positions
    // would move in opposite directions even on a perfectly level run.
    int x=(int)round((r->x-a->cam.x)*z+a->cam.center_x)-8*z;
    int y=(int)round((r->y-a->cam.y)*z+c->h*.5)-20*z;
    int f=(int)(a->time*4)%6,row=0,arm=1;
    if(r->flight){row=5;f=(int)(a->time*12)%3;arm=2;}
    else if(!r->grounded){row=r->vy<0?2:3;f=(int)(a->time*8)%2;arm=row==2?15:2;}
    else if(fabs(r->vx)>.15){row=1;f=(int)fmod(r->gait/3,6);arm=2;}
    bool aim=a->cam.aiming,flip=a->cam.aim_face<0;
    int tx=a->in.mx,ty=a->in.my;
    int ox=x+(flip?6:9)*z,oy=y+12*z;
    if(aim){
        double angle=atan2(ty-oy,fabs((double)(tx-ox)));
        arm=(int)round(angle*8/3.14159265)&15;
    }
    if(r->flight){
        int plume=x+(flip?12:3)*z;
        sprite(c,p,plume-8*z,y+16*z,z,9,(int)(a->time*16)%4,flip,false,0);
        glow(c,plume,y+20*z,12*z,0xffbe52,75);
    }
    int step=r->grounded&&r==&a->cam.pose?(int)round((a->cam.foot_y-r->y)*z):0;
    if(r->grounded)shade(c,x+3*z,y+20*z+step,10*z,z,0x081424,95);
    if(r->shield>30&&r->damage)ring(c,x+8*z,y+11*z,13*z,0x87dbff);
    bool flash=r->damage>0&&(a->prefs.reduced||(r->damage%5)<3);
    sprite(c,p,ox-(flip?7:8)*z,oy-10*z,z,8,arm,flip,flash,0);
    sprite(c,p,x,y,z,row,f,flip,flash,step);
    sprite(c,p,ox-(flip?7:8)*z,oy-10*z,z,7,arm,flip,flash,0);
    glow(c,x+(flip?5:11)*z,y+9*z,6*z,0x86fefe,68);
    if(unlocked(g,T_HARVEST)){
        int lamp=x+(flip?4:10)*z,top=y+5*z;
        box(c,lamp-z,top-z,4*z,3*z,0x172333);
        box(c,lamp,top-z,2*z,2*z,0xe69442);
        box(c,lamp,top,2*z,z,0xffffc9);
        glow(c,lamp+z,top,6*z,0xffc760,108);
    }
    if(aim&&r->tool&&abs(tx-ox)<c->w*2&&abs(ty-oy)<c->h*2){
        int n=(int)(hypot(tx-ox,ty-oy)/z);
        for(int i=5;i<n;i++){
            int u=ox+(tx-ox)*i/n,v=oy+(ty-oy)*i/n;
            shade(c,u-z/2,v-z/2,z,z,0x88fcff,(i+g->w.tick)%8==1?255:126);
        }
        glow(c,tx,ty,7*z,0x7efeff,143);
    }
}
static void draw_sites(App *a,Canvas *c,Pos begin,Pos end){
    Game *g=a->g;
    Pos x0=a->cam.left,y0=a->cam.top;
    for(Pos y=snap(y0);y<y0+c->h;y+=TILE)for(Pos x=begin;x<end;x+=TILE){
        Building *b=building_at(g,x,y);if(!b)continue;
        int u=(int)(x-x0),v=(int)(y-y0);
        bool run=b->status==WORKING&&!b->disabled;
        machine_art(c,b->kind,u,v,TILE,b->dir,b->level,b->kind==B_COMPUTER&&a->prefs.reduced?0:g->w.tick/30.,run,b->cargo.id);
        if(b->ghost){
            shade(c,u,v,TILE,TILE,0x12273d,156);border(c,u,v,TILE,TILE,0x6696a8);
        }else if(b->disabled)shade(c,u,v,TILE,TILE,0x070d1a,130);
        else if(b->status==NO_POWER||b->status==OVERHEAT||b->status==NEED_ROOM){
            if(a->prefs.reduced||g->w.tick%40<27){
                box(c,u+6,v-6,5,5,0x361d37);
                box(c,u+8,v-6,1,3,RED);px(c,u+8,v-2,RED);
            }
        }
        if(!b->ghost&&b->recipe==STATION_DISPATCH){
            // A tiny pair of rails distinguishes linked processors at a glance.
            box(c,u+10,v,6,5,0x091b31);
            box(c,u+11,v+1,4,1,CYAN);box(c,u+11,v+3,4,1,CYAN);
        }else if((b->status!=WORKING||a->in.alt)&&station_ready(b)){
            // Persistent finished goods marker. No pulse on fast belt lines.
            box(c,u+9,v,7,6,0x0b232d);
            Color co=b->status==FULL?GOLD:CYAN;
            line(c,u+10,v+2,u+12,v+4,co);line(c,u+12,v+4,u+15,v+1,co);
        }
        if((a->in.alt||a->overlay==ELECTRIC)&&(b->kind==B_SWITCH||b->kind==B_SENSOR)){
            int d=b->dir^2;
            int xx=u+8+dx[d]*(dx[d]<0?9:8),yy=v+8+dy[d]*(dy[d]<0?9:8);
            Color col=b->signal?GOLD:CYAN;
            border(c,xx-1,yy-1,3,3,col);
            px(c,xx-2*dx[d],yy-2*dy[d],col);
        }
        if(a->in.alt){
            int i=dx[b->dir],j=dy[b->dir];
            line(c,u+8+4*i,v+8+4*j,u+8+7*i,v+8+7*j,GOLD);
            px(c,u+8+6*i-j,v+8+6*j+i,GOLD);px(c,u+8+6*i+j,v+8+6*j-i,GOLD);
            if(b->recipe>=0&&b->recipe<recipe_count)icon(c,recipes[b->recipe].out.id,u+3,v+3,10);
        }
        if(b->target>0&&b->progress>0)box(c,u+1,v+15,bound((int)(14.*b->progress/b->target),1,14),1,CYAN);
    }
}
#if defined(__APPLE__) && !defined(TIMTECH_SERIAL_PAINT)
// Warnings extend above a tile, so each worker draws whole columns in
// top-to-bottom order. Give it a private clip to enforce disjoint writes.
enum { SITE_STRIP=4*TILE };
static void site_columns(void *context,size_t index){
    App *a=context;
    Canvas c=a->view;
    Pos begin=snap(a->cam.left)+(Pos)index*SITE_STRIP;
    Pos end=begin+SITE_STRIP,right=a->cam.left+c.w;
    clip(&c,(Rect){(int)(begin-a->cam.left),0,SITE_STRIP,c.h});
    draw_sites(a,&c,begin,end<right?end:right);
}
#endif
static void site_art(App *a){
    Game *g=a->g;Canvas *c=&a->view;
    if(!g->s.used)return;
    Pos x0=a->cam.left,y0=a->cam.top;
    if(a->overlay==ELECTRIC||a->in.alt){
        for(Pos y=snap(y0);y<y0+c->h;y+=TILE)for(Pos x=snap(x0);x<x0+c->w;x+=TILE){
            Building *b=building_at(g,x,y);if(!b||b->ghost||b->disabled||b->kind!=B_POLE)continue;
            for(int j=-6;j<=6;j++)for(int i=-6;i<=6;i++){
                Building *q=building_at(g,x+i*TILE,y+j*TILE);
                if(!q||q->network!=b->network||!q->kind||q->ghost||q->disabled)continue;
                line(c,(int)(x-x0)+8,(int)(y-y0)+4,(int)(x-x0)+8+i*TILE,(int)(y-y0)+4+j*TILE,0x78d6c0);
            }
        }
    }
#if defined(__APPLE__) && !defined(TIMTECH_SERIAL_PAINT)
    // Wiring and signal marks can cross column boundaries.
    else if(g->s.used>=128&&(size_t)c->w*c->h>=PARALLEL_PIXELS){
        size_t n=(x0+c->w-snap(x0)+SITE_STRIP-1)/SITE_STRIP;
        dispatch_apply_f(n,dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT,0),a,site_columns);
        return;
    }
#endif
    draw_sites(a,c,snap(x0),x0+c->w);
}

static void particles(App *a){
    Canvas *c=&a->view;Game *g=a->g;
    for(int i=0;i<MAX_FX;i++){
        Fx *f=&g->fx[i];
        if(f->life<=0||fabs(f->x-a->cam.x)>c->w||fabs(f->y-a->cam.y)>c->h)continue;
        int x=(int)round(f->x-a->cam.left),y=(int)round(f->y-a->cam.top);
        float alpha=f->life/f->total;
        dot(c,x,y,f->color,(int)(255*alpha));
        if(!f->kind&&alpha>.5){
            dot(c,x-(int)f->vx,y-(int)f->vy,f->color,108);
            glow(c,x,y,4,f->color,42);
        }
    }
    if(g->w.terrain==PLANET&&a->cam.top<5&&a->cam.top+c->h> -135){
        for(int i=0;i<62;i++){
            uint32_t h=scramble((unsigned)i*19221+g->w.seed);
            Pos u=div_floor(a->cam.left,593)*593+(h%593);
            if(u<a->cam.left)u+=593;
            int x=(int)(u-a->cam.left+4*cos(i+a->time*.48));
            int y=(int)(-((int)((h>>11)%75)+5)-a->cam.top+5*sin(i+a->time*.85));
            if(!inside(c->clip,x,y))continue;
            int alpha=bound((int)(90+116*sin(i+a->time*2)),0,200);
            dot(c,x,y,0xffeb94,alpha);
            if(alpha>167)glow(c,x,y,3,0xffce64,38);
        }
    }
}
static inline void expand_row(Color *restrict dest,const Color *src,int width,int z){
    int n=width/z;
    for(int i=0;i<n;i++)for(int k=0;k<z;k++)dest[i*z+k]=src[i];
    for(int i=n*z;i<width;i++)dest[i]=src[n];
}
static void magnify(Canvas *c,Canvas *source,const Painter *p,int z,int crop_x,int crop_y){
    if(z==1){
        memcpy(c->pixels,source->pixels,(size_t)c->w*c->h*sizeof(Color));
        return;
    }
    int first=crop_x?z-crop_x:0,w=c->w-first;
    for(int j=-crop_y;j<c->h;j+=z){
        int y=max_i(0,j);
        int line=(j+crop_y)/z;
        Color *row=c->pixels+c->w*y,*base=source->pixels+line*source->w,*src=base;
        for(int i=0;i<first;i++)row[i]=src[0];
        if(first)src++;
        // Constant repeat counts let the compiler vectorize the common zoom levels.
        if(z==2)expand_row(row+first,src,w,2);
        else if(z==3)expand_row(row+first,src,w,3);
        else if(z==4)expand_row(row+first,src,w,4);
        else expand_row(row+first,src,w,z);
        // Leave any later art (machines, light beams, particles) in front.
        for(int i=0;i<p->edge_count[line];i++){
            SkyEdge edge=p->edges[line*source->w+i];
            if(base[edge.column]!=edge.original)continue;
            int end=min_i(edge.column*z,c->w);
            for(int x=edge.column*z-crop_x;x<end;x++)row[x]=edge.behind;
        }
        for(int k=y+1;k<j+z&&k<c->h;k++)memcpy(c->pixels+k*c->w,row,c->w*sizeof(Color));
    }
}
static void circuit_marks(App *a,Painter *p){
    int z=a->cam.zoom;
    if(z<5||(z<7&&!a->in.alt&&a->overlay!=ELECTRIC))return;
    Canvas *c=&a->screen;
    for(int j=0;j<a->view.h;j++){
        const Cell *row=p->cells+(j+2)*p->pitch+2;
        for(int i=0;i<a->view.w;i++){
            Cell v=row[i];
            if(v.id!=M_DIODE&&v.id!=M_PUMP&&v.id!=M_SUNSTONE&&v.id!=M_SOLAR&&v.id!=M_MIRROR&&v.id!=M_COPY)continue;
            int x=i*z+z/2-a->cam.crop_x,y=j*z+z/2-a->cam.crop_y,s=(z-1)/2;
            if(v.id==M_MIRROR){
                int t=circuit_turn(v)?1:-1;
                line(c,x-s,y-s*t,x+s,y+s*t,0x31425b);continue;
            }
            int d=circuit_facing(v);
            if(d<0)continue;
            bool jam=(v.id==M_PUMP||v.id==M_COPY)&&circuit_setting(v)&&v.vy;
            if(jam)border(c,x-z/2,y-z/2,z,z,RED);
            Color ink=jam?RED:v.id==M_SOLAR&&!v.aux?WHITE:0x162034;
            for(int n=0;n<1+(v.id==M_DIODE&&circuit_setting(v)==GATE_CROSS);n++){
                int u=dx[d],w=dy[d],m=s-1;
                line(c,x-s*u,y-s*w,x+m*u,y+m*w,ink);
                line(c,x+m*u,y+m*w,x-m*w,y+m*u,ink);
                line(c,x+m*u,y+m*w,x+m*w,y-m*u,ink);
                d=(d+1)&3;
            }
        }
    }
}
static void draw_sky(void *context){
    App *a=context;
    Game *g=a->g;
    Canvas c=a->view;
    World *world=&g->w;
    Pos left=a->cam.left,top=a->cam.top,cy=top+c.h/2;
    float night=.14f+.84f*(1-sky_daylight(world->tick));
    if(world->terrain==PLANET&&cy>=LAND_TOP&&cy<LAND_BOTTOM){
        Pos zone=div_floor(left+c.w/2+LAND_STEP/2,LAND_STEP);
        int k=mod(zone,LAND_COUNT);
        Point site=land_site(world->seed,k,div_floor(zone,LAND_COUNT));
        land_sky(&c,left,top,world->seed,k,site,a->prefs.reduced?0:a->time,dawn_restored(g,k,div_floor(zone,LAND_COUNT)));
        return;
    }
    if(world->terrain!=PLANET||cy> -4900)
        sky(&c,left,top-(world->terrain==FLAT?64:0),world->seed,a->prefs.reduced?0:a->time,night,biome(world->seed,(Pos)a->cam.x),dawn_stars(g)>0,helios_on(g));
    if(world->terrain==PLANET&&cy<= -3800)
        belt_sky(&c,left,top,world->seed,a->prefs.reduced?0:a->time,g->s.p.crown_mask);
    orbit_sky(a);
}
// Sky pixels and the light map are independent until shade_band. Labs
// draw their background inside light_sources, one clipped band at a time.
static void prepare_layers(App *a,PaintPass *pass){
#if defined(__APPLE__) && !defined(TIMTECH_SERIAL_PAINT)
    if(pass->terrain!=EMPTY&&(size_t)pass->view.w*pass->view.h>=PARALLEL_PIXELS){
        dispatch_group_t group=dispatch_group_create();
        dispatch_group_async_f(group,dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT,0),a,draw_sky);
        lighting(a,pass);
        dispatch_group_wait(group,DISPATCH_TIME_FOREVER);
        dispatch_release(group);
        return;
    }
#endif
    if(pass->terrain!=EMPTY)draw_sky(a);
    lighting(a,pass);
}
void paint_world(App *a){
    Game *g=a->g;Painter *p=prepare_paint(a);
    Canvas *c=&a->view;
    int w=c->w,h=c->h;
    World *world=&g->w;
    Pos left=a->cam.left,top=a->cam.top;
    float night=.14f+.84f*(1-sky_daylight(world->tick));
    PaintPass pass={p,*c,left,top,world->tick,world->terrain,a->overlay,night};
    resolve_chunks(a,p);
    prepare_layers(a,&pass);
    paint_bands(&pass,shade_band);
    aim_robot(a);
    headlamp(a,p);
    if(world->terrain==PLANET&&llabs(left)<w+80&&llabs(top)<h+126)
        draw_hub(c,(int)-left,(int)-top,g->s.p.tier,a->time,g->s.p.won);
    site_art(a);
    if(a->g->placed[B_COMPUTER])hologram_draw(a);
    if(a->g->placed[B_ELEVATOR])lift_fx(a);
    flotilla_draw(a);
    particles(a);
    magnify(&a->screen,c,p,a->cam.zoom,a->cam.crop_x,a->cam.crop_y);
    robot(a,p);
    circuit_marks(a,p);
    if(a->overlay==BLOCKS||a->grid||(a->tool==BUILD&&a->panel==CLOSED&&a->page==RUNNING)){
        int step=a->overlay==BLOCKS?CH:TILE;
        int alpha=a->overlay==BLOCKS?100:48;
        for(int i=mod(-left,step)*a->cam.zoom-a->cam.crop_x;i<a->screen.w;i+=step*a->cam.zoom)
            shade(&a->screen,i,0,1,a->screen.h,0x89cee9,alpha);
        for(int j=mod(-top,step)*a->cam.zoom-a->cam.crop_y;j<a->screen.h;j+=step*a->cam.zoom)
            shade(&a->screen,0,j,a->screen.w,1,0x89cee9,alpha);
    }
}
