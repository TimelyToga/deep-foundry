#include "helios_art.h"

static const Color lights[]={0x76e7ff,0xcbb1ff,0xbafa78,0xff9971};
enum { PANELS=80 };
static const double turn=6.283185307179586;
static void point(int x,int y,int r,double a,int *u,int *v){
    double p=cos(a)*r,q=sin(a)*r*.36;
    *u=x+(int)round(p*.943+q*.333);
    *v=y+(int)round(q*.943-p*.333);
}

void helios_band(Canvas *c,int x,int y,int r,double t,int installed,int highlight,bool online,bool back){
    if(r<10)return;
    int scale=max_i(1,r/80),start=back?PANELS/2:0;
    double offset=t*.078;
    for(int i=start;i<start+PANELS/2;i++){
        double a=turn*i/PANELS,b=a+turn/PANELS;
        int j=mod(i-(int)floor(fmod(offset,turn)*PANELS/turn),PANELS),k=j/(PANELS/4);
        int u,v,xx,yy;
        point(x,y,r,a,&u,&v);
        point(x,y,r,b,&xx,&yy);
        bool built=installed&(1<<k);
        if(!built){
            if(r>=75)line(c,u,v,xx,yy,mix(0x162037,lights[k],k==highlight?100:41));
            continue;
        }
        int bright=(j+(int)(t*9))%10;
        Color edge=online?mix(0xffd38b,0xfffbdf,bright<2?240:41):lights[k];
        Color surface=mix(back?0x172337:0x384964,edge,bright<2?110:42);
        if(i%2)surface=mix(surface,0x0c1438,60);
        // Faceted collector plates with a lower armored rim and two rails.
        int gap=r<74?0:2*scale;
        for(int h=gap+scale;h>=-gap;--h)
            line(c,u,v+h,xx,yy+h,h>gap?0x101b32:h==-gap?edge:surface);
        if(r>=73){
            line(c,u,v+gap,xx,yy+gap,mix(0x102641,lights[k],148));
            line(c,u,v-gap,u,v+gap,0x141a3c);
            if(online)line(c,u,v,xx,yy,bright?0x75efff:0xfaffff);
            if(!(j%5))box(c,u-2*scale,v+gap+1,4*scale,scale,edge);
        }else if(j%3==0)px(c,u,v+1,0xfaffff);
    }
    for(int k=0;k<4;k++){
        double a=k*turn/4+turn/8+offset;
        if((sin(a)<0)!=back)continue;
        int u,v;
        point(x,y,r,a,&u,&v);
        int w=r<75?2:scale*5;
        bool built=installed&(1<<k);
        Color ink=built?lights[k]:k==highlight?0xd6986d:0x466283;
        if(built)glow(c,u,v,4*w,ink,145);
        if(r>=75){
            if(k==highlight)ring(c,u,v,w*2+4,ink);
            for(int s=-1;s<=1;s+=2){
                line(c,u,v,u+s*w,v+s*2*w,0x0c1732);
                box(c,u+s*w-w/2,v+s*2*w-w/2,w,w,mix(ink,0x172345,160));
                box(c,u+s*w-w/2,v+s*2*w-w/2,w,scale,ink);
            }
        }
        disk(c,u,v,w+2,0x10172a);
        disk(c,u,v,w,ink);
        if(built)disk(c,u-1,v-1,max_i(1,w/2),0xfff9db);
    }
}

void helios_star(Canvas *c,Rect r,double t,int installed,int highlight,float progress){
    Rect old=c->clip;clip(c,r);
    int x=r.x+r.w/2,y=r.y+r.h/2,s=min_i(r.w*42/100,r.h*81/100),core=s/3;
    bool lit=progress>=1.f;
    Color sun=lit?0xffb363:0x56dfff;
    for(int j=r.y;j<r.y+r.h;j+=2)
        box(c,r.x,j,r.w,2,mix(0x08162d,0x211c3b,191*(j-r.y)/r.h));
    for(int j=0;j<r.w*r.h/480;j++){
        unsigned h=hash2(j,57,2177);
        int u=r.x+h%r.w,v=r.y+((h>>12)%r.h);
        Color ink=mix(0x35456c,0xe0dfff,(h>>21)&127);
        int big=(h&31)==0;
        box(c,u,v,1+big,1+big,ink);
        if(big)glow(c,u,v,6,ink,68);
    }
    glow(c,x,y,2*s,lit?0xea366a:0x2f64e6,51);
    glow(c,x,y,s,lit?0xff884e:0x423af7,110);
    helios_band(c,x,y,s,t,installed,highlight,lit,true);
    glow(c,x,y,2*core,sun,180);
    for(int i=0;i<86;i++){
        double a=turn*i/86+.032*t;
        int n=core+3+(int)(core*(.22+.17*sin(i+1.9*t)+.13*cos(.43*i-t)));
        int dx=round(cos(a)*n),dy=round(sin(a)*n);
        line(c,x,y,x+dx,y+dy,mix(0x162650,sun,54+(i*7)%90));
    }
    // Each latitude rotates at a different speed. Quantize the surface so
    // that the bright corona stays legible against the metal collector.
    for(int j=-core;j<=core;j+=2)for(int i=-core;i<=core;i+=2){
        int d=core*core-i*i-j*j;
        if(d<0)continue;
        double z=sqrt(d),u=atan2(i,z)*core+t*(3.2+.9*sin(j*.073));
        double wave=sin(u*.26+j*.27+cos(j*.7-u*.12))+.65*sin(u*.31-j*.25)+.4*sin(u*.12+j*.68);
        int bright=(int)(134+wave*51+85*(1-z/core));
        Color ink=mix(lit?0xf55531:0x4591fa,lit?0xfff799:0x72fff6,bright);
        if(bright>185||z<core*.18)ink=mix(ink,0xfffee7,205);
        box(c,x+i,y+j,2,2,ink);
    }
    ring(c,x,y,core,0xfffbe3);
    for(int d=-s;d<=s;d++){
        int a=200-200*abs(d)/s;
        dot(c,x+d,y,0xfbfeff,a);dot(c,x+d,y+1,sun,a/2);
        if(abs(d)>core)dot(c,x,y+d*3/5,sun,a);
    }
    if(progress>0&&!lit){
        for(int i=0;i<progress*360;i++){
            double a=i*turn/360-turn/4;
            box(c,x+round(cos(a)*(core+11)),y+round(sin(a)*(core+11)),3,3,0xffe681);
        }
    }
    helios_band(c,x,y,s,t,installed,highlight,lit,false);
    c->clip=old;
}
