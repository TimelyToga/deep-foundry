#define _POSIX_C_SOURCE 200809L
#include "game.h"
#include <unistd.h>

#define CHECK(expr)                                                                                          \
    do {                                                                                                     \
        if (!(expr)) {                                                                                       \
            fprintf(stderr, "Expedition line %d: %s\n", __LINE__, #expr);                                     \
            return false;                                                                                    \
        }                                                                                                    \
    } while (0)

static bool evict(World *w, Pos x, Pos y) {
    world_trim(w, 1);
    const Chunk *page = world_probe(w, div_floor(x, CH), div_floor(y, CH));
    return page && !page->c && !w->io_error;
}

static bool checkpoint(Game *g, const char *path) {
    uint32_t tick = g->w.tick;
    CHECK(save_game(g, path));
    game_free(g);
    game_init(g, 1, EMPTY, false);
    g->silent = true;
    CHECK(load_game(g, path));
    CHECK(g->w.seed == 2177 && g->w.terrain == FLAT && g->w.tick == tick);
    CHECK(g->s.p.sandbox && g->w.creative);
    return true;
}

static bool expedition(Game *g, const char *path) {
    // All three sites have identical low 32 bits, even in chunk coordinates.
    const Pos distance = (Pos)1 << 41;
    const Pos sky = 48 - distance, deep = 48 + distance;
    World *w = &g->w;
    game_init(g, 2177, FLAT, true);
    g->silent = true;
    CHECK(dig(g, 40, 64, 0) == 1);
    CHECK(spray(g, 40, 64, 0, M_BRICK));

    CHECK(travel(g, sky, sky));
    g->s.marks[0] = (Mark){sky, sky, true};
    CHECK(place(g, B_SOLAR, sky, sky, 0, false));
    Building *bank = place(g, B_BATTERY, sky + TILE, sky, 0, false);
    CHECK(bank);
    tick_game(g, 0, 0, false);
    int initial = bank->energy;
    CHECK(initial > 0);
    // Leave a grain one cell above the next page, before gravity moves it.
    CHECK(spray(g, sky - 8, sky + 15, 0, M_SAND));

    CHECK(travel(g, deep, deep));
    g->s.marks[1] = (Mark){deep, deep, true};
    CHECK(place(g, B_BATTERY, deep + TILE, deep, 0, false));
    CHECK(dig(g, deep - 8, deep + 16, 1) == 5);
    tick_game(g, 0, 0, false);
    int saved = bank->energy;
    CHECK(saved > initial);
    CHECK(evict(w, sky - 8, sky + 15));
    CHECK(checkpoint(g, path));
    CHECK(g->s.bot.x == deep && g->s.bot.y == deep);
    CHECK(matter(w, deep - 8, deep + 16) == M_AIR);
    CHECK(spray(g, deep - 8, deep + 16, 0, M_GLASS));

    bank = building_at(g, sky + TILE, sky);
    Building *panel = building_at(g, sky, sky);
    Building *isolated = building_at(g, deep + TILE, deep);
    CHECK(bank && bank->kind == B_BATTERY && bank->energy == saved);
    CHECK(panel && panel->kind == B_SOLAR && isolated && isolated->kind == B_BATTERY);
    tick_game(g, 0, 0, false);
    CHECK(bank->network && bank->network == panel->network && bank->energy > saved);
    CHECK(isolated->network != bank->network && !isolated->energy);
    CHECK(matter(w, sky - 8, sky + 15) == M_SAND);

    // Let the returning player wake the grain without first reading its page.
    tick_game(g, 0, 0, false);
    CHECK(evict(w, sky - 8, sky + 15));
    Mark m = g->s.marks[0];
    CHECK(m.active && m.x == sky && m.y == sky && travel(g, m.x, m.y));
    tick_game(g, 0, 0, false);
    CHECK(matter(w, sky - 8, sky + 15) == M_AIR);
    CHECK(matter(w, sky - 8, sky + 16) == M_SAND);
    // Overwrite the same slot mid-fall. Both velocity and the deep edit must survive.
    CHECK(evict(w, deep - 8, deep + 16));
    CHECK(checkpoint(g, path));
    CHECK(g->s.bot.x == sky && g->s.bot.y == sky);
    tick_game(g, 0, 0, false);
    CHECK(matter(w, sky - 8, sky + 18) == M_SAND);
    m = g->s.marks[1];
    CHECK(m.active && m.x == deep && m.y == deep && travel(g, m.x, m.y));
    CHECK(matter(w, deep - 8, deep + 16) == M_GLASS);
    CHECK(matter(w, deep - 8, deep + 15) == M_AIR);
    CHECK(matter(w, deep - 8, deep + 14) == M_CONCRETE);
    CHECK(travel(g, 38, 64));
    CHECK(matter(w, 40, 64) == M_BRICK && !w->io_error);
    return true;
}

// A first-release save made with a paid, unstarted hand order on seed 2177.
// The bytes before mark_radius are the exact original Progress layout.
static bool migrate(Game *g, const char *path) {
    CHECK(offsetof(Progress, mark_radius) == 15224);
    CHECK(load_game(g, "tests/fixtures/starfall-v1.timtech"));
    CHECK(g->w.seed == 2177 && g->w.tick == 120 && g->w.terrain == PLANET);
    CHECK(g->s.p.tech[T_POTTERY] && !g->s.p.sandbox && !g->s.p.beacon_mask);
    CHECK(g->s.marks[1].active && g->s.marks[1].x == -100 && !g->s.p.mark_radius[1]);
    CHECK(g->s.job_count == 1 && g->s.jobs[0].remaining == 2);
    for (int i = 0; i < 300 && g->s.job_count; i++) tick_game(g, 0, 0, false);
    CHECK(!g->s.job_count && inventory(g, M_BRICK) == 8);
    g->s.p.mark_radius[1] = 512;
    snprintf(g->s.p.mark_name[1], 24, "Red bank");
    g->s.p.discard_excess[M_SAND] = true;
    CHECK(save_game(g, path) && load_game(g, path));
    CHECK(g->s.p.mark_radius[1] == 512 && !strcmp(g->s.p.mark_name[1], "Red bank"));
    CHECK(g->s.p.discard_excess[M_SAND] && inventory(g, M_BRICK) == 8);
    CHECK(offsetof(Progress, belt_ore) == 33376);
    CHECK(load_game(g, "tests/fixtures/starfall-v2.timtech"));
    CHECK(g->w.seed == 2177 && g->w.tick == 139 && g->s.p.tech[T_POTTERY]);
    CHECK(g->s.p.mark_radius[3] == 128 && !strcmp(g->s.p.mark_name[3], "West cutting"));
    CHECK(g->s.p.discard_excess[M_STONE] && !g->s.p.crown_mask && !g->s.p.auto_supply);
    CHECK(save_game(g, path) && load_game(g, path));
    CHECK(g->s.p.mark_radius[3] == 128 && g->s.p.discard_excess[M_STONE]);
    CHECK(offsetof(Progress, wing_power) == 33760);
    CHECK(load_game(g, "tests/fixtures/starfall-v3.timtech"));
    CHECK(g->w.seed == 2177 && g->w.tick == 174 && g->s.p.reserve_packs == 13);
    for (int i = 0; i < MAX_MARKS; i++) CHECK(!g->s.p.wing_power[i]);
    CHECK(save_game(g, path) && load_game(g, path));
    CHECK(g->s.p.reserve_packs == 13 && !strcmp(g->s.p.mark_name[3], "West cutting"));
    CHECK(load_game(g, "tests/fixtures/starfall-v4.timtech"));
    CHECK(g->w.seed == 2177 && g->w.tick == 15 && g->s.p.wing_power[0] == 300);
    CHECK(g->s.p.wings[0].cargo == 8 && g->s.p.wings[0].charge == 88);
    CHECK(g->wing_dock[0] == 0 && save_game(g, path) && load_game(g, path));
    for (int i = 0; i < 140 && inventory(g, M_CU_ORE) < 13; i++) tick_game(g, 0, 0, false);
    CHECK(inventory(g, M_CU_ORE) == 13 && inventory(g, P_DRONE) == 8 && g->s.p.drone_ore == 13);
    CHECK(offsetof(Progress, ground_moves) == 33808);
    CHECK(load_game(g, "tests/fixtures/starfall-v5.timtech"));
    CHECK(g->w.tick == 16 && g->s.p.wing_power[0] == 400 && g->wing_dock[0] == 0);
    CHECK(g->s.p.wings[0].cargo == 8 && !g->s.p.ground_moves[0] && !g->s.p.manifest_moves);
    CHECK(offsetof(Progress, mine_rules) == 42648);
    CHECK(load_game(g, "tests/fixtures/starfall-v6.timtech"));
    CHECK(g->w.tick == 17 && g->s.p.wing_power[0] == 500 && g->wing_dock[0] == 0);
    CHECK(g->s.p.wings[0].cargo == 8 && !g->s.p.mine_next && !g->s.p.mine_rules[0].crew);
    CHECK(offsetof(Progress, dawn) == 42944);
    CHECK(load_game(g, "tests/fixtures/starfall-v7.timtech"));
    CHECK(g->w.tick == 18 && g->s.p.wing_power[0] == 600 && g->wing_dock[0] == 0);
    CHECK(g->s.p.wings[0].cargo == 8 && g->s.p.wings[0].charge == 88);
    CHECK(!g->s.p.dawn.active && !g->s.p.dawn.system && !g->s.p.dawn.paid && !g->s.p.dawn.restored);
    CHECK(offsetof(Progress, convoy) == 43016);
    CHECK(load_game(g, "tests/fixtures/starfall-v8.timtech"));
    CHECK(g->w.tick == 19 && g->s.p.wing_power[0] == 700 && g->wing_dock[0] == 0);
    CHECK(g->s.p.wings[0].cargo == 8 && g->s.p.wings[0].charge == 88);
    CHECK(!g->s.p.convoy.running && !g->s.p.convoy.next && !g->s.p.convoy.left[0]);
    CHECK(load_game(g, "tests/fixtures/starfall-v9.timtech"));
    CHECK(g->w.tick == 20 && g->s.p.wing_power[0] == 800 && g->wing_dock[0] == 0);
    CHECK(g->s.p.wings[0].cargo == 8 && g->s.p.wings[0].charge == 88);
    CHECK(!g->s.p.studies.running && !g->s.p.studies.goal && !g->s.p.studies.managed);
    CHECK(offsetof(Progress, yard) == 43152);
    CHECK(load_game(g, "tests/fixtures/starfall-v12.timtech"));
    CHECK(g->s.p.helios.credit == 221 && g->s.p.helios.batches == 291 && g->s.p.helios.overdrive);
    CHECK(!g->s.p.yard.mode && !g->s.p.yard.ore_marks && !g->s.p.yard.input_marks);
    CHECK(save_game(g, path) && load_game(g, path));
    CHECK(offsetof(Progress, reserve_steam) == 43064);
    CHECK(load_game(g, "tests/fixtures/starfall-v11.timtech"));
    CHECK(g->w.tick == 22 && g->s.p.wing_power[0] == 1000 && g->wing_dock[0] == 0);
    CHECK(g->s.p.reserve_packs == 2 && g->s.p.reserve_steam == 8 && !g->s.p.helios.paid);
    CHECK(save_game(g, path) && load_game(g, path));
    CHECK(load_game(g, "tests/fixtures/starfall-v10.timtech"));
    CHECK(g->w.tick == 21 && g->s.p.wing_power[0] == 900 && g->wing_dock[0] == 0);
    CHECK(g->s.p.wings[0].cargo == 8 && g->s.p.wings[0].charge == 88);
    CHECK(!g->s.p.bore_freight && !g->s.p.reserve_steam && !g->s.p.study_mine);
    CHECK(!g->s.p.keep_hub_crew && !g->s.p.refinery_guard);
    CHECK(save_game(g, path) && load_game(g, path));
    for (int i = 0; i < 140 && inventory(g, M_CU_ORE) < 13; i++) tick_game(g, 0, 0, false);
    CHECK(inventory(g, M_CU_ORE) == 13 && inventory(g, P_DRONE) == 8 && g->s.p.drone_ore == 13);
    return true;
}

// Keep the landing at the Hub after a player follows the Guide and sinks
// the first shaft right at spawn. Recovery does not place a free platform.
static bool landing(Game *g) {
    game_free(g);
    game_init(g, 2177, PLANET, false);
    g->silent = true;
    Robot *b = &g->s.bot;
    CHECK(travel(g, 38, 0) && b->x == 38 && b->y == 0);
    rect_cells(&g->w, 29, -16, 19, 680, M_AIR);
    g->s.p.transport_cooldown = 0;
    b->x = 38;
    b->y = 656;
    CHECK(travel(g, 38, 0));
    CHECK(b->x < 29 || b->x >= 48);
    CHECK(!b->jet && g->s.p.transport_cooldown == 900);
    CHECK(!travel(g, 38, 0) && g->s.p.transport_cooldown == 900);
    for (int i = 0; i < 300; ++i) tick_game(g, 0, 0, false);
    CHECK(b->grounded && b->y < 10 && b->hp == 100 && g->s.p.transport_cooldown == 600);
    CHECK(matter(&g->w, 38, 0) == M_AIR);
    // A rebuild is still charged. It avoids the same hole as a recall.
    gain(g, M_CU, 15);
    b->hp = 0;
    b->x = 38;
    b->y = 650;
    tick_game(g, 0, 0, false);
    CHECK(b->hp == 65 && inventory(g, M_CU) == 3 && b->y < 10 && b->x != 38);
    // No pad or only an unsafe one. Refused travel consumes no cooldown.
    rect_cells(&g->w, -40, -80, 143, 125, M_AIR);
    rect_cells(&g->w, 32, 0, 10, 1, M_STONE);
    rect_cells(&g->w, 32, -3, 10, 1, M_ACID);
    g->s.p.transport_cooldown = 0;
    b->x = 38;
    b->y = 640;
    CHECK(!travel(g, 38, 0) && b->y == 640 && !g->s.p.transport_cooldown);
    rect_cells(&g->w, 32, -7, 10, 7, M_WATER);
    CHECK(!travel(g, 38, 0) && b->y == 640 && !g->s.p.transport_cooldown);
    rect_cells(&g->w, 32, -7, 10, 4, M_AIR);
    CHECK(travel(g, 38, 0) && b->x == 38 && b->y == 0);
    CHECK(matter(&g->w, 38, -3) == M_WATER);
    return true;
}

static bool descent(Game *g, const char *path) {
    game_free(g);
    game_init(g, 221, EMPTY, false);
    g->silent = true;
    gain(g, M_STONE, storage_capacity(g, M_STONE));
    gain(g, M_CU_ORE, storage_capacity(g, M_CU_ORE));
    put(&g->w, 10, 10, cell(M_STONE));
    put(&g->w, 11, 10, cell(M_CU_ORE));
    CHECK(!dig(g, 10, 10, 0) && blocked_drill(g) == M_STONE);
    set_rubble_trip(g, true);
    CHECK(!blocked_drill(g) && dig(g, 10, 10, 0) == 1);
    CHECK(matter(&g->w, 10, 10) == M_AIR && !g->s.p.harvested[M_STONE]);
    CHECK(!dig(g, 11, 10, 0) && blocked_drill(g) == M_CU_ORE);
    CHECK(!g->s.p.discard_excess[M_STONE] && !loose_rubble(M_CU_ORE));
    for (Id id = 1; id < MAT_COUNT; id++) CHECK(!has(id, VEIN) || !loose_rubble(id));
    warp(g, 40, 81);
    tick_game(g, 0, 0, false);
    CHECK(g->rubble_trip && g->rubble_deep);
    warp(g, 40, 5);
    tick_game(g, 0, 0, false);
    CHECK(!g->rubble_trip && !g->rubble_deep);
    set_rubble_trip(g, true);
    CHECK(save_game(g, path) && load_game(g, path) && !g->rubble_trip);
    set_rubble_trip(g, true);
    CHECK(travel(g, 38, 0) && !g->rubble_trip);
    return true;
}

int test_expedition(void) {
    char path[] = "/tmp/timtech-expedition-XXXXXX";
    int fd = mkstemp(path);
    if (fd < 0) return 1;
    close(fd);
    Game *g = calloc(1, sizeof *g);
    bool ok = g && expedition(g, path) && migrate(g, path) && landing(g) && descent(g, path);
    if (g) game_free(g);
    free(g);
    unlink(path);
    return !ok;
}
