// Play the first repair from docs/economy.md with live terrain, using only
// player actions. The campaign cost test separately covers all eight ages.
#include "game.h"

#define CHECK(expr)                                                                                         \
    do {                                                                                                    \
        if (!(expr)) {                                                                                      \
            fprintf(stderr, "Opening failed at tick %u (robot %.1f, %.1f): %s\n", g->w.tick,               \
                    g->s.bot.x, g->s.bot.y, #expr);                                                         \
            return false;                                                                                   \
        }                                                                                                   \
    } while (0)

// Mirror check_range and near_tile. The engine also supports remote edits,
// so dig and place do not enforce the editor's distance limits themselves.
static bool nearby(Game *g, int x, int y) {
    return hypot(x - g->s.bot.x, y - g->s.bot.y + 8) <= reach(g);
}

static bool drill(Game *g, int x, int y, Id id) {
    int before = inventory(g, id);
    CHECK(nearby(g, x, y));
    CHECK(dig(g, x, y, 3) > 0); // Starting brush
    CHECK(matter(&g->w, x, y) == M_AIR);
    CHECK(inventory(g, id) > before);
    // The editor allows one stroke every two ticks. Allow time to retarget.
    for (int i = 0; i < 6; i++) tick_game(g, 0, 0, false);
    return true;
}

static bool build(Game *g, int kind, int x) {
    CHECK(nearby(g, x + TILE / 2, -TILE / 2));
    CHECK(!can_build(g, kind, x, -TILE));
    Building *b = place(g, kind, x, -TILE, 0, false);
    CHECK(b && !b->ghost);
    tick_game(g, 0, 0, false);
    CHECK(b->fraction == 100);
    return true;
}

static bool finish(Game *g) {
    // A stalled job must fail the test even when the world keeps running.
    for (int i = 0; i < 30 * 15 && (g->s.job_count || g->s.p.research); i++)
        tick_game(g, 0, 0, false);
    CHECK(!g->s.job_count && !g->s.p.research);
    return true;
}

static bool craft(Game *g, Id id, int quantity) {
    int recipe = recipe_for(g, id, true);
    CHECK(recipe >= 0);
    const Recipe *r = recipes + recipe;
    if (r->machine) {
        Building *b = first_machine(g, r->machine);
        CHECK(b && nearby(g, b->x+8, b->y+8));
        b->recipe = recipe;
        CHECK(!station_load(g, b, (quantity+r->out.n-1)/r->out.n, NULL, true));
        for (int i = 0; i < 450 && stock_count(b,id)<quantity; i++) tick_game(g,0,0,false);
        CHECK(!g->s.job_count && stock_count(b,id)>=quantity);
        for (int i = 8; i < STOCK; i++) {
            Stack *bin = &b->slots[i];
            if (!bin->n) continue;
            CHECK(free_space(g,bin->id) >= bin->n);
            gain(g,bin->id,bin->n);
            *bin=(Stack){0};
        }
    } else {
        CHECK(!queue_handwork(g, recipe, quantity));
        CHECK(finish(g));
    }
    CHECK(inventory(g, id) >= quantity);
    return true;
}

static bool opening(Game *g) {
    CHECK(!g->s.p.sandbox && rank_of(g) == 0 && !g->s.used);
    for (int id = 1; id < ITEM_COUNT; id++) CHECK(inventory(g, id) == (id == M_WOOD ? 32 : 0));

    // Fly west, land and walk. Start the first study while gathering ore.
    for (int i = 0; i < 4; i++) tick_game(g, -1, -1, true);
    CHECK(g->s.bot.y < 0 && g->s.bot.jet < 100);
    for (int i = 0; i < 28; i++) tick_game(g, -1, 0, false);
    CHECK(g->s.bot.x < 0 && g->s.bot.grounded);
    CHECK(drill(g, -107, 12, M_CLAY));
    CHECK(drill(g, -101, 12, M_CLAY));
    CHECK(research(g, T_POTTERY));
    CHECK(drill(g, -64, 18, M_CU_ORE));
    CHECK(drill(g, -28, 22, M_SN_ORE));
    CHECK(drill(g, 22, 65, M_STONE));

    // Walk back to the Hub for loam, sand and pond water.
    for (int i = 0; i < 32; i++) tick_game(g, 1, 0, false);
    CHECK(drill(g, 38, 3, M_SOIL));
    CHECK(drill(g, 101, 9, M_SAND));
    CHECK(drill(g, 149, 4, M_WATER));
    CHECK(finish(g));

    CHECK(craft(g, M_BRICK, 24));
    CHECK(build(g, B_KILN, 48));
    CHECK(craft(g, M_CHAR, 6));
    CHECK(craft(g, M_GLASS, 4));
    CHECK(craft(g, P_GLASS, 4));
    CHECK(research(g, T_STUDY));
    CHECK(craft(g, P_BRICK_MOLD, 2));
    CHECK(craft(g, P_KIT0, 6));

    CHECK(research(g, T_BRONZE) && finish(g));
    CHECK(build(g, B_SMELTER, 64));
    CHECK(craft(g, M_CU, 8));
    CHECK(craft(g, M_SN, 4));
    CHECK(craft(g, M_BRONZE, 8));
    CHECK(research(g, T_CAST) && finish(g));
    CHECK(craft(g, P_BRONZE_GEAR, 6));
    CHECK(research(g, T_MILL));
    CHECK(finish(g) && craft(g, M_PHOSPHOR, 4));

    CHECK(deliver(g));
    CHECK(rank_of(g) == 1 && g->new_tier == 1);
    CHECK(build(g, B_LAB, 32));
    CHECK(!g->s.p.dives && g->s.p.mastered == 5);
    // Sand fell and water flowed back into the drill holes during fabrication.
    CHECK(matter(&g->w, 101, 9) == M_SAND);
    CHECK(matter(&g->w, 149, 4) == M_WATER);

    // Verify the published shopping list even though the brush collects extra.
    const Stack spent[] = {{M_CLAY, 36}, {M_SOIL, 5}, {M_STONE, 4}, {M_SAND, 4},
                           {M_WATER, 1}, {M_CU_ORE, 6}, {M_SN_ORE, 3}};
    for (int i = 0; i < COUNT(spent); i++) {
        Id id = spent[i].id;
        CHECK((int)g->s.p.harvested[id] - inventory(g, id) == spent[i].n);
    }
    CHECK(inventory(g, M_WOOD) == 19);
    printf("First repair + bench took %u ticks (%.1f simulated seconds)\n", g->w.tick, g->w.tick / 30.);
    return true;
}

static bool walk_to(Game *g, int end) {
    Robot *r = &g->s.bot;
    int d = end > r->x ? 1 : -1;
    for (int i = 0; i < 240 && (end - r->x) * d > 0; i++) tick_game(g, d, 0, false);
    CHECK((end - r->x) * d <= 0 && r->hp == 100 && r->jet == 100);
    return true;
}

// A new player holding just A or D must reach the first clay marker, walk
// past the trees and come back from the pond without using the jetpack.
static bool footpath(Game *g) {
    CHECK(walk_to(g, -110));
    CHECK(floor(g->s.bot.y) == 0);
    CHECK(walk_to(g, 185));
    CHECK(walk_to(g, 38));
    CHECK(matter(&g->w, -107, 12) == M_CLAY && inventory(g, M_CLAY) == 0);
    CHECK(matter(&g->w, -95, -4) == M_WOOD);
    CHECK(!g->s.p.dives && !g->w.io_error);
    return true;
}

static bool obstacles(Game *g) {
    // A handmade grass bridge, dry five-cell step and one-cell glass wall
    // must remain solid even where the planet also has vegetation.
    World *w = &g->w;
    rect_cells(w, 0, -48, 100, 80, M_AIR);
    rect_cells(w, 0, 0, 100, 1, M_GRASS);
    rect_cells(w, 58, -5, 3, 5, M_STONE);
    for (int i = 0; i < 26; i++) tick_game(g, 1, 0, false);
    CHECK(g->s.bot.x > 52 && g->s.bot.x < 55 && floor(g->s.bot.y) == 0);
    rect_cells(w, 58, -5, 3, 5, M_AIR);
    rect_cells(w, 72, -26, 1, 26, M_GLASS);
    for (int i = 0; i < 26; i++) tick_game(g, 1, 0, false);
    CHECK(g->s.bot.x > 66 && g->s.bot.x < 69 && floor(g->s.bot.y) == 0);
    return true;
}

int test_opening(void) {
    Game *g = calloc(1, sizeof *g);
    if (!g) return 1;
    game_init(g, 2177, PLANET, false);
    g->silent = true;
    bool ok = opening(g);
    game_free(g);
    int count = getenv("TIMTECH_WALK") ? 64 : 3;
    for (int i = 0; ok && i < count; i++) {
        game_init(g, i ? 2399u * i : 2177, PLANET, false);
        g->silent = true;
        ok = footpath(g);
        game_free(g);
    }
    if (ok) {
        game_init(g, 2177, PLANET, false);
        g->silent = true;
        ok = obstacles(g);
        game_free(g);
    }
    if (ok) printf("Walked to clay, across the pond and back on %d seeds. Bridge and wall passed.\n", count);
    free(g);
    return !ok;
}
