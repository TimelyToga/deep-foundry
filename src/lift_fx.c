#include "lift_fx.h"
#include "lift.h"

// A lift occupies a single tile. Its cable can extend into clear space
// above it, but never through a roof, another machine, or a planned site.
// Tiles are aligned to chunks, so each scanline lives in a single chunk.
static int clearance(Game *g,const Building *b,int height){
    const Chunk *chunk=NULL;
    for(int i=0;i<height;i++){
        Pos y=b->y-1-i;
        if(i%TILE==0){
            if(building_at(g,b->x,y))return i;
            chunk=world_probe(&g->w,div_floor(b->x,CH),div_floor(y,CH));
            if(!chunk||!chunk->c)return i;
        }
        const Cell *row=chunk->c+index_in(b->x,y);
        for(int j=0;j<TILE;j++)
            if(mat[row[j].id].state!=GAS)return i;
    }
    return height;
}

static void gate(Canvas *c,int x,int y,int energy,Color light){
    for(int side=-1;side<=1;side+=2){
        int u=x+(side<0?-6:5);
        box(c,u-1,y-16,3,16,0x0e172e);
        box(c,u,y-15,1,15,0x6989a4);
        for(int i=0;i<3;i++){
            int v=y-i*4-3;
            line(c,u,v,u-side*3,v+3,0x142447);
            px(c,u-side,v+1,0x7490a8);
            px(c,u,v,i<energy?light:0x22445c);
        }
        box(c,u-2,y-17,5,6,0x0b182b);
        box(c,u-1,y-16,3,3,0x5e7894);
        box(c,u-1,y-16,3,1,0xe6f7ff);
        box(c,u-1,y-13,3,1,0xf59b41);
        px(c,u,y-18,0xff855d);
        glow(c,u,y-18,4,0xff8156,84);
        box(c,u-side,y-15,1,3,light);
    }
}

// Ceramic passenger car with a gold pressure seal and a split engine bell.
static void carriage(Canvas *c,int x,int y,Color light){
    glow(c,x,y,13,light,101);
    for(int j=-8;j<=8;j++){
        int r=5-max_i(0,abs(j)-5);
        box(c,x-r,y+j,2*r,1,0x0d1830);
        box(c,x-r+1,y+j,2*r-2,1,j< -4?0xfff9e1:j<5?0xaabdd5:0x455e7f);
    }
    box(c,x-2,y-7,4,1,0xffc454);
    box(c,x-4,y-4,8,4,0x14233e);
    box(c,x-3,y-3,6,2,light);
    box(c,x-3,y-3,3,1,0xffffff);
    box(c,x-3,y,2,4,0xfaf5df);
    box(c,x+1,y,2,4,0x687f9e);
    box(c,x,y,1,4,0x344769);
    for(int u=x-6;u<=x+4;u+=10){
        box(c,u,y-2,2,7,0x14233e);
        box(c,u,y-1,2,3,0x657994);
        box(c,u,y-1,2,1,light);
        px(c,u,y+3,0xffbd66);
    }
    box(c,x-4,y+4,8,2,0xe56c2a);
    box(c,x-4,y+4,8,1,0xffc554);
    for(int u=x-3;u<=x+1;u+=4){
        box(c,u-1,y+6,4,3,0x0d1830);
        box(c,u,y+7,2,3,light);
        box(c,u,y+8,2,1,0xffffff);
        glow(c,u,y+10,5,light,129);
    }
}

static void draw_lift(App *a,const Building *b){
    Game *g=a->g;
    Canvas c=a->view;
    int x=(int)(b->x-a->cam.left)+8,y=(int)(b->y-a->cam.top);
    bool powered=lift_linked(g,(int)(b-g->s.buildings));
    int charge=g->s.p.sandbox?LIFT_CHARGE:bound(b->progress,0,LIFT_CHARGE);
    bool ready=powered&&charge==LIFT_CHARGE;
    Color light=ready?0x4dfbff:powered?0xffbc57:0x4f677f;
    if(!b->disabled){
        clip(&c,(Rect){x-8,y,TILE,TILE});
        box(&c,x-3,y+13,6,1,light);
        if(charge)box(&c,x-7,y+15,max_i(1,14*charge/LIFT_CHARGE),1,light);
        box(&c,x-1,y,2,3,light);
        if(powered)glow(&c,x,y+5,7,light,76);
    }
    if(y<=0)return;
    int h=clearance(g,b,y);
    if(h<4)return;
    clip(&c,(Rect){x-8,y-h,TILE,h});
    double ticks=g->w.tick+(a->paused?0:clamp(a->accum,0,1));
    enum { SPACING=144 };
    int phase=a->prefs.reduced?50:(int)fmod(ticks*1.2+48,SPACING);
    if(powered){
        for(int i=0;i<6;i++){
            Color halo=mix(0x4853ce,light,i*50);
            int alpha=12+4*i*i;
            shade(&c,x-8+i,y-h,1,h,halo,alpha);
            shade(&c,x+7-i,y-h,1,h,halo,alpha);
        }
        box(&c,x-2,y-h,4,h,0x152545);
        box(&c,x-1,y-h,2,h,light);
        for(int j=0;j<h;j++){
            int pulse=mod(j-phase,24);
            if(pulse<12)dot(&c,x-1,y-j-1,WHITE,252-20*pulse);
            if(pulse==0){
                glow(&c,x,y-j,6,light,110);
                box(&c,x-2,y-j,4,1,0xeeffff);
            }
        }
        // Start below the platform so each cabin emerges through the gate.
        if(ready)for(int j=phase-13;j-15<h;j+=SPACING)carriage(&c,x,y-j,light);
    }
    if(h>=18)gate(&c,x,y,powered?3*charge/LIFT_CHARGE:0,light);
}

void lift_fx(App *a){
    Game *g=a->g;
    if(!g->placed[B_ELEVATOR])return;
    Pos left=a->cam.left,top=a->cam.top;
    // Allow the station to scroll below the viewport while its car climbs.
    for(Pos y=snap(top);y<top+a->view.h+128;y+=TILE)
        for(Pos x=snap(left);x<left+a->view.w;x+=TILE){
            Building *b=building_at(g,x,y);
            if(b&&b->kind==B_ELEVATOR&&!b->ghost)draw_lift(a,b);
        }
}
