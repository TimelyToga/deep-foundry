#define _POSIX_C_SOURCE 200809L
#include "outpost.h"
#include "dawn.h"
#include "mining_plan.h"
#include "procure.h"
#include <sys/stat.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "Outpost line %d: %s\n", __LINE__, #x); return false; } } while (0)

static Building *build(Game *g, int kind, Pos x) {
    for (int i = 0; i < COUNT(machines[kind].cost); i++) {
        Stack s = machines[kind].cost[i];
        if (s.n) gain(g, s.id, s.n);
    }
    return place(g, kind, x, BELT_BOTTOM - 512, 0, false);
}

static bool checkpoint(Game *g) {
    mkdir("build/drop-test", 0700);
    char path[] = "build/drop-test/resume-XXXXXX";
    int fd = mkstemp(path);
    CHECK(fd >= 0);
    close(fd);
    bool ok = save_game(g, path) && load_game(g, path);
    unlink(path);
    CHECK(ok);
    g->focus_rx = g->focus_ry = 48;
    return true;
}

// A failed dispatch must leave even the earlier destinations untouched.
static bool rejected(Game *g, const DropPlan *plan) {
    Progress before;
    memcpy(&before, &g->s.p, sizeof before);
    Mark marks[MAX_MARKS];
    memcpy(marks, g->s.marks, sizeof marks);
    CHECK(send_drop(g, plan));
    CHECK(!memcmp(&before, &g->s.p, sizeof before) && !memcmp(marks, g->s.marks, sizeof marks));
    CHECK(g->s.used == 2 && !g->plans && !g->upgrades);
    return true;
}

static bool stale(Game *g, const DropPlan *plan) {
    Progress *p = &g->s.p;
    DropPlan invalid;
    DropOrder edge = {.first = BELT_SECTORS - 32, .site = 1, .second = -1, .count = 2, .stride = 32};
    drop_plan(g, edge, &invalid);
    CHECK(!invalid.blocked && invalid.pads[1].sector == BELT_SECTORS);
    edge.count++;
    drop_plan(g, edge, &invalid);
    CHECK(invalid.blocked && invalid.pads[2].blocked && rejected(g, &invalid));
    edge.first = 0;
    edge.stride = 33;
    drop_plan(g, edge, &invalid);
    CHECK(invalid.blocked);

    g->s.buildings[0].disabled = true;
    CHECK(rejected(g, plan));
    g->s.buildings[0].disabled = false;
    p->amount[P_DRONE]--;
    CHECK(rejected(g, plan));
    p->amount[P_DRONE]++;
    p->reserve_packs++;
    CHECK(rejected(g, plan));
    p->reserve_packs--;
    p->orbital[0]--;
    CHECK(rejected(g, plan));
    p->orbital[0]++;
    p->transport_cooldown = 1;
    CHECK(rejected(g, plan));
    p->transport_cooldown = 0;
    p->tech[T_FOLD] = false;
    CHECK(rejected(g, plan));
    p->tech[T_FOLD] = true;

    // A new private pin takes a slot from the quote. Other slots are still free.
    DropPad last = plan->pads[plan->order.count - 1];
    CHECK(last.mark > 0 && last.mark < MAX_MARKS);
    g->s.marks[last.mark] = (Mark){38, 0, true};
    CHECK(rejected(g, plan));
    g->s.marks[last.mark] = (Mark){0};
    Point q = belt_site(g->w.seed, last.site, last.sector);
    put(&g->w, q.x + TILE, q.y - TILE, cell(M_STONE));
    CHECK(rejected(g, plan));
    CHECK(matter(&g->w, q.x + TILE, q.y - TILE) == M_STONE);
    put(&g->w, q.x + TILE, q.y - TILE, cell(M_AIR));
    return true;
}

static bool mine(Game *g, int count) {
    gain(g, P_DRONE, count * wing_limit(g));
    gain(g, P_BATTERY, count + 1);
    MiningPlan crew;
    mining_plan(g, CARRIER, count, wing_limit(g), 0, &crew);
    CHECK(!crew.blocked && crew.count == count && !send_mining_plan(g, &crew));
    for (int i = 0; i < count; i++) {
        MiningRun r = crew.runs[i];
        CHECK(r.established && r.depot == crown_depot(g, ships[CARRIER].site[r.lane], r.sector));
        CHECK(g->wing_dock[r.mark] == r.depot);
    }
    Stack bill[4];
    ship_bill(g, CARRIER, bill);
    for (int i = 0; i < 480 && g->s.p.delivered < (uint64_t)(bill[0].n + bill[1].n); i++)
        tick_game(g, 0, 0, false);
    for (int i = 0; i < 2; i++) CHECK(inventory(g, bill[i].id) == bill[i].n);
    CHECK(inventory(g, P_BATTERY) == g->s.p.reserve_packs && inventory(g, P_DRONE) == count * wing_limit(g));
    return true;
}

static bool relocate(Game *g, DropOrder order) {
    Progress *p = &g->s.p;
    for (int t = 0; t < 600 && p->transport_cooldown; ++t) tick_game(g, 0, 0, false);
    // Keep one working crew and a custom pin from the first delivery.
    CHECK(!wing_assign(g, 0, asteroids[order.site].ore, 1, 128));
    strcpy(p->mark_name[1], "My old mine");
    p->guide_marks &= ~(1 << 1);
    Mark marks[MAX_MARKS];
    memcpy(marks, g->s.marks, sizeof marks);
    gain(g, P_BATTERY, 2 * order.count);
    order.first = 128;
    DropPlan plan;
    drop_plan(g, order, &plan);
    CHECK(plan.blocked && plan.missing == 4 && plan.reusable == 6);
    CHECK(send_drop(g, &plan) && !memcmp(marks, g->s.marks, sizeof marks));
    order.reuse = true;
    drop_plan(g, order, &plan);
    CHECK(!plan.blocked && plan.moving == 4 && plan.pads[0].mark == 8 && plan.pads[4].mark == 2);
    for (int i = 0; i < order.count; i++) CHECK(plan.pads[i].mark > 1);
    // A player can still name one of the pins while the quote is open.
    unsigned mask = p->guide_marks;
    char name[24];
    memcpy(name, p->mark_name[2], sizeof name);
    strcpy(p->mark_name[2], "Protect");
    p->guide_marks &= ~(1 << 2);
    CHECK(send_drop(g, &plan) && !memcmp(marks, g->s.marks, sizeof marks));
    CHECK(inventory(g, P_BATTERY) == p->reserve_packs + plan.packs);
    memcpy(p->mark_name[2], name, sizeof name);
    p->guide_marks = mask;
    CHECK(!send_drop(g, &plan));
    CHECK(!memcmp(marks, g->s.marks, 2 * sizeof *marks) && !strcmp(p->mark_name[1], "My old mine"));
    for (int i = 0; i < order.count; ++i) {
        DropPad pad = plan.pads[i];
        Mark dest = g->s.marks[pad.mark];
        Point q = belt_site(g->w.seed, pad.site, pad.sector);
        CHECK(dest.active && dest.x == q.x && dest.y == q.y);
    }
    CHECK(g->plans == plan.machines && inventory(g, P_BATTERY) == p->reserve_packs && checkpoint(g));
    return true;
}

static bool refuel(Game *g, int pin, int site) {
    Building *terminal = first_machine(g, B_SUPPLY), *reactor = first_machine(g, B_FUSION);
    CHECK(terminal && terminal->filter == M_DEUTERIUM && reactor && reactor->level == 2);
    gain(g, M_DEUTERIUM, 1);
    for (int i = 0; i < 8; i++) tick_game(g, 0, 0, false);
    CHECK(!inventory(g, M_DEUTERIUM) && stock_count(reactor, M_DEUTERIUM) == 1);
    gain(g, P_DRONE, wing_limit(g));
    gain(g, P_BATTERY, 1);
    CHECK(!wing_assign(g, pin, asteroids[site].ore, wing_limit(g), 2048));
    tick_game(g, 0, 0, false);
    Network net = g->networks[reactor->network];
    CHECK(reactor->fuel > 0 && net.generated == net.demand && net.demand > wing_watts(wing_limit(g)));
    return true;
}

static bool prepare(Game *g) {
    game_init(g, 2177, PLANET, false);
    g->silent = true;
    Progress *p = &g->s.p;
    p->tier = TIERS - 1;
    p->won = true;
    g->w.tick = 5400; // Midnight. Only heliostats can start the supply terminal.
    memset(p->tech, 1, sizeof p->tech);
    for (int i = 0; i < COUNT(p->orbital); i++) p->orbital[i] = 16;
    p->crown_mask = (1 << BELT_COUNT) - 1;
    for (int i = 0; i < BELT_COUNT; i++) p->belt_ore[i] = crown[i].ore;
    CHECK(crown_valid(g) && build(g, B_DEPOT, 0) && build(g, B_SOLAR, TILE));
    tick_factory(g);
    return true;
}

static bool colony(Game *g, int k, bool fusion) {
    CHECK(prepare(g));
    Progress *p = &g->s.p;
    int system = fusion ? 2 : k % 2;
    p->dawn.system = system;
    for (int i = 0; i < SHIP_TYPES; i++) {
        p->port.commissioned[i] = system + 1;
        for (int j = 0; j < 2; j++) p->belt_ore[ships[i].site[j]] += ((2 << system) - 1) * (8192 >> j);
    }
    CHECK(port_valid(g) && dawn_valid(g));
    p->reserve_packs = 2;
    gain(g, P_BATTERY, 4);
    gain(g, P_DRONE, 1);
    DropOrder order = {.land = true, .site = k, .first = system, .second = -1, .count = 1, .stride = 1, .fusion = fusion};
    DropPlan plan, belt;
    drop_plan(g, order, &plan);
    CHECK(!plan.blocked && plan.pads[0].mark == -1 && plan.machines == (fusion ? 4 : 8));
    CHECK(plan.cost[P_PLATE] == (fusion ? 18 : 96) && plan.cost[P_DRONE] == (fusion ? 2 : 1));
    CHECK(plan.supply == (fusion ? 8987 : system ? 10080 : 6720));
    DropOrder other = order;
    other.land = false;
    drop_plan(g, other, &belt);
    CHECK(!belt.blocked && belt.supply == plan.supply && !memcmp(belt.cost, plan.cost, sizeof plan.cost));

    // Reject a stale quote even when another system has the same ship unlocked.
    p->dawn.system++;
    p->port.commissioned[k]++;
    CHECK(dawn_open(g, k) && rejected(g, &plan));
    p->dawn.system--;
    p->port.commissioned[k] -= 2;
    CHECK(!dawn_open(g, k) && rejected(g, &plan));
    p->port.commissioned[k]++;
    p->sandbox = true;
    CHECK(rejected(g, &plan));
    p->sandbox = false;
    g->s.buildings[0].disabled = true;
    CHECK(rejected(g, &plan));
    g->s.buildings[0].disabled = false;
    p->reserve_packs++;
    CHECK(rejected(g, &plan));
    p->reserve_packs--;
    Point q = land_site(g->w.seed, k, system);
    put(&g->w, q.x - 5 * TILE, q.y - TILE, cell(M_STONE));
    CHECK(rejected(g, &plan));
    put(&g->w, q.x - 5 * TILE, q.y - TILE, cell(M_AIR));

    CHECK(!send_drop(g, &plan) && g->plans == plan.machines);
    CHECK(p->transport_cooldown == 60 && !inventory(g, P_DRONE) && inventory(g, P_BATTERY) == 2);
    for (int i = 0; i < MAX_MARKS; i++) CHECK(!g->s.marks[i].active);
    for (int t = 0; t < 12; t++) tick_game(g, 0, 0, false);
    CHECK(g->plans == plan.machines && dawn_depot(g, k) < 0);
    SupplyBill bill;
    supply_bill(g, &bill);
    CHECK(!memcmp(bill.need, plan.cost, sizeof plan.cost));
    for (int i = 1; i < ITEM_COUNT; i++) if (plan.cost[i]) gain(g, i, plan.cost[i]);
    for (int t = 0; t < 90; t++) tick_game(g, 0, 0, false);
    CHECK(!g->plans && !g->upgrades && g->network_count == 2 && !p->transport_cooldown);
    for (int i = 1; i < ITEM_COUNT; i++) if (plan.cost[i]) CHECK(!inventory(g, i));
    drop_plan(g, order, &belt);
    CHECK(belt.blocked && belt.pads[0].blocked);
    int dock = dawn_depot(g, k);
    CHECK(dock >= 0);
    int grid = g->s.buildings[dock].network;
    CHECK(grid && g->networks[grid].rated == plan.supply && g->networks[grid].demand == plan.demand);
    for (int i = 0; i < plan.machines; i++) {
        Building *b = building_at(g, q.x - (4 + i) * TILE, q.y - TILE);
        int kind = !i ? B_DEPOT : fusion && i == 1 ? B_FUSION : fusion && i == 2 ? B_SUPPLY : B_SOLAR;
        CHECK(b && b->kind == kind && b->network == grid && b->fraction == 100);
        CHECK(b->level == (kind == B_DEPOT || !fusion ? 3 : kind == B_FUSION ? 2 : 0));
    }
    // Put a real restoration load on the local grid. The ring needs fuel.
    Stack cargo[4];
    dawn_bill(g, k, cargo);
    p->dawn.primed |= 1 << k;
    p->dawn.cuts[k] = cargo[0].n;
    for (int j = 0; j < 4; j++) gain(g, cargo[j].id, cargo[j].n);
    CHECK(dawn_start(g, k));
    tick_game(g, 0, 0, false);
    CHECK(g->networks[grid].demand == dawn_watts(g, k) + plan.demand);
    if (fusion) {
        Building *ring = first_machine(g, B_FUSION);
        CHECK(ring && g->networks[grid].percent < 100 && !ring->fuel);
        gain(g, M_DEUTERIUM, 1);
        // The starter array powers the terminal at reduced speed under load.
        for (int i = 0; i < 120 && !ring->fuel; i++) tick_game(g, 0, 0, false);
        CHECK(!inventory(g, M_DEUTERIUM) && ring->fuel > 0);
    }
    CHECK(g->networks[grid].percent == 100 && !g->w.io_error);
    return true;
}

static bool run(Game *g, bool fusion) {
    CHECK(prepare(g));
    Progress *p = &g->s.p;

    DropOrder order = fusion ? (DropOrder){3, 7, -1, 1, 1, true, false}
                             : (DropOrder){7, ships[CARRIER].site[0], ships[CARRIER].site[1], 8, -3, false, true};
    int n = order.count;
    p->belt_sector = order.first;
    int pin = belt_mark(g, order.site, true);
    CHECK(pin == 0);
    if (fusion) strcpy(p->mark_name[pin], "Private mine");
    Mark marks[MAX_MARKS];
    memcpy(marks, g->s.marks, sizeof marks);
    p->reserve_packs = 3;
    gain(g, P_BATTERY, 2 * n + p->reserve_packs);
    gain(g, P_DRONE, n);

    DropPlan plan;
    if (fusion) {
        order.mark = true;
        drop_plan(g, order, &plan);
        CHECK(plan.blocked && rejected(g, &plan));
        order.mark = false;
    }
    drop_plan(g, order, &plan);
    CHECK(!plan.blocked && plan.machines == n * (fusion ? 4 : 8));
    CHECK(plan.packs == 2 * n && plan.drones == n && plan.cooldown == 60 * n);
    CHECK(plan.cost[P_PLATE] == n * (fusion ? 18 : 96));
    CHECK(plan.pads[0].mark == (fusion ? -1 : pin));
    CHECK(!g->plans && !memcmp(marks, g->s.marks, sizeof marks));
    for (int i = 0; i < n; i++) {
        CHECK(plan.pads[i].site == (i % 2 ? order.second : order.site));
        CHECK(plan.pads[i].sector == order.first + i / 2 * order.stride);
    }
    if (!fusion) CHECK(stale(g, &plan));
    // Supply the fusion kit in advance. The solar order must wait for parts.
    if (fusion) for (int i = 1; i < ITEM_COUNT; i++) if (plan.cost[i]) gain(g, i, plan.cost[i]);
    CHECK(!send_drop(g, &plan));
    CHECK(g->plans == plan.machines && p->transport_cooldown == plan.cooldown);
    CHECK(inventory(g, P_BATTERY) == p->reserve_packs);
    for (int i = 1; i < ITEM_COUNT; i++)
        if (plan.cost[i]) CHECK(inventory(g, i) == (fusion ? plan.cost[i] : 0));
    CHECK(checkpoint(g) && g->plans == plan.machines && p->transport_cooldown == plan.cooldown);
    if (fusion) CHECK(!memcmp(marks, g->s.marks, sizeof marks) && !strcmp(p->mark_name[pin], "Private mine"));

    SupplyBill bill;
    supply_bill(g, &bill);
    CHECK(!memcmp(bill.need, plan.cost, sizeof bill.need));
    if (!fusion) {
        for (int i = 0; i < 12; i++) tick_game(g, 0, 0, false);
        CHECK(g->plans == plan.machines);
        for (int i = 1; i < ITEM_COUNT; i++) if (plan.cost[i]) gain(g, i, plan.cost[i]);
    }
    for (int i = 0; i < 240 && (g->plans || g->upgrades); i++) tick_game(g, 0, 0, false);
    CHECK(!g->plans && !g->upgrades && g->network_count == n + 1);
    for (int i = 1; i < ITEM_COUNT; i++) if (plan.cost[i]) CHECK(!inventory(g, i));
    CHECK(g->placed[B_SOLAR] == 1 + n * (fusion ? 1 : 7));
    for (int i = 0; i < n; i++) {
        DropPad pad = plan.pads[i];
        Point q = belt_site(g->w.seed, pad.site, pad.sector);
        CHECK(!building_at(g, q.x - TILE, q.y - TILE) && !building_at(g, q.x, q.y - TILE));
        int k = crown_depot(g, pad.site, pad.sector);
        CHECK(k >= 0 && g->s.buildings[k].level == 3);
        Network net = g->networks[g->s.buildings[k].network];
        CHECK(net.percent == 100 && net.rated == plan.supply);
        CHECK(net.generated == (fusion ? 2 * machines[B_SOLAR].watts : 7 * 8 * 2 * machines[B_SOLAR].watts));
    }
    CHECK(fusion ? refuel(g, pin, order.site) : mine(g, n));
    if (!fusion) CHECK(relocate(g, order));
    CHECK(!g->w.io_error);
    return true;
}

int test_outpost(void) {
    Game *g = calloc(1, sizeof *g);
    if (!g) return 1;
    bool ok = run(g, false);
    game_free(g);
    if (ok) {
        ok = run(g, true);
        game_free(g);
    }
    for (int k = 0; ok && k < LAND_COUNT; k++) for (int f = 0; ok && f < 2; f++) {
        ok = colony(g, k, f);
        game_free(g);
    }
    free(g);
    return !ok;
}
