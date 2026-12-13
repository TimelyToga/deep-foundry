#include "grid_art.h"

// A fixed dawn-to-dawn axis keeps the curve stationary when time is running.
// World tick zero is noon. Each column samples the same light as the factory.
static int phase(int col,int span){
    return (col*GRID_CYCLE/span+3*GRID_CYCLE/4)%GRID_CYCLE;
}

static void landscape(Canvas *c,Rect r){
    int base=r.y+r.h-1;
    const Color sky[]={0x7e4351,0x32577a,0x1e526c,0x375576,0x834452,0x2a2348,0x141d36,0x2a2348,0x7e4351};
    for(int i=0;i<r.w;i++){
        int u=8*i/(r.w-1),v=(8*i)%(r.w-1);
        Color hue=mix(sky[u],sky[min_i(8,u+1)],256*v/(r.w-1));
        box(c,r.x+i,r.y,1,r.h,hue);
    }
    for(int j=0;j<r.h;j++)
        shade(c,r.x,r.y+j,r.w,1,0x060e21,68+126*j/r.h);
    for(int i=0;i<r.w;i+=2){
        int n=hash2(i/16,23,38)%9, m=hash2(i/6,47,55)%4;
        box(c,r.x+i,base-4-n-m,2,5+n+m,0x122032);
        box(c,r.x+i,base-2-m,2,3+m,0x0c1829);
    }
    for(int i=0;i<r.w/11;i++){
        int x=r.x+r.w*55/100+hash2(i,0,88)%(r.w*38/100);
        int y=r.y+5+hash2(i,0,49)%(r.h-20);
        dot(c,x,y,WHITE,i%4?95:175);
        if(i%11==0){
            shade(c,x-2,y,5,1,BLUE,105);
            shade(c,x,y-2,1,5,BLUE,105);
        }
    }
    int x=r.x+r.w/4,y=r.y+18;
    glow(c,x,y,30,GOLD,80);
    disk(c,x,y,8,0xffb262);
    disk(c,x,y-1,7,0xffe4a6);
    x=r.x+3*r.w/4;
    glow(c,x,y,28,BLUE,50);
    disk(c,x,y,9,0xc9e6f9);
    disk(c,x+4,y-3,8,0x1b2946);
}

static void guide(Canvas *c,int x,int y,int w,int dash,Color color){
    for(int i=0;i<w;i+=dash+4)box(c,x+i,y,min_i(w-i,dash),2,color);
}

void solar_chart(App *a,Rect r,const GridWatch *q){
    Canvas *c=&a->screen;
    const Game *g=a->g;
    panel_box(c,r,UI_DARK,UI_EDGE);
    int now=(g->w.tick%GRID_CYCLE+GRID_CYCLE/4)%GRID_CYCLE;
    bool day=now<GRID_NIGHT;
    int seconds=((day?GRID_NIGHT:GRID_CYCLE)-now+29)/30;
    int x=r.x+14,y=r.y+11,right=r.x+r.w-14;
    char s[80],n[32];
    text(c,x,y-2,BOLD,21,WHITE,"Solar forecast");
    count_text(n,sizeof n,q->solar);
    textf(c,x+151,y,BOLD,17,GOLD,"Sun   %s W",n);
    guide(c,x+136,y+9,11,12,GOLD);
    count_text(n,sizeof n,q->demand);
    textf(c,x+312,y,BOLD,17,CYAN,"Load   %s W",n);
    guide(c,x+287,y+9,18,7,CYAN);
    snprintf(s,sizeof s,"%s in %d:%02d",day?"Dusk":"Dawn",seconds/60,seconds%60);
    right_text(c,right,y,BOLD,17,day?GOLD:BLUE,s);
    Rect plot={x+52,r.y+41,r.w-86,r.h-74};
    int span=plot.w-1,base=plot.y+plot.h-1;
    int peak=grid_solar(g,q,0),top=max_i(1,max_i(q->demand,peak)),height=plot.h-34;
    Rect saved=c->clip;
    clip(c,plot);
    landscape(c,plot);
    for(int j=1;j<=4;j++)
        shade(c,plot.x,base-height*j/4,plot.w,1,BLUE,45);
    for(int j=1;j<=3;j++)shade(c,plot.x+span*j/4,plot.y,1,plot.h,BLUE,56);
    int demand=base-(int)((int64_t)q->demand*height/top);
    int prev=base;
    for(int i=0;i<=span;i++){
        int col=plot.x+i,w=grid_solar(g,q,phase(i,span));
        int sy=base-(int)((int64_t)w*height/top);
        shade(c,col,sy,1,base-sy,GOLD,61);
        if(i){
            line(c,col-1,prev,col,sy,GOLD);
            line(c,col-1,prev-1,col,sy-1,0xffda83);
        }
        prev=sy;
    }
    if(q->demand)guide(c,plot.x,demand-1,plot.w,8,CYAN);
    int mark=plot.x+now*span/GRID_CYCLE;
    int sy=base-(int)((int64_t)q->solar*height/top);
    box(c,mark,plot.y,1,plot.h,WHITE);
    disk(c,mark,sy,5,UI_DARK);disk(c,mark,sy,3,WHITE);
    Rect tag={bound(mark-22,plot.x,plot.x+span-44),plot.y,44,20};
    panel_box(c,tag,WHITE,WHITE);center(c,tag,BOLD,14,UI_DARK,"NOW");
    if(over(a,plot)){
        int at=phase(a->in.mx-plot.x,span);
        int w=grid_solar(g,q,at),dt=((at+GRID_CYCLE-g->w.tick%GRID_CYCLE)%GRID_CYCLE+29)/30;
        int yy=base-(int)((int64_t)w*height/top);
        box(c,a->in.mx,plot.y,1,plot.h,GOLD);
        disk(c,a->in.mx,yy,4,GOLD);
        snprintf(s,sizeof s,"In %d:%02d   /   %d W solar",dt/60,dt%60,w);
        tip(a,s,"%d W %s at today's load, before fuel or banks. Assumes the same shade and upgrades.",
            abs(w-q->demand),w>=q->demand?"surplus":"short");
    }
    c->clip=saved;
    count_text(n,sizeof n,top);
    right_text(c,plot.x-9,base-height-8,BOLD,14,MUTED,n);
    right_text(c,plot.x-9,base-13,BOLD,14,MUTED,"0 W");
    const char *hours[]={"Dawn","Noon","Dusk","Midnight","Dawn"};
    for(int i=0;i<5;i++){
        int xx=plot.x+i*span/4;
        int w=width(BOLD,15,hours[i]);
        text(c,bound(xx-w/2,plot.x,right-w),base+8,BOLD,15,MUTED,hours[i]);
    }
}
