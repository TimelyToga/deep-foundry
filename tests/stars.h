// Continuation of the bench journey in the same live world.
static int cargo_size(const Stack bill[4]) { return bill[0].n + bill[1].n + bill[2].n + bill[3].n; }

static bool build_ship(Trip *t, int k) {
    Game *g = t->g;
    Progress *p = &g->s.p;
    Starport *port = &p->port;
    Stack bill[4];
    ship_bill(g, k, bill);
    uint32_t start = g->w.tick;
    CHECK(!dawn_open(g, k) && !ship_rank(g, k) && port_valid(g), "ship already commissioned");
    CHECK(prepare(t, MAN_SHIP, k, bill + 2, 2), "ship parts");
    uint32_t ready = g->w.tick;
    // Match the two ore buttons in the port. Parts production can already
    // have earned some of the required cuts, even if it used up the ore.
    int cells = 0;
    for (int j = 0; j < 2; ++j) {
        int site = ships[k].site[j], mark = belt_mark(g, site, true);
        Id ore = bill[j].id;
        int amount = max_i(ship_unproven(g, k, j), bill[j].n - inventory(g, ore));
        uint64_t cuts = p->belt_ore[site];
        cells += amount;
        CHECK(mark >= 0 && amount > 0, "mining pin and outstanding quota");
        CHECK(extract(t, mark, ore, CREW, inventory(g, ore) + amount, NULL) &&
                  p->belt_ore[site] == cuts + amount && !ship_unproven(g, k, j),
              "certifying %s", name_of(ore));
    }
    uint32_t mined_at = g->w.tick;
    uint64_t cargo = p->cargo_sent;
    invoice(t, bill, 4, 1);
    CHECK(afford(g, bill, 4, 1) && ship_start(g, k), "start loading");
    // Add hundredths of watt-ticks after each grid applies its power limit.
    // Freight takes 3,200 per item. Assembly starts on the next tick.
    int64_t energy = 0;
    int freight_ticks = 0;
    while (port->active) {
        bool loading = !ship_loaded(g, k);
        CHECK(g->w.tick - mined_at < 5400, "stalled port");
        wait_ticks(t, 1);
        int power = 0;
        for (int i = 1; i <= g->network_count; ++i) {
            Network net = g->networks[i];
            CHECK(net.port <= net.demand, "missing port demand");
            power += net.port * net.percent;
        }
        CHECK(power >= 0 && power <= 100 * ship_watts(g, k), "invalid shipyard power");
        energy += power;
        if (loading) {
            ++freight_ticks;
            int moved = 0;
            for (int j = 0; j < 4; ++j) {
                int n = port->cargo[k][j];
                moved += n;
                CHECK(inventory(g, bill[j].id) + n == t->expected[bill[j].id] + bill[j].n, "freight");
            }
            CHECK(p->cargo_sent == cargo + moved && energy == moved * 3200 + port->freight[k],
                  "freight energy");
            if (ship_loaded(g, k)) energy = 0;
        } else
            CHECK(port->work[k] == (energy < ship_energy(g, k) ? energy : ship_energy(g, k)),
                  "assembly energy");
    }
    CHECK(paid(t) && p->cargo_sent == cargo + cargo_size(bill) && port_valid(g) &&
              port->work[k] == ship_energy(g, k) && ship_launch(g, k),
          "launch");
    wait_ticks(t, LAUNCH_TICKS - 1);
    CHECK(!dawn_open(g, k) && port->flight == k + 1 && port->launch_left == 1, "early arrival");
    wait_ticks(t, 1);
    CHECK(port_valid(g) && !port->flight && ship_rank(g, k) == 1 && dawn_open(g, k) && paid(t), "arrival");
    printf("%s at %u ticks, %u parts, %u mining, %d loading, %u assembly, %d flight, %d items, "
           "%d ore cut by hand-picked crews, %d packs left.\n",
           ships[k].name, g->w.tick, ready - start, mined_at - ready, freight_ticks,
           g->w.tick - mined_at - freight_ticks - LAUNCH_TICKS, LAUNCH_TICKS, cargo_size(bill), cells,
           inventory(g, P_BATTERY));
    fflush(stdout);
    return true;
}

static bool tend_habitat(Trip *t, int k, Point q) {
    Game *g = t->g;
    Dawn *d = &g->s.p.dawn;
    int bit = 1 << k;
    CHECK(dawn_near(g, k) && !(d->primed & bit) && !nursery_sample(g, k, q, NULL), "untouched chamber");
    for (int j = 0; j < NURSERY_FEEDS; ++j) {
        Stack feed = nurseries[k].feed[j];
        if (!feed.id) break;
        invoice(t, &feed, 1, 1);
        const char *why = dawn_feed(g, k, j);
        CHECK(!why && paid(t), "feeding %s: %s", name_of(feed.id), why ? why : "payment failed");
        wait_ticks(t, 60);
    }
    for (int i = 0; i < 900 && !(d->primed & bit); ++i)
        wait_ticks(t, 1);
    int counts[NURSERY_TARGETS];
    bool sample = nursery_sample(g, k, q, counts);
    CHECK((d->primed & bit) && sample && !dawn_start(g, k), "sample counts %d and %d", counts[0], counts[1]);
    printf("%s sample", nurseries[k].name);
    for (int i = 0; i < NURSERY_TARGETS && nurseries[k].target[i].id; ++i)
        printf(" %d %s", counts[i], name_of(nurseries[k].target[i].id));
    puts(".");
    return true;
}

// The workshop burned through steam and oil on the way to orbit.
// Subtract the stellar ring's actual contribution to isolate its six arrays.
static int ring_energy(Building *ring) {
    return ring->fuel + 3000 * machines[B_FUSION].watts * stock_count(ring, M_DEUTERIUM);
}

static bool restore_world(Trip *t, int k) {
    Game *g = t->g;
    Progress *p = &g->s.p;
    Dawn *d = &p->dawn;
    Stack bill[4];
    dawn_bill(g, k, bill);
    Point q = land_site(g->w.seed, k, d->system);
    uint32_t start = g->w.tick;
    CHECK(!d->cuts[k] && !dawn_reward(g, k) && !dawn_stars(g), "unused world");
    Stack kit[10];
    memcpy(kit, machines[B_DEPOT].cost, 3 * sizeof(Stack));
    memcpy(kit + 3, machines[B_GENERATOR].cost, 3 * sizeof(Stack));
    kit[6] = (Stack){P_PLATE, 12};
    kit[7] = (Stack){M_OIL, CARGO_FUEL};
    kit[8] = (Stack){P_DRONE, CREW};
    kit[9] = (Stack){P_BATTERY, 4};
    CHECK(prepare(t, MAN_DAWN, k, bill + 1, 3) && supply(t, kit, COUNT(kit), 1) &&
              prepare(t, MAN_HABITAT, k, nurseries[k].feed, NURSERY_FEEDS),
          "colony supplies");
    wait_ticks(t, p->transport_cooldown);
    int charge = p->fold_charge;
    Stack fare = {P_BATTERY, !charge};
    invoice(t, &fare, 1, 1);
    CHECK(dawn_land(g, k) && paid(t) && g->s.bot.x == q.x && g->s.bot.y == q.y &&
              p->fold_charge == (charge ? charge : 2 * (1 + dawn_reward(g, VIRIDIA))) - 1 &&
              p->transport_cooldown == (dawn_reward(g, VIRIDIA) ? 30 : 60),
          "landing");
    uint32_t arrived = g->w.tick;
    CHECK(tend_habitat(t, k, q), "habitat experiment");
    uint32_t primed = g->w.tick;
    CHECK(construct(t, B_DEPOT, q.x - 2 * TILE, q.y - TILE) &&
              construct(t, B_GENERATOR, q.x - 3 * TILE, q.y - TILE),
          "local buildings");
    Building *source = building_at(g, q.x - 3 * TILE, q.y - TILE);
    CHECK(source && source->kind == B_GENERATOR && near(g, source->x + 8, source->y + 8), "generator");
    for (int level = 1; level <= 3; ++level) {
        Stack cost = {P_PLATE, 2 * level};
        invoice(t, &cost, 1, 1);
        CHECK(upgrade_machine(g, source) && paid(t), "power upgrade");
    }
    CHECK(load_fuel(t, source, M_OIL, CARGO_FUEL), "load generator");
    wait_ticks(t, 1);
    int dock = dawn_depot(g, k);
    Id ore = bill[0].id;
    int slot = guide_mine(g, q, ore, true);
    CHECK(dock >= 0 && slot >= 0 && wing_depot(g, slot) == dock, "local depot");
    Building *b = &g->s.buildings[dock];
    int load = watts_used(b), unit = 300 * machines[B_GENERATOR].watts;
    CHECK(b->network && b->network == source->network && b->fraction == 100, "local power");
    uint32_t ready = g->w.tick;
    int energy = CARGO_FUEL * unit - load;
    CHECK(extract(t, slot, ore, CREW, inventory(g, ore) + bill[0].n, &energy) &&
              d->cuts[k] == (uint64_t)bill[0].n,
          "local ore");
    uint32_t mined_at = g->w.tick;
    int duration = 30 * dawn_seconds(g, k);
    if (t->program && k == PYRA) {
        // Observe the solar increase on two consecutive night ticks.
        while (sky_daylight(g->w.tick + duration) || sky_daylight(g->w.tick + duration + 1)) {
            CHECK(g->w.tick - mined_at < 10800, "waiting for night");
            wait_ticks(t, 1);
            energy -= load;
        }
        printf("Waiting to finish Pyra at night took %u ticks.\n", g->w.tick - mined_at);
    }
    CHECK(energy == source->fuel + unit * stock_count(source, M_OIL), "mining energy");
    invoice(t, bill, 4, 1);
    uint64_t cargo = p->cargo_sent + cargo_size(bill);
    CHECK(dawn_start(g, k) && paid(t) && p->cargo_sent == cargo && !d->cuts[k] && g->dawn_depot == dock,
          "restoration");
    load += dawn_watts(g, k);
    Building *ring = first_machine(g, B_FUSION);
    CHECK(ring && ring->network != b->network, "separate workshop");
    int fuel_before = 0;
    for (int i = 0; i < duration; ++i) {
        if (i == duration - 1) fuel_before = ring_energy(ring);
        CHECK(d->active == k + 1 && d->left[k] == (duration - i) * 100 && !dawn_reward(g, k), "progress");
        wait_ticks(t, 1);
        Network net = g->networks[b->network];
        energy -= load;
        CHECK(net.generated == load && net.demand == load && net.percent == 100 &&
                  energy == source->fuel + unit * stock_count(source, M_OIL),
              "restoration power");
    }
    CHECK(!d->active && dawn_restored(g, k, 0) && dawn_reward(g, k) && dawn_valid(g) && paid(t) &&
              p->dives == t->recalls + BELT_COUNT + k + 1 && g->s.bot.hp > 0 && !g->w.io_error,
          "restoration");
    printf("%s at %u ticks, %u supplies, %u habitat, %u setup, %u mining, %d restoration at %d W, "
           "%d oil opened, %d items, %d packs left.\n",
           lands[k].name, g->w.tick, arrived - start, primed - arrived, ready - primed, mined_at - ready,
           duration, load, CARGO_FUEL - stock_count(source, M_OIL), cargo_size(bill),
           inventory(g, P_BATTERY));
    if (k == PYRA) {
        // The project finishes after power allocation. Check the change
        // on the next tick while the heliostat is the only source of light.
        int fuel = ring_energy(ring);
        int before = g->networks[ring->network].generated - (fuel_before - fuel);
        CHECK(!sky_daylight(g->w.tick) && dawn_stars(g) == 1, "second sun at night");
        wait_ticks(t, 1);
        int after = g->networks[ring->network].generated - (fuel - ring_energy(ring));
        CHECK(!sky_daylight(g->w.tick) && before > 0 && after * 2 == before * 3,
              "night solar output %d W to %d W", before, after);
        printf("Night solar output rose from %d W to %d W one tick later.\n", before, after);
    }
    fflush(stdout);
    return true;
}

static bool second_sun(Trip *t) {
    Game *g = t->g;
    CHECK(port_open(g) && !ship_serial(g) && !dawn_stars(g), "fresh port");
    Progress *p = &g->s.p;
    uint64_t cargo = p->cargo_sent;
    int packs = t->wing_packs, cells = t->wing_cells, cap = wing_limit(g);
    // Start with the forge to speed up the workshop for all later bills.
    const int order[] = {FORGE, CARRIER, PROSPECTOR, SAILSHIP};
    for (int i = 0; i < COUNT(order); ++i)
        CHECK(build_ship(t, order[i]), "%s", ships[order[i]].name);
    for (int k = 0; k < LAND_COUNT; ++k)
        CHECK(restore_world(t, k), "%s", lands[k].name);
    CHECK(p->dawn.restored == DAWN_ALL && p->dawn.paid == DAWN_ALL && p->dawn.primed == DAWN_ALL &&
              !p->dawn.system && dawn_stars(g) == 1 && ship_serial(g) == SHIP_TYPES &&
              wing_limit(g) == 2 * cap,
          "completion");
    CHECK(p->elapsed == g->w.tick && p->elapsed == (uint64_t)t->ticks && !g->w.io_error && !g->s.job_count &&
              !p->manifest_auto && !p->research && !t->unpowered && !p->sandbox && !g->w.creative &&
              p->dives == t->recalls + BELT_COUNT + LAND_COUNT && p->delivered == p->drone_ore &&
              p->drone_ore == (uint64_t)t->wing_cells && p->shipments == (uint64_t)t->shipments &&
              wings_valid(g) && crown_valid(g) && port_valid(g) && dawn_valid(g),
          "final accounting");
    printf(
        "Second sun at %u ticks (%.2f min). Since the Crown, %d cargo, %d drone cells and %d drone packs.\n",
        g->w.tick - 1, (g->w.tick - 1) / 1800., (int)(p->cargo_sent - cargo), t->wing_cells - cells,
        t->wing_packs - packs);
    printf("From landing, %d cargo, %d drone cells, %d drone packs, %d manual batches, %d travel actions, "
           "%.1f HP, %d heavy water left in the ring.\n",
           (int)p->cargo_sent, t->wing_cells, t->wing_packs, t->batches, p->dives, g->s.bot.hp,
           stock_count(first_machine(g, B_FUSION), M_DEUTERIUM));
    return true;
}
