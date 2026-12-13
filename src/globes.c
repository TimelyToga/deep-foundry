#include "globes.h"
#include "lands.h"

#define TAU 6.283185307179586
enum { W = 320, H = 192, WRAP = 256 };
typedef struct {
    Color gas, flare, rim, night, moon;
    float tilt;
} Palette;

static const Palette worlds[] = {
    {0x204aa7,0x56eeff,0x8bfffa,0x10164a,0xffae7e,-.28f},
    {0x552d9e,0xfe96e1,0xb8eaff,0x211453,0x77bcff,.32f},
    {0x23578a,0xff67cb,0xd3ff79,0x101d43,0xff68a9,-.39f},
    {0x741639,0xff6d35,0xffb242,0x240e2b,0xef6943,.19f},
};

typedef struct {
    Canvas image;
    int k, x, y, r;
    Palette pal;
    uint32_t seed;
    float cs, sn, spin;
    double t, power;
    bool restored, lit;
} Scene;

// Cylindrical maps. The coastline, cloud deck and nebula turn at different speeds.
typedef struct { Color day, night; uint8_t cloud, emissive; } Surface;
static Surface earth[128][WRAP];
static uint8_t nebula[H][WRAP*2];
static int8_t lattice[64][64];

static float noise(float x, float y, int period) {
    int i = (int)floorf(x), j = (int)floorf(y);
    float u = x-i, v = y-j;
    u *= u*(3-2*u);
    v *= v*(3-2*v);
    int8_t *a = lattice[j&63], *b = lattice[(j+1)&63];
    int k = (i+1)&(period-1);
    i &= period-1;
    float p = a[i]+(a[k]-a[i])*u, q = b[i]+(b[k]-b[i])*u;
    return (p+(q-p)*v)/128;
}

static void maps(int k, uint32_t seed) {
    static int previous = -1;
    static uint32_t last;
    if (previous == k && last == seed) return;
    previous = k;
    last = seed;
    for (int y=0; y<64; y++) for (int x=0; x<64; x++)
        lattice[y][x] = (int)(hash2(x,y,seed)>>24)-128;
    for (int y=0; y<H; y+=2) for (int x=0; x<WRAP*2; x+=2) {
        float u = x/64.f, v = y/45.f;
        float g = noise(u,v,8), f = noise(u*2,v*2,16);
        float h = noise(4*u+f,4*v+g,32)+.42f*noise(8*u+g,8*v+f,64);
        float w = noise(16*u+h,16*v+g,64)+.45f*noise(32*u+h,32*v+f,64);
        nebula[y][x] = bound(128+69*g+53*f+46*h+23*w,0,255);
    }
    // Fill between gas samples. A little high-frequency detail on the
    // interpolated pixels keeps the dust granular at two-pixel scale.
    for (int y=0; y<H; y+=2) {
        for (int x=1;x<WRAP*2;x+=2)
            nebula[y][x]=(nebula[y][x-1]+nebula[y][(x+1)&511])/2;
    }
    for (int y=1; y<H; y+=2) {
        for (int x=0;x<WRAP*2;x++)
            nebula[y][x]=bound((nebula[y-1][x]+nebula[min_i(H-2,y+1)][x])/2+lattice[y&63][x&63]/13,0,255);
    }
    for (int y=0; y<128; y++) for (int x=0; x<WRAP; x++) {
        float u=x/32.f, v=y/27.f;
        float a=noise(u,v,8), b=noise(u*2,v*2,16);
        float d=noise(u*4+b*.6f,v*4+a*.8f,32), e=noise(u*8+b,v*8+d,64);
        float f=noise(2*u+.54f*a,2*v+.68f*b,16)+.44f*d+.2f*e;
        float h=a+.55f*f+.24f*b+.08f*e;
        float wind=noise(u+2,3*v+f*.52f,8)+.52f*noise(2*u,7*v+.66f*d,16)+.2f*e;
        Surface *p=&earth[y][x];
        p->cloud=bound(625*(wind-.51f),0,255);
        p->emissive=0;
        if (k==PELAGOS) {
            // Reefs in concentric shelves of turquoise and ultramarine.
            Color sea[]={0x102da5,0x075cc1,0x008cdf,0x08b7d5,0x04dfd2,0x50ffe1,0xeaffdf};
            int band=bound(3.2f+5*h,0,6);
            p->day=h>.81f?0x147f9c:h>.70f?0x28c7bc:sea[band];
            p->night=mix(0x090e43,0x0a5293,band*31);
            if (band==6&&h<.70f) p->night=0x33bebc;
            if (wind>.25f&&e>.23f) p->cloud=230;
        } else if (k==NIX) {
            float ridge=fabsf(f+.25f*a), cap=fabsf(v-2.34f);
            Color ice[]={0x573eb6,0x8871e5,0xb5a6ff,0xcfcaff,0xbeeaff,0xedffff,0xffffff};
            int band=bound(1+6*ridge+1.5f*cap+2*h,0,6);
            p->day=ridge<.06f?0x5265d2:ice[band];
            p->night=mix(0x21124b,0x7758bf,band*27);
            if (ridge<.026f) p->night=0x4faada;
        } else if (k==VIRIDIA) {
            Color forest[]={0x123678,0x056081,0x028983,0x029251,0x35bc39,0x92db32,0xe3fe60};
            int band=bound(4.2f+5*h+1.9f*d+1.15f*e,0,6);
            p->day=forest[band];
            p->night=mix(0x0e1037,0x12875c,band*19);
            if (f>.48f&&h>-.1f) {
                p->day=f>.84f?0xffacd0:f>.66f?0xff3792:0x99137d;
                p->night=f>.84f?0xe53fbb:0x691563;
            }
        } else {
            float melt=fminf(fabsf(h+.14f*d),.25f+fabsf(f));
            Color magma[]={0xffffa3,0xffbc21,0xff6114,0xe3330e,0x992632,0x50203a,0x2e1732};
            int band=bound(17*melt+e,0,6);
            p->day=band<6?magma[band]:mix(0x241229,0x854035,62+72*d+28*e);
            p->night=mix(p->day,0x160e25,band*32);
            p->cloud/=3;
            p->emissive=band<=3;
        }
    }
}

static void glint(Canvas *c, int x, int y, int radius, Color color) {
    glow(c,x,y,radius*2,color,70);
    for (int i=radius; i>0; i--) {
        int a=220-i*155/radius;
        dot(c,x,y+i,color,a);
        dot(c,x,y-i,color,a);
        if (i<=radius*2/3) {
            dot(c,x+i,y,color,a);
            dot(c,x-i,y,color,a);
        }
    }
    px(c,x,y,0xfffffa);
}

static void space(Scene *s) {
    Canvas *c=&s->image;
    Palette p=s->pal;
    Color ramp[256];
    for (int i=0;i<256;i++)
        ramp[i]=i<70?mix(0x040618,0x14103c,i*3):i<177?mix(0x111039,p.gas,(i-70)*2):
            mix(p.gas,p.flare,(i-177)*2);
    int drift=(int)fmod(s->t*1.45,512);
    for (int y=0; y<c->h; y++) {
        int j=y+H/2-s->y;
        for (int x=0; x<c->w; x++) {
            int u=(drift+x)&511;
            int n=nebula[j][u];
            float d=(y-s->y+(x-s->x)*(s->k==VIRIDIA?-.39f:.31f))*90.f/c->h+(.32f*n-40);
            float mist=1/(1+.0028f*d*d);
            int light=n*(.18f+.97f*mist)+48*mist-550/(6+fabsf(d-8));
            c->pixels[y*c->w+x]=ramp[bound(light,0,255)];
        }
    }
    for (int i=0;i<c->w*c->h/82;i++) {
        uint32_t h=scramble(s->seed+i);
        int x=((h&65535)+(int)fmod(s->t*(1+(i%4)),c->w))%c->w, y=(h>>16)%c->h;
        float twinkle=sin(s->t*(1+i%3)+i);
        if (i%27) dot(c,x,y,i%3?0xaccaff:p.flare,125+twinkle*85);
        else glint(c,x,y,3+twinkle,p.flare);
    }
    // The star grows hot enough to cast diffraction spikes across the system.
    int x=c->w*(s->k==NIX?.10f:.145f),y=c->h*(s->k==NIX?.15f:.26f);
    Color hot=s->lit?0xffda74:0xffad85;
    int size=s->lit?8:3;
    glow(c,x,y,size*6,hot,s->lit?120:66);
    glow(c,x,y,size*3,hot,104);
    disk(c,x,y,size,hot);
    disk(c,x,y,size-1,0xffffdf);
    glint(c,x,y,size*3+sin(2*s->t),0xfffcd4);
    if(s->lit) {
        for(int i=-c->w/2; i<c->w/2; i++)
            dot(c,x+i,y,0xffffc8,210-abs(i)*2);
    }
}

static void moon(Scene *s, int x, int y, int r, Color rock) {
    Canvas *c=&s->image;
    glow(c,x,y,2*r,rock,68);
    for (int j=-r; j<=r; j++) for (int i=-r; i<=r; i++) {
        int z=r*r-i*i-j*j;
        if (z<0) continue;
        float sunlight=(-.82f*i-.56f*j-.27f*sqrtf(z))/r;
        float crater=noise(i/4.f,j/3.f,64);
        Color a=mix(0x100d31,rock,18+crater*13);
        Color b=mix(rock,0xffefdb,122*sunlight+51*crater);
        px(c,x+i,y+j,mix(a,b,300*sunlight+crater*52));
    }
}

static void globe(Scene *s) {
    Canvas *c=&s->image;
    int r=s->r;
    float lon=WRAP+s->spin*WRAP/TAU, flow=fmod(2.35*s->t,WRAP);
    Palette p=s->pal;
    float inv=1.f/r;
    glow(c,s->x,s->y,1.58f*r,p.rim,105+95*s->power);
    for (int j=-r-5;j<=r+5;j++) for(int i=-r-5;i<=r+5;i++) {
        int x=s->x+i,y=s->y+j;
        float a=i*inv,b=j*inv, z2=1-a*a-b*b;
        float edge=-.82f*a-.57f*b;
        if(z2<0) {
            float dist=-z2*r*.5f;
            if(dist<5) dot(c,x,y,p.rim,(140+76*edge+36*s->power)/(1+dist*dist*.86f));
            continue;
        }
        float z=sqrtf(z2);
        float u=s->cs*a+s->sn*b,v=s->cs*b-s->sn*a;
        float longitude=atan2f(u,z)*WRAP/TAU+lon;
        int tx=(int)longitude&255;
        int ty=bound(64+asinf(fminf(1,fmaxf(-1,v)))*WRAP/TAU,0,127);
        Surface m=earth[ty][tx];
        float sun=edge+.31f*z;
        int brightness=bound(100+270*sun,0,255);
        Color col=mix(m.night,m.day,brightness);
        int cloud=earth[ty][(int)(longitude+flow)&255].cloud;
        if (cloud) col=mix(col,mix(p.night,s->k==PYRA?0xff8e31:0xf2ffff,brightness),cloud*3/4);
        if(s->k==PELAGOS) {
            float spec=1-.53f*a-.35f*b+.77f*z;
            if (spec>1.952f) col=mix(col,0xbaffee,(spec-1.952f)*3300);
        }
        if (m.emissive) col=mix(col,0xffd510,36+32*sinf(3*s->t+ty*.35f));
        if(s->power>0&&sun<.22f) {
            uint32_t h=scramble((ty/4)*277+tx/4);
            if(h%160<s->power*38 && ((tx^ty)&1)) col=mix(col,0xffe792,170+(h&63));
        }
        Color air=mix(p.rim,0xffffff,180*sun);
        col=mix(col,air,(1-z)*(1-z)*(145+134*sun+58*s->power));
        if(z2*r<1.75f) col=mix(col,air,130+110*sun);
        px(c,x,y,col);
    }
}

// Orthographic projection of an inclined, thin belt of particles. Split at
// the plane of the sky so the globe obscures the far half of each orbit.
static void ice_ring(Scene *s, bool front) {
    Canvas *c=&s->image;
    int r=s->r;
    for(int y=-r;y<=r;y++) for(int x=-2*r;x<=2*r;x++) {
        float u=x*s->cs+y*s->sn, v=y*s->cs-x*s->sn;
        if((v>0)!=front) continue;
        float d=(u*u+14*v*v)/(r*r);
        if(d<1.54f || d>3.65f) continue;
        int f=(int)((sqrtf(d)-1.24f)*100);
        if((f>=43&&f<48) || (f>=56&&f<64)) continue;
        Color col=f<12?0x9573ed:f<23?0xbaaaff:f<34?0xcad6ff:f<43?0xf7f6ff:0xffb7f8;
        int a=f<12?70:f<43?165:f>=64?173:106;
        if(f==22||f==35||f==42||f==49) col=0xffffff;
        if(!front&&y>0) col=mix(col,0x271548,150);
        dot(c,x+s->x,y+s->y,col,a);
    }
}

static void orbit(Scene *s, bool front) {
    Canvas *c=&s->image;
    if (s->k==NIX) ice_ring(s,front);
    int r=s->r, n=s->k==NIX?410:s->k==PELAGOS?480:160;
    for(int i=0;i<n;i++) {
        uint32_t h=scramble(i+98365);
        float f=(h&1023)/1024.f;
        float d=r*(1.29f+.61f*f);
        float angle=TAU*((h>>10)/4194304.f)+fmod(s->t*(.27-.11*f),TAU);
        float sa=sinf(angle), ca=cosf(angle);
        if((sa>0)!=front) continue;
        if (s->k==NIX && ((f>.58f&&f<.67f)||(f>.82f&&f<.96f))) continue;
        float u=ca*d, v=sa*d*.26f;
        if (s->k!=NIX) v+=r*.23f*(f-.5f);
        int x=s->x+(int)roundf(u*s->cs-v*s->sn), y=s->y+(int)roundf(v*s->cs+u*s->sn);
        Color col=mix(s->pal.flare,s->pal.rim,(h>>12)&255);
        if(s->k==NIX) {
            dot(c,x,y,0xeeffff,140+(h%96));
        } else if (s->k==PELAGOS) {
            if(i%49==0) {
                int rad=max_i(1,(int)(r*f*.084f));
                disk(c,x,y,rad,0x035398);
                ring(c,x,y,rad,0x16d9e6);
                px(c,x-rad/2,y-rad/2,0xeeffff);
            } else dot(c,x,y,col,40+h%120);
        } else if(i%15==0) {
            glow(c,x,y,3,col,116);
            px(c,x,y,col);
            px(c,x+1,y,s->pal.flare);
        } else dot(c,x,y,col,95+(h%146));
    }
}

// A small radial skyline anchored to the same longitude as the terrain.
// The tip of a tall tree can be visible before its root clears the limb.
typedef struct {
    Canvas *c;
    float x, y, dx, dy;
    int light;
} Site;

static void stroke(Site g, int a, int b, int u, int v, Color col) {
    line(g.c,roundf(g.x+b*g.dx-a*g.dy),roundf(g.y+b*g.dy+a*g.dx),
         roundf(g.x+v*g.dx-u*g.dy),roundf(g.y+v*g.dy+u*g.dx),col);
}

static void towers(Site g, int h, int k, int tick) {
    bool ice=k==NIX;
    int r=h+3, width=max_i(2,h/4);
    Color side=mix(ice?0x302080:0x09226a,ice?0x8464db:0x0573b2,g.light);
    Color face=mix(ice?0x7750e6:0x0485be,ice?0xffdfff:0x52ffed,g.light);
    int sign=g.dx>g.dy?-1:1;
    for(int y=-r;y<=r;y++) for(int x=-r;x<=r;x++) {
        float u=sign*(x*g.dy-y*g.dx), v=x*g.dx+y*g.dy;
        int i=(int)roundf(u/width);
        if(abs(i)>2||v< -1) continue;
        float a=u-i*width;
        int top=h*(i==0?10:i==1?4:i==-1?7:3)/10;
        if(v>top) continue;
        Color col;
        if(k==PYRA) {
            col=a<-.22f*width?0x983123:0x1a0d24;
            if(top-v<1) col=0xffb32e;
            else if(a>0&&((int)(v+top)%3==0)) col=0xff5c0e;
        } else {
            if((top-v)<fabsf(a)*2) continue;
            col=a<0?side:face;
            if(top-v<width || a>.32f*width) col=0xe2ffff;
        }
        px(g.c,(int)g.x+x,(int)g.y+y,col);
    }
    if(k==PYRA) {
        int x=roundf(g.x+h*g.dx),y=roundf(g.y+h*g.dy);
        glow(g.c,x,y,5,0xff6313,130);
        px(g.c,x,y,0xfff592);
        for (int j=0;j<5;j++) {
            int d=(tick+j*3)%10;
            dot(g.c,x-1+j%3+d*g.dx,y+d*g.dy,0xffba34,235-21*d);
        }
    }
}

static void tree(Site g, int h, int odd) {
    Color dark=odd?0x63094f:0x064641;
    Color leaf=odd?0xec1682:0x77d91f;
    Color sun=odd?0xffb5db:0xf6ff77;
    stroke(g,0,-2,0,h,0x291238);
    stroke(g,1,-1,1,h,0x6c3561);
    // Three spreading branches, each with several clumps of foliage.
    for (int i=-1;i<=1;i++) {
        int u=i*h/2, v=h*(i?7:9)/10;
        stroke(g,0,h/3,u,v,0x291238);
        int x=roundf(g.x+v*g.dx-u*g.dy), y=roundf(g.y+v*g.dy+u*g.dx);
        int r=max_i(1,h/3);
        disk(g.c,x,y,r+1,dark);
        disk(g.c,x,y,r,mix(dark,leaf,100+g.light/2));
        disk(g.c,x-r/3,y-r/2,max_i(1,r*2/3),mix(dark,leaf,140+g.light/2));
        px(g.c,x-r/3,y-r,mix(leaf,sun,100+g.light/2));
        px(g.c,x+r/2,y-r/2,leaf);
    }
}

static void skyline(Scene *s, bool front) {
    for(int i=0;i<32;i++) {
        uint32_t q=scramble(0x4f322u+i);
        float angle=TAU*(i%8+(i/8)*.36)/8-s->spin;
        float lat=(i/8-1.5f)*.57f+.002f*((int)(q&127)-64);
        float z=cosf(angle)*cosf(lat);
        if ((z>=0)!=front||z<-.64f) continue;
        float u=sinf(angle)*cosf(lat), v=sinf(lat);
        float dx=u*s->cs-v*s->sn,dy=u*s->sn+v*s->cs;
        float x=s->x+dx*s->r,y=s->y+dy*s->r;
        int light=bound(110-200*dx-160*dy,0,255);
        Site g={&s->image,x,y,dx,dy,light};
        int h=(.14f+.013f*((q>>8)%10))*s->r;
        if (s->k==NIX ? i%4 : s->k==VIRIDIA ? i%5==2 : i%2) continue;
        h=(int)((h+1)*(1-.9f*z*z));
        if (s->k==VIRIDIA) h=min_i(h,s->r/5);
        if (h<4) continue;
        if (s->k==VIRIDIA) tree(g,h,i%3==0);
        else towers(g,h,s->k,(int)fmod(s->t*12,10)+i);
        if(s->power*32>i && front) {
            int tip=h+2;
            int tx=roundf(x+dx*tip),ty=roundf(y+dy*tip);
            glow(g.c,tx,ty,5,0xffba31,125);
            px(g.c,tx,ty,0xffffbe);
        }
    }
}

void globe_art(Canvas *c, Rect r, int k, Pos system, double time, int completed, double progress) {
    if((unsigned)k>=LAND_COUNT || r.w<1 || r.h<1) return;
    static Color pixels[H*W];
    int scale=max_i(2,max_i((r.w+W-1)/W,(r.h+H-1)/H));
    int w=(r.w+scale-1)/scale,h=(r.h+scale-1)/scale;
    Canvas image={pixels,w,h,{0,0,w,h}};
    Palette pal=worlds[k];
    bool restored=completed&(1<<k);
    Scene scene={
        .image=image,.k=k,.x=w/2,.y=h/2,.r=max_i(1,min_i(h*.399f,w*.211f)),.pal=pal,
        .seed=hash2(system,k,5437),.cs=cosf(pal.tilt),.sn=sinf(pal.tilt),
        .spin=fmod(time*.13,TAU),.t=time,.power=restored?1:clamp(progress,0,1),
        .restored=restored,.lit=(completed&15)==15
    };
    Scene *s=&scene;
    maps(k,s->seed);
    space(s);
    int mx=w*.86f+s->r*.1*sin(time*.23),my=h*(k==NIX||k==PYRA?.23:.72)+s->r*.05*cos(time*.23);
    moon(s,mx,my,max_i(2,s->r/(k==VIRIDIA?3:4)),pal.moon);
    if (k==PELAGOS||k==NIX) moon(s,mx+s->r/3,my-s->r/4,max_i(1,s->r/11),pal.rim);
    orbit(s,false);
    skyline(s,false);
    globe(s);
    skyline(s,true);
    orbit(s,true);
    if (s->restored) {
        for(int i=0;i<7;i++) {
            double phase=time*.28+i*TAU/7;
            float d=s->r*1.09f;
            glint(&s->image,s->x+d*cos(phase),s->y+d*sin(phase),4+2*sin(time*3+i),0xffd760);
        }
    }
    Rect a=c->clip;
    int left=max_i(a.x,r.x),right=min_i(a.x+a.w,r.x+r.w);
    int top=max_i(a.y,r.y),end=min_i(a.y+a.h,r.y+r.h);
    for (int j=top;j<end;j++) {
        Color *row=pixels+(j-r.y)/scale*w;
        Color *dst=c->pixels+j*c->w;
        for(int i=left;i<right;i++) dst[i]=row[(i-r.x)/scale];
    }
}
