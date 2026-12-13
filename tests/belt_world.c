#include "belt_world.h"

#define CHECK(expr)                                                                                          \
    do {                                                                                                     \
        if (!(expr)) {                                                                                       \
            fprintf(stderr, "%s seed %u line %d failed: %s\n", asteroids[site].name, w.seed, __LINE__,       \
                    #expr);                                                                                  \
            world_free(&w);                                                                                  \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (0)

static int inspect_site(int site, uint32_t seed, Pos sector, bool simulate) {
    World w;
    world_init(&w, seed, PLANET);
    Point q = belt_site(seed, site, sector);
    Pos found = 0;
    CHECK(q.x % TILE == 0 && q.y % TILE == 0);
    CHECK(belt_at(seed, q.x, q.y, &found) == site && found == sector);
    CHECK(belt_at(seed, q.x + BELT_RX, q.y, NULL) == -1);
    CHECK(belt_at(seed, q.x - BELT_RX, q.y, NULL) == -1);
    CHECK(belt_at(seed, q.x, q.y - BELT_UP - 1, NULL) == -1);
    CHECK(belt_at(seed, q.x, q.y + BELT_DOWN, NULL) == -1);
    world_area(&w, q.x - BELT_RX - 1, q.y - BELT_UP - 1, 2 * BELT_RX + 2, BELT_UP + BELT_DOWN + 2);
    static const Id reservoir[] = {M_OIL,          M_BRINE,  M_CRYO,      M_LAVA,
                                   M_ELECTRUM_GEL, M_NECTAR, M_ANTIFLUID, M_FERRO};
    int primary = 0, secondary = 0, shallow = 0, fluid_cells = 0;
    int drill[12] = {0};
    for (Chunk *c = w.head; c; c = c->next) {
        for (int k = 0; k < AREA; k++) {
            Id m = c->c[k].id;
            if (!m) continue;
            int x = (int)(c->x * CH + k % CH - q.x), y = (int)(c->y * CH + k / CH - q.y);
            CHECK(abs(x) < BELT_RX && y >= -BELT_UP && y < BELT_DOWN);
            CHECK(m < MAT_COUNT && m != M_FRAME && m != M_COPY && m != M_VOID && m != M_SINGULARITY);
            if (m == reservoir[site]) fluid_cells++;
            if (m == asteroids[site].secondary) secondary++;
            if (m != asteroids[site].ore) continue;
            primary++;
            if (x >= -96 && x < 96 && y >= 25 && y <= 80) {
                shallow++;
                if (mod(x, TILE) == TILE / 2) drill[(x + 96) / TILE]++;
            }
        }
    }
    int lines = 0;
    for (int i = 0; i < COUNT(drill); i++)
        lines += drill[i] >= 10;
    CHECK(primary >= 12000 && secondary >= 1200 && shallow >= 1200 && lines >= 4);
    CHECK(fluid_cells >= 600);
    // Rebuild the landing chunk after all its neighbours. The shelf, ore
    // and wake mask must not depend on which side the player flew in from.
    Chunk *at_pad = at(&w, q.x, q.y);
    Cell again[AREA];
    Chunk rebuilt = {.x = at_pad->x, .y = at_pad->y, .c = again};
    generate(&w, &rebuilt);
    CHECK(!memcmp(again, at_pad->c, sizeof again) && rebuilt.pending == at_pad->pending);
    for (int pass = 0; pass < 1 + simulate; pass++) {
        if (pass) {
            for (int i = 0; i < 400; i++) {
                tick_clock(&w);
                sim_tick(&w, q.x, q.y, BELT_RX, BELT_DOWN);
            }
            CHECK(w.changed > 0 && w.active_cells == 0);
        }
        for (int x = -96; x <= 96; x++) {
            for (int y = -48; y < 0; y++)
                CHECK(matter(&w, q.x + x, q.y + y) == M_AIR);
            for (int y = 0; y < 8; y++) {
                Cell v = read_cell(&w, q.x + x, q.y + y);
                CHECK(rigid(v.id) && diggable(v.id, TIERS - 1) && v.t >= -70 && v.t < 175);
            }
        }
    }
    world_free(&w);
    return 0;
}

int test_belt_world(void) {
    Pos edge = LIMIT / BELT_SECTOR - 1;
    for (int site = 0; site < BELT_COUNT; site++) {
        if (inspect_site(site, 2177, 0, true) || inspect_site(site, UINT32_MAX, -edge, false) ||
            inspect_site(site, 1, edge, false))
            return 1;
    }
    return 0;
}
