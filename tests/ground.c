#define _POSIX_C_SOURCE 200809L
#include "drones.h"
#include "belt_world.h"
#include <inttypes.h>
#include <unistd.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "Ground %s line %d, tick %u: %s\n", __func__, __LINE__, g->w.tick, #expr); \
    return false; \
} } while (0)

enum { RESERVE = 2, CREW = 256, QUOTA = 32768 };

static void start(Game *g, int drones, int packs) {
    game_free(g);
    game_init(g, 2177, PLANET, false);
    g->silent = true;
    g->focus_rx = g->focus_ry = 48;
    Progress *p = &g->s.p;
    p->tier = TIERS - 1;
    p->won = true;
    memset(p->tech, 1, sizeof p->tech);
    p->reserve_packs = RESERVE;
    gain(g, P_DRONE, drones);
    gain(g, P_BATTERY, packs);
}

static bool station(Game *g, int kind) {
    for (int i = 0; i < COUNT(machines[kind].cost); i++) {
        Stack s = machines[kind].cost[i];
        if (s.n) gain(g, s.id, s.n);
    }
    Building *b = place(g, kind, 64 + g->s.used * TILE, -144, 0, false);
    CHECK(b && !b->ghost);
    if (kind == B_FUSION) CHECK(stock_add(b, M_DEUTERIUM, 32) == 32);
    return true;
}

static void run(Game *g, int ticks) {
    while (ticks--) tick_game(g, 0, 0, false);
}

static bool reload(Game *g) {
    char path[2048];
    const char *dir = getenv("TMPDIR");
    int n = snprintf(path, sizeof path, "%s/starfall-ground-XXXXXX", dir && *dir ? dir : "/tmp");
    CHECK(n > 0 && n < (int)sizeof path);
    int fd = mkstemp(path);
    CHECK(fd >= 0);
    close(fd);
    Progress before;
    Mark pins[MAX_MARKS];
    memcpy(&before, &g->s.p, sizeof before);
    memcpy(pins, g->s.marks, sizeof pins);
    bool ok = save_game(g, path) && load_game(g, path);
    unlink(path);
    CHECK(ok && !memcmp(&before, &g->s.p, sizeof before) && !memcmp(pins, g->s.marks, sizeof pins));
    g->focus_rx = g->focus_ry = 48;
    return true;
}

static int count_ore(Game *g, Point site, Id id) {
    int n = 0;
    for (Pos y = site.y - 32; y < site.y + 32; y++)
        for (Pos x = site.x - 32; x < site.x + 32; x++)
            n += matter(&g->w, x, y) == id;
    return n;
}

// A named pin stays put until the player explicitly orders this crew west.
static bool stops(Game *g) {
    start(g, 32, 8);
    CHECK(station(g, B_DEPOT) && station(g, B_FUSION));
    Progress *p = &g->s.p;
    Wing *w = &p->wings[0];
    Id id = M_LI_ORE;
    Point site, next;
    CHECK(terrain_source(id, &site));
    Point first = {site.x + 128, site.y};
    int original = count_ore(g, site, id), cuts = count_ore(g, first, id);
    CHECK(original > 32);
    g->s.marks[0] = (Mark){first.x, first.y, true};
    g->s.marks[1] = (Mark){site.x + 65, site.y, true};
    strcpy(p->mark_name[0], "West");
    strcpy(p->mark_name[1], "Keep");
    p->mark_radius[0] = 32;
    CHECK(!ground_next(g, 0, 0, &next) && ground_next(g, 0, -1, &next));
    CHECK(next.x == site.x && next.y == site.y && wing_roam(g, 0, -1));
    CHECK(!wing_order(g, 0, id, 32, cuts + 32, true));
    CHECK(wing_roam(g, 0, 65) && wing_roam(g, 0, -65) && !p->ground_moves[0]);
    for (int t = 0; t < 4000 && g->wing_status[0] != W_EMPTY; t++) run(g, 1);
    CHECK(g->wing_status[0] == W_EMPTY && p->wing_lot[0] == 32 && !count_ore(g, first, id));
    int packs = inventory(g, P_BATTERY);
    CHECK(!wing_roam(g, 0, -2) && !wing_roam(g, 0, 0));
    run(g, 48);
    CHECK(g->wing_status[0] == W_EMPTY && g->s.marks[0].x == first.x);
    CHECK(!wing_roam(g, 0, -2));
    w->hold = 1;
    run(g, 48);
    CHECK(g->wing_status[0] == W_PAUSED);
    w->hold = 0;
    gain(g, id, free_space(g, id));
    run(g, 48);
    CHECK(g->wing_status[0] == W_FULL);
    p->amount[id] = cuts + 1;
    CHECK(!wing_assign(g, 0, id, 32, cuts + 1));
    run(g, 48);
    CHECK(g->wing_status[0] == W_STOCK && !wing_order(g, 0, id, 32, 32, true));
    p->amount[id] = cuts;
    p->reserve_packs = packs;
    run(g, 48);
    CHECK(g->wing_status[0] == W_FUEL);
    p->reserve_packs = RESERVE;
    g->s.buildings[1].disabled = true;
    run(g, 48);
    CHECK(g->wing_status[0] == W_POWER);
    CHECK(p->ground_moves[0] == -2 && g->s.marks[0].x == first.x && inventory(g, P_BATTERY) == packs);
    g->s.buildings[1].disabled = false;
    for (int t = 0; t < 120 && !w->cargo; t++) run(g, 1);
    CHECK(w->cargo == 32 && p->ground_moves[0] == -1 && g->s.marks[0].x == site.x);
    CHECK(reload(g));
    run(g, 120);
    CHECK(!w->drones && !p->ground_moves[0] && inventory(g, id) == cuts + 32);
    CHECK(count_ore(g, site, id) == original - 32 && inventory(g, P_DRONE) == 32);
    CHECK(inventory(g, P_BATTERY) == 8 - 1 - (cuts + 32 + wing_pack(g) - 1) / wing_pack(g));
    CHECK(!p->ground_radius[id] && !strcmp(p->mark_name[0], "West"));
    CHECK(g->s.marks[1].x == site.x + 65 && g->s.marks[1].y == site.y && !strcmp(p->mark_name[1], "Keep"));
    CHECK(guide_mine(g, first, id, true) == 2 && wings_valid(g));
    return true;
}

// A single array cannot power a full-size crew at full speed. The first
// region is in empty sky, just inside depot range. The east neighbor is out.
static bool edge(Game *g) {
    start(g, CREW, 4);
    CHECK(station(g, B_DEPOT) && station(g, B_SOLAR));
    Progress *p = &g->s.p;
    Point origin = {72 + wing_reach(g) - 32, -136}, next;
    Id id = M_LI_ORE;
    CHECK(guide_mine(g, origin, id, true) == 0);
    p->mark_radius[0] = 32;
    CHECK(!wing_order(g, 0, id, CREW, 1, true) && !wing_roam(g, 0, 1));
    CHECK(ground_next(g, 0, 1, &next) && depot_for_site(g, next) < 0);
    run(g, 36);
    CHECK(g->wing_status[0] == W_GRID && !p->wings[0].scanned);
    run(g, 480);
    CHECK(g->wing_status[0] == W_RANGE && p->ground_moves[0] == 1);
    CHECK(g->s.marks[0].x == origin.x && inventory(g, P_BATTERY) == 4 && !p->ground_radius[id]);
    CHECK(!wing_roam(g, 0, -1));
    run(g, 36);
    CHECK(g->s.marks[0].x == origin.x && inventory(g, P_BATTERY) == 4);
    run(g, 480);
    CHECK(g->wing_status[0] == W_EMPTY && !p->ground_moves[0] && p->wing_lot[0] == 1);
    CHECK(g->s.marks[0].x == origin.x - 64 && inventory(g, P_BATTERY) == 3);
    CHECK(!p->drone_ore && !wing_recall(g, 0) && reload(g));
    Point saved = ground_origin(g, id, origin);
    CHECK(saved.x == origin.x - 64 && saved.y == origin.y && p->ground_radius[id] == 32);
    CHECK(guide_mine(g, origin, M_FE_ORE, true) == 0);
    CHECK(guide_mine(g, saved, id, true) == 0 && wing_radius(g, 0) == 32);
    CHECK(g->s.marks[0].x == saved.x && wings_valid(g));

    // This waypoint is below the belt at the current drill width only.
    // Refuse a route that could become invalid when research expands it.
    p->tech[T_FOLD] = p->tech[T_GRAVITY] = p->tech[T_TELEPORT] = false;
    p->mark_radius[0] = 2048;
    g->s.marks[0].y = BELT_BOTTOM + 512;
    CHECK(wing_radius(g, 0) == 128 && !ground_region(g, 0));
    g->s.marks[0].y = BELT_BOTTOM + 2049;
    CHECK(ground_region(g, 0));
    p->tech[T_FOLD] = p->tech[T_GRAVITY] = p->tech[T_TELEPORT] = true;
    CHECK(wing_radius(g, 0) == 2048 && ground_region(g, 0) && reload(g));
    return true;
}

static const Id ores[] = {M_CU_ORE, M_SN_ORE, M_FE_ORE, M_LI_ORE, M_SI_ORE, M_AL_ORE, M_MG_ORE, M_CO_ORE};

// Recreate only edited terrain, including pages evicted before the save.
// No machinery other than the crews in this trial can remove these ores.
static bool depletion(Game *g) {
    int removed[MAT_COUNT] = {0};
    Cell cells[AREA];
    for (int i = 0; i < g->w.buckets; i++) {
        for (Chunk *c = g->w.table[i]; c; c = c->hash_next) {
            if (!c->dirty) continue;
            Chunk original = {.x = c->x, .y = c->y, .c = cells};
            generate(&g->w, &original);
            CHECK(chunk_at(&g->w, c->x, c->y) == c);
            for (int j = 0; j < AREA; j++)
                if (cells[j].id != c->c[j].id) removed[cells[j].id]++;
        }
    }
    for (int i = 0; i < COUNT(ores); i++) CHECK(removed[ores[i]] == QUOTA);
    return !g->w.io_error;
}

static bool scale(Game *g) {
    enum { N = COUNT(ores), INITIAL = 3, BATCHES = 24 };
    start(g, CREW * N, INITIAL);
    Progress *p = &g->s.p;
    CHECK(station(g, B_DEPOT) && station(g, B_FUSION));
    run(g, 1);
    CHECK(station(g, B_FUSION) && station(g, B_ASSEMBLER));
    gain(g, P_PLATE, 12);
    for (int i = 0; i < 3; i++) CHECK(upgrade_machine(g, &g->s.buildings[0]));

    int recipe = -1;
    for (int i = 0; i < recipe_count; i++)
        if (recipes[i].out.id == P_BATTERY && recipes[i].out.n == 20) recipe = i;
    CHECK(recipe >= 0);
    const Recipe *r = &recipes[recipe];
    for (int j = 0; j < COUNT(r->in); j++)
        if (r->in[j].n) gain(g, r->in[j].id, r->in[j].n * BATCHES);
    CHECK(!order_set(g, recipe, 32));
    for (int i = 0; i < 600 && inventory(g, P_BATTERY) < 32; i++) {
        run(g, 1);
        CHECK(inventory(g, P_BATTERY) >= RESERVE);
    }
    CHECK(inventory(g, P_BATTERY) >= 32 && p->shipments == 1);
    Pos x[N];
    for (int i = 0; i < N; i++) {
        Point q;
        CHECK(terrain_source(ores[i], &q));
        x[i] = q.x;
        g->s.marks[i] = (Mark){q.x, q.y, true};
        p->mark_radius[i] = 256;
        CHECK(!wing_order(g, i, ores[i], CREW, QUOTA, true) && !wing_roam(g, i, MAX_GROUND_MOVES));
    }
    CHECK(!inventory(g, P_DRONE) && wings_valid(g));

    int moves[N] = {0}, total = 0, peak = 0;
    uint64_t begin = p->elapsed;
    bool saved = false;
    while (p->delivered < N * QUOTA && p->elapsed - begin < 30000) {
        run(g, 1);
        CHECK(!g->w.io_error && inventory(g, P_BATTERY) >= RESERVE);
        Building *dock = &g->s.buildings[0];
        Network net = g->networks[dock->network];
        CHECK(net.percent == 100 && net.demand == net.generated);
        peak = max_i(peak, net.demand);
        int cargo = 0, pending = 0, charge = 0;
        for (int i = 0; i < N; i++) {
            Wing *w = &p->wings[i];
            Pos now = g->s.marks[i].x;
            if (now != x[i]) {
                CHECK(now > x[i] && (now - x[i]) % 512 == 0 && !w->cargo);
                x[i] = now;
                moves[i]++;
                total++;
            }
            if (w->drones) {
                CHECK(p->ground_moves[i] == MAX_GROUND_MOVES - moves[i]);
                CHECK(p->wing_lot[i] == QUOTA - (int)w->recovered);
            } else CHECK(!p->ground_moves[i] && !p->wing_lot[i]);
            cargo += w->cargo;
            charge += w->charge;
            pending += stock_count(dock, ores[i]);
        }
        CHECK(p->drone_ore == p->delivered + pending + cargo);
        int opened = INITIAL + (int)p->made[P_BATTERY] - inventory(g, P_BATTERY) - 1 - total;
        CHECK(opened * wing_pack(g) == (int)p->drone_ore + charge);
        if (!saved && total && cargo && p->drone_ore >= N * QUOTA / 2) {
            CHECK(reload(g));
            saved = true;
        }
    }
    CHECK(saved && wings_valid(g) && inventory(g, P_DRONE) == CREW * N);
    CHECK(p->delivered == N * QUOTA && p->drone_ore == p->delivered);
    int drilling = (QUOTA + wing_pack(g) - 1) / wing_pack(g);
    for (int i = 0; i < N; i++) {
        CHECK(moves[i] > 0 && moves[i] <= MAX_GROUND_MOVES);
        CHECK(inventory(g, ores[i]) == QUOTA && p->harvested[ores[i]] == QUOTA);
        CHECK(p->wings[i].charge == drilling * wing_pack(g) - QUOTA);
    }
    int made = (int)p->made[P_BATTERY];
    CHECK(p->shipments > 1 && p->shipments + p->shipments_left == (uint64_t)shipment_size(g));
    CHECK(inventory(g, P_BATTERY) == INITIAL + made - 1 - total - N * drilling);
    for (int j = 0; j < COUNT(r->in); j++) {
        Stack s = r->in[j];
        if (s.n) CHECK(inventory(g, s.id) == s.n * (BATCHES - made / r->out.n));
    }
    CHECK(depletion(g));
    printf("Ground %d drones, %" PRIu64 " ore, %" PRIu64 " mining ticks, %d W peak. "
           "%d packs made, %d drilling, %d moves, 1 shipping, %d left.\n",
           N * CREW, p->delivered, p->elapsed - begin, peak, made, N * drilling, total, inventory(g, P_BATTERY));
    return true;
}

int test_ground(void) {
    Game *g = calloc(1, sizeof *g);
    bool ok = g && stops(g) && edge(g);
    if (ok && getenv("TIMTECH_SCALE")) ok = scale(g);
    if (g) game_free(g);
    free(g);
    return !ok;
}
