// A silent capture of real SDL input and simulation frames. The offline
// encoder pairs it with five music cues. The player's saves are never used.
#define _DARWIN_C_SOURCE
#include "diagnostics.c"
#include <unistd.h>

enum { W=1440, H=714, FILM_H=810, FPS=60, END=100*FPS };
typedef struct { double at; const char *where,*key,*caption; } Cue;
static const char *title[]={
    "A Roof on Nacre","Copper Twins","Below the Blue Seam","Rain Harp","Helios, First Light"
};
static const Color colors[]={0x80dfec,0xffb276,0x99b5ff,0x90f6c8,0xffda93};
static const Cue script[]={
    {0, "Expedition", "A  +  drill", "West of the Hub, look for red clay."},
    {3.3,"Expedition","T   Research","Warm clay costs six clay. It unlocks the kiln."},
    {5.6,"Expedition","D  +  drill","Collect water from the pool east of camp."},
    {8.8,"Expedition","G   Guide","Open the handbook to see how a machine works."},
    {11.1,"Expedition","C   then   /","Find Fired brick. Shift-click twice for eight bricks."},
    {15.7,"Expedition","B   Build","Choose Clay kiln and place it on clear ground."},
    {20,"Expedition","Click kiln","Click the kiln. Shift-click Charcoal to load one batch."},
    {23.5,"Expedition","Take output","Finished parts stay in this kiln until you collect them."},
    {26,"Lab 41","Wooden belt","Bridge the gap between the crate and the kiln."},
    {29.3,"Lab 41","Ash to light","Slag, ash and glass become phosphor for the Hub."},
    {33,"Steam age demo","Dispatch","Link an empty machine. This one now takes orders."},
    {36.5,"Steam age demo","Set target","Pause at target. This shipment costs one steam."},
    {40,"Deep caves","Exploration","Below the surface, look for light in the rock."},
    {45,"Lab 42","Phosphor","Drop phosphor into the resin near the pump."},
    {49.2,"Lab 42","Amber spill","Only Sun jelly can pass the pump filter."},
    {54,"Lab 10","16 bores","Feed the bores. Move the ore. Keep the belts clear."},
    {60,"Lab 43","Rock salt","Drop salt into the hopper above the sluice."},
    {64,"Lab 43","Coral nursery","Pumped plankton and salt form glass coral."},
    {68,"Lab 44","Steam assembler","Open the right assembler and search for Logic board."},
    {71.8,"Lab 44","Wet logic","Choose the second recipe. It takes Flux gel by pipe."},
    {75.8,"Lab 44","8 per batch","One machine's output feeds the next machine."},
    {80,"Lab 45","Stellar ring","Load one Heavy water to power the line."},
    {84.2,"Lab 45","Living memory","The belts separate memory shards and hive amber."},
    {89,"Orbital demo","Helios","Four colonies power a ring around the star."},
    {94,"Orbital demo","First light","You can see the completed ring from home."},
    {96.8,"TimTech   /   Starfall","Soundtrack","Try any of these five themes in Settings."}
};
static int frame_id,click_id=-100,hot_x,hot_y;
static Canvas out;
static const char *folder;
static bool on(double sec){return frame_id==(int)lround(sec*FPS);}
static bool within(double a,double b){return frame_id>=lround(a*FPS)&&frame_id<lround(b*FPS);}
static double ramp(double a,double b){
    double u=clamp((frame_id/(double)FPS-a)/(b-a),0,1);
    return u*u*(3-2*u);
}
static void snap_frame(App *a,const char *tag){
    char file[4096];
    snprintf(file,sizeof file,"%s/%05d-%s.png",folder,frame_id,tag);
    if(!save_png(a?&a->screen:&out,file))exit(4);
}
static void verify_action(App *a,const char *why){
    Game *g=a->g;
    fprintf(stderr,"At %.2fs, missed %s\nPanel %d, recipe %d, page %d, robot (%.1f,%.1f), tool %d. Clay %d, wood %d, bricks %d, water %d.\n",
            frame_id/(double)FPS,why,a->panel,a->recipe,a->page,g->s.bot.x,g->s.bot.y,a->tool,
            inventory(g,M_CLAY),inventory(g,M_WOOD),inventory(g,M_BRICK),inventory(g,M_WATER));
    snap_frame(a,"miss");exit(7);
}
#define EXPECT(expr) do{if(!(expr))verify_action(a,#expr);}while(0)

static void cursor(App *a,int x,int y){
    SDL_Event e={.motion={.type=SDL_MOUSEMOTION,.x=x,.y=y}};
    handle_input(a,&e);
}
static void aim_at(App *a,int x,int y){
    cursor(a,sx(a,x)+a->cam.zoom/2,sy(a,y)+a->cam.zoom/2);
}
static void park(App *a){cursor(a,W/2,27);}
static void note_click(App *a){hot_x=a->in.mx;hot_y=a->in.my;click_id=frame_id;}
static void mouse_button(App *a,bool down){
    SDL_Event e={.button={.type=down?SDL_MOUSEBUTTONDOWN:SDL_MOUSEBUTTONUP,
                 .button=SDL_BUTTON_LEFT,.x=a->in.mx,.y=a->in.my}};
    if(down)note_click(a);
    handle_input(a,&e);
}
static void press_at(App *a,int x,int y,bool shift){
    cursor(a,x,y);
    a->in.shift=shift;
    mouse_button(a,true);mouse_button(a,false);
    a->in.shift=false;
}
static void click_cell(App *a,int x,int y){
    aim_at(a,x,y);press_at(a,a->in.mx,a->in.my,false);
}
static void press_key(App *a,SDL_Scancode key){
    send_key(a,key,true);send_key(a,key,false);
}
static void type_query(App *a,double at,const char *name){
    if(on(at))press_key(a,SDL_SCANCODE_SLASH);
    for(int i=0;name[i];i++)if(on(at+.17+.070*i)){
        SDL_Event e={.type=SDL_TEXTINPUT};e.text.text[0]=name[i];
        handle_input(a,&e);
    }
    if(on(at+.31+.070*strlen(name)))press_key(a,SDL_SCANCODE_RETURN);
}
static void cut_to(App *a,const char *id){
    a->in=(Input){0};click_id=-100;
    EXPECT(scene(a,id));park(a);
}
static void lab_cut(App *a,int n){
    a->in=(Input){0};click_id=-100;
    new_game(a,2177,true,EMPTY,FIRST_PROCESS+n);park(a);
    a->cam.zoom=4;
}
#include "five-shots.h"

static void compose(App *a){
    int track=frame_id/(FPS*20);
    Color ink=colors[track];
    const Cue *q=script;
    while(q<script+COUNT(script)-1&&frame_id>=lround(q[1].at*FPS))q++;
    Canvas *c=&out;
    memcpy(c->pixels,a->screen.pixels,W*H*sizeof(Color));
    // Only mark accepted input positions. No labels over the game itself.
    int age=frame_id-click_id;
    if(age>=0&&age<32){
        double t=age/32.;
        int radius=9+(int)(26*(1.-(1.-t)*(1.-t)));
        for(int i=0;i<240;i++){
            double th=i*.02617993878;
            for(int k=-2;k<=1;k++)dot(c,hot_x+(int)lround((radius+k)*cos(th)),hot_y+(int)lround((radius+k)*sin(th)),
                                     k==-2?0x061222:0xffe098,(int)(248*(1.-t*t)));
        }
    }
    for(int row=0;row<FILM_H-H;row++)
        box(c,0,H+row,W,1,mix(0x101c2c,0x070e1a,row*256/(FILM_H-H)));
    for(int i=0;i<5;i++){
        int span=W/5,x=span*i;
        box(c,x+2,H,span-4,3,0x324055);
        box(c,x+2,H,(span-4)*bound(frame_id+1-i*FPS*20,0,FPS*20)/(FPS*20),3,colors[i]);
    }
    textf(c,30,H+16,BOLD,17,ink,"0%d   /   %s",track+1,q->where);
    fit(c,29,H+39,275,BOLD,28,WHITE,title[track]);
    box(c,320,H+21,1,56,0x334359);
    int left=347,right=W-31-width(BOLD,22,q->key)-36;
    fit(c,left,H+30,right-left-16,BOLD,28,WHITE,q->caption);
    Rect key={right,H+25,W-31-right,47};
    panel_box(c,key,mix(0x101b2a,ink,18),mix(0x23334a,ink,149));
    center(c,key,BOLD,22,ink,q->key);
    if(within(99.25,100))shade(c,0,0,W,FILM_H,0x040914,(int)(255*ramp(99.25,99.98)));
}

int main(int argc,char **argv){
    if(argc!=5){fprintf(stderr,"five OUTPUT_DIR proof|film START_SECONDS END_SECONDS\n");return 2;}
    folder=argv[1];bool proof=!strcmp(argv[2],"proof");
    int first=atoi(argv[3])*FPS,last=atoi(argv[4])*FPS;
    if(first<0||first>=last||last>END)return 1;
    // Seeking replays only from the last hard cut with independent state.
    const int reset[]={0,26,33,40,45,54,60,68,80,89,94};
    int begin=0;
    for(int i=0;i<COUNT(reset);i++)if(reset[i]*FPS<=first)begin=reset[i]*FPS;
    char root[4096];snprintf(root,sizeof root,"%s/game.XXXXXX",folder);
    if(!mkdtemp(root))return 2;
    SDL_SetMainReady();if(SDL_Init(SDL_INIT_EVENTS|SDL_INIT_TIMER)!=0)return 3;
    App *a=calloc(1,sizeof *a);
    a->headless=true;
    setup(a,"assets",root,W,H);a->seed=2177;a->prefs.auto_save=false;a->prefs.tips=false;
    out=canvas(W,FILM_H);
    for(frame_id=begin;frame_id<last;frame_id++){
        begin_input(a);
        screenplay(a);
        frame(a,1./FPS);
        if(frame_id<first)continue;
        if(proof&&(frame_id%FPS!=FPS/2&&frame_id!=first&&frame_id!=last-1&&frame_id!=click_id+5))continue;
        compose(a);
        if(proof)snap_frame(NULL,"proof");
        else if(fwrite(out.pixels,sizeof(Color),W*FILM_H,stdout)!=W*FILM_H)return 5;
    }
    dispose(&out);teardown(a);free(a);
    SDL_Quit();
    rmdir(root);
    return 0;
}
