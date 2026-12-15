#include "drones.h"
#include "procure.h"
#include "contracts.h"
#include "dawn.h"
#include "helios.h"
#include <inttypes.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "Mill %s line %d, tick %" PRIu64 ": %s\n", __func__, __LINE__, g->s.p.elapsed, #expr); \
    return false; \
} } while (0)

enum { SEED_DRONES = 24, PACKS = 5, RESERVE = 2, FLEET = 24576, DAWN_FLEET = 49152, RING_FLEET = 98304 };

static bool install(Game *g, int col, int row, int kind) {
    for (int i = 0; i < COUNT(machines[kind].cost); i++) {
        Stack s = machines[kind].cost[i];
        if (s.n) gain(g, s.id, s.n);
    }
    Building *b = place(g, kind, -160 + col * TILE, -272 + row * TILE, 0, false);
    CHECK(b && !b->ghost);
    if (processor(b->kind)) b->recipe = STATION_DISPATCH;
    gain(g, P_PLATE, 12);
    for (int i = 0; i < 3; i++) CHECK(upgrade_machine(g, b));
    return true;
}

// Completed orbital, Crown, ship and Dawn upgrades include historical ore
// credit. They add no inventory, prepaid shipments or charged waypoints.
static bool restored(Game *g) {
    Progress *p = &g->s.p;
    for (int i = 0; i < COUNT(p->orbital); i++) p->orbital[i] = 16;
    p->crown_mask = (1 << BELT_COUNT) - 1;
    for (int i = 0; i < BELT_COUNT; i++) p->belt_ore[i] = crown[i].ore;
    for (int i = 0; i < SHIP_TYPES; i++) {
        p->port.commissioned[i] = 1;
        for (int j = 0; j < 2; j++) p->belt_ore[ships[i].site[j]] += 8192 >> j;
    }
    p->dawn.primed = p->dawn.paid = p->dawn.restored = DAWN_ALL;
    CHECK(crown_valid(g) && port_valid(g) && dawn_valid(g) && dawn_stars(g) == 1);
    CHECK(wing_limit(g) * MAX_MARKS == DAWN_FLEET && shipment_size(g) == 1024);
    return true;
}

static bool prepare(Game *g, bool dawn) {
    game_init(g, 2177, PLANET, false);
    g->silent = true;
    g->focus_rx = g->focus_ry = 48;
    g->w.tick = 5400;
    Progress *p = &g->s.p;
    p->tier = TIERS - 1;
    p->won = true;
    memset(p->tech, 1, sizeof p->tech);
    if (dawn) CHECK(restored(g));
    else p->orbital[0] = 16;
    const int group[] = {B_ASSEMBLER, B_KILN, B_SMELTER, B_PRESS, B_CHIP,
                         B_WIREMILL, B_BOILER, B_CRUSHER, B_WASHER, B_CENTRIFUGE};
    const int extra[] = {B_ELECTROLYZER, B_CHEM, B_REFINERY, B_ARC, B_DEPOT};
    for (int x = 0; x < 22; x++) CHECK(install(g, x, 0, B_SOLAR));
    for (int x = 0; x < 8; x += 2)
        for (int j = 0; j < COUNT(group); j++) CHECK(install(g, x + j % 2, 1 + j / 2, group[j]));
    for (int j = 0; j < COUNT(extra); j++) CHECK(install(g, 8, j + 1, extra[j]));
    CHECK(g->s.used == 67);
    for (int i = 1; i < ITEM_COUNT; i++) CHECK(inventory(g, i) == (i == M_WOOD ? 32 : 0));
    gain(g, P_DRONE, SEED_DRONES);
    gain(g, P_BATTERY, PACKS);
    p->reserve_packs = RESERVE;
    // Stand above the weather on a natural sky island so rain cannot add
    // water to the depletion audit. The fold drive takes one of the five packs.
    CHECK(travel(g, 168, -380) && inventory(g, P_BATTERY) == PACKS - 1);
    return true;
}


// Compare net losses across all edited pages with the extraction counters,
// including coal from seams and water. Read back evicted pages as needed.
static bool depletion(Game *g) {
    int removed[MAT_COUNT] = {0};
    Cell cells[AREA];
    for (int i = 0; i < g->w.buckets; i++) {
        for (Chunk *c = g->w.table[i]; c; c = c->hash_next) {
            if (!c->dirty) continue;
            Chunk original = {.x = c->x, .y = c->y, .c = cells};
            generate(&g->w, &original);
            CHECK(chunk_at(&g->w, c->x, c->y) == c);
            for (int j = 0; j < AREA; j++) {
                removed[mined(cells[j].id)]++;
                removed[mined(c->c[j].id)]--;
            }
        }
    }
    for (int id = 1; id < MAT_COUNT; id++) {
        if (id == M_FRAME) CHECK(removed[id] == -g->s.used * TILE * TILE);
        else CHECK(removed[id] == (int)g->s.p.harvested[id]);
    }
    return !g->w.io_error;
}

typedef struct {
    uint64_t made[ITEM_COUNT], spent[ITEM_COUNT];
} Ledger;

// One Dispatch slot runs per tick, after production. Count the new job once,
// before any step runs. Include intermediate inputs, outputs and byproducts.
static bool record(Game *g, Ledger *l) {
    CHECK(g->s.job_count > 0);
    const Job *j = &g->s.jobs[g->s.job_count - 1];
    CHECK(!j->step && valid_job(g, j));
    for (int i = 0; i < j->count; i++) {
        const Recipe *r = &recipes[j->steps[i].recipe];
        uint64_t n = j->steps[i].batches;
        if (r->out.id == P_DRONE) CHECK(r->machine == B_CHIP && r->out.n == 12);
        for (int a = 0; a < COUNT(r->in); a++) l->spent[r->in[a].id] += n * r->in[a].n;
        l->made[r->out.id] += n * r->out.n;
        l->made[r->by.id] += n * r->by.n;
    }
    return true;
}

static bool run(Game *g, int goal, bool boost) {
    bool dawn = goal >= DAWN_FLEET, ring = goal == RING_FLEET;
    CHECK(prepare(g, dawn));
    Progress *p = &g->s.p;
    if(ring){
        for(int k=0;k<SHIP_TYPES;k++){
            p->port.commissioned[k]=8;
            for(int j=0;j<2;j++)p->belt_ore[ships[k].site[j]]+=254*(8192>>j)+HELIOS_ORE;
        }
        p->helios=(Helios){.paid=DAWN_ALL,.work=HELIOS_WORK,.overdrive=boost};
        CHECK(port_valid(g)&&helios_valid(g)&&wing_limit(g)*MAX_MARKS==goal);
    }
    tick_game(g, 0, 0, false);
    CHECK(!p->drone_ore && !p->shipments && !p->shipments_left);
    CHECK(!start_factory(g, DRONE_FOUNDRY, goal));
    CHECK(p->order_count == 3 && p->orders[0].target == 64 && p->orders[1].target == 320);
    CHECK(p->orders[2].target == goal && p->mine_rules[2].once);
    CHECK(recipes[p->orders[2].recipe].out.n == 12 && recipes[p->orders[2].recipe].out.id == P_DRONE);
    Ledger bill = {0};
    bill.spent[P_BATTERY] = 1; // Travel.
    const Building *dock = &g->s.buildings[g->s.used - 1];
    CHECK(dock->kind == B_DEPOT);
    int peak = 0, deployed = 0, moves = 0, first = 0, thousand = 0;
    int halfway = 0, polls = 0, missing = 0, busy = 0, lowest = PACKS;
    uint64_t start = p->elapsed, load = 0;
    while (p->elapsed - start < (goal >= FLEET ? 90000 : 9000)) {
        uint64_t before = p->shipments;
        // Only the crew on its service turn can change region. A returning
        // crew with cargo may free its pin for another material this tick.
        int slot = (p->elapsed + 1) % MAX_MARKS;
        Mark mark = g->s.marks[slot];
        int left = p->ground_moves[slot];
        bool empty = p->wings[slot].drones && !p->wings[slot].cargo;
        // Quantum Dispatch checks one slot per tick. Count decisions only
        // on the drone order's turn, not while its status remains visible.
        bool polling = dawn && p->dispatch_next == 2 && !p->orders[2].paused;
        tick_game(g, 0, 0, false);
        if (polling) {
            polls++;
            missing += g->order_status[2] == D_MISSING;
            busy += g->order_status[2] == D_BUSY;
        }
        CHECK(!g->w.io_error && g->network_count == 1);
        const Network *net = &g->networks[1];
        CHECK(net->generated == (ring ? 63360 : dawn ? 31680 : 10560) && net->percent == 100);
        peak = max_i(peak, net->demand);
        load += net->demand;
        if (p->shipments != before) CHECK(p->shipments == before + 1 && record(g, &bill));
        if (empty && g->s.marks[slot].x != mark.x) {
            CHECK(g->s.marks[slot].x > mark.x && g->s.marks[slot].y == mark.y);
            CHECK(left > 0 && p->ground_moves[slot] == left - 1);
            moves++;
        }
        int active = 0, cargo = 0, charge = 0;
        for (int i = 0; i < MAX_MARKS; i++) {
            const Wing *w = &p->wings[i];
            active += w->drones;
            cargo += w->cargo;
            charge += w->charge;
        }
        int fleet = inventory(g, P_DRONE) + active;
        deployed = max_i(deployed, active);
        CHECK(fleet == SEED_DRONES + (int)p->made[P_DRONE] && fleet <= goal);
        if (!first && p->made[P_DRONE]) first = (int)(p->elapsed - start);
        if (!thousand && fleet >= 1000) thousand = (int)(p->elapsed - start);
        if (dawn && !halfway && fleet >= FLEET) halfway = (int)(p->elapsed - start);
        for (int j = 0; j < STOCK; j++) cargo += dock->slots[j].n;
        CHECK(p->drone_ore == p->delivered + cargo);
        CHECK(g->drone_packs >= (uint64_t)moves);
        CHECK((g->drone_packs - moves) * wing_pack(g) == p->drone_ore + charge);
        CHECK(p->reserve_packs == RESERVE && inventory(g, P_BATTERY) >= RESERVE);
        lowest = min_i(lowest, inventory(g, P_BATTERY));
        if (ring && getenv("TIMTECH_MILL_TRACE") && (p->elapsed == 300 || p->elapsed%2500 == 0)) {
            fprintf(stderr,"tick %" PRIu64 ", fleet %d, packs %d, active %d, paid bonus %" PRIu64
                ", cuts %" PRIu64 ", fuel %s, drones %s, orders %d/%d/%d\n",
                p->elapsed, fleet, inventory(g,P_BATTERY),active,p->helios.batches,p->drone_ore,
                g->stock_hold[0]?g->stock_hold[0]:"-",g->stock_hold[2]?g->stock_hold[2]:"-",
                g->order_status[0],g->order_status[1],g->order_status[2]);
        }
        if (fleet == goal && !active && !cargo && !g->s.job_count &&
            inventory(g, P_BATTERY) >= 64 && inventory(g, M_SAWDUST) >= 320) break;
    }
    CHECK(first && inventory(g, P_DRONE) == goal && !g->s.job_count && p->drone_ore == p->delivered);
    // A fully stocked crew release pauses its own target. Restocking
    // operational supplies continues independently.
    for (int t = 0; t < 3 && !p->orders[2].paused; t++) tick_dispatch(g);
    CHECK(!p->orders[0].paused && !p->orders[1].paused && p->orders[2].paused);
    CHECK(inventory(g, P_BATTERY) >= 64 && inventory(g, M_SAWDUST) >= 320);
    CHECK(goal < FLEET || (thousand && moves && deployed > SEED_DRONES));
    if (dawn) CHECK(halfway && polls && dawn_valid(g) && crown_valid(g) && port_valid(g));
    CHECK(wings_valid(g) && dispatch_valid(g) && depletion(g));
    CHECK(p->shipments + p->shipments_left == g->shipping_packs * shipment_size(g));
    uint64_t cores = bill.spent[P_BATTERY] - 1;
    CHECK(cores * 5 == 2 * bill.made[P_CORE]);
    uint64_t extra=(p->helios.batches+p->helios.credit)/HELIOS_BATCHES;
    CHECK(helios_valid(g)&&!!extra==boost);
    bill.spent[P_BATTERY] += g->shipping_packs + g->drone_packs + extra;
    if(ring)printf("Overdrive: %" PRIu64 " extra batches paid with %" PRIu64 " packs, %d credits remaining.\n",
                   p->helios.batches,extra,p->helios.credit);
    uint64_t mined_total = 0;
    for (int id = 1; id < ITEM_COUNT; id++) {
        int initial = id == M_WOOD ? 32 : id == P_DRONE ? SEED_DRONES : id == P_BATTERY ? PACKS : 0;
        CHECK(p->made[id] == bill.made[id]);
        CHECK(initial + p->harvested[id] + bill.made[id] == inventory(g, id) + bill.spent[id]);
        mined_total += p->harvested[id];
    }
    CHECK(mined_total == p->drone_ore && mined_total > 0);
    printf("Mill: %d to %d drones in %" PRIu64 " ticks, first batch at %d, peak deployed %d.\n",
           SEED_DRONES, goal, p->elapsed - start, first, deployed);
    if (thousand) printf("Reached 1,000 at tick %d.\n", thousand);
    if (dawn) printf("Reached 24,576 at tick %d. Minimum %d packs. %d drone polls, %d missing inputs, %d busy.\n",
                     halfway, lowest, polls, missing, busy);
    printf("%" PRIu64 " cells delivered, %" PRIu64 " jobs, %d W peak, %" PRIu64 " watt-ticks.\n",
           p->delivered, p->shipments, peak, load);
    printf("Packs: %" PRIu64 " made, 1 travel, %" PRIu64 " drilling, %d moves, %" PRIu64
           " shipping, %" PRIu64 " for cores, %d left.\n", p->made[P_BATTERY],
           g->drone_packs - moves, moves, g->shipping_packs, cores, inventory(g, P_BATTERY));
    return true;
}

int test_mill(void) {
    Game *g = calloc(1, sizeof *g);
    const char *mega = getenv("TIMTECH_MEGAMILL");
    int goal = getenv("TIMTECH_SCALE") ? FLEET : 384;
    if (mega && !strcmp(mega, "1")) goal = DAWN_FLEET;
    const char *ring = getenv("TIMTECH_HELIOS");
    bool boost = ring && !strcmp(ring, "boost");
    if (boost || (ring&&!strcmp(ring,"1"))) goal = RING_FLEET;
    bool ok = g && run(g, goal, boost);
    if (g) game_free(g);
    free(g);
    return !ok;
}
