// Play the opening by following the live Field guide. Unlike tests/opening.c,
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

// Find the enabled gold action in the guide (or the landing dialog).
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

#define REQUIRE(expr) do { if (!(expr)) { \
    fprintf(stderr, "Tutorial failed at tick %u, page %d, panel %d, robot (%.1f, %.1f): %s\n" \
            "Guide: %s / %s\n", g->w.tick, a->page, a->panel, \
            g->s.bot.x, g->s.bot.y, #expr, label, hint); \
    return 1; \
} } while (0)

int tutorial_trial(App *a) {
    Game *g = a->g;
    char label[128] = "New expedition", hint[256] = "";
    REQUIRE(a->headless && a->page == START && !a->started);
    idle(a);
    tap(a, SDL_SCANCODE_RETURN);
    REQUIRE(a->page == CHOOSE);
    hover(a, 1, 1);
    REQUIRE(primary_action(a));
    REQUIRE(a->page == RUNNING && !g->s.p.sandbox && g->w.seed == 2177);
    REQUIRE(!rank_of(g) && !g->s.used && inventory(g, M_WOOD) == 32);

    int actions = 0, gathered = 0, crafted = 0;
    while (!g->placed[B_LAB] && actions < 64) {
        REQUIRE(a->page == RUNNING && (a->panel == CLOSED || a->panel == GUIDE));
        if (g->s.job_count || g->s.p.research) {
            // Use the guide's speed-up control while the machines work.
            for (int i = 0; i < 2 && a->speed < 3; i++) tap(a, SDL_SCANCODE_EQUALS);
            for (int i = 0; i < 120 && (g->s.job_count || g->s.p.research); i++) idle(a);
            REQUIRE(!g->s.job_count && !g->s.p.research);
        }

        // Follow the menu key printed on the HUD. Exercise both the Guide
        // link and the direct hotkey. Neither should spend or equip anything.
        if (a->panel == GUIDE) tap(a, SDL_SCANCODE_G);
        Point site;
        guide_hint(a, label, sizeof label, hint, sizeof hint, &site);
        trace(a, ++actions, "hud", label);
        if (site.x != LIMIT) REQUIRE(walk_to_reach(a, site));
        Panel next = strstr(hint," T ")?RESEARCH:strstr(hint," C ")?FABRICATE:
                     strstr(hint," B ")?CONSTRUCT:GUIDE;
        SDL_Scancode shortcut = next==RESEARCH?SDL_SCANCODE_T:next==FABRICATE?SDL_SCANCODE_C:SDL_SCANCODE_B;
        if(site.x!=LIMIT)next=GUIDE;
        if(next==GUIDE&&site.x==LIMIT)REQUIRE(strstr(hint," G "));
        int stock[ITEM_COUNT];
        Tool tool=a->tool;
        memcpy(stock,g->s.p.amount,sizeof stock);
        int age = rank_of(g);
        if(next==GUIDE||actions%3){
            tap(a, SDL_SCANCODE_G);
            REQUIRE(a->panel == GUIDE);
            hover(a, 1, 1);
            trace(a, actions, "guide", label);
            if(next==GUIDE||actions%3==1)REQUIRE(primary_action(a));
            else tap(a,shortcut);
        }else tap(a,shortcut);
        if(next!=GUIDE){
            REQUIRE(a->panel==next&&a->guided&&!g->s.job_count&&!g->s.p.research);
            REQUIRE(a->tool==tool&&!memcmp(stock,g->s.p.amount,sizeof stock));
            hover(a,1,1);
            trace(a,actions,next==RESEARCH?"study":next==CONSTRUCT?"build":"craft",label);
            int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
            int x=(a->screen.w-w)/2+w*70/100,y=(a->screen.h+h)/2-78;
            left_click(a,x,y);
            if(next==FABRICATE&&a->modal){
                REQUIRE(!g->s.job_count&&!memcmp(stock,g->s.p.amount,sizeof stock));
                hover(a,1,1);trace(a,actions,"review",label);
                left_click(a,(a->screen.w-w)/2+w*84/100,y);
                REQUIRE(!a->modal&&g->s.job_count);
            }
            if(a->panel==RESEARCH||a->panel==FABRICATE)tap(a,SDL_SCANCODE_ESCAPE);
        }
        if (site.x != LIMIT) {
            // View site equips the drill and centers the highlighted deposit.
            REQUIRE(a->panel == CLOSED && a->tool == DRILL && a->cam.detached);
            trace(a, actions, "site", label);
            REQUIRE(world_click(a, site));
            gathered++;
            tap(a, SDL_SCANCODE_ESCAPE);
        } else if (a->panel == CLOSED && a->tool == BUILD) {
            // Keep rain from crossing a clear preview before the click.
            tap(a, SDL_SCANCODE_P);
            REQUIRE(build_near_hub(a));
            tap(a, SDL_SCANCODE_P);
            tap(a, SDL_SCANCODE_ESCAPE);
            trace(a, actions, "built", label);
        } else {
            if (g->s.job_count) crafted++;
            REQUIRE(g->s.job_count || g->s.p.research || rank_of(g) > age);
        }
    }
    REQUIRE(rank_of(g) == 1 && g->placed[B_KILN] && g->placed[B_SMELTER] && g->placed[B_LAB]);
    REQUIRE(gathered && crafted && !g->s.p.dives && g->s.p.mastered == 5);
    printf("Tutorial %dx%d: first delivery and research bench in %u ticks, %d guide actions (%d drills, %d orders).\n",
           a->screen.w, a->screen.h, g->w.tick, actions, gathered, crafted);
    if (a->panel == GUIDE) tap(a, SDL_SCANCODE_G);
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
    REQUIRE(research(g,T_HARVEST) && inventory(g,M_SAND) == sand - 4);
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
