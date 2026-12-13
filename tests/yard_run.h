// Run the same continuous industry route with one ship of each class queued.
// Jobs pay for themselves through Dispatch. Compare everything else against
// the original quotes and the finite lots assigned at the end of each tick.
#include "convoy.h"

static bool commission_four(Trip *t) {
    Game *g = t->g;
    Progress *p = &g->s.p;
    YardSupply *y = &p->yard;
    uint64_t start = p->elapsed, cargo = p->cargo_sent, ore = p->drone_ore;
    uint64_t fuel = g->drone_packs, shipping = g->shipping_packs;
    int shipments = t->shipments, fees = t->fees, drones = inventory(g, P_DRONE);
    int requested[ITEM_COUNT] = {0}, lots = 0, load = 0;
    uint64_t harvested[ITEM_COUNT];
    memcpy(harvested, p->harvested, sizeof harvested);
    memcpy(t->expected, p->amount, sizeof t->expected);
    for (int i = 0; i < SHIP_TYPES; i++) {
        Stack bill[4];
        ship_bill(g, i, bill);
        CHECK(ship_rank(g, i) == 1 && convoy_set(g, i, 1), "queue %s", ships[i].name);
        for (int j = 0; j < 4; j++) {
            CHECK(!p->port.cargo[i][j], "old cargo");
            t->expected[bill[j].id] -= bill[j].n;
        }
        load += cargo_size(bill);
        relay_bill(i,bill);
        for (int j = 0; j < 4; j++) t->expected[bill[j].id] -= bill[j].n;
    }
    CHECK(!y->mode && !y->jobs && !y->inputs && !y->groups &&
              convoy_relays(g, DAWN_ALL) && yard_configure(g, YARD_ALL, 2, 128, false) && convoy_start(g), "start queue");
    fflush(stdout);
    do {
        uint64_t groups = y->groups, inputs = y->inputs;
        int inputs_before = y->input_marks, loaded = 0;
        for (int k = 0; k < MAX_MARKS; ++k)
            if (p->wings[k].cargo) loaded |= 1 << k;
        CHECK(dispatch_tick(t), "dispatch ship parts");
        if (groups != y->groups || inputs != y->inputs) {
            int mask = groups != y->groups ? y->ore_marks : y->input_marks;
            CHECK(mask, "unassigned order");
            for (int k = 0; k < MAX_MARKS; ++k) {
                Wing *w = &p->wings[k];
                if (!(mask & (1 << k)) || !w->drones || w->goal != p->wing_lot[k]) continue;
                if (groups == y->groups && (inputs_before & (1 << k)) &&
                    !((loaded & (1 << k)) && !w->cargo && !w->recovered)) continue;
                requested[mined(w->raw)] += w->goal;
                ++lots;
            }
        }
        CHECK(p->elapsed - start < 94000 && inventory(g, P_BATTERY) >= p->reserve_packs,
              "queue stalled, %s, %s, %s, %d packs, %d oil, %d cargo in transit",
              convoy_status(g), g->yard_parts, g->yard_ore, inventory(g, P_BATTERY), inventory(g, M_OIL),
              (int)(p->drone_ore - p->delivered));
    } while (p->convoy.running || p->port.flight || g->s.job_count || y->input_marks || y->ore_marks ||
             p->delivered < p->drone_ore);
    int total = 0;
    for (int i = 1; i < ITEM_COUNT; ++i) {
        int n = (int)(p->harvested[i] - harvested[i]);
        CHECK(n == requested[i], "%s requested %d, harvested %d", name_of(i), requested[i], n);
        t->expected[i] += n;
        total += n;
    }
    int oil = t->expected[M_OIL] - inventory(g, M_OIL);
    int cuts = (int)(g->drone_packs - fuel);
    int freight = t->fees - fees;
    CHECK(oil >= 0 && oil % TENDER_OIL == 0 && g->shipping_packs - shipping == (uint64_t)(freight + 8),
          "fuel and freight");
    t->expected[M_OIL] -= oil;
    t->expected[P_BATTERY] -= cuts + (int)y->groups + 8 + oil / TENDER_OIL;
    CHECK(y->jobs == (uint64_t)(t->shipments - shipments) && y->groups == 8 && p->helios.paid == DAWN_ALL && !y->mode &&
              !convoy_total(g) && inventory(g, P_DRONE) == drones && paid(t),
          "inventory with %d/%d jobs, %d groups, %d relays, %d mode, %d launches, %d/%d drones", (int)y->jobs,
          t->shipments - shipments, (int)y->groups, p->helios.paid, y->mode, convoy_total(g),
          inventory(g, P_DRONE), drones);
    CHECK(p->cargo_sent - cargo == (uint64_t)load && p->drone_ore - ore == (uint64_t)total &&
              convoy_valid(g) && port_valid(g) && wings_valid(g), "shipments");
    for (int i = 0; i < SHIP_TYPES; i++) CHECK(ship_rank(g, i) == 2, "rank two");
    t->wing_cells += total;
    t->wing_packs += cuts;
    printf("Queue at %u: 4 ships and 4 relays in %u ticks, %d cargo, %d ore, %d lots, %d jobs. Packs spent on "
           "dispatch %d, mining %d, freight %d, launch 8, oil flights %d. %d oil and %d packs left.\n",
           g->w.tick, (unsigned)(p->elapsed - start), load, total, lots, (int)y->jobs, (int)y->groups, cuts,
           freight, oil / TENDER_OIL, inventory(g, M_OIL), inventory(g, P_BATTERY));
    return true;
}

static bool queue_to_helios(Trip *t) {
    Game *g = t->g;
    CHECK(staff_workshop(t, 448) && commission_four(t), "start orbital construction");
    Progress *p = &g->s.p;
    int id = kit_target((SiteKit){B_FUSION, 4, 1, true});
    int jobs = t->jobs, shipments = t->shipments;
    CHECK(select_manifest(g, MAN_SITE, id), "review four power kits");
    memcpy(t->expected, p->amount, sizeof t->expected);
    p->manifest_auto = 1;
    p->manifest_moves = 16;
    t->mining = 1;
    CHECK(coordinate(t, MAN_SITE, id) && paid(t), "automatic power kits");
    CHECK(afford(g, machines[B_FUSION].cost, 3, 4) && inventory(g, P_PLATE) >= 8 &&
              inventory(g, M_DEUTERIUM) >= 8, "complete kits");
    printf("Four level-one stellar ring kits at %u, %d additional factory jobs.\n", g->w.tick,
           t->shipments - shipments);
    CHECK(charge_ring(t) && t->jobs == jobs, "install all four without a manual fabrication order");
    return true;
}
