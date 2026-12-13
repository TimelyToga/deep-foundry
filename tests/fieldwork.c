#define _POSIX_C_SOURCE 200809L
#include "fieldwork.h"
#include "crown.h"
#include "procure.h"
#include <unistd.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "Fieldwork line %d: %s\n", __LINE__, #x); return false; } } while (0)

enum { X = 32768, Y = -8192 };
static void pass(Game *g) {
    while (g->w.tick % 12 != 11) tick_game(g, 0, 0, false);
    tick_game(g, 0, 0, false);
}

static bool power(Game *g) {
    Progress *p = &g->s.p;
    FieldSite site = {{X + TILE, Y}, B_BELT};
    gain(g, P_BATTERY, 3);
    CHECK(field_order(g, &site, 1, false, true).error);
    p->tech[T_DRONES] = p->tech[T_NETWORK] = p->tech[T_SOLAR] = p->tech[T_ROBOTICS] = true;
    Building *depot = place(g, B_DEPOT, X, Y, 0, true);
    CHECK(depot && depot->ghost);
    tick_factory(g);
    CHECK(field_order(g, &site, 1, false, true).error);
    CHECK(remove_building(g, depot));
    gain(g, P_DRONE, 1); gain(g, P_BOARD, 2); gain(g, P_FRAME, 2);
    depot = place(g, B_DEPOT, X, Y, 0, false);
    CHECK(depot);
    tick_factory(g);
    CHECK(!depot->fraction && field_order(g, &site, 1, false, true).error);
    gain(g, M_GLASS, 4); gain(g, P_WAFER, 2); gain(g, P_WIRE, 4);
    Building *solar = place(g, B_SOLAR, X - TILE, Y, 0, false);
    CHECK(solar);
    tick_factory(g);
    CHECK(depot->network && depot->fraction && !field_order(g, &site, 1, false, false).error);
    Robot old = g->s.bot;
    g->s.bot.x = X;
    g->s.bot.y = Y;
    CHECK(field_order(g, &site, 1, false, true).error);
    g->s.bot = old;
    depot->disabled = true;
    CHECK(field_order(g, &site, 1, false, true).error);
    depot->disabled = false;
    p->tech[T_DRONES] = false;
    CHECK(field_order(g, &site, 1, false, true).error);
    p->tech[T_DRONES] = true;
    p->tech[T_NETWORK] = false;
    CHECK(field_order(g, &site, 1, false, true).error);
    p->tech[T_NETWORK] = true;
    CHECK(remove_building(g, solar));
    CHECK(field_order(g, &site, 1, false, true).error);
    CHECK(place(g, B_SOLAR, X - TILE, Y, 0, false));
    tick_factory(g);
    CHECK(!g->plans && inventory(g, P_BATTERY) == 3);
    return true;
}

static bool orders(Game *g) {
    Progress *p = &g->s.p;
    FieldSite sites[9];
    for (int i = 0; i < COUNT(sites); i++) sites[i] = (FieldSite){{X + TILE * (i + 1), Y}, B_BELT, 1};
    FieldSite *last = &sites[8];
    int chunks = g->w.total;
    last->at.x = LIMIT - 16384;
    CHECK(field_order(g, sites, 9, false, true).error && chunks == g->w.total);
    last->at.x = X + TILE * (FIELD_RADIUS + 1);
    CHECK(field_order(g, sites, 9, false, true).error && chunks == g->w.total);
    last->at.x = sites[0].at.x;
    CHECK(field_order(g, sites, 9, false, true).error);
    last->at.x = X;
    CHECK(field_order(g, sites, 9, false, true).error);
    last->at.x = X + TILE * FIELD_RADIUS;
    last->kind = B_FUSION;
    CHECK(field_order(g, sites, 9, true, true).error);
    last->kind = B_BELT;
    last->level = 1;
    CHECK(field_batch(g) == 8 && field_order(g, sites, 8, false, false).packs == 1);
    p->tech[T_QUANTUM] = true;
    CHECK(field_batch(g) == 32 && field_order(g, sites, 9, false, false).packs == 1);
    p->tech[T_FOLD] = true;
    CHECK(field_batch(g) == 128);
    p->crown_mask = 1 << C_YARD;
    CHECK(field_batch(g) == 512);
    p->tech[T_FOLD] = p->tech[T_QUANTUM] = false;
    p->crown_mask = 0;
    p->reserve_packs = 2;
    CHECK(field_order(g, sites, 9, false, true).error);
    p->reserve_packs = 1;
    FieldQuote q = field_order(g, sites, 9, false, false);
    CHECK(!q.error && q.packs == 2 && !q.digging && !g->plans && !g->upgrades && inventory(g, P_BATTERY) == 3);
    CHECK(!field_order(g, sites, 9, false, true).error);
    Building *b = building_at(g, last->at.x, Y);
    CHECK(b && b->ghost && b->dir == 1 && !b->level && target_level(g, b) == 1);
    CHECK(g->plans == 9 && g->upgrades == 1 && inventory(g, P_BATTERY) == 1 && inventory(g, M_WOOD) == 32);
    SupplyBill bill;
    supply_bill(g, &bill);
    CHECK(bill.need[M_WOOD] == 18 && bill.need[P_PLATE] == 2 && !bill.need[P_BATTERY]);
    p->tier = 3;
    pass(g);
    CHECK(g->plans == 1 && inventory(g, M_WOOD) == 16);
    gain(g, P_PLATE, 2);
    pass(g);
    CHECK(!g->plans && !g->upgrades && b->level == 1 && inventory(g, M_WOOD) == 14 && !inventory(g, P_PLATE));
    CHECK(remove_building(g, b) && inventory(g, P_BATTERY) == 1);
    tick_factory(g);
    CHECK(field_order(g, last, 1, false, true).error);
    return true;
}

static bool cuts(Game *g, const char *path) {
    Progress *p = &g->s.p;
    p->tech[T_CELLS] = true;
    gain(g, P_BATTERY, 4); gain(g, P_CABLE, 2); gain(g, P_PLATE, 2);
    FieldSite site = {{X, Y + TILE}, B_BATTERY};
    Point a = site.at;
    put(&g->w, a.x, a.y, cell(M_AE_ORE));
    CHECK(field_order(g, &site, 1, true, true).error);
    put(&g->w, a.x, a.y, cell(M_STONE));
    CHECK(field_order(g, &site, 1, false, true).error);
    CHECK(can_excavate(g, B_BATTERY, a.x, a.y));
    CHECK(!plan_excavation(g, B_BATTERY, a.x, a.y, 0, 0));
    FieldQuote q = field_order(g, &site, 1, true, true);
    CHECK(!q.error && q.packs == 1 && q.dig_packs == 1 && q.digging == 1);
    CHECK(inventory(g, P_BATTERY) == 4 && g->excavations == 1 && matter(&g->w, a.x, a.y) == M_STONE);
    CHECK(save_game(g, path) && load_game(g, path));
    Building *b = building_at(g, a.x, a.y);
    CHECK(excavating(b) && p->reserve_packs == 1);
    pass(g);
    CHECK(excavating(b) && inventory(g, P_BATTERY) == 4);
    gain(g, P_BATTERY, 1);
    gain(g, M_STONE, storage_capacity(g, M_STONE));
    pass(g);
    CHECK(excavating(b) && b->progress == M_STONE && inventory(g, P_BATTERY) == 5);
    p->amount[M_STONE]--;
    pass(g);
    CHECK(!b->ghost && p->harvested[M_STONE] == 1 && inventory(g, P_BATTERY) == 1 && !g->plans);
    CHECK(remove_building(g, b) && inventory(g, P_BATTERY) == 4 && !matter(&g->w, a.x, a.y));
    // A clear machine with a battery bill also respects the reserve. No
    // previously paid order provides credit toward a later dispatch.
    tick_factory(g);
    CHECK(!field_order(g, &site, 1, false, true).error);
    b = building_at(g, a.x, a.y);
    CHECK(b && b->ghost && !excavating(b) && inventory(g, P_BATTERY) == 3);
    pass(g);
    CHECK(b->ghost && inventory(g, P_BATTERY) == 3);
    gain(g, P_BATTERY, 1);
    pass(g);
    CHECK(!b->ghost && inventory(g, P_BATTERY) == 1);
    return true;
}

int test_fieldwork(void) {
    char path[] = "/tmp/starfall-fieldwork-XXXXXX";
    int fd = mkstemp(path);
    if (fd < 0) return 1;
    close(fd);
    Game *g = calloc(1, sizeof *g);
    if (!g) { unlink(path); return 1; }
    game_init(g, 193, EMPTY, false);
    g->silent = true;
    g->focus_rx = g->focus_ry = 88;
    bool ok = power(g) && orders(g) && cuts(g, path);
    game_free(g);
    free(g);
    unlink(path);
    return !ok;
}
