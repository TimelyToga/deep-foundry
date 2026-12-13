#define _POSIX_C_SOURCE 200809L
#include "game.h"
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define CHECK(test) do { \
    if (!(test)) { \
        fprintf(stderr, "Industrial %s line %d: %s\n", __func__, __LINE__, #test); \
        return false; \
    } \
} while (0)

// Each line works a 32-cell seam, two copper cells wide. A level-one
// bore needs four powered ticks per cut. Split extraction over two days.
enum { SUPPLY = 32, DAY = 4 * SUPPLY, NIGHT = 24, CACHE = 16, TICKS = 2 * DAY + NIGHT };
static const struct {
    int x, y, kind, dir, upgrades;
    Id filter, load;
} line[] = {
    {0, 0, B_DRILL, 2, 1, M_CU_ORE},  {1, 0, B_BELT, 0, 0, M_CU_ORE},
    {2, 0, B_CRUSHER, 0, 2},          {3, 0, B_BELT, 0, 0, M_CU_GRIT},
    {4, 0, B_WASHER, 0, 2},           {5, 0, B_BELT, 0, 0, M_CU_PURE},
    {6, 0, B_SMELTER, 0, 2},          {7, 0, B_BELT, 0, 0, M_CU},
    {8, 0, B_WIREMILL, 0, 2},         {9, 0, B_BELT, 0, 2, P_WIRE},
    {10, 0, B_DEPOT, 0, 0, P_WIRE},
    {4, -2, B_CRATE, 1, 0, 0, M_WATER}, {4, -1, B_PIPE, 1, 0, M_WATER},
    {4, 1, B_PIPE, 1, 0, M_DIRTY},       {4, 2, B_CRATE},
    {6, -2, B_CRATE, 1, 0, 0, M_CHAR},  {6, -1, B_ARM, 1, 0, M_CHAR},
    {3, -1, B_SOLAR}, {5, -1, B_SOLAR}, {7, -1, B_SOLAR}
};

enum { MAX_LINES = MAX_BUILDINGS / COUNT(line), SPARES = MAX_BUILDINGS % COUNT(line) };

static double milliseconds(clock_t start) {
    return 1000. * (clock() - start) / CLOCKS_PER_SEC;
}

static double wall_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000. + t.tv_nsec / 1e6;
}

static Building *build(Game *g, int kind, Pos x, Pos y, int dir) {
    for (int p = 0; p < COUNT(machines[kind].cost); p++) {
        Stack s = machines[kind].cost[p];
        if (s.n) gain(g, s.id, s.n);
    }
    Building *b = place(g, kind, x, y, dir, false);
    if (!b || b->ghost) return NULL;
    for (int row = 0; row < TILE; row++)
        for (int col = 0; col < TILE; col++)
            if (matter(&g->w, b->x + col, b->y + row) != M_FRAME) return NULL;
    return b;
}

static bool install(Game *g, int lines) {
    game_init(g, 91, EMPTY, false);
    g->silent = true;
    g->s.p.tier = TIERS - 1;
    memset(g->s.p.tech, 1, sizeof g->s.p.tech);
    g->s.p.amount[M_WOOD] = 0;
    rect_cells(&g->w, 0, 0, CH, 1, M_STONE); // Floor under the observer.
    CHECK(lines * COUNT(line) <= MAX_BUILDINGS);
    for (int i = 0; i < lines; i++) {
        Pos x = (66 + i % 25 * 16) * TILE, y = -(i / 25) * 6 * TILE;
        // Four-cell shaft. Two bands of tin must survive every copper pass.
        rect_cells(&g->w, x - SUPPLY, y + 6, SUPPLY, 4, M_SN_ORE);
        rect_cells(&g->w, x - SUPPLY, y + 7, SUPPLY, 2, M_CU_ORE);
        for (int j = 0; j < COUNT(line); j++) {
            int k = line[j].kind, level = line[j].upgrades;
            Building *b = build(g, k, x + line[j].x * TILE, y + line[j].y * TILE, line[j].dir);
            CHECK(b);
            b->filter = line[j].filter;
            if (level) gain(g, P_PLATE, level * (level + 1));
            for (int l = 0; l < level; ++l) CHECK(upgrade_machine(g, b));
            if (line[j].load) {
                Stack s = {line[j].load, SUPPLY};
                gain(g, s.id, s.n);
                CHECK(afford(g, &s, 1, 1) && stock_add(b, s.id, s.n) == s.n);
                pay(g, &s, 1, 1);
            }
        }
    }
    if (lines == MAX_LINES) {
        for (int i = 0; i < SPARES; i++) CHECK(build(g, B_CRATE, (66 + i) * TILE, 6 * TILE, 0));
        CHECK(g->s.used == MAX_BUILDINGS);
        CHECK(!place(g, B_CRATE, (66 + SPARES) * TILE, 6 * TILE, 0, true));
    }
    for (int id = 1; id < ITEM_COUNT; id++) CHECK(!inventory(g, id));
    tick_clock(&g->w);
    world_trim(&g->w, CACHE);
    CHECK(!g->w.io_error && g->w.resident <= CACHE && g->w.stored);
    return true;
}

static bool checkpoint(Game *g) {
    char path[] = "/tmp/timtech-industrial-XXXXXX";
    int fd = mkstemp(path);
    CHECK(fd >= 0);
    close(fd);
    struct stat st;
    clock_t start = clock();
    bool saved = save_game(g, path) && !stat(path, &st);
    double save = milliseconds(start);
    uint64_t elapsed=g->s.p.elapsed;
    double begin=wall_ms();
    CHECK(saved&&start_autosave(g,path));
    double capture=wall_ms()-begin;
    tick_game(g,0,0,false);
    CHECK(finish_autosave(g,true)==SAVE_DONE);
    double complete=wall_ms()-begin;
    printf("Autosave: %.2f ms foreground, %.2f ms until durable including a live tick.\n",capture,complete);
    start = clock();
    bool loaded = load_game(g, path)&&g->s.p.elapsed==elapsed;
    double load = milliseconds(start);
    unlink(path);
    CHECK(loaded && !g->w.io_error && g->w.resident <= 128);
    printf("Checkpoint: %lld bytes, %.1f ms save, %.1f ms load (CPU), %d/%d chunks resident\n",
           (long long)st.st_size, save, load, g->w.resident, g->w.total);
    return true;
}

// Count cargo in transit as well as stock. Check every recipe's material
// balance, including the charcoal spent and the washer's waste water.
static bool audit(Game *g, int lines, int cuts, int previous) {
    int sites = lines * COUNT(line);
    CHECK(g->s.used == (lines == MAX_LINES ? MAX_BUILDINGS : sites));
    int stock[ITEM_COUNT] = {0};
    uint64_t delivered = 0;
    for (int i = 0; i < g->s.used; i++) {
        Building *b = &g->s.buildings[i];
        CHECK(b->kind == (i < sites ? line[i % COUNT(line)].kind : B_CRATE) && !b->ghost);
        if (i >= sites) CHECK(building_at(g, (66 + i - sites) * TILE, 6 * TILE) == b);
        if (b->kind == B_DRILL) CHECK(b->made == (uint64_t)cuts && b->filter == M_CU_ORE);
        if (b->kind == B_DEPOT) {
            CHECK(b->made > (uint64_t)previous);
            delivered += b->made;
        }
        for (int j = 0; j < STOCK; j++) stock[b->slots[j].id] += b->slots[j].n;
        stock[b->cargo.id] += b->cargo.n;
    }
    Progress *p = &g->s.p;
    uint64_t *made = p->line_made;
    CHECK(p->drilled == (uint64_t)lines * cuts && p->harvested[M_CU_ORE] == p->drilled);
    CHECK(!p->harvested[M_SN_ORE] && stock[M_CU_ORE] + made[M_CU_GRIT] == p->drilled);
    CHECK(stock[M_CU_GRIT] + made[M_CU_PURE] == made[M_CU_GRIT]);
    CHECK(stock[M_WATER] + stock[M_DIRTY] == lines * SUPPLY && 2u * stock[M_DIRTY] == made[M_CU_PURE]);
    CHECK(!(made[M_CU] % 8) && !(made[P_WIRE] % 12));
    uint64_t smelts = made[M_CU] / 8, draws = made[P_WIRE] / 12;
    CHECK(stock[M_CU_PURE] + 2 * smelts == made[M_CU_PURE]);
    CHECK(stock[M_CHAR] + smelts == (uint64_t)lines * SUPPLY);
    CHECK(stock[M_CU] + 2 * draws == made[M_CU]);
    CHECK(stock[P_WIRE] + delivered == made[P_WIRE]);
    CHECK(delivered == p->delivered && delivered == (uint64_t)inventory(g, P_WIRE));
    return true;
}

static int compare_time(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static const char *milestone(int tick) {
    switch (tick) {
    case 1: return "first";
    case 4: return "first cut";
    case DAY + NIGHT / 2 + 1: return "after load";
    case DAY + NIGHT + 1: return "power restored";
    case DAY + NIGHT + 4: return "first cut after load";
    default: return NULL;
    }
}

static bool run(Game *g, int lines) {
    bool maximum = lines == MAX_LINES;
    clock_t start = clock();
    CHECK(install(g, lines));
    printf("Industrial: %d sites, %d lines, %.1f CPU ms to install and trim to %d chunks\n",
           g->s.used, lines, milliseconds(start), CACHE);
    double elapsed = 0, sample[TICKS];
    double warm[2 * DAY];
    int warmed = 0, over = 0, wall_slow = 0;
    int first = 0, count = 0, peak = 0, slow = 0;
    // Sample noon, midnight and the following noon without waiting a full
    // solar day. Use the full game loop, with the player away from the mine.
    for (int phase = 0; phase < 3; phase++) {
        g->w.tick = phase * 5400;
        int ticks = phase == 1 ? NIGHT : DAY;
        for (int i = 0; i < ticks; i++) {
            double start_wall = maximum ? wall_ms() : 0;
            start = clock();
            tick_game(g, 0, 0, false);
            double dt = milliseconds(start);
            if (maximum) {
                double wall = wall_ms() - start_wall;
                wall_slow += wall > 1000. / 30;
                const char *event = milestone(count + 1);
                if (event)
                    printf("Tick %d (%s): %.3f CPU ms, %.3f wall ms, %d resident chunks\n",
                           count + 1, event, dt, wall, g->w.resident);
                // Allow two full solar scan cycles after each start.
                if (phase != 1 && i >= 30) {
                    warm[warmed++] = wall;
                    over += wall > 1000. / 30;
                }
            }
            elapsed += dt;
            sample[count] = dt;
            if (dt > sample[peak]) peak = count;
            slow += dt > 1000. / 30;
            ++count;
            CHECK(!g->w.io_error);
            if (phase == 1) {
                CHECK(inventory(g, P_WIRE) == first && g->s.p.drilled == (uint64_t)lines * DAY / 4);
                if (i == NIGHT / 2 - 1) CHECK(checkpoint(g));
            }
        }
        CHECK(g->network_count > 0);
        int demand = 0;
        for (int n = 1; n <= g->network_count; n++) {
            Network *net = &g->networks[n];
            demand += net->demand;
            CHECK(phase == 1 ? !net->generated && !net->percent : net->percent == 100);
        }
        CHECK(demand == lines * (48 + 80 + 4));
        CHECK(audit(g, lines, phase == 2 ? 2 * SUPPLY : SUPPLY, phase == 2 ? first / lines : 0));
        if (!phase) first = inventory(g, P_WIRE);
    }
    CHECK(inventory(g, P_WIRE) > first);
    for (int i = 0; i < lines * COUNT(line); i += COUNT(line)) {
        Building *b = &g->s.buildings[i];
        for (int d = 1; d <= SUPPLY; d++) {
            CHECK(matter(&g->w, b->x - d, b->y + 6) == M_SN_ORE);
            CHECK(!matter(&g->w, b->x - d, b->y + 7) && !matter(&g->w, b->x - d, b->y + 8));
            CHECK(matter(&g->w, b->x - d, b->y + 9) == M_SN_ORE);
        }
    }
    CHECK(count == TICKS && !g->w.io_error);
    if (maximum) {
        qsort(warm, warmed, sizeof *warm, compare_time);
        printf("Maximum: %d production sites + %d crates, %llu wire made, %llu in transit or stock\n",
               lines * COUNT(line), SPARES, (unsigned long long)g->s.p.line_made[P_WIRE],
               (unsigned long long)(g->s.p.line_made[P_WIRE] - g->s.p.delivered));
        printf("Warm daylight wall ms/tick: %.3f median, %.3f p95, %.3f peak\n",
               (warm[warmed / 2 - 1] + warm[warmed / 2]) / 2,
               warm[(95 * warmed + 99) / 100 - 1], warm[warmed - 1]);
        printf("Wall time over 33.33 ms: %d/%d warm daylight ticks, %d/%d overall\n",
               over, warmed, wall_slow, count);
    }
    qsort(sample, count, sizeof *sample, compare_time);
    printf("Industrial: %llu ore, %d wire in pack (%d before outage), %d ticks, "
           "no rendering\n", (unsigned long long)g->s.p.drilled, inventory(g, P_WIRE), first, count);
    printf("CPU ms/tick: %.3f mean, %.3f median, %.3f p95, %.3f peak at tick %d, %d over 33.33 ms\n",
           elapsed / count, sample[count / 2], sample[(95 * count + 99) / 100 - 1], sample[count - 1],
           peak + 1, slow);
    return true;
}

int test_industrial(void) {
    Game *g = calloc(1, sizeof *g);
    if (!g) return 1;
    const char *scale = getenv("TIMTECH_SCALE");
    const char *maximum = getenv("TIMTECH_MAXIMUM");
    int lines = scale && !strcmp(scale, "1") ? 1000 : 32;
    if (maximum && !strcmp(maximum, "1")) lines = MAX_LINES;
    bool ok = run(g, lines);
    game_free(g);
    free(g);
    return !ok;
}
