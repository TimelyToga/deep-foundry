#include "settlement_start.h"
#include "contracts.h"

// The old entry point still offers the full fleet. Automatic allocations
// cover both ores even if the secondary ore needs just one cut.
static bool controls(Game *g) {
    Stack bill[4];
    MiningPlan q;
    CHECK(prepare(g, MAX_MARKS, 7, true, bill));
    Progress *p = &g->s.p;
    int limit = wing_limit(g);
    mining_plan(g, FORGE, MAX_MARKS, limit, 1, &q);
    CHECK(!q.blocked && !q.guard && !q.refinery_target && q.count == MAX_MARKS);
    CHECK(q.crews_for[0] == 8 && q.crews_for[1] == 4 && q.min_ticks > 0);
    CHECK(q.scheduled[0] == bill[0].n && q.scheduled[1] == bill[1].n);
    fleet_plan(g, FORGE, MAX_MARKS, limit, 1, true, &q);
    CHECK(q.blocked && !q.count); // A pack order alone cannot mine its inputs.
    CHECK(!start_factory(g, PACK_REFINERY, TARGET));
    p->port.cargo[FORGE][1] = bill[1].n - 1;
    fleet_plan(g, FORGE, MAX_MARKS, limit, 1, true, &q);
    CHECK(!q.blocked && q.crews_for[1] == 1 && q.scheduled[1] == 1);
    p->port.cargo[FORGE][1] = 0;

    // A private pin cannot stand in for a usable Guide slot.
    for (int k = 0; k < MAX_MARKS - 1; k++) {
        g->s.marks[k] = (Mark){32 * k, 100, true};
        p->mark_radius[k] = 32;
    }
    fleet_plan(g, FORGE, MAX_MARKS, limit, 1, true, &q);
    CHECK(q.blocked && !q.count);
    memset(g->s.marks, 0, sizeof g->s.marks);
    memset(p->mark_radius, 0, sizeof p->mark_radius);
    int fleet = inventory(g, P_DRONE);
    p->amount[P_DRONE] = 2;
    fleet_plan(g, FORGE, MAX_MARKS, limit, 1, true, &q);
    CHECK(!q.blocked && q.count == 1 && q.assigned == 1 && q.spare_drones == 1);
    p->amount[P_DRONE] = 1;
    fleet_plan(g, FORGE, MAX_MARKS, limit, 1, true, &q);
    CHECK(q.blocked && !q.assigned);
    p->amount[P_DRONE] = fleet;
    fleet_plan(g, FORGE, 1, 32, 1, true, &q);
    CHECK(!q.blocked && q.count == 1 && q.guide_mark >= 0);
    int start = inventory(g, P_BATTERY);
    int i = q.runs[0].mark, bit = 1 << i;
    g->s.marks[q.guide_mark] = (Mark){12, 34, true};
    CHECK(send_mining_plan(g, &q));
    g->s.marks[q.guide_mark] = (Mark){0};
    p->orders[0].paused = 1;
    CHECK(send_mining_plan(g, &q));
    p->orders[0].paused = 0;
    p->amount[P_BATTERY] = RESERVE + 3;
    CHECK(send_mining_plan(g, &q));
    CHECK(inventory(g, P_BATTERY) == RESERVE + 3);
    p->amount[P_BATTERY] = start;
    CHECK(!p->refinery_guard && inventory(g, P_BATTERY) == start && inventory(g, P_DRONE) == fleet);
    CHECK(!send_mining_plan(g, &q) && p->refinery_guard == bit && wings_valid(g));
    CHECK(!wing_recall(g, i) && !p->refinery_guard && inventory(g, P_DRONE) == fleet);
    fleet_plan(g, FORGE, 1, 32, 1, true, &q);
    CHECK(!send_mining_plan(g, &q) && p->refinery_guard == bit);
    CHECK(checkpoint(g) && p->refinery_guard == bit);

    // Pause the supplier and test real power loss separately from fuel
    // holds. There is no fee for either waiting or resuming.
    p->orders[0].paused = 1;
    g->s.buildings[1].disabled = true;
    g->power_dirty = true;
    for (int t = 0; t < 48; t++) CHECK(advance(g));
    CHECK(g->wing_status[i] == W_POWER && !p->drone_ore);
    g->s.buildings[1].disabled = false;
    g->power_dirty = true;
    p->reserve_packs = inventory(g, P_BATTERY) - REFINERY_PACKS;
    for (int t = 0; t < 48; t++) tick_game(g, 0, 0, false);
    CHECK(g->wing_status[i] == W_FUEL && !p->drone_ore && inventory(g, P_BATTERY) == start - 2);
    p->reserve_packs = RESERVE;
    Wing *w = &p->wings[i];
    for (int t = 0; t < 240 && !w->recovered; t++) CHECK(advance(g));
    CHECK(w->charge && w->recovered && !w->cargo && inventory(g, P_BATTERY) == start - 3);

    // Simulate exhaustion with a paid partial charge. Moving the pin
    // still requires a fresh pack above the refinery floor.
    int r = wing_radius(g, i);
    w->scanned = 4 * r * r;
    Mark before = g->s.marks[i];
    p->reserve_packs = inventory(g, P_BATTERY) - REFINERY_PACKS;
    for (int t = 0; t < 48; t++) tick_game(g, 0, 0, false);
    CHECK(g->wing_status[i] == W_FUEL && g->s.marks[i].x == before.x && inventory(g, P_BATTERY) == start - 3);
    p->reserve_packs = RESERVE;
    for (int t = 0; t < 96 && g->s.marks[i].x == before.x; t++) CHECK(advance(g));
    CHECK(g->s.marks[i].x != before.x && inventory(g, P_BATTERY) == start - 4);
    CHECK(wing_assign(g, i, w->raw, 0, 0) && p->refinery_guard == bit);
    CHECK(!wing_assign(g, i, w->raw, 32, 0) && !p->refinery_guard);
    CHECK(!wing_recall(g, i) && inventory(g, P_DRONE) == fleet && wings_valid(g));
    p->refinery_guard = bit;
    CHECK(!wings_valid(g));
    return true;
}

static bool refinery(Game *g) {
    const int kinds[] = {B_KILN, B_SMELTER, B_WIREMILL, B_PRESS, B_BOILER, B_SOLAR, B_SOLAR};
    for (int i = 0; i < COUNT(kinds); i++) CHECK(install(g, 3 + i, kinds[i], 3));
    Progress *p = &g->s.p;
    const Recipe *recipe = &recipes[p->orders[0].recipe];
    for (int j = 0; j < COUNT(recipe->in); j++) if (recipe->in[j].id) p->amount[recipe->in[j].id] = 0;
    CHECK(!start_factory(g, PACK_REFINERY, TARGET));
    return true;
}

// No prepaid shipping, no charged pin, only one spare drone. An uncharged
// fleet must not claim the packs when the supplier checks its own budget.
static bool restart(Game *g) {
    Stack bill[4];
    MiningPlan q;
    CHECK(prepare(g, MAX_MARKS, 7, true, bill) && refinery(g));
    Progress *p = &g->s.p;
    p->amount[P_DRONE] = 2;
    p->amount[P_BATTERY] = RESERVE + 4;
    p->shipments_left = 0;
    fleet_plan(g, FORGE, 1, 1, 1, true, &q);
    CHECK(!q.blocked && !send_mining_plan(g, &q));
    p->amount[P_BATTERY]--; // Simulate unrelated use after the order.
    CHECK(automation_stock(g, P_BATTERY) == REFINERY_PACKS && inventory(g, P_DRONE) == 1);
    uint64_t made = p->made[P_BATTERY], shipping = g->shipping_packs;
    bool held = false;
    int i = q.runs[0].mark;
    for (int t = 0; t < 6000 && !p->wings[i].recovered; t++) {
        CHECK(advance(g));
        if (g->wing_status[i] == W_FUEL) held = true;
    }
    CHECK(held && p->wings[i].recovered && p->made[P_BATTERY] > made && g->shipping_packs == shipping + 1);
    return true;
}

// The settlement supplies the initial packs and paid solar outposts.
// Remove all remaining pack ingredients before enabling the refinery.
static bool forge(Game *g) {
    Stack bill[4];
    DropPlan drop;
    MiningPlan q;
    CHECK(prepare(g, MAX_MARKS, 7, true, bill) && deploy(g, MAX_MARKS, &drop) && refinery(g));
    Progress *p = &g->s.p;
    int start = inventory(g, P_BATTERY), fleet = inventory(g, P_DRONE);
    CHECK(start == 38 && fleet == 49152 && !p->drone_ore);
    uint64_t made = p->made[P_BATTERY], shipping = g->shipping_packs, drilling = g->drone_packs;
    fleet_plan(g, FORGE, MAX_MARKS, wing_limit(g), 1, true, &q);
    CHECK(!q.blocked && q.count == 11 && q.spare_drones == 4096 && q.guide_mark >= 0);
    CHECK(q.crews_for[0] == 6 && q.crews_for[1] == 5 && !q.shortfall[0] && !q.shortfall[1]);
    CHECK(!send_mining_plan(g, &q) && inventory(g, P_BATTERY) == start - 1);
    CHECK(p->refinery_guard == ((1 << MAX_MARKS) - 1) - (1 << q.guide_mark));
    int low = start, held = 0, ticks = 0;
    bool inputs = false;
    for (; ticks < 12000; ticks++) {
        CHECK(advance(g));
        int drones = inventory(g, P_DRONE);
        bool waiting = false;
        for (int k = 0; k < MAX_MARKS; k++) {
            drones += p->wings[k].drones;
            if ((p->refinery_guard & (1 << k)) && g->wing_status[k] == W_FUEL) waiting = true;
        }
        CHECK(drones == fleet);
        held += waiting;
        inputs |= p->wings[q.guide_mark].drones > 0 && ground_region(g, q.guide_mark);
        low = min_i(low, inventory(g, P_BATTERY));
        if (!p->refinery_guard && !g->s.job_count && inventory(g, P_DRONE) == fleet &&
            inventory(g, P_BATTERY) >= TARGET && p->delivered == p->drone_ore) break;
    }
    CHECK(ticks < 12000 && inputs && held && low >= RESERVE && wings_valid(g));
    uint64_t ore = 0, ground = 0;
    for (int j = 0; j < 2; j++) {
        CHECK(inventory(g, bill[j].id) == bill[j].n && !ship_unproven(g, FORGE, j));
        CHECK(p->harvested[bill[j].id] == (uint64_t)bill[j].n);
        ore += bill[j].n;
    }
    const Id raw[] = {M_LI_ORE, M_AU_ORE, M_AG_ORE, M_CU_ORE, M_WOOD, M_WATER, M_RESIN_WOOD, M_COAL};
    for (int j = 0; j < COUNT(raw); j++) ground += p->harvested[raw[j]];
    CHECK(ground && p->drone_ore == ore + ground);
    made = p->made[P_BATTERY] - made;
    shipping = g->shipping_packs - shipping;
    drilling = g->drone_packs - drilling;
    CHECK(made > 0 && drilling > (uint64_t)q.cells);
    CHECK(start + made == 1 + drilling + shipping + inventory(g, P_BATTERY));
    printf("Guarded Forge in %d ticks, %d held. %" PRIu64 " belt + %" PRIu64 " inputs. "
           "%d packs at launch, %" PRIu64 " made, 1 dispatch, %" PRIu64 " mining and moves, "
           "%" PRIu64 " shipping, %d left, %d low.\n", ticks + 1, held, ore, ground,
           start, made, drilling, shipping, inventory(g, P_BATTERY), low);
    return true;
}

int test_fuel_guard(void) {
    Game *g = calloc(1, sizeof *g);
    if (!g) return 1;
    bool ok = controls(g);
    game_free(g);
    if (ok) {
        ok = restart(g);
        game_free(g);
    }
    if (ok) {
        ok = forge(g);
        game_free(g);
    }
    free(g);
    return !ok;
}
