#include "app.h"
#include "belt_world.h"

// Draw a reduced copy of a world view. Average up to four taps so a bright
// wire or a one-cell tank wall survives the reduction.
static void thumbnail(Canvas *dst,Rect r,const Canvas *src,Rect crop){
    if(!src->pixels||!dst->pixels||r.w<1||r.h<1)return;
    for(int j=0;j<r.h;j++){
        int y1=crop.y+(4*j+1)*crop.h/(4*r.h),y2=crop.y+(4*j+3)*crop.h/(4*r.h);
        const Color *a=src->pixels+y1*src->w,*b=src->pixels+y2*src->w;
        for(int i=0;i<r.w;i++){
            int x1=crop.x+(4*i+1)*crop.w/(4*r.w),x2=crop.x+(4*i+3)*crop.w/(4*r.w);
            Color t=mix(mix(a[x1],a[x2],128),mix(b[x1],b[x2],128),128);
            px(dst,r.x+i,r.y+j,t);
        }
    }
}
enum { CARD_W=216,CARD_H=108 };
bool lab_card(App *a,int index,Rect r){
    Canvas *s=&a->postcards;
    if(!s->pixels&&!s->w){
        char path[4096];snprintf(path,sizeof(path),"%s/sprites/laboratory.png",a->assets);
        if(!load_png(path,&s->pixels,&s->w,&s->h)||s->w!=CARD_W||s->h!=LAB_COUNT*CARD_H){
            dispose(s);s->w=-1;
        }
    }
    if(!s->pixels)return false;
    thumbnail(&a->screen,r,s,(Rect){0,index*CARD_H,CARD_W,CARD_H});
    return true;
}
// A developer command builds the card sheet from the same scenes the player
// opens. The main menu never has to advance all the simulations on startup.
bool lab_catalog(App *a,const char *path){
    Canvas sheet=canvas(CARD_W,LAB_COUNT*CARD_H);
    if(!sheet.pixels)return false;
    resize_screen(a,1440,810);
    for(int i=0;i<LAB_COUNT;i++){
        new_game(a,2177,true,lab_terrain(i),i);
        int wait=lab_terrain(i)==FLAT?287:76;
        for(int k=0;k<wait;k++)tick_game(a->g,0,0,false);
        a->time=wait/30.;a->ui_off=true;
        begin_input(a);frame(a,0);
        int h=i==9?386:i==8?185:i>=10?181:189;
        int w=h*2;
        Rect center_={(a->view.w-w)/2,(a->view.h-h)/2,w,h};
        thumbnail(&sheet,(Rect){0,i*CARD_H,CARD_W,CARD_H},&a->view,center_);
    }
    bool ok=save_png(&sheet,path);dispose(&sheet);return ok;
}
void draw_prospect(App *a,Rect r,int site){
    Progress *p=&a->g->s.p;
    if(!a->prospect.pixels||a->prospect_seed!=a->seed||a->prospect_sector!=p->belt_sector||
       a->prospect_site!=site||a->prospect_mask!=p->crown_mask){
        // Generate a geological survey from the seed in an isolated world.
        // Scrolling through sectors must not wake, evict or dirty real mines.
        Game *g=calloc(1,sizeof(*g));
        if(!g)return;
        world_init(&g->w,a->seed,PLANET);
        g->s.p.sandbox=true;g->s.p.crown_mask=p->crown_mask;
        Point q=belt_site(a->seed,site,p->belt_sector);
        App scan={.g=g,.headless=true,.ui_off=true,.page=RUNNING,.panel=ORBIT,.time=2.4};
        memcpy(scan.assets,a->assets,sizeof scan.assets);
        scan.cam=(Camera){.zoom=1,.x=q.x,.y=q.y+148,.left=q.x-560,.top=q.y-204};
        scan.screen=canvas(1120,704);paint_world(&scan);
        dispose(&a->prospect);a->prospect=scan.screen;
        a->prospect_site=site;a->prospect_mask=p->crown_mask;
        a->prospect_sector=p->belt_sector;a->prospect_seed=a->seed;
        painter_destroy(&scan);game_free(g);free(g);
    }
    box(&a->screen,r.x,r.y,r.w,r.h,0x070e1d);
    Canvas *s=&a->prospect;
    int h=min_i(r.h,s->h*r.w/s->w),w=h*s->w/s->h;
    Rect card={r.x+(r.w-w)/2,r.y+(r.h-h)/2,w,h};
    thumbnail(&a->screen,card,s,(Rect){0,0,s->w,s->h});
    border(&a->screen,r.x,r.y,r.w,r.h,UI_EDGE);
}
