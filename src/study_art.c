#include "study_art.h"

// The top of a square package projects to a diamond with a 2:1 slope.
static void lid(Canvas *c,int x,int y,int w,Color top,Color edge){
    for(int j=-w/2;j<=w/2;j++){
        int d=w-2*abs(j);
        box(c,x-d,y+j,d*2+1,1,top);
        box(c,x-d,y+j,2,1,edge);
        box(c,x+d-1,y+j,2,1,edge);
    }
}

static void chip(Canvas *c,int x,int y,int w,int h,Color top,Color side,Color edge){
    for(int i=-w;i<=w;i++){
        int v=y+(w-abs(i))/2;
        box(c,x+i,v,1,h,i<0?side:mix(side,0x010514,96));
        px(c,x+i,v+h,edge);
    }
    box(c,x,y+w/2,1,h,edge);
    lid(c,x,y,w,top,edge);
}

static void bank(Canvas *c,int x,int y,int side,int h,Color ink,int phase){
    int w=24;
    chip(c,x,y,w,h,0x334762,0x172335,0x587294);
    lid(c,x,y,w-4,0x0b162a,0x131f3c);
    for(int j=-8;j<=8;j+=4)line(c,x+j-6,y+j/2+3,x+j+6,y+j/2-3,0x6583a0);
    for(int i=0;i<4;i++){
        int u=x+side*(6+i*4);
        box(c,u,y+(w-abs(u-x))/2+3,2,h-6,0x0c1626);
    }
    for(int j=3;j<h-5;j+=7){
        for(int i=3;i<w-2;i++){
            int v=y+(w-i)/2+j;
            box(c,x-side*i,v,1,5,0x070d1a);
            bool lit=(j/7+phase)%4==0;
            if(i<7||i>10)box(c,x-side*i,v+1,1,2,i<7?(lit?0xffbc60:ink):mix(0x10182a,ink,lit?191:65));
        }
    }
}

void study_art(Canvas *c,Rect r,double seconds,int speed,bool working){
    Rect previous=c->clip;
    clip(c,r);
    int x=r.x+r.w/2,y=r.y+r.h*67/100,span=r.w/2;
    int phase=(int)(seconds*(working?8:3));
    Color ice=speed?0x4efbee:0x7aa0c9,spark=working?0x94ffd7:0xc39bff;
    box(c,r.x,r.y,r.w,r.h,0x070e1c);
    glow(c,x,y-7,span,0x183b61,200);
    for(int u=-span-r.h;u<span+r.h;u+=24){
        for(int s=-1;s<=1;s+=2)line(c,x+u,r.y,x+u+s*2*r.h,r.y+r.h,0x142941);
    }

    // Traces fan out between the memory towers. Pulses travel toward the die.
    for(int s=-1;s<=1;s+=2){
        for(int j=0;j<8;j++){
            int bend=50+j*9,offset=6*j-13;
            for(int i=15;i<span;i++){
                int v=y+offset-max_i(0,i-bend)/2;
                int d=(i+phase*4+29*j)%103;
                Color color=speed&&d<8?mix(ice,0x28476e,30*d):j%3==0?0x416690:0x224861;
                box(c,x+s*i,v,1,2,color);
            }
            disk(c,x+s*bend,y+offset,2,j%2?0x456688:0x7e9bc1);
        }
        for(int j=0;j<3;j++){
            int u=x+s*(63+25*j),v=r.y+15+j*9;
            bank(c,u,v,s,r.h*32/100-j*4,ice,phase+j+s);
        }
        for(int i=0;i<3;i++){
            int u=x+s*(span-16-12*i);
            chip(c,u,r.y+r.h-24-i*6,9,6,0x21304b,0x0c1626,0x536887);
            lid(c,u,r.y+r.h-25-i*6,4,ice,0x5594b4);
        }
    }
    int w=r.h/3+8;
    chip(c,x,y,w+6,9,0x101f3a,0x345079,0x7296b7);
    chip(c,x,y-5,w,6,0x1d4261,0x091328,ice);
    chip(c,x,y-9,w-7,4,0x0d213c,0x063653,0x5a8cae);
    lid(c,x,y-9,w-13,0x10364f,ice);
    glow(c,x,y-10,w,ice,speed?130:45);
    for(int i=-15;i<=15;i+=3){
        int v=y-13-abs(i)/2;
        int length=13+(i*i+phase*2)%18;
        shade(c,x+i,v-length,1,length,ice,95);
        dot(c,x+i,v-length-3,spark,200);
    }

    int cy=r.y+r.h/4+2+(int)(sin(seconds*2)*2),size=r.h/6;
    glow(c,x,cy+size/2,size*3,spark,speed?104:48);
    chip(c,x,cy,size,size,0x636ac1,0x47449c,spark);
    lid(c,x,cy,size-4,mix(spark,0xffffff,80),0xf0f2ff);
    for(int i=1;i<4;i++){
        int k=i*size/4;
        for(int s=-1;s<=1;s+=2){
            line(c,x+s*k,cy+(size-k)/2,x+s*k,cy+(size-k)/2+size,spark);
            line(c,x,cy+size/2+k,x+s*size,cy+k,spark);
            line(c,x+s*k,cy+(size-k)/2,x-s*(size-k),cy-k/2,0x8481d4);
        }
    }
    if(working){
        int i=phase%3+1;
        glow(c,x+size/2,cy+size*i/4,size,ice,140);
    }
    for(int i=0;i<20;i++)for(int s=-1;s<=1;s+=2)
        shade(c,x+s*(span-i-1),r.y,1,r.h,0x070e1c,200-10*i);
    c->clip=previous;
}
