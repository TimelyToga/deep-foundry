// A single continuous, paid, scripted expedition. See docs/journey.md.
#include "crown.h"
#include "dawn.h"
#include "drones.h"
#include "procure.h"
#include "sourcing.h"

typedef struct {
    Game *g;
    bool solar_only, automatic, bench, program, industry;
    int gold, gold_fuel, setup, platform;
    int mine_programs, mine_studies, mined_studies, study_lots, study_cells, study_packs;
    uint32_t gold_start, gold_end;
    int goals, accelerated, normal_ticks, powered_ticks, steam_fees, probes, mine_dock;
    int sets[MAN_SITE + 1], reviews, stacks, local;
    int requests[MAN_SITE + 1], topups, shipments, fees, auto_batches, auto_steps;
    int discards, drill_packs;
    int mining, coordinated, managed_cells, managed_lots, managed_packs;
    int cuts, jobs, batches, recalls, night, wing_cells, wing_packs, assignments, ticks, unpowered, study;
    int expected[ITEM_COUNT];
    int held[ITEM_COUNT];
    bool active[ITEM_COUNT];
} Trip;

#define CHECK(expr, ...)                                                                                     \
    do {                                                                                                     \
        if (!(expr)) {                                                                                       \
            fprintf(stderr, "Journey tick %u (%.1f, %.1f) line %d: ", g->w.tick, g->s.bot.x, g->s.bot.y,     \
                    __LINE__);                                                                               \
            fprintf(stderr, __VA_ARGS__);                                                                    \
            fputc('\n', stderr);                                                                             \
            return false;                                                                                    \
        }                                                                                                    \
    } while (0)

static void step(Trip *t, int x, bool thrust) {
    Progress *p = &t->g->s.p;
    uint64_t shipped = p->bore_shipped, steam = p->bore_shipping_steam;
    tick_game(t->g, x, thrust ? -1 : 0, thrust);
    if (t->industry && shipped != p->bore_shipped) {
        t->expected[M_AU_ORE] += (int)(p->bore_shipped - shipped);
        t->expected[M_STEAM] -= (int)(p->bore_shipping_steam - steam);
        t->gold_end = t->g->w.tick;
    }
    ++t->ticks;
    t->night += !sky_daylight(t->g->w.tick);
}

static void wait_ticks(Trip *t, int n) {
    for (int i = 0; i < n; ++i) step(t, 0, false);
}

// Mirror check_range and brush_limit in app.c. The lower-level APIs also support remote edits.
static bool near(Game *g, int x, int y) {
    return hypot(x - g->s.bot.x, y - g->s.bot.y + 8) <= reach(g);
}

static bool walk(Trip *t, int x) {
    Game *g = t->g;
    for (int i = 0; i < 240 && fabs(g->s.bot.x - x) > 2; i++) {
        step(t, g->s.bot.x < x ? 1 : -1, false);
    }
    wait_ticks(t, 10);
    CHECK(fabs(g->s.bot.x - x) < 6, "failed to walk to %d", x);
    return true;
}

static int radius(Game *g) {
    return 3 + 2 * unlocked(g, T_HARVEST) + 3 * unlocked(g, T_BORE) + 4 * unlocked(g, T_DRONES);
}

static bool cut(Trip *t, int x, int y, int r) {
    Game *g = t->g;
    CHECK(r <= radius(g) && near(g, x, y), "out of range at %d,%d", x, y);
    // Turn on Pack > Discard excess for known materials that could fill
    // during this stroke. Do not let full rock bins trap the robot.
    int pack = inventory(g, P_BATTERY);
    for (int id = 1; id < MAT_COUNT; id++) {
        if (g->s.p.seen[id] && !g->s.p.discard_excess[id] && free_space(g, id) < (2 * r + 1) * (2 * r + 1)) {
            g->s.p.discard_excess[id] = true;
            ++t->discards;
        }
    }
    cut_with_drill(g, x, y, r, true);
    t->drill_packs += pack - inventory(g, P_BATTERY);
    ++t->cuts;
    wait_ticks(t, 3);
    return true;
}

// Search the live rock around a known seam. Always target an actual cell.
static bool collect(Trip *t, Id id, int count, int x, int y) {
    Game *g = t->g;
    int r = radius(g);
    while (inventory(g, id) < count) {
        int d = INT_MAX, u = x, v = y;
        for (int j = -64; j <= 64; ++j)
            for (int i = -64; i <= 64; ++i) {
                int dist = i * i + j * j;
                if (dist >= d || mined(matter(&g->w, x + i, y + j)) != id) continue;
                if (!near(g, x + i, y + j)) continue;
                d = dist;
                u = x + i;
                v = y + j;
            }
        CHECK(d < INT_MAX, "found only %d/%d %s around %d,%d", inventory(g, id), count, name_of(id), x, y);
        int before = inventory(g, id);
        CHECK(cut(t, u, v, r) && inventory(g, id) > before, "cannot extract %s", name_of(id));
    }
    return true;
}

static bool descend(Trip *t, int y) {
    Game *g = t->g;
    Robot *b = &g->s.bot;
    uint32_t start = g->w.tick;
    while (b->y < y) {
        CHECK(g->w.tick - start < 1500 && g->s.p.dives == t->recalls,
              "stuck before depth %d (%.1f HP, %s feet / %s head, grounded %d)", y, b->hp,
              name_of(matter(&g->w, (int)b->x, (int)b->y)), name_of(matter(&g->w, (int)b->x, (int)b->y - 15)),
              b->grounded);
        if (!b->grounded && (g->w.tick - start) % 8)
            wait_ticks(t, 1);
        else if (!cut(t, (int)floor(b->x), (int)floor(b->y) + (b->grounded ? 1 : -6), radius(g)))
            return false;
    }
    return true;
}

static bool gold_line(Trip *t);

// Targets are pack levels, including whatever remains from earlier trips.
// These coordinates are specific to seed 2177. Move the shaft east twice
// to avoid hot or unstable cells. Later orders use a paid mining fleet.
static bool mine(Trip *t, int tier) {
    Game *g = t->g;
    if (tier == 0) {
        return walk(t, -12) && collect(t, M_CLAY, 96, -107, 12) && collect(t, M_WOOD, 115, -96, -15) &&
               collect(t, M_LEAF, 70, -96, -30) && collect(t, M_CU_ORE, 180, -64, 18) &&
               collect(t, M_SN_ORE, 55, -28, 22) && collect(t, M_STONE, 8, 20, 65) &&
               collect(t, M_SOIL, 24, 68, 5) && collect(t, M_LIME_ROCK, 28, 9, 39) && walk(t, 40) &&
               collect(t, M_COAL, 200, 52, 25) && collect(t, M_SAND, 165, 101, 9) &&
               collect(t, M_WATER, 100, 149, 4);
    }
    if (tier == 1) {
        if (!walk(t, 102) || !collect(t, M_WOOD, 380, 209, -38) || !collect(t, M_WATER, 630, 149, 4) ||
            !collect(t, M_QUARTZ, 150, 78, 42) || !collect(t, M_CRYSTAL, 180, 145, 94))
            return false;
    }
    if (tier > 5 || (tier == 5 && t->program)) return true;
    if (tier >= 4) {
        for (int i = 0; i < 10; i++) step(t, 1, true);
        if (!walk(t, 90)) return false;
    } else if (!walk(t, tier >= 3 ? 53 : 16))
        return false;
    switch (tier) {
    case 1:
        if (!descend(t, 218) || !collect(t, M_FE_ORE, 240, 90, 238) || !descend(t, 283) ||
            !collect(t, M_ZN_ORE, 40, -108, 292) || !collect(t, M_SULFUR, 64, -17, 364))
            return false;
        break;
    case 2:
        if (!descend(t, 415) || !collect(t, M_PB_ORE, 180, 118, 440) || !collect(t, M_MG_ORE, 32, 22, 525) ||
            !collect(t, M_SALT, 130, 38, 482) || !descend(t, 560) || !collect(t, M_SI_ORE, 100, -32, 568) ||
            !(t->industry ? gold_line(t) : collect(t, M_AU_ORE, 70, -43, 646)) ||
            !collect(t, M_AG_ORE, 120, 38, 582))
            return false;
        break;
    case 3:
        if (!descend(t, 810) || !collect(t, M_NI_ORE, 350, 112, 845) || !collect(t, M_AL_ORE, 80, 99, 788) ||
            !collect(t, M_CR_ORE, 100, 32, 869) || !collect(t, M_MN_ORE, 70, -77, 818) || !descend(t, 943) ||
            !collect(t, M_OIL, 630, 80, 999) || !collect(t, M_DIAMOND, 40, -50, 1059) ||
            !collect(t, M_CO_ORE, 60, -43, 924))
            return false;
        break;
    case 4:
        // One platinum seam supplies the chips for the first mining crew.
        if (t->program) {
            if (!descend(t, 1420) || !collect(t, M_PT_ORE, 100, 63, 1433)) return false;
            break;
        }
        if (!descend(t, 1220) || !collect(t, M_TI_ORE, 260, 118, 1236) ||
            !collect(t, M_W_ORE, 180, 58, 1365) || !collect(t, M_MO_ORE, 60, 28, 1268) || !descend(t, 1420) ||
            !collect(t, M_PT_ORE, 100, 63, 1433) || !collect(t, M_V_ORE, 84, 121, 1299) ||
            !collect(t, M_ND_ORE, 200, 82, 1358))
            return false;
        break;
    case 5:
        if (!descend(t, 1790) || !collect(t, M_DEEPSTONE, 16, 16, 1720) ||
            !collect(t, M_NB_ORE, 240, 135, 1780) || !collect(t, M_ZR_ORE, 200, -124, 1762) ||
            !collect(t, M_IR_ORE, 160, -38, 1853) || !collect(t, M_OS_ORE, 100, 83, 1944) ||
            !collect(t, M_TA_ORE, 130, -86, 2017) || !collect(t, M_ECHO, 160, 36, 1794) ||
            !collect(t, M_AMETHYST, 140, 73, 1694) || !collect(t, M_LUMEN, 120, 57, 1964) ||
            !descend(t, 1995) || !collect(t, M_HULL_GLASS, 40, -139, 2072) ||
            !collect(t, M_SHARD, 40, -145, 2084))
            return false;
        break;
    }
    wait_ticks(t, g->s.p.transport_cooldown);
    CHECK(travel(g, 38, 0), "recall failed");
    ++t->recalls;
    wait_ticks(t, 5);
    return true;
}

static bool supply(Trip *t, const Stack *cost, int n, int times);

// Only one payment is outstanding at a time. Check every inventory slot,
// including reserved ingredients for jobs still waiting on a station.
static void invoice(Trip *t, const Stack *cost, int n, int times) {
    memcpy(t->expected, t->g->s.p.amount, sizeof t->expected);
    for (int i = 0; i < n; i++) t->expected[cost[i].id] -= cost[i].n * times;
}

static bool paid(Trip *t) {
    Game *g = t->g;
    for (int i = 1; i < ITEM_COUNT; i++)
        CHECK(inventory(g, i) == t->expected[i], "%s after payment: expected %d, got %d", name_of(i),
              t->expected[i], inventory(g, i));
    return true;
}

static bool dispatch_tick(Trip *t);

static bool extract(Trip *t, int slot, Id id, int crew, int n, int *local_energy) {
    Game *g = t->g;
    Wing *wing = &g->s.p.wings[slot];
    int old = inventory(g, id), packs = inventory(g, P_BATTERY), fleet = inventory(g, P_DRONE),
        charge = wing->charge;
    uint64_t before = g->s.p.harvested[id], delivered = g->s.p.delivered;
    bool running = g->s.p.manifest_auto;
    const char *reason = wing_order(g, slot, id, crew, t->automatic ? n - old : n, t->automatic);
    CHECK(!reason, "cannot assign %s: %s", name_of(id), reason);
    CHECK(inventory(g, P_DRONE) == fleet - crew && wings_valid(g), "fleet payment");
    // Finishing the ring by hand can exhaust a forest or seam already
    // worked by Dispatch. Give these crews the same paid travel budget.
    bool mobile = !local_energy && dawn_stars(g) && ground_region(g, slot);
    int moves = 0;
    if (mobile) CHECK(!wing_roam(g, slot, 16), "authorize ground moves");
    uint32_t start = g->w.tick;
    bool saw_load = false;
    int local = local_energy ? wing_depot(g, slot) : -1;
    while (g->s.p.delivered - delivered < (uint64_t)(n - old)) {
        int status = g->wing_status[slot];
        bool flying = wing->drones > 0;
        if (local_energy) CHECK(local >= 0 && (!flying || g->wing_dock[slot] == local), "local crew");
        CHECK(status != W_EMPTY && status != W_FUEL && g->w.tick - start < 54000, "mining %s: %s (%d/%d)",
              name_of(id), wing_states[status], inventory(g, id), n);
        int previous = g->s.p.ground_moves[slot];
        if (running) {
            if (!dispatch_tick(t)) return false;
        } else
            wait_ticks(t, 1);
        // Automatic recall clears the unused allowance without charging it.
        if (mobile && wing->drones) moves += previous - g->s.p.ground_moves[slot];
        if (local_energy) {
            Building *b = &g->s.buildings[local];
            Network net = g->networks[b->network];
            int load = watts_used(b) + (flying ? wing_watts(crew) : 0);
            CHECK(net.demand == load && net.generated == load && net.percent == 100,
                  "mining demand %d/%d", net.demand, load);
            if (wing->cargo)
                CHECK(matter(&g->w, wing->source.x, wing->source.y) == M_AIR, "uncut ore");
            CHECK(g->s.p.drone_ore - g->s.p.delivered == (uint64_t)(wing->cargo + stock_count(b, id)),
                  "ore in transit");
            *local_energy -= load;
        }
        if (slot > 0 || ground_region(g, slot)) {
            int dock = wing_depot(g, slot);
            CHECK(dock >= 0, "lost depot");
            Building *depot = &g->s.buildings[dock];
            // A reused Guide pin can be anywhere in the list. At home the
            // mine shares a grid with workshop machinery and other requests.
            Network net = g->networks[depot->network];
            int mine = watts_used(depot) + wing_watts(crew);
            if (ground_region(g, slot))
                saw_load |= flying && net.demand >= mine && net.generated > 0 && depot->fraction;
            else
                saw_load |= net.demand == mine;
        }
    }
    CHECK((!slot && !ground_region(g, slot)) || saw_load, "local mining power");
    int sent = (n - old + wing->charge - charge) / wing_pack(g);
    CHECK(g->s.p.delivered - delivered == (uint64_t)(n - old) &&
              g->s.p.harvested[id] - before == (uint64_t)(n - old) &&
              charge + sent * wing_pack(g) - wing->charge == n - old,
          "drone cargo or charge for %s", name_of(id));
    sent += moves;
    if (moves) printf("Mining %s required %d paid moves.\n", name_of(id), moves);
    if (t->automatic) {
        CHECK(!wing->drones && !g->s.p.wing_lot[slot] && wings_valid(g), "automatic recall");
    } else {
        CHECK(wing->recovered == (uint64_t)(n - old) && !wing_recall(g, slot), "manual recall");
    }
    if (running) {
        // Some deliveries are already in jobs. Reconcile when the queue empties.
        t->expected[id] += n - old;
        t->expected[P_BATTERY] -= sent;
    } else {
        CHECK(inventory(g, id) == n && inventory(g, P_DRONE) == fleet &&
                  inventory(g, P_BATTERY) == packs - sent,
              "drone payment");
    }
    t->wing_cells += n - old;
    t->wing_packs += sent;
    ++t->assignments;
    return true;
}

// One fleet services successive survey marks. Charge and cargo are handled by the depot.
static bool drones(Trip *t, Id id, int count) {
    Game *g = t->g;
    Point mark = {0, depths[mat[id].hardness] + 128};
    terrain_source(id, &mark);
    if (dawn_stars(g)) mark = ground_origin(g, id, mark);
    // At least 128 cells per order, so repeated small jobs can draw from stock.
    int n = max_i(count, inventory(g, id) + 128);
    int slot = guide_mine(g, mark, id, true);
    CHECK(slot >= 0, "no Guide waypoint for %s", name_of(id));
    return extract(t, slot, id, 16, n, NULL);
}

static int route(Game *g, Id id) {
    // Prefer a primary recipe available in an installed station. Use byproducts
    // when necessary. This run uses ordinary wood, and mixes its own brine.
    int recipe = -1;
    for (int by = 0; by <= 1 && recipe < 0; by++)
        for (int i = 0; i < recipe_count; i++) {
            Recipe *p = &recipes[i];
            if ((by ? p->by.id : p->out.id) != id || !unlocked(g, p->tech)) continue;
            if (p->machine && !first_machine(g, p->machine)) continue;
            if (p->in[0].id == M_RESIN_WOOD || p->in[0].id == M_SAWDUST) continue;
            if (id == M_BRINE && p->in[0].id != M_WATER) continue;
            // A single Galena seam must supply both cell packs and shields
            // before the crew can mine remotely. Wash it for double yield.
            if (id == M_PB && p->in[0].id != M_PB_PURE) continue;
            // After the broadcast use aluminum plates and lithium packs for the shipyard.
            if (belt_unlocked(g) &&
                ((id == P_PLATE && p->in[0].id != M_AL) || (id == P_BATTERY && p->in[0].id != M_LI)))
                continue;
            recipe = i;
            break;
        }
    return recipe;
}

static bool can_fly(Game *g, Id id) {
    return unlocked(g, T_TELEPORT) && inventory(g, P_DRONE) >= 16 && id != M_BRINE && wing_material(g, id);
}

// The queue can spend one step's output on later steps. Replay each
// recipe's net change exactly once and compare once all parts arrive.
static int account_job(Trip *t, const Job *job) {
    int total = 0;
    for (int j = 0; j < job->count; j++) {
        const Recipe *r = &recipes[job->steps[j].recipe];
        int batches = job->steps[j].batches;
        total += batches;
        for (int k = 0; k < COUNT(r->in); k++) t->expected[r->in[k].id] -= batches * r->in[k].n;
        t->expected[r->out.id] += batches * r->out.n;
        t->expected[r->by.id] += batches * r->by.n;
    }
    return total;
}

// The bench may group hand recipes. Each actual machine is visited
// separately, even when this script has to prepare several ingredients.
static bool manual_job(Trip *t, const SupplyBill *bill, const BenchOrder *set, Building *site) {
    Game *g = t->g;
    CHECK(!g->s.job_count, "busy manual queue");
    memcpy(t->expected, g->s.p.amount, sizeof t->expected);
    const char *why = bench_queue(g, bill, &set->job);
    CHECK(!why, "manual order: %s", why);
    Job *job = &g->s.jobs[0];
    CHECK(g->s.job_count == 1 && valid_job(g, job), "manual job");
    for (int i = 1; i < ITEM_COUNT; i++)
        CHECK(inventory(g, i) == t->expected[i] - job->held[i], "manual payment of %s", name_of(i));
    ++t->jobs;
    int batches = account_job(t, job);
    t->batches += batches;
    CHECK(set->batches == batches, "set size");
    for (int i = 0; i < job->count; ++i)
        CHECK(!recipes[job->steps[i].recipe].machine, "handwork tried to use a machine");
    ++t->sets[site ? MAN_NONE : g->s.p.manifest_kind];
    t->stacks += set->stacks;
    uint32_t start = g->w.tick;
    while (g->s.job_count || (site && site->ghost)) {
        if (g->s.job_count && job->station >= 0 && !g->s.buildings[job->station].fraction) ++t->unpowered;
        CHECK(g->w.tick - start < 54000, "manual order stalled");
        wait_ticks(t, 1);
    }
    if (site) {
        const Machine *m = &machines[site->kind];
        for (int k = 0; k < COUNT(m->cost); k++) t->expected[m->cost[k].id] -= m->cost[k].n;
        CHECK(!g->plans, "unbuilt site");
    }
    return paid(t);
}

static bool at_bench(Trip *t) {
    return t->bench && first_machine(t->g, B_LAB);
}

// The review can offer a partial order. Accept only complete sets here
// and let Order once arrange missing inputs when it is available.
static bool whole_set(Trip *t, const SupplyBill *bill, BenchOrder *set) {
    ++t->reviews;
    return !bench_preview(t->g, bill, set) && set->short_stacks == set->stacks;
}

// Choose the exact recipe at a site. Account for its input debits before
// advancing the clock, then take only the completed output slots.
static bool produce(Trip *t, int recipe, int batches) {
    Game *g = t->g;
    const Recipe *p = &recipes[recipe];
    Building *b = p->machine ? first_machine(g,p->machine) : NULL;
    CHECK(!p->machine || (b && !reserved(g,b)), "no free %s", machines[p->machine].name);
    if (b) {
        CHECK(near(g,b->x+8,b->y+8) || unlocked(g,T_DRONES), "too far from %s at %lld,%lld",
              machines[b->kind].name,(long long)b->x,(long long)b->y);
        if (b->recipe == STATION_DISPATCH)
            CHECK(!station_set(g,b,STATION_INPUTS,false),"unlink %s",machines[b->kind].name);
        CHECK(!station_set(g,b,recipe,false),"select %s at %s",name_of(p->out.id),machines[b->kind].name);
    }
    while (batches > 0) {
        int count = min_i(batches,BATCH);
        if (b) {
            count = min_i(count,station_limit(g,b));
            int distinct = p->by.n ? 2 : 1;
            int most = max_i(p->out.n,p->by.n);
            count = min_i(count,(STOCK-8)/distinct*BATCH/most);
        }
        CHECK(count>0, "cannot load %s at %s",name_of(p->out.id),machines[p->machine].name);
        invoice(t, p->in, COUNT(p->in), count);
        const char *why = b ? station_load(g,b,count,NULL,true) : queue_handwork(g,recipe,count*p->out.n);
        CHECK(!why, "%s at %s: %s",name_of(p->out.id),machines[p->machine].name,why);
        CHECK(paid(t), "incorrect bill for %s", name_of(p->out.id));
        ++t->jobs;
        t->batches += count;
        uint32_t start = g->w.tick;
        uint64_t goal = b ? b->made + count*p->out.n : 0;
        while (b ? b->made < goal : g->s.job_count) {
            if (b && !b->fraction) ++t->unpowered;
            CHECK(g->w.tick - start < 54000, "stalled on %s", name_of(p->out.id));
            wait_ticks(t,1);
        }
        if (b) {
            ++t->local;
            CHECK(!g->s.job_count && b->made == goal, "unexpected queue or production");
            int taken = 0;
            CHECK(!station_collect(g,b,&taken) && taken == count*(p->out.n+p->by.n),
                  "take output for %s", name_of(p->out.id));
        }
        t->expected[p->out.id] += p->out.n * count;
        t->expected[p->by.id] += p->by.n * count;
        CHECK(paid(t),"local output accounting for %s",name_of(p->out.id));
        batches -= count;
    }
    // The pilot links the empty station to the paid network once researched.
    if (b) {
        int mode = order_limit(g) ? STATION_DISPATCH : STATION_INPUTS;
        CHECK(!station_set(g,b,mode,false),"reset %s",machines[b->kind].name);
    }
    return true;
}

static bool craft(Trip *t, Id id, int count) {
    Game *g = t->g;
    int need = count - inventory(g, id);
    if (need <= 0) return true;
    if (can_fly(g, id)) return drones(t, id, count);
    CHECK(!t->active[id], "circular supply for %s", name_of(id));
    t->active[id] = true;
    int recipe = route(g, id);
    CHECK(recipe >= 0, "no recipe for %s, have %d/%d", name_of(id), inventory(g, id), count);
    Recipe *p = &recipes[recipe];
    int yield = id == p->out.id ? p->out.n : p->by.n;
    int batches = (need + yield - 1) / yield;
    CHECK(supply(t, p->in, COUNT(p->in), batches), "making %s", name_of(id));
    CHECK(produce(t,recipe,batches), "production failed on %s", name_of(id));
    t->active[id] = false;
    // Deliveries of a pack's own inputs cost packs. Top up the difference
    // after paying those flights. Never assume a reserve survived shipping.
    if (id==P_BATTERY && inventory(g,id)<count && inventory(g,id)>count-need)
        return craft(t,id,count);
    CHECK(inventory(g,id)>=count, "output short on %s (%d/%d)",name_of(id),inventory(g,id),count);
    return true;
}

static bool supply(Trip *t, const Stack *cost, int n, int times) {
    Game *g = t->g;
    for (int i = 0; i < n; ++i)
        if (cost[i].id) {
            Id id = cost[i].id;
            t->held[id] += cost[i].n * times;
            if (!craft(t, id, t->held[id])) return false;
        }
    for (int i = 0; i < n; ++i) t->held[cost[i].id] -= cost[i].n * times;
    CHECK(afford(g, cost, n, times), "missing inputs");
    return true;
}

// Orders can overlap. Add every dispatched recipe's net change to an
// independent ledger, including intermediate batches and the shipment fee.
// Compare every slot when the queue next empties.
static bool dispatch_tick(Trip *t) {
    Game *g = t->g;
    Progress *p = &g->s.p;
    uint64_t sent = p->shipments;
    int credit = p->shipments_left;
    wait_ticks(t, 1);
    if (p->shipments != sent) {
        CHECK(g->s.job_count > 0 && p->shipments == sent + 1 &&
                  p->shipments_left == (credit ? credit : shipment_size(g)) - 1,
              "shipment charge");
        if (!credit) {
            if (unlocked(g, T_NETWORK)) {
                --t->expected[P_BATTERY];
                ++t->fees;
            } else {
                --t->expected[M_STEAM];
                ++t->steam_fees;
            }
        }
        Job *job = &g->s.jobs[g->s.job_count - 1];
        CHECK(!job->step && valid_job(g, job), "invalid dispatch");
        ++t->shipments;
        t->auto_steps += job->count;
        t->auto_batches += account_job(t, job);
    }
    for (int j = 0; j < g->s.job_count; j++) {
        int station = g->s.jobs[j].station;
        if (station >= 0 && !g->s.buildings[station].fraction) {
            ++t->unpowered;
            break;
        }
    }
    return true;
}

// Follow one missing recipe input to its source. This is only a shopping
// estimate. The live planner decides whether the order can actually run.
static Stack short_ore(Game *g, int *stock, Id id, int n, int depth) {
    int take = min_i(stock[id], n), need = n - take;
    stock[id] -= take;
    if (need <= 0 || depth > 20) return (Stack){0};
    if (can_fly(g, id)) return (Stack){id, inventory(g, id) + need};
    int ri = route(g, id);
    if (ri < 0) return (Stack){0};
    Recipe *r = &recipes[ri];
    int out = r->out.id == id ? r->out.n : r->by.n;
    int batches = (need + out - 1) / out;
    for (int i = 0; i < COUNT(r->in); i++) {
        if (!r->in[i].id) continue;
        Stack ore = short_ore(g, stock, r->in[i].id, r->in[i].n * batches, depth + 1);
        if (ore.id) return ore;
    }
    stock[r->out.id] += r->out.n * batches;
    stock[r->by.id] += r->by.n * batches;
    stock[id] -= need;
    return (Stack){0};
}

// Let the coordinator select every deposit, waypoint, crew and quantity.
// Some outstanding lots can finish after the materials list is ready.
static bool coordinate(Trip *t, int kind, int id) {
    Game *g = t->g;
    Progress *p = &g->s.p;
    uint64_t before[ITEM_COUNT], ore = p->drone_ore;
    memcpy(before, p->harvested, sizeof before);
    int requested[ITEM_COUNT] = {0};
    int credit = 0, crew = 0, ordered = 0, lots = 0, moves = 0;
    uint64_t charges = g->drone_packs;
    for (int i = 0; i < MAX_MARKS; i++) {
        CHECK(!p->wings[i].drones, "crew still assigned");
        credit += p->wings[i].charge;
    }
    p->manifest_mine = t->mining;
    // Timber runs out during settlement. The second fleet can also exhaust
    // the first Heliopause seam. Enable the normal paid travel allowance
    // for these orders. A crew spends one spare pack per actual relocation.
    if (((kind == MAN_HABITAT || kind == MAN_DAWN) && id==PYRA) ||
        ((kind == MAN_SHIP || kind == MAN_HELIOS) && ship_rank(g,id)>0))
        p->manifest_moves = 16;
    CHECK(manifest_valid(g), "unsupported mining mode");
    ++t->coordinated;
    uint32_t start = g->w.tick, idle = 0;
    do {
        int active = 0, loaded = 0;
        int limit[MAX_MARKS];
        memcpy(limit, p->ground_moves, sizeof limit);
        for (int i = 0; i < MAX_MARKS; i++) {
            if (p->wings[i].drones) active |= 1 << i;
            if (p->wings[i].cargo) loaded |= 1 << i;
        }
        CHECK(dispatch_tick(t), "dispatch");
        crew = 0;
        for (int i = 0; i < MAX_MARKS; i++) {
            Wing *w = &p->wings[i];
            if (!w->drones) continue;
            if ((active & (1 << i)) && !(loaded & (1 << i)) && abs(limit[i]) > abs(p->ground_moves[i]))
                moves += abs(limit[i]) - abs(p->ground_moves[i]);
            CHECK((g->wing_status[i] != W_EMPTY || p->ground_moves[i]) && g->wing_status[i] != W_FUEL,
                  "lot %s, %s, moves %d", name_of(w->raw), wing_states[g->wing_status[i]], p->ground_moves[i]);
            crew += w->drones;
            // A lot can unload, return and reuse the same slot in one tick.
            if (!(active & (1 << i)) || ((loaded & (1 << i)) && !w->cargo && !w->recovered)) {
                CHECK(p->wing_lot[i] == w->goal && w->goal > 0 && wings_valid(g), "crew assignment");
                requested[mined(w->raw)] += w->goal;
                ordered += w->goal;
                lots++;
            }
        }
        idle = (crew || g->s.job_count) ? 0 : idle + 1;
        if (idle > 90 || g->w.tick - start > 54000) {
            SupplyBill bill;
            Sourcing src;
            manifest_bill(g, kind, id, &bill);
            sourcing(g, &bill, &src);
            for (int i = 0; i < src.count; i++)
                fprintf(stderr, "%s supply %d missing %d incoming %d\n", name_of(src.rows[i].id),
                        src.rows[i].kind, src.rows[i].missing, src.rows[i].incoming);
            fprintf(stderr, "Delivered %llu / %llu, steam %d, reserve %d.\n",
                    (unsigned long long)p->delivered, (unsigned long long)p->drone_ore,
                    inventory(g, M_STEAM), p->reserve_steam);
            for (int j = 0; j < g->s.used; j++) {
                Building *depot = &g->s.buildings[j];
                if (depot->kind != B_DEPOT) continue;
                for (int i = 0; i < STOCK; i++)
                    if (depot->slots[i].n)
                        fprintf(stderr, "Depot %d,%d %d%% powered held %d %s.\n", (int)depot->x, (int)depot->y,
                                depot->fraction, depot->slots[i].n, name_of(depot->slots[i].id));
            }
            CHECK(false, "kind %d id %d status %d, %s. %d drones, %d packs, %d credits.", kind, id,
                  g->manifest_status, g->mining_hold ? g->mining_hold : "no hold", inventory(g, P_DRONE),
                  inventory(g, P_BATTERY), p->shipments_left);
        }
    } while (p->manifest_auto || crew || g->s.job_count || p->delivered != p->drone_ore);
    int mined_cells = 0;
    for (int i = 1; i < ITEM_COUNT; i++) {
        int n = (int)(p->harvested[i] - before[i]);
        CHECK(n == requested[i], "%s lot: requested %d, harvested %d", name_of(i), requested[i], n);
        mined_cells += n;
        t->expected[i] += n;
    }
    for (int i = 0; i < MAX_MARKS; i++) credit -= p->wings[i].charge;
    CHECK(ordered >= credit && ordered == mined_cells && p->drone_ore - ore == (uint64_t)ordered &&
              (ordered - credit) % wing_pack(g) == 0 && !p->manifest_mine && wings_valid(g),
          "order %d, cut %d", ordered, mined_cells);
    int packs = (ordered - credit) / wing_pack(g) + moves;
    CHECK(g->drone_packs - charges == (uint64_t)packs, "charges for cuts and %d moves", moves);
    t->expected[P_BATTERY] -= packs;
    t->wing_packs += packs;
    t->wing_cells += ordered;
    t->managed_cells += ordered;
    t->managed_lots += lots;
    t->managed_packs += packs;
    return true;
}

// Leave the request active during mining so the first deliveries can
// start a chain while the crew is still out.
static bool prepare(Trip *t, int kind, int id, const Stack *cost, int n) {
    Game *g = t->g;
    Progress *p = &g->s.p;
    if (at_bench(t) && !afford(g, cost, n, 1)) {
        SupplyBill bill;
        BenchOrder set;
        CHECK(select_manifest(g, kind, id) && manifest_bill(g, kind, id, &bill), "review milestone");
        if (whole_set(t, &bill, &set)) {
            CHECK(manual_job(t, &bill, &set, NULL) && afford(g, cost, n, 1), "milestone set");
            return true;
        }
    }
    if (!t->automatic || !supply_unlocked(g)) return supply(t, cost, n, 1);
    if (afford(g, cost, n, 1)) return true;
    CHECK(select_manifest(g, kind, id), "selecting order");
    ++t->requests[kind];
    memcpy(t->expected, p->amount, sizeof t->expected);
    p->manifest_auto = 1;
    uint32_t start = g->w.tick;
    if (t->mining && unlocked(g, T_QUANTUM)) {
        if (!coordinate(t, kind, id)) return false;
    } else
        while (p->manifest_auto || g->s.job_count) {
            CHECK(g->w.tick - start < 54000 && dispatch_tick(t), "stalled order kind %d id %d", kind, id);
            if (g->s.job_count || p->elapsed % 6 || !p->manifest_auto) continue;
            CHECK(paid(t) && manifest_valid(g) && dispatch_valid(g), "dispatch accounting");
            SupplyBill bill;
            CHECK(manifest_bill(g, kind, id, &bill), "missing bill");
            int stock[ITEM_COUNT];
            for (int k = 0; k < ITEM_COUNT; k++) stock[k] = max_i(0, inventory(g, k) - bill.need[k]);
            Stack ore = {0};
            for (int k = 0; k < bill.count && !ore.id; k++) {
                Id item = bill.ids[k];
                int missing = shortfall(g, &bill, item);
                if (missing) ore = short_ore(g, stock, item, missing, 0);
            }
            CHECK(ore.id && drones(t, ore.id, ore.n), "no resupply for kind %d id %d status %d", kind, id,
                  g->manifest_status);
            ++t->topups;
        }
    CHECK(paid(t) && g->manifest_status == D_STOCKED && manifest_valid(g) && dispatch_valid(g) &&
              afford(g, cost, n, 1),
          "missing cargo after dispatch");
    return true;
}

static bool construct(Trip *t, int kind, int x, int y) {
    Game *g = t->g;
    const Machine *m = &machines[kind];
    if (at_bench(t) && !afford(g, m->cost, COUNT(m->cost), 1) && near(g, x + 8, y + 8)) {
        Building *site = place(g, kind, x, y, 0, true);
        if (site) {
            CHECK(site->ghost && g->plans == 1, "expected one plan");
            SupplyBill bill;
            BenchOrder set;
            supply_bill(g, &bill);
            if (whole_set(t, &bill, &set)) {
                CHECK(manual_job(t, &bill, &set, site), "building set for %s", m->name);
                wait_ticks(t, 3);
                return true;
            }
            CHECK(remove_building(g, site), "withdraw unpaid plan");
        }
    }
    CHECK(supply(t, m->cost, COUNT(m->cost), 1), "supplying %s", m->name);
    CHECK(near(g, x + 8, y + 8), "out of reach at %d,%d", x, y);
    const char *reason = can_build(g, kind, x, y);
    for (int n = 0; reason && n < 128; n++) {
        int u = x, v = y;
        for (int i = 0; i < TILE; i++)
            for (int j = 0; j < TILE; j++) {
                Id m = matter(&g->w, x + i, y + j);
                if (m && mat[m].state != GAS) {
                    u = x + i;
                    v = y + j;
                }
            }
        if (!cut(t, u, v, radius(g))) return false;
        reason = can_build(g, kind, x, y);
    }
    CHECK(!reason, "placing %s at %d,%d: %s", m->name, x, y, reason);
    invoice(t, m->cost, COUNT(m->cost), 1);
    Building *b = place(g, kind, x, y, 0, false);
    CHECK(b && !b->ghost && paid(t), "constructing %s", m->name);
    wait_ticks(t, 3);
    return true;
}

static bool build(Trip *t, int kind) {
    Game *g = t->g;
    // Exclude the distant depot, generator and bore line from the workshop grid.
    int index = g->s.used - g->placed[B_SOLAR] - 2 * t->probes - (t->gold ? 3 : 0);
    // Send from below the arrays with a clear path past the other machines.
    if (t->program && kind == B_DEPOT) return construct(t, kind, -TILE, -480 - TILE);
    int x = (2 + index % 5) * TILE, y = -(1 + index / 5) * TILE;
    if (kind == B_SOLAR) {
        x = g->placed[B_SOLAR] * TILE;
        y = -6 * TILE;
    }
    if (rank_of(g) >= 1) y -= 480;
    return construct(t, kind, x, y);
}

// Pay from the pack as in the station's Load tab. Leave generators running
// even while idle so they also cover research and robot travel.
static bool load_fuel(Trip *t, Building *b, Id id, int n) {
    Game *g = t->g;
    CHECK(b && station_accepts(g, b, id), "loading %s", name_of(id));
    if (!craft(t, id, n)) return false;
    CHECK(near(g, b->x + 8, b->y + 8), "out of reach to load %s", name_of(id));
    Stack load = {id, n};
    invoice(t, &load, 1, 1);
    CHECK(stock_add(b, id, n) == n, "fuel storage");
    pay(g, &load, 1, 1);
    return paid(t);
}

static bool fuel(Trip *t, int kind, Id id, int n) {
    Game *g = t->g;
    if (!build(t, kind)) return false;
    Building *b = first_machine(g, kind);
    if (kind == B_GENERATOR) {
        Stack plates = {P_PLATE, 2};
        if (!craft(t, P_PLATE, plates.n)) return false;
        invoice(t, &plates, 1, 1);
        CHECK(upgrade_machine(g, b) && paid(t), "generator upgrade");
    }
    return load_fuel(t, b, id, n);
}

static bool equip(Trip *t, int tech) {
    Game *g = t->g;
    const int kinds[] = {B_KILN,       B_SMELTER, B_PRESS,     B_LAB,      B_CRUSHER,
                         B_WASHER,     B_BOILER,  B_ASSEMBLER, B_WIREMILL, B_ELECTROLYZER,
                         B_CENTRIFUGE, B_CHEM,    B_REFINERY,  B_ARC,      B_CHIP,
                         B_CRYO,       B_TAP,     B_SYNTH,     B_ACCEL,    B_DEPOT};
    for (int i = 0; i < COUNT(kinds); ++i)
        if (machines[kinds[i]].tech == tech && !build(t, kinds[i])) return false;
    if (!t->solar_only) {
        if (tech == T_ELECTRIC && !fuel(t, B_TURBINE, M_STEAM, t->program ? 384 : 112)) return false;
        if (tech == T_ORGANIC && !fuel(t, B_GENERATOR, M_OIL, 500)) return false;
        if (tech == T_FUSION && !fuel(t, B_FUSION, M_DEUTERIUM, 40)) return false;
    }
    if (t->program && tech == T_ELECTRIC && !build(t, B_COMPUTER)) return false;
    if (order_limit(g)) for (int i=0;i<g->s.used;i++) {
        Building *b=&g->s.buildings[i];
        if (!processor(b->kind) || b->kind==B_LAB || accepts_orders(b)) continue;
        CHECK(!station_set(g,b,STATION_DISPATCH,false), "link %s",machines[b->kind].name);
    }
    if (tech == T_SOLAR)
        for (int i = 0; i < 6; i++)
            if (!build(t, B_SOLAR)) return false;
    for (int i = 0; i < g->s.used; i++) {
        Building *b = &g->s.buildings[i];
        if ((b->kind != B_SOLAR && !(t->program && b->kind == B_COMPUTER)) || b->level == 3 ||
            rank_of(g) < 1 + 2 * b->level) continue;
        Stack upgrade = {P_PLATE, 2 * (b->level + 1)};
        if (!craft(t, P_PLATE, upgrade.n)) return false;
        invoice(t, &upgrade, 1, 1);
        CHECK(near(g, b->x + 8, b->y + 8) && upgrade_machine(g, b) && paid(t), "upgrading power");
    }
    return true;
}

#include "industry_pilot.h"
#include "program.h"

static bool study(Trip *t, int tier) {
    Game *g = t->g;
    for (int i = 1; i < TECH_COUNT; i++) {
        // The catalog lists fusion before its prerequisite, superconductors.
        int tech = i == T_FUSION ? T_SUPER : i == T_SUPER ? T_FUSION : i;
        if (tech_tier(tech) != tier) continue;
        if (t->program && unlocked(g, T_ELECTRIC)) {
            if (!program_age(t, tier)) return false;
            break;
        }
        const Tech *p = &techs[tech];
        if (!prepare(t, MAN_STUDY, tech, p->cost, COUNT(p->cost))) return false;
        invoice(t, p->cost, COUNT(p->cost), 1);
        CHECK(research(g, tech) && paid(t), "starting %s", p->name);
        int ticks = research_cost(g, tech);
        t->study += ticks;
        uint32_t start = g->w.tick;
        // The serial bench orders shift the opening. Harvest the eastern
        // tree during this study while the original 380 wood is still in reach.
        if (t->bench && tech == T_JETS && (!walk(t, 102) || !collect(t, M_WOOD, 380, 209, -38))) return false;
        while (g->w.tick - start < (uint32_t)ticks) wait_ticks(t, 1);
        CHECK(unlocked(g, tech) && equip(t, tech), "finishing %s", p->name);
        if (t->mining && (tech == T_DRONES || tech == T_QUANTUM))
            printf("After %s: %d manual orders at tick %u.\n", p->name, t->jobs, g->w.tick);
    }
    if (tier == 2 && t->industry && !gold_arrived(t)) return false;
    if (tier == 2 && !craft(t, P_BATTERY, 32)) return false;
    if (tier == 5 && (!craft(t, P_DRONE, 16) || !craft(t, P_BATTERY, 48))) return false;
    const Stage *s = &stages[tier];
    if (t->industry && tier == MINING_HUB) return hub_crew(t, s, tier);
    if (!prepare(t, MAN_HUB, tier, s->cost, COUNT(s->cost))) return false;
    invoice(t, s->cost, COUNT(s->cost), 1);
    CHECK(deliver(g) && paid(t), "repair %s", s->name);
    return true;
}

// Fly directly above the Hub, place a temporary floor with the material
// brush and land. Working here keeps ordinary weather below the active view.
static bool sky(Trip *t) {
    Game *g = t->g;
    wait_ticks(t, 40);
    CHECK(g->s.bot.jet >= 95 && g->s.bot.grounded, "refuel before ascent");
    for (int i = 0; i < 130 && g->s.bot.y > -501; i++) {
        step(t, 0, true);
    }
    // The recall pad can be wet. Land above the actual safe recall
    // position, including when a nearby ledge was selected.
    t->platform=(int)floor(g->s.bot.x);
    CHECK(g->s.bot.y < -500 && near(g, t->platform, -477), "ascend");
    int stone = inventory(g, M_STONE);
    CHECK(spray(g, t->platform, -477, 3, M_STONE) && inventory(g, M_STONE) < stone, "build stone platform");
    wait_ticks(t, 60);
    CHECK(g->s.bot.grounded && fabs(g->s.bot.y + 480) < 2, "sky landing");
    return true;
}

static bool home(Trip *t) {
    Game *g = t->g;
    if (!cut(t, t->platform, -477, 4)) return false;
    CHECK(travel(g, 38, 0), "recall");
    ++t->recalls;
    wait_ticks(t, 12);
    return true;
}

// Check that the first heliostat really feeds the workshop overnight.
// These observation ticks are separate from the measured trip to orbit.
static bool midnight(Trip *t) {
    Game *g = t->g;
    wait_ticks(t, (5400 + 10800 - (g->w.tick % 10800)) % 10800 + 1);
    Building *solar = first_machine(g, B_SOLAR), *cryo = first_machine(g, B_CRYO);
    CHECK(solar && cryo && solar->network == cryo->network && solar->network > 0 &&
              !sky_daylight(g->w.tick) && solar->status == WORKING && cryo->fraction,
          "heliostat did not power the cryogenic column");
    int r = recipe_for(g, M_ICE, true);
    CHECK(r >= 0 && recipes[r].machine == B_CRYO, "night ice order unavailable");
    Recipe *p = &recipes[r];
    uint32_t start = g->w.tick;
    CHECK(produce(t,r,1) && !sky_daylight(g->w.tick) && g->w.tick-start < 2400, "night ice");
    CHECK(paid(t) && t->recalls == g->s.p.dives, "night ice or robot");
    printf("After arrival, the cryogenic column made %d ice in %u ticks at midnight.\n", p->out.n,
           g->w.tick - start);
    return true;
}

static bool launch_next(Trip *t) {
    Game *g = t->g;
    // Heliostat, Clock, Freight, Resonators, then second Clock and Freight.
    static const int plan[] = {0, 3, 2, 1, 3, 2};
    CHECK(satellites(g) < COUNT(plan), "satellite plan exhausted");
    int module = plan[satellites(g)], level = g->s.p.orbital[module];
    Stack bill[4];
    int ticks = launch_cost(g, module, bill);
    CHECK(ticks > 0 && prepare(t, MAN_MODULE, module, bill, 4), "satellite cargo");
    uint64_t cargo = g->s.p.cargo_sent;
    for (int k = 0; k < 4; k++) cargo += bill[k].n;
    invoice(t, bill, 4, 1);
    CHECK(launch_module(g, module) && paid(t) && g->s.p.cargo_sent == cargo, "launch satellite");
    wait_ticks(t, ticks);
    CHECK(g->s.p.orbital[module] == level + 1 && !g->s.p.launch, "satellite arrival");
    return true;
}

static bool play(Trip *t) {
    Game *g = t->g;
    CHECK(!g->s.p.sandbox && !g->w.creative && !rank_of(g) && !g->s.used && !g->s.p.won && !g->s.p.mastered &&
              g->s.p.tech[T_FREE],
          "unexpected start");
    for (int i = 1; i < TECH_COUNT; i++) CHECK(!g->s.p.tech[i], "already unlocked %s", techs[i].name);
    for (int i = 1; i < ITEM_COUNT; i++)
        CHECK(inventory(g, i) == (i == M_WOOD ? 32 : 0), "unexpected starting %s", name_of(i));
    printf("Seed 2177, live planet, 30 Hz, %s\n", t->industry   ? "industry"
                                                  : t->program    ? "mainframe and probe"
                                                  : t->bench      ? "bench sets and automatic mining"
                                                  : t->solar_only ? "solar only"
                                                  : t->automatic  ? "solar with backup and milestone orders"
                                                                  : "solar with backup");
    puts("Age                    Ticks     Min   Cuts   Manual   Drone cells");
    int last_dive = t->program ? 4 : 5;
    // Move the five paid starter machines with the player when the
    // workshop relocates above the weather. Early remote access is locked.
    const int starter[] = {B_KILN,B_SMELTER,B_PRESS,B_CRUSHER,B_LAB};
    for (int tier = 0; tier < TIERS; tier++) {
        int cuts = t->cuts, jobs = t->jobs, ore = t->wing_cells;
        uint32_t start = g->w.tick;
        CHECK(rank_of(g) == tier && mine(t, tier), "mining in %s", ages[tier]);
        if (tier > 0 && tier <= last_dive && !sky(t)) return false;
        if(tier==1)for(int i=0;i<COUNT(starter);i++)
            CHECK(build(t,starter[i]), "reinstall %s",machines[starter[i]].name);
        CHECK(study(t, tier) && g->s.p.dives == t->recalls, "in %s", ages[tier]);
        if(!tier)for(int i=0;i<COUNT(starter);i++){
            Building *b=first_machine(g,starter[i]);
            CHECK(b&&near(g,b->x+8,b->y+8)&&remove_building(g,b), "pack %s",machines[starter[i]].name);
        }
        if (tier == 1 && t->industry && !pack_rig(t)) return false;
        if (tier > 0 && tier < last_dive && !home(t)) return false;
        printf("%-18s %9u %7.2f %6d %8d %13d\n", ages[tier], g->w.tick - start, (g->w.tick - start) / 1800.,
               t->cuts - cuts, t->jobs - jobs, t->wing_cells - ore);
        fflush(stdout);
    }
    CHECK(g->s.p.won && g->victory && g->s.p.mastered == TECH_COUNT - 1, "victory");
    uint32_t broadcast = g->w.tick;
    Progress *p = &g->s.p;
    CHECK(!satellites(g) && launch_next(t) && p->orbital[0] == 1, "first heliostat");
    CHECK(p->elapsed == (uint64_t)t->ticks && g->w.tick == p->elapsed && t->night &&
              (!t->solar_only || t->unpowered) && g->w.transitions,
          "clock, night, solar or physics");
    CHECK(p->dives == t->recalls && p->furthest >= depths[last_dive] && !g->w.io_error && !g->s.job_count &&
              !p->research,
          "rebuild, travel, cache or orders");
    CHECK(t->wing_packs > 0 && t->wing_cells > 0 && p->drone_ore == (uint64_t)t->wing_cells &&
              p->delivered == p->drone_ore && wings_valid(g),
          "depot accounting");
    for (int i = 0; i < TECH_COUNT; i++) CHECK(p->tech[i], "missing %s", techs[i].name);
    printf("Broadcast at %u ticks. Module online at %u ticks (%.2f min).\n", broadcast, g->w.tick,
           g->w.tick / 1800.);
    printf("Research %.2f min, darkness %.2f min, fabrication with zero power %d ticks (%.2f min).\n",
           t->study / 1800., t->night / 1800., t->unpowered, t->unpowered / 1800.);
    printf("%d cuts, %d recalls, depth %d, %d buildings, %d manual orders, %d manual batches.\n", t->cuts,
           t->recalls, p->furthest, g->s.used, t->jobs, t->batches);
    printf("%d drone orders, %d cells delivered, %d packs spent on flights, %d packs left.\n",
           t->assignments + t->managed_lots + t->study_lots, t->wing_cells, t->wing_packs,
           inventory(g, P_BATTERY));
    printf("%d packs spent drilling, %d materials set to discard excess.\n", t->drill_packs, t->discards);
    if (!t->solar_only) {
        Building *steam = first_machine(g, B_TURBINE), *gas = first_machine(g, B_GENERATOR),
                 *ring = first_machine(g, B_FUSION);
        CHECK(!t->unpowered, "fabrication lost power for %d ticks", t->unpowered);
        CHECK(steam && gas && ring && stock_count(steam, M_STEAM) < 112 && stock_count(gas, M_OIL) < 500 &&
                  stock_count(ring, M_DEUTERIUM) < 40,
              "backup fuel not used");
        printf("Fuel left in stations: %d steam, %d oil, %d heavy water.\n", stock_count(steam, M_STEAM),
               stock_count(gas, M_OIL), stock_count(ring, M_DEUTERIUM));
    }
    for (int i = 1; i < MAT_COUNT; i++)
        if (has(i, VEIN) && mat[i].hardness >= 6 && p->harvested[i])
            printf("%d %s harvested, %d left in pack\n", (int)p->harvested[i], name_of(i), inventory(g, i));
    if (t->program) {
        CHECK(t->accelerated == TECH_COUNT - T_WIRING && t->goals < t->accelerated &&
                  t->powered_ticks < t->normal_ticks && t->steam_fees && t->fees &&
                  t->probes == 1 && p->furthest < depths[5] && g->drone_packs == (uint64_t)t->wing_packs &&
                  g->shipping_packs == (uint64_t)t->fees, "program results");
        printf("Orbit: %d manual crew orders, %d study, %d Hub and %d launch requests, %d shipments.\n",
               t->assignments, t->requests[MAN_STUDY], t->requests[MAN_HUB], t->requests[MAN_MODULE],
               t->shipments);
    }
    return midnight(t);
}

enum { CREW = 32, CARGO_FUEL = 32 };

// Prepare everything except the local ore before the jump. Keep a complete
// mining crew even when the bill itself includes drones or cell packs.
static bool prepare_mine(Trip *t, int i) {
    Game *g = t->g;
    if (!craft(t, P_BATTERY, 32) || !craft(t, P_DRONE, CREW)) return false;
    while (satellites(g) < crown[i].modules)
        if (!launch_next(t)) return false;
    Stack cargo[13];
    memcpy(cargo, machines[B_DEPOT].cost, 3 * sizeof(Stack));
    memcpy(cargo + 3, machines[B_GENERATOR].cost, 3 * sizeof(Stack));
    if (t->automatic)
        memset(cargo + 6, 0, 3 * sizeof(Stack));
    else
        memcpy(cargo + 6, crown[i].parts, 3 * sizeof(Stack));
    cargo[9] = (Stack){P_PLATE, 6};
    cargo[10] = (Stack){M_OIL, CARGO_FUEL};
    cargo[11] = (Stack){P_DRONE, CREW};
    cargo[12] = (Stack){P_BATTERY, 8};
    return supply(t, cargo, COUNT(cargo), 1);
}

static bool run_mine(Trip *t, int i) {
    Game *g = t->g;
    Progress *p = &g->s.p;
    const Crown *project = &crown[i];
    Point q = belt_site(g->w.seed, i, p->belt_sector);
    p->belt_target = i;
    wait_ticks(t, p->transport_cooldown);
    int packs = inventory(g, P_BATTERY);
    CHECK(belt_land(g, i) && inventory(g, P_BATTERY) == packs - 1 && g->s.bot.x == q.x && g->s.bot.y == q.y,
          "landing");
    CHECK(construct(t, B_DEPOT, q.x - 2 * TILE, q.y - TILE) &&
              construct(t, B_GENERATOR, q.x + TILE, q.y - TILE),
          "mine buildings");
    Building *source = building_at(g, q.x + TILE, q.y - TILE);
    CHECK(source && source->kind == B_GENERATOR, "generator missing");
    for (int level = 1; level <= 2; ++level) {
        Stack cost = {P_PLATE, 2 * level};
        invoice(t, &cost, 1, 1);
        CHECK(near(g, source->x + 8, source->y + 8) && upgrade_machine(g, source) && paid(t),
              "mine generator");
    }
    if (!load_fuel(t, source, M_OIL, CARGO_FUEL)) return false;
    wait_ticks(t, 1);
    int slot = belt_mark(g, i, true), dock = crown_depot(g, i, p->belt_sector);
    CHECK(slot > 0 && dock >= 0 && wing_depot(g, slot) == dock && !p->belt_ore[i], "mining site");
    Building *depot = &g->s.buildings[dock];
    CHECK(depot->network && depot->network == source->network && depot->fraction == 100, "local grid");
    Id ore = asteroids[i].ore;
    uint32_t start = g->w.tick;
    CHECK(extract(t, slot, ore, CREW, inventory(g, ore) + project->ore, NULL) &&
              p->belt_ore[i] == (uint64_t)project->ore,
          "local ore");
    int elapsed = g->w.tick - start;
    Stack bill[4];
    crown_bill(i, bill);
    if (t->automatic) {
        CHECK(prepare(t, MAN_CROWN, i, bill, 4), "shipyard dispatch");
        if (i == C_YARD) {
            Stack reserve[5];
            memcpy(reserve, bill, sizeof bill);
            reserve[4] = (Stack){P_DRONE, CREW};
            if (!supply(t, reserve, 5, 1)) return false;
        }
    }
    uint64_t cargo = p->cargo_sent;
    for (int k = 0; k < 4; k++) cargo += bill[k].n;
    invoice(t, bill, 4, 1);
    CHECK(crown_start(g, i) && paid(t) && p->cargo_sent == cargo, "commit cargo");
    int load = project->watts + watts_used(depot);
    int duration = project->seconds * 30;
    // Existing fuel keeps its original energy when the Heat exchanger comes online.
    // New fuel covers the rest of a tick when the previous unit runs out.
    int unit = machines[B_GENERATOR].watts * 150 * (installed(g, C_HEAT) ? 2 : 1);
    int energy = source->fuel + unit * stock_count(source, M_OIL);
    CHECK(energy < CARGO_FUEL * unit, "oil usage");
    int powered = 0, construction = 0;
    while (p->crown_left && construction < duration + 100) {
        ++construction;
        wait_ticks(t, 1);
        Network net = g->networks[depot->network];
        energy -= net.generated;
        powered += depot->fraction;
        CHECK(net.demand == load && net.generated == load &&
                  p->crown_left == max_i(0, duration * 100 - powered),
              "construction power %dW/%dW expected %dW, tick %d, %d%%, left %d", net.generated, net.demand,
              load, construction, depot->fraction, p->crown_left);
    }
    CHECK(energy == source->fuel + unit * stock_count(source, M_OIL), "generator energy");
    CHECK(installed(g, i) && crown_count(g) == i + 1 && crown_valid(g), "commission");
    printf("%-12s %4d ore in %4d ticks, %3d W for %4d ticks, %2d oil opened, online at %u ticks (%.2f min)\n",
           asteroids[i].name, project->ore, elapsed, load, construction,
           CARGO_FUEL - stock_count(source, M_OIL), g->w.tick, g->w.tick / 1800.);
    fflush(stdout);
    return true;
}

static bool complete_crown(Trip *t) {
    Game *g = t->g;
    Progress *p = &g->s.p;
    int jobs = t->jobs, ore = t->wing_cells, deliveries = t->assignments + t->managed_lots;
    CHECK(belt_unlocked(g) && !p->belt_flights && !crown_count(g), "expected fresh belt");
    int packs = t->wing_packs;
    uint32_t start = g->w.tick;
    uint64_t cargo = p->cargo_sent;
    for (int i = 0; i < BELT_COUNT; i++) {
        CHECK(prepare_mine(t, i) && run_mine(t, i), "%s", asteroids[i].name);
    }
    if (t->bench) {
        int accepted = 0;
        for (int kind = MAN_NONE; kind <= MAN_CROWN; ++kind) {
            accepted += t->sets[kind];
        }
        CHECK(t->local && t->stacks >= accepted && t->reviews >= accepted && accepted + t->local <= t->jobs,
              "handwork and local station accounting");
    }
    if (t->mining)
        CHECK(t->coordinated > 0 && t->managed_packs > 0 && t->managed_lots > 0 && !t->topups,
              "automatic mining");
    if (t->automatic) {
        CHECK(t->requests[MAN_CROWN] + t->sets[MAN_CROWN] == BELT_COUNT &&
                  t->requests[MAN_MODULE] + t->sets[MAN_MODULE] == satellites(g) &&
                  (t->mining || t->topups > 0),
              "belt requests");
        for (int kind = MAN_STUDY; kind <= MAN_CROWN; ++kind)
            CHECK(t->requests[kind] + t->sets[kind] > 0, "missing request kind %d", kind);
        CHECK(t->fees && t->shipments > 0 && p->shipments == (uint64_t)t->shipments && p->guide_marks &&
                  t->auto_steps > t->shipments && !p->manifest_auto && !p->manifest_kind && !g->s.job_count,
              "dispatch accounting");
    }
    CHECK(crown_count(g) == BELT_COUNT && !p->crown_project && p->belt_flights == BELT_COUNT &&
              p->dives == t->recalls + BELT_COUNT && p->elapsed == (uint64_t)t->ticks &&
              p->elapsed == g->w.tick && wings_valid(g) && p->delivered == p->drone_ore &&
              p->drone_ore == (uint64_t)t->wing_cells && !g->w.io_error && !t->unpowered,
          "belt accounting");
    printf(
        "Crown complete: %d modules, %d new manual fabrication orders and %d mining orders for %d cells.\n",
        satellites(g), t->jobs - jobs, t->assignments + t->managed_lots - deliveries, t->wing_cells - ore);
    printf(
        "%u ticks after midnight check, %d packs on drone flights, %d items shipped, %d heavy water left.\n",
        g->w.tick - start, t->wing_packs - packs, (int)(p->cargo_sent - cargo),
        stock_count(first_machine(g, B_FUSION), M_DEUTERIUM));
    return true;
}

#include "stars.h"
#include "helios_run.h"
#include "yard_run.h"

int test_journey(void) {
    const char *run = getenv("TIMTECH_JOURNEY");
    bool queue = run && !strcmp(run, "queue");
    bool helios = queue || (run && !strcmp(run, "helios"));
    bool industry = helios || (run && !strcmp(run, "industry"));
    bool program = industry || (run && !strcmp(run, "program"));
    bool stars = program || (run && !strcmp(run, "stars"));
    bool bench = stars || (run && !strcmp(run, "bench"));
    int mining = bench || (run && !strcmp(run, "full")) ? 2 : run && !strcmp(run, "exact") ? 1 : 0;
    bool automatic = mining || (run && !strcmp(run, "auto"));
    bool belt = automatic || (run && !strcmp(run, "crown"));
    if (!belt && (!run || strcmp(run, "1"))) {
        puts("Live planet skipped. Set TIMTECH_JOURNEY to 1, crown, auto, exact, full, bench, stars, program or "
             "industry, helios or queue. See docs/journey.md.");
        return 0;
    }
    Game *g = calloc(1, sizeof *g);
    if (!g) return 1;
    game_init(g, 2177, PLANET, false);
    g->silent = true;
    const char *solo = getenv("TIMTECH_SOLAR_ONLY");
    Trip trip = {.g = g,
                 .bench = bench,
                 .program = program,
                 .industry = industry,
                 .mining = mining,
                 .automatic = automatic,
                 .solar_only = !belt && solo && !strcmp(solo, "1")};
    bool ok = play(&trip) && (!belt || complete_crown(&trip));
    if (ok && program)
        printf("At Crown: %d manual orders and %d crew orders, %d shipments.\n", trip.jobs,
               trip.assignments, trip.shipments);
    if (ok && stars) ok = second_sun(&trip);
    if (ok && program)
        printf("%d programs, %d paid studies in %d research ticks at the mainframe (%d at normal speed). "
               "%d steam for early shipping. Probes sent: %d.\n",
               trip.goals, trip.accelerated, trip.powered_ticks, trip.normal_ticks, trip.steam_fees, trip.probes);
    if (ok && belt) {
        int requests = 0;
        for (int i = MAN_STUDY; i <= MAN_HABITAT; ++i) requests += trip.requests[i];
        printf("%d order and crew confirmations, excluding menu navigation and the midnight check.\n",
               trip.jobs + requests + trip.assignments * (automatic ? 1 : 2));
        if (industry) ok = industry_results(&trip, requests);
    }
    if (ok && automatic) {
        printf("%d manual orders, %d manual drone lots, %d requests for studies + %d Hub + %d modules + %d "
               "sections, %d manual ore top-ups.\n",
               trip.jobs, trip.assignments, trip.requests[MAN_STUDY], trip.requests[MAN_HUB],
               trip.requests[MAN_MODULE], trip.requests[MAN_CROWN], trip.topups);
        if (program)
            printf("%d total shipments for %d steam and %d packs, %d steps in %d batches.\n",
                   trip.shipments, trip.steam_fees, trip.fees, trip.auto_steps, trip.auto_batches);
        else
            printf("%d shipments for %d pack%s, %d steps in %d batches.\n", trip.shipments, trip.fees,
                   trip.fees == 1 ? "" : "s", trip.auto_steps, trip.auto_batches);
    }
    if (ok && mining)
        printf("%d requests with automatic mining. %d lots for %d cells, %d packs, %d mining controls.\n",
               trip.coordinated, trip.managed_lots, trip.managed_cells, trip.managed_packs,
               trip.coordinated * mining);
    if (ok && bench) {
        printf("%d set reviews. Bench orders for %d plans, %d studies, %d Hub, %d module and %d Crown bills, "
               "covering %d stacks. %d local machine loads.\n",
               trip.reviews, trip.sets[MAN_NONE], trip.sets[MAN_STUDY], trip.sets[MAN_HUB],
               trip.sets[MAN_MODULE], trip.sets[MAN_CROWN], trip.stacks, trip.local);
    }
    if (ok && stars) {
        printf("Additional sets for %d ships, %d colonies, %d habitats. Additional Order once requests "
               "for %d ships, %d colonies, %d habitats.\n",
               trip.sets[MAN_SHIP], trip.sets[MAN_DAWN], trip.sets[MAN_HABITAT], trip.requests[MAN_SHIP],
               trip.requests[MAN_DAWN], trip.requests[MAN_HABITAT]);
    }
    if (ok && helios) ok = queue ? queue_to_helios(&trip) : raise_helios(&trip);
    game_free(g);
    free(g);
    return !ok;
}
