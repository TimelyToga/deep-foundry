#include "game.h"

#define CHECK(test) do { \
    if (!(test)) { \
        fprintf(stderr, "Reserves %s, line %d: %s\n", __func__, __LINE__, #test); \
        return false; \
    } \
} while (0)

static void start(Game *g) {
    game_free(g);
    game_init(g, 73, EMPTY, false);
    g->silent = true;
}

static bool overflow(Game *g) {
    start(g);
    Progress *p = &g->s.p;
    int cap = storage_capacity(g, M_CU_ORE);
    gain(g, M_CU_ORE, cap);
    gain(g, M_SN_ORE, cap);
    put(&g->w, 0, 0, cell(M_CU_ORE));
    put(&g->w, 1, 0, cell(M_SN_ORE));
    CHECK(!dig(g, 0, 0, 1));
    CHECK(matter(&g->w, 0, 0) == M_CU_ORE && matter(&g->w, 1, 0) == M_SN_ORE);

    p->discard_excess[M_CU_ORE] = true;
    CHECK(dig(g, 0, 0, 1) == 1);
    CHECK(!matter(&g->w, 0, 0) && matter(&g->w, 1, 0) == M_SN_ORE);
    CHECK(inventory(g, M_CU_ORE) == cap && !p->harvested[M_CU_ORE] && !p->harvested[M_SN_ORE]);
    // Make one space. The next stroke must keep one cell and discard only the other.
    CHECK(spray(g, 0, 0, 0, M_CU_ORE));
    put(&g->w, -1, 0, cell(M_CU_ORE));
    CHECK(dig(g, 0, 0, 1) == 2 && matter(&g->w, 1, 0) == M_SN_ORE);
    CHECK(inventory(g, M_CU_ORE) == cap && p->harvested[M_CU_ORE] == 1);

    // Coal seams are stored and managed under the refined inventory ID.
    gain(g, M_COAL, storage_capacity(g, M_COAL));
    put(&g->w, 0, 0, cell(M_COAL_SEAM));
    CHECK(!dig(g, 0, 0, 0));
    p->discard_excess[M_COAL] = true;
    CHECK(dig(g, 0, 0, 0) == 1 && !p->harvested[M_COAL]);
    return true;
}

static bool boost(Game *g) {
    start(g);
    Progress *p = &g->s.p;
    p->tier = TIERS - 1;
    p->tech[T_CELLS] = p->tech[T_HARVEST] = p->tech[T_BORE] = true;
    rect_cells(&g->w, -8, -8, 17, 17, M_AE_ORE);
    int normal = dig(g, 0, 0, 8);
    CHECK(normal == 2 && cut_with_drill(g, 0, 0, 8, true) == normal);
    int cap = storage_capacity(g, M_AE_ORE);
    gain(g, M_AE_ORE, cap);
    gain(g, P_BATTERY, 1);
    CHECK(!cut_with_drill(g, 0, 0, 8, true) && inventory(g, P_BATTERY) == 1 && !p->drill_charge);
    pay(g, (Stack[]){{M_AE_ORE, 4 * (normal + 32)}}, 1, 1);
    for (int i = 1; i <= 4; i++) {
        CHECK(cut_with_drill(g, 0, 0, 8, true) == normal + 32);
        CHECK(!inventory(g, P_BATTERY) && p->drill_charge == 128 - i * 32);
    }
    CHECK(inventory(g, M_AE_ORE) == cap && p->harvested[M_AE_ORE] == (uint64_t)(6 * normal + 128));
    pay(g, (Stack[]){{M_AE_ORE, normal + 32}}, 1, 1);
    CHECK(cut_with_drill(g, 0, 0, 8, true) == normal);
    return true;
}

static bool refunds(Game *g) {
    start(g);
    int wood = storage_capacity(g, M_WOOD);
    int saw = recipe_for(g, M_SAWDUST, false);
    gain(g, M_WOOD, wood);
    CHECK(saw >= 0 && !queue_job(g, saw, 6) && !queue_job(g, saw, 3));
    CHECK(inventory(g, M_WOOD) == wood - 3 && !free_space(g, M_WOOD));
    gain(g, M_WOOD, 3);
    cancel_job(g, 1);
    CHECK(inventory(g, M_WOOD) == wood - 2 && !free_space(g, M_WOOD));
    int ticks = g->s.jobs[0].ticks;
    while (ticks--) tick_production(g);
    CHECK(g->s.job_count == 1 && inventory(g, M_SAWDUST) == 3 && free_space(g, M_WOOD) == 1);
    gain(g, M_WOOD, 2);
    cancel_job(g, 0);
    CHECK(inventory(g, M_WOOD) == wood && inventory(g, M_SAWDUST) == 3 && !g->s.job_count);

    // The crate refund alone fits. One reserved log plus its contents would overflow.
    Building *crate = place(g, B_CRATE, 0, 0, 0, false);
    CHECK(crate && stock_add(crate, M_WOOD, 1) == 1 && !queue_job(g, saw, 3));
    CHECK(!remove_building(g, crate));
    CHECK(building_at(g, 0, 0) == crate && g->placed[B_CRATE] == 1 && stock_count(crate, M_WOOD) == 1);
    CHECK(spray(g, -1, 0, 0, M_WOOD) && remove_building(g, crate));
    CHECK(storage_capacity(g, M_WOOD) == wood && inventory(g, M_WOOD) == wood - 1);
    cancel_job(g, 0);
    CHECK(inventory(g, M_WOOD) == wood && !dig(g, -1, 0, 0));

    // Each loaded belt fits on its own. Undoing both must account for all cargo.
    Building *belts[] = {place(g, B_BELT, 0, 0, 0, false), place(g, B_BELT, TILE, 0, 0, false)};
    CHECK(belts[0] && belts[1]);
    gain(g, M_STONE, storage_capacity(g, M_STONE) - 1);
    for (int i = 0; i < COUNT(belts); i++) {
        CHECK(stock_add(belts[i], M_STONE, 1) == 1 && may_remove(g, &belts[i], 1));
    }
    CHECK(!may_remove(g, belts, COUNT(belts)));
    CHECK(spray(g, -2, 0, 0, M_STONE) && may_remove(g, belts, COUNT(belts)));
    CHECK(remove_building(g, belts[0]) && remove_building(g, belts[1]));
    CHECK(inventory(g, M_WOOD) == wood && inventory(g, M_STONE) == storage_capacity(g, M_STONE));
    return true;
}

static bool kiln(Game *g) {
    start(g);
    g->s.p.tech[T_POTTERY] = true;
    gain(g, M_BRICK, 8);
    gain(g, M_CLAY, 8);
    Building *b = place(g, B_KILN_ROOM, 0, 0, 0, false);
    rect_cells(&g->w, 16, 3, 11, 11, M_BRICK);
    rect_cells(&g->w, 16, 4, 10, 9, M_AIR);
    put(&g->w, 20, 10, heated(M_CLAY, 23));
    int ri = 0;
    while (ri < recipe_count && (recipes[ri].machine != B_KILN_ROOM || recipes[ri].out.id != M_BRICK)) ri++;
    CHECK(b && ri < recipe_count);
    b->recipe = STATION_DISPATCH;
    const Recipe *r = &recipes[ri];
    CHECK(r->by.id == M_ASH && r->by.n > 0);
    for (int i = 0; i < COUNT(r->in); i++) gain(g, r->in[i].id, r->in[i].n);
    CHECK(!queue_job(g, ri, 1));
    // Fill both bins after accepting the order. Neither output nor heat may
    // escape while even one byproduct lacks space.
    int cap = storage_capacity(g, M_BRICK);
    gain(g, M_BRICK, cap);
    gain(g, M_ASH, cap);
    for (int i = 0; i < r->ticks + 5; i++) tick_production(g);
    CHECK(g->s.job_count == 1 && g->s.jobs[0].ticks == 1 && b->status == FULL);
    pay(g, &r->out, 1, 1);
    tick_production(g);
    CHECK(!b->made && read_cell(&g->w, 20, 10).t == 23 && valid_job(g, g->s.jobs));
    CHECK(inventory(g, M_BRICK) == cap - r->out.n && inventory(g, M_ASH) == cap);
    pay(g, &r->by, 1, 1);
    tick_production(g);
    CHECK(!g->s.job_count && b->made == (uint64_t)r->out.n && read_cell(&g->w, 20, 10).t == 1000);
    CHECK(inventory(g, M_BRICK) == cap && inventory(g, M_ASH) == cap);
    CHECK(!inventory(g, M_CLAY) && !inventory(g, M_COAL) && queue_job(g, ri, 1));
    return true;
}

static void simulate(World *w, int ticks) {
    while (ticks--) {
        tick_clock(w);
        sim_tick(w, 0, 0, 48, 48);
    }
}

static bool particles(Game *g) {
    start(g);
    World *w = &g->w;
    put(w, -1, 0, cell(M_CU));
    put(w, 0, 0, cell(M_COPY));
    simulate(w, 6);
    CHECK(!matter(w, 1, 0));
    put(w, 1, 0, cell(M_STONE));
    put(w, 1, -1, cell(M_INSULATOR));
    put(w, -1, -1, cell(M_INSULATOR));
    put(w, 0, -1, cell(M_STARDUST));
    simulate(w, 6);
    CHECK(matter(w, 0, -1) == M_STARDUST && dig(g, 1, 0, 0) == 1);
    simulate(w, 6);
    CHECK(!matter(w, 0, -1) && matter(w, -1, 0) == M_CU && matter(w, 1, 0) == M_CU);
    CHECK(dig(g, 1, 0, 0) == 1 && inventory(g, M_CU) == 1);
    simulate(w, 6);
    CHECK(!matter(w, 1, 0));

    // A few copper wires make many trace cells. Remelting one must not
    // return a whole unit of copper.
    put(w, 8, 0, heated(M_WIRE, 1300));
    simulate(w, 1);
    CHECK(matter(w, 8, 0) == M_SLAG_MELT);

    // Harvesting the growing tip must not reset its growth budget for free.
    put(w, 16, 0, cell(M_SAPLING));
    for (int i = 0; i < 120 && matter(w, 16, 0) == M_SAPLING; i++) simulate(w, 1);
    CHECK(matter(w, 16, 0) == M_WOOD && matter(w, 16, -1) == M_SAPLING);
    CHECK(dig(g, 16, 0, 1) == 2 && inventory(g, M_SEED) == 1);
    CHECK(!spray(g, 16, 0, 0, M_SAPLING));
    return true;
}

static bool evaporation(Game *g, bool creative) {
    game_free(g);
    game_init(g, 73, EMPTY, creative);
    World *w = &g->w;
    const Id mixtures[] = {M_BRINE, M_DIRTY, M_WET_SAND};
    const Id residues[] = {M_SALT, M_SILT, M_SAND};
    // Leave air above every hot cell so the sandbox can produce both outputs.
    for (int i = 0; i < COUNT(mixtures); i++)
        for (int x = 0; x < 32; x++) put(w, x, 4 * i, heated(mixtures[i], 140));
    simulate(w, 1);
    for (int i = 0; i < COUNT(mixtures); i++) {
        int steam = 0, solids = 0;
        for (int x = 0; x < 32; x++)
            for (int y = 4 * i - 1; y <= 4 * i; y++) {
                Id id = matter(w, x, y);
                CHECK(!id || id == M_STEAM || id == residues[i]);
                steam += id == M_STEAM;
                solids += id == residues[i];
            }
        CHECK(steam && solids && steam + solids == (creative ? 64 : 32));
    }
    return true;
}

int test_reserves(void) {
    Game *g = calloc(1, sizeof *g);
    bool ok = g && overflow(g) && boost(g) && refunds(g) && kiln(g) && particles(g) &&
              evaporation(g, false) && evaporation(g, true);
    if (g) game_free(g);
    free(g);
    return !ok;
}
