// Additional pilot for TIMTECH_JOURNEY=program and industry. Same live world and ledger as bench.
#include "probe.h"
#include "studies.h"

static bool deep_mine(Trip *t, Id id, Point pin, int amount, bool deploy) {
    Game *g = t->g;
    int slot = guide_mine(g, pin, id, true);
    CHECK(slot >= 0, "no survey mark for %s", name_of(id));
    if (deploy) {
        ProbePlan q;
        probe_plan(g, slot, id, &q);
        CHECK(q.routed, "probe to %s: %s", name_of(id), q.blocked);
        Stack cargo[ITEM_COUNT];
        int count = 0;
        for (int k = 1; k < ITEM_COUNT; ++k)
            if (q.cost[k]) cargo[count++] = (Stack){k, q.cost[k]};
        // Eight more drones return from each Mine once order.
        cargo[count++] = (Stack){P_DRONE, 8};
        if (!supply(t, cargo, count, 1)) return false;
        wait_ticks(t, g->s.p.transport_cooldown);
        probe_plan(g, slot, id, &q);
        CHECK(!q.blocked, "%s: %s (%s)", name_of(id), q.blocked, name_of(q.missing));
        memcpy(t->expected, g->s.p.amount, sizeof t->expected);
        for (int k = 1; k < ITEM_COUNT; k++) t->expected[k] -= q.cost[k];
        for (int k = 1; k < MAT_COUNT; k++) t->expected[k] += q.recovered[k];
        const char *why = send_probe(g, &q);
        CHECK(!why && paid(t) && g->s.p.transport_cooldown == q.cooldown, "probe: %s",
              why ? why : "payment");
        ++t->probes;
        Building *depot = building_at(g, q.depot.x, q.depot.y);
        Building *gas = building_at(g, q.generator.x, q.generator.y);
        CHECK(gas && gas->kind == B_GENERATOR && stock_count(gas, M_OIL) == q.oil, "probe fuel");
        wait_ticks(t, 1);
        CHECK(depot && depot->kind == B_DEPOT && wing_depot(g, slot) == depot - g->s.buildings &&
                  depot->fraction == 100 && gas->network == depot->network,
              "probe grid");
        t->mine_dock = (int)(depot - g->s.buildings);
        printf("Station at %d,%d, %d cells from sender, %d packs, %d oil, %d rock recovered.\n",
               (int)q.depot.x, (int)q.depot.y, q.distance, q.packs, q.oil, q.cells);
    }
    uint32_t start = g->w.tick;
    CHECK(!unlocked(g, T_TELEPORT) && wing_depot(g, slot) == t->mine_dock &&
              extract(t, slot, id, 8, inventory(g, id) + amount, NULL),
          "deep crew for %s", name_of(id));
    printf("Early mine %d %s in %u ticks, returned at %u.\n", amount, name_of(id), g->w.tick - start,
           g->w.tick);
    return true;
}

static bool pilot_program(Trip *t, int goal, bool craft_parts) {
    Game *g = t->g;
    Progress *p = &g->s.p;
    Curriculum plan;
    studies_plan(g, goal, &plan);
    int done = p->mastered, tier = p->tier, jobs = t->jobs;
    uint32_t start = g->w.tick;
    memcpy(t->expected, p->amount, sizeof t->expected);
    ProgramCrew crew = {.mining = t->industry && tier >= 6};
    CHECK(plan.count && !g->s.job_count && (crew.mining ? studies_start_mining(g, goal)
                                                       : studies_start(g, goal, craft_parts)),
          "program %d: %s", goal, studies_block(g, goal));
    if (crew.mining) {
        CHECK(p->study_mine && p->studies.craft && !p->order_count && !returning_drones(g), "mining setup");
        ++t->mine_programs;
        t->mine_studies += plan.count;
    }
    ++t->goals;
    for (int j = 0; j < plan.count; ++j) {
        int tech = plan.ids[j];
        const Tech *row = &techs[tech];
        int idle = 0, lots = t->study_lots;
        while (!p->research) {
            CHECK(program_tick(t, &crew), "program shipment");
            idle = g->s.job_count || crew.active ? 0 : idle + 1;
            CHECK(idle < 90 && g->w.tick - start < 54000, "%s: %s (%s), %d steam, %d packs",
                  row->name, studies_status(g), name_of(g->study_item), inventory(g, M_STEAM),
                  inventory(g, P_BATTERY));
        }
        if (t->study_lots > lots) ++t->mined_studies;
        CHECK(p->research == tech && p->studies.managed && studies_valid(g), "study start %s", row->name);
        for (int k = 0; k < COUNT(row->cost); k++) t->expected[row->cost[k].id] -= row->cost[k].n;
        uint32_t begun = g->w.tick;
        while (!unlocked(g, tech)) {
            CHECK(g->w.tick - begun < 10800 && program_tick(t, &crew), "program stalled on %s", row->name);
        }
        int elapsed = g->w.tick - begun;
        ++t->accelerated;
        t->normal_ticks += research_cost(g, tech);
        t->powered_ticks += elapsed;
        t->study += elapsed;
    }
    while (p->studies.running || g->s.job_count || crew.active ||
           (crew.mining && p->drone_ore != p->delivered)) {
        CHECK(g->w.tick - start < 54000 && program_tick(t, &crew), "unfinished program");
    }
    if (crew.mining)
        CHECK(!p->study_mine && p->delivered == (uint64_t)t->wing_cells && wings_valid(g),
              "program mining totals");
    CHECK(paid(t) && studies_valid(g) && p->mastered == done + plan.count && tier == p->tier && !p->won &&
              !p->research,
          "program invoice or Hub advanced");
    for (int j = 0; j < plan.count; ++j)
        if (!equip(t, plan.ids[j])) return false;
    printf("Program through %s: %d %s, %d manual orders (+%d) at tick %u.\n",
           techs[plan.ids[plan.count - 1]].name, plan.count, plan.count == 1 ? "study" : "studies", t->jobs,
           t->jobs - jobs, g->w.tick);
    fflush(stdout);
    return true;
}

static bool program_age(Trip *t, int tier) {
    switch (tier) {
    case 2:
        return craft(t, M_STEAM, 32) && pilot_program(t, T_SOLAR, true) &&
               pilot_program(t, T_MOTORS, true) && craft(t, P_BATTERY, 32) &&
               pilot_program(t, STUDY_HUB + tier, true);
    case 3:
        return pilot_program(t, T_REFINING, true) && pilot_program(t, T_ORGANIC, true) &&
               pilot_program(t, T_FLUIDS, true) && pilot_program(t, STUDY_AGE + tier, true);
    case 4:
        return pilot_program(t, T_CHIPS, true) && pilot_program(t, T_DRONES, true) &&
               craft(t, P_BATTERY, 48) && deep_mine(t, M_TI_ORE, (Point){118, 1236}, 128, true) &&
               deep_mine(t, M_W_ORE, (Point){-108, 1260}, 96, false) &&
               deep_mine(t, M_V_ORE, (Point){-207, 1376}, 64, false) &&
               deep_mine(t, M_MO_ORE, (Point){199, 1330}, 48, false) &&
               deep_mine(t, M_ND_ORE, (Point){-62, 1516}, 96, false) &&
               pilot_program(t, STUDY_AGE + tier, true);
    case 5:
        // Pin north of the tantalum seam. Its center would fall beyond
        // 768 cells, but the crew can still search 128 cells past the pin.
        if (!t->industry && !craft(t, P_DRONE, 8)) return false;
        return deep_mine(t, M_NB_ORE, (Point){135, 1780}, 192, false) &&
               deep_mine(t, M_DEEPSTONE, (Point){16, 1720}, 10, false) &&
               deep_mine(t, M_ZR_ORE, (Point){-124, 1762}, 96, false) &&
               deep_mine(t, M_IR_ORE, (Point){-38, 1853}, 64, false) &&
               deep_mine(t, M_TA_ORE, (Point){-86, 1930}, 64, false) &&
               deep_mine(t, M_ECHO, (Point){36, 1794}, 80, false) && pilot_program(t, T_CRYO, true) &&
               pilot_program(t, T_FUSION, true) && pilot_program(t, STUDY_HUB + tier, true);
    default:
        if (t->industry) {
            Game *g = t->g;
            CHECK(select_manifest(g, MAN_HUB, tier), "preview next Hub");
            // Stop for the extractor, synthesizer and particle ring.
            if (tier == 6 && !(pilot_program(t, T_CORE, true) && pilot_program(t, T_PHASE, true) &&
                               pilot_program(t, T_SPIN, true))) return false;
            return pilot_program(t, STUDY_AGE + tier, true);
        }
        // The original program route orders parts separately with Order once.
        for (int i = 1; i < TECH_COUNT; ++i) {
            if (tech_tier(i) != tier) continue;
            const Tech *p = &techs[i];
            if (!prepare(t, MAN_STUDY, i, p->cost, COUNT(p->cost)) || !pilot_program(t, i, false))
                return false;
        }
        return true;
    }
}
