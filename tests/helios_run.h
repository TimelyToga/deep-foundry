// This route continues the paid industry pilot without changing the seed or supplies.
#include "service.h"
#include "helios.h"
#include "mining_plan.h"
static bool refit(Trip *t, Building *b, int level) {
    Game *g = t->g;
    CHECK(b && near(g, b->x + 8, b->y + 8), "reach the upgrade");
    while (b->level < level) {
        Stack parts = {P_PLATE, 2 * (b->level + 1)};
        CHECK(craft(t, P_PLATE, parts.n), "upgrade plates");
        invoice(t, &parts, 1, 1);
        CHECK(upgrade_machine(g, b) && paid(t), "paid machine upgrade");
    }
    return true;
}

static bool orbital_crew(Trip *t, int k, bool relay) {
    Game *g = t->g;
    Progress *p = &g->s.p;
    MiningPlan m;
    project_plan(g, k, 2, 128, 1, false, relay, &m);
    CHECK(!m.blocked && m.count == 2 && !m.shortfall[0] && !m.shortfall[1], "pair of crews: %s",
          m.blocked ? m.blocked : "incomplete quote");
    int before = inventory(g, P_DRONE), amount = m.scheduled[0] + m.scheduled[1];
    uint64_t spent = g->drone_packs, start = p->elapsed, cuts = p->drone_ore;
    Stack fare = {P_BATTERY, 1};
    invoice(t, &fare, 1, 1);
    for (int j = 0; j < 2; j++)
        t->expected[asteroids[ships[k].site[j]].ore] += m.scheduled[j];
    uint64_t verified[2] = {p->belt_ore[ships[k].site[0]], p->belt_ore[ships[k].site[1]]};
    CHECK(!send_mining_plan(g, &m) && before - inventory(g, P_DRONE) == m.assigned, "pay fleet");
    int minpower = 100;
    while (inventory(g, P_DRONE) < before || p->delivered < p->drone_ore) {
        wait_ticks(t, 1);
        CHECK(p->elapsed - start < 30000, "mining stalled at %llu cuts with %d packs, %d deployed",
              (unsigned long long)(p->drone_ore - cuts), inventory(g, P_BATTERY),
              before - inventory(g, P_DRONE));
        for (int j = 0; j < 2; j++) {
            int l = m.runs[j].mark;
            if (!p->wings[l].drones)
                continue;
            int d = wing_depot(g, l);
            CHECK(d >= 0, "depot disconnected");
            minpower = min_i(minpower, g->s.buildings[d].fraction);
            CHECK(g->wing_status[l] != W_FUEL, "pack shortage");
        }
    }
    for (int j = 0; j < 2; j++)
        CHECK(p->belt_ore[ships[k].site[j]] == verified[j] + m.scheduled[j], "verified asteroid mining");
    int oil = t->expected[M_OIL] - inventory(g, M_OIL);
    CHECK(oil >= 0 && oil % TENDER_OIL == 0, "whole fuel deliveries");
    t->expected[M_OIL] -= oil;
    t->expected[P_BATTERY] -= oil / TENDER_OIL;
    int fuel = (int)(g->drone_packs - spent);
    t->expected[P_BATTERY] -= fuel;
    CHECK(paid(t) && p->drone_ore == cuts + amount && wings_valid(g), "crew accounting");
    t->wing_cells += amount;
    t->wing_packs += fuel;
    t->assignments++;
    printf("%s %s: %d cells, %d drones, %d mining packs, %d fuel deliveries, %d%% minimum power, %d ticks, "
           "%d packs left.\n",
           ships[k].name, relay ? "ring" : "hull", amount, m.assigned, 1 + fuel, oil / TENDER_OIL, minpower,
           (int)(p->elapsed - start), inventory(g, P_BATTERY));
    fflush(stdout);
    return true;
}

static bool class_two(Trip *t, int k) {
    Game *g = t->g;
    Progress *p = &g->s.p;
    Stack bill[4];
    ship_bill(g, k, bill);
    CHECK(ship_rank(g, k) == 1 && prepare(t, MAN_SHIP, k, bill + 2, 2) && orbital_crew(t, k, false),
          "ship parts and ore");
    invoice(t, bill, 4, 1);
    uint64_t loaded = p->cargo_sent, start = p->elapsed;
    CHECK(ship_start(g, k), "start second ship");
    while (p->port.active) {
        CHECK(p->elapsed - start < 9000, "Starport stalled");
        wait_ticks(t, 1);
    }
    CHECK(paid(t) && p->cargo_sent == loaded + cargo_size(bill) && ship_launch(g, k), "launch rank 2");
    wait_ticks(t, LAUNCH_TICKS);
    CHECK(port_valid(g) && ship_rank(g, k) == 2, "commission second ship");
    printf("%s on station at %u. Port, assembly and flight %u ticks, %d heavy water left in base.\n",
           ships[k].name, g->w.tick, (unsigned)(p->elapsed - start),
           stock_count(first_machine(g, B_FUSION), M_DEUTERIUM));
    relay_bill(k, bill);
    CHECK(prepare(t, MAN_HELIOS, k, bill + 2, 2) && orbital_crew(t, k, true), "relay parts and ore");
    invoice(t, bill, 4, 1);
    CHECK(install_relay(g, k) && paid(t) && helios_valid(g), "register relay");
    printf("Relay installed for %s. %d oil left.\n", lands[k].name, inventory(g, M_OIL));
    return true;
}

static bool charge_ring(Trip *t) {
    Game *g = t->g;
    Progress *p = &g->s.p;
    CHECK(supply(t, machines[B_FUSION].cost, 3, 4) && craft(t, P_PLATE, 8) && craft(t, M_DEUTERIUM, 8),
          "four power kits");
    int cores[4];
    for (int k = 0; k < 4; k++) {
        Point q = land_site(g->w.seed, k, 0);
        wait_ticks(t, p->transport_cooldown);
        Stack fare = {P_BATTERY, !p->fold_charge};
        invoice(t, &fare, 1, 1);
        CHECK(dawn_return(g, k, 0) && paid(t), "landing on %s", lands[k].name);
        int x = (int)q.x - 4 * TILE, y = (int)q.y - TILE;
        CHECK(construct(t, B_FUSION, x, y), "local fusion");
        Building *ring = building_at(g, x, y);
        CHECK(refit(t, ring, 1) && load_fuel(t, ring, M_DEUTERIUM, 2), "bring reactor online");
        cores[k] = (int)(ring - g->s.buildings);
        wait_ticks(t, 1);
        int dock = helios_depot(g, k);
        CHECK(dock >= 0 && ring->network == g->s.buildings[dock].network, "station grid");
        printf("%s ready at %u, rated %d, energy %d, %d packs left.\n", lands[k].name, g->w.tick,
               g->networks[ring->network].rated, ring_energy(ring), inventory(g, P_BATTERY));
    }
    CHECK(!helios_start(g), "start Helios");
    for (int j = 0; j < HELIOS_WORK / 100; j++) {
        CHECK(p->helios.running && p->helios.work == j * 100, "stalled ring %d", p->helios.work);
        wait_ticks(t, 1);
        for (int k = 0; k < 4; k++) {
            Building *ring = &g->s.buildings[cores[k]];
            Network n = g->networks[ring->network];
            CHECK(n.percent == 100 && n.demand == n.generated && n.demand >= HELIOS_WATTS, "power draw %d",
                  n.generated);
        }
    }
    CHECK(helios_on(g) && helios_valid(g) && p->elapsed == g->w.tick && p->elapsed == (uint64_t)t->ticks &&
              p->delivered == p->drone_ore && p->delivered == (uint64_t)t->wing_cells && port_valid(g) &&
              wings_valid(g) && !g->w.io_error && !g->s.job_count && !p->manifest_auto && g->s.bot.hp > 0,
          "ring completion");
    CHECK(dawn_valid(g) && !p->helios.running && ship_serial(g) == 8 && p->helios.paid == DAWN_ALL &&
              p->shipments == (uint64_t)t->shipments,
          "final ship and supply accounting");
    printf("Helios at %u ticks (%.2f min), %llu ore, %d drones, %d packs, %d manual orders, %.1f HP.\n",
           g->w.tick, g->w.tick / 1800., (unsigned long long)p->delivered, inventory(g, P_DRONE),
           inventory(g, P_BATTERY), t->jobs, g->s.bot.hp);
    return true;
}

static bool staff_workshop(Trip *t, int oil) {
    Game *g = t->g;
    CHECK(!g->s.p.sandbox && !g->w.creative && dawn_stars(g) == 1 && g->s.p.helios.paid == 0, "second sun");
    wait_ticks(t, 1 + g->s.p.transport_cooldown);
    CHECK(travel(g, 38, 0), "return home");
    wait_ticks(t, 3);
    Building *core = first_machine(g, B_FUSION);
    CHECK(core && load_fuel(t, core, M_DEUTERIUM, 32) && refit(t, core, 2), "workshop power");
    CHECK(construct(t, B_ELEVATOR, -16, -576) && refit(t, first_machine(g, B_ELEVATOR), 2), "lift");
    CHECK(craft(t, P_BATTERY, 100) && craft(t, P_DRONE, 264) && craft(t, P_BATTERY, 120), "fleet");
    printf("Workshop tick %u, %d drones, %d packs, %d heavy water, %d W lift capacity, HP %.1f, %d manual "
           "orders.\n",
           g->w.tick, inventory(g, P_DRONE), inventory(g, P_BATTERY), stock_count(core, M_DEUTERIUM),
           g->lift_watts, g->s.bot.hp, t->jobs);
    CHECK(craft(t, M_OIL, oil), "oil");
    FuelFleet f;
    fuel_fleet(g, FUEL_BELT, &f);
    Stack price = {P_DRONE, f.manual};
    invoice(t, &price, 1, 1);
    CHECK(f.manual == 8 && !order_fuel_fleet(g, &f, FLEET_FIT) && paid(t), "fit fleet %d", f.manual);
    return true;
}

static bool raise_helios(Trip *t) {
    Game *g = t->g;
    CHECK(staff_workshop(t, 384), "staff workshop");
    int order[] = {FORGE, CARRIER, PROSPECTOR, SAILSHIP};
    for (int i = 0; i < 4; i++)
        CHECK(class_two(t, order[i]), "build ship and relay %d", i);
    return charge_ring(t);
}
