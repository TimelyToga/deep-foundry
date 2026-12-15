#include "drones.h"
#include "procure.h"
#include <inttypes.h>

#define CHECK(t) do { if (!(t)) { \
    fprintf(stderr, "Refinery %s line %d at tick %u: %s\n", __func__, __LINE__, g->w.tick, #t); \
    return false; \
} } while (0)

static const int stations[] = {
    B_DEPOT, B_FUSION, B_ASSEMBLER, B_KILN, B_SMELTER, B_WIREMILL, B_PRESS, B_BOILER
};
static const Id products[] = {M_FE_ORE, M_SN_ORE, M_AL_ORE};
static const Id inputs[] = {
    M_LI_ORE, M_AU_ORE, M_AG_ORE, M_CU_ORE, M_WOOD, M_WATER, M_RESIN_WOOD, M_COAL
};
enum { RESERVE = 2, HEAVY_WATER = 8, CREW = 256, SPARES = 32, FLEET = CREW * COUNT(products) + SPARES };

typedef struct {
    int packs, moves, peak;
    uint64_t power, spent[ITEM_COUNT], made[ITEM_COUNT];
} Trial;

static bool prepare(Game *g, int packs, int target) {
    game_free(g);
    game_init(g, 2177, PLANET, false);
    g->silent = true;
    g->focus_rx = g->focus_ry = 48;
    Progress *p = &g->s.p;
    p->tier = TIERS - 1;
    memset(p->tech, 1, T_FOLD + 1);
    p->amount[M_WOOD] = 0; // Even the first charcoal must come from fresh timber.
    for (int i = 0; i < COUNT(stations); i++) {
        const Machine *m = &machines[stations[i]];
        for (int j = 0; j < COUNT(m->cost); j++) gain(g, m->cost[j].id, m->cost[j].n);
        Building *b = place(g, stations[i], 64 + i * TILE, -144, 0, false);
        CHECK(b && !b->ghost);
        if (processor(b->kind)) b->recipe = STATION_DISPATCH;
        if (b->kind == B_FUSION) CHECK(stock_add(b, M_DEUTERIUM, HEAVY_WATER) == HEAVY_WATER);
        else {
            gain(g, P_PLATE, 12);
            for (int j = 0; j < 3; j++) CHECK(upgrade_machine(g, b));
        }
    }
    for (int i = 1; i < ITEM_COUNT; i++) CHECK(!inventory(g, i));
    gain(g, P_DRONE, FLEET);
    gain(g, P_BATTERY, packs);
    p->reserve_packs = RESERVE;
    int recipe = -1;
    for (int i = 0; i < recipe_count; i++)
        if (recipes[i].out.id == P_BATTERY && recipes[i].out.n == 20) recipe = i;
    CHECK(!order_set(g, recipe, target) && !mine_order(g, 0, SPARES, 16));
    return true;
}

static bool launch(Game *g, int quota) {
    Progress *p = &g->s.p;
    for (int i = 0; i < COUNT(products); i++) {
        Point site;
        int k = MAX_MARKS - i - 1;
        CHECK(free_space(g, products[i]) >= quota);
        CHECK(terrain_source(products[i], &site) && !g->s.marks[k].active);
        g->s.marks[k] = (Mark){site.x, site.y, true};
        p->mark_radius[k] = 256;
        snprintf(p->mark_name[k], sizeof p->mark_name[k], "%s", name_of(products[i]));
        CHECK(!wing_order(g, k, products[i], CREW, quota, true));
        CHECK(!wing_roam(g, k, MAX_GROUND_MOVES));
    }
    return wings_valid(g);
}

// Count the whole paid chain before its first step runs. Intermediate parts
// may never appear in the pack, but every batch still consumes its inputs.
static bool advance(Game *g, Trial *a) {
    Progress *p = &g->s.p;
    uint64_t before = p->shipments, delivered = p->delivered;
    int routes[MAX_MARKS];
    memcpy(routes, p->ground_moves, sizeof routes);
    tick_game(g, 0, 0, false);
    if (p->shipments != before) {
        CHECK(p->shipments == before + 1 && g->s.job_count);
        const Job *job = &g->s.jobs[g->s.job_count - 1];
        CHECK(valid_job(g, job) && !job->step);
        for (int j = 0; j < job->count; j++) {
            const Recipe *r = &recipes[job->steps[j].recipe];
            uint64_t n = job->steps[j].batches;
            for (int k = 0; k < COUNT(r->in); k++) a->spent[r->in[k].id] += n * r->in[k].n;
            a->made[r->out.id] += n * r->out.n;
            a->made[r->by.id] += n * r->by.n;
        }
    }

    CHECK(!g->w.io_error && g->network_count == 1);
    Network net = g->networks[1];
    CHECK(net.percent == 100 && net.generated == net.demand);
    a->power += net.generated;
    a->peak = max_i(a->peak, net.demand);
    const Building *ring = &g->s.buildings[1];
    uint64_t burned = HEAVY_WATER - stock_count(ring, M_DEUTERIUM);
    CHECK(a->power + ring->fuel == burned * machines[B_FUSION].watts * 1500);

    int charge = 0, cargo = 0, drones = 0;
    for (int i = 0; i < MAX_MARKS; i++) {
        Wing w = p->wings[i];
        if (w.drones && p->ground_moves[i] < routes[i]) a->moves++;
        charge += w.charge;
        cargo += w.cargo;
        drones += w.drones;
    }
    for (int i = 0; i < STOCK; i++) cargo += g->s.buildings[0].slots[i].n;
    CHECK(p->delivered - delivered <= 128); // Level-three depot throughput.
    CHECK(drones + inventory(g, P_DRONE) == FLEET && p->delivered + cargo == p->drone_ore);
    CHECK(g->drone_packs >= (uint64_t)a->moves);
    CHECK((g->drone_packs - a->moves) * wing_pack(g) == p->drone_ore + charge);
    CHECK(g->shipping_packs * shipment_size(g) == p->shipments + p->shipments_left);
    CHECK(inventory(g, P_BATTERY) >= p->reserve_packs);
    CHECK(a->packs + p->made[P_BATTERY] == inventory(g, P_BATTERY) + g->drone_packs + g->shipping_packs);
    return true;
}

// With two held for personal use, the third pack is the shipping fee.
// Releasing one personal pack must let the same order finish on its own.
static bool restart(Game *g) {
    Trial a = {.packs = 3};
    CHECK(prepare(g, a.packs, 32));
    Progress *p = &g->s.p;
    for (int t = 0; t < 120; t++) CHECK(advance(g, &a));
    CHECK(!p->drone_ore && !p->shipments && g->stock_hold[0]);
    CHECK(inventory(g, P_DRONE) == FLEET && inventory(g, P_BATTERY) == a.packs);
    p->reserve_packs--;
    for (int t = 0; t < 1200 && inventory(g, P_BATTERY) < 32; t++) CHECK(advance(g, &a));
    CHECK(p->made[P_BATTERY] == 40 && inventory(g, P_BATTERY) == 41);
    CHECK(g->drone_packs == 1 && g->shipping_packs == 1 && !a.moves);

    // A stock target counts the two held packs. At the exact target,
    // neither a shipment nor a mining order is necessary.
    a = (Trial){.packs = 4};
    CHECK(prepare(g, a.packs, a.packs));
    for (int t = 0; t < 60; t++) CHECK(advance(g, &a));
    CHECK(g->order_status[0] == D_STOCKED && !p->drone_ore && !p->shipments);
    return true;
}

// Three large crews can spend the supply before the refinery gets a turn.
static bool early_launch(Game *g) {
    Trial a = {.packs = 4};
    CHECK(prepare(g, a.packs, 32));
    CHECK(advance(g, &a) && launch(g, 32768));
    for (int t = 0; t < 600; t++) CHECK(advance(g, &a));
    CHECK(g->drone_packs == 2 && !g->shipping_packs && !g->s.p.shipments);
    CHECK(g->s.p.drone_ore > 0 && inventory(g, P_BATTERY) == RESERVE);
    for (int i = 0; i < COUNT(products); i++) CHECK(g->wing_status[MAX_MARKS - 1 - i] == W_FUEL);
    return true;
}

static bool run(Game *g, int target, int quota) {
    Trial a = {.packs = RESERVE + 2};
    CHECK(prepare(g, a.packs, target));
    Progress *p = &g->s.p;
    int first = 0, start = 0, finish = 0, low = INT_MAX, stalls = 0;
    for (int t = 1; t <= 15000; t++) {
        CHECK(advance(g, &a));
        int stock = inventory(g, P_BATTERY);
        if (!first && p->made[P_BATTERY]) first = t;
        if (!start && stock >= target) {
            CHECK(g->shipping_packs == 1 && g->drone_packs == 1);
            start = t;
            CHECK(launch(g, quota));
        }
        if (start) low = min_i(low, stock);
        for (int i = 0; i < COUNT(products); i++) {
            if (g->wing_status[MAX_MARKS - 1 - i] == W_FUEL) { stalls++; break; }
        }
        bool done = true;
        for (int i = 0; i < COUNT(products); i++) done &= inventory(g, products[i]) == quota;
        if (done && !finish) finish = t;
        if (finish && stock >= target && !g->s.job_count && inventory(g, P_DRONE) == FLEET &&
            p->delivered == p->drone_ore) break;
    }
    CHECK(first && start && finish && !g->s.job_count && wings_valid(g));
    CHECK(inventory(g, P_DRONE) == FLEET && inventory(g, P_BATTERY) >= target);
    CHECK(p->delivered == p->drone_ore && p->shipments > 1 && a.moves > 0);
    CHECK(g->order_status[0] == D_STOCKED);
    if (target == 32) CHECK(!stalls && low > RESERVE);
    for (int i = 0; i < COUNT(products); i++) CHECK(inventory(g, products[i]) == quota);
    for (int i = 0; i < COUNT(inputs); i++) CHECK(p->harvested[inputs[i]] && a.spent[inputs[i]]);
    uint64_t cuts = 0;
    for (int i = 1; i < ITEM_COUNT; i++) {
        cuts += p->harvested[i];
        CHECK(a.made[i] == p->made[i]);
        if (i != P_BATTERY && i != P_DRONE)
            CHECK(p->harvested[i] + p->made[i] == inventory(g, i) + a.spent[i]);
    }
    CHECK(cuts == p->drone_ore);
    int ore = COUNT(products) * quota;
    printf("Refinery %d initial, target %d, first batch %d, launch %d, %d ore by %d, "
           "%" PRIu64 " input cuts, %d W peak, %" PRIu64 " watt-ticks. "
           "%" PRIu64 " packs made, %" PRIu64 " drilling, %d moves, %" PRIu64 " shipping, %d left, %d low.\n",
           a.packs, target, first, start, ore, finish, cuts - ore, a.peak, a.power,
           p->made[P_BATTERY], g->drone_packs - a.moves, a.moves, g->shipping_packs, inventory(g, P_BATTERY), low);
    printf("  %d ticks waiting for packs, %" PRIu64 " shipments, %" PRIu64 " total ticks. Inputs",
           stalls, p->shipments, p->elapsed);
    for (int i = 0; i < COUNT(inputs); i++) printf("  %s %" PRIu64, name_of(inputs[i]), p->harvested[inputs[i]]);
    printf("\n");
    return true;
}

int test_refinery(void) {
    Game *g = calloc(1, sizeof *g);
    bool ok = g && restart(g) && early_launch(g) && run(g, 32, 4096);
    if (ok && getenv("TIMTECH_SCALE")) {
        for (int target = 5; ok && target <= 8; target++) ok = run(g, target, 32768);
        if (ok) ok = run(g, 32, 32768);
    }
    if (g) game_free(g);
    free(g);
    return !ok;
}
