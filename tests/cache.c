#include "world.h"
#include <zlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "Cache line %d: %s\n", __LINE__, #expr); return false; \
} } while (0)

static long cache_size(World *w) {
    if (!w->cache || fseek(w->cache, 0, SEEK_END)) return -1;
    return ftell(w->cache);
}

// Keep one unrelated page in memory. Every remote site must leave the resident list.
static bool evict(World *w) {
    tick_clock(w);
    CHECK(chunk_at(w, -3, -7));
    world_trim(w, 1);
    CHECK(w->resident == 1 && !w->io_error);
    return true;
}

static bool eviction_order(World *w) {
    put(w, 0, 0, cell(M_GLASS));
    Chunk *mine = chunk_at(w, 0, 0);
    CHECK(mine && chunk_at(w, 2, 0) && chunk_at(w, 3, 0));
    tick_clock(w);
    CHECK(chunk_at(w, 0, 0) == mine);
    tick_clock(w);
    CHECK(chunk_at(w, 4, 0));
    world_trim(w, 2);
    CHECK(w->resident == 2 && !w->stored && world_probe(w, 0, 0) == mine);
    CHECK(!world_probe(w, 2, 0) && !world_probe(w, 3, 0));
    return true;
}

static bool periodic_work(World *w) {
    enum { PAGES = 750, PERIOD = 15 };
    for (int i = 0; i < PAGES; ++i) put(w, i * CH + 2, 2, heated(M_FRAME, i));
    // Stagger the reads like solar panels. Each page is idle for 14 ticks.
    for (int t = 0; t < 4 * PERIOD; ++t) {
        tick_clock(w);
        for (int i = t % PERIOD; i < PAGES; i += PERIOD)
            CHECK(read_cell(w, i * CH + 2, 2).t == i);
        world_maintain(w);
        CHECK(w->resident == PAGES && !w->stored);
    }
    // After shutdown let the extra pages cool down. A single tick must not
    // have to compress the whole surplus.
    for (int t = 0; t < 60; ++t) {
        int before = w->resident;
        tick_clock(w);
        world_maintain(w);
        CHECK(before - w->resident <= 32 && !w->io_error);
    }
    CHECK(w->resident == 512 && w->stored == PAGES - 512);
    for (int i = 0; i < PAGES; ++i) CHECK(read_cell(w, i * CH + 2, 2).t == i);
    CHECK(evict(w) && w->stored == PAGES);
    return true;
}

static bool memory_pressure(World *w) {
    enum { PAGES = 4800 };
    for (int i = 0; i < PAGES; ++i) put(w, i * CH + 1, 1, heated(M_FRAME, i));
    world_maintain(w);
    CHECK(w->resident == PAGES && !w->stored); // All still in use.
    tick_clock(w);
    world_maintain(w);
    CHECK(w->resident == 4608 && w->stored == PAGES - 4608);
    for (int i = 0; i < 180; ++i) {
        int before = w->resident;
        tick_clock(w);
        world_maintain(w);
        CHECK(before - w->resident <= 32);
    }
    CHECK(w->resident == 512 && w->stored == PAGES - 512 && !w->io_error);
    for (int i = 0; i < PAGES; ++i) CHECK(read_cell(w, i * CH + 1, 1).t == i);
    return true;
}

static bool remote_sites(World *w) {
    enum { SITES = 96, VISITS = 12 };
    const Pos step = (Pos)1 << 34;
    Chunk *site[SITES];
    for (int i = 0; i < SITES; ++i) {
        site[i] = chunk_at(w, i * step, 0);
        CHECK(site[i]);
        put(w, i * step * CH + 17, 17, heated(M_BRICK, i));
        site[i]->awake = block_bit(17, 17);
    }
    CHECK(evict(w));
    long initial = cache_size(w);
    CHECK(initial > 0 && w->stored == SITES);
    for (int pass = 0; pass < VISITS; ++pass) {
        for (int i = 0; i < SITES; ++i) {
            Pos x = i * step * CH;
            CHECK(!site[i]->c && !site[i]->moved && !site[i]->frozen && site[i]->dirty);
            wake(w, x + 42, 42);
            CHECK(chunk_at(w, i * step, 0) == site[i]);
            CHECK(site[i]->moved && site[i]->frozen);
            CHECK(site[i]->awake == block_bit(17, 17));
            CHECK(site[i]->pending == (block_bit(17, 17) | block_bit(42, 42)));
            Cell a = read_cell(w, x + 17, 17);
            CHECK(a.id == M_BRICK && a.t == i);
            put(w, x + 17, 17, a); // An identical write must leave the cache valid.
        }
        CHECK(evict(w));
        CHECK(cache_size(w) == initial && w->stored == SITES);
    }

    // Alternate a sparse and a dense page. Later edits must fit in the same
    // slots, and a larger replacement must leave its neighbours intact.
    Cell expected[AREA];
    long peak = 0;
    for (int pass = 0; pass < VISITS; ++pass) {
        Chunk *c = chunk_at(w, 0, 0);
        CHECK(c == site[0]);
        if (pass) CHECK(!memcmp(c->c, expected, sizeof expected));
        for (int j = 0; j < AREA; ++j) {
            expected[j] = pass & 1 ? cell(M_AIR) : heated(M_GLASS, scramble(j) % 400);
            put(w, j % CH, j / CH, expected[j]);
        }
        CHECK(evict(w));
        if (!pass) peak = cache_size(w);
        CHECK(peak > initial && cache_size(w) == peak && w->stored == SITES);
    }
    CHECK(chunk_at(w, 0, 0) && !memcmp(site[0]->c, expected, sizeof expected));
    // A failed rewrite must leave the newest edit usable, including on retry.
    put(w, 12, 42, cell(M_AU_ORE));
    int64_t slot = site[0]->offset;
    site[0]->offset = -1;
    tick_clock(w);
    CHECK(chunk_at(w, -3, -7));
    world_trim(w, 1);
    CHECK(w->io_error && site[0]->c && matter(w, 12, 42) == M_AU_ORE);
    site[0]->offset = slot;
    w->io_error = false;
    CHECK(evict(w) && chunk_at(w, 0, 0) && matter(w, 12, 42) == M_AU_ORE);
    for (int i = 1; i < SITES; ++i) {
        CHECK(chunk_at(w, i * step, 0) == site[i]);
        CHECK(read_cell(w, i * step * CH + 17, 17).t == i);
    }
    return true;
}

static bool simulated_edits(World *w) {
    put(w, 14, CH - 1, cell(M_SAND));
    put(w, 23, CH + 8, cell(M_FRAME));
    Chunk *a = chunk_at(w, 0, 0), *b = chunk_at(w, 0, 1);
    CHECK(a && b && evict(w));
    sim_tick(w, 14, CH, 40, 40);
    CHECK(a->c && b->c && matter(w, 14, CH - 1) == M_AIR && matter(w, 14, CH) == M_SAND);
    Cell grain = read_cell(w, 14, CH);
    CHECK(grain.vy == 1 && evict(w));
    CHECK(!a->c && !b->c && (b->pending & block_bit(14, CH)));

    uint8_t *buf = malloc(compressBound(sizeof(Cell) * AREA));
    uint32_t n;
    CHECK(buf && world_pack(w, b, buf, &n) && !b->c && w->resident == 1);
    CHECK(world_unpack(w, -1, 1, b->awake, 0, buf, n));
    Cell copy = read_cell(w, 14 - CH, CH);
    CHECK(!memcmp(&copy, &grain, sizeof grain));
    CHECK(chunk_at(w, 0, 0) == a && matter(w, 14, CH - 1) == M_AIR);

    // Simulate file damage after eviction. Neither saving nor loading may
    // accept the bad page or replace it with fresh terrain.
    CHECK(!fseek(w->cache, b->offset, SEEK_SET));
    CHECK(fputc(0, w->cache) != EOF && !fflush(w->cache));
    CHECK(!world_pack(w, b, buf, &n) && w->io_error && !b->c);
    free(buf);
    w->io_error = false;
    CHECK(!chunk_at(w, 0, 1) && w->io_error && !b->c && world_probe(w, 0, 1) == b);
    return true;
}

int test_cache(void) {
    World w;
    world_init(&w, 311, EMPTY);
    bool ok = eviction_order(&w);
    world_free(&w);
    world_init(&w, 314, EMPTY);
    ok = ok && periodic_work(&w);
    world_free(&w);
    world_init(&w, 312, EMPTY);
    ok = ok && remote_sites(&w);
    world_free(&w);
    world_init(&w, 313, EMPTY);
    ok = ok && simulated_edits(&w);
    world_free(&w);
    const char *scale = getenv("TIMTECH_SCALE");
    if (scale && !strcmp(scale, "1")) {
        world_init(&w, 315, EMPTY);
        ok = ok && memory_pressure(&w);
        world_free(&w);
    }
    return !ok;
}
