#include "fieldwork.h"
#include "crown.h"
#include "procure.h"

int field_batch(const Game *g) {
    const Progress *p = &g->s.p;
    int n = p->tech[T_FOLD] ? 128 : p->tech[T_QUANTUM] ? 32 : 8;
    return n * (installed(g, C_YARD) ? 4 : 1);
}

// Check bounds before looking at any terrain. A sparse design cannot open
// chunks far from a depot. Only the machine footprints will be read.
static const char *coverage(Game *g, FieldSite *sites, int n) {
    if (!supply_unlocked(g)) return "Research Remote construction and Automatic control";
    Point lo = sites[0].at, hi = lo;
    bool distant = false;
    int range = reach(g);
    for (int i = 0; i < n; i++) {
        Point p = sites[i].at;
        if (p.x < -LIMIT + 8192 || p.x > LIMIT - 8192 || p.y < -LIMIT + 8192 || p.y > LIMIT - 8192 ||
            p.x % TILE || p.y % TILE) return "Invalid site";
        if (sites[i].dir < 0 || sites[i].dir > 3 || sites[i].level < 0 || sites[i].level > 3)
            return "Invalid machine settings";
        if (p.x < lo.x) lo.x = p.x;
        if (p.y < lo.y) lo.y = p.y;
        if (p.x > hi.x) hi.x = p.x;
        if (p.y > hi.y) hi.y = p.y;
        distant |= hypot(p.x + TILE / 2 - g->s.bot.x, p.y + TILE - g->s.bot.y) > range;
    }
    if (!distant) return "In reach. Release Ctrl to build locally";
    const int r = FIELD_RADIUS * TILE;
    if (hi.x - lo.x > 2 * r || hi.y - lo.y > 2 * r) return "Too wide or tall for one depot";
    bool seen[FIELD_SIDE][FIELD_SIDE] = {0};
    for (int i = 0; i < n; i++) {
        int x = (sites[i].at.x - lo.x) / TILE, y = (sites[i].at.y - lo.y) / TILE;
        if (seen[y][x]) return "Overlapping blueprint sites";
        seen[y][x] = true;
    }

    // The depot must cover even the far edge of the layout. Do one scan
    // across the buildings, regardless of how many machines are requested.
    bool nearby = false, enabled = false;
    for (int i = 0; i < g->s.used; i++) {
        Building *b = &g->s.buildings[i];
        if (b->kind != B_DEPOT || b->ghost || b->x < hi.x - r || b->x > lo.x + r ||
            b->y < hi.y - r || b->y > lo.y + r) continue;
        nearby = true;
        if (b->disabled) continue;
        enabled = true;
        if (g->power_dirty) return "Resume simulation to update depot power";
        if (b->network > 0 && b->fraction > 0) return NULL;
    }
    if (!nearby) return "Outside construction depot range";
    return enabled ? "Construction depot needs power" : "Enable the construction depot";
}

FieldQuote field_order(Game *g, FieldSite *sites, int count, bool allow_dig, bool commit) {
    if (!sites || count < 1 || count > FIELD_MAX) return (FieldQuote){"Choose a smaller machine blueprint"};
    int batch = field_batch(g);
    FieldQuote q = {.packs = (count + batch - 1) / batch};
    q.error = coverage(g, sites, count);
    if (q.error) return q;
    int room = MAX_BUILDINGS - g->s.used;
    for (int i = g->free_hint; i < g->s.used && room < count; i++)
        room += !g->s.buildings[i].kind;
    if (room < count) {
        q.error = "Machine limit reached";
        return q;
    }
    for (int i = 0; i < count; i++) {
        FieldSite *s = &sites[i];
        s->dig = false;
        const char *why = check_plan_site(g, s->kind, s->at.x, s->at.y, allow_dig, &s->dig);
        s->blocked = why != NULL;
        if (!q.error) q.error = why;
        q.digging += s->dig;
    }
    q.checked = true;
    q.dig_packs = excavation_cost(g, q.digging);
    if (!q.error && automation_stock(g, P_BATTERY) < q.packs) q.error = "Need more cell packs above reserve";
    if (q.error || !commit) return q;

    // Dispatch only. The usual construction pass pays each machine's bill,
    // cuts the site if needed and fits requested upgrades as stock arrives.
    for (int i = 0; i < count; i++) {
        FieldSite *s = &sites[i];
        if (!queue_plan_site(g, s->kind, s->at.x, s->at.y, s->dir, s->level, s->dig)) {
            for (int j = 0; j < i; j++)
                remove_building(g, building_at(g, sites[j].at.x, sites[j].at.y));
            q.error = "Cannot reserve all sites";
            return q;
        }
    }
    g->s.p.amount[P_BATTERY] -= q.packs;
    return q;
}
