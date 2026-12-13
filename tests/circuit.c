#include "circuit.h"

#define CHECK(cond)                                                                                          \
    do {                                                                                                     \
        if (!(cond)) {                                                                                       \
            fprintf(stderr, "circuit %s line %d, tick %u: %s\n", __func__, __LINE__, w->tick, #cond);        \
            return false;                                                                                    \
        }                                                                                                    \
    } while (0)

static void run(World *w, int n) {
    while (n--) {
        tick_clock(w);
        sim_tick(w, 0, 0, 192, 192);
    }
}

static Cell pulse(void) {
    Cell c = cell(M_WIRE);
    c.aux = 12;
    return c;
}

static bool configuration(World *w) {
    for (Id id = 0; id < MAT_COUNT; id++) {
        Cell base = cell(id), plain = circuit_cell(id, 0, 0);
        CHECK(!memcmp(&base, &plain, sizeof(Cell)));
        int n = circuit_turns(id);
        CHECK(n == 1 || n == 2 || n == 4);
        for (int mode = 0; mode < circuit_modes(id); mode++) {
            CHECK(*circuit_mode(id, mode) && strlen(circuit_mode(id, mode)) <= 16);
            CHECK(*circuit_help(id, mode) && strlen(circuit_help(id, mode)) <= 170);
            for (int turn = 0; turn < n; turn++) {
                Cell c = circuit_cell(id, mode, turn);
                c.t = 348;
                c.aux |= 10;
                c.vy = 3;
                c.age = 7;
                CHECK(circuit_setting(c) == mode && circuit_turn(c) == turn);
                Cell d = circuit_rotate(c, -1);
                CHECK(circuit_setting(d) == mode && circuit_turn(d) == mod(turn - 1, n));
                d = circuit_rotate(d, 1);
                CHECK(!memcmp(&c, &d, sizeof c));
            }
        }
    }
    Cell old = cell(M_DIODE);
    old.vx = 2; // a loom in an old save could add a small velocity
    CHECK(circuit_turn(old) == 0 && circuit_setting(old) == 0);
    old = cell(M_MIRROR);
    old.aux = 1;
    CHECK(circuit_turn(old) == 1 && !circuit_rotate(old, 1).aux);
    return true;
}

// Each junction lies on a four-chunk corner. Rotate so sources both precede
// and follow the gate in scan order, including the negative half of the map.
static bool truth_tables(World *w) {
    const int dx[] = {1, 0, -1, 0}, dy[] = {0, 1, 0, -1};
    const int modes[] = {GATE_PASS, GATE_AND, GATE_XOR, GATE_OR, GATE_INHIBIT, GATE_CROSS};
    const int expected[][4] = {{0, 1, 0, 1}, {0, 0, 0, 1}, {0, 1, 1, 0},
                               {0, 1, 1, 1}, {0, 1, 0, 0}, {0, 1, 2, 3}};
    for (int i = 0; i < COUNT(modes); i++) {
        for (int in = 0; in < 4; in++) {
            for (int turn = 0; turn < 4; turn++) {
                int a = dx[turn], b = dy[turn], x = -64, y = 64;
                put(w, x, y, circuit_cell(M_DIODE, modes[i], turn));
                put(w, x - a, y - b, in & 1 ? pulse() : cell(M_WIRE));
                put(w, x + b, y - a, in & 2 ? pulse() : cell(M_WIRE));
                put(w, x + a, y + b, cell(M_LAMP));
                put(w, x - b, y + a, cell(M_LAMP));
                run(w, 1);
                CHECK(!read_cell(w, x + a, y + b).aux && !read_cell(w, x - b, y + a).aux);
                run(w, 1);
                int out =
                    (read_cell(w, x + a, y + b).aux == 12) | ((read_cell(w, x - b, y + a).aux == 12) << 1);
                CHECK(out == expected[i][in]);
            }
        }
    }
    // One tick apart cannot satisfy AND, even with both wires glowing.
    put(w, 0, 0, circuit_cell(M_DIODE, GATE_AND, 0));
    put(w, 1, 0, cell(M_LAMP));
    put(w, -1, 0, pulse());
    run(w, 1);
    put(w, 0, -1, pulse());
    run(w, 2);
    CHECK(!read_cell(w, 1, 0).aux);
    return true;
}

static bool clocks(World *w) {
    const int periods[] = {16, 24, 32, 48, 64};
    for (int i = 0; i < COUNT(periods); i++) {
        put(w, 63, 5 * i, circuit_cell(M_CELL, i, 0));
        put(w, 64, 5 * i, cell(M_LAMP));
    }
    for (int i = 0; i < 4; i++) {
        int mode = (int[]){GATE_DIV2, GATE_DIV4, GATE_DELAY8, GATE_TOGGLE}[i];
        put(w, -65, 5 * i, cell(M_CELL));
        put(w, -64, 5 * i, circuit_cell(M_DIODE, mode, 0));
        put(w, -63, 5 * i, cell(M_LAMP));
    }
    for (int t = 1; t <= 151; t++) {
        run(w, 1);
        for (int i = 0; i < COUNT(periods); i++)
            CHECK((read_cell(w, 64, 5 * i).aux == 12) == (t % periods[i] == 0));
        CHECK((read_cell(w, -63, 0).aux == 12) == (t > 1 && t % 32 == 1));
        CHECK((read_cell(w, -63, 5).aux == 12) == (t > 1 && t % 64 == 1));
        CHECK((read_cell(w, -63, 10).aux == 12) == (t > 8 && t % 16 == 8));
        CHECK((read_cell(w, -63, 15).aux == 12) == (t % 32 == 17));
    }
    return true;
}

static bool memory(World *w) {
    put(w, 0, 0, circuit_cell(M_DIODE, GATE_LATCH, 0));
    put(w, -1, 0, pulse());
    put(w, 1, 0, cell(M_LAMP));
    run(w, 2);
    CHECK(read_cell(w, 1, 0).aux == 12);
    run(w, 15);
    CHECK(!read_cell(w, 1, 0).aux);
    run(w, 1);
    CHECK(read_cell(w, 1, 0).aux == 12);
    put(w, 0, -1, pulse());
    run(w, 16);
    CHECK(!read_cell(w, 1, 0).aux && !read_cell(w, 0, 0).age);
    put(w, -1, 0, pulse());
    put(w, 0, -1, pulse());
    run(w, 20);
    CHECK(!read_cell(w, 1, 0).aux && !read_cell(w, 0, 0).age);
    // Two closely spaced pulses travel through a delay independently.
    put(w, -1, 0, pulse());
    put(w, 0, 0, circuit_cell(M_DIODE, GATE_DELAY8, 0));
    put(w, 1, 0, circuit_cell(M_DIODE, GATE_DIV2, 0));
    put(w, 2, 0, cell(M_LAMP));
    run(w, 2);
    put(w, -1, 0, pulse());
    run(w, 9);
    CHECK(!read_cell(w, 2, 0).aux);
    run(w, 1);
    CHECK(read_cell(w, 2, 0).aux == 12);
    run(w, 28);
    CHECK(!w->active_blocks);
    return true;
}

static bool suspended(World *w) {
    put(w, 17, 15, pulse());
    put(w, 17, 16, circuit_cell(M_DIODE, GATE_DELAY8, 1));
    put(w, 17, 17, cell(M_LAMP));
    run(w, 1);
    Cell before = read_cell(w, 17, 16);
    put(w, 20, 16, cell(M_STASIS));
    run(w, 16);
    Cell after = read_cell(w, 17, 16);
    CHECK(!memcmp(&before, &after, sizeof before));
    CHECK(!read_cell(w, 17, 17).aux);
    put(w, 20, 16, cell(M_AIR));
    run(w, 3);

    // Save during the delay, release all resident pages, then restore.
    uint8_t packed[2 * AREA * sizeof(Cell)];
    uint32_t length, tick = w->tick;
    Chunk *chunk = at(w, 17, 16);
    uint64_t awake = chunk->awake | chunk->pending;
    CHECK(world_pack(w, chunk, packed, &length));
    world_free(w);
    world_init(w, 832, EMPTY);
    w->tick = tick;
    CHECK(world_unpack(w, 0, 0, awake, 0, packed, length));
    for (int i = 1; i <= 24; i++) {
        run(w, 1);
        CHECK((read_cell(w, 17, 17).aux == 12) == (i == 5));
    }
    CHECK(!w->active_blocks);
    return true;
}

static bool alarm(World *w) {
    // The two sensors in the tank alarm example feed a single latch.
    w->gravity = 0;
    put(w, -1, 64, circuit_cell(M_SOLAR, 2, 0));
    put(w, 0, 63, circuit_cell(M_SOLAR, 3, 1));
    put(w, 0, 64, circuit_cell(M_DIODE, GATE_LATCH, 0));
    put(w, 1, 64, cell(M_LAMP));
    run(w, 16);
    CHECK(!w->active_blocks);
    put(w, -2, 64, cell(M_WATER));
    run(w, 17);
    CHECK(read_cell(w, 1, 64).aux == 12);
    put(w, -2, 64, cell(M_AIR));
    run(w, 32);
    CHECK(read_cell(w, 1, 64).aux == 12);
    put(w, 0, 62, cell(M_SAND));
    run(w, 16);
    CHECK(!read_cell(w, 1, 64).aux && !read_cell(w, 0, 64).age);
    return true;
}

static bool sensors(World *w) {
    const Id samples[] = {M_WATER, M_SAND, M_OXYGEN, M_GLASS};
    for (int i = 0; i < COUNT(samples); i++) {
        int y = 6 * i;
        rect_cells(w, -2, y - 1, 3, 3, M_INSULATOR);
        put(w, -1, y, cell(M_AIR));
        put(w, 0, y, circuit_cell(M_SOLAR, i + 2, 0));
        put(w, 1, y, cell(M_LAMP));
    }
    run(w, 16);
    for (int i = 0; i < COUNT(samples); i++) {
        CHECK(!read_cell(w, 1, 6 * i).aux);
        put(w, -1, 6 * i, cell(samples[i]));
    }
    run(w, 16);
    for (int i = 0; i < COUNT(samples); i++) {
        CHECK(read_cell(w, 1, 6 * i).aux == 12);
        put(w, -1, 6 * i, cell(i == 3 ? M_AIR : M_GLASS));
    }
    run(w, 16);
    for (int i = 0; i < COUNT(samples); i++)
        CHECK(!read_cell(w, 1, 6 * i).aux);
    const int limits[] = {85, 200, 600, 0, -80};
    run(w, 15);
    for (int i = 0; i < COUNT(limits); i++) {
        Cell c = circuit_cell(M_THERMAL, i, 0);
        c.t = limits[i];
        put(w, 63, 6 * i, c);
        put(w, 64, 6 * i, heated(M_LAMP, c.t));
        c.t += i < 3 ? -1 : 1;
        put(w, 63, 6 * i + 3, c);
        put(w, 64, 6 * i + 3, heated(M_LAMP, c.t));
    }
    run(w, 1);
    for (int i = 0; i < COUNT(limits); i++) {
        CHECK(read_cell(w, 64, 6 * i).aux == 12);
        CHECK(!read_cell(w, 64, 6 * i + 3).aux);
    }
    return true;
}

static bool photons(World *w) {
    put(w, 0, 63, circuit_cell(M_SUNSTONE, 1, 1));
    put(w, -1, 63, pulse()); // wrong side
    put(w, 0, 67, circuit_cell(M_SOLAR, 1, 1));
    put(w, 1, 67, pulse()); // light-only detector
    put(w, 0, 68, cell(M_LAMP));
    run(w, 18);
    CHECK(!matter(w, 0, 64) && !read_cell(w, 0, 68).aux);
    put(w, 0, 62, pulse());
    run(w, 2);
    CHECK(matter(w, 0, 64) == M_BEAM && read_cell(w, 0, 64).vy == 1);
    run(w, 2);
    CHECK(read_cell(w, 0, 68).aux == 12 && !read_cell(w, 1, 67).aux);
    run(w, 14);
    CHECK(!read_cell(w, 0, 68).aux);
    put(w, -63, 0, circuit_cell(M_SUNSTONE, 0, 2));
    put(w, -66, 0, circuit_cell(M_MIRROR, 0, 1));
    put(w, -65, -2, circuit_cell(M_DIODE, GATE_PASS, 3));
    put(w, -65, -3, cell(M_LAMP));
    run(w, 8);
    CHECK(read_cell(w, -65, -3).aux == 12);
    return true;
}

static bool pumps(World *w) {
    w->gravity = 0;
    const int dx[] = {0, 1, 0, -1}, dy[] = {-1, 0, 1, 0};
    for (int i = 0; i < 4; i++) {
        int x = 64, y = 64;
        put(w, x, y, circuit_cell(M_PUMP, 0, i));
        put(w, x - dx[i], y - dy[i], cell(M_WATER));
        put(w, x + dy[i], y - dx[i], pulse());
        run(w, 2);
        Cell out = read_cell(w, x + dx[i], y + dy[i]);
        CHECK(out.id == M_WATER && out.vx == 5 * dx[i] && out.vy == 5 * dy[i]);
        CHECK(!matter(w, x - dx[i], y - dy[i]));
        rect_cells(w, x - 1, y - 1, 3, 3, M_AIR);
    }
    return true;
}

int test_circuit(void) {
    bool (*checks[])(World *) = {configuration, truth_tables, clocks,  memory, suspended,
                                 alarm,         sensors,      photons, pumps};
    World w;
    for (int i = 0; i < COUNT(checks); i++) {
        world_init(&w, 832, EMPTY);
        bool ok = checks[i](&w);
        world_free(&w);
        if (!ok) return 1;
    }
    return 0;
}
