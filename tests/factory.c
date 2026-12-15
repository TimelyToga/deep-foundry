#define _POSIX_C_SOURCE 200809L
#include "game.h"
#include "solar.h"
#include <time.h>
#include <unistd.h>

#define CHECK(test)                                                                                          \
    do {                                                                                                     \
        if (!(test)) {                                                                                       \
            fprintf(stderr, "Factory line %d: %s\n", __LINE__, #test);                                       \
            return false;                                                                                    \
        }                                                                                                    \
    } while (0)

static void fresh(Game *g) {
    game_free(g);
    game_init(g, 17, EMPTY, true);
    g->silent = true;
}
static void step(Game *g, int ticks) {
    while (ticks--) {
        tick_clock(&g->w);
        tick_factory(g);
    }
}
static Building *put_site(Game *g, int kind, int x, int y, int dir) {
    return place(g, kind, x * TILE, y * TILE, dir, false);
}
static int total(Game *g, Id id) {
    int n = inventory(g, id);
    for (int i = 0; i < g->s.used; i++) n += stock_count(&g->s.buildings[i], id);
    return n;
}
static bool starter_cost(Game *g) {
    game_free(g);
    game_init(g, 17, EMPTY, false);
    g->silent = true;
    // Test the actual campaign construction and operating costs of the
    // first example, starting with the technology and its purchased parts.
    g->s.p.tech[T_MILL] = true;
    int line[] = {B_CRATE, B_BELT, B_CRUSHER, B_BELT, B_CRATE};
    g->s.p.amount[M_WOOD] = 0;
    for (int i = 0; i < COUNT(line); i++) {
        for (int j = 0; j < 3; j++) {
            Stack price = machines[line[i]].cost[j];
            gain(g, price.id, price.n);
        }
        CHECK(put_site(g, line[i], i, 0, 0));
    }
    for (int i = 1; i < ITEM_COUNT; i++) CHECK(!inventory(g, i));
    Building *mill = g->s.buildings + 2;
    CHECK(station_accepts(g, mill, M_CU_ORE) && !station_accepts(g, mill, M_TI_ORE));
    stock_add(g->s.buildings, M_CU_ORE, 2);
    step(g, 100);
    CHECK(!total(g, M_CU_ORE) && stock_count(g->s.buildings + 4, M_CU_GRIT) == 2);
    CHECK(!inventory(g, M_CU_GRIT) && g->s.p.made[M_CU_GRIT] == 2);
    CHECK(g->s.p.line_made[M_CU_GRIT] == 2 && g->s.p.conveyed == 4);
    return true;
}
static bool manual_load(Game *g) {
    game_free(g);
    game_init(g, 17, EMPTY, false);
    g->silent = true;
    g->s.p.tech[T_POTTERY] = true;
    g->s.bot.x = 8;
    gain(g, M_BRICK, 8); gain(g, M_CLAY, 4);
    Building *kiln = put_site(g, B_KILN, 0, 0, 0);
    CHECK(kiln && !accepts_orders(kiln));
    CHECK(station_set(g,kiln,STATION_DISPATCH,false)); // logistics locked
    StationLoad bill;
    CHECK(station_load(g, kiln, 1, &bill, true));
    int ri = recipe_for(g, M_BRICK, false);
    CHECK(ri >= 0 && recipes[ri].machine == B_KILN);
    kiln->recipe = ri;
    CHECK(!accepts_orders(kiln));
    gain(g, M_CLAY, 13);
    CHECK(stock_add(kiln, M_CLAY, 2) == 2);
    CHECK(station_load(g, kiln, 2, &bill, true) && bill.missing == M_COAL);
    CHECK(bill.count == 2 && inventory(g, M_CLAY) == 13 && stock_count(kiln, M_CLAY) == 2);
    gain(g, M_COAL, 5);
    Building copy = *kiln;
    CHECK(station_load(g, &copy, 1, NULL, true));
    g->s.bot.x = 990;
    CHECK(station_load(g, kiln, 1, NULL, true) && !station_limit(g,kiln));
    g->s.bot.x = 8;
    kiln->filter = M_CLAY;
    CHECK(station_load(g, kiln, 1, NULL, true) && !station_limit(g,kiln));
    kiln->filter = 0;
    for (int i = 8; i < STOCK; i++) kiln->slots[i] = (Stack){M_SAND, BATCH};
    CHECK(station_load(g, kiln, 1, NULL, true));
    CHECK(stock_take(kiln, M_SAND, INT_MAX) == 4 * BATCH);
    CHECK(stock_add(kiln, M_SAND, 7 * BATCH) == 7 * BATCH);
    CHECK(station_load(g, kiln, 1, NULL, true));
    CHECK(stock_take(kiln, M_SAND, INT_MAX) == 7 * BATCH);
    CHECK(station_limit(g,kiln) == 3 && !station_load(g, kiln, 2, &bill, false));
    CHECK(bill.count == 2 && !bill.loaded && bill.need[0].n == 8 && bill.need[1].n == 2);
    CHECK(inventory(g, M_CLAY) == 13 && inventory(g, M_COAL) == 5 && stock_count(kiln,M_CLAY) == 2);
    CHECK(!station_load(g, kiln, 1, NULL, true));
    CHECK(!station_load(g, kiln, 2, &bill, true) && bill.loaded == 1);
    CHECK(station_load(g, kiln, 2, &bill, true) && bill.loaded == 2 && !bill.count);
    CHECK(inventory(g, M_CLAY) == 5 && inventory(g, M_COAL) == 3);
    CHECK(stock_count(kiln, M_CLAY) == 10 && stock_count(kiln,M_COAL) == 2);
    step(g, 11);
    CHECK(kiln->progress == 11 && !g->s.job_count);
    char path[] = "/tmp/timtech-kiln-XXXXXX";
    int fd = mkstemp(path);
    CHECK(fd >= 0);
    close(fd);
    bool restored = save_game(g, path) && load_game(g, path);
    unlink(path);
    CHECK(restored);
    kiln = building_at(g, 0, 0);
    CHECK(kiln && kiln->recipe == ri && kiln->progress == 11 && stock_count(kiln, M_CLAY) == 10);
    step(g, 2 * recipes[ri].ticks - 11);
    CHECK(stock_count(kiln,M_BRICK) == 20 && stock_count(kiln,M_ASH) == 2 && kiln->made == 20);
    CHECK(!inventory(g,M_BRICK) && !inventory(g,M_ASH) && !g->s.job_count && !g->s.p.shipments);
    kiln->recipe = -1;
    CHECK(!accepts_orders(kiln));
    g->s.p.tier=1;
    g->s.p.tech[T_LOGISTICS]=true;
    CHECK(station_set(g,kiln,STATION_DISPATCH,false)); // output still inside
    CHECK(stock_take(kiln,M_BRICK,20) == 20 && stock_take(kiln,M_ASH,2) == 2 && !accepts_orders(kiln));
    CHECK(!station_set(g,kiln,STATION_DISPATCH,false) && accepts_orders(kiln));
    CHECK(!station_accepts(g,kiln,M_CLAY));
    CHECK(station_set(g,kiln,ri,false) && accepts_orders(kiln));
    int vial=recipe_for(g,P_GLASS,false);
    CHECK(vial>=0 && station_set(g,kiln,vial,true) && accepts_orders(kiln));
    CHECK(!station_set(g,kiln,STATION_INPUTS,false));
    // Research finishes after factory tick. No extra tick before loading.
    CHECK(!station_accepts(g,kiln,M_LIME_ROCK));
    g->s.p.tier=1;
    g->s.p.tech[T_IRON]=true;
    CHECK(station_accepts(g,kiln,M_LIME_ROCK));
    kiln->recipe=recipe_for(g,M_LIME,false);
    gain(g,M_CHAR,1);gain(g,M_LIME_ROCK,4);
    CHECK(!station_load(g,kiln,1,NULL,true));
    return true;
}
static bool storage(Game *g) {
    fresh(g);
    Building *a = put_site(g, B_CRATE, 0, 0, 0);
    Building *belt = put_site(g, B_BELT, 1, 0, 0);
    Building *b = put_site(g, B_CRATE, 2, 0, 0);
    CHECK(a && b && belt);
    CHECK(stock_add(a, P_GYRO, INT_MAX) == STOCK * BATCH);
    CHECK(stock_take(a, P_GYRO, INT_MAX) == STOCK * BATCH);
    CHECK(stock_take(a, P_GYRO, 1) == 0);
    CHECK(stock_add(a, P_GYRO, 1031) == 1031);
    CHECK(stock_add(b, M_SAND, INT_MAX) == STOCK * BATCH);
    step(g, 160);
    CHECK(total(g, P_GYRO) == 1031 && stock_count(b, P_GYRO) == 0 && belt->status == FULL);
    CHECK(!g->s.p.conveyed);
    CHECK(stock_take(b, M_SAND, BATCH + 1) == BATCH + 1);
    step(g, 1200);
    CHECK(total(g, P_GYRO) == 1031 && stock_count(b, P_GYRO) == BATCH);
    CHECK(g->s.p.conveyed == BATCH);
    CHECK(total(g, M_SAND) == 11 * BATCH - 1);
    Building *depot = put_site(g, B_DEPOT, 3, 0, 0);
    put_site(g, B_SOLAR, 3, -1, 0);
    CHECK(stock_add(depot, P_ARM, 20) == 20);
    g->s.p.amount[P_ARM] = storage_capacity(g, P_ARM) - 1;
    step(g, 40);
    CHECK(stock_count(depot, P_ARM) == 19 && inventory(g, P_ARM) == storage_capacity(g, P_ARM));
    CHECK(g->s.p.delivered == 1);
    return true;
}
static bool jams(Game *g) {
    fresh(g);
    Building *b = put_site(g, B_BOILER, 0, 0, 0);
    stock_add(b, M_WATER, 4);
    stock_add(b, M_COAL, 1);
    // One available output slot. Steam fits, but the ash does not.
    for (int i = 8; i < 11; i++) b->slots[i] = (Stack){M_STEAM, BATCH};
    step(g, 100);
    CHECK(b->status == FULL && stock_count(b, M_WATER) == 4 && stock_count(b, M_COAL) == 1);
    CHECK(!b->made && stock_count(b, M_STEAM) == 3 * BATCH && !stock_count(b, M_ASH));
    stock_take(b, M_STEAM, 8);
    step(g, 30);
    CHECK(b->made == 8 && stock_count(b, M_STEAM) == 3 * BATCH && stock_count(b, M_ASH) == 1);
    CHECK(!stock_count(b, M_WATER) && !stock_count(b, M_COAL));
    CHECK(g->s.p.line_made[M_STEAM] == 8 && g->s.p.line_made[M_ASH] == 1);
    fresh(g);
    Building *end = put_site(g, B_BELT, 1, 0, 0);
    CHECK(stock_add(end, P_BEACON, 3) == 3);
    step(g, 300);
    CHECK(stock_count(end, P_BEACON) == 3 && end->status == FULL);
    Building *box = put_site(g, B_CRATE, 2, 0, 0);
    box->disabled = true;
    step(g, 20);
    CHECK(!stock_count(box, P_BEACON));
    box->disabled = false;
    step(g, 10);
    CHECK(stock_count(box, P_BEACON) == 3);
    return true;
}
static bool transport(Game *g) {
    fresh(g);
    Building *src = put_site(g, B_CRATE, -2, 0, 0);
    put_site(g, B_ARM, -1, 0, 0);
    Building *sort = put_site(g, B_SORTER, 0, 0, 0);
    Building *split = put_site(g, B_SPLITTER, 1, 0, 0);
    Building *a = put_site(g, B_CRATE, 2, 0, 0);
    Building *b = put_site(g, B_CRATE, 1, 1, 0);
    Building *c = put_site(g, B_CRATE, 0, 1, 0);
    CHECK(a && b && c && split && src && sort);
    sort->filter = P_WIRE;
    stock_add(src, P_WIRE, 36);
    stock_add(src, M_COAL, 64);
    step(g, 400);
    CHECK(stock_count(c, P_WIRE) == 36 && stock_count(c, M_COAL) == 0);
    CHECK(stock_count(a, M_COAL) == 32 && stock_count(b, M_COAL) == 32);
    CHECK(total(g, P_WIRE) == 36 && total(g, M_COAL) == 64);
    fresh(g);
    src = put_site(g, B_CRATE, 0, 0, 0);
    put_site(g, B_ARM, 1, 0, 0);
    put_site(g, B_ASSEMBLER, 2, 0, 0);
    put_site(g, B_BELT, 3, 0, 0);
    b = put_site(g, B_CRATE, 4, 0, 0);
    stock_add(src, P_COIL, 999);
    stock_add(src, P_ROTOR, 999);
    stock_add(src, P_CIRCUIT, 999);
    stock_add(src, M_STEAM, 999);
    step(g, 80);
    CHECK(stock_count(b, P_MOTOR) == 4 && total(g, P_COIL) == 996 && total(g, M_STEAM) == 997);
    fresh(g);
    src = put_site(g, B_CRATE, -4, 2, 3);
    for (int i = 1; i >= -5; i--) put_site(g, B_LIFT, -4, i, 3);
    b = put_site(g, B_CRATE, -4, -6, 0);
    stock_add(src, M_CLAY, 512);
    step(g, 5);
    CHECK(!stock_count(b, M_CLAY));
    step(g, 36);
    CHECK(stock_count(b, M_CLAY) == 512);
    fresh(g);
    Building *in = put_site(g, B_SUPPLY, 0, 0, 0);
    put_site(g, B_BELT, 1, 0, 0);
    put_site(g, B_WARP, 2, 0, 0);
    put_site(g, B_WARP, 30000, 0, 1);
    Building *out = put_site(g, B_CRATE, 30000, 1, 0);
    put_site(g, B_SOLAR, 0, -2, 0)->level = 3;
    put_site(g, B_SOLAR, 30000, -2, 0)->level = 3;
    gain(g, P_COIL, 31);
    gain(g, P_WIRE, 15);
    step(g, 60);
    CHECK(inventory(g, P_COIL) == 31);
    in->filter = P_COIL;
    step(g, 300);
    CHECK(total(g, P_COIL) == 31 && stock_count(out, P_COIL) == 31 && inventory(g, P_WIRE) == 15);
    CHECK(g->s.p.conveyed == 31 && g->s.p.folded == 31);
    return true;
}
static bool liquids(Game *g) {
    fresh(g);
    put_site(g, B_PUMP, 0, 0, 0);
    put_site(g, B_PIPE, 1, 0, 0);
    Building *tap = put_site(g, B_OUTLET, 2, 0, 0);
    rect_cells(&g->w, -1, 0, 1, TILE, M_WATER);
    rect_cells(&g->w, 48, 0, 1, TILE, M_BRICK);
    step(g, 100);
    CHECK(total(g, M_WATER) == 16 && stock_count(tap, M_WATER) == 16);
    rect_cells(&g->w, 48, 0, 1, TILE, M_AIR);
    step(g, 100);
    CHECK(total(g, M_WATER) == 0);
    for (int j = 0; j < 16; j++) CHECK(matter(&g->w, 48, j) == M_WATER);
    fresh(g);
    put_site(g, B_PUMP, 0, 0, 0);
    put_site(g, B_PIPE, 1, 0, 0);
    Building *boiler = put_site(g, B_BOILER, 2, 0, 0);
    put_site(g, B_PIPE, 3, 0, 0);
    Building *turbine = put_site(g, B_TURBINE, 4, 0, 0);
    Building *bank = put_site(g, B_BATTERY, 6, 0, 0);
    rect_cells(&g->w, -1, 0, 1, TILE, M_WATER);
    stock_add(boiler, M_COAL, 1);
    step(g, 240);
    CHECK(boiler->made && stock_count(boiler, M_ASH) == 1);
    CHECK(turbine->network == bank->network && bank->energy > 0);
    CHECK(!total(g, M_COAL) && g->s.p.harvested[M_WATER] == 16);
    CHECK(!g->s.p.drilled);
    return true;
}
static bool mining(Game *g) {
    fresh(g);
    Building *d = put_site(g, B_DRILL, 0, 0, 2);
    put_site(g, B_BELT, 1, 0, 0);
    Building *out = put_site(g, B_CRATE, 2, 0, 0);
    rect_cells(&g->w, -12, 7, 12, 2, M_COAL_SEAM);
    step(g, 80);
    CHECK(!d->made);
    stock_add(d, M_STEAM, 1);
    step(g, 100);
    CHECK(d->made == 8 && stock_count(out, M_COAL) == 8 && !stock_count(d, M_STEAM));
    CHECK(upgrade_machine(g, d));
    step(g, 80);
    CHECK(d->made == 8);
    put_site(g, B_SOLAR, 0, -1, 0);
    step(g, 320);
    CHECK(d->made == 24 && total(g, M_COAL) == 24);
    CHECK(g->s.p.harvested[M_COAL] == 24);
    CHECK(g->s.p.drilled == 24);
    return true;
}
static bool mine_shaft(Game *g) {
    for (int dir = 0; dir < 4; ++dir) {
        fresh(g);
        Building *d = put_site(g, B_DRILL, 0, 0, dir);
        CHECK(d && stock_add(d, M_STEAM, 1));
        rect_cells(&g->w, dx[dir] * 4 * TILE, dy[dir] * 4 * TILE, TILE, TILE, M_CU_ORE);
        step(g, 16);
        CHECK(d->made == 1 && d->counter == 3 * TILE && d->fuel == 7);
        Building *wall = put_site(g, B_CRATE, 2 * dx[dir], 2 * dy[dir], 0);
        CHECK(wall);
        wall->disabled = true;
        step(g, 80);
        CHECK(d->status == WRONG_MATERIAL && d->made == 1 && d->fuel == 7);
        CHECK(remove_building(g, wall));
        step(g, 80);
        CHECK(d->made == 8 && !d->fuel && stock_count(d, M_CU_ORE) == 8);
    }
    fresh(g);
    // A remote bore can reach the last row of the longest orbital shaft.
    Pos x = 1000000, y = TILE + 17 * 512 - 1;
    Building *d = place(g, B_DRILL, x, 0, 1, false);
    CHECK(d && stock_add(d, M_STEAM, 1));
    d->level = 3;
    put(&g->w, x + 8, y, cell(M_CU_ORE));
    step(g, 128);
    CHECK(!d->made && stock_count(d, M_STEAM) == 1);
    g->s.p.orbital[1] = 16;
    step(g, 17 * 128);
    CHECK(d->made == 1 && d->fuel == 7 && !matter(&g->w, x + 8, y));
    // Maximum orbital reach can exceed the margin at the survey boundary.
    Building *edge = place(g, B_DRILL, LIMIT - 8192, 0, 0, false);
    CHECK(edge && stock_add(edge, M_STEAM, 1));
    edge->level = 3;
    step(g, 17 * 128);
    CHECK(edge->status == WRONG_MATERIAL && !edge->made && stock_count(edge, M_STEAM) == 1);
    return true;
}
static bool paid_room(Game *g) {
    fresh(g);
    Building *kiln = put_site(g, B_KILN_ROOM, 0, 0, 0);
    rect_cells(&g->w, 16, 3, 11, 11, M_BRICK);
    rect_cells(&g->w, 16, 4, 10, 9, M_AIR);
    put(&g->w, 20, 10, heated(M_CLAY, 23));
    int ri = 0;
    while (ri < recipe_count && recipes[ri].machine != B_KILN_ROOM) ++ri;
    CHECK(kiln && ri + 1 < recipe_count && recipes[ri + 1].machine == B_KILN_ROOM);
    Recipe *r = &recipes[ri];
    for (int i = 0; i < COUNT(r->in); ++i)
        if (r->in[i].n) gain(g, r->in[i].id, r->in[i].n);
    CHECK(!station_set(g,kiln,STATION_DISPATCH,false));
    CHECK(!queue_job(g, ri, 1));
    for (int i = 0; i < r->ticks - 1; ++i) {
        step(g, 1);
        tick_production(g);
    }
    CHECK(g->s.job_count == 1 && g->s.jobs[0].ticks == 1);
    cancel_job(g, 0);
    CHECK(!kiln->made && read_cell(&g->w, 20, 10).t == 23);
    for (int i = 0; i < COUNT(r->in); ++i) {
        Stack s = r->in[i];
        if (s.n) CHECK(inventory(g, s.id) == s.n && stock_add(kiln, s.id, s.n) == s.n);
    }
    // Changing recipes discards unfinished work without consuming inputs.
    kiln->recipe = ri;
    step(g, r->ticks - 1);
    kiln->recipe = ri + 1;
    step(g, 1);
    CHECK(!kiln->made && !kiln->progress && read_cell(&g->w, 20, 10).t == 23);
    for (int i = 0; i < COUNT(r->in); ++i)
        if (r->in[i].n) CHECK(stock_count(kiln, r->in[i].id) == r->in[i].n);
    CHECK(queue_job(g, ri, 1) && !g->s.job_count);
    kiln->recipe = -1;
    CHECK(queue_job(g, ri, 1)); // local ingredients still belong to the kiln
    for (int i = 0; i < COUNT(r->in); ++i) {
        Stack s = r->in[i];
        if (s.n) CHECK(stock_take(kiln,s.id,s.n)==s.n);
    }
    CHECK(!station_set(g,kiln,STATION_DISPATCH,false));
    CHECK(!queue_job(g, ri, 1));
    for (int i = 0; i < r->ticks; ++i) {
        step(g, 1);
        tick_production(g);
    }
    CHECK(!g->s.job_count && inventory(g, r->out.id) == r->out.n && read_cell(&g->w, 20, 10).t == 1000);
    CHECK(!g->s.p.line_made[r->out.id] && !g->s.p.line_made[r->by.id]);
    return true;
}
static bool room_test(Game *g) {
    fresh(g);
    for (int k = B_KILN_ROOM; k <= B_PLASMA_ROOM; k++) {
        int x = (k - B_KILN_ROOM) * 64;
        Building *b = place(g, k, x, 0, 0, false);
        Id wall = k == B_KILN_ROOM ? M_BRICK : k == B_BLAST_ROOM ? M_FIREBRICK : M_CERAMIC;
        int temp;
        CHECK(room_check(g, b, &temp) == 0);
        rect_cells(&g->w, x + 16, 3, 11, 11, wall);
        rect_cells(&g->w, x + 16, 4, 10, 9, M_AIR);
        CHECK(room_check(g, b, &temp) == 1);
        put(&g->w, x + 26, 8, cell(M_STONE));
        CHECK(room_check(g, b, &temp) == -1);
        put(&g->w, x + 26, 8, cell(M_AIR));
        CHECK(room_check(g, b, &temp) == 0);
        int i = 0;
        while (i < recipe_count && recipes[i].machine != k) i++;
        CHECK(i < recipe_count);
        Recipe *r = &recipes[i];
        b->recipe = i;
        for (int j = 0; j < 4; j++) stock_add(b, r->in[j].id, r->in[j].n);
        step(g, r->ticks + 1);
        CHECK(b->status == NEED_ROOM && !b->made);
        put(&g->w, x + 26, 8, cell(wall));
        put(&g->w, x + 20, 10, cell(M_SAND));
        step(g, r->ticks);
        CHECK(b->made == (uint64_t)r->out.n && read_cell(&g->w, x + 20, 10).t > 100);
    }
    // Reuse the kiln in a running particle world. Its second batch should
    // also fire the physically separate bed of clay inside the chamber.
    Building *kiln = building_at(g, 0, 0);
    const Recipe *r = &recipes[kiln->recipe];
    for (int j = 0; j < 4; j++) stock_add(kiln, r->in[j].id, r->in[j].n);
    rect_cells(&g->w, 19, 11, 4, 2, M_CLAY);
    for (int i = 0; i < r->ticks + 10; i++) tick_game(g, 0, 0, 0);
    int fired = 0;
    for (int y = 4; y <= 12; y++)
        for (int x = 16; x <= 25; x++) fired += matter(&g->w, x, y) == M_BRICK;
    CHECK(fired == 8 && kiln->made == 2u * (unsigned)r->out.n);
    return true;
}

static bool stations(Game *g) {
    fresh(g);
    // Every type with a crafting interface can complete a genuine recipe on
    // its own stock without adding materials to the player's backpack.
    for (int k = 1; k < B_KILN_ROOM; k++) {
        if (!processor(k) || k == B_LAB) continue;
        int ri = 0;
        while (ri < recipe_count && recipes[ri].machine != k) ri++;
        CHECK(ri < recipe_count);
        Recipe *r = &recipes[ri];
        int x = k * 20;
        Building *b = put_site(g, k, x, 0, 0);
        CHECK(b);
        b->recipe = ri;
        for (int j = 0; j < 4; j++) {
            Stack s = r->in[j];
            if (!s.n) continue;
            CHECK(station_accepts(g, b, s.id));
            CHECK(stock_add(b, s.id, s.n) == s.n);
        }
        if (watts_used(b)) {
            step(g, 2);
            CHECK(b->status == NO_POWER && !b->made);
            Building *source = put_site(g, B_FUSION, x + 1, 0, 0);
            stock_add(source, M_DEUTERIUM, 1);
        }
        step(g, r->ticks - 1);
        CHECK(!b->made);
        step(g, 1);
        CHECK(b->made == (uint64_t)r->out.n);
        CHECK(stock_count(b, r->out.id) >= r->out.n && !inventory(g, r->out.id));
        if (r->by.n) CHECK(stock_count(b, r->by.id) >= r->by.n);
    }
    return true;
}
// Set up one powered fixture per machine type, including room walls, then
// run each recipe in campaign mode. The only stock is the exact input bill.
// This catches invalid filters and recipes that exist only on a menu.
static bool all_recipes(Game *g) {
    int tested=0;
    for(int k=0;k<B_COUNT;k++) {
        if(k&&!processor(k))continue;
        fresh(g);
        Building *b=k ? put_site(g,k,0,0,0) : NULL;
        CHECK(!k||b);
        if(k>=B_KILN_ROOM&&k<=B_PLASMA_ROOM){
            Id wall=k==B_KILN_ROOM ? M_BRICK : k==B_BLAST_ROOM ? M_FIREBRICK : M_CERAMIC;
            rect_cells(&g->w,16,3,11,11,wall);
            rect_cells(&g->w,16,4,10,9,M_AIR);
            CHECK(room_check(g,b,NULL)==1);
        }
        if(b&&watts_used(b)){
            Building *ring=put_site(g,B_FUSION,-1,0,0);
            CHECK(ring&&stock_add(ring,M_DEUTERIUM,64)==64);
        }
        g->s.p.sandbox=false;
        g->s.p.tier=TIERS-1;
        memset(g->s.p.tech,1,sizeof g->s.p.tech);
        for(int i=0;i<recipe_count;i++){
            const Recipe *r=recipes+i;
            if(r->machine!=k)continue;
            memset(g->s.p.amount,0,sizeof g->s.p.amount);
            for(int j=0;j<COUNT(r->in);j++)if(r->in[j].n)gain(g,r->in[j].id,r->in[j].n);
            const char *why=b ? station_set(g,b,i,true) : queue_handwork(g,i,r->out.n);
            if(why)fprintf(stderr,"Cannot start %s at %s: %s\n",name_of(r->out.id),machines[k].name,why);
            CHECK(!why);
            for(Id id=1;id<ITEM_COUNT;id++)CHECK(!inventory(g,id));
            int ticks=batch_ticks(g,b,i,1);
            CHECK(ticks>0);
            if(b){
                CHECK(!g->s.job_count&&!accepts_orders(b));
                step(g,ticks-1);
                CHECK(!station_ready(b));
                step(g,1);
                CHECK(station_ready(b)&&!inventory(g,r->out.id));
                for(int j=0;j<STATION_INPUTS_END;j++)CHECK(!b->slots[j].n);
                int moved;
                CHECK(!station_collect(g,b,&moved)&&moved==r->out.n+r->by.n&&!station_ready(b));
            }else{
                for(int j=0;j<ticks;j++){CHECK(g->s.job_count==1);tick_production(g);}
                CHECK(!g->s.job_count);
            }
            for(Id id=1;id<ITEM_COUNT;id++){
                int n=(r->out.id==id?r->out.n:0)+(r->by.id==id?r->by.n:0);
                CHECK(inventory(g,id)==n);
            }
            tested++;
        }
    }
    CHECK(tested==recipe_count);
    printf("Paid for all %d recipes and checked exact time, products and byproducts.\n",tested);
    return true;
}

static bool controls(Game *g) {
    fresh(g);
    put_site(g, B_SOLAR, -1, -3, 0)->level = 3;
    Building *heater = put_site(g, B_HEATER, 0, 0, 0);
    Building *relay = put_site(g, B_SWITCH, -1, 0, 0);
    Building *sensor = put_site(g, B_SENSOR, -1, 1, 1);
    sensor->filter = M_WATER;
    put(&g->w, 16, 8, cell(M_SAND));
    step(g, 20);
    CHECK(!relay->signal && heater->status == PAUSED && !heater->disabled);
    put(&g->w, -4, 32, cell(M_WATER));
    step(g, 20);
    CHECK(relay->signal && sensor->signal && read_cell(&g->w, 16, 8).t > 100);
    put(&g->w, -4, 32, cell(M_AIR));
    step(g, 10);
    CHECK(heater->status == PAUSED && !heater->disabled);
    Building *mag = put_site(g, B_MAGNET, -3, 0, 2);
    put(&g->w, -50, 5, cell(M_FE_DUST));
    put(&g->w, -51, 5, cell(M_SAND));
    step(g, 8);
    CHECK(stock_count(mag, M_FE_DUST) == 1 && matter(&g->w, -51, 5) == M_SAND);
    put_site(g, B_CHILLER, 1, -1, 0);
    put(&g->w, 32, -8, heated(M_WATER, 60));
    put_site(g, B_FAN, 1, -2, 0);
    put(&g->w, 32, -24, cell(M_SMOKE));
    put_site(g, B_EMITTER, 1, -3, 0);
    step(g, 8);
    CHECK(read_cell(&g->w, 32, -8).t < 60);
    CHECK(read_cell(&g->w, 32, -24).vx > 0);
    CHECK(matter(&g->w, 32, -40) == M_BEAM && read_cell(&g->w, 32, -40).vx == 1);
    Building *hopper = put_site(g, B_HOPPER, 5, 1, 0);
    hopper->filter = M_SAND;
    put(&g->w, 80, 15, cell(M_CLAY));
    put(&g->w, 81, 15, cell(M_SAND));
    step(g, 4);
    CHECK(stock_count(hopper, M_SAND) == 1 && matter(&g->w, 80, 15) == M_CLAY);
    return true;
}
static bool power_test(Game *g) {
    fresh(g);
    Building *load = put_site(g, B_ARC, 0, 0, 0);
    Building *pole = put_site(g, B_POLE, 6, 0, 0);
    Building *sun = put_site(g, B_SOLAR, 12, 0, 0);
    int ri = 0;
    while (ri < recipe_count && recipes[ri].machine != B_ARC) ri++;
    CHECK(ri < recipe_count);
    load->recipe = ri;
    for (int j = 0; j < 4; j++) stock_add(load, recipes[ri].in[j].id, recipes[ri].in[j].n);
    int credit = 0;
    for (int i = 0; i < 10; i++) {
        step(g, 1);
        credit += load->fraction;
    }
    CHECK(load->progress == credit / 100 && load->progress > 0 && load->progress < 10);
    CHECK(load->network == sun->network && pole->network == sun->network);
    CHECK(load->fraction > 0 && load->fraction < 100);
    rect_cells(&g->w, 192, -1, 16, 1, M_BRICK);
    step(g, 18);
    CHECK(load->status == NO_POWER);
    rect_cells(&g->w, 192, -1, 16, 1, M_AIR);
    Building *bank = put_site(g, B_BATTERY, 5, 0, 0);
    CHECK(upgrade_machine(g, sun) && upgrade_machine(g, sun));
    step(g, 40);
    int charged = bank->energy;
    CHECK(charged > 0 && load->fraction == 100);
    g->w.tick = 5400;
    step(g, 1);
    CHECK(bank->energy == charged - watts_used(load));
    step(g, 400);
    CHECK(bank->energy == 0 && load->status == NO_POWER);
    fresh(g);
    put_site(g, B_WIREMILL, 0, 0, 0);
    Building *geo = put_site(g, B_GEO, 1, 0, 0);
    step(g, 8);
    CHECK(geo->status == NO_INPUT);
    put(&g->w, 32, 5, heated(M_STONE, 200));
    step(g, 8);
    CHECK(geo->status == NO_INPUT && read_cell(&g->w, 32, 5).t == 200);
    CHECK(station_accepts(g, geo, M_WATER) && stock_add(geo, M_WATER, 1));
    step(g, 8);
    CHECK(!stock_count(geo, M_WATER) && geo->status == WORKING && read_cell(&g->w, 32, 5).t < 200);
    int gen[] = {B_GENERATOR, B_REACTOR, B_FUSION};
    Id fuel[] = {M_METHANE, M_RADON, M_DEUTERIUM};
    for (int i = 0; i < 3; i++) {
        fresh(g);
        Building *source = put_site(g, gen[i], 0, 0, 0);
        CHECK(!station_accepts(g, source, M_STONE) && station_accepts(g, source, fuel[i]));
        stock_add(source, fuel[i], 1);
        step(g, 1);
        CHECK(stock_count(source, fuel[i]) == 1);
        Building *draw = put_site(g, B_WIREMILL, 0, 1, 0);
        step(g, 10);
        CHECK(!stock_count(source, fuel[i]) && source->fuel && draw->fraction == 100);
    }
    // A nearly spent unit must not cut power for one frame while there is
    // fuel in the next slot. The unused portion of both units is conserved.
    fresh(g);
    Building *plant = put_site(g, B_GENERATOR, 0, 0, 0);
    Building *shop = put_site(g, B_WIREMILL, 1, 0, 0);
    CHECK(plant && shop && stock_add(plant, M_OIL, 2) == 2);
    int watts = watts_used(shop);
    CHECK(watts > 1 && watts <= machines[B_GENERATOR].watts);
    plant->fuel = 1;
    step(g, 1);
    CHECK(shop->fraction == 100 && g->networks[plant->network].generated == watts);
    CHECK(plant->fuel == 1 + 150 * machines[B_GENERATOR].watts - watts && stock_count(plant, M_OIL) == 1);
    // A filter can prevent refuelling. Still use the last available watt-tick.
    plant->filter = M_METHANE;
    plant->fuel = 1;
    step(g, 1);
    CHECK(!plant->fuel && g->networks[plant->network].generated == 1 && stock_count(plant, M_OIL) == 1);
    step(g, 1);
    CHECK(!shop->fraction && !g->networks[plant->network].energized);
    return true;
}
static bool low_power(Game *g) {
    fresh(g);
    // One turbine delivers 160 W to six 3200 W rings and a 160 W mill.
    // All seven loads should advance one full tick every 121 grid ticks.
    Building *supply = put_site(g, B_TURBINE, 0, 0, 0);
    enum { LOADS = 7, STEAM = 137 };
    Building *loads[LOADS];
    CHECK(supply && stock_add(supply, M_STEAM, STEAM) == STEAM);
    step(g, 8);
    CHECK(stock_count(supply, M_STEAM) == STEAM && !supply->fuel);
    for (int i = 0; i < LOADS; ++i) {
        int kind = i == 0 ? B_WIREMILL : B_ACCEL;
        Building *b = loads[i] = put_site(g, kind, i - 3, 1, 0);
        CHECK(b);
        b->level = 3;
        int ri = 0;
        while (ri < recipe_count && recipes[ri].machine != kind) ++ri;
        CHECK(ri < recipe_count);
        b->recipe = ri;
        Recipe *r = &recipes[ri];
        for (int j = 0; j < COUNT(r->in); ++j)
            if (r->in[j].n) CHECK(stock_add(b, r->in[j].id, 4 * r->in[j].n) == 4 * r->in[j].n);
    }
    int credit = 0;
    for (int tick = 1; tick <= STEAM * 8; ++tick) {
        if (tick == 24) {
            char path[] = "/tmp/timtech-power-XXXXXX";
            int fd = mkstemp(path);
            CHECK(fd >= 0);
            close(fd);
            bool restored = save_game(g, path) && load_game(g, path);
            unlink(path);
            CHECK(restored);
        }
        step(g, 1);
        Network *n = &g->networks[supply->network];
        CHECK(n->generated == 160 && n->demand == 19360);
        credit += n->percent;
        CHECK(credit == tick * 100 / 121);
        for (int i = 0; i < LOADS; ++i) CHECK(loads[i]->fraction == n->percent);
        CHECK(stock_count(supply, M_STEAM) * 1280 + supply->fuel == (STEAM * 8 - tick) * 160);
    }
    step(g, 121);
    CHECK(!g->networks[supply->network].generated);
    for (int i = 0; i < LOADS; ++i) {
        Building *b = loads[i];
        int batches = credit / 100 / recipe_ticks(g, b, b->recipe);
        CHECK(batches > 0 && b->made == (uint64_t)batches * recipes[b->recipe].out.n);
        CHECK(b->status == NO_POWER && !b->fraction && b->energy == credit % 100);
    }
    return true;
}
static bool demo(Game *g) {
    fresh(g);
    starter_line(g, -112, 48);
    step(g, 480);
    CHECK(g->s.p.made[M_CU_GRIT] > 0 && g->s.p.made[M_CU_PURE] > 0);
    CHECK(g->s.p.made[M_CU] > 0 && inventory(g, P_WIRE) > 0);
    int n = inventory(g, P_WIRE);
    step(g, 600);
    CHECK(inventory(g, P_WIRE) > n && g->s.p.made[P_WIRE] == (uint64_t)total(g, P_WIRE));
    game_free(g);
    game_init(g, 17, FLAT, true);
    g->silent = true;
    mining_field(g, -384, 64);
    for (int i = 0; i < 600; i++) tick_game(g, 0, 0, 0);
    int drills = 0, outputs = 0;
    for (int i = 0; i < g->s.used; i++) {
        Building *b = &g->s.buildings[i];
        if (b->kind == B_DRILL && b->made) drills++;
        if (b->kind == B_DEPOT && b->made) outputs++;
    }
    printf("Mine: %d sites, %d bores, %llu ore, %d wire through %d depots in 600 ticks\n", g->s.used, drills,
           (unsigned long long)g->s.p.harvested[M_CU_ORE], inventory(g, P_WIRE), outputs);
    CHECK(drills == 16 && outputs == 2 && inventory(g, P_WIRE) > 0);
    CHECK(g->s.p.harvested[M_CU_ORE] == 2400 && total(g, P_WIRE) == (int)g->s.p.made[P_WIRE]);
    return true;
}
static bool large(Game *g) {
    fresh(g);
    // Isolate transport costs from terrain generation and rendering. All
    // 1000 lines of 20 sites start with filled crates and empty belts.
    enum { ROWS = 1000, COLS = 20, TICKS = 120 };
    CHECK(ROWS * COLS <= MAX_BUILDINGS);
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            Building *b = &g->s.buildings[g->s.used++];
            *b = (Building){.x = x * TILE,
                            .y = y * TILE,
                            .kind = x == 0 || x == COLS - 1 ? B_CRATE : B_BELT,
                            .recipe = -1};
            if (!x) stock_add(b, P_WIRE, 256);
        }
    rebuild_sites(g);
    step(g, 1);
    clock_t start = clock();
    step(g, TICKS);
    double dt = 1000. * (clock() - start) / CLOCKS_PER_SEC / TICKS;
    CHECK(total(g, P_WIRE) == ROWS * 256);
    for (int y = 0; y < ROWS; y++) CHECK(stock_count(&g->s.buildings[y * COLS + COLS - 1], P_WIRE) > 0);
    printf("Factory: %d sites, %d ticks, %.3f CPU ms/tick without terrain or rendering\n", g->s.used, TICKS,
           dt);
    // Re-use the sites for a steam-powered mining district. Create real
    // deposits while skipping the 20,000 decorative frame footprints.
    for (int y = 0; y < ROWS; y++) {
        Building *line = &g->s.buildings[y * COLS];
        for (int j = 0; j < COLS; j++)
            line[j] = (Building){.x = j * TILE, .y = 2 * y * TILE, .kind = B_BELT, .recipe = -1};
        line[0].kind = B_DRILL;
        line[0].level = 1;
        line[0].dir = 2;
        line[18].kind = B_CRATE;
        line[19].kind = B_TURBINE;
        line[19].x = 0;
        line[19].y += TILE;
        stock_add(line + 19, M_STEAM, 20);
        rect_cells(&g->w, -16, line[0].y + 6, 16, 4, M_CU_ORE);
    }
    rebuild_sites(g);
    start = clock();
    step(g, TICKS);
    dt = 1000. * (clock() - start) / CLOCKS_PER_SEC / TICKS;
    int ore = ROWS * TICKS / 4;
    CHECK(g->s.p.harvested[M_CU_ORE] == (uint64_t)ore && total(g, M_CU_ORE) == ore);
    CHECK(total(g, M_STEAM) < 20 * ROWS);
    for (int y = 0; y < ROWS; y++) CHECK(stock_count(&g->s.buildings[y * COLS + 18], M_CU_ORE) > 0);
    printf("Mining: %d sites, %d ore cells extracted in %d ticks, %.3f CPU ms/tick incl. grid setup, no "
           "rendering\n",
           g->s.used, ore, TICKS, dt);
    // Evict most ore pages, move the view far away and run the full game.
    // Offscreen cuts must restore real deposits and keep paying for power.
    g->remote_view = true;
    g->view_x = 1000000;
    tick_clock(&g->w);
    world_trim(&g->w, 32);
    CHECK(g->w.stored && g->w.resident <= 32);
    enum { REMOTE = 32 };
    start = clock();
    for (int i = 0; i < REMOTE; ++i) tick_game(g, 0, 0, false);
    dt = 1000. * (clock() - start) / CLOCKS_PER_SEC / REMOTE;
    int extra = ROWS * REMOTE / 4;
    CHECK(!g->w.io_error && total(g, M_CU_ORE) == ore + extra);
    int reserve = total(g, M_STEAM) * 1280;
    for (int i = 0; i < g->s.used; ++i)
        if (g->s.buildings[i].kind == B_TURBINE) reserve += g->s.buildings[i].fuel;
    CHECK(reserve == ROWS * (20 * 1280 - (TICKS + REMOTE) * 48));
    printf("Remote mining: %d additional ore in %d ticks, %.3f CPU ms/tick incl. page restores, no rendering\n",
           extra, REMOTE, dt);
    return true;
}
// Check each aligned ray in both halves of a roof before and after
// eviction. Shade near a boundary and shallow rain on glass must match
// the full scan shown in the station inspector.
static bool solar_pages(Game *g) {
    fresh(g);
    World *w=&g->w;
    const Id film[]={M_WATER,M_DIRTY,M_BRINE,M_ACID};
    const Id blocker[]={M_STONE,M_FRAME,M_SAND,M_ICE,M_WOOD};
    enum { SITES=256 };
    Building roofs[SITES];
    int expected[SITES];
    for(int i=0;i<SITES;i++){
        Building b={.kind=B_SOLAR,.x=(i-128)*TILE,.y=-((i/4)%4)*TILE};
        roofs[i]=b;
        for(int j=0;j<4;j++){
            Pos x=b.x+2+j*4;
            int k=(i*11+j*5)%17;
            if(k<7){
                put(w,x,b.y-1,cell((i+j)&1?M_GLASS:M_HULL_GLASS));
                for(int d=0;d<k;d++)put(w,x,b.y-2-d,cell(film[(i+j+d)%4]));
            }else if(k<=12){
                int d=1+(i*5+j*17)%SOLAR_DEPTH;
                put(w,x,b.y-d,cell(blocker[k%COUNT(blocker)]));
            }else if(k==13){
                put(w,x,b.y-17,cell(M_GLASS));
                put(w,x,b.y-18,cell(M_WATER));
            }else if(k==14){
                put(w,x,b.y-16,cell(M_HULL_GLASS));
                put(w,x,b.y-32,cell(M_STEAM));
            }else if(k==15)put(w,x,b.y-SOLAR_DEPTH,cell(M_FRAME));
            else put(w,x,b.y-1,cell(M_WATER));
        }
        expected[i]=solar_scan(w,&b).clear;
        CHECK(solar_clear(w,&b)==expected[i]);
    }
    for(int pass=0;pass<3;pass++){
        tick_clock(w);
        CHECK(chunk_at(w,1000,1000));
        world_trim(w,1);
        CHECK(w->stored>20&&w->resident==1);
        for(int i=0;i<SITES;i++)CHECK(solar_clear(w,&roofs[i])==expected[i]);
        CHECK(w->resident==1&&!w->io_error);
        for(int i=0;i<SITES;i+=7){
            Building *b=&roofs[i];
            rect_cells(w,b->x,b->y-1,TILE,1,pass?M_AIR:M_STONE);
            CHECK(solar_clear(w,b)==solar_scan(w,b).clear);
            expected[i]=solar_scan(w,b).clear;
        }
    }
    return true;
}

// An independent all-pairs union checks negative tile coordinates, bridges
// made by a shared load, and disabled and unfinished electrical sites.
static bool grid_index(Game *g) {
    fresh(g);
    enum { N=244 };
    int components[N];
    const int types[]={B_POLE,B_DEPOT,B_GENERATOR,B_CRATE,B_DRILL,B_SOLAR,B_BELT};
    for(int pass=0;pass<25;pass++){
        g->s.used=N;
        for(int i=0;i<N;i++){
            uint32_t h=hash2(pass,i,789);
            Building *b=g->s.buildings+i;
            *b=(Building){.x=((i%20)*5+(int)(h%4)-48)*TILE,.y=((i/20)*5+(int)((h>>4)%4)-28)*TILE,
                .kind=types[(h>>8)%COUNT(types)],.disabled=(h%11)==0,.ghost=(h%19)==0,.recipe=-1};
            if(i%5==0)b->x+=((Pos)1<<37);
            components[i]=b->kind!=B_CRATE&&b->kind!=B_BELT&&b->kind!=B_DRILL&&!b->ghost&&!b->disabled?i+1:0;
        }
        for(int i=0;i<N;i++)if(components[i]){
            Building *a=&g->s.buildings[i];
            for(int j=0;j<i;j++)if(components[j]&&components[i]!=components[j]){
                Building *b=&g->s.buildings[j];
                if(a->kind==B_DEPOT&&b->kind==B_DEPOT)continue;
                if(llabs(a->x-b->x)>6*TILE||llabs(a->y-b->y)>6*TILE)continue;
                int replace=components[j];
                for(int k=0;k<N;k++)if(components[k]==replace)components[k]=components[i];
            }
        }
        rebuild_sites(g);
        tick_factory(g);
        for(int i=0;i<N;i++){
            int network=g->s.buildings[i].network;
            CHECK(!!network==!!components[i]);
            for(int j=0;j<i;j++)CHECK((network==g->s.buildings[j].network)==(components[i]==components[j]));
        }
    }
    return true;
}

static bool solar_roof(Game *g) {
    game_free(g);
    game_init(g, 17, EMPTY, false); g->silent = true;
    g->s.p.tier = 2; memset(g->s.p.tech, 1, T_MOTORS+1);
    for (int i=0; i<3; ++i) {
        Stack s = machines[B_SOLAR].cost[i];
        gain(g, s.id, s.n);
    }
    Building *b = put_site(g, B_SOLAR, 0, 0, 0);
    CHECK(b && solar_glass(&g->w, b) == TILE);
    rect_cells(&g->w, 0, -1, TILE, 1, M_ACID);
    tick_factory(g);
    CHECK(!solar_scan(&g->w, b).clear && !g->networks[b->network].generated);
    CHECK(cover_array(g, b, TILE)); // No stock
    gain(g, M_GLASS, TILE);
    put(&g->w, TILE-1, -2, cell(M_STONE));
    CHECK(cover_array(g, b, TILE) && inventory(g, M_GLASS) == TILE);
    CHECK(matter(&g->w, 0, -1) == M_ACID && !matter(&g->w, 0, -2));
    put(&g->w, TILE-1, -2, cell(M_AIR));
    g->s.bot.x = 8; CHECK(cover_array(g, b, TILE));
    g->s.bot.x = 4000; CHECK(cover_array(g, b, TILE));
    g->s.bot.x = 38; CHECK(cover_array(g, b, TILE-1));
    CHECK(!cover_array(g, b, TILE) && !inventory(g, M_GLASS));
    for (int i=0; i<TILE; i++) {
        CHECK(matter(&g->w, i, -2) == M_ACID && matter(&g->w, i, -1) == M_GLASS);
    }
    tick_factory(g);
    CHECK(g->networks[b->network].generated == 60);
    CHECK(solar_scan(&g->w, b).covered == SOLAR_STRIPS);
    CHECK(dig(g, 2, -1, 0) == 1 && inventory(g, M_GLASS) == 1);
    CHECK(solar_scan(&g->w, b).clear == 3 && solar_glass(&g->w, b) == 1);
    CHECK(!cover_array(g, b, 1));
    rect_cells(&g->w, 2, -5, 1, 3, M_WATER);
    put(&g->w, 6, -8, cell(M_SAND));
    SolarScan scan = solar_scan(&g->w, b);
    CHECK(scan.clear == 2 && scan.height[0] == 5 && scan.shade[1] == M_SAND);
    b->counter = 0; tick_factory(g);
    CHECK(g->networks[b->network].generated == 30);
    g->w.tick = 5400; tick_factory(g);
    CHECK(!g->networks[b->network].generated && !strcmp(solar_condition(g, b), "Night"));
    g->s.p.orbital[0] = 8; tick_factory(g);
    CHECK(g->networks[b->network].generated == 15);
    return true;
}

int test_factory(void) {
    Game *g = calloc(1, sizeof *g);
    if (!g) return 1;
    bool ok = starter_cost(g) && manual_load(g) && storage(g) && jams(g) && transport(g) && large(g) && liquids(g) &&
              mining(g) && mine_shaft(g) && paid_room(g) && room_test(g) && stations(g) && all_recipes(g) && controls(g) &&
              power_test(g) && low_power(g) && solar_roof(g) && solar_pages(g) && grid_index(g) && demo(g);
    game_free(g);
    free(g);
    return !ok;
}
