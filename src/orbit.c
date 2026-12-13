#include "app.h"
#include "procure.h"
#include "port.h"

static const Color glow_color[4]={GOLD,CYAN,LILAC,GREEN};
const char *module_name[4]={"Heliostat swarm","Deep resonators","Orbital freight","Clock array"};
static const char *desc[]={
    "Mirrors catch sunlight over the far side of Nacre. Solar panels keep producing power after sunset.",
    "Sound the rock beneath every bore. Each module adds the full base depth of its drill, including upgrades.",
    "Route cargo through low orbit. Expand every tank and extend the range of your suit and construction tools.",
    "Share a pulse between the planet's factories. Accelerate station recipes without increasing peak grid demand."
};

static void satellite(Canvas *c,int x,int y,Color col,bool large){
    int s=large?2:1;
    glow(c,x,y,s*8,col,72);
    box(c,x-5*s,y,11*s,s,0xe9e5c6);
    box(c,x-5*s,y-s,3*s,3*s,col);box(c,x+3*s,y-s,3*s,3*s,col);
    box(c,x-5*s,y-s,3*s,s,mix(col,WHITE,144));box(c,x+3*s,y-s,3*s,s,mix(col,WHITE,144));
    box(c,x-s,y-2*s,3*s,5*s,0x596882);box(c,x-s,y-s,3*s,2*s,WHITE);
    box(c,x,y-3*s,s,s,col);box(c,x,y+2*s,s,s,col);
}
void orbit_sky(App *a){
    Game *g=a->g;
    if(!g->s.p.won&& !g->s.p.sandbox)return;
    Canvas *c=&a->view;
    if(a->cam.top>0||a->cam.top<-2000||g->w.terrain==EMPTY)return;
    for(int k=0;k<4;k++){
        int n=g->s.p.orbital[k];
        for(int i=0;i<n;i++){
            double p=(i+.155*k)/n;
            int x=(int)fmod(500*p+(double)g->w.tick/(4+k)-fmod((double)a->cam.left/13,500)+500,500)-20;
            int y=15+k*9+(int)round(6*sin(x*.009+k));
            if(y+a->cam.top<-28)satellite(c,x,y,glow_color[k],false);
        }
    }
}
static void planet(App *a,Rect r,int selected){
    Canvas *c=&a->screen;Progress *p=&a->g->s.p;
    int x=r.x+r.w/2,y=r.y+r.h/2,rad=min_i(r.w/6,r.h/4);
    clip(c,r);
    box(c,r.x,r.y,r.w,r.h,0x071224);
    for(int i=0;i<450;i++){
        uint32_t q=scramble(i+71);
        dot(c,r.x+q%r.w,r.y+(q>>16)%r.h,0xc0ecff,61+i%144);
    }
    glow(c,x,y,rad*3,0x374c96,112);
    glow(c,x-rad/2,y-rad/2,rad*2,0x34bbca,80);
    double clock=a->prefs.reduced?0.:a->time;
    for(int back=1;back>=0;back--){
        for(int k=3;k>=0;k--){
            int radius=rad+17+((r.w/2-36-rad)*k/3);
            for(int i=0;i<800;i++){
                double t=i*.007854;
                if((sin(t)<0)!=back)continue;
                int u=round(cos(t)*radius),v=round(sin(t)*radius*.56-u*.25);
                dot(c,x+u,y+v,glow_color[k],k==selected?124:39);
            }
            for(int i=0;i<p->orbital[k];i++){
                double t=6.283185*i/p->orbital[k]+clock/(3.6+k*1.9)+k;
                if((sin(t)<0)!=back)continue;
                int u=round(cos(t)*radius),v=round(sin(t)*radius*.56-u*.25);
                satellite(c,x+u,y+v,glow_color[k],k==selected);
            }
        }
        if(!back)break;
        disk(c,x,y,rad+1,0x7bdcd9);
        for(int j=-rad;j<=rad;j+=2)for(int i=-rad;i<=rad;i+=2){
            int dist=i*i+j*j;
            if(dist>rad*rad)continue;
            double z=sqrt(rad*rad-dist),light=(z-i-j)/rad;
            double lon=atan2(i,z)*rad+clock*1.1;
            double field=sin(lon*.14+sin(j*.08)*1.5)+sin(j*.22+lon*.085)+.76*cos(j*.105+lon*.155);
            Color col=field>.32?field>1.46?0xb2dac2:0x49a89a:field>-.1?0x4cced0:0x3766a6;
            if(sin(j*.29+lon*.085+sin(lon*.08))+.64*cos(lon*.145+j*.19)>1.29)col=0xb7ddeb;
            col=mix(0x141d3a,col,(int)(light*171+40));
            if(light<0&&field>.39&&(hash2(i,j,73)&15)==0)col=GOLD;
            if(z<rad*.23)col=mix(col,0x9feaff,137);
            box(c,x+i,y+j,2,2,col);
        }
        ring(c,x,y,rad+1,0x80cdde);
    }
    clear_clip(c);
}
void orbit_panel(App *a,Rect r){
    if(a->sub==6&&port_open(a->g)){helios_panel(a,r);return;}
    if(a->sub==5&&port_open(a->g)){convoy_panel(a,r);return;}
    if(a->sub==4){dawn_panel(a,r);return;}
    if(a->sub==3){outpost_panel(a,r);return;}
    if(a->sub==2&&port_open(a->g)){port_panel(a,r);return;}
    if(a->sub){crown_panel(a,r);return;}
    Canvas *c=&a->screen;Game *g=a->g;Progress *p=&g->s.p;
    int left=(r.w*48)/100,margin=24,x=r.x+left+margin,w=r.w-left-margin;
    int k=bound(a->tab,0,3),sum=0;
    for(int j=0;j<4;j++)sum+=p->orbital[j];
    int h=r.h-202;
    planet(a,(Rect){r.x,r.y,left,h},k);
    text(c,r.x+14,r.y+14,BOLD,15,CYAN,"NACRE   /   LOW ORBIT");
    if(port_open(g)){
        Rect ring={r.x+157,r.y+h-46,left-330,35};
        if(button(a,ring,"Helios",GOLD,p->helios.running)){helios_view(a,-1);return;}
        if(over(a,ring))tip(a,"Helios","Connect four colonies around the second sun to power larger fleets, faster factories and brighter solar arrays.");
        if(button(a,(Rect){r.x+left-165,r.y+h-46,156,35},"Starport   >",CYAN,true)){
            port_view(a,-1);return;
        }
    }
    if(g->w.terrain==PLANET){
        Rect worlds={r.x+10,r.y+h-46,139,35};
        if(button(a,worlds,"Worlds   >",GOLD,false)){dawn_view(a,-1);return;}
        if(over(a,worlds))tip(a,"Distant worlds","Each class of interstellar ship reaches a new world. Restore four of them to light a second sun.");
    }
    Rect belt={r.x+left-165,r.y+7,156,32};
    if(button(a,belt,"Asteroid belt   >",GOLD,false)){
        crown_view(a,-1);return;
    }
    if(over(a,belt))tip(a,"The Crown","Build eight orbital sections with ore from the asteroid belt. Launch any satellite to begin.");
    char buf[148];
    snprintf(buf,sizeof(buf),"%02d / 64",sum);
    right_text(c,r.x+left-180,r.y+14,MONO,16,WHITE,buf);
    for(int i=0;i<4;i++){
        Rect q={r.x,r.y+h+10+i*49,left,43};
        Color col=glow_color[i];
        panel_box(c,q,k==i?mix(UI_SHEET,col,39):over(a,q)?UI_HOVER:UI_SHEET,k==i?col:UI_EDGE);
        satellite(c,q.x+22,q.y+21,col,false);
        text(c,q.x+44,q.y+11,BOLD,18,WHITE,module_name[i]);
        for(int j=0;j<16;j++)box(c,q.x+q.w-193+j*8,q.y+15,6,13,j<p->orbital[i]?col:0x394c62);
        snprintf(buf,sizeof(buf),"%2d",p->orbital[i]);
        right_text(c,q.x+q.w-17,q.y+12,MONO,16,col,buf);
        if(click(a,q))a->tab=i;
    }
    int n=p->orbital[k],y=r.y;
    Color col=glow_color[k];
    bool unlocked=p->won||p->sandbox;
    text(c,x,y,BOLD,15,col,unlocked?"FLEET ENGINEERING":"AFTER THE SIGNAL");
    text(c,x,y+23,BOLD,31,WHITE,module_name[k]);
    wrap(c,x,y+70,w,REG,19,MUTED,desc[k]);
    int note=y+145;
    switch(k){
        case 0:snprintf(buf,sizeof(buf),"Night output   %.2f%%  >  %.2f%%",n*6.25,min_i(n+1,16)*6.25);break;
        case 1:snprintf(buf,sizeof(buf),"Drill depth   %dx  >  %dx",1+n,1+min_i(n+1,16));break;
        case 2:snprintf(buf,sizeof(buf),"Storage   %dx  >  %dx      Reach   +96 cells",1+n,1+min_i(n+1,16));break;
        default:{
            int base=100*(1+ship_rank(g,FORGE));
            snprintf(buf,sizeof(buf),"Fabrication   %d%%  >  %d%%",base+25*n,base+25*min_i(n+1,16));break;
        }
    }
    panel_box(c,(Rect){x,note,w,43},UI_SHEET,UI_EDGE);
    fit(c,x+14,note+9,w-28,BOLD,20,col,n>=16?"All modules deployed":buf);
    Stack bill[4];
    int ticks=launch_cost(g,k,bill);
    if(ticks){
        int row=bound((r.h-326)/4,31,45);
        text(c,x,note+59,BOLD,15,WHITE,"PAYLOAD");
        right_text(c,x+w,note+59,BOLD,15,MUTED,p->sandbox?"SANDBOX":"AVAILABLE  /  REQUIRED");
        for(int i=0;i<4;i++){
            stack_row(a,(Rect){x,note+84+i*row,w,row},bill[i],true);
            if(a->panel!=ORBIT)return;
        }
    }
    Rect launch={x,r.y+r.h-46,w,46};
    if(p->launch){
        int mod=p->launch-1;
        snprintf(buf,sizeof(buf),"%s in transit     %ds",module_name[mod],(p->launch_left+29)/30);
        center(c,launch,BOLD,19,glow_color[mod],buf);
        bar(c,(Rect){x,launch.y-8,w,6},1-(float)p->launch_left/launch_cost(g,mod,bill),glow_color[mod]);
    }else if(!unlocked){
        if(button(a,launch,"Finish the Hub to open the shipyard",GOLD,false))open_panel(a,GUIDE);
    }else if(!ticks){
        action(a,launch,"Orbit complete",col,false);
    }else{
        bool ready=p->sandbox||afford(g,bill,4,1);
        snprintf(buf,sizeof(buf),ready?"Launch module %d   /   %ds":"Prepare payload for module %d   /   %ds",n+1,ticks/30);
        if(action(a,launch,buf,ready?col:CYAN,true)){
            if(ready)launch_module(g,k);else prepare_manifest(a,MAN_MODULE,k);
        }
    }
}
