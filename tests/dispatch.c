#define _POSIX_C_SOURCE 200809L
#include "game.h"
#include <unistd.h>

#define CHECK(test) do { \
    if (!(test)) { \
        fprintf(stderr, "Dispatch line %d: %s\n", __LINE__, #test); \
        return false; \
    } \
} while (0)

// Supply the indicated age's research and construction materials. Machines,
// jobs, projects and launches still pay all normal campaign costs.
static void start(Game *g, int tier) {
    game_free(g);
    game_init(g, 73, EMPTY, false);
    g->silent = true;
    g->s.p.tier = tier;
    for (int i = 0; i < TECH_COUNT; i++) g->s.p.tech[i] = tech_tier(i) <= tier;
    rect_cells(&g->w, 32, 0, 16, 1, M_STONE);
    g->focus_rx = g->focus_ry = 48;
}
static void supply(Game *g, const Stack *bill, int n) {
    for (int i = 0; i < n; i++) gain(g, bill[i].id, bill[i].n);
}
static Building *build(Game *g, int kind, int x) {
    supply(g, machines[kind].cost, 3);
    Building *b = place(g, kind, x * TILE, 0, 0, false);
    if (b && processor(kind)) b->recipe = STATION_DISPATCH;
    return b;
}
static void play(Game *g, int ticks) {
    while (ticks--) tick_game(g, 0, 0, false);
}
static bool reload(Game *g) {
    char path[] = "/tmp/starfall-dispatch-XXXXXX";
    int fd = mkstemp(path);
    CHECK(fd >= 0);
    close(fd);
    bool saved = save_game(g, path);
    start(g, 0);
    bool restored = saved && load_game(g, path);
    unlink(path);
    CHECK(restored);
    g->focus_rx = g->focus_ry = 48;
    return true;
}

static bool orders(Game *g) {
    start(g, 1);
    Progress *p = &g->s.p;
    int cu = recipe_for(g, M_CU, false), steam = recipe_for(g, M_STEAM, false);
    CHECK(cu >= 0 && steam >= 0);
    p->tech[T_LOGISTICS] = false;
    CHECK(!order_limit(g) && order_set(g, cu, 8));
    p->tech[T_LOGISTICS] = true;
    CHECK(order_limit(g) == 2 && order_set(g, recipe_for(g, M_SAWDUST, false), 1));
    CHECK(order_set(g, cu, 0) && order_set(g, cu, storage_capacity(g, M_CU) + 1));
    CHECK(!order_set(g, cu, 4));
    play(g, 15);
    CHECK(g->order_status[0] == D_ASSEMBLER && build(g, B_ASSEMBLER, 0));
    play(g, 15);
    CHECK(g->order_status[0] == D_STATION);
    Building *furnace = build(g, B_SMELTER, 1);
    CHECK(furnace);
    CHECK(!station_set(g,furnace,STATION_INPUTS,false));
    play(g, 15);
    CHECK(g->order_status[0]==D_LINK && !g->s.job_count && !p->shipments);
    CHECK(!station_set(g,furnace,STATION_DISPATCH,false));
    furnace->disabled = true;
    play(g, 15);
    CHECK(g->order_status[0] == D_OFF);
    furnace->disabled = false;
    play(g, 15);
    CHECK(g->order_status[0] == D_FUEL);
    gain(g, M_STEAM, 1);
    play(g, 15);
    CHECK(g->order_status[0] == D_MISSING && inventory(g, M_STEAM) == 1 && !p->shipments);

    // A starved copper rule cannot block the boiler. The first unit of
    // steam pays for dispatch, and the boiler's output funds the furnace.
    CHECK(build(g, B_BOILER, 4) && !order_set(g, steam, 7));
    CHECK(order_set(g, recipe_for(g, M_CU_GRIT, false), 2));
    CHECK(!order_set(g, cu, 7) && p->order_count == 2);
    gain(g, M_WATER, 4);
    gain(g, M_COAL, 1);
    play(g, 30);
    CHECK(!inventory(g, M_STEAM) && !inventory(g, M_COAL) && !inventory(g, M_WATER));
    CHECK(p->shipments == 1 && order_pending(g, M_STEAM) == 8);
    gain(g, M_CU_ORE, 6);
    gain(g, M_CHAR, 3);
    play(g, 45);
    CHECK(inventory(g, M_STEAM) == 7 && inventory(g, M_ASH) == 1);
    CHECK(order_pending(g, M_CU) == 8 && p->shipments == 2 && !p->shipments_left);
    CHECK(inventory(g, M_CU_ORE) == 2 && inventory(g, M_CHAR) == 1);
    p->orders[1].paused = true;
    CHECK(reload(g) && p->dispatch_next == 1 && p->orders[1].paused && p->orders[0].target == 7);
    CHECK(order_pending(g, M_CU) == 8 && build(g, B_SMELTER, 5));
    play(g, 45);
    CHECK(g->order_status[1] == D_HOLD && g->order_status[0] == D_RUNNING);
    CHECK(inventory(g, M_CU) == 4 && order_pending(g, M_CU) == 4 && p->shipments == 2);
    play(g, 45);
    CHECK(g->order_status[0] == D_STOCKED && !g->s.job_count && inventory(g, M_CU) == 8);
    CHECK(inventory(g, M_SLAG) == 2 && !p->line_made[M_SLAG] && !p->line_made[M_CU]);
    pay(g, (Stack[]){{M_CU, 3}}, 1, 1);
    play(g, 30);
    CHECK(p->shipments == 3 && inventory(g, M_STEAM) == 6 && order_pending(g, M_CU) == 4);
    order_clear(g, 0);
    CHECK(p->order_count == 1 && p->orders[0].recipe == steam && !p->dispatch_next);
    play(g, 45);
    CHECK(inventory(g, M_CU) == 9 && !g->s.job_count && g->order_status[0] == D_HOLD);
    return true;
}

static bool capacity(Game *g) {
    start(g, 1);
    CHECK(build(g, B_ASSEMBLER, 0) && build(g, B_SMELTER, 1) && build(g, B_SMELTER, 4));
    int cu = recipe_for(g, M_CU, false), cap = storage_capacity(g, M_CU);
    CHECK(cu >= 0 && !order_set(g, cu, cap));
    gain(g, M_CU, cap - 7);
    gain(g, M_CU_ORE, 4);
    gain(g, M_CHAR, 2);
    gain(g, M_STEAM, 2);
    play(g, 30);
    // Only one complete batch fits, even when the second furnace is idle.
    CHECK(order_pending(g, M_CU) == 4 && inventory(g, M_STEAM) == 1);
    play(g, 30);
    CHECK(!g->s.job_count && g->order_status[0] == D_FULL && inventory(g, M_CU) == cap - 3);
    pay(g, (Stack[]){{M_CU, 1}}, 1, 1);
    play(g, 60);
    CHECK(inventory(g, M_CU) == cap && !inventory(g, M_STEAM) && !g->s.job_count);
    return true;
}

static bool automatic(Game *g) {
    start(g, 2);
    Progress *p = &g->s.p;
    int grit = recipe_for(g, M_CU_GRIT, false);
    CHECK(order_limit(g) == 6 && shipment_size(g) == 32 && grit >= 0);
    CHECK(build(g, B_ASSEMBLER, 0));
    Building *mill = build(g, B_CRUSHER, 1);
    CHECK(mill);
    int base = storage_capacity(g, M_CU_GRIT);
    CHECK(build(g, B_CRATE, 4));
    int with_crate = storage_capacity(g, M_CU_GRIT);
    CHECK(with_crate > base);
    gain(g, M_CU_ORE, 32);
    gain(g, P_BATTERY, 1);
    CHECK(!queue_job(g, grit, 16) && !order_set(g, grit, 16));
    play(g, 200);
    CHECK(inventory(g, M_CU_GRIT) == 16 && !p->shipments && inventory(g, P_BATTERY) == 1);
    CHECK(!order_set(g, grit, 32));
    play(g, 200);
    CHECK(inventory(g, M_CU_GRIT) == 32 && p->shipments == 1 && p->shipments_left == 31);
    CHECK(!inventory(g, P_BATTERY) && p->made[M_CU_GRIT] == 32 && !project_amount(g, 0));
    supply(g, projects[0].cost, 2);
    CHECK(!commission(g, 0) && afford(g, projects[0].cost, 2, 1));

    // Finish the same recipe from the machine's bins, one tick short of
    // commissioning, then restore the running line and finish the batch.
    mill->recipe = grit;
    CHECK(stock_add(mill, M_CU_ORE, 16) == 16);
    play(g, recipes[grit].ticks * 8 - 1);
    CHECK(project_amount(g, 0) == 14 && !commission(g, 0));
    CHECK(reload(g) && p->shipments_left == 31 && p->shipments == 1);
    play(g, 1);
    CHECK(project_amount(g, 0) == 16 && stock_count(mill, M_CU_GRIT) == 16);
    CHECK(commission(g, 0) && !inventory(g, P_BRONZE_GEAR) && !inventory(g, M_BRICK));
    CHECK(reload(g) && project_done(g, 0) && project_amount(g, 0) == 16);
    CHECK(storage_capacity(g, M_CU_GRIT) == base + 2 * (with_crate - base));
    supply(g, projects[0].cost, 2);
    CHECK(!commission(g, 0) && afford(g, projects[0].cost, 2, 1));
    return true;
}

static bool drones(Game *g) {
    start(g, 4);
    CHECK(order_limit(g) == 12 && shipment_size(g) == 128);
    CHECK(build(g, B_ASSEMBLER, 0) && build(g, B_KILN, 1));
    int vial = recipe_for(g, P_GLASS, false), hand = recipe_for(g, M_SAWDUST, false);
    CHECK(vial >= 0 && hand >= 0 && !order_set(g, vial, 4));
    gain(g, P_BATTERY, 1);
    gain(g, M_WOOD, MAX_TASKS);
    gain(g, M_WATER, 1);
    gain(g, M_SAND, 3);
    for (int i = 0; i < MAX_TASKS - 4; i++) CHECK(!queue_job(g, hand, 1));
    play(g, 2);
    CHECK(g->order_status[0] == D_BUSY && inventory(g, P_BATTERY) == 1);
    for (int i = 0; i < 4; i++) CHECK(!queue_job(g, hand, 1));
    while (g->s.job_count) cancel_job(g, g->s.job_count - 1);

    // Drones can schedule charcoal, glass and finally vials with one fee.
    play(g, 2);
    CHECK(g->s.job_count == 1 && g->s.jobs[0].count == 3 && order_pending(g, P_GLASS) == 4);
    CHECK(!inventory(g, P_BATTERY) && !inventory(g, M_WATER) && !inventory(g, M_SAND));
    CHECK(reload(g) && g->s.p.shipments_left == 127);
    play(g, 160);
    CHECK(inventory(g, P_GLASS) == 4 && inventory(g, M_GLASS) == 2 && inventory(g, M_CHAR) == 5);
    CHECK(g->s.p.shipments == 1 && !g->s.job_count);
    return true;
}

static bool waste(Game *g) {
    start(g,2);
    CHECK(build(g,B_KILN,4)&&build(g,B_ASSEMBLER,3));
    int brick=recipe_for(g,M_BRICK,false);
    CHECK(brick>=0&&recipes[brick].by.id==M_ASH);
    Progress *p=&g->s.p;
    gain(g,M_ASH,storage_capacity(g,M_ASH));
    gain(g,M_CLAY,30);gain(g,M_COAL,8);
    gain(g,P_BATTERY,2);p->reserve_packs=2;
    CHECK(!order_set(g,brick,40));
    play(g,21);
    CHECK(!p->shipments&&g->order_status[0]==D_FUEL&&!g->s.job_count);
    p->reserve_packs=1;
    play(g,20);
    CHECK(!p->shipments&&!g->shipping_packs&&g->order_status[0]==D_FULL&&g->order_blocked[0]==M_ASH);
    CHECK(!g->s.job_count&&inventory(g,M_CLAY)==30&&inventory(g,P_BATTERY)==2);
    p->amount[M_ASH]--;
    play(g,60);
    CHECK(inventory(g,M_BRICK)==10&&inventory(g,P_BATTERY)==1&&p->shipments==1&&g->shipping_packs==1);
    CHECK(!g->s.job_count&&g->order_status[0]==D_FULL&&p->shipments_left==31);
    CHECK(reload(g)&&p->reserve_packs==1);
    // If the bin fills while a paid order runs, identify the actual output.
    p->amount[M_ASH]--;order_clear(g,0);
    CHECK(!queue_job(g,brick,1));gain(g,M_ASH,1);play(g,40);
    CHECK(g->s.job_count==1&&blocked_output(g,&recipes[brick])==M_ASH);
    p->amount[M_ASH]--;play(g,30);
    CHECK(!g->s.job_count&&inventory(g,M_BRICK)==20);
    return true;
}

static bool protected_steam(Game *g) {
    start(g,1);
    Progress *p=&g->s.p;
    CHECK(build(g,B_ASSEMBLER,0));
    int valve=recipe_for(g,P_VALVE,false);
    CHECK(valve>=0&&recipes[valve].machine==B_ASSEMBLER);
    p->reserve_steam=8;
    gain(g,P_TUBE,1);gain(g,P_PLATE,1);
    gain(g,M_STEAM,9);
    CHECK(!order_set(g,valve,5));
    play(g,15);
    CHECK(reload(g)&&p->reserve_steam==8&&inventory(g,M_STEAM)==9);
    CHECK(!p->shipments&&!g->s.job_count&&inventory(g,P_TUBE)==1);
    gain(g,M_STEAM,1);
    play(g,60);
    CHECK(p->shipments==1&&inventory(g,P_VALVE)==5);
    CHECK(inventory(g,M_STEAM)==8&&!spare_steam(g)&&!inventory(g,P_TUBE));
    // The reserve exists to pay freight. A steam order can start even
    // with only one reserved unit left, and can top up a depleted floor.
    CHECK(build(g,B_BOILER,4));
    p->shipments_left=0;p->amount[M_STEAM]=1;
    gain(g,M_WATER,4);gain(g,M_COAL,1);
    CHECK(!order_set(g,recipe_for(g,M_STEAM,false),8));
    play(g,128);
    CHECK(p->shipments==2&&inventory(g,M_STEAM)==8&&!inventory(g,M_COAL));
    return true;
}

static bool freight(Game *g) {
    start(g, 5);
    CHECK(order_limit(g) == MAX_TARGETS && shipment_size(g) == 512);
    // Move a known load from a crate across a belt and two fold gates into
    // the pack. Run a coolant line off the same generator.
    Building *box = build(g, B_CRATE, 4), *power = build(g, B_FUSION, 7);
    CHECK(box && power && build(g, B_BELT, 5) && build(g, B_WARP, 6));
    CHECK(build(g, B_WARP, 8) && build(g, B_DEPOT, 9));
    Building *reactor = build(g, B_CHEM, 10);
    int coolant = recipe_for(g, P_COOLANT, false);
    CHECK(reactor && coolant >= 0);
    reactor->recipe = coolant;
    const Recipe *r = &recipes[coolant];
    for (int i = 0; i < COUNT(r->in); i++) {
        Stack in = r->in[i];
        CHECK(stock_add(reactor, in.id, 8 * in.n) == 8 * in.n);
    }
    CHECK(stock_add(box, P_WIRE, 1200) == 1200 && stock_add(power, M_DEUTERIUM, 1));
    play(g, 1250);
    CHECK(inventory(g, P_WIRE) == 1200 && project_amount(g, 2) == 1200);
    CHECK(project_amount(g, 4) == 1200 && project_amount(g, 5) == 1200);
    CHECK(project_amount(g, 3) == 64 && stock_count(reactor, P_COOLANT) == 64);
    supply(g, projects[2].cost, 2);
    CHECK(!commission(g, 2) && build(g, B_BATTERY, 11) && commission(g, 2));
    for (int i = 3; i <= 5; ++i) {
        CHECK(!commission(g, i));
        supply(g, projects[i].cost, 2);
        CHECK(commission(g, i));
    }
    gain(g, P_BATTERY, 1);
    CHECK(travel(g, -64, 0) && !inventory(g, P_BATTERY));
    CHECK(reload(g) && g->s.p.fold_charge == 3 && shipment_size(g) == 1024);
    CHECK(project_done(g, 2) && project_done(g, 4) && project_done(g, 5));
    return true;
}

// A level-three bore cuts one cell per tick across the full 16-cell face.
// Run the factory clock alone to leave the fixture deposits undisturbed.
static bool shafts(Game *g) {
    gain(g, P_PLATE, 16 * 12);
    for (int i = 0; i < 16; i++) {
        Building *b = build(g, B_DRILL, i + 5);
        CHECK(b);
        b->dir = 1;
        for (int j = 0; j < 3; j++) CHECK(upgrade_machine(g, b));
        rect_cells(&g->w, b->x, TILE, TILE, 256, M_CU_ORE);
        CHECK(stock_add(b, M_STEAM, 512) == 512);
    }
    int distance = reach(g), cap = storage_capacity(g, M_CU_ORE);
    supply(g, projects[1].cost, 2);
    supply(g, projects[6].cost, 2);
    for (int tick = 1; tick <= 4096; tick++) {
        tick_clock(&g->w);
        tick_factory(g);
        if (tick == 15) CHECK(!commission(g, 1));
        if (tick == 16) CHECK(commission(g, 1) && reach(g) == distance + 64);
        if (tick == 1023) CHECK(!commission(g, 6));
        if (tick == 1024) CHECK(commission(g, 6) && storage_capacity(g, M_CU_ORE) == cap * 2);
    }
    CHECK(project_amount(g, 7) == 65536 && g->s.p.harvested[M_CU_ORE] == 65536);
    for (int i = 0; i < 16; i++) {
        Building *b = building_at(g, (i + 5) * TILE, 0);
        CHECK(b && stock_count(b, M_CU_ORE) == 4096 && !stock_count(b, M_STEAM));
        b->disabled = true;
    }
    return true;
}

static bool orbital(Game *g) {
    start(g, TIERS - 1);
    CHECK(shafts(g));
    Progress *p = &g->s.p;
    Stack bill[4];
    CHECK(!launch_cost(g, -1, bill) && !launch_cost(g, 4, bill));
    CHECK(launch_cost(g, 2, bill) == 360);
    supply(g, bill, 4);
    CHECK(!launch_module(g, 2) && afford(g, bill, 4, 1) && !p->cargo_sent);
    const Stage *last = &stages[TIERS - 1];
    supply(g, last->cost, COUNT(last->cost));
    CHECK(deliver(g) && p->won);
    pay(g, bill + 3, 1, 1);
    CHECK(!launch_module(g, 2) && afford(g, bill, 3, 1) && !p->launch);
    supply(g, bill + 3, 1);
    int distance = reach(g), cap = storage_capacity(g, P_GYRO);
    CHECK(launch_module(g, 2) && p->launch_left == 360 && p->cargo_sent == 36);
    for (int i = 0; i < 4; i++) CHECK(!inventory(g, bill[i].id));
    CHECK(launch_cost(g, 3, bill) == 360);
    supply(g, bill, 4);
    CHECK(!launch_module(g, 3) && afford(g, bill, 4, 1));
    play(g, 359);
    CHECK(reload(g) && p->launch == 3 && p->launch_left == 1 && p->cargo_sent == 36);
    CHECK(!p->orbital[2] && reach(g) == distance && storage_capacity(g, P_GYRO) == cap);
    play(g, 1);
    CHECK(!p->launch && !p->launch_left && p->orbital[2] == 1);
    CHECK(reach(g) == distance + 96 && storage_capacity(g, P_GYRO) == 2 * cap);
    CHECK(project_done(g, 1) && project_done(g, 6) && project_amount(g, 7) == 65536);

    // The production bonus starts on arrival. Verify the first automatic
    // batch at the higher rate against the normal crusher's 24 ticks.
    Building *mill = build(g, B_CRUSHER, 0);
    int grit = recipe_for(g, M_CU_GRIT, false);
    CHECK(mill && grit >= 0 && launch_module(g, 3));
    CHECK(!station_set(g,mill,STATION_INPUTS,false));
    play(g, 359);
    CHECK(recipe_ticks(g, mill, grit) == 24);
    play(g, 1);
    CHECK(stock_add(mill, M_CU_ORE, 2) == 2);
    play(g, 19);
    CHECK(!mill->made);
    play(g, 1);
    CHECK(mill->made == 2 && recipe_ticks(g, mill, grit) == 20);

    // Continue buying storage through the cap. Commission only after the
    // eighth module lands, then check every shortened launch against time.
    supply(g, projects[7].cost, 2);
    for (int level = 1; level < 16; level++) {
        CHECK(project_extra(g, 7) == level + 1);
        if (level == 6) CHECK(!commission(g, 7));
        if (level == 7) CHECK(commission(g, 7));
        int ticks = (12 + 5 * level) * (level < 7 ? 30 : 15);
        int factor = 1 + level + level * level / 8;
        CHECK(launch_cost(g, 2, bill) == ticks && bill[0].n == 8 * factor);
        supply(g, bill, 4);
        uint64_t before = p->cargo_sent;
        CHECK(launch_module(g, 2) && p->cargo_sent == before + 36 * factor);
        play(g, ticks - 1);
        CHECK(p->orbital[2] == level && p->launch_left == 1);
        play(g, 1);
        CHECK(p->orbital[2] == level + 1 && !p->launch);
    }
    CHECK(reload(g) && project_done(g, 7) && p->orbital[2] == 16);
    CHECK(!launch_cost(g, 2, bill) && !launch_module(g, 2));
    CHECK(launch_cost(g, 1, bill) == 180 && storage_capacity(g, P_GYRO) == 17 * cap);

    // Place a deposit one cell beyond ordinary reach. The bore should
    // keep its steam until the orbital survey reaches the deposit.
    Building *bore = build(g, B_DRILL, -8);
    CHECK(bore && stock_add(bore, M_STEAM, 1) == 1);
    bore->dir = 1;
    put(&g->w, bore->x + 8, TILE + 64, cell(M_CU_ORE));
    supply(g, bill, 4);
    CHECK(launch_module(g, 1));
    play(g, 180);
    CHECK(!bore->made && stock_count(bore, M_STEAM) == 1);
    play(g, 32);
    CHECK(bore->made == 1 && stock_count(bore, M_CU_ORE) == 1);

    // At midnight the array can run the drawbench only after a mirror
    // arrives. Production uses the new power on the next factory tick.
    Building *draw = build(g, B_WIREMILL, -1);
    CHECK(draw && !station_set(g,draw,STATION_INPUTS,false));
    CHECK(build(g, B_SOLAR, 1) && stock_add(draw, M_CU, 2) == 2);
    g->w.tick = 5400;
    CHECK(launch_cost(g, 0, bill) == 180);
    supply(g, bill, 4);
    CHECK(launch_module(g, 0));
    play(g, 180);
    CHECK(!draw->fraction && !draw->progress && p->orbital[0] == 1);
    play(g, 160);
    CHECK(draw->fraction > 0 && stock_count(draw, P_WIRE) == 12);
    return true;
}

// Late colonies must be able to order each hand product from an actual
// machine. A byproduct alone cannot serve a Dispatch stock target.
static bool machine_routes(Game *g) {
    start(g,TIERS-1);
    bool hand[ITEM_COUNT]={0},line[ITEM_COUNT]={0};
    for(int i=0;i<recipe_count;i++){
        const Recipe *r=&recipes[i];
        Id item=r->out.id;
        if(!r->machine){hand[item]=true;continue;}
        if(line[item])continue;
        CHECK(processor(r->machine)&&r->ticks>0&&r->in[0].n>0);
        CHECK(!order_set(g,i,1));
        CHECK(g->s.p.order_count==1&&g->s.p.orders[0].recipe==i);
        order_clear(g,0);
        line[item]=true;
    }
    for(int i=1;i<ITEM_COUNT;i++)if(hand[i]&&!line[i]){
        fprintf(stderr,"Hand product without a machine recipe: %s\n",name_of(i));
        return false;
    }
    return true;
}

int test_dispatch(void) {
    Game *g = calloc(1, sizeof *g);
    if (!g) return 1;
    bool ok = machine_routes(g) && orders(g) && capacity(g) && automatic(g) && drones(g) && waste(g) && protected_steam(g) && freight(g) && orbital(g);
    game_free(g);
    free(g);
    return !ok;
}
