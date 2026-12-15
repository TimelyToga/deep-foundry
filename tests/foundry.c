#include "port.h"
#include "procure.h"
#include <inttypes.h>

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr, "Foundry %s line %d: %s\n", __func__, __LINE__, #test); return false; \
} } while (0)

enum { DRONES = 24576, WOOD_CHIPS = 320, PACKS = 3, RESERVE = 2, RAW = 67952 };

// Includes the 32 wood that a new expedition already has. No refills.
static const Stack stock[] = {
    {M_SAND,2144}, {M_CLAY,344}, {M_COAL,2881}, {M_WOOD,2847}, {M_RESIN_WOOD,258},
    {M_WATER,16692}, {M_SALT,510}, {M_OIL,4192}, {M_SULFUR,50}, {M_QUARTZ,2604},
    {M_CRYSTAL,1274}, {M_ECHO,34}, {M_CU_ORE,4048}, {M_SN_ORE,738}, {M_FE_ORE,4104},
    {M_ZN_ORE,592}, {M_PB_ORE,6582}, {M_AL_ORE,1380}, {M_NI_ORE,11890}, {M_TI_ORE,112},
    {M_PT_ORE,3346}, {M_NB_ORE,400}, {M_ND_ORE,70}, {M_ZR_ORE,400}, {M_IR_ORE,40},
    {M_OS_ORE,80}, {M_TA_ORE,340}
};

static bool install(Game *g, int col, int row, int kind) {
    for (int i = 0; i < COUNT(machines[kind].cost); i++) {
        Stack s = machines[kind].cost[i];
        if (s.n) gain(g, s.id, s.n);
    }
    Building *b = place(g, kind, 64 + col * TILE, -192 + row * TILE, 0, false);
    CHECK(b && !b->ghost);
    if (processor(b->kind)) b->recipe = STATION_DISPATCH;
    gain(g, P_PLATE, 12);
    for (int i = 0; i < 3; i++) CHECK(upgrade_machine(g, b));
    return b->level == 3;
}

static bool prepare(Game *g) {
    game_init(g, 2177, PLANET, false);
    g->silent = true;
    g->focus_rx = g->focus_ry = 48;
    g->w.tick = 5400;
    Progress *p = &g->s.p;
    p->tier = TIERS - 1;
    p->won = true;
    memset(p->tech, 1, sizeof p->tech);
    for (int i = 0; i < COUNT(p->orbital); i++) p->orbital[i] = 16;
    p->crown_mask = (1 << BELT_COUNT) - 1;
    for (int i = 0; i < BELT_COUNT; i++) p->belt_ore[i] = crown[i].ore;
    for (int i = 0; i < SHIP_TYPES; i++) {
        p->port.commissioned[i] = 7;
        for (int j = 0; j < 2; j++) p->belt_ore[ships[i].site[j]] += 127 * (8192 >> j);
    }
    CHECK(crown_valid(g) && port_valid(g));

    // One of each single-tile processor, then seven more groups of ten.
    for (int i = 0; i < 12; i++) CHECK(install(g, i, 0, B_SOLAR));
    int n = 0;
    for (int i = 1; i < B_KILN_ROOM; i++) if (processor(i)) {
        CHECK(install(g, n % 12, 1 + n / 12, i));
        n++;
    }
    const int group[] = {B_ASSEMBLER, B_KILN, B_SMELTER, B_PRESS, B_CHIP,
                         B_WIREMILL, B_BOILER, B_CRUSHER, B_WASHER, B_CENTRIFUGE};
    for (int x = 12; x < 26; x += 2) {
        CHECK(install(g, x, 0, B_SOLAR) && install(g, x + 1, 0, B_SOLAR));
        for (int j = 0; j < COUNT(group); j++) CHECK(install(g, x + j % 2, 1 + j / 2, group[j]));
    }
    CHECK(install(g, 0, 3, B_DEPOT) && g->s.used == 116);
    tick_game(g, 0, 0, false);
    for (int i = 1; i < ITEM_COUNT; i++) CHECK(inventory(g, i) == (i == M_WOOD ? 32 : 0));
    for (int i = 0; i < g->s.used; i++) CHECK(g->s.buildings[i].fraction == 100);
    int raw = 0;
    for (int i = 0; i < COUNT(stock); i++) {
        Stack s = stock[i];
        Point site;
        CHECK(terrain_source(s.id, &site));
        gain(g, s.id, s.n - inventory(g, s.id));
        CHECK(inventory(g, s.id) == s.n);
        raw += s.n;
    }
    CHECK(raw == RAW);
    p->reserve_packs = RESERVE;
    gain(g, P_BATTERY, PACKS);
    CHECK(inventory(g, P_BATTERY) == PACKS && !p->shipments && !p->shipments_left);
    return true;
}

static int recipe(int machine, Id id, int yield) {
    for (int i = 0; i < recipe_count; i++)
        if (recipes[i].machine == machine && recipes[i].out.id == id && recipes[i].out.n == yield) return i;
    return -1;
}

// Dispatch appends paid jobs after production each tick. Count every recipe
// exactly once, before any batch runs, including intermediate products.
typedef struct {
    uint64_t made[ITEM_COUNT], spent[ITEM_COUNT];
} Bill;

static bool account(Game *g, Bill *bill, uint64_t added) {
    CHECK(added <= (uint64_t)g->s.job_count);
    for (int i = g->s.job_count - (int)added; i < g->s.job_count; i++) {
        const Job *j = &g->s.jobs[i];
        CHECK(!j->step && valid_job(g, j));
        for (int k = 0; k < j->count; k++) {
            const Recipe *r = &recipes[j->steps[k].recipe];
            uint64_t n = j->steps[k].batches;
            for (int a = 0; a < COUNT(r->in); a++) bill->spent[r->in[a].id] += n * r->in[a].n;
            bill->made[r->out.id] += n * r->out.n;
            bill->made[r->by.id] += n * r->by.n;
        }
    }
    return true;
}

static bool run(Game *g) {
    CHECK(prepare(g));
    Progress *p = &g->s.p;
    int initial[ITEM_COUNT];
    memcpy(initial, p->amount, sizeof initial);
    Stack cargo[4];
    ship_bill(g, FORGE, cargo);
    CHECK(cargo[2].id == P_ANCHOR && cargo[2].n == 64 && cargo[3].id == P_FUSION && cargo[3].n == 192);
    CHECK(!order_set(g, recipe(B_CRUSHER, M_SAWDUST, 10), WOOD_CHIPS));
    CHECK(!order_set(g, recipe(B_CHIP, P_DRONE, 12), DRONES));
    CHECK(select_manifest(g, MAN_SHIP, FORGE));
    p->manifest_auto = 1;
    Bill bill = {0};
    uint64_t start = p->elapsed, load = 0, generation = 0;
    int idle = 0;
    while (p->elapsed - start < 30000) {
        uint64_t before = p->shipments;
        tick_game(g, 0, 0, false);
        CHECK(!g->w.io_error && g->network_count == 1);
        const Network *grid = &g->networks[1];
        CHECK(grid->percent == 100 && grid->demand == 19504 && grid->generated == 24960);
        load += grid->demand;
        generation += grid->generated;
        CHECK(p->reserve_packs == RESERVE && inventory(g, P_BATTERY) >= RESERVE);
        CHECK(account(g, &bill, p->shipments - before));
        // There is no external feed. A full queue can take time to drain,
        // but an empty one cannot recover after all targets have been polled.
        idle = g->s.job_count ? 0 : idle + 1;
        CHECK(idle < 120);
        if (!g->s.job_count && !p->manifest_auto && inventory(g, P_DRONE) >= DRONES &&
            inventory(g, M_SAWDUST) >= WOOD_CHIPS) break;
    }
    CHECK(!g->s.job_count && !p->manifest_auto && p->shipments && dispatch_valid(g));
    CHECK(inventory(g, P_DRONE) == DRONES && inventory(g, M_SAWDUST) >= WOOD_CHIPS);
    CHECK(inventory(g, P_ANCHOR) == 64 && inventory(g, P_FUSION) == 195);
    CHECK(!p->drone_ore && !p->cargo_sent && !p->delivered);
    uint64_t size = shipment_size(g), fees = (p->shipments + size - 1) / size;
    CHECK(p->shipments + p->shipments_left == fees * size);
    CHECK(bill.made[P_CORE] % 5 == 0 && bill.spent[P_BATTERY] == 2 * (bill.made[P_CORE] / 5));
    bill.spent[P_BATTERY] += fees;
    for (int id = 1; id < ITEM_COUNT; id++) {
        CHECK(p->made[id] == bill.made[id]);
        CHECK(initial[id] + bill.made[id] == inventory(g, id) + bill.spent[id]);
    }
    int left = 0;
    for (int i = 0; i < COUNT(stock); i++) left += inventory(g, stock[i].id);
    printf("Foundry: %d drones, %d anchors, %d cells in %" PRIu64 " ticks, %d raw stock left\n",
           inventory(g, P_DRONE), inventory(g, P_ANCHOR), inventory(g, P_FUSION), p->elapsed - start, left);
    printf("%" PRIu64 " orders, packs: %" PRIu64 " made, %" PRIu64 " for shipping, %" PRIu64 " for cores, %d left\n",
           p->shipments, p->made[P_BATTERY], fees, bill.spent[P_BATTERY] - fees, inventory(g, P_BATTERY));
    printf("%" PRIu64 " watt-ticks consumed, %" PRIu64 " generated\n", load, generation);
    return true;
}

int test_foundry(void) {
    Game *g = calloc(1, sizeof *g);
    if (!g) return 1;
    bool ok = run(g);
    game_free(g);
    free(g);
    return !ok;
}
