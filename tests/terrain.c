#include "world.h"

#define CHECK(expr)                                                                                            \
    do {                                                                                                       \
        if (!(expr)) {                                                                                         \
            fprintf(stderr, "Terrain test failed at line %d: %s\n", __LINE__, #expr);                          \
            return 1;                                                                                          \
        }                                                                                                      \
    } while (0)

static Id sample(World *w, Pos x, Pos y) {
    Cell cells[AREA];
    Chunk ch = {.x = div_floor(x, CH), .y = div_floor(y, CH), .c = cells};
    generate(w, &ch);
    return cells[index_in(x, y)].id;
}

static int landing(World *w) {
    int found[TIERS][MAT_COUNT] = {0};
    Cell data[AREA];
    for (int j = -2; j <= 49; j++)
        for (int i = -8; i <= 7; i++) {
            Chunk c = {.x = i, .y = j, .c = data};
            generate(w, &c);
            for (int k = 0; k < AREA; k++) {
                Id id = data[k].id;
                int x = i * CH + k % CH, y = j * CH + k / CH;
                CHECK(id < MAT_COUNT && id != M_FRAME && id != M_COPY && id != M_VOID);
                if (abs(x) <= 450) found[layer(y)][id]++;
                if (x >= -70 && x <= 115 && y >= -62 && y <= 0) CHECK(id == (y == 0 ? M_GRASS : M_AIR));
            }
        }
    Point source;
    for (Id id = 0; id < MAT_COUNT; id++) {
        if (terrain_source(id, &source)) {
            CHECK(sample(w, source.x, source.y) == (id == M_COAL ? M_COAL_SEAM : id));
        }
    }
    for (int i = 0; i < element_count; i++) {
        Element e = elements[i];
        if (e.ore) {
            CHECK(found[e.tier][e.ore] >= 400);
            CHECK(terrain_source(e.ore, &source));
            CHECK(layer(source.y) == e.tier && llabs(source.x) <= 450);
        }
    }
    CHECK(found[0][M_RESIN_WOOD] >= 400 && found[0][M_WOOD] >= 400);
    CHECK(found[0][M_SAND] >= 2000 && found[0][M_CLAY] >= 1000);
    CHECK(found[0][M_GRAVEL] >= 50 && found[0][M_WATER] >= 700);
    CHECK(found[0][M_CRYSTAL] >= 80 && found[0][M_SHARD] + found[1][M_SHARD] >= 100);
    CHECK(found[1][M_QUARTZ] >= 300 && found[2][M_ICE] >= 300);
    CHECK(found[4][M_LAVA] >= 300 && found[6][M_CORE] >= 300);
    CHECK(sample(w, -64, 18) == M_CU_ORE && sample(w, -28, 22) == M_SN_ORE);
    CHECK(sample(w, 52, 25) == M_COAL_SEAM && sample(w, -107, 12) == M_CLAY);
    CHECK(sample(w, 101, 9) == M_SAND && sample(w, 78, 42) == M_QUARTZ);
    CHECK(sample(w, 149, 0) == M_WATER && sample(w, 149, -1) == M_AIR);
    CHECK(sample(w, 12, 2400) == M_CORE);
    return 0;
}

int test_terrain(void) {
    define_matter();
    World w = {.terrain = PLANET};
    uint32_t seeds[] = {2177, 0, UINT32_MAX};
    for (int i = 0; i < COUNT(seeds); i++) {
        w.seed = seeds[i];
        CHECK(!landing(&w));
    }
    const Pos edge = LIMIT / CH - 1;
    Point sites[] = {{-edge, -edge}, {edge, edge}, {-edge, edge}, {edge, -1}, {-2, 0}, {1, 46}};
    for (int i = 0; i < COUNT(sites); i++) {
        Cell a[AREA], b[AREA];
        Chunk left = {.x = sites[i].x, .y = sites[i].y, .c = a};
        Chunk right = {.x = sites[i].x, .y = sites[i].y, .c = b};
        generate(&w, &left);
        sample(&w, -12, 120);
        generate(&w, &right);
        CHECK(!memcmp(a, b, sizeof a) && left.pending == right.pending);
    }
    w.terrain = FLAT;
    CHECK(sample(&w, -1, 63) == M_AIR && sample(&w, -1, 64) == M_CONCRETE);
    w.terrain = EMPTY;
    CHECK(sample(&w, 0, 64) == M_AIR && sample(&w, 0, 2400) == M_AIR);
    return 0;
}
