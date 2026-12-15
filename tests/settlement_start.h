#pragma once
#define _POSIX_C_SOURCE 200809L
#include "dawn.h"
#include "mining_plan.h"
#include "outpost.h"
#include <inttypes.h>
#include <sys/stat.h>
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr, "Settlement %s line %d: %s\n", __func__, __LINE__, #test); return false; \
} } while (0)

enum { CREW = 2048, SPACING = 16, INITIAL = 3, RESERVE = 2, TARGET = 32 };

static bool advance(Game *g) {
    tick_game(g, 0, 0, false);
    CHECK(!g->w.io_error && !g->s.p.belt_flights && g->s.bot.x == 38);
    CHECK(g->s.p.reserve_packs == RESERVE && inventory(g, P_BATTERY) >= RESERVE);
    return true;
}

static bool checkpoint(Game *g) {
    Progress before;
    Mark marks[MAX_MARKS];
    int docks[MAX_MARKS];
    memcpy(docks, g->wing_dock, sizeof docks);
    memcpy(&before, &g->s.p, sizeof before);
    memcpy(marks, g->s.marks, sizeof marks);
    mkdir("build", 0700);
    mkdir("build/settlement-study", 0700);
    char path[] = "build/settlement-study/flight-XXXXXX";
    int fd = mkstemp(path);
    CHECK(fd >= 0);
    close(fd);
    bool ok = save_game(g, path) && load_game(g, path);
    unlink(path);
    CHECK(ok && !memcmp(&before, &g->s.p, sizeof before));
    CHECK(!memcmp(marks, g->s.marks, sizeof marks));
    for (int i = 0; i < MAX_MARKS; i++) if (g->s.p.wings[i].drones) CHECK(docks[i] == g->wing_dock[i]);
    g->focus_rx = g->focus_ry = 48;
    return true;
}

static bool install(Game *g, int offset, int kind, int level) {
    for (int i = 0; i < COUNT(machines[kind].cost); i++) {
        Stack s = machines[kind].cost[i];
        if (s.n) gain(g, s.id, s.n);
    }
    Building *b = place(g, kind, 64 + offset * TILE, -144, 0, false);
    CHECK(b && !b->ghost);
    if (processor(b->kind)) b->recipe = STATION_DISPATCH;
    gain(g, P_PLATE, level * (level + 1));
    for (int i = 0; i < level; i++) CHECK(upgrade_machine(g, b));
    return true;
}

// Only the Crown and earlier hulls have historical cuts. The new hull must
// earn both ore credits, fill its holds and complete all the work on solar.
static bool prepare(Game *g, int n, int rank, bool mega, Stack bill[4]) {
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
    for (int t = 0; t < SHIP_TYPES; t++) {
        p->port.commissioned[t] = rank;
        for (int j = 0; j < 2; j++) p->belt_ore[ships[t].site[j]] += ((1 << rank) - 1) * (8192 >> j);
    }
    // One completed system, with no unspent local ore credit.
    if (mega) p->dawn = (Dawn){.primed = DAWN_ALL, .paid = DAWN_ALL, .restored = DAWN_ALL};
    CHECK(crown_valid(g) && port_valid(g) && dawn_valid(g));
    CHECK(dawn_stars(g) == (mega ? 1 : 0) && shipment_size(g) == (mega ? 1024 : 512));
    CHECK(wing_limit(g) == (mega ? 4096 : CREW));
    ship_bill(g, FORGE, bill);
    CHECK(bill[0].n + bill[1].n == (rank ? 1572864 : 12288));
    for (int j = 0; j < 2; j++) CHECK(ship_unproven(g, FORGE, j) == bill[j].n);
    CHECK(install(g, 0, B_DEPOT, 0) && install(g, 1, B_SOLAR, 3) && install(g, 2, B_ASSEMBLER, 0));
    for (int id = 1; id < ITEM_COUNT; id++) CHECK(inventory(g, id) == (id == M_WOOD ? 32 : 0));

    // The first Dispatch order spends the only pack above the reserve.
    p->reserve_packs = RESERVE;
    gain(g, P_BATTERY, INITIAL);
    gain(g, P_DRONE, n * wing_limit(g) + n);
    int recipe = -1;
    for (int i = 0; i < recipe_count; i++)
        if (recipes[i].out.id == P_BATTERY && recipes[i].out.n == 20) recipe = i;
    CHECK(recipe >= 0);
    const Recipe *r = &recipes[recipe];
    for (int j = 0; j < COUNT(r->in); j++) gain(g, r->in[j].id, (rank ? 18 : 2) * r->in[j].n);
    CHECK(!order_set(g, recipe, TARGET));
    for (int t = 0; t < 600 && inventory(g, P_BATTERY) < TARGET; t++) CHECK(advance(g));
    CHECK(inventory(g, P_BATTERY) >= TARGET && p->shipments && !g->s.job_count);
    return true;
}

static bool deploy(Game *g, int n, DropPlan *drop) {
    DropOrder order = {.site = ships[FORGE].site[0], .second = ships[FORGE].site[1],
                       .count = n, .stride = SPACING, .mark = true};
    drop_plan(g, order, drop);
    CHECK(!drop->blocked && drop->packs == 2 * n && drop->drones == n);
    CHECK(drop->machines == 8 * n && drop->cost[P_DRONE] == n && drop->cost[P_PLATE] == 96 * n);
    for (int id = 1; id < ITEM_COUNT; id++) if (drop->cost[id]) gain(g, id, drop->cost[id]);
    int packs = inventory(g, P_BATTERY);
    CHECK(!send_drop(g, drop) && g->plans == drop->machines);
    CHECK(inventory(g, P_BATTERY) == packs - drop->packs && inventory(g, P_DRONE) == n * wing_limit(g) + n);
    for (int t = 0; t < 2400 && (g->plans || g->upgrades); t++) CHECK(advance(g));
    CHECK(!g->plans && !g->upgrades && g->network_count == n + 1);
    CHECK(g->placed[B_SOLAR] == 7 * n + 1 && g->placed[B_DEPOT] == n + 1);
    for (int id = 1; id < ITEM_COUNT; id++)
        if (drop->cost[id]) CHECK(inventory(g, id) == (id == P_DRONE ? n * wing_limit(g) : 0));
    for (int i = 0; i < n; i++) {
        DropPad pad = drop->pads[i];
        CHECK(pad.mark >= 0 && pad.mark < MAX_MARKS && g->s.marks[pad.mark].active);
        CHECK(pad.site == ships[FORGE].site[i % 2] && pad.sector == i / 2 * SPACING);
        int k = crown_depot(g, pad.site, pad.sector);
        CHECK(k >= 0 && g->s.buildings[k].level == 3);
        CHECK(g->networks[g->s.buildings[k].network].generated == drop->supply);
    }
    return true;
}
