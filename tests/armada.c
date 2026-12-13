#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "crown.h"
#include "drones.h"
#include <inttypes.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr, "Armada %s line %d: %s\n", __func__, __LINE__, #test); return false; \
} } while (0)

enum { CREW = 2048, GOAL = 8192, PACKS = 10, FUEL_UNITS = 4, TICKS = 4096 };

static Building *build(Game *g, Point q, int offset, int kind, int level) {
    for (int i = 0; i < COUNT(machines[kind].cost); i++) {
        Stack s = machines[kind].cost[i];
        if (s.n) gain(g, s.id, s.n);
    }
    Building *b = place(g, kind, q.x + offset * TILE, q.y - TILE, 0, false);
    if (!b || b->ghost) return NULL;
    gain(g, P_PLATE, level * (level + 1));
    for (int i = 0; i < level; i++) if (!upgrade_machine(g, b)) return NULL;
    return b;
}

static bool install(Game *g, int n) {
    game_init(g, 2177, PLANET, false);
    g->silent = true;
    Progress *p = &g->s.p;
    p->tier = TIERS - 1;
    memset(p->tech, 1, sizeof p->tech);
    p->won = true;
    for (int i = 0; i < COUNT(p->orbital); i++) p->orbital[i] = 16;
    p->crown_mask = (1 << BELT_COUNT) - 1;
    // Save validation requires the ore history for the eight installed sections.
    for (int i = 0; i < BELT_COUNT; i++) p->belt_ore[i] = crown[i].ore;
    CHECK(crown_valid(g) && wing_limit(g) == CREW && wing_pack(g) == 6144);
    for (int i = 0; i < n; i++) {
        int site = i % BELT_COUNT;
        p->belt_sector = i / BELT_COUNT;
        Point q = belt_site(g->w.seed, site, p->belt_sector);
        CHECK(belt_mark(g, site, true) == i && wing_radius(g, i) == 512);
        CHECK(build(g, q, -1, B_DEPOT, 3) == &g->s.buildings[2 * i]);
        Building *reactor = build(g, q, 1, B_FUSION, 1);
        Stack load = {M_DEUTERIUM, FUEL_UNITS};
        gain(g, load.id, load.n);
        CHECK(reactor && afford(g, &load, 1, 1) && stock_add(reactor, load.id, load.n) == load.n);
        pay(g, &load, 1, 1);
    }
    for (int id = 1; id < ITEM_COUNT; id++) CHECK(inventory(g, id) == (id == M_WOOD ? 32 : 0));
    gain(g, P_DRONE, n * CREW);
    gain(g, P_BATTERY, n * PACKS);
    for (int i = 0; i < n; i++) {
        int site = i % BELT_COUNT;
        int target = n == MAX_MARKS ? 0 : GOAL;
        CHECK(!wing_assign(g, i, asteroids[site].ore, CREW, target));
        CHECK(g->wing_dock[i] == 2 * i && p->wings[i].drones == CREW);
    }
    CHECK(!inventory(g, P_DRONE) && wings_valid(g));
    return true;
}

static bool checkpoint(Game *g) {
    char path[] = "/tmp/timtech-armada-XXXXXX";
    int fd = mkstemp(path);
    CHECK(fd >= 0);
    close(fd);
    bool ok = save_game(g, path) && load_game(g, path);
    unlink(path);
    CHECK(ok);
    return true;
}

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000. + t.tv_nsec / 1e6;
}

static int compare(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static void memory(Game *g) {
    struct rusage usage = {0};
    getrusage(RUSAGE_SELF, &usage);
#ifdef __APPLE__
    double mib = usage.ru_maxrss / 1048576.;
#else
    double mib = usage.ru_maxrss / 1024.;
#endif
    printf("  %d resident chunks, %.1f MiB process peak RSS\n", g->w.resident, mib);
}

static void report(const char *label, double *ms, int n) {
    int slow = 0;
    for (int i = 0; i < n; i++) slow += ms[i] > 1000. / 30;
    qsort(ms, n, sizeof *ms, compare);
    printf("%s (%d ticks): %.3f median, %.3f p95, %.3f peak wall ms/tick, %d over 33.33 ms\n",
           label, n, ms[(n - 1) / 2], ms[(95 * n - 1) / 100], ms[n - 1], slow);
}

// Regenerate each original page separately after timing. Loading a whole
// asteroid before dispatch would remove the cold survey cost.
static bool audit_ore(Game *g, int i, bool exhausted) {
    Mark q = g->s.marks[i];
    Wing *w = &g->s.p.wings[i];
    uint64_t cuts = 0;
    for (Pos y = div_floor(q.y - BELT_UP, CH); y * CH < q.y + BELT_DOWN; y++)
        for (Pos x = div_floor(q.x - BELT_RX, CH); x * CH < q.x + BELT_RX; x++) {
            const Chunk *c = world_probe(&g->w, x, y);
            if (!exhausted && (!c || !c->dirty)) continue;
            Cell cells[AREA] = {0};
            Chunk original = {.x = x, .y = y, .c = cells};
            belt_generate(&g->w, &original);
            for (int k = 0; k < AREA; k++) {
                if (cells[k].id != w->raw) continue;
                if (c && c->dirty && !c->c) CHECK(chunk_at(&g->w, x, y));
                if (c && c->dirty && c->c[k].id == M_AIR) cuts++;
                else CHECK(!exhausted);
            }
        }
    CHECK(cuts == w->recovered && cuts > 0);
    return true;
}

static bool audit(Game *g, int n, int64_t energy) {
    Progress *p = &g->s.p;
    uint64_t ore[BELT_COUNT] = {0}, total = 0;
    int packs = n * PACKS - inventory(g, P_BATTERY), charge = 0;
    for (int i = 0; i < n; i++) {
        Wing *w = &p->wings[i];
        Building *dock = &g->s.buildings[2 * i], *reactor = dock + 1;
        CHECK(!w->cargo && !w->flight && !stock_count(dock, w->raw));
        CHECK(dock->made == w->recovered && w->drones == CREW);
        CHECK(audit_ore(g, i, n == MAX_MARKS));
        ore[i % BELT_COUNT] += w->recovered;
        total += w->recovered;
        charge += w->charge;
        int loads = FUEL_UNITS - stock_count(reactor, M_DEUTERIUM);
        energy -= (int64_t)loads * 3000 * machines[B_FUSION].watts - reactor->fuel;
        CHECK(!wing_recall(g, i));
    }
    CHECK(!energy && inventory(g, P_DRONE) == n * CREW);
    CHECK(total == p->drone_ore && total == p->delivered);
    CHECK(total + charge == (uint64_t)packs * wing_pack(g));
    for (int i = 0; i < BELT_COUNT; i++) {
        Id id = asteroids[i].ore;
        CHECK(p->belt_ore[i] == crown[i].ore + ore[i]);
        CHECK(p->harvested[id] == ore[i] && (uint64_t)inventory(g, id) == ore[i]);
    }
    CHECK(n == MAX_MARKS || total == (uint64_t)n * GOAL);
    CHECK(!g->w.io_error && wings_valid(g));
    printf("%" PRIu64 " ore in storage, %d packs used, %d cuts of charge left\n", total, packs, charge);
    return true;
}

static bool run(Game *g, int n) {
    CHECK(install(g, n));
    bool scale = n == MAX_MARKS;
    int stop = scale ? W_EMPTY : W_STOCK;
    int earliest = MAX_MARKS + (scale ? 720 : 60), pause = 0;
    Wing saved[MAX_MARKS];
    Progress *p = &g->s.p;
    double sample[TICKS];
    int trips = 0, full = 0, last = 0, elapsed = 0, stopped = 0;
    int64_t energy = 0, at_delivery = 0;
    printf("Armada: %d drones on %d asteroids, no rendering\n", n * CREW, n);
    while (elapsed < TICKS && (stopped < n || p->drone_ore != p->delivered)) {
        int cargo = 0;
        for (int i = 0; i < n; i++) cargo += p->wings[i].cargo;
        if (!pause && elapsed >= earliest && cargo) {
            pause = elapsed;
            report("Mining", sample + MAX_MARKS, pause - MAX_MARKS);
            memory(g);
            for (int i = 0; i < n; i++) g->s.buildings[2 * i + 1].disabled = true;
            memcpy(saved, p->wings, sizeof saved);
            double start = now();
            CHECK(checkpoint(g));
            printf("Save and reload: %.1f wall ms, %d ore in flight\n", now() - start, cargo);
        }
        if (pause && elapsed == pause + MAX_MARKS) {
            for (int i = 0; i < n; i++) g->s.buildings[2 * i + 1].disabled = false;
            g->power_dirty = true;
        }
        bool outage = pause && elapsed < pause + MAX_MARKS;
        uint64_t before = p->drone_ore, delivered = p->delivered;
        double start = now();
        tick_game(g, 0, 0, false);
        sample[elapsed++] = now() - start;
        CHECK(!g->w.io_error && g->network_count == n);
        if (outage) {
            CHECK(before == p->drone_ore && delivered == p->delivered);
            CHECK(!memcmp(saved, p->wings, sizeof saved));
        }
        if (before != p->drone_ore) {
            CHECK(p->drone_ore - before <= CREW);
            trips++;
            if (p->drone_ore - before == CREW) {
                // Resizing a loaded wing must not refund drones still carrying ore.
                int i = p->elapsed % MAX_MARKS;
                Wing *w = &p->wings[i];
                CHECK(w->cargo == CREW && wing_recall(g, i));
                CHECK(wing_assign(g, i, w->raw, CREW - 1, w->goal));
                CHECK(w->cargo == CREW && w->drones == CREW && !inventory(g, P_DRONE));
                full++;
            }
        }
        stopped = 0;
        uint64_t pending = 0;
        for (int i = 0; i < n; i++) {
            Building *dock = &g->s.buildings[2 * i];
            Network grid = g->networks[dock->network];
            CHECK(g->wing_dock[i] == 2 * i && dock->network > 0);
            if (outage) CHECK(!grid.generated);
            else {
                CHECK(grid.generated > 0 && grid.generated <= grid.demand);
                // A reactor can finish a unit of fuel partway through a tick.
                if (grid.generated < grid.demand) CHECK(!(dock + 1)->fuel);
            }
            if (elapsed <= MAX_MARKS) CHECK(grid.demand == watts_used(dock) + wing_watts(CREW));
            energy += grid.generated;
            Wing *w = &p->wings[i];
            pending += w->cargo + stock_count(dock, w->raw);
            stopped += g->wing_status[i] == stop;
        }
        CHECK(p->drone_ore == p->delivered + pending);
        if (delivered != p->delivered) {
            last = elapsed;
            at_delivery = energy;
        }
        if (elapsed == MAX_MARKS) {
            report("First survey", sample, MAX_MARKS);
            memory(g);
        }
    }
    CHECK(stopped == n && pause && last > pause + MAX_MARKS && full > 0);
    report("Outage and restart through final delivery", sample + pause, last - pause);
    if (elapsed > last) report("After final delivery", sample + last, elapsed - last);
    memory(g);
    printf("%d trips (%d full), final delivery tick %d, all wings stopped tick %d\n",
           trips, full, last, elapsed);
    printf("%" PRId64 " watt-ticks total, %" PRId64 " after final delivery\n", energy, energy - at_delivery);
    return audit(g, n, energy);
}

int test_armada(void) {
    Game *g = calloc(1, sizeof *g);
    if (!g) return 1;
    const char *scale = getenv("TIMTECH_SCALE");
    bool ok = run(g, scale && !strcmp(scale, "1") ? MAX_MARKS : 2);
    game_free(g);
    free(g);
    return !ok;
}
