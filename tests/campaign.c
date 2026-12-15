// A reproducible campaign through the public gameplay API. This is a cost and
// production test. Dig exact cells in a finite region, skipping robot travel,
// tunnel clearance, survival, and the motion of loose cells.
#include "game.h"

enum { SEED = 2177, WIDTH = 1536, TOP = -128, RAW = -1, UNREACHABLE = -2 };
typedef struct {
    int cells, batches, jobs, work, study;
} Totals;
typedef struct {
    Game *g;
    int deposits[TIERS][MAT_COUNT], available[MAT_COUNT], cursor[MAT_COUNT];
    int route[ITEM_COUNT], held[ITEM_COUNT], expected[ITEM_COUNT];
    bool possible[B_COUNT];
    Totals sum;
    int work[B_COUNT];
    int panels;
    bool verbose;
} Run;

#define REQUIRE(condition, ...)                                                                            \
    do {                                                                                                   \
        if (!(condition)) {                                                                                \
            fprintf(stderr, "Campaign: " __VA_ARGS__);                                                     \
            fputc('\n', stderr);                                                                           \
            return false;                                                                                  \
        }                                                                                                  \
    } while (0)

// Each generated cell is counted exactly once, at the first tier where the
// robot can reach its stratum and cut the material with the current tool.
static void survey(Run *r) {
    for (int i = 0; i < MAT_COUNT; i++) r->cursor[i] = -1;
    for (int y = TOP; y < depths[TIERS - 1] + 384; y++)
        for (int x = -WIDTH / 2; x < WIDTH / 2; x++) {
            Id raw = matter(&r->g->w, x, y);
            if (!diggable(raw, TIERS - 1)) continue;
            int first = max_i(mat[raw].hardness, layer(y));
            Id id = mined(raw);
            if (r->cursor[id] < 0) r->cursor[id] = (y - TOP) * WIDTH + x + WIDTH / 2;
            r->deposits[first][id]++;
        }
}

static bool gather(Run *r, Id id, int n) {
    Game *g = r->g;
    int total = (int)g->s.p.harvested[id] + n;
    REQUIRE(total <= r->available[id], "%s needs %d cells, found %d", name_of(id), total, r->available[id]);
    while (n) {
        int i = r->cursor[id]++, x = i % WIDTH - WIDTH / 2, y = i / WIDTH + TOP;
        REQUIRE(y < depths[TIERS - 1] + 384 && layer(y) <= rank_of(g), "out of reach: %s", name_of(id));
        if (mined(matter(&g->w, x, y)) != id) continue;
        REQUIRE(dig(g, x, y, 0) == 1, "cannot mine %s at %d,%d", name_of(id), x, y);
        r->sum.cells++;
        n--;
    }
    REQUIRE(g->s.p.seen[id] && (int)g->s.p.harvested[id] == total, "unrecorded harvest of %s", name_of(id));
    return true;
}

static bool possible(const Run *r, const Stack *s, int n) {
    for (int i = 0; i < n; i++)
        if (s[i].id && r->route[s[i].id] == UNREACHABLE) return false;
    return true;
}

static bool usable_recipe(const Run *r, const Recipe *p) {
    // This route never constructs optional high-yield thermal rooms.
    return p->machine < B_KILN_ROOM && unlocked(r->g, p->tech) && r->possible[p->machine] &&
           possible(r, p->in, COUNT(p->in));
}

// Expand from mineable cells through affordable construction and crafting.
// Only accept a route if all its dependencies already have routes. This also
// catches bootstrap cycles (e.g. a press requiring a plate made by a press).
static void routes(Run *r) {
    Game *g = r->g;
    for (int i = 1; i < ITEM_COUNT; i++)
        r->route[i] = i < MAT_COUNT && (int)g->s.p.harvested[i] < r->available[i] ? RAW : UNREACHABLE;
    memset(r->possible, 0, sizeof r->possible);
    r->possible[B_NONE] = true;
    bool changed;
    do {
        changed = false;
        for (int b = 1; b < B_COUNT; b++) {
            const Machine *m = &machines[b];
            if (!r->possible[b] && unlocked(g, m->tech) && possible(r, m->cost, COUNT(m->cost))) {
                r->possible[b] = true;
                changed = true;
            }
        }
        for (int i = 0; i < recipe_count; i++) {
            Recipe *p = &recipes[i];
            if (!usable_recipe(r, p)) continue;
            if (r->route[p->out.id] == UNREACHABLE) {
                r->route[p->out.id] = i;
                changed = true;
            }
        }
        // Some inputs, such as waste water, may exist only as byproducts.
        if (!changed)
            for (int i = 0; i < recipe_count; i++) {
                Recipe *p = &recipes[i];
                if (!p->by.id || p->by.n <= 0 || r->route[p->by.id] != UNREACHABLE) continue;
                if (!usable_recipe(r, p)) continue;
                r->route[p->by.id] = i;
                changed = true;
            }
    } while (changed);
}

static bool supply(Run *r, const Stack *cost, int n, int times);

// Every transaction must debit the exact cost computed by supply().
static bool paid(Run *r) {
    for (int i = 1; i < ITEM_COUNT; i++) {
        REQUIRE(inventory(r->g, i) == r->expected[i], "expected %d %s after payment, got %d",
                r->expected[i], name_of(i), inventory(r->g, i));
    }
    return true;
}

static bool construct(Run *r, int kind) {
    Game *g = r->g;
    const Machine *m = &machines[kind];
    REQUIRE(r->possible[kind], "cannot construct %s", m->name);
    REQUIRE(supply(r, m->cost, COUNT(m->cost), 1), "building %s", m->name);
    int index = g->s.used - r->panels;
    int x = index % 6 * TILE, y = (-12 + index / 6) * TILE;
    if (kind == B_SOLAR) {
        x = (r->panels % 2 ? -(r->panels + 1) / 2 : r->panels / 2) * TILE;
        y = -13 * TILE;
    }
    const char *error = can_build(g, kind, x, y);
    REQUIRE(!error, "%s placement: %s", m->name, error);
    Building *b = place(g, kind, x, y, 0, false);
    REQUIRE(b && !b->ghost && b->kind == kind && paid(r), "failed to place %s", m->name);
    tick_factory(g);
    if (kind == B_SOLAR) r->panels++;
    else if (watts_used(b)) {
        // One continuous unshaded solar row feeds the bench array below it.
        while (b->fraction < 100) {
            REQUIRE(r->panels < 128 && construct(r, B_SOLAR), "cannot power %s", m->name);
        }
    }
    return true;
}

static bool obtain(Run *r, Id id, int count) {
    Game *g = r->g;
    int need = count - inventory(g, id);
    if (need <= 0) return true;
    int i = r->route[id];
    if (i == RAW) {
        int left = r->available[id] - (int)g->s.p.harvested[id];
        if (need <= left) return gather(r, id, need);
        // Exhaust a small natural deposit, then use a workshop recipe if one exists.
        if (!gather(r, id, left)) return false;
        need -= left;
        routes(r);
        i = r->route[id];
    }
    REQUIRE(i >= 0, "no route for %s in %s", name_of(id), ages[rank_of(g)]);
    Recipe *p = &recipes[i];
    if (p->machine && !first_machine(g, p->machine)) {
        REQUIRE(construct(r, p->machine), "station for %s", name_of(id));
    }
    int yield = id == p->out.id ? p->out.n : p->by.n;
    int batches = (need + yield - 1) / yield;
    REQUIRE(supply(r, p->in, COUNT(p->in), batches), "making %d %s", need, name_of(id));
    Building *b = p->machine ? first_machine(g,p->machine) : NULL;
    if (b) {
        g->s.bot.x = b->x + 8;
        g->s.bot.y = b->y + 16;
        REQUIRE(!station_set(g,b,i,false), "select %s",name_of(id));
    }
    const char *error = b ? station_load(g,b,batches,NULL,true) : queue_handwork(g, i, batches * p->out.n);
    REQUIRE(!error, "%d %s: %s", need, name_of(id), error);
    REQUIRE(paid(r), "payment for %s", name_of(id));
    int start = r->sum.work;
    uint64_t goal = b ? b->made + batches*p->out.n : 0;
    while (b ? b->made < goal : g->s.job_count>0) {
        if (b) tick_factory(g);
        else tick_production(g);
        r->sum.work++;
        REQUIRE(r->sum.work - start <= 2 * p->ticks * batches + 30, "stalled on %s", name_of(id));
    }
    if (b) {
        int taken=0;
        REQUIRE(!station_collect(g,b,&taken) && taken==batches*(p->out.n+p->by.n),
                "take output for %s",name_of(id));
    }
    REQUIRE(inventory(g, id) >= count, "short output for %s", name_of(id));
    REQUIRE(inventory(g, p->out.id) == r->expected[p->out.id] + batches * p->out.n, "batch yield for %s",
            name_of(p->out.id));
    if (p->by.id)
        REQUIRE(inventory(g, p->by.id) == r->expected[p->by.id] + batches * p->by.n,
                "byproduct yield for %s", name_of(p->by.id));
    r->work[p->machine] += r->sum.work - start;
    r->sum.batches += batches;
    r->sum.jobs++;
    return true;
}

static bool supply(Run *r, const Stack *cost, int n, int times) {
    // Set aside earlier ingredients while making the rest of this order.
    for (int i = 0; i < n; i++)
        if (cost[i].id) {
            Id id = cost[i].id;
            r->held[id] += cost[i].n * times;
            if (!obtain(r, id, r->held[id])) return false;
        }
    memcpy(r->expected, r->g->s.p.amount, sizeof r->expected);
    for (int i = 0; i < n; i++)
        if (cost[i].id) {
            r->held[cost[i].id] -= cost[i].n * times;
            r->expected[cost[i].id] -= cost[i].n * times;
        }
    REQUIRE(afford(r->g, cost, n, times), "lost ingredients while preparing an order");
    return true;
}

static bool study(Run *r, int tier) {
    Game *g = r->g;
    for (;;) {
        routes(r);
        if (tier && !first_machine(g, B_LAB) && !construct(r, B_LAB)) return false;
        int next = -1, pending = 0;
        for (int i = 1; i < TECH_COUNT; i++) {
            if (tech_tier(i) != tier || unlocked(g, i)) continue;
            pending++;
            const Tech *t = &techs[i];
            bool ready = possible(r, t->cost, COUNT(t->cost));
            for (int j = 0; j < COUNT(t->requires); j++) {
                int req = t->requires[j];
                if (req > 0 && !unlocked(g, req)) ready = false;
            }
            if (ready) {
                next = i;
                break;
            }
        }
        if (!pending) return true;
        if (next < 0) {
            for (int i = 1; i < TECH_COUNT; i++) {
                if (tech_tier(i) != tier || unlocked(g, i)) continue;
                const Tech *t = &techs[i];
                fprintf(stderr, "Campaign: blocked at %s", t->name);
                for (int j = 0; j < COUNT(t->cost); j++) {
                    Id id = t->cost[j].id;
                    if (id && r->route[id] == UNREACHABLE) fprintf(stderr, ", missing %s", name_of(id));
                }
                fputc('\n', stderr);
            }
            return false;
        }
        const Tech *t = &techs[next];
        REQUIRE(supply(r, t->cost, COUNT(t->cost), 1), "researching %s", t->name);
        int ticks = research_cost(g, next);
        REQUIRE(can_research(g, next) && research(g, next) && paid(r), "cannot start %s", t->name);
        for (int j = 0; j < ticks; j++) tick_production(g);
        REQUIRE(g->s.p.tech[next], "cannot finish %s", t->name);
        r->sum.study += ticks;
    }
}

static bool run_campaign(Run *r) {
    Game *g = r->g;
    REQUIRE(!g->s.p.sandbox && g->s.p.tech[T_FREE] && !g->s.p.tier && !g->s.p.won && !g->s.used,
            "invalid starting progression");
    for (int i = 1; i < ITEM_COUNT; i++)
        REQUIRE(inventory(g, i) == (i == M_WOOD ? 32 : 0), "unexpected starting %s", name_of(i));
    survey(r);
    for (int i = 0; i < element_count; i++) {
        Element e = elements[i];
        if (e.ore) REQUIRE(r->deposits[e.tier][e.ore] > 0, "no %s in tier %d", name_of(e.ore), e.tier);
    }
    if (r->verbose) {
        printf("Seed %u, survey x=[%d,%d], y=[%d,%d], exact dig, static terrain\n", g->w.seed, -WIDTH / 2,
               WIDTH / 2 - 1, TOP, depths[TIERS - 1] + 383);
        puts("Age                 Raw   Jobs Batches Stations Fabrication(s) Research(s)");
    }
    for (int i = 0; i < TIERS; i++) {
        for (int j = 1; j < MAT_COUNT; j++) r->available[j] += r->deposits[i][j];
        Totals a = r->sum;
        int buildings = g->s.used;
        REQUIRE(study(r, i), "age %s", ages[i]);
        const Stage *s = &stages[i];
        REQUIRE(supply(r, s->cost, COUNT(s->cost), 1) && deliver(g) && paid(r), "delivery %s", s->name);
        REQUIRE(i < TIERS - 1 ? (g->s.p.tier == i + 1 && !g->s.p.won) : (g->s.p.won && g->victory),
                "delivery did not advance %s", ages[i]);
        Totals b = r->sum;
        if (r->verbose)
            printf("%-18s %5d %6d %7d %8d %14.1f %11.1f\n", ages[i], b.cells - a.cells, b.jobs - a.jobs,
                   b.batches - a.batches, g->s.used - buildings, (b.work - a.work) / 30.,
                   (b.study - a.study) / 30.);
    }
    for (int i = 0; i < TECH_COUNT; i++) REQUIRE(g->s.p.tech[i], "missing %s", techs[i].name);
    REQUIRE(g->s.p.mastered == TECH_COUNT - 1, "expected %d paid studies, got %d", TECH_COUNT - 1,
            g->s.p.mastered);
    if (r->verbose) {
        Totals s = r->sum;
        printf("Total %d cells, %d orders, %d batches, %d buildings, %d discoveries\n", s.cells, s.jobs,
               s.batches, g->s.used, g->s.p.discovered);
        printf("%.1f min fabrication + %.1f min research (%d solar panels, serial, full sun, no travel or "
               "mining time)\n",
               s.work / 1800., s.study / 1800., r->panels);
        for (int i = 1; i < MAT_COUNT; i++)
            if (g->s.p.harvested[i])
                printf("  %6d / %6d cells  %s\n", (int)g->s.p.harvested[i], r->available[i], name_of(i));
        for (int i = 0; i < B_COUNT; i++)
            if (r->work[i]) printf("  %7.1f min  %s\n", r->work[i] / 1800., machines[i].name);
        for (int i = 1; i < B_COUNT; i++)
            if (!r->possible[i]) printf("  No construction route without rooms: %s\n", machines[i].name);
    }
    return true;
}

static int campaign(uint32_t seed, bool verbose) {
    Run r = {.g = calloc(1, sizeof(Game)), .verbose = verbose};
    if (!r.g) return 1;
    game_init(r.g, seed, PLANET, false);
    r.g->silent = true;
    bool ok = run_campaign(&r);
    if (!ok) fprintf(stderr, "Campaign failed on seed %u\n", seed);
    game_free(r.g);
    free(r.g);
    return !ok;
}

int test_campaign(void) {
    // The second world has a small natural Aether deposit and needs a second source.
    return campaign(SEED, false) || campaign(1035980785, false);
}
int report_balance(void) {
    if (campaign(SEED, true)) return 1;
    const char *sweep = getenv("TIMTECH_SWEEP");
    if (sweep && !strcmp(sweep, "1")) {
        int failures = 0;
        for (int i = 1; i < 64; i++) failures += campaign(scramble(i), false);
        printf("%d/64 campaigns complete\n", 64 - failures);
        return failures != 0;
    }
    return 0;
}
