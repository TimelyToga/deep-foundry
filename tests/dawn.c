#define _POSIX_C_SOURCE 200809L
#include "dawn.h"
#include "drones.h"
#include "procure.h"
#include <inttypes.h>
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr, "Dawn %s line %d tick %" PRIu64 " failed: %s\n", __func__, __LINE__, g->s.p.elapsed, #test); \
    return false; \
} } while (0)

enum { ARRAYS = 5, CREW = 2048, PACKS = 12, OUTPUT = 960 * ARRAYS };

// This is the only function that supplies historical progress and materials.
static bool prepare(Game *g, int sites) {
    game_init(g, 2177, PLANET, false);
    g->silent = true;
    g->focus_rx = g->focus_ry = 144;
    Progress *p = &g->s.p;
    p->tier = TIERS - 1;
    p->won = true;
    memset(p->tech, 1, sizeof p->tech);
    for (int i = 0; i < COUNT(p->orbital); i++) p->orbital[i] = 16;
    p->crown_mask = (1 << BELT_COUNT) - 1;
    for (int i = 0; i < BELT_COUNT; i++) p->belt_ore[i] = crown[i].ore;
    for (int i = 0; i < SHIP_TYPES; i++) {
        p->port.commissioned[i] = 1;
        for (int j = 0; j < 2; j++) p->belt_ore[ships[i].site[j]] += 8192 >> j;
    }
    CHECK(crown_valid(g) && port_valid(g) && dawn_valid(g));
    CHECK(wing_limit(g) == CREW && shipment_size(g) == 512 && !dawn_next(g));
    gain(g, P_DRONE, CREW);
    gain(g, P_BATTERY, PACKS);
    for (int k = 0; k < sites; k++) {
        Stack bill[4];
        dawn_bill(g, k, bill);
        CHECK(bill[0].id == lands[k].ore && bill[0].n == 4096 + k * 2048);
        for (int i = 1; i < 4; i++) gain(g, bill[i].id, bill[i].n);
        for (int i = 0; i < NURSERY_FEEDS; i++) {
            Stack s = nurseries[k].feed[i];
            if (s.id) gain(g, s.id, s.n);
        }
        for (int i = 0; i <= ARRAYS; i++) {
            int kind = i ? B_SOLAR : B_DEPOT;
            for (int j = 0; j < COUNT(machines[kind].cost); j++) {
                Stack s = machines[kind].cost[j];
                if (s.n) gain(g, s.id, s.n);
            }
            gain(g, P_PLATE, 12);
        }
    }
    for (int k = 0; k < LAND_COUNT; k++) CHECK(!inventory(g, lands[k].ore) && !p->dawn.cuts[k]);
    return true;
}

static bool advance(Game *g, int ticks) {
    for (int i = 0; i < ticks; i++) tick_game(g, 0, 0, false);
    CHECK(!g->w.io_error && g->s.bot.hp == 100 && !g->s.p.sandbox);
    return true;
}

static bool checkpoint(Game *g) {
    Progress before;
    memcpy(&before, &g->s.p, sizeof before);
    char path[] = "build/dawn-XXXXXX";
    int fd = mkstemp(path);
    CHECK(fd >= 0);
    close(fd);
    bool ok = save_game(g, path) && load_game(g, path);
    unlink(path);
    CHECK(ok && !memcmp(&before, &g->s.p, sizeof before));
    g->focus_rx = g->focus_ry = 144;
    return true;
}

static bool settle(Game *g, int k, Point q) {
    CHECK(!dawn_near(g, k) && dawn_feed(g, k, 0));
    CHECK(dawn_open(g, k) && dawn_land(g, k) && dawn_near(g, k));
    CHECK(!nursery_sample(g, k, q, NULL));
    CHECK(!dawn_start(g, k) && dawn_depot(g, k) < 0);
    for (int i = 0; i <= ARRAYS; i++) {
        Building *b = place(g, i ? B_SOLAR : B_DEPOT, q.x - (9 + i) * TILE, q.y - TILE, 0, false);
        CHECK(b && !b->ghost);
        for (int level = 0; level < 3; level++) CHECK(upgrade_machine(g, b));
    }
    CHECK(advance(g, 1) && g->network_count == k + 1);
    int dock = dawn_depot(g, k);
    CHECK(dock >= 0 && g->networks[g->s.buildings[dock].network].generated == OUTPUT);
    SupplyBill manifest;
    CHECK(select_manifest(g, MAN_HABITAT, k) && manifest_bill(g, MAN_HABITAT, k, &manifest));
    Dawn *d = &g->s.p.dawn;
    for (int i = 0; i < NURSERY_FEEDS; i++) {
        Stack s = nurseries[k].feed[i];
        if (!s.id) break;
        CHECK(manifest.need[s.id] == s.n);
        CHECK(!(d->primed & (1 << k)));
        int stock = inventory(g, s.id);
        CHECK(!dawn_feed(g, k, i) && inventory(g, s.id) == stock - s.n);
        CHECK(advance(g, 60));
    }
    for (int i = 0; i < 900 && !(d->primed & (1 << k)); i++) CHECK(advance(g, 1));
    CHECK((d->primed & (1 << k)) && nursery_sample(g, k, q, NULL) && !dawn_start(g, k));
    CHECK(!select_manifest(g, MAN_HABITAT, k));
    CHECK(select_manifest(g, MAN_DAWN, k) && manifest_bill(g, MAN_DAWN, k, &manifest));
    CHECK(manifest.count == 3 && !manifest.need[lands[k].ore]);
    for (int i = 0; i < 3; i++) {
        Stack s = dawn_sites[k].parts[i];
        CHECK(manifest.need[s.id] == s.n);
    }
    return true;
}

// Reconcile the physical cargo at every stage, including the interval
// between a verified cut and the depot returning it to the pack.
static bool deliver_ore(Game *g, int k, Point pin, int n, int verified) {
    Progress *p = &g->s.p;
    int dock = dawn_depot(g, k);
    Id ore = lands[k].ore;
    int mark = guide_mine(g, pin, ore, true);
    CHECK(dock >= 0 && mark >= 0);
    int stock = inventory(g, ore), drones = inventory(g, P_DRONE);
    uint64_t start = p->drone_ore, delivered = p->delivered;
    CHECK(!wing_order(g, mark, ore, CREW, n, true));
    CHECK(g->wing_dock[mark] == dock && inventory(g, P_DRONE) == drones - CREW);
    const Wing *w = &p->wings[mark];
    const Building *b = &g->s.buildings[dock];
    bool loaded = false;
    for (int t = 0; t < 2400 && inventory(g, ore) < stock + n; t++) {
        CHECK(advance(g, 1));
        Network net = g->networks[b->network];
        CHECK(net.generated == OUTPUT && net.percent == 100);
        int cargo = w->cargo + stock_count(b, ore);
        CHECK(p->drone_ore - start == p->delivered - delivered + cargo);
        CHECK(p->delivered - delivered == (uint64_t)(inventory(g, ore) - stock));
        if (w->cargo) {
            CHECK(net.demand == watts_used(b) + wing_watts(CREW));
            CHECK(matter(&g->w, w->source.x, w->source.y) == M_AIR);
            if (p->drone_ore == start + n) {
                CHECK(p->dawn.cuts[k] == (uint64_t)verified && !dawn_start(g, k));
                loaded = true;
            }
        }
    }
    CHECK(loaded && !w->drones && inventory(g, P_DRONE) == drones && wings_valid(g));
    CHECK(p->drone_ore == start + n && p->delivered == delivered + n);
    CHECK(p->dawn.cuts[k] == (uint64_t)verified && inventory(g, ore) == stock + n);
    return true;
}

static bool mine(Game *g, int k, Point q) {
    int n = dawn_sites[k].ore;
    Point vein = {q.x, q.y + 256};
    if (k != PELAGOS) return deliver_ore(g, k, vein, n, n);

    // Hand-mine a genuine cell and put it on the pad. A drone can bring
    // it back, but neither action can earn the last unit of local credit.
    Id ore = lands[k].ore;
    Pos y = q.y + 40;
    while (y < q.y + 500 && matter(&g->w, q.x, y) != ore) y++;
    CHECK(y < q.y + 500 && dig(g, q.x, y, 0) == 1);
    CHECK(!g->s.p.dawn.cuts[k] && inventory(g, ore) == 1);
    Point sample = {q.x - 32, q.y - 32};
    CHECK(spray(g, sample.x, sample.y, 0, ore));
    CHECK(read_cell(&g->w, sample.x, sample.y).age == REDEPOSITED_ORE);
    CHECK(deliver_ore(g, k, q, 1, 0) && matter(&g->w, sample.x, sample.y) == M_AIR);
    CHECK(deliver_ore(g, k, vein, n - 1, n - 1));
    CHECK(inventory(g, ore) == n && !dawn_start(g, k));
    CHECK(spray(g, sample.x, sample.y, 0, ore));
    CHECK(deliver_ore(g, k, vein, 1, n));
    CHECK(read_cell(&g->w, sample.x, sample.y).age == REDEPOSITED_ORE);
    return true;
}

static bool restore(Game *g, int k) {
    Progress *p = &g->s.p;
    Dawn *d = &p->dawn;
    int dock = dawn_depot(g, k), ticks = 30 * dawn_seconds(g, k);
    CHECK(dock >= 0 && !dawn_block(g, k));
    Building *b = &g->s.buildings[dock];
    b->disabled = true;
    g->power_dirty = true;
    CHECK(!dawn_start(g, k));
    b->disabled = false;
    Stack bill[4];
    dawn_bill(g, k, bill);
    int paid[ITEM_COUNT];
    memcpy(paid, p->amount, sizeof paid);
    uint64_t cargo = p->cargo_sent;
    for (int i = 0; i < 4; i++) {
        paid[bill[i].id] -= bill[i].n;
        cargo += bill[i].n;
    }
    CHECK(dawn_start(g, k) && !dawn_start(g, k));
    CHECK(!select_manifest(g, MAN_DAWN, k));
    CHECK((d->paid & (1 << k)) && !d->cuts[k] && d->left[k] == ticks * 100);
    CHECK(!memcmp(paid, p->amount, sizeof paid) && p->cargo_sent == cargo);

    for (int t = 0; t < ticks; t++) {
        if (t == 30) {
            dawn_pause(g);
            CHECK(advance(g, 30) && !d->active && d->left[k] == (ticks - t) * 100);
            CHECK(g->networks[b->network].demand == watts_used(b) && dawn_start(g, k));
            // Match the machine panel's toggle. Other planets keep their power.
            for (int i = 1; i <= ARRAYS; i++) g->s.buildings[dock + i].disabled = true;
            g->power_dirty = true;
            CHECK(advance(g, 30) && d->left[k] == (ticks - t) * 100);
            CHECK(!g->networks[b->network].generated && !b->fraction);
            for (int i = 1; i <= ARRAYS; i++) g->s.buildings[dock + i].disabled = false;
            g->power_dirty = true;
            CHECK(travel(g, 38, 0) && !dawn_near(g, k));
        }
        if (t == ticks / 2) CHECK(checkpoint(g));
        CHECK(d->active == k + 1 && !dawn_reward(g, k) && !dawn_next(g));
        CHECK(advance(g, 1));
        Network net = g->networks[b->network];
        CHECK(net.generated == OUTPUT && net.demand == watts_used(b) + dawn_watts(g, k));
        CHECK(net.percent == 100 && d->left[k] == (ticks - t - 1) * 100);
    }
    CHECK(!d->active && dawn_reward(g, k) && dawn_restored(g, k, 0) && !dawn_start(g, k));
    CHECK(!memcmp(paid, p->amount, sizeof paid) && p->cargo_sent == cargo && dawn_valid(g));
    CHECK(shipment_size(g) == 1024 && wing_limit(g) == (k == PYRA ? 2 : 1) * CREW);
    return true;
}

// Compare the saved holes to fresh terrain without advancing the simulation.
static bool audit(Game *g, int k) {
    Point q = land_site(g->w.seed, k, 0);
    int removed = 0;
    for (Pos y = div_floor(q.y - 512, CH); y * CH < q.y + 768; y++) {
        for (Pos x = div_floor(q.x - 512, CH); x * CH < q.x + 512; x++) {
            const Chunk *page = world_probe(&g->w, x, y);
            if (!page || !page->dirty) continue;
            CHECK(page->c || chunk_at(&g->w, x, y));
            Cell cells[AREA] = {0};
            Chunk original = {.x = x, .y = y, .c = cells};
            land_generate(&g->w, &original);
            for (int j = 0; j < AREA; j++) {
                if (cells[j].id == lands[k].ore && page->c[j].id == M_AIR) removed++;
            }
        }
    }
    CHECK(!g->w.io_error && removed == dawn_sites[k].ore + (k == PELAGOS));
    return true;
}

static bool pilot(Game *g, int sites) {
    CHECK(prepare(g, sites));
    Progress *p = &g->s.p;
    for (int k = 0; k < sites; k++) {
        Point q = land_site(g->w.seed, k, 0);
        uint64_t start = p->elapsed;
        CHECK(settle(g, k, q));
        uint64_t primed = p->elapsed;
        CHECK(mine(g, k, q));
        uint64_t mined_at = p->elapsed;
        CHECK(restore(g, k));
        CHECK(audit(g, k));
        printf("%s, %" PRIu64 " setup, %" PRIu64 " mining, %" PRIu64 " restoration ticks including 60 stopped\n",
               lands[k].name, primed - start, mined_at - primed, p->elapsed - mined_at);
    }
    int charge = 0;
    for (int i = 0; i < MAX_MARKS; i++) charge += p->wings[i].charge;
    CHECK(p->drone_ore == p->delivered && (p->drone_ore + charge) % wing_pack(g) == 0);
    int packs = (int)((p->drone_ore + charge) / wing_pack(g));
    CHECK(inventory(g, P_BATTERY) == PACKS - packs - (sites == 1 ? 1 : 2));
    for (int i = 1; i < ITEM_COUNT; i++) {
        if (i != P_BATTERY) CHECK(inventory(g, i) == (i == P_DRONE ? CREW : i == M_WOOD ? 32 : 0));
    }
    printf("%" PRIu64 " ticks, %" PRIu64 " ore delivered, %" PRIu64 " paid cargo, mining packs %d, %d cuts left, %d packs left\n",
           p->elapsed, p->delivered, p->cargo_sent, packs, charge, inventory(g, P_BATTERY));
    if (sites == LAND_COUNT) {
        CHECK(p->dawn.system == 0 && p->dawn.restored == DAWN_ALL && dawn_stars(g) == 1);
        CHECK(advance(g, 1) && g->network_count == LAND_COUNT);
        for (int j = 1; j <= g->network_count; j++) CHECK(g->networks[j].generated == OUTPUT * 3 / 2);
        CHECK(!p->fold_charge && dawn_land(g, PELAGOS));
        CHECK(p->fold_charge == 3 && p->transport_cooldown == 30);
        CHECK(dawn_next(g) && !dawn_next(g) && checkpoint(g));
        CHECK(p->dawn.system == 1 && !p->dawn.primed && !p->dawn.paid && !p->dawn.restored);
        CHECK(dawn_stars(g) == 1 && shipment_size(g) == 1024 && wing_limit(g) == CREW * 2);
        CHECK(advance(g, 30) && !p->transport_cooldown);
        for (int k = 0; k < LAND_COUNT; k++) {
            CHECK(dawn_restored(g, k, 0) && !dawn_restored(g, k, 1) && !dawn_open(g, k));
            CHECK(!dawn_land(g, k) && !dawn_start(g, k) && !p->dawn.cuts[k]);
        }
    }
    return true;
}

int test_dawn(void) {
    const char *scale = getenv("TIMTECH_SCALE");
    Game *g = calloc(1, sizeof *g);
    if (!g) return 1;
    bool ok = pilot(g, scale && !strcmp(scale, "1") ? LAND_COUNT : 1);
    game_free(g);
    free(g);
    return !ok;
}
