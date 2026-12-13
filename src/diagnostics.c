#define _POSIX_C_SOURCE 200809L
#include "app.h"
#include "relay.h"
#include "drones.h"
#include <sys/stat.h>
#include <errno.h>
#include <inttypes.h>

static void render(App *a,double dt){
    begin_input(a);
    frame(a,dt);
}
static void simulate(App *a,int ticks){
    for(int j=0;j<ticks;j++){
        tick_game(a->g,0,0,false);
        fleet_tick(a);
    }
    a->time=ticks/30.;
}
static void district(App *a,int rows){
    new_game(a,2177,true,EMPTY,-1);
    Game *g=a->g;
    for(int y=0;y<rows;y++){
        Building *line=&g->s.buildings[g->s.used];
        for(int j=0;j<20;j++)line[j]=(Building){.x=j*TILE,.y=2*y*TILE,.kind=B_BELT,.recipe=-1};
        g->s.used+=20;
        line[0].kind=B_DRILL;line[0].level=1;line[0].dir=2;
        line[18].kind=B_CRATE;
        line[19].kind=B_TURBINE;line[19].x=0;line[19].y+=TILE;
        stock_add(&line[19],M_STEAM,50);
        rect_cells(&g->w,-32,line[0].y+6,32,4,M_CU_ORE);
    }
    rebuild_sites(g);
    focus_camera(a,132,96);
    a->cam.zoom=3;
}
static void drone_scene(App *a,const char *name){
    new_game(a,2177,false,PLANET,-1);
    Game *g=a->g;Progress *p=&g->s.p;
    if(!strcmp(name,"drones")){open_panel(a,DISPATCHER);a->tab=3;a->detail=-1;return;}
    p->tier=5;p->elapsed=660;
    memset(p->tech,1,T_TELEPORT+1);
    int kinds[]={B_DEPOT,B_SOLAR,B_SOLAR,B_SOLAR,B_BATTERY};
    for(int i=0;i<COUNT(kinds);i++){
        int kind=kinds[i];Pos x=48+i*TILE;
        for(int j=0;j<3;j++){Stack part=machines[kind].cost[j];if(part.id)gain(g,part.id,part.n);}
        rect_cells(&g->w,x,-16,TILE,TILE,M_AIR);
        place(g,kind,x,-16,0,false);
    }
    gain(g,P_BATTERY,12);gain(g,P_DRONE,64);
    Id ore[]={M_CU_ORE,M_FE_ORE,M_AU_ORE,M_TI_ORE,M_LI_ORE};
    const char *sites[]={"Western banks","Iron galleries","Orchid fault","Titan pit","High salt"};
    for(int i=0;i<COUNT(sites);i++){
        Point q;terrain_source(ore[i],&q);g->s.marks[i]=(Mark){q.x,q.y,true};
        p->mark_radius[i]=64<<min_i(2,i);
        snprintf(p->mark_name[i],24,"%s",sites[i]);
        if(strcmp(name,"wings")&&i!=4)wing_assign(g,i,ore[i],i==0?20:i==2?4:8,i?1024:400);
    }
    if(strcmp(name,"wings")){p->wings[2].hold=1;simulate(a,!strcmp(name,"working")?113:112);}
    else simulate(a,2);
    if(!strcmp(name,"dronefield")){a->cam.zoom=4;a->cam.x=12;a->cam.y=6;return;}
    choose_wing(a,0,M_CU_ORE);
}
static bool scene(App *a,const char *name){
    uint32_t seed=a->seed;
    a->time=3.2;a->in.mx=a->screen.w-14;a->in.my=a->screen.h/2;
    if(!strcmp(name,"title")||!strcmp(name,"choose")||!strcmp(name,"settings")||!strcmp(name,"labs")){
        if(a->page!=START)exit_to_title(a);
        if(!strcmp(name,"choose")){
            push_page(a,CHOOSE);a->mode=0;snprintf(a->seed_edit,sizeof a->seed_edit,"%u",seed);
        }
        if(!strcmp(name,"settings"))push_page(a,SETTINGS);
        if(!strcmp(name,"labs"))push_page(a,EXPERIMENTS);
    }else if(!strncmp(name,"lab",3)&&name[3]>='0'&&name[3]<='9'){
        int lab_id=name[3]-'0';
        new_game(a,seed,true,lab_id>=8?FLAT:EMPTY,lab_id);simulate(a,lab_id>=8?287:76);
    }else if(!strcmp(name,"drones")||!strcmp(name,"wings")||!strcmp(name,"working")||!strcmp(name,"dronefield")){
        drone_scene(a,name);
    }else if(!strncmp(name,"relay",5)&&name[5]>='0'&&name[5]<='7'){
        int k=name[5]-'0';new_game(a,seed,false,PLANET,-1);
        Point q=relay_site(a->g->w.seed,k,0);
        Game *g=a->g;g->s.p.tier=k;g->s.p.elapsed=900;
        for(int i=0;i<=k*8+7;i++)g->s.p.tech[i]=true;
        g->s.bot.x=q.x;g->s.bot.y=q.y;
        track_relay(g,k);
        a->cam.x=q.x;a->cam.y=q.y-21;a->cam.zoom=bound(a->screen.w/208,3,9);
        a->in.mx=a->screen.w-9;a->in.my=32;
        simulate(a,15);
        if(strstr(name,"online")){
            for(int i=0;i<2;i++)gain(g,relays[k].cost[i].id,relays[k].cost[i].n);
            g->s.p.tuned_mask=1<<k;link_relay(g,k);
            warp(g,38,0);a->cam.x=24;a->cam.y=-13;
            open_panel(a,DISPATCHER);a->tab=2;a->detail=k;
        }
    }else if(!strcmp(name,"district")){
        district(a,1000);simulate(a,134);
    }else if(!strcmp(name,"mine")||!strcmp(name,"fleet")||!strcmp(name,"station")||!strcmp(name,"plans")){
        new_game(a,seed,true,FLAT,9);simulate(a,374);
        if(!strcmp(name,"fleet"))open_panel(a,FLEET);
        if(!strcmp(name,"station")){
            open_panel(a,STATION);
            a->selected=(int)(first_machine(a->g,B_DRILL)-a->g->s.buildings);
        }
        if(!strcmp(name,"plans"))open_panel(a,SCHEMATICS);
    }else{
        bool free_view=!strcmp(name,"deep")||!strcmp(name,"core")||!strcmp(name,"islands")||!strcmp(name,"palette")||!strcmp(name,"sandbox");
        new_game(a,seed,free_view,PLANET,-1);
        if(!strcmp(name,"deep")){focus_camera(a,220,1890);a->cam.zoom=2;}
        else if(!strcmp(name,"core")){focus_camera(a,220,3050);a->cam.zoom=2;}
        else if(!strcmp(name,"islands")){focus_camera(a,-336,-366);a->cam.zoom=2;}
        else if(!strcmp(name,"guide"))open_panel(a,GUIDE);
        else if(!strcmp(name,"projects"))open_panel(a,DISPATCHER);
        else if(!strcmp(name,"signals")){open_panel(a,DISPATCHER);a->tab=2;a->detail=0;}
        else if(!strcmp(name,"orders")||!strcmp(name,"restock")){
            new_game(a,seed,true,FLAT,9);simulate(a,280);
            for(int i=0;i<recipe_count;i++)if(recipes[i].machine==B_WIREMILL&&recipes[i].out.id==P_WIRE){
                if(!strcmp(name,"orders"))pick_order(a,i,300);
                else {order_set(a->g,i,4800);open_panel(a,DISPATCHER);simulate(a,30);}
                break;
            }
        }
        else if(!strcmp(name,"tech"))open_panel(a,RESEARCH);
        else if(!strcmp(name,"pack"))open_panel(a,PACK);
        else if(!strcmp(name,"craft"))open_panel(a,FABRICATE);
        else if(!strcmp(name,"build"))open_panel(a,CONSTRUCT);
        else if(!strcmp(name,"palette"))open_panel(a,PALETTE);
        else if(!strcmp(name,"survey"))open_panel(a,SURVEY);
        else if(!strcmp(name,"controls"))open_panel(a,HELP);
        else if(!strcmp(name,"pause"))push_page(a,PAUSE);
        else if(!strcmp(name,"locked"))open_panel(a,ORBIT);
        else if(!strcmp(name,"night")){a->time=64.75;a->g->w.tick=5400;}
        else if(!strcmp(name,"orbit")||!strcmp(name,"ending")||!strcmp(name,"beacon")){
            Progress *p=&a->g->s.p;
            p->won=true;p->tier=TIERS-1;
            memset(p->tech,1,sizeof(p->tech));
            for(int i=0;i<4;i++)p->orbital[i]=7-i;
            a->g->w.tick=5200;
            if(!strcmp(name,"orbit"))open_panel(a,ORBIT);
            if(!strcmp(name,"ending"))push_page(a,ENDING);
        }else if(strcmp(name,"game")&&strcmp(name,"sandbox"))return false;
        if(!free_view){a->in.mx=sx(a,-107);a->in.my=sy(a,12);}
    }
    render(a,0);
    if(a->panel==CLOSED&&a->page==RUNNING&&!a->g->s.p.sandbox&&strncmp(name,"relay",5)){
        a->in.mx=sx(a,-107);a->in.my=sy(a,12);
    }else {a->in.mx=a->screen.w-9;a->in.my=a->screen.h/2;}
    render(a,0);
    return true;
}

static int capture_scene(App *a,const char *name,const char *path){
    if(!scene(a,name)){fprintf(stderr,"Unknown scene %s.\n",name);return 2;}
    if(!save_png(&a->screen,path)){fprintf(stderr,"Could not write %s.\n",path);return 1;}
    printf("%s\n",path);return 0;
}
static int cmp_ms(const void *a,const void *b){
    double x=*(const double *)a,y=*(const double *)b;return (x>y)-(x<y);
}
static int benchmark(App *a){
    const char *labels[]={"Nacre","Deep","Solar mine","20,000 sites","Crystal lab"};
    int failed=0;
    enum {SAMPLES=180};
    double ms[SAMPLES],hz=SDL_GetPerformanceFrequency();
    printf("Full CPU game loop, %dx%d, one 30 Hz physics step per frame, %d frames. No display or audio.\n",
        a->screen.w,a->screen.h,SAMPLES);
    for(int k=0;k<COUNT(labels);k++){
        if(k==0)scene(a,"game");
        if(k==1)scene(a,"deep");
        if(k==2)new_game(a,2177,true,FLAT,9);
        if(k==3)district(a,1000);
        if(k==4)new_game(a,2177,true,EMPTY,0);
        a->g->silent=false;
        for(int i=0;i<24;i++)render(a,1./30.);
        uint64_t before=a->g->s.p.harvested[M_CU_ORE];
        double sum=0;
        for(int i=0;i<SAMPLES;i++){
            uint64_t t=SDL_GetPerformanceCounter();render(a,1./30.);
            ms[i]=(SDL_GetPerformanceCounter()-t)*1000./hz;sum+=ms[i];
        }
        uint64_t ore=a->g->s.p.harvested[M_CU_ORE]-before;
        qsort(ms,SAMPLES,sizeof(double),cmp_ms);
        printf("%-15s  mean %6.2f  median %6.2f  p95 %6.2f  max %6.2f ms  %5d sites  %6" PRIu64 " ore\n",
               labels[k],sum/SAMPLES,ms[SAMPLES/2],ms[SAMPLES*95/100],ms[SAMPLES-1],a->g->s.used,ore);
        fflush(stdout);
        if(k==3&&ore!=1000*SAMPLES/4)failed=1;
    }
    return failed;
}
static void send_key(App *a,SDL_Scancode code,bool down){
    SDL_Event e={0};e.type=down?SDL_KEYDOWN:SDL_KEYUP;e.key.keysym.scancode=code;
    handle_input(a,&e);
}
static void tap(App *a,SDL_Scancode k){
    begin_input(a);send_key(a,k,true);send_key(a,k,false);frame(a,0);
}
static void hold_for(App *a,SDL_Scancode k,int ticks){
    begin_input(a);send_key(a,k,true);frame(a,1./30.);
    for(int i=1;i<ticks;i++)render(a,1./30.);
    begin_input(a);send_key(a,k,false);frame(a,0);
}
static void pointer(App *a,int mx,int my,bool down){
    SDL_Event e={0};e.type=down?SDL_MOUSEBUTTONDOWN:SDL_MOUSEBUTTONUP;
    e.button.x=mx;e.button.y=my;e.button.button=SDL_BUTTON_LEFT;
    begin_input(a);handle_input(a,&e);frame(a,1./30.);
}
static void cell_tap(App *a,Pos x,Pos y){
    int u=sx(a,x),v=sy(a,y);
    pointer(a,u,v,true);pointer(a,u,v,false);
}
#define VERIFY(x) do{if(!(x)){fprintf(stderr,"Input check failed at %s:%d: %s\n",__FILE__,__LINE__,#x);return 1;}}while(0)
static int selftest(App *a){
    Game *g=a->g;
    render(a,0);VERIFY(a->page==START);
    tap(a,SDL_SCANCODE_RETURN);VERIFY(a->page==CHOOSE);
    tap(a,SDL_SCANCODE_RETURN);VERIFY(a->page==RUNNING&&!g->s.p.sandbox);
    hold_for(a,SDL_SCANCODE_A,29);
    printf("Walking from spawn to x %.1f, y %.1f\n",g->s.bot.x,g->s.bot.y);
    VERIFY(g->s.bot.x<0);
    Point clay;VERIFY(terrain_source(M_CLAY,&clay));
    VERIFY(check_range(a,clay.x,clay.y));
    cell_tap(a,clay.x,clay.y);
    int collected=inventory(g,M_CLAY);
    printf("Gathered %d clay through the drill tool\n",collected);
    VERIFY(collected>=6);
    const struct {SDL_Scancode key;Panel panel;} routes[]={
        {SDL_SCANCODE_E,PACK},{SDL_SCANCODE_C,FABRICATE},{SDL_SCANCODE_B,CONSTRUCT},
        {SDL_SCANCODE_T,RESEARCH},{SDL_SCANCODE_G,GUIDE},{SDL_SCANCODE_M,SURVEY},
        {SDL_SCANCODE_N,FLEET},{SDL_SCANCODE_L,SCHEMATICS},{SDL_SCANCODE_O,ORBIT},
        {SDL_SCANCODE_F1,HELP},{SDL_SCANCODE_J,DISPATCHER}};
    for(int i=0;i<COUNT(routes);i++){
        tap(a,routes[i].key);VERIFY(a->panel==routes[i].panel);
        tap(a,SDL_SCANCODE_ESCAPE);VERIFY(a->panel==CLOSED&&a->page==RUNNING);
    }
    VERIFY(research(g,T_POTTERY));
    VERIFY(inventory(g,M_CLAY)==collected-6);
    simulate(a,95);VERIFY(unlocked(g,T_POTTERY));
    hold_for(a,SDL_SCANCODE_SPACE,12);VERIFY(g->s.bot.y< -9&&g->s.bot.jet<100);
    tap(a,SDL_SCANCODE_P);uint32_t tick=g->w.tick;render(a,.10);VERIFY(g->w.tick==tick);
    tap(a,SDL_SCANCODE_PERIOD);VERIFY(g->w.tick==tick+1);
    tap(a,SDL_SCANCODE_F5);VERIFY(a->slots[0].present);
    new_game(a,941,true,EMPTY,-1);render(a,0);
    tap(a,SDL_SCANCODE_X);VERIFY(a->panel==PALETTE);tap(a,SDL_SCANCODE_ESCAPE);
    tap(a,SDL_SCANCODE_P);cell_tap(a,12,0);VERIFY(matter(&g->w,12,0)==M_SAND);
    edit_undo(a,false);VERIFY(!matter(&g->w,12,0));edit_undo(a,true);VERIFY(matter(&g->w,12,0)==M_SAND);
    VERIFY(save_slot(a,1));VERIFY(load_slot(a,0));
    VERIFY(g->w.tick==tick+1&&g->s.p.tech[T_POTTERY]&&g->w.seed==2177&&inventory(g,M_CLAY)==collected-6);
    VERIFY(load_slot(a,1));VERIFY(matter(&g->w,12,0)==M_SAND);
    new_game(a,2177,true,FLAT,9);simulate(a,380);VERIFY(inventory(g,P_WIRE)>0);
    VERIFY(save_slot(a,2));simulate(a,25);
    VERIFY(load_slot(a,2));VERIFY(g->s.used==237&&g->w.tick==380);
    tap(a,SDL_SCANCODE_N);VERIFY(a->panel==FLEET);
    render(a,.04);
    printf("Native input, eleven panels, flight, timing, research, drawing, undo, redo and three saves passed.\n");
    return 0;
}

int game_diagnostics(App *a,const char *capture,const char *image,const char *gallery,bool bench,bool test){
    a->prefs.auto_save=false;
    if(test&&selftest(a))return 1;
    if(bench&&benchmark(a))return 1;
    if(capture&&capture_scene(a,capture,image))return 1;
    if(gallery){
        if(mkdir(gallery,0755)<0&&errno!=EEXIST)return 1;
        const char *scenes[]={"title","choose","labs","settings","game","guide","tech","pack","craft","build",
            "palette","controls","survey","mine","station","fleet","plans","night","beacon","deep","islands","projects","orders","restock",
            "lab0","lab1","lab2","lab3","lab4","lab5","lab6","lab7","lab8","district","pause","orbit","ending",
            "relay0","relay2","relay7","signals","relay2online","drones","wings","working","dronefield"};
        for(int j=0;j<COUNT(scenes);j++){
            char path[4096];snprintf(path,sizeof(path),"%s/%s.png",gallery,scenes[j]);
            if(capture_scene(a,scenes[j],path))return 1;
        }
    }
    return 0;
}
