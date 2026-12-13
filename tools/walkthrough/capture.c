// Only the offline recorder pulls in the game's preview fixtures. No extra
// demo grants, keyboard events or file writes run in the player executable.
#define _DARWIN_C_SOURCE
#include "diagnostics.c"
#include <ctype.h>
#include <unistd.h>
enum { W=1440,H=714,HEIGHT=810,HZ=60,MAX_CUT=96 };
typedef struct {
    char id[40],chapter[60],source[40],key[60],line[512];
    int frames,first,section;
} Cut;
static Cut film[MAX_CUT];
static int cuts,total,at_frame;
static Canvas out;
static const char *base;
static FILE *legacy,*cue;
static int pointer_x,pointer_y,click_frame=-600;
static double ease(double p){p=clamp(p,0,1);return p*p*(3-2*p);}
static double between(double t,double from,double to){return ease((t-from)/(to-from));}
static void path(char *file,const char *leaf){snprintf(file,3072,"%s/%s",base,leaf);}
static void fx(int code){if(cue)fprintf(cue,"%d %d\n",at_frame,code);}
static void keyhit(App *a,SDL_Scancode k){
    send_key(a,k,true);send_key(a,k,false);fx(SND_CLICK);
}
static void type_letter(App *a,char ch){
    SDL_Event e={.type=SDL_TEXTINPUT};e.text.text[0]=ch;
    handle_input(a,&e);
}
static void mouse(App *a,int x,int y){
    SDL_Event e={.motion={.type=SDL_MOUSEMOTION,.x=x,.y=y}};
    handle_input(a,&e);
}
static void click_here(App *a,int x,int y){
    mouse(a,x,y);
    SDL_Event e={.button={.type=SDL_MOUSEBUTTONDOWN,.x=x,.y=y,.button=SDL_BUTTON_LEFT}};
    handle_input(a,&e);e.type=SDL_MOUSEBUTTONUP;handle_input(a,&e);
    pointer_x=x;pointer_y=y;click_frame=at_frame;
    fx(SND_CLICK);
}
static void park(App *a){mouse(a,4,146);}
static void open_scene(App *a,const char *id){
    a->in=(Input){0};
    if(!scene(a,id)){fprintf(stderr,"Missing %s\n",id);exit(2);}
    park(a);
}
static void aim(App *a,Pos x,Pos y){
    mouse(a,sx(a,x)+a->cam.zoom/2,sy(a,y)+a->cam.zoom/2);
}
static void stroke(App *a,bool down){
    Input *k=&a->in;
    k->lc=down&&!k->left;k->lu=!down&&k->left;k->left=down;
}
static void gold_action(App *a){
    Canvas *c=&a->screen;
    for(int y=H/2;y<H-16;y++){
        int run=0;
        for(int x=0;x<W;x++){
            run=c->pixels[y*W+x]==GOLD?run+1:0;
            if(run==128){click_here(a,x-64,y+15);return;}
        }
    }
    fprintf(stderr,"Primary action unavailable\n");
}
static void check(App *a,int k){
    Game *g=a->g;
    Progress *p=&g->s.p;
    const char *id=film[k].id;
    int built=0;
    for(int j=1;j<B_COUNT;j++)built+=g->placed[j];
    fprintf(stderr,"%-9s frame %5d tick %5u menu %2d, sites %d, plans %d, depots %d\n",
            id,at_frame,g->w.tick,a->panel,built,g->plans,g->placed[B_DEPOT]);
#define CHECK(name,x) if(!strcmp(id,name)&&!(x)){fprintf(stderr,"Missed %s: %s\n",name,#x);exit(9);}
    CHECK("land",a->page==RUNNING&&inventory(g,M_WOOD)==32&&!p->sandbox)
    CHECK("clay",inventory(g,M_CLAY)>=14)
    CHECK("study",unlocked(g,T_POTTERY)&&!p->research&&inventory(g,M_CLAY)>=8)
    CHECK("find",a->panel==FABRICATE&&a->modal==CRAFT_COMPARE&&recipes[a->recipe].out.id==M_BRICK)
    CHECK("bricks",a->panel==CLOSED&&inventory(g,M_BRICK)==8&&!g->s.job_count)
    CHECK("kiln",g->placed[B_KILN]==1)
    CHECK("sand",inventory(g,M_SAND)>=10)
    CHECK("chain",a->panel==FABRICATE&&a->modal==CRAFT_CHAIN&&!g->s.job_count)
    CHECK("kilnorder",!g->s.job_count&&inventory(g,P_GLASS)==4&&inventory(g,M_CHAR)==3&&inventory(g,M_GLASS)==2)
    CHECK("local",a->panel==STATION&&g->s.buildings[a->selected].recipe>=0&&recipes[g->s.buildings[a->selected].recipe].out.id==M_GLASS)
    CHECK("load",a->panel==STATION&&stock_count(g->s.buildings+a->selected,M_GLASS)==4)
    CHECK("take",a->panel==CLOSED&&inventory(g,M_GLASS)==6)
    CHECK("kit",unlocked(g,T_HARVEST))
    CHECK("shaft",p->furthest>20||g->s.bot.y>20)
    CHECK("fly",g->s.bot.y<1&&g->s.bot.grounded)
    CHECK("crate",g->placed[B_CRATE]==1)
    CHECK("paint",a->panel==PALETTE)
    CHECK("cool",g->w.tick>=720)
    CHECK("samples",a->panel==STENCIL&&a->stencil.samples[2].id==M_LUMEN&&a->stencil.samples[3].id==M_PHOTON_GEL)
    CHECK("loom",!a->paused&&a->panel==CLOSED)
    CHECK("dig",g->placed[B_DRILL]==1)
    CHECK("collect",inventory(g,M_CU_ORE)>0)
    CHECK("solar",built==237)
    CHECK("stock",a->panel==SUPPLIES&&g->plans==67)
    CHECK("tech",p->studies.running)
    CHECK("recover",inventory(g,M_TI_ORE)==3&&automation_stock(g,P_BATTERY)==2&&p->reserve_packs==2)
    CHECK("launch",p->port.flight)
    CHECK("extend",p->yard.outposts==4&&p->convoy.running)
    CHECK("ring",p->helios.overdrive)
#undef CHECK
}
static FILE *file_in(const char *name,const char *mode){
    char file[3072]; path(file,name);
    FILE *f=fopen(file,mode);
    if(!f){perror(file);exit(2);}
    return f;
}
#include "strip.h"
#include "shots.h"
static void read_list(void){
    FILE *f=file_in("work/tour.tsv","r");char line[1500];int chapter=0;
    while(fgets(line,sizeof line,f)){
        Cut *c=&film[cuts];
        int n=sscanf(line,"%d\t%39[^\t]\t%59[^\t]\t%39[^\t]\t%59[^\t]\t%511[^\n]",
                     &c->frames,c->id,c->chapter,c->source,c->key,c->line);
        if(n!=6||c->frames<=0){fprintf(stderr,"Bad cue: %s\n",line);exit(1);}
        if(!cuts||strcmp(c->chapter,film[cuts-1].chapter))++chapter;
        for(int k=0;k<cuts;k++)if(!strcmp(c->id,film[k].id)){fprintf(stderr,"Duplicate clip %s\n",c->id);exit(1);}
        c->section=chapter;c->first=total;total+=c->frames;cuts++;
        if(cuts==MAX_CUT)exit(1);
    }
    fclose(f);
}
int main(int argc,char **argv){
    if(argc!=5){fprintf(stderr,"capture WORKDIR FROM TO [film|proof|sample]\n");return 1;}
    base=argv[1];
    read_list();
    int from=atoi(argv[2]),to=min_i(atoi(argv[3]),cuts-1);
    bool proof=!strcmp(argv[4],"proof"),sample=!strcmp(argv[4],"sample");
    if(from<0||from>to)return 2;
    char folder[3072];path(folder,"work/game.XXXXXX");
    if(!mkdtemp(folder))return 2;
    SDL_SetMainReady();if(SDL_Init(SDL_INIT_EVENTS|SDL_INIT_TIMER)!=0)return 3;
    App *a=calloc(1,sizeof *a);
    a->headless=true;
    setup(a,"assets",folder,W,H);a->seed=2177;a->prefs.auto_save=false;
    out=canvas(W,HEIGHT);
    if(!from)legacy=file_in("work/archive.bgra","rb");
    if(!proof)cue=file_in(sample?"work/sample.fx":"work/scene.fx","w");
    for(int k=from;k<=to;k++){
        Cut *c=&film[k];click_frame=-600;
        for(int i=0;i<c->frames;i++){
            at_frame=i+c->first;
            if(k==0){
                if(fread(a->screen.pixels,4,W*H,legacy)!=W*H)return 4;
            }else{
                begin_input(a);
                shot(a,c,i);
                frame(a,1./HZ);
            }
            if(proof&&i!=0&&i!=c->frames/2&&i!=c->frames-1&&!(getenv("DETAIL")&&i%30==0))continue;
            compose(a,c,i);
            if(proof){
                char n[96],file[3072];snprintf(n,sizeof n,"qa/%02d-%s-%03d.png",k,c->id,i);
                path(file,n); if(!save_png(&out,file))return 5;
            }else if(fwrite(out.pixels,4,W*HEIGHT,stdout)!=W*HEIGHT)return 6;
        }
        if(k)check(a,k);
    }
    dispose(&out);teardown(a);free(a);
    SDL_Quit();
    if(legacy)fclose(legacy);
    if(cue)fclose(cue);
    rmdir(folder);
}
