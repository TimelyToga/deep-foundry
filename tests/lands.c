#include "game.h"
#include "lands.h"

#define CHECK(expr)                                                                                          \
    do {                                                                                                     \
        if (!(expr)) {                                                                                       \
            fprintf(stderr, "%s seed %u system %lld tick %u line %d failed: %s\n", lands[k].name, w->seed,  \
                    (long long)system, w->tick, __LINE__, #expr);                                            \
            return false;                                                                                    \
        }                                                                                                    \
    } while (0)

static bool coordinates(World *w, int k) {
    const Pos systems[] = {-LAND_SYSTEMS, -1, 0, 1, LAND_SYSTEMS};
    for (int i = 0; i < COUNT(systems); i++) {
        Pos system = systems[i], found = LIMIT;
        Point q = land_site(w->seed, k, system);
        CHECK(q.x % TILE == 0 && q.y % TILE == 0);
        CHECK(land_at(w->seed, q.x, q.y, &found) == k && found == system);
        CHECK(land_at(w->seed, q.x - LAND_RADIUS + 1, q.y - LAND_UP, NULL) == k);
        CHECK(land_at(w->seed, q.x + LAND_RADIUS - 1, q.y + LAND_DOWN - 1, NULL) == k);
        CHECK(land_at(w->seed, q.x - LAND_RADIUS, q.y, NULL) == -1);
        CHECK(land_at(w->seed, q.x + LAND_RADIUS, q.y, NULL) == -1);
        CHECK(land_at(w->seed, q.x, q.y - LAND_UP - 1, NULL) == -1);
        CHECK(land_at(w->seed, q.x, q.y + LAND_DOWN, NULL) == -1);
        if (llabs(system) == LAND_SYSTEMS) {
            Pos sign = system < 0 ? -1 : 1;
            CHECK(land_at(w->seed, sign * LIMIT, q.y, NULL) == -1);
            CHECK(land_at(w->seed, q.x + sign * LAND_SYSTEM, q.y, NULL) == -1);
        }
    }
    return true;
}

static bool landing(Game *g, int k, Pos system, Point q, bool simulate) {
    World *w = &g->w;
    warp(g, q.x, q.y);
    Robot *bot = &g->s.bot;
    CHECK(bot->x == q.x && bot->y == q.y);
    for (int pass = 0; pass <= simulate; pass++) {
        if (pass) {
            // Wake the floor, walk across the workshop and back, then idle.
            // A solid plant can still let the robot fall through.
            for (int x = -224; x <= 10; x += 8) wake(w, q.x + x, q.y);
            int dir = -1;
            for (int t = 0; t < 30 * 30; t++) {
                tick_game(g, dir, 0, false);
                CHECK(bot->grounded && floor(bot->y) == q.y && bot->hp == 100);
                CHECK(matter(w, (Pos)floor(bot->x), q.y - 7) == M_AIR);
                if (bot->x <= q.x - 214) dir = 1;
                if (dir == 1 && bot->x >= q.x - 3) dir = 0;
            }
            CHECK(!dir && fabs(bot->x - q.x) < 3);
        }
        for (int x = -224; x <= 10; x++) {
            if (x > -37 && x < -10) continue;
            for (int y = -128; y < 0; y++)
                CHECK(matter(w, q.x + x, q.y + y) == M_AIR);
            Cell base = read_cell(w, q.x + x, q.y);
            CHECK(rigid(base.id) && !has(base.id, HOT | TOXIC) && base.t >= -65 && base.t <= 170);
        }
    }
    return true;
}

static bool extract(Game *g, int k, Pos system, Point q) {
    // Give a campaign robot a late-game drill, enough reach and one orbital freight module.
    World *w = &g->w;
    Id ore = lands[k].ore;
    memset(g->s.p.tech, 1, sizeof g->s.p.tech);
    g->s.p.tier = TIERS - 1;
    g->s.p.orbital[2] = 1;
    enum { TARGET = 22000 };
    CHECK(free_space(g, ore) >= TARGET);
    int n = 0;
    for (int y = 36; y < 500 && n < TARGET; y++) {
        for (int x = -500; x < 500 && n < TARGET; x++) {
            Pos a = q.x + x, b = q.y + y;
            if (matter(w, a, b) != ore) continue;
            CHECK(hypot(a - g->s.bot.x, b - g->s.bot.y + 8) <= reach(g));
            CHECK(dig(g, a, b, 0) == 1 && matter(w, a, b) == M_AIR);
            n++;
        }
    }
    CHECK(n == TARGET && inventory(g, ore) == TARGET);
    return true;
}

static bool inspect(Game *g, int k, Pos system, bool scale, uint32_t *shape) {
    World *w = &g->w;
    Point q = land_site(w->seed, k, system);
    Id ore = lands[k].ore;
    CHECK(has(ore, VEIN) && diggable(ore, TIERS - 1));
    if (scale)
        world_area(w, q.x - LAND_RADIUS, q.y - LAND_UP - 1, 2 * LAND_RADIUS + 1, LAND_UP + LAND_DOWN + 2);
    else
        world_area(w, q.x - 500, q.y - 128, 1000, 628);

    *shape = 0;
    for (Chunk *c = w->head; c; c = c->next) {
        // world_area inserts at the head. Regenerate in reverse order after all neighbours exist.
        Cell cells[AREA];
        Chunk again = {.x = c->x, .y = c->y, .c = cells};
        generate(w, &again);
        CHECK(!memcmp(cells, c->c, sizeof cells) && again.pending == c->pending);
        for (int i = 0; i < AREA; i++) {
            Cell v = c->c[i];
            if (!v.id) continue;
            int x = (int)(c->x * CH + i % CH - q.x), y = (int)(c->y * CH + i / CH - q.y);
            CHECK(abs(x) < LAND_RADIUS && y >= -LAND_UP && y < LAND_DOWN);
            CHECK(v.id < MAT_COUNT && v.id != M_FRAME && v.id != M_COPY && v.id != M_VOID);
            if (v.id != ore || x < -500 || x >= 500 || y < 36 || y >= 500) continue;
            CHECK(v.age != REDEPOSITED_ORE);
            *shape ^= hash2(x, y, ore);
        }
    }
    return landing(g, k, system, q, scale || !system) && extract(g, k, system, q);
}

int test_lands(void) {
    Game *g = malloc(sizeof *g);
    if (!g) return 1;
    const char *env = getenv("TIMTECH_SCALE");
    bool scale = env && !strcmp(env, "1"), ok = true;
    // Vary system and seed separately. Compare ore coordinates relative to each landing site.
    const struct { uint32_t seed; Pos system; } cases[] = {
        {2177, 0}, {2177, -LAND_SYSTEMS}, {UINT32_MAX, -LAND_SYSTEMS}, {1, LAND_SYSTEMS}
    };
    for (int k = 0; ok && k < LAND_COUNT; k++) {
        uint32_t previous = 0;
        for (int i = 0; ok && i < COUNT(cases); i++) {
            game_init(g, cases[i].seed, PLANET, false);
            g->silent = true;
            uint32_t shape = 0;
            ok = coordinates(&g->w, k) && inspect(g, k, cases[i].system, scale, &shape);
            if (ok && i && shape == previous) {
                fprintf(stderr, "%s repeated the same ore layout in case %d\n", lands[k].name, i);
                ok = false;
            }
            previous = shape;
            game_free(g);
        }
    }
    free(g);
    return !ok;
}
