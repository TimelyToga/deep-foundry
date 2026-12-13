#define _POSIX_C_SOURCE 200809L
#include "game.h"
#include "circuit.h"
#include <unistd.h>

#define CHECK(cond)                                                                                          \
    do {                                                                                                     \
        if (!(cond)) {                                                                                       \
            fprintf(stderr, "Bridge %s line %d, tick %u: %s\n", __func__, __LINE__, g->w.tick, #cond);      \
            return false;                                                                                    \
        }                                                                                                    \
    } while (0)

static void step(Game *g, int ticks) {
    while (ticks--) {
        tick_clock(&g->w);
        tick_factory(g);
        sim_tick(&g->w, 100000, 100000, 64, 64);
    }
}

static Building *buy(Game *g, int k, int x, int y, int dir) {
    g->s.p.tech[machines[k].tech] = true;
    for (int i = 0; i < 3; i++) {
        Stack s = machines[k].cost[i];
        gain(g, s.id, s.n);
    }
    return place(g, k, x, y, dir, false);
}

// Crate <- sensor | wire, /2, delay, toggle, lamp | switch -> drawbench.
// Work must stop on lost power, manual pause, or the end of a pulse train.
static bool line(Game *g) {
    Building *crate = buy(g, B_CRATE, -32, 0, 0);
    Building *sensor = buy(g, B_SENSOR, -16, 0, 2);
    Building *sw = buy(g, B_SWITCH, 16, 0, 0);
    Building *mill = buy(g, B_WIREMILL, 32, 0, 0);
    Building *turbine = buy(g, B_TURBINE, 32, 16, 0);
    CHECK(crate && sensor && sw && mill && turbine);
    CHECK(stock_add(crate, M_CU_ORE, 1) && stock_add(mill, M_CU, 4) == 4);
    sensor->filter = M_CU_ORE;
    for (int x = 0; x < 16; x++) {
        int mode = x == 2 ? GATE_DIV2 : x == 7 ? GATE_DELAY8 : x == 10 ? GATE_TOGGLE : 0;
        Id id = mode ? M_DIODE : x == 15 ? M_LAMP : M_WIRE;
        gain(g, id, 1);
        CHECK(spray_configured(g, x, 8, 0, id, mode, 0) && !inventory(g, id));
    }
    int work = 0;
    for (int t = 1; t <= 110; t++) {
        if (t == 58) CHECK(stock_add(turbine, M_STEAM, 1));
        if (t == 70 || t == 73) {
            turbine->disabled = t == 70;
            g->power_dirty = true;
        }
        if (t == 76 || t == 79) {
            mill->disabled = t == 76;
            g->power_dirty = true;
        }
        if (t == 81) sensor->filter = M_FE_ORE;
        step(g, 1);
        CHECK(sensor->signal == (t <= 80));
        CHECK((read_cell(&g->w, 0, 8).aux == 11) == (t <= 80 && t % 16 == 0));
        // The second sensor pulse reaches the lamp on tick 53. The toggle
        // repeats once on 69 before the fourth input switches it off.
        CHECK((read_cell(&g->w, 15, 8).aux == 12) == (t == 53 || t == 69));
        bool enabled = t >= 54 && t < 90;
        CHECK(sw->signal == enabled);
        if (!enabled || mill->disabled) CHECK(mill->status == PAUSED);
        else if (t < 58 || turbine->disabled) CHECK(mill->status == NO_POWER);
        else work++;
        CHECK(mill->progress == work % 24 && mill->made == (uint64_t)(work / 24 * 12));
    }
    CHECK(work == 26 && turbine->fuel == 8 * 160 - 20 * work);
    CHECK(stock_count(mill, M_CU) == 2 && stock_count(mill, P_WIRE) == 12);
    CHECK(!inventory(g, P_WIRE) && g->s.p.line_made[P_WIRE] == 12);
    return true;
}

static bool clocks(Game *g) {
    Building *sw = buy(g, B_SWITCH, 0, 0, 0);
    Building *mill = buy(g, B_CRUSHER, 16, 0, 0);
    CHECK(sw && mill && stock_add(mill, M_CU_ORE, 8) == 8);
    put(&g->w, -1, 8, cell(M_WIRE));
    put(&g->w, -2, 8, cell(M_CELL));
    for (int t = 1; t <= 64; t++) {
        step(g, 1);
        CHECK(sw->signal == (t >= 17));
    }
    CHECK(mill->made == 4 && read_cell(&g->w, -1, 8).aux == 12);
    // Freeze the edge and evict the clock page. A saved switch must still
    // count down and expire even if its input never leaves 12.
    put(&g->w, -3, 8, cell(M_STASIS));
    tick_clock(&g->w);
    CHECK(at(&g->w, 0, 0));
    world_trim(&g->w, 1);
    const Chunk *page = world_probe(&g->w, -1, 0);
    CHECK(page && !page->c);
    tick_factory(g);
    sim_tick(&g->w, 100000, 100000, 64, 64);
    CHECK(sw->counter == 20);
    step(g, 5);
    char path[] = "timtech-bridge-XXXXXX";
    int fd = mkstemp(path);
    CHECK(fd >= 0);
    close(fd);
    bool restored = save_game(g, path) && load_game(g, path);
    unlink(path);
    CHECK(restored && sw->counter == 15);
    step(g, 14);
    CHECK(sw->signal && sw->counter == 1);
    step(g, 1);
    CHECK(!sw->signal && mill->status == PAUSED);
    step(g, 48);
    CHECK(!sw->signal && mill->progress == 20 && read_cell(&g->w, -1, 8).aux == 12);
    put(&g->w, -3, 8, cell(M_AIR));
    step(g, 32);
    CHECK(sw->signal && mill->made == 6);
    return true;
}

static bool ports(Game *g) {
    // Both rear ports face an untouched chunk. The front of the sensor
    // faces a real item, so even an active output must leave that page absent.
    Building *sensor = buy(g, B_SENSOR, 0, 0, 0);
    Building *crate = buy(g, B_CRATE, 16, 0, 0);
    Building *sw = buy(g, B_SWITCH, 0, 32, 0);
    CHECK(sensor && crate && sw && stock_add(crate, M_WOOD, 1));
    step(g, 32);
    CHECK(sensor->signal && !sw->signal && g->w.total == 1);
    put(&g->w, -1, 7, cell(M_WIRE));
    put(&g->w, -1, 40, cell(M_CU));
    put(&g->w, -2, 40, cell(M_CELL));
    step(g, 15);
    tick_clock(&g->w);
    tick_factory(g);
    sim_tick(&g->w, 0, 0, 64, 64);
    CHECK(!read_cell(&g->w, -1, 7).aux);
    // A conducting metal does not form a switch contact even when charged.
    CHECK(read_cell(&g->w, -1, 40).aux == 12);
    step(g, 1);
    CHECK(!sw->signal);
    // Rotate to vertical ports and send a real pulse down a one-tile gap.
    sensor->dir = 3;
    sw->dir = 1;
    sensor->filter = M_GLASS;
    put(&g->w, 8, -1, cell(M_GLASS));
    put(&g->w, 8, 16, cell(M_LAMP));
    rect_cells(&g->w, 8, 17, 1, 15, M_WIRE);
    step(g, 15);
    CHECK(read_cell(&g->w, 8, 16).aux == 11);
    sensor->disabled = true;
    step(g, 14);
    CHECK(!sensor->signal && !sw->signal && read_cell(&g->w, 8, 31).aux == 12);
    step(g, 1);
    CHECK(sw->signal && sw->counter == 20);
    step(g, 20);
    CHECK(!sw->signal);
    return true;
}

// Only the two endpoint chunks stay active off screen. A long wire must
// wait at the intervening chunk until that part of the world runs again.
static bool sleeping(Game *g) {
    Building *crate = buy(g, B_CRATE, -32, 0, 0);
    Building *sensor = buy(g, B_SENSOR, -16, 0, 2);
    Building *sw = buy(g, B_SWITCH, 3 * CH, 0, 0);
    CHECK(crate && sensor && sw && stock_add(crate, M_WOOD, 1));
    rect_cells(&g->w, 0, 8, 3 * CH, 1, M_WIRE);
    for (int t = 0; t < 240; t++) {
        step(g, 1);
        CHECK(!sw->signal);
    }
    CHECK(read_cell(&g->w, CH, 8).aux == 12 && !read_cell(&g->w, CH + 1, 8).aux);
    for (int t = 0; t < 2 * CH; t++) {
        tick_clock(&g->w);
        tick_factory(g);
        sim_tick(&g->w, CH + CH / 2, 8, CH, CH);
    }
    CHECK(sw->signal && sw->counter == 20);
    return true;
}

int test_bridge(void) {
    bool (*checks[])(Game *) = {line, clocks, ports, sleeping};
    Game *g = calloc(1, sizeof(*g));
    if (!g) return 1;
    for (int i = 0; i < COUNT(checks); i++) {
        game_init(g, 27, EMPTY, false);
        g->silent = true;
        bool ok = checks[i](g);
        game_free(g);
        if (!ok) {
            free(g);
            return 1;
        }
    }
    free(g);
    return 0;
}
