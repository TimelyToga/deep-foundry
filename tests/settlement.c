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

// Recreate the untouched terrain only after mining. Count holes in the
// original ore seams, including evicted pages restored from the world cache.
static bool audit_ore(Game *g, MiningRun run, int *moves) {
    int site = ships[FORGE].site[run.lane], cuts = 0;
    Mark m = g->s.marks[run.mark];
    Pos last;
    CHECK(m.active && belt_at(g->w.seed, m.x, m.y, &last) == site);
    CHECK(last >= run.sector && last < run.sector + SPACING);
    *moves += (int)(last - run.sector);
    for (Pos s = run.sector; s <= last; s++) {
        Point q = belt_site(g->w.seed, site, s);
        for (Pos y = div_floor(q.y - BELT_UP, CH); y * CH < q.y + BELT_DOWN; y++)
            for (Pos x = div_floor(q.x - BELT_RX, CH); x * CH < q.x + BELT_RX; x++) {
                const Chunk *page = world_probe(&g->w, x, y);
                if (!page || !page->dirty) continue;
                CHECK(page->c || chunk_at(&g->w, x, y));
                Cell cells[AREA] = {0};
                Chunk original = {.x = x, .y = y, .c = cells};
                belt_generate(&g->w, &original);
                for (int k = 0; k < AREA; k++)
                    cuts += cells[k].id == asteroids[site].ore && page->c[k].id == M_AIR;
            }
        // The simulation is over. Allow pages read during this audit to be evicted.
        g->w.frame++;
        world_trim(&g->w, 512);
    }
    CHECK(!g->w.io_error && cuts == run.quota);
    return true;
}

static bool mine(Game *g, int n, const Stack bill[4], MiningPlan *plan) {
    Progress *p = &g->s.p;
    mining_plan(g, FORGE, n, wing_limit(g), 1, plan);
    CHECK(!plan->blocked && plan->count == n && plan->assigned == n * wing_limit(g));
    for (int j = 0; j < 2; j++) CHECK(plan->scheduled[j] == bill[j].n && !inventory(g, bill[j].id));
    int packs = inventory(g, P_BATTERY);
    // Reserve all but the first cut for each crew. The order still needs
    // its own pack, so sending the approved plan must fail without spending.
    CHECK(plan->first_cells == n && packs >= RESERVE + n + 1);
    p->reserve_packs = packs - n;
    CHECK(send_mining_plan(g, plan) && inventory(g, P_BATTERY) == packs);
    CHECK(inventory(g, P_DRONE) == plan->assigned);
    p->reserve_packs = RESERVE;
    CHECK(!send_mining_plan(g, plan) && !inventory(g, P_DRONE));
    CHECK(inventory(g, P_BATTERY) == packs - 1);
    for (int k = 0; k < n; k++) {
        MiningRun r = plan->runs[k];
        CHECK(r.mark >= 0 && r.mark < MAX_MARKS && r.lane >= 0 && r.lane < 2);
        CHECK(r.established && r.drones == wing_limit(g) && r.depot == g->wing_dock[r.mark]);
        CHECK(r.depot == crown_depot(g, ships[FORGE].site[r.lane], r.sector));
    }

    uint64_t start = p->elapsed, target = bill[0].n + bill[1].n;
    int minimum = 100, partial = 0, peak = 0, trips = 0;
    int low = inventory(g, P_BATTERY), largest = 0;
    uint64_t drone_energy = 0;
    bool saved = false;
    while (p->delivered < target && p->elapsed - start < 120000) {
        // Exhausted crews sleep until their next turn. Bill active crews
        // before the tick, since an unloading crew may return to inventory.
        int demand = 0;
        for (int i = 0; i < MAX_MARKS; i++)
            if (g->wing_status[i] != W_EMPTY) demand += wing_watts(p->wings[i].drones);
        if (p->elapsed == start) CHECK(demand == plan->watts);
        drone_energy += demand;
        uint64_t before = p->drone_ore;
        CHECK(advance(g) && g->network_count == n + 1);
        int worst = 100;
        for (int k = 1; k <= g->network_count; k++) {
            Network net = g->networks[k];
            CHECK(net.generated > 0 && net.generated == net.rated && net.percent > 0);
            CHECK(net.demand > 0 && net.percent <= min_i(100, (100 * net.generated + net.demand - 1) / net.demand));
            demand -= net.demand;
            peak = max_i(peak, net.demand);
            worst = min_i(worst, net.percent);
        }
        partial += worst < 100;
        minimum = min_i(minimum, worst);
        uint64_t cargo = 0, pending = 0;
        for (int k = 0; k < g->s.used; k++) {
            Building *b = &g->s.buildings[k];
            demand += watts_used(b);
            if (b->kind == B_DEPOT) pending += stock_count(b, bill[0].id) + stock_count(b, bill[1].id);
        }
        int drones = inventory(g, P_DRONE);
        for (int i = 0; i < MAX_MARKS; i++) {
            cargo += p->wings[i].cargo;
            drones += p->wings[i].drones;
            CHECK(g->wing_status[i] != W_FUEL && g->wing_status[i] != W_FULL);
        }
        low = min_i(low, inventory(g, P_BATTERY));
        largest = max_i(largest, (int)(p->drone_ore - before));
        CHECK(drones == plan->assigned);
        CHECK(p->delivered == (uint64_t)inventory(g, bill[0].id) + inventory(g, bill[1].id));
        CHECK(!demand);
        CHECK(p->drone_ore == p->delivered + pending + cargo);
        trips += before != p->drone_ore;
        if (!saved && cargo && p->drone_ore >= target / 8) {
            CHECK(checkpoint(g));
            saved = true;
        }
    }
    CHECK(!partial && peak == wing_watts(wing_limit(g)) + watts_used(&g->s.buildings[plan->runs[0].depot]));
    CHECK(largest == wing_limit(g));
    CHECK(saved && p->drone_ore == target && p->delivered == target);
    CHECK(wings_valid(g) && inventory(g, P_DRONE) == n * wing_limit(g));
    for (int j = 0; j < 2; j++) {
        CHECK(inventory(g, bill[j].id) == bill[j].n && !ship_unproven(g, FORGE, j));
        CHECK(p->harvested[bill[j].id] == (uint64_t)bill[j].n);
    }
    printf("%d crews, %d drones, %d W planned, %" PRIu64 " ore in %d trips\n",
           n, plan->assigned, plan->watts, target, trips);
    printf("Mining %" PRIu64 " ticks, %d with reduced power, minimum %d%%, peak grid demand %d W\n",
           p->elapsed - start, partial, minimum, peak);
    printf("Drone energy %.2f MJ at 30 Hz, largest load %d, minimum mining stock %d packs\n",
           drone_energy / 30e6, largest, low);
    return true;
}

static bool launch(Game *g, const Stack bill[4]) {
    Progress *p = &g->s.p;
    Starport *yard = &p->port;
    int rank = ship_rank(g, FORGE);
    CHECK(!p->cargo_sent && !yard->work[FORGE] && !yard->freight[FORGE]);
    for (int j = 2; j < 4; j++) gain(g, bill[j].id, bill[j].n);
    CHECK(ship_start(g, FORGE) && !ship_launch(g, FORGE));
    int64_t freight = 0, work = 0;
    uint64_t start = p->elapsed, loaded = 0;
    while (yard->active && p->elapsed - start < 24000) {
        CHECK(advance(g));
        int power = 0;
        for (int k = 1; k <= g->network_count; k++) {
            Network grid = g->networks[k];
            CHECK(grid.generated >= grid.demand && grid.demand >= grid.port && grid.percent == 100);
            power += grid.port * grid.percent;
        }
        CHECK(power > 0 && power <= 100 * ship_watts(g, FORGE));
        if (!loaded) {
            freight += power;
            CHECK(freight == 3200 * (int64_t)p->cargo_sent + yard->freight[FORGE]);
            if (ship_loaded(g, FORGE)) loaded = p->elapsed;
        } else work += power;
        CHECK(yard->work[FORGE] == work);
    }
    CHECK(loaded && work == ship_energy(g, FORGE));
    for (int j = 0; j < 4; j++) CHECK(yard->cargo[FORGE][j] == bill[j].n && !inventory(g, bill[j].id));
    CHECK(ship_launch(g, FORGE) && !ship_launch(g, FORGE));
    printf("Loading %" PRIu64 ", assembly %" PRIu64 ", flight %d ticks\n",
           loaded - start, p->elapsed - loaded, LAUNCH_TICKS);
    for (int i = 0; i < LAUNCH_TICKS; i++) {
        CHECK(ship_rank(g, FORGE) == rank && advance(g));
    }
    CHECK(port_valid(g) && ship_rank(g, FORGE) == rank + 1);
    Stack next[4];
    ship_bill(g, FORGE, next);
    for (int j = 0; j < 2; j++) CHECK(ship_unproven(g, FORGE, j) == next[j].n);
    printf("Forge rank %d, %" PRIu64 " cargo loaded, %" PRIu64 " total ticks\n",
           rank + 1, p->cargo_sent, p->elapsed);
    return true;
}

static bool run(Game *g, bool scale, bool mega) {
    int n = scale ? 12 : 2;
    Stack bill[4];
    DropPlan drop;
    MiningPlan plan;
    CHECK(prepare(g, n, scale ? 7 : 0, mega, bill));
    CHECK(deploy(g, n, &drop));
    CHECK(drop.supply == (mega ? 10080 : 6720));
    if (mega) CHECK(n == MAX_MARKS && inventory(g, P_DRONE) == 49152);
    Progress *p = &g->s.p;
    printf("Setup %" PRIu64 " ticks, %d machines delivered, %d W per outpost\n",
           p->elapsed, drop.machines, drop.supply);
    CHECK(mine(g, n, bill, &plan) && launch(g, bill));
    int made = (int)p->made[P_BATTERY], left = inventory(g, P_BATTERY);
    CHECK(!g->s.job_count && left >= TARGET && made == (scale ? 360 : 40));
    for (int id = 1; id < ITEM_COUNT; id++) {
        if (id == P_BATTERY) continue;
        CHECK(inventory(g, id) == (id == P_DRONE ? n * wing_limit(g) : id == M_WOOD ? 32 : 0));
    }
    CHECK(p->shipments + p->shipments_left == (uint64_t)shipment_size(g));
    int moves = 0, charge = 0;
    for (int i = 0; i < plan.count; i++) {
        MiningRun r = plan.runs[i];
        CHECK(audit_ore(g, r, &moves));
        charge += p->wings[r.mark].charge;
    }
    CHECK(!scale || moves >= n);
    CHECK(p->drone_ore + charge == (uint64_t)plan.cells * wing_pack(g));
    CHECK(INITIAL + made == 1 + drop.packs + 1 + moves + plan.cells + left);
    printf("%d packs for cuts, %d for moves, 1 for plan, %d cuts of charge left\n",
           plan.cells, moves, charge);
    printf("%d packs made in %" PRIu64 " Dispatch order%s, 1 pack for Dispatch, %d for drops, %d left\n",
           made, p->shipments, p->shipments == 1 ? "" : "s", drop.packs, left);
    return true;
}

int test_settlement(void) {
    const char *scale = getenv("TIMTECH_SCALE"), *voyage = getenv("TIMTECH_VOYAGE");
    Game *g = calloc(1, sizeof *g);
    if (!g) return 1;
    const char *setting = getenv("TIMTECH_MEGA");
    bool mega = setting && !strcmp(setting, "1");
    bool full = mega || (scale && !strcmp(scale, "1")) || (voyage && !strcmp(voyage, "settlement"));
    bool ok = run(g, full, mega);
    game_free(g);
    free(g);
    return !ok;
}
