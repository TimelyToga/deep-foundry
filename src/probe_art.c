#include "probe_art.h"
#include <inttypes.h>

// Keep both machine footprints on a single 16-cell grid. Read the world at
// drawing time so a cutaway always shows the actual rock under the plans.
static void strata_map(App *a,Rect r,Point site,Id raw,int cx,int cy,int scale){
    Canvas *c=&a->screen;
    World *w=&a->g->w;
    int nx=r.w/(2*scale)+2,ny=r.h/(2*scale)+3;
    for(int v=-ny;v<ny;v++)for(int u=-nx;u<nx;u++){
        Pos x=site.x+u,y=site.y+v;
        Chunk *chunk=at(w,x,y);
        if(!chunk)return;
        Id id=chunk->c[index_in(x,y)].id;
        if(!id)continue;
        int i=cx+u*scale,j=cy+v*scale;
        uint32_t h=hash2(x,y,w->seed);
        bool target=id==raw||(raw==M_COAL&&id==M_COAL_SEAM);
        if(a->focus&&u>=-TILE&&u<TILE&&v>=-TILE/2&&v<TILE/2)target=true;
        Color rock=mix(0x0d1c32,tint_of(id),target?210:has(id,VEIN)?124:68);
        rock=mix(rock,target?WHITE:0x9dc9ef,h%(target?103:27));
        box(c,i,j,scale,scale,rock);
        if((h&31)==3)box(c,i,j,scale,1,mix(rock,WHITE,target?140:40));
    }
}

// The pin may be off the map. Indicate the flight direction and the length
// of the local trip measured from the new depot's centre.
static void bearing(App *a,const ProbePlan *p,int x,int y){
    Canvas *c=&a->screen;
    double dx=p->pin.x-p->depot.x-8,dy=p->pin.y-p->depot.y-8,len=hypot(dx,dy);
    char s[72];
    snprintf(s,sizeof s,"Pin   %d / %d cells",(int)ceil(len),wing_reach(a->g));
    Rect plate={x,y,196,31};
    panel_box(c,plate,UI_DARK,UI_EDGE);
    fit(c,x+35,y+7,plate.w-43,BOLD,15,WHITE,s);
    x+=17;y+=15;
    ring(c,x,y,10,0x477283);
    if(len){
        dx/=len;dy/=len;
        int tipx=x+(int)round(8*dx),tipy=y+(int)round(8*dy);
        line(c,x-(int)(5*dx),y-(int)(5*dy),tipx,tipy,CYAN);
        for(int i=-1;i<=1;i+=2)
            line(c,x+(int)(i*5*dy),y-(int)(i*5*dx),tipx,tipy,CYAN);
    }else disk(c,x,y,3,CYAN);
    if(over(a,plate))tip(a,"Mining range","Flight distance from the new depot to the region pin at X %" PRId64 ", Y %" PRId64 ". The limit is %d cells.",p->pin.x,p->pin.y,wing_reach(a->g));
}

static void brackets(Canvas *c,Rect r,Color color){
    for(int i=0;i<2;i++)for(int k=0;k<2;k++){
        int x=r.x+i*(r.w-2),y=r.y+k*(r.h-2);
        box(c,x-10*i,y,12,2,color);
        box(c,x,y-10*k,2,12,color);
    }
}

static void projection(Canvas *c,int x,int top,int size,double t){
    int y=top-32+(int)(sin(t*2.7)*4);
    for(int i=y;i<top;i++){
        int spread=(size+4)*(i-y)/(top-y);
        shade(c,x-spread,i,spread*2,1,CYAN,24+(i-y)*38/(top-y));
    }
    for(int sign=-1;sign<=1;sign+=2){
        line(c,x,y,x+sign*(size+4),top,CYAN);
        line(c,x,y,x+sign*size/2,top,0x5b9baa);
    }
    glow(c,x,y-7,38,CYAN,92);
    icon(c,P_DRONE,x-25,y-34,50);
}

void draw_probe_site(App *a,Rect r,const ProbePlan *p){
    Canvas *c=&a->screen;
    Rect saved=c->clip;
    clip(c,r);
    int scale=bound((r.h+32)/66,3,6),size=scale*TILE;
    int cx=r.x+r.w/2,cy=r.y+r.h/2+11,top=cy-size/2;
    double t=a->prefs.reduced?0:a->time;
    bool sent=a->probe_sent,cut=p->located&&!sent&&a->focus;
    Point mid={p->depot.x+TILE,p->depot.y+TILE/2};
    box(c,r.x,r.y,r.w,r.h,UI_DARK);
    if(p->located&&!a->g->w.io_error)strata_map(a,r,mid,p->raw,cx,cy,scale);
    for(int i=-4;i<=4;i++){
        shade(c,cx+i*size,r.y,1,r.h,0x81cfe1,40);
        shade(c,r.x,top+i*size,r.w,1,0x81cfe1,40);
        for(int k=-4;k<=4;k++){
            int x=cx+i*size,y=top+k*size;
            box(c,x-2,y,5,1,0x50798b);box(c,x,y-2,1,5,0x50798b);
        }
    }
    if(p->located){
        for(int u=-4;u<4;u++)for(int v=-4;v<=4;v++){
            Building *b=building_at(a->g,mid.x+u*TILE,mid.y+v*TILE);
            if(b)machine_art(c,b->kind,cx+u*size,top+v*size,size,b->dir,b->level,t,b->fraction>0,0);
        }
    }
    if(!sent){
        projection(c,cx,top-5,size,t);
        if(!cut){
            shade(c,cx-size,top,2*size,size,UI_DARK,206);
            machine_art(c,B_DEPOT,cx-size,top,size,0,0,t,true,0);
            machine_art(c,B_GENERATOR,cx,top,size,0,0,t,true,0);
        }
    }
    for(int i=0;i<2;i++){
        int x=cx+(i-1)*size;
        Color color=i?GOLD:CYAN;
        if(cut)shade(c,x,top,size,size,color,44);
        border(c,x,top,size,size,mix(UI_DARK,color,140));
        brackets(c,(Rect){x-2,top-2,size+4,size+4},color);
        int left=i?cx+size+28:cx-size-128;
        line(c,i?cx+size:cx-size,cy,i?left:left+100,cy,color);
        panel_box(c,(Rect){left,cy-14,100,28},UI_DARK,mix(UI_DARK,color,134));
        center(c,(Rect){left,cy-14,100,28},BOLD,15,color,i?"Generator":"Depot");
    }
    Rect head={r.x+1,r.y+1,r.w-2,30};
    shade(c,head.x,head.y,head.w,head.h,UI_DARK,210);
    text(c,r.x+12,r.y+7,BOLD,15,CYAN,p->located?strata[layer(mid.y)]:"STATION BLUEPRINT");
    if(p->located){
        char s[100];
        snprintf(s,sizeof s,"X %" PRId64 "   Y %" PRId64,p->depot.x,p->depot.y);
        int sz=width(MONO,15,s)>r.w-165?11:15;
        right_text(c,r.x+r.w-12,r.y+7,MONO,sz,WHITE,s);
    }
    int bottom=r.y+r.h-12;
    if(p->located)bearing(a,p,cx-85,bottom-31);
    if(p->located&&!sent){
        if(button(a,(Rect){r.x+12,bottom-31,128,31},cut?"Show station":"Show terrain",CYAN,cut))
            a->focus=!cut;
    }else{
        panel_box(c,(Rect){r.x+12,bottom-29,127,29},UI_DARK,UI_EDGE);
        center(c,(Rect){r.x+12,bottom-29,127,29},BOLD,15,sent?GREEN:MUTED,sent?"Installed":"No site chosen");
    }
    int end=r.x+r.w-14;
    shade(c,end-size-5,bottom-25,size+10,27,UI_DARK,170);
    right_text(c,end,bottom-23,BOLD,14,WHITE,"16 cells");
    box(c,end-size,bottom-3,size,2,WHITE);
    for(int i=0;i<=4;i++)box(c,end-size*i/4,bottom-6,1,6,WHITE);
    border(c,r.x,r.y,r.w,r.h,UI_EDGE);
    c->clip=saved;
}
