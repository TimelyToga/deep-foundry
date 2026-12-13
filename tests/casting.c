#include "world.h"

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "casting %s, line %d, tick %u: %s\n", __func__, __LINE__, w->tick, #expr); \
    return false; \
} } while (0)

static void step(World *w, int n) {
    while (n--) {
        tick_clock(w);
        sim_tick(w, 0, 32, 150, 120);
    }
}

static int count(World *w, Id id) {
    int n = 0;
    for (Chunk *c = w->head; c; c = c->next)
        for (int i = 0; i < AREA; i++) n += c->c[i].id == id;
    return n;
}

static bool pour(World *w) {
    // A continuous pour crosses both page boundaries, levels on the
    // insulating floor, then sets from the surface when water is added.
    rect_cells(w, -13, 28, 1, 40, M_HULL_GLASS);
    rect_cells(w, 12, 28, 1, 40, M_HULL_GLASS);
    rect_cells(w, -13, 68, 26, 1, M_HULL_GLASS);
    for (int y = 28; y < 52; ++y)
        for (int x = -2; x < 2; ++x) put(w, x, y, heated(M_CU_MELT, 1800));
    step(w, 10);
    for (int y = 42; y < 62; y++) CHECK(matter(w, -1, y) == M_CU_MELT);
    step(w, 75);
    CHECK(count(w, M_CU_MELT) == 96);
    for (int x = -12; x < 12; x++)
        for (int y = 64; y < 68; y++) CHECK(matter(w, x, y) == M_CU_MELT);
    rect_cells(w, -12, 57, 24, 7, M_WATER);
    step(w, 90);
    CHECK(count(w, M_CU) + count(w, M_CU_MELT) == 96);
    CHECK(count(w, M_CU) > 80 && w->observed[M_STEAM]);
    CHECK(count(w, M_WATER) + count(w, M_STEAM) == 168);
    return true;
}

static bool sand(World *w) {
    rect_cells(w, -12, 68, 24, 1, M_INSULATOR);
    rect_cells(w, -13, 40, 1, 29, M_INSULATOR);
    rect_cells(w, 12, 40, 1, 29, M_INSULATOR);
    rect_cells(w, -12, 64, 24, 4, M_SAND);
    rect_cells(w, -4, 52, 8, 6, M_CU_MELT);
    step(w, 160);
    CHECK(count(w, M_SAND) == 96 && count(w, M_CU) == 48);
    for (int x = -12; x < 12; x++) CHECK(matter(w, x, 64) == M_SAND);
    return true;
}

static bool quench(World *w) {
    // Contact in free fall cannot leave a permanent floating block.
    for (int down = -1; down <= 1; down += 2) {
        w->gravity = down;
        int x = down * 64, y = 64 - down * 5;
        put(w, x, 64 + down * 4, cell(M_INSULATOR));
        put(w, x, y, cell(M_CU_MELT));
        put(w, x - 1, y, cell(M_WATER));
        step(w, 16);
        CHECK(matter(w, x, 64 + down * 3) == M_CU);
        put(w, x, 64 + down * 4, cell(M_AIR));
        step(w, 3);
        CHECK(matter(w, x, 64 + down * 3) == M_CU);
    }
    CHECK(count(w, M_CU) == 2);
    return true;
}

static bool cooling(World *w) {
    // Pure thermal freezing (no water). Both rising and falling stacks
    // must land, then go to sleep without leaving a suspended top cell.
    for (int i = 0; i < element_count; ++i) {
        Id id = elements[i].metal;
        int x = i * 3 - 63, down = has(id, RISES) ? -1 : 1;
        for (int j = -1; j <= 1; ++j) put(w, x, 64 + j, heated(mat[id].hot, ambient(64)));
        put(w, x, 64 + down * 8, cell(M_INSULATOR));
    }
    step(w, 24);
    for (int i = 0; i < element_count; ++i) {
        Id id = elements[i].metal;
        int x = i * 3 - 63, down = has(id, RISES) ? -1 : 1;
        for (int j = 5; j <= 7; ++j) CHECK(matter(w, x, 64 + down * j) == id);
    }
    CHECK(!w->active_blocks);
    return true;
}

static bool viscosity(World *w) {
    // Identical side taps. Only the hotter bath drives a fast jet.
    for (int x = 0; x <= 32; x += 32) {
        rect_cells(w, x - 1, 48, 1, 16, M_INSULATOR);
        rect_cells(w, x + 1, 48, 1, 15, M_INSULATOR);
        rect_cells(w, x - 1, 64, 10, 1, M_INSULATOR);
        for (int y = 48; y <= 63; ++y)
            put(w, x, y, heated(M_SN_MELT, mat[M_SN_MELT].freeze + (x ? 50 : 200)));
    }
    step(w, 1);
    CHECK(read_cell(w, 5, 63).vx > 1 && matter(w, 5, 63) == M_SN_MELT);
    CHECK(!read_cell(w, 34, 63).vx && matter(w, 34, 63) == M_SN_MELT);
    CHECK(count(w, M_SN_MELT) == 32);
    return true;
}

int test_casting(void) {
    bool (*tests[])(World *) = {pour, sand, quench, cooling, viscosity};
    int failures = 0;
    for (int i = 0; i < COUNT(tests); i++) {
        World world;
        world_init(&world, 2177, EMPTY);
        failures += !tests[i](&world);
        world_free(&world);
    }
    return failures;
}
