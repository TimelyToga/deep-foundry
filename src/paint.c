#include "app.h"
#include "drones.h"
#if defined(__APPLE__) && !defined(TIMTECH_SERIAL_PAINT)
#include <dispatch/dispatch.h>
#endif

typedef struct {uint8_t r,g,b,loss;} Light;
typedef struct Painter {
    Cell *cells;
    Light *lights;
    int pitch,lw,lh;
    Color *robot;
    int rw,rh;
} Painter;

// Workers see only the copied cells, render buffers and frame constants.
// dispatch_apply_f waits for every band, so the next pass sees complete rows.
enum { BAND_ROWS=8 };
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
    int count=(pass->view.h+BAND_ROWS-1)/BAND_ROWS;
#if defined(__APPLE__) && !defined(TIMTECH_SERIAL_PAINT)
    if((size_t)pass->view.w*pass->view.h>=96*1024){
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
    int w=(a->screen.w+a->cam.zoom-1)/a->cam.zoom,h=(a->screen.h+a->cam.zoom-1)/a->cam.zoom;
    if(w!=a->view.w||h!=a->view.h){
        dispose(&a->view);a->view=canvas(w,h);
        free(p->cells);free(p->lights);
        p->pitch=w+4;p->lw=(w+3)/4+2;p->lh=(h+3)/4+2;
        p->cells=malloc((size_t)p->pitch*(h+4)*sizeof(Cell));
        p->lights=malloc((size_t)p->lw*p->lh*sizeof(Light));
    }
    return p;
}
void painter_destroy(App *a){
    Painter *p=a->painter;if(!p)return;
    free(p->robot);free(p->cells);free(p->lights);free(p);a->painter=NULL;dispose(&a->view);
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
static inline void spread(Light *to,Light from,int d){
    to->r=max_i(to->r,from.r-d);
    to->g=max_i(to->g,from.g-d);
    to->b=max_i(to->b,from.b-d);
}
static inline int channels(Light light){return light.r|light.g|light.b;}
static void radiance(Painter *p,int x,int y,Color color,int power){
    if(x<0||y<0||x/4+1>=p->lw||y/4+1>=p->lh)return;
    light_at(&p->lights[(y/4+1)*p->lw+1+x/4],color,power);
}
static void light_sources(void *context,size_t band){
    const PaintPass *pass=context;
    const Painter *p=pass->p;
    int pitch=p->pitch,lw=p->lw;
    int first=band*BAND_ROWS,end=min_i(first+BAND_ROWS,pass->view.h);
    for(int j=first;j<end;j++){
        const Cell *row=p->cells+(j+2)*pitch+2;
        Light *l=p->lights+(j/4+1)*lw+1;
        int red_hot=max_i(460,ambient(pass->top+j)+35);
        for(int i=0;i<pass->view.w;i++){
            Cell v=row[i];
            if(v.id==M_AIR)continue;
            Light *f=&l[i/4];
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
    if(!g->s.p.sandbox&&fabs(g->s.bot.x-a->cam.x)<c->w &&fabs(g->s.bot.y-a->cam.y)<c->h)
        radiance(p,(int)(g->s.bot.x-a->cam.left),(int)(g->s.bot.y-a->cam.top)-11,0xffebc7,245);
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
            for(int i=pass?lw-2:1;i>0&&i<lw-1;i+=s){
                Light *f=l+i;
                Light side=f[-s],prev=f[-s*lw],left=f[-s*lw-1],right=f[-s*lw+1];
                if(!(channels(side)|channels(prev)|channels(left)|channels(right)))continue;
                int d=13+f->loss;
                spread(f,side,d);spread(f,prev,d);
                spread(f,left,d*7/5);spread(f,right,d*7/5);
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
static void read_pixels(App *a,Painter *p){
    int pitch=p->pitch;
    for(int j=0;j<a->view.h+4;){
        Pos y=a->cam.top+j-2;
        int h=min_i(a->view.h+4-j,CH-((int)y&63));
        for(int i=0;i<pitch;){
            Pos x=a->cam.left+i-2;
            int w=min_i(pitch-i,CH-((int)x&63));
            Chunk *c=at(&a->g->w,x,y);
            if(!c){for(int k=0;k<h;k++)memset(p->cells+(j+k)*pitch+i,0,w*sizeof(Cell));}
            else{
                Cell *q=c->c+index_in(x,y);
                for(int k=0;k<h;k++)memcpy(p->cells+(j+k)*pitch+i,q+k*CH,w*sizeof(Cell));
            }
            i+=w;
        }
        j+=h;
    }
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
    if(p->t>(rigid(id)&&!(flags&HOT)?red_hot:460))c=mix(c,0xff642b,bound((p->t-460)/4,0,214));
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
    int first=band*BAND_ROWS,end=min_i(first+BAND_ROWS,pass->view.h);
    for(int j=first;j<end;j++){
        const Cell *row=p->cells+(j+2)*s+2;
        Color *dest=pass->view.pixels+j*w;
        const Light *l=p->lights+(1+j/4)*p->lw+1;
        int depth=(int)clamp(top+j-(pass->terrain==FLAT?64:0),0,160);
        int dark=pass->terrain==EMPTY?0:bound((int)(pass->night*46)+depth*3/4,0,129);
        int red_hot=max_i(460,ambient(top+j)+35);
        for(int i=0;i<w;i++){
            dest[i]=shade_cell(row+i,s,(int)((left+i)&0x7fffff),(int)((top+j)&0x7fffff),dest[i],l[i/4],dark,pass->tick,pass->overlay,red_hot);
        }
    }
}
static void sprite(Canvas *c,Painter *p,int x,int y,int row,int frame,bool flip,bool flash){
    const Color *src=p->robot+frame*16+row*20*p->rw;
    for(int j=0;j<20;j++)for(int i=0;i<16;i++){
        Color v=src[j*p->rw+(flip?15-i:i)];
        if(v>>24)px(c,x+i,y+j,flash?mix(v,0xff6157,150):v&0xffffff);
    }
}
static void robot(App *a,Painter *p){
    Game *g=a->g;
    Robot *r=&g->s.bot;
    if(g->s.p.sandbox||fabs(r->x-a->cam.x)>a->view.w+32||fabs(r->y-a->cam.y)>a->view.h+32)return;
    Canvas *c=&a->view;
    int x=(int)round(r->x-a->cam.left)-8,y=(int)round(r->y-a->cam.top)-20;
    int f=(int)(a->time*4)%6,row=0,arm=1,bob=f==2||f==3;
    if(r->flight){row=5;f=(int)(a->time*12)%3;arm=2;bob=0;}
    else if(!r->grounded){row=r->vy<0?2:3;f=(int)(a->time*8)%2;arm=row==2?15:2;bob=0;}
    else if(fabs(r->vx)>.15){row=1;f=(int)(r->gait/3)%6;arm=2;bob=f==1||f==4;}
    bool aim=r->tool||(!a->in.ui&&a->page==RUNNING&&a->panel==CLOSED&&(a->in.left||a->in.right));
    bool flip=aim?a->wx<r->x:!r->facing;
    int ox=x+(flip?6:9),oy=y+12+bob;
    if(aim){
        double angle=atan2(a->wy-a->cam.top-oy,fabs((double)(a->wx-a->cam.left-ox)));
        arm=(int)round(angle*8/3.14159265)&15;
    }
    if(r->flight){
        int sx=x+(flip?12:3);
        sprite(c,p,sx-8,y+16,9,(int)(a->time*16)%4,flip,false);
        glow(c,sx,y+20,12,0xffbe52,75);
    }
    if(r->grounded)shade(c,x+3,y+20,10,1,0x081424,95);
    if(r->shield>30&&r->damage)ring(c,x+8,y+11,13,0x87dbff);
    bool flash=r->damage>0&&(r->damage%5)<3;
    sprite(c,p,ox-(flip?7:8),oy-10,8,arm,flip,flash);
    sprite(c,p,x,y,row,f,flip,flash);
    sprite(c,p,ox-(flip?7:8),oy-10,7,arm,flip,flash);
    glow(c,x+(flip?5:11),y+9,6,0x86fefe,68);
    if(aim&&r->tool&&fabs(a->wx-r->x)<c->w*2&&fabs(a->wy-r->y)<c->h*2){
        int tx=(int)(a->wx-a->cam.left),ty=(int)(a->wy-a->cam.top);
        int n=(int)hypot(tx-ox,ty-oy);
        for(int i=5;i<n;i++){
            int u=ox+(tx-ox)*i/n,v=oy+(ty-oy)*i/n;
            dot(c,u,v,0x88fcff,(i+g->w.tick)%8==1?255:126);
        }
        glow(c,tx,ty,7,0x7efeff,143);
    }
}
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
    for(Pos y=snap(y0);y<y0+c->h;y+=TILE)for(Pos x=snap(x0);x<x0+c->w;x+=TILE){
        Building *b=building_at(g,x,y);if(!b)continue;
        int u=(int)(x-x0),v=(int)(y-y0);
        bool run=b->status==WORKING&&!b->disabled;
        machine_art(c,b->kind,u,v,TILE,b->dir,b->level,g->w.tick/30.,run,b->cargo.id);
        if(b->ghost){
            shade(c,u,v,TILE,TILE,0x12273d,156);border(c,u,v,TILE,TILE,0x6696a8);
        }else if(b->disabled)shade(c,u,v,TILE,TILE,0x070d1a,130);
        else if(b->status==NO_POWER||b->status==OVERHEAT||b->status==NEED_ROOM){
            if(g->w.tick%40<27){
                box(c,u+6,v-6,5,5,0x361d37);
                box(c,u+8,v-6,1,3,RED);px(c,u+8,v-2,RED);
            }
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
// Display representative craft from the actual sortie. Cargo colour and
// progress come from the simulation. No world cells are read by this pass.
static void drones(App *a){
    Game *g=a->g;Canvas *c=&a->view;
    if(!g->s.p.tech[T_DRONES]||g->s.p.sandbox)return;
    for(int i=0;i<MAX_MARKS;i++){
        Wing *w=&g->s.p.wings[i];int dock=g->wing_dock[i];
        if(!w->drones||dock<0||dock>=g->s.used)continue;
        Building *base=&g->s.buildings[dock];
        if(base->kind!=B_DEPOT||base->ghost)continue;
        bool laden=w->cargo>0;
        if(!laden&&(w->hold||!w->recovered))continue;
        if(!laden&&g->wing_status[i]!=W_READY)continue;
        int n=min_i(5,1+w->drones/8);
        double u=(double)((g->s.p.elapsed+MAX_MARKS-i)%MAX_MARKS)/MAX_MARKS;
        if(!base->fraction)u=0;
        double t=laden?(w->travel-u)/max_i(1,w->flight):u;
        if(a->prefs.reduced)t=laden?.05:0;
        double ax=base->x+8-a->cam.left,ay=base->y-3-a->cam.top;
        double dx=w->source.x-base->x-8,dy=w->source.y-base->y+3;
        int side=(dx<0)^laden?-1:1;
        for(int j=0;j<n;j++){
            double f=clamp(t+(j*.033)*(laden?1:-1),0,1);
            double v=f*f*(3-2*f);
            double x=ax+dx*v+(j%2?1:-1)*5*j;
            double y=ay+dy*v-(64+4*j)*f*(1-f)-j*4+sin(g->w.tick*.3+j);
            if(x< -16||x>c->w+16||y< -16||y>c->h+16)continue;
            int l=(int)round(x),h=(int)round(y);
            Color co=laden?tint_of(mined(w->raw)):0x67eefe;
            glow(c,l,h,7,co,65);
            for(int k=0;k<6;k++)dot(c,l-side*(4+k),h,0x7bf7ff,240-36*k);
            box(c,l-4,h-1,9,3,0x132338);box(c,l-2,h-2,5,5,0x172244);
            box(c,l-3,h-1,7,1,0xe9edf3);box(c,l-2,h,5,1,0x5e7899);
            box(c,l+(side>0?1:-3),h,3,1,0x60fff0);
            box(c,l-1,h-2,2,1,0xffad59);
            if(laden){box(c,l-2,h+2,5,3,0x101c31);box(c,l-1,h+2,3,2,co);}
        }
    }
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
static void magnify(Canvas *c,Canvas *source,int z){
    if(z==1){
        memcpy(c->pixels,source->pixels,(size_t)c->w*c->h*sizeof(Color));
        return;
    }
    for(int j=0;j<c->h;j+=z){
        Color *row=c->pixels+c->w*j,*src=source->pixels+(j/z)*source->w;
        // Constant repeat counts let the compiler vectorize the common zoom levels.
        if(z==2)expand_row(row,src,c->w,2);
        else if(z==3)expand_row(row,src,c->w,3);
        else if(z==4)expand_row(row,src,c->w,4);
        else expand_row(row,src,c->w,z);
        for(int dy=1;dy<z&&j+dy<c->h;dy++)memcpy(row+dy*c->w,row,c->w*sizeof(Color));
    }
}
void paint_world(App *a){
    Game *g=a->g;Painter *p=prepare_paint(a);
    Canvas *c=&a->view;
    int w=c->w,h=c->h;
    World *world=&g->w;
    Pos left=a->cam.left,top=a->cam.top;
    float night=.14f+.84f*(1-sky_daylight(world->tick));
    bool lab=world->terrain==EMPTY;
    if(lab){
        for(int j=0;j<h;j++)box(c,0,j,w,1,mix(0x0c1427,0x132339,j*180/h));
        for(int i=mod(-left,16);i<w;i+=16)for(int j=mod(-top,16);j<h;j+=16)
            px(c,i,j,((left+i)%64==0&&(top+j)%64==0)?0x536170:0x27364c);
        glow(c,w/2,h/3,w/3,0x463971,32);
    }else sky(c,left,top-(world->terrain==FLAT?64:0),world->seed,a->time,night,biome(world->seed,(Pos)a->cam.x));
    orbit_sky(a);
    PaintPass pass={p,*c,left,top,world->tick,world->terrain,a->overlay,night};
    read_pixels(a,p);
    lighting(a,&pass);
    paint_bands(&pass,shade_band);
    if(world->terrain==PLANET&&llabs(left)<w+80&&llabs(top)<h+126)
        draw_hub(c,(int)-left,(int)-top,g->s.p.tier,a->time,g->s.p.won);
    site_art(a);
    drones(a);
    robot(a,p);
    particles(a);
    magnify(&a->screen,c,a->cam.zoom);
    if(a->overlay==BLOCKS||a->grid||(a->tool==BUILD&&a->panel==CLOSED&&a->page==RUNNING)){
        int step=a->overlay==BLOCKS?CH:TILE;
        int alpha=a->overlay==BLOCKS?100:48;
        for(int i=mod(-left,step)*a->cam.zoom;i<a->screen.w;i+=step*a->cam.zoom)
            shade(&a->screen,i,0,1,a->screen.h,0x89cee9,alpha);
        for(int j=mod(-top,step)*a->cam.zoom;j<a->screen.h;j+=step*a->cam.zoom)
            shade(&a->screen,0,j,a->screen.w,1,0x89cee9,alpha);
    }
}
