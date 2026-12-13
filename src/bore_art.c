#include "bore_art.h"
#include <inttypes.h>

// Rotate the section so cargo always moves to the right. Column zero is
// the front of the bore. Positive columns move back towards the crate.
static Point section(const BorePlan *q,int u,int v){
    switch(q->dir){
    case 0:return (Point){q->x+TILE-1-u,q->y+TILE-1-v};
    case 1:return (Point){q->x+v,q->y+TILE-1-u};
    case 2:return (Point){q->x+u,q->y+v};
    default:return (Point){q->x+TILE-1-v,q->y+u};
    }
}

static void strata_section(App *a,Rect r,const BorePlan *q,int ox,int oy,int scale,int skip){
    Canvas *c=&a->screen;
    World *w=&a->g->w;
    for(int i=(r.x-ox)/scale-1;ox+i*scale<r.x+r.w;i++){
        int u=i<0?i-skip:i;
        for(int v=(r.y-oy)/scale-1;oy+v*scale<r.y+r.h;v++){
            Point p=section(q,u,v);
            Chunk *ch=at(w,p.x,p.y);
            if(!ch)return;
            Id id=ch->c[index_in(p.x,p.y)].id;
            if(!id)continue;
            bool hit=mined(id)==q->item;
            uint32_t h=hash2(p.x,p.y,w->seed);
            Color rock=mix(UI_DARK,tint_of(id),hit?228:has(id,VEIN)?126:80);
            rock=mix(rock,hit?0xffe9b3:0x799ccc,h%(hit?89:39));
            int x=ox+i*scale,y=oy+v*scale;
            box(c,x,y,scale,scale,rock);
            if(hit&&(h&7)==0)box(c,x,y,scale-1,1,mix(rock,WHITE,145));
        }
    }
}

// The world sprite points down. Turn its 16x16 artwork into the side view.
static void auger(Canvas *c,int x,int y,int size,double time,bool running,int level){
    Color pixels[TILE*TILE]={0};
    Canvas sprite={pixels,TILE,TILE,{0,0,TILE,TILE}};
    machine_art(&sprite,B_DRILL,0,0,TILE,1,level,time,running,0);
    int scale=size/TILE;
    for(int j=0;j<TILE;j++)for(int i=0;i<TILE;i++){
        Color p=pixels[j*TILE+i];
        if(p)box(c,x+(TILE-1-j)*scale,y+i*scale,scale,scale,p);
    }
}

void draw_bore_line(App *a,Rect r,const BorePlan *q,Building *live){
    Canvas *c=&a->screen;
    Rect saved=c->clip;
    clip(c,r);
    int scale=bound((r.w-28)/112,4,6),size=TILE*scale;
    int x=r.x+r.w-3*size-26,mid=r.y+r.h/2+4,y=mid-size/2;
    int end=r.x+r.w,bottom=r.y+r.h;
    bool site=live||q->ore,terrain=site&&a->modal;
    bool running=live?live->status==WORKING:site;
    double t=a->prefs.reduced?0:live?a->g->w.tick/30.:a->time;
    Point front=section(q,0,8);
    int depth=q->ore?(int)((q->first.x-front.x)*dx[q->dir]+(q->first.y-front.y)*dy[q->dir]):0;
    int span=(x-r.x-24)/scale,skip=depth>span?depth-span/2:0;
    box(c,r.x,r.y,r.w,r.h,UI_DARK);
    if(site&&!a->g->w.io_error)strata_section(a,r,q,x,y,scale,skip);
    for(int i=x-size*6;i<end;i+=size){
        shade(c,i,r.y,1,r.h,BLUE,48);
        for(int j=y-size*4;j<bottom;j+=size){
            box(c,i-2,j,5,1,0x56708a);box(c,i,j-2,1,5,0x56708a);
        }
    }
    for(int j=y-size*4;j<bottom;j+=size)shade(c,r.x,j,r.w,1,BLUE,48);
    if(q->ore){
        int mark=x-(depth-skip)*scale+scale/2;
        int left=max_i(r.x+5,x-(q->depth-skip)*scale);
        int half=scale<<q->level;
        int lane=(int)((q->first.x-front.x)*dy[q->dir]-(q->first.y-front.y)*dx[q->dir]);
        int hit=mid+lane*scale+scale/2;
        for(int s=-1;s<=1;s+=2)box(c,left,mid+s*(half+2),x-left,1,GOLD);
        shade(c,left,mid-half,x-left,half*2,GOLD,55);
        for(int k=x-15+(int)fmod(t*32,15);k>=mark+10;k-=15){
            line(c,k-4,mid-3,k,mid,CYAN);line(c,k-4,mid+3,k,mid,CYAN);
        }
        for(int k=0;k<2;k++){
            int px=mark+(k?11:-11);
            box(c,px,hit-10,2,21,GOLD);
            box(c,px-3,hit,8,1,GOLD);
        }
        glow(c,mark,hit,23,GOLD,100);
        if(skip)for(int i=0;i<2;i++)
            line(c,x-12+i*5,mid+11,x-7+i*5,mid-11,WHITE);
        Rect tag={bound(mark-60,r.x+10,x-140),y-38,120,26};
        line(c,mark,hit-10,tag.x+60,tag.y+tag.h,GOLD);
        panel_box(c,tag,UI_DARK,0x8e6940);
        char dist[42];snprintf(dist,sizeof dist,"%d %s ahead",depth,depth==1?"cell":"cells");
        center(c,tag,BOLD,15,GOLD,dist);
        if(over(a,(Rect){r.x,r.y,r.w,r.h-46}))tip(a,name_of(q->item),"First target at X %" PRId64 ", Y %" PRId64 ", %d cells ahead. The view follows the direction of the belt.%s",
                q->first.x,q->first.y,depth,skip?" The break skips part of the shaft.":"");
    }else{
        center(c,(Rect){r.x+12,mid-22,x-r.x-24,44},BOLD,19,MUTED,site?"No targets left":"No site selected");
    }
    Id cargo=q->item;
    if(live){
        Building *belt=building_at(a->g,q->x-dx[q->dir]*TILE,q->y-dy[q->dir]*TILE);
        cargo=belt?belt->cargo.id:0;
    }
    const char *part[]={"Bore","Belt","Crate"};
    for(int n=0;n<3;n++){
        int u=x+n*size;
        Color ink=n==2?GREEN:CYAN;
        shade(c,u,y,size,size,terrain?ink:UI_DARK,terrain?36:215);
        if(!terrain){
            if(!n)auger(c,u,y,size,t,running,q->level);
            else machine_art(c,n==1?B_BELT:B_CRATE,u,y,size,0,0,t,running,n==1?cargo:0);
        }
        border(c,u,y,size,size,mix(UI_DARK,ink,130));
        line(c,u+size/2,y-13,u+size/2,y,ink);
        Rect callout={u+2,y-38,size-4,26};
        panel_box(c,callout,UI_DARK,mix(UI_DARK,ink,121));
        center(c,callout,BOLD,15,ink,part[n]);
    }
    shade(c,r.x,r.y,r.w,30,UI_DARK,222);
    const char *dir[]={"EAST","SOUTH","WEST","NORTH"};
    text(c,r.x+12,r.y+7,BOLD,15,CYAN,site?dir[q->dir]:"LINE PREVIEW");
    if(site){
        char coords[78];
        snprintf(coords,sizeof coords,"X %" PRId64 "    Y %" PRId64,q->x,q->y);
        right_text(c,end-12,r.y+7,MONO,width(MONO,15,coords)>r.w-110?12:15,WHITE,coords);
        if(button(a,(Rect){r.x+11,bottom-41,132,30},terrain?"Show machines":"Show terrain",CYAN,terrain))
            a->modal=!a->modal;
        shade(c,end-size-24,bottom-40,size+14,31,UI_DARK,200);
        right_text(c,end-17,bottom-37,BOLD,14,WHITE,"16 cells");
        box(c,end-17-size,bottom-16,size,1,WHITE);
        for(int j=0;j<=4;j++)box(c,end-17-j*size/4,bottom-20,1,6,WHITE);
    }
    border(c,r.x,r.y,r.w,r.h,UI_EDGE);
    c->clip=saved;
}
