// Extra stops for TIMTECH_JOURNEY=industry, on the same planet as program.
#include "boreline.h"
#include "freight.h"

// Pack the rig before descending. Its pumps and pistons must be made at
// the workshop. A quote at a remote seam cannot operate those machines.
static bool pack_rig(Trip *t) {
    Game *g = t->g;
    BorePlan q;
    bore_plan_options(g, M_AU_ORE, 1, false, &q);
    for (int i = 0; i < COUNT(q.parts); ++i) {
        Stack s = q.parts[i];
        if (s.n) CHECK(craft(t, s.id, s.n), "pack %s", name_of(s.id));
    }
    return craft(t, M_STEAM, 32);
}

// Replace the four gold strokes with a working line. The pilot knows the
// seam, but the player-facing survey picks the actual three tiles.
static bool gold_line(Trip *t) {
    Game *g = t->g;
    Progress *p = &g->s.p;
    CHECK(!p->reserve_steam && !p->bore_freight && !p->drilled, "expected fresh freight settings");
    p->reserve_steam = 8;
    ++t->setup;
    int jobs = t->jobs;
    CHECK(inventory(g,M_STEAM) >= 32, "steam for gold line");
    BorePlan q;
    t->setup += 2; // Select native gold and Wide.
    bore_plan_options(g, M_AU_ORE, 1, false, &q);
    CHECK(q.ore >= 70 && q.dig <= 4, "gold quote %d ore, %d clearance steam", q.ore, q.dig);
    SupplyBill bill;
    bore_bill(g, &q, &bill);
    CHECK(bill.need[P_PLATE] == 2 && t->jobs == jobs, "packed wide rig");
    CHECK(!q.blocked && q.dig <= 4 && q.ore >= 70 && q.fuel * BORE_CUTS >= q.ore,
          "gold line %d ore, %d fuel, %d dig, %d steam, %s", q.ore, q.fuel, q.dig, inventory(g, M_STEAM),
          q.blocked ? q.blocked : "short quote");
    invoice(t, q.parts, COUNT(q.parts), 1);
    t->expected[M_STEAM] -= q.fuel + q.dig;
    CHECK(!q.discard, "gold line spoil");
    for (int i = 0; i < 3; i++)
        for (int y = 0; y < TILE; y++)
            for (int x = 0; x < TILE; x++) {
                Id id = matter(&g->w, q.x + x - i * dx[q.dir] * TILE, q.y + y - i * dy[q.dir] * TILE);
                if (id) ++t->expected[id];
            }
    const char *why = bore_build(g, &q);
    CHECK(!why && paid(t) && inventory(g, M_STEAM) >= p->reserve_steam, "gold bore %s", why ? why : "cost");
    Building *b = building_at(g, q.x, q.y);
    CHECK(b && b->level == 1 && b->filter == q.item && bore_crate(g, b) && stock_count(b, M_STEAM) == q.fuel,
          "missing upgraded bore");
    set_freight(g, true);
    t->setup += 2; // Build line and enable Auto freight.
    CHECK(freight_enabled(g), "cannot ship");
    t->gold = q.ore;
    t->gold_fuel = q.fuel;
    t->gold_start = g->w.tick;
    printf("Gold bore at %d,%d for %d ore, %d fuel, %d clearance steam, %d manual orders at tick %u.\n",
           (int)q.x, (int)q.y, q.ore, q.fuel, q.dig, t->jobs - jobs, g->w.tick);
    return true;
}

// Allow delivery to overlap the return trip, research and fabrication.
// Step records freight separately from the regular recipe ledger.
static bool gold_arrived(Trip *t) {
    Game *g = t->g;
    Progress *p = &g->s.p;
    Building *b = first_machine(g, B_DRILL);
    CHECK(b && b->made == (uint64_t)t->gold && p->drilled == (uint64_t)t->gold &&
              !bore_remaining(g, b, NULL) && !stock_count(b, M_STEAM) &&
              b->fuel == t->gold_fuel * BORE_CUTS - t->gold,
          "gold cuts %d/%d", (int)p->drilled, t->gold);
    CHECK(p->bore_shipped == p->drilled && !freight_waiting(g, M_AU_ORE) &&
              p->bore_shipping_steam == (p->drilled + BORE_FREIGHT - 1) / BORE_FREIGHT &&
              t->gold_end > t->gold_start && inventory(g, M_AU_ORE) >= t->gold,
          "gold freight %d for %d steam, %s", (int)p->bore_shipped, (int)p->bore_shipping_steam,
          freight_status(g));
    printf("Auto freight shipped %d gold for %d steam in %u ticks.\n", t->gold, (int)p->bore_shipping_steam,
           t->gold_end - t->gold_start);
    return true;
}

static bool hub_crew(Trip *t, const Stage *s, int tier) {
    Game *g = t->g;
    CHECK(select_manifest(g, MAN_HUB, tier), "preview crew");
    keep_hub_crew(g, true);
    ++t->setup;
    SupplyBill bill;
    CHECK(manifest_bill(g, MAN_HUB, tier, &bill) && bill.need[P_DRONE] == 16 + EXTRA_CREW,
          "missing optional crew");
    CHECK(prepare(t, MAN_HUB, tier, s->cost, COUNT(s->cost)) && inventory(g, P_DRONE) >= 16 + EXTRA_CREW,
          "crew production");
    int fleet = inventory(g, P_DRONE);
    invoice(t, s->cost, COUNT(s->cost), 1);
    CHECK(deliver(g) && paid(t) && !g->s.p.keep_hub_crew && inventory(g, P_DRONE) == fleet - 16,
          "crew payment");
    printf("Prepared %d drones at Hub 5, kept %d.\n", fleet, inventory(g, P_DRONE));
    return true;
}

typedef struct {
    bool mining;
    int active, loaded;
} ProgramCrew;

// Follow the lots from assignment through delivery. A chapter can change the
// number of cuts per pack. Price each flight before this tick's research.
static bool program_tick(Trip *t, ProgramCrew *crew) {
    if (!crew->mining) return dispatch_tick(t);
    Game *g = t->g;
    Progress *p = &g->s.p;
    int rate = wing_pack(g), credit = 0;
    for (int i = 0; i < MAX_MARKS; i++)
        credit += p->wings[i].charge;
    uint64_t ore = p->drone_ore, packs = g->drone_packs;
    CHECK(dispatch_tick(t), "program dispatch");
    CHECK(!p->order_count && !p->manifest_mine && !p->manifest_auto && p->manifest_kind == MAN_HUB &&
              p->manifest_id == p->tier && !p->manifest_level,
          "program changed other orders");
    int active = 0, loaded = 0;
    for (int i = 0; i < MAX_MARKS; i++) {
        Wing *w = &p->wings[i];
        credit -= w->charge;
        if (!w->drones) continue;
        int bit = 1 << i;
        active |= bit;
        if (w->cargo) loaded |= bit;
        CHECK(g->wing_status[i] != W_EMPTY && g->wing_status[i] != W_FUEL, "study mine %s, %s",
              name_of(w->raw), wing_states[g->wing_status[i]]);
        if (!(crew->active & bit) || ((crew->loaded & bit) && !w->cargo && !w->recovered)) {
            CHECK(p->wing_lot[i] == w->goal && w->goal > 0 && wings_valid(g), "study lot");
            t->expected[mined(w->raw)] += w->goal;
            t->wing_cells += w->goal;
            t->study_cells += w->goal;
            ++t->study_lots;
        }
    }
    crew->active = active;
    crew->loaded = loaded;
    int n = (int)(g->drone_packs - packs);
    CHECK(n * rate + credit == (int)(p->drone_ore - ore), "study flight charge");
    t->expected[P_BATTERY] -= n;
    t->wing_packs += n;
    t->study_packs += n;
    return true;
}

// Estimate order controls. Reviews, travel and final payments are separate.
static bool industry_results(Trip *t, int requests) {
    Game *g = t->g;
    Progress *p = &g->s.p;
    CHECK(t->mine_studies == 16 && t->mine_programs < t->mine_studies && t->mined_studies > 1 &&
              t->study_packs > 0 && t->setup == 6 &&
              !t->requests[MAN_STUDY] && !t->topups && !p->study_mine && !p->keep_hub_crew &&
              p->bore_shipped == (uint64_t)t->gold && p->reserve_steam == 8 && freight_enabled(g) &&
              g->drone_packs == (uint64_t)t->wing_packs && g->shipping_packs == (uint64_t)t->fees,
          "industry results");
    printf(
        "Study mining: %d programs covered %d studies, %d sent crews. %d lots for %d cells and %d packs.\n",
        t->mine_programs, t->mine_studies, t->mined_studies, t->study_lots, t->study_cells, t->study_packs);
    int orders = t->jobs + requests + t->assignments;
    int starts = p->mastered - t->accelerated + t->goals + t->probes;
    int options = t->coordinated * t->mining + t->goals;
    printf("%d confirmations including study starts and probe. %d mining and program settings. "
           "%d bore, freight and crew setup actions. %d combined.\n",
           orders + starts, options, t->setup, orders + starts + options + t->setup);
    printf("Steam: %d made, %d harvested, %d in pack. Cell packs: %d made, %d left.\n", (int)p->made[M_STEAM],
           (int)p->harvested[M_STEAM], inventory(g, M_STEAM), (int)p->made[P_BATTERY],
           inventory(g, P_BATTERY));
    return true;
}
