// Play a complete manual opening from the title screen. Unlike tests/opening.c,
// this exercises the menus, rendered buttons, pointer mapping and editor.
#include "app.h"

static void send_event(App *a, SDL_Event e) {
    begin_input(a);
    handle_input(a, &e);
    frame(a, 1.0 / 30);
}

static void key_event(App *a, SDL_Scancode code, bool down) {
    send_event(a, (SDL_Event){.key = {.type = down ? SDL_KEYDOWN : SDL_KEYUP, .keysym.scancode = code}});
}

static void tap(App *a, SDL_Scancode code) {
    key_event(a, code, true);
    key_event(a, code, false);
}

static void hover(App *a, int x, int y) {
    send_event(a, (SDL_Event){.motion = {.type = SDL_MOUSEMOTION, .x = x, .y = y}});
}

static void left_click(App *a, int x, int y) {
    SDL_Event e = {.button = {.type = SDL_MOUSEBUTTONDOWN, .button = SDL_BUTTON_LEFT, .x = x, .y = y}};
    send_event(a, e);
    e.type = SDL_MOUSEBUTTONUP;
    send_event(a, e);
}

static void idle(App *a) {
    begin_input(a);
    frame(a, 1.0 / 15);
}

// Find the landing button on the new expedition dialog.
// Caller parks the pointer away from tooltips and hover highlights.
// Use the solid band above the label so layout and font changes are harmless.
static bool primary_action(App *a) {
    Canvas *c = &a->screen;
    for (int y = c->h / 2; y < c->h - 16; y++) {
        int run = 0;
        for (int x = 0; x < c->w; x++) {
            run = c->pixels[y * c->w + x] == GOLD ? run + 1 : 0;
            if (run >= 128) {
                left_click(a, x - 64, y + 15);
                return true;
            }
        }
    }
    return false;
}

static bool walk_to_reach(App *a, Point site) {
    if (check_range(a, site.x, site.y)) return true;
    SDL_Scancode way = a->g->s.bot.x < site.x ? SDL_SCANCODE_D : SDL_SCANCODE_A;
    key_event(a, way, true);
    for (int i = 0; i < 30 && !check_range(a, site.x, site.y); i++) idle(a);
    key_event(a, way, false);
    return check_range(a, site.x, site.y);
}

static bool world_click(App *a, Point site) {
    int x = sx(a, site.x) + a->cam.zoom / 2;
    int y = sy(a, site.y) + a->cam.zoom / 2;
    if (!inside(a->screen.clip, x, y)) return false;
    left_click(a, x, y);
    return a->panel == CLOSED;
}

// Inspect the green preview on the flat landing strip east of the Hub.
// The rain should drain onto the roof. Reject an accidental floating bench.
static bool build_near_hub(App *a) {
    Canvas *c = &a->screen;
    for (int col = 2; col <= 5; col++) {
        int x = sx(a, col * TILE), y = sy(a, -TILE);
        int half = TILE * a->cam.zoom / 2;
        if (!inside(c->clip, x + half, y + half) || !inside(c->clip, x, y)) continue;
        hover(a, x + half, y + half);
        if (c->pixels[y * c->w + x] != GREEN) continue;
        left_click(a, x + half, y + half);
        return a->g->placed[a->kind] == 1;
    }
    for (int col=2; col<=5; col++) {
        int x=sx(a,col*TILE),y=sy(a,-TILE);
        const char *why=can_build(a->g,a->kind,col*TILE,-TILE);
        int seen[MAT_COUNT]={0};
        for(int j=-TILE;j<0;j++)for(int i=0;i<TILE;i++)seen[matter(&a->g->w,col*TILE+i,j)]++;
        for(int i=1;i<MAT_COUNT;i++)if(seen[i])fprintf(stderr,"%s*%d ",name_of(i),seen[i]);
        fprintf(stderr,"Tile %d at %d/%d, range %d, color %06x, %s\n", col,x,y,
                check_range(a,col*TILE+8,-8),inside(c->clip,x,y)?c->pixels[y*c->w+x]:0,why?why:"clear");
    }
    return false;
}

static void trace(App *a, int step, const char *view, const char *label) {
    const char *dir = getenv("TIMTECH_TRIAL_SHOTS");
    if (!dir || !*dir) return;
    char path[4096];
    snprintf(path, sizeof path, "%s/%dx%d-%02d-%s.png", dir, a->screen.w, a->screen.h, step, view);
    if (!save_png(&a->screen, path)) fprintf(stderr, "Cannot save %s\n", path);
    if (a->panel == GUIDE) printf("%02d  %u  %s\n", step, a->g->w.tick, label);
}

typedef struct {
    int left,top,right,bottom,step,hand,local,drills;
} Play;

static bool find_by_name(App *a,const char *name){
    tap(a,SDL_SCANCODE_SLASH);
    if(!a->editing)return false;
    SDL_Event typed={.type=SDL_TEXTINPUT};
    snprintf(typed.text.text,sizeof typed.text.text,"%s",name);
    send_event(a,typed);
    tap(a,SDL_SCANCODE_RETURN);
    return !a->editing;
}
static bool study(App *a,Play *s,int t){
    tap(a,SDL_SCANCODE_T);
    if(a->panel!=RESEARCH||!find_by_name(a,techs[t].name)||a->detail!=t||a->g->s.p.research)return false;
    hover(a,0,0);trace(a,++s->step,"tree",techs[t].name);
    left_click(a,s->right-140,s->bottom-34);
    if(a->g->s.p.research!=t)return false;
    tap(a,SDL_SCANCODE_ESCAPE);
    for(int i=0;i<100&&!unlocked(a->g,t);i++)idle(a);
    return unlocked(a->g,t)&&a->panel==CLOSED;
}
static bool handwork(App *a,Play *s,Id id,int batches){
    Game *g=a->g;
    int before=inventory(g,id);
    tap(a,SDL_SCANCODE_C);
    int ow=s->right-s->left;
    left_click(a,s->left+(ow*54/100)*7/10,s->top+62);
    if(a->tab!=3||!find_by_name(a,name_of(id)))return false;
    int ri=a->recipe;
    if(ri<0||recipes[ri].machine||recipes[ri].out.id!=id||g->s.job_count)return false;
    for(int i=1;i<batches;i++)left_click(a,s->right-154,s->bottom-112);
    if(a->qty!=batches)return false;
    hover(a,0,0);trace(a,++s->step,"hand",name_of(id));
    left_click(a,s->right-150,s->bottom-32);
    if(g->s.job_count!=1||g->s.jobs[0].station!=-1)return false;
    tap(a,SDL_SCANCODE_ESCAPE);
    for(int i=0;i<160&&g->s.job_count;i++)idle(a);
    s->hand++;
    return !g->s.job_count&&inventory(g,id)==before+batches*recipes[ri].out.n;
}
static bool install(App *a,Play *s,int k){
    tap(a,SDL_SCANCODE_B);
    if(a->panel!=CONSTRUCT||!find_by_name(a,machines[k].name)||a->detail!=k)return false;
    hover(a,0,0);trace(a,++s->step,"building",machines[k].name);
    left_click(a,s->right-182,s->bottom-32);
    if(a->panel!=CLOSED||a->tool!=BUILD||a->kind!=k)return false;
    tap(a,SDL_SCANCODE_P);
    if(!build_near_hub(a))return false;
    tap(a,SDL_SCANCODE_ESCAPE);
    trace(a,s->step,"installed",machines[k].name);
    tap(a,SDL_SCANCODE_P);
    return a->tool==DRILL&&a->g->placed[k]&&!a->g->plans;
}
static bool run_machine(App *a,Play *s,int kind,Id id,int batches){
    Game *g=a->g;
    Building *b=first_machine(g,kind);
    if(!b||a->panel!=CLOSED||g->s.job_count)return false;
    int before=inventory(g,id);
    left_click(a,sx(a,b->x+8),sy(a,b->y+8));
    if(a->panel!=STATION||&g->s.buildings[a->selected]!=b)return false;
    if(!find_by_name(a,name_of(id)))return false;
    left_click(a,s->right-102,s->top+169);
    int ri=b->recipe;
    if(ri<0||recipes[ri].out.id!=id||recipes[ri].machine!=kind)return false;
    int quantity=batches*recipes[ri].out.n;
    for(int i=1;i<batches;i++)left_click(a,(s->left+s->right)/2+107,s->bottom-56);
    if(a->qty!=batches)return false;
    hover(a,0,0);trace(a,++s->step,"recipe",name_of(id));
    left_click(a,s->right-96,s->bottom-55);
    if(g->s.job_count||!b->progress)return false;
    hover(a,0,0);trace(a,s->step,"processing",name_of(id));
    for(int i=0;i<80&&stock_count(b,id)<quantity;i++)idle(a);
    if(inventory(g,id)!=before||stock_count(b,id)!=quantity||g->s.job_count)return false;
    trace(a,s->step,"finished",name_of(id));
    left_click(a,s->left+90,s->bottom-29);
    tap(a,SDL_SCANCODE_ESCAPE);
    s->local++;
    return a->panel==CLOSED&&!stock_count(b,id)&&inventory(g,id)==before+quantity;
}

#define REQUIRE(expr) do { if (!(expr)) { \
    fprintf(stderr,"Trial failed at tick %u, page %d, panel %d, robot (%.1f, %.1f): %s\n" \
        "Last action: %s. Selected %d, recipe %d, batches %d.\n",g->w.tick,a->page,a->panel, \
        g->s.bot.x,g->s.bot.y,#expr,g->log[0].text,a->detail,a->recipe,a->qty); \
    trace(a,99,"failed",#expr);return 1; \
} } while(0)

int tutorial_trial(App *a) {
    Game *g = a->g;
    REQUIRE(a->headless && a->page == START && !a->started);
    idle(a);
    tap(a, SDL_SCANCODE_RETURN);
    REQUIRE(a->page == CHOOSE);
    hover(a, 1, 1);
    REQUIRE(primary_action(a));
    REQUIRE(a->page == RUNNING && !g->s.p.sandbox && g->w.seed == 2177);
    REQUIRE(!rank_of(g) && !g->s.used && inventory(g, M_WOOD) == 32);

    int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
    Play s={(a->screen.w-w)/2+22,(a->screen.h-h)/2+74,(a->screen.w+w)/2-22,(a->screen.h+h)/2-45};
    tap(a,SDL_SCANCODE_G);hover(a,1,1);
    REQUIRE(a->panel==GUIDE&&!g->s.p.research&&!g->s.job_count);
    trace(a,++s.step,"handbook","Clay kiln");
    tap(a,SDL_SCANCODE_ESCAPE);
    const struct { Id id; Point p; } spots[]={
        {M_CLAY,{-107,12}},{M_CLAY,{-101,12}},{M_CU_ORE,{-64,18}},
        {M_SN_ORE,{-28,22}},{M_STONE,{22,65}},{M_SOIL,{38,3}},
        {M_SAND,{101,9}},{M_WATER,{149,4}}
    };
    for(int i=0;i<COUNT(spots);i++){
        Id id=spots[i].id;
        int held=inventory(g,id);
        REQUIRE(walk_to_reach(a,spots[i].p));
        for(int j=0;j<5;j++)idle(a);
        REQUIRE(world_click(a,spots[i].p));
        REQUIRE(inventory(g,id)>held);
        s.drills++;
    }
    REQUIRE(inventory(g,M_CLAY)>=36);
    tap(a,SDL_SCANCODE_EQUALS);tap(a,SDL_SCANCODE_EQUALS);
    REQUIRE(study(a,&s,T_POTTERY));
    REQUIRE(handwork(a,&s,M_BRICK,6));
    REQUIRE(install(a,&s,B_KILN));
    REQUIRE(run_machine(a,&s,B_KILN,M_CHAR,1));
    REQUIRE(run_machine(a,&s,B_KILN,M_GLASS,1));
    REQUIRE(run_machine(a,&s,B_KILN,P_GLASS,1));
    REQUIRE(study(a,&s,T_STUDY));
    REQUIRE(handwork(a,&s,P_BRICK_MOLD,1));
    REQUIRE(handwork(a,&s,P_KIT0,1));
    REQUIRE(study(a,&s,T_BRONZE));
    REQUIRE(install(a,&s,B_SMELTER));
    REQUIRE(run_machine(a,&s,B_SMELTER,M_CU,2));
    REQUIRE(run_machine(a,&s,B_SMELTER,M_SN,1));
    REQUIRE(run_machine(a,&s,B_SMELTER,M_BRONZE,2));
    REQUIRE(study(a,&s,T_CAST));
    REQUIRE(handwork(a,&s,P_BRONZE_GEAR,3));
    REQUIRE(study(a,&s,T_MILL));
    REQUIRE(run_machine(a,&s,B_KILN,M_PHOSPHOR,1));
    tap(a,SDL_SCANCODE_G);
    left_click(a,s.left+bound((s.right-s.left)*37/100,350,410)*5/6,s.top+19);
    hover(a,1,1);trace(a,++s.step,"delivery","Hub delivery");
    REQUIRE(a->panel==GUIDE&&!rank_of(g));
    left_click(a,s.right-130,s.bottom-32);
    REQUIRE(rank_of(g)==1);
    tap(a,SDL_SCANCODE_ESCAPE);
    REQUIRE(install(a,&s,B_LAB));
    REQUIRE(g->placed[B_KILN]&&g->placed[B_SMELTER]&&g->placed[B_LAB]);
    REQUIRE(!g->s.p.dives&&g->s.p.mastered==5&&!g->s.p.shipments);
    printf("Manual opening %dx%d: first delivery and bench in %u ticks, %d drills, %d hand orders, "
           "%d local loads with output collection.\n",a->screen.w,a->screen.h,g->w.tick,s.drills,s.hand,s.local);
    tap(a, SDL_SCANCODE_1);
    REQUIRE(a->tool == DRILL && a->radius == 3 && !a->cam.detached);
    double start = g->s.bot.y;
    for (int i = 0; i < 12; i++) {
        Point target = {(Pos)floor(g->s.bot.x), (Pos)floor(g->s.bot.y) + 1};
        REQUIRE(world_click(a, target));
    }
    REQUIRE(g->s.bot.y > start + 28 && !g->s.p.dives);
    double shallow = g->s.bot.y;
    int sand = inventory(g,M_SAND);
    REQUIRE(study(a,&s,T_HARVEST) && inventory(g,M_SAND) == sand - 4);
    for (int i = 0; i < 60 && g->s.p.research; i++) idle(a);
    REQUIRE(unlocked(g,T_HARVEST) && a->radius == 5);
    key_event(a, SDL_SCANCODE_S, true);
    int px=sx(a,(Pos)floor(g->s.bot.x)+8),py=sy(a,(Pos)floor(g->s.bot.y)+25);
    SDL_Event mouse = {.button = {.type = SDL_MOUSEBUTTONDOWN, .button = SDL_BUTTON_LEFT, .x = px, .y = py}};
    send_event(a, mouse);
    for (int i = 0; i < 12; i++) idle(a);
    mouse.type=SDL_MOUSEBUTTONUP;
    send_event(a,mouse);
    key_event(a, SDL_SCANCODE_S, false);
    REQUIRE(g->s.bot.y > shallow + 32 && !g->s.p.dives);
    printf("Shaft: first 12 strokes reached depth %.1f, paid Tunnel lights and held drill reached %.1f.\n",
           shallow,g->s.bot.y);
    return 0;
}
