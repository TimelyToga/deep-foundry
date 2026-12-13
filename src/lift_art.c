#include "lift_art.h"

// Dawn over the night side. Project a scalloped band of city lights onto a
// curved horizon. The vertical scale compresses near the limb.
static int horizon(Rect r,int x){
    int dx=x-r.x-r.w*2/5;
    return r.y+r.h*68/100+dx*dx/(r.w*5);
}
static void skyway(Canvas *c,Rect r,double time){
    int sun=r.x+r.w*36/100,sy=horizon(r,sun);
    for(int x=r.x;x<r.x+r.w;x++){
        int edge=horizon(r,x);
        int heat=255-abs(sun-x)*600/r.w;
        Color dawn=mix(0x5272ed,0xff6d7d,heat);
        Color rim=mix(0x81ebff,0xffcb77,heat);
        for(int y=r.y;y<r.y+r.h;y++){
            int h=edge-y;
            uint32_t seed=hash2(x,y,821);
            int grain=(seed&15)-8;
            Color ink;
            if(h>=0){
                int a=max_i(0,255-h*340/r.h);
                ink=mix(0x090d26,dawn,a*a/288+grain);
                if(h<29)ink=mix(ink,rim,(29-h)*(29-h)/4);
                if(h<3)ink=mix(ink,0xfff5ee,250-72*h);
            }else{
                int z=(int)sqrt(-h*200);
                int u=x+(r.x+r.w/2-x)*z/1400;
                uint32_t land=hash2(u/13,z/10,6);
                int light=(hash2(u/5,z/3,34)&63)+(land&127);
                ink=mix(0x080e23,0x284288,grain+light/2);
                if(light>128&&seed%7<2)ink=mix(ink,0xffbd65,(seed>>9)&255);
                if(h> -32)ink=mix(ink,dawn,(32+h)*6+grain);
                if(h> -10)ink=mix(ink,rim,(10+h)*21);
            }
            px(c,x,y,ink);
        }
    }
    for(int j=0;j<r.w*r.h/365;j++){
        uint32_t s=scramble(j+139);
        int x=r.x+s%r.w,y=r.y+(s>>16)%r.h;
        if(y>horizon(r,x)-16)continue;
        Color star=(s&32)?0x91dfff:0xffdfcb;
        if(s%23==1){
            glow(c,x,y,9,0x66baff,88);
            box(c,x-2,y,5,1,star);box(c,x,y-2,1,5,star);
        }
        dot(c,x,y,0xffffff,(int)(160+90*sin(j+time*1.6)));
    }
    int x=r.x+r.w*68/100,y=r.y+r.h/5,d=r.h/11;
    glow(c,x,y,d*2,0x8a74fc,82);
    disk(c,x,y,d,0x242052);ring(c,x,y,d,0xb19aff);
    for(int i=-d;i<=d;i++){
        int h=(int)sqrt(d*d-i*i);
        int size=(h*(i+d))/(4*d)+1;
        box(c,x-h,y+i,size,1,0xb792ff);
        px(c,x-h,y+i,0xffcdee);
    }
    glow(c,sun,sy,89,0xff7674,117);
    glow(c,sun,sy,39,0xffc457,215);
    disk(c,sun,sy,8,0xfffbe0);
    glow(c,sun,sy,16,0xfffbe0,216);
    for(int i=-105;i<=105;i++)dot(c,sun+i,sy,0xfffbe6,255-abs(i)*2);
}

// A pair of braced pylons, each with a suspended transfer gate. Split
// the hoop into front and rear halves so the rail runs through the gate.
static void gate(Canvas *c,int x,int y,int floor,int side,Color co,bool front){
    int spine=x-side*24;
    if(!front){
        box(c,spine-5,c->clip.y,11,c->clip.h,0x081227);
        box(c,spine+side*4,c->clip.y,1,c->clip.h,co);
        for(int j=y-10;j<floor;j+=17){
            box(c,spine-4,j,8,3,0x596d86);
            box(c,spine-2,j+5,3,9,co);
        }
        for(int j=0;j<2;j++){
            int leg=spine+(j?18:-18);
            line(c,leg,y-45,leg,floor,0x203555);
            px(c,leg,y-46,0xff9888);
            for(int n=0;n<4;n++)line(c,leg+n,y+21,spine+n,y+45,0x091329);
            box(c,leg-3,y+13,7,floor-y,0x121b33);
            for(int k=y+16;k<floor;k+=13)box(c,leg-2,k,4,6,0x46607c);
            box(c,leg+side*2,y+19,1,floor-y,0x7592b1);
        }
        for(int j=-9;j<=9;j++){
            int w=37-2*max_i(0,abs(j)-4);
            box(c,spine-w,y+j,w*2,1,j< -6?0x97b4ca:j< -4?0x49617c:0x0b1527);
        }
        for(int j=-33;j<31;j+=6)box(c,spine+j,y+4,4,2,j%3?co:0xffcb83);
        glow(c,x,y,41,co,115);
    }
    for(int i=-28;i<=28;i++){
        int z=(int)sqrt(28*28-i*i),u=x+(front?-side:side)*z/2;
        box(c,u-5,y+i,11,1,0x071028);
        box(c,u-4,y+i,8,1,i%8?0x455d7c:0x09172b);
        box(c,u-4,y+i,2,1,0x8fadc4);
        box(c,u-1,y+i,3,1,co);
        if(i%9)px(c,u,y+i,0xdfffed);
    }
    for(int j=-1;j<=1;j+=2){
        int v=y+j*29;
        box(c,x-14,v-3,28,7,0x0b1024);
        box(c,x-9,v-3,18,1,0xaac4db);
        box(c,x-5,v-1,10,3,co);
        glow(c,x,v,12,co,139);
    }
}

static int rail(int y,int dx,int span,int rise){
    return y-rise*4*dx*(span-dx)/(span*span);
}
void lift_art(Canvas *c,Rect r,double time,Color from,Color to,bool express){
    Rect prev=c->clip;clip(c,r);
    skyway(c,r,time);
    int x=r.x+r.w/6,y=r.y+r.h*55/100,span=r.w-2*(x-r.x),rise=r.h*24/100;
    gate(c,x,y,r.y+r.h,1,from,false);
    gate(c,x+span,y,r.y+r.h,-1,to,false);
    for(int i=0;i<=span;i++){
        int v=rail(y,i,span,rise);
        Color co=mix(from,to,i*255/span);
        for(int j=-9;j<=9;j++)dot(c,x+i,v+j,co,103-11*abs(j));
        box(c,x+i,v-2,1,5,0x1c2847);
        px(c,x+i,v-3,co);px(c,x+i,v+3,co);
        px(c,x+i,v,express?0xe3ffff:0x657488);
        if(i%18<3)box(c,x+i,v-3,1,7,co);
    }
    int at=express?(int)(fmod(time*.22+.52,1.)*span):28;
    Color co=mix(from,to,at*255/span);
    if(express)for(int i=max_i(0,at-79);i<at;i++){
        int v=rail(y,i,span,rise);
        int a=255-3*(at-i);
        for(int j=-4;j<=4;j++)dot(c,x+i,v+j,co,a-23*abs(j));
    }
    glow(c,x+at,rail(y,at,span,rise),30,co,184);
    for(int i=-17;i<=17;i++){
        int u=x+at+i,v=rail(y,at+i,span,rise);
        int h=7-max_i(0,abs(i)-10)*5/7;
        box(c,u,v-h,1,h*2,0x10223c);
        box(c,u,v-h,1,3,0xf3f7ff);
        box(c,u,v+h-3,1,2,0x7991ba);
        if(i< -9||i==9)box(c,u,v-h,1,h*2,0xff8c47);
        if(i> -9&&i%5)box(c,u,v-2,1,3,co);
    }
    gate(c,x,y,r.y+r.h,1,from,true);
    gate(c,x+span,y,r.y+r.h,-1,to,true);
    c->clip=prev;
    border(c,r.x,r.y,r.w,r.h,0x506884);
}
