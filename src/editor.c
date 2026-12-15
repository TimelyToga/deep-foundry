#include "app.h"
#include "contracts.h"
#include "fieldwork.h"
#include "procure.h"
#include <errno.h>

// The same layout records serve the clipboard, disk library and undo history.
// Keep Site and Grain compatible with existing TTSCH01 files. Creative
// copies can add a sparse list of occupied slots after the normal payload.
enum {
    HISTORY = 64,
    MEMORY = 96 * 1024 * 1024,
    CELLS = 2097152,
    SPAN = 32752,
    CUSTOM = 48,
    WIRE_LINE = 0, MINE, LOADER, GLASSWORKS, STEAM_PLANT, SOLAR_FARM,
    CRUSHING, STEAM_BORE, BULK_WASH, OUTPOST, PROCESS_PLANS, FACTORIES=PROCESS_PLANS+PROCESS_COUNT, EXAMPLES = FACTORIES + FACTORY_COUNT,
    NAME = 44
};
// Only history records and the active Shift-click may request excavation.
// Saved designs and the clipboard retain just the disabled bit.
enum { SITE_OFF = 1, SITE_DIG = 2 };
typedef struct {
    int16_t x, y, recipe;
    Id filter;
    uint8_t kind, dir, level, flags;
} Site;
typedef struct {
    int16_t x, y;
    Cell v;
} Grain;
typedef struct {
    uint16_t site, slot; // slot STOCK is the moving packet on a belt or pipe
    Id id;
    uint16_t n;
} Load;
_Static_assert(MAX_BUILDINGS - 1 <= UINT16_MAX && BATCH <= UINT16_MAX, "Plan load fields too small");
typedef struct {
    char name[NAME];
    int w, h, n, m;
    Site *site;
    Grain *grain;
    int sites, grains; // allocated counts
    Load *load;
    uint32_t loads, capacity;
} Layout;
typedef struct {
    Pos x, y;
    Layout l;
    bool removing;
} Stroke;
typedef struct {
    char magic[8], name[NAME];
    uint32_t w, h, n, m, items, machines, recipes, checksum;
} Header;
typedef struct Editor {
    Stroke undo[HISTORY], current;
    int count, index;
    bool overflow, used_brush, listed, copy_contents;
    uint32_t brush_tick;
    Tool tool;
    int shape;
    Layout clip, shown;
    FieldSite field[FIELD_MAX];
    Header saved[CUSTOM];
    int choice, shown_id, offset, parts_offset, parts_tab;
} Editor;

static Editor *editor(App *a) {
    if (!a->editor) a->editor = calloc(1, sizeof(Editor));
    return a->editor;
}
static void drop(Layout *l) {
    free(l->site);
    free(l->grain);
    free(l->load);
    *l = (Layout){0};
}
void editor_clear_history(App *a) {
    a->dragging = a->erasing = false;
    if (a->panel == SCHEMATICS) {
        a->modal = 0;
        a->editing = false;
        a->search[0] = 0;
    }
    Editor *e = a->editor;
    if (!e) return;
    drop(&e->current.l);
    for (int i = 0; i < e->count; i++)
        drop(&e->undo[i].l);
    e->current = (Stroke){0};
    e->index = e->count = 0;
    e->overflow = e->used_brush = false;
}
void editor_destroy(App *a) {
    editor_clear_history(a);
    Editor *e = a->editor;
    if (!e) return;
    drop(&e->clip);
    drop(&e->shown);
    free(e);
    a->editor = NULL;
}
static Site settings(Game *g, Building *b, int x, int y) {
    return (Site){x, y, b->recipe, b->filter, b->kind, b->dir, target_level(g, b), b->disabled};
}
static Site history_site(Game *g, Building *b) {
    Site q = settings(g, b, 0, 0);
    if (excavating(b)) q.flags |= SITE_DIG;
    return q;
}
static bool append_site(Layout *l, Site s) {
    if (l->n == l->sites) {
        if (l->sites >= MAX_BUILDINGS) return false;
        int n = max_i(l->sites * 2, 16);
        Site *p = realloc(l->site, sizeof(*p) * n);
        if (!p) return false;
        l->site = p;
        l->sites = n;
    }
    l->site[l->n++] = s;
    return true;
}
static bool append_grain(Layout *l, Grain v, int limit) {
    if (l->m == l->grains) {
        if (l->grains >= limit) return false;
        int n = min_i(limit, max_i(l->grains * 2, 256));
        Grain *p = realloc(l->grain, sizeof(*p) * n);
        if (!p) return false;
        l->grain = p;
        l->grains = n;
    }
    l->grain[l->m++] = v;
    return true;
}
static bool valid_load(int kind, Load v) {
    bool lane = kind == B_BELT || kind == B_LIFT || kind == B_SPLITTER || kind == B_SORTER || kind == B_PIPE;
    return v.id > M_FRAME && v.id < ITEM_COUNT && v.n && v.n <= BATCH &&
           (lane ? (v.slot == STOCK || v.slot == 0) : v.slot < STOCK);
}
static bool append_load(Layout *l, Load v) {
    if (l->loads == l->capacity) {
        int n = max_i(8, 2 * l->capacity);
        Load *p = realloc(l->load, n * sizeof(*p));
        if (!p) return false;
        l->load = p;
        l->capacity = n;
    }
    l->load[l->loads++] = v;
    return true;
}
static bool capture_contents(Layout *l, const Building *b) {
    for (int j = 0; j <= STOCK; j++) {
        Stack s = j == STOCK ? b->cargo : b->slots[j];
        if (!s.n) continue;
        Load v = {l->n - 1, j, s.id, s.n};
        if (s.n < 0 || s.n > BATCH || !valid_load(b->kind, v) || !append_load(l, v)) return false;
    }
    return true;
}
// Only creative placement and its redo may create stock. Keep the original
// slot numbers so dispatch bins, drill steam and queued packets stay distinct.
static void restore_contents(App *a, const Layout *l, int site, uint32_t *next, Building *b, bool keep) {
    if (!a->g->s.p.sandbox) return;
    while (*next < l->loads && l->load[*next].site == site) {
        Load v = l->load[(*next)++];
        if (!b || b->ghost) continue;
        Stack *s = v.slot == STOCK ? &b->cargo : &b->slots[v.slot];
        *s = (Stack){v.id, v.n};
        Editor *e = a->editor;
        if (keep && !e->overflow) {
            Layout *history = &e->current.l;
            v.site = history->n - 1; // earlier blocked sites were skipped
            if (!append_load(history, v)) e->overflow = true;
        }
    }
}
static size_t memory(Layout *l) {
    return l->sites * sizeof(Site) + l->grains * sizeof(Grain) + l->capacity * sizeof(Load);
}
static void finish(App *a) {
    Editor *e = a->editor;
    a->dragging = false;
    if (!e) return;
    Layout *l = &e->current.l;
    if (e->overflow) {
        for (int j = 0; j < e->count; j++)
            drop(&e->undo[j].l);
        e->count = e->index = 0;
        e->overflow = false;
        drop(l);
        notice(a->g, GOLD, "Edit exceeded undo memory. History cleared.");
    }
    if (!l->n && !l->m) {
        drop(l);
        return;
    }
    for (int j = e->index; j < e->count; j++)
        drop(&e->undo[j].l);
    size_t bytes = memory(l);
    for (int j = 0; j < e->index; j++)
        bytes += memory(&e->undo[j].l);
    while (e->index && (e->index >= HISTORY || bytes > MEMORY)) {
        bytes -= memory(&e->undo[0].l);
        drop(&e->undo[0].l);
        memmove(e->undo, e->undo + 1, sizeof(Stroke) * (--e->index));
    }
    e->undo[e->index++] = e->current;
    e->count = e->index;
    e->current = (Stroke){0};
}
static void record(App *a, Pos x, Pos y, Cell old) {
    Editor *e = a->editor;
    Stroke *s = &e->current;
    Pos u = x - s->x, v = y - s->y;
    if (!e->overflow &&
        (llabs(u) > SPAN || llabs(v) > SPAN || !append_grain(&s->l, (Grain){u, v, old}, 2 * CELLS)))
        e->overflow = true;
}
static void record_site(App *a, Pos x, Pos y, Site q) {
    Editor *e = a->editor;
    Stroke *s = &e->current;
    Pos u = x - s->x, v = y - s->y;
    if (llabs(u) > SPAN || llabs(v) > SPAN) e->overflow = true;
    if (e->overflow) return;
    q.x = u;
    q.y = v;
    if (!append_site(&s->l, q)) e->overflow = true;
}
static bool near_tile(App *a, Pos x, Pos y) {
    return llabs(x) <= LIMIT - 8192 && llabs(y) <= LIMIT - 8192 && check_range(a, x + TILE / 2, y + TILE / 2);
}
typedef struct {
    int plates, queued, steam, watts;
} Budget;
static Budget budget_for(App *a, Layout *l, Point p, int dir, bool dig);
static bool dig_stamp(App *a) {
    return a->in.shift && !a->g->s.p.sandbox && unlocked(a->g, T_ROBOTICS);
}
// Preview and placement use the same order and tier limits. Only a real
// building can spend plates. Ghosts must start at level zero.
static int fit_levels(Game *g, Budget *budget, Site q, bool ready, Building *b) {
    if (g->s.p.sandbox) {
        if (b) b->level = q.level;
        return q.level;
    }
    int level = 0;
    while (ready && level < q.level) {
        int price = 2 * (level + 1);
        if (rank_of(g) < 1 + 2 * level || budget->plates < price) break;
        if (b) {
            bool silent = g->silent;
            g->silent = true;
            bool ok = upgrade_machine(g, b);
            g->silent = silent;
            if (!ok) break;
        }
        budget->plates -= price;
        level++;
    }
    // A paid base can still lack plates for its final levels. Keep that
    // target just as we do for sites waiting on construction materials.
    if (level < q.level && (!b || want_level(g, b, q.level))) budget->queued++;
    if (ready && !(q.flags & SITE_OFF)) {
        if (q.kind == B_DRILL && (!level || !unlocked(g, T_ELECTRIC)))
            budget->steam++;
        else
            budget->watts += watts_used(&(Building){.kind = q.kind, .level = level});
    }
    return level;
}
static void power_text(char *s, size_t size, Budget b) {
    *s = 0;
    if (b.steam) snprintf(s, size, "%d %s steam", b.steam, b.steam == 1 ? "bore needs" : "bores need");
    if (b.watts) snprintf(s + strlen(s), size - strlen(s), "%s%d W load", b.steam ? "  /  " : "", b.watts);
}
static void report_budget(Game *g, Budget budget) {
    // The in-game log has room for three short lines.
    char power[80];
    power_text(power, sizeof power, budget);
    if (*power) notice(g, CYAN, "%s", power);
    if (budget.queued) notice(g, GOLD, "Upgrades queued for %d machines", budget.queued);
}
// A pinned program is part of the design. Never pay for a layout and
// silently replace a locked program with whatever happens to be in a belt.
static int site_lock(Game *g, Site q) {
    if (q.recipe == STATION_DISPATCH && !order_limit(g)) return T_LOGISTICS;
    if (q.recipe >= 0 && q.recipe < recipe_count && recipes[q.recipe].machine == q.kind) {
        int t = recipes[q.recipe].tech;
        if (!unlocked(g, t)) return t;
        if (!unlocked(g, machines[q.kind].tech)) return machines[q.kind].tech;
    }
    return T_FREE;
}
static int program_lock(Game *g, const Layout *l) {
    if (!g->s.p.sandbox)
        for (int i=0;i<l->n;i++) {
            int t=site_lock(g,l->site[i]);
            if (t) return t;
        }
    return T_FREE;
}
static void configure(Game *g, Building *b, Site site) {
    b->disabled = site.flags & SITE_OFF;
    b->filter = site.filter;
    if (site.recipe == STATION_DISPATCH && processor(b->kind) && !site.filter && order_limit(g))
        b->recipe = STATION_DISPATCH;
    if (site.recipe >= 0 && site.recipe < recipe_count && recipes[site.recipe].machine == b->kind &&
        unlocked(g, recipes[site.recipe].tech))
        b->recipe = site.recipe;
}
static Building *install(App *a, Pos x, Pos y, Site site, bool keep, Budget *budget) {
    Game *g = a->g;
    if (!near_tile(a, x, y)) return NULL;
    // Placing a machine replaces its footprint. In sandbox undo restores that
    // matter, too. In campaign it is mined and must never return.
    int previous = a->editor->current.l.m;
    if (keep && g->s.p.sandbox && !building_at(g, x, y)) {
        for (int j = 0; j < TILE; j++)
            for (int i = 0; i < TILE; i++) {
                Cell v = read_cell(&g->w, x + i, y + j);
                if (v.id && v.id != M_FRAME) record(a, x + i, y + j, v);
            }
    }
    Building *b = place(g, site.kind, x, y, site.dir, true);
    if (!b && (site.flags & SITE_DIG))
        b = plan_excavation(g, site.kind, x, y, site.dir, site.level);
    if (!b) {
        a->editor->current.l.m = previous;
        return NULL;
    }
    configure(g, b, site);
    if (budget) fit_levels(g, budget, site, !b->ghost, b);
    if (keep) record_site(a, b->x, b->y, history_site(g, b));
    return b;
}
static bool dismantle(App *a, Stroke *s) {
    Game *g = a->g;
    Building **sites = malloc(sizeof(*sites) * s->l.n);
    if (!sites) {
        notice(g, GOLD, "Not enough memory to check refunds");
        return false;
    }
    for (int i = 0; i < s->l.n; i++) {
        Site q = s->l.site[i];
        sites[i] = building_at(g, s->x + q.x, s->y + q.y);
    }
    bool ok = may_remove(g, sites, s->l.n);
    // Undo should not send the creative copy's initial stock to the pack.
    if (ok && g->s.p.sandbox)
        for (uint32_t i = 0; i < s->l.loads; i++) {
            Load v = s->l.load[i];
            stock_take(sites[v.site], v.id, v.n);
        }
    for (int i = s->l.n - 1; ok && i >= 0; i--)
        ok = remove_building(g, sites[i]);
    free(sites);
    return ok;
}
static int site_room(Game *g, int needed) {
    int room = MAX_BUILDINGS - g->s.used;
    for (int i = g->free_hint; room < needed && i < g->s.used; i++)
        room += !g->s.buildings[i].kind;
    return room;
}
void edit_undo(App *a, bool redo) {
    finish(a);
    Editor *e = a->editor;
    Game *g = a->g;
    if (!e || (redo ? e->index == e->count : e->index == 0)) {
        notice(g, MUTED, "Nothing to %s", redo ? "redo" : "undo");
        return;
    }
    Stroke *s = &e->undo[e->index - !redo];
    Layout *l = &s->l;
    bool removing = s->removing == redo;
    // Preflight the whole edit. Walking out of range must not refund an
    // inaccessible base or leave only part of a conveyor undone.
    for (int i = 0; i < l->n; i++) {
        Site q = l->site[i];
        Pos x = s->x + q.x, y = s->y + q.y;
        if (!near_tile(a, x, y)) {
            notice(g, GOLD, "Move closer to the edited machines");
            return;
        }
        Building *b = building_at(g, x, y);
        if (removing ? (!b || b->kind != q.kind) : (b != NULL)) {
            notice(g, GOLD, "That site has changed");
            return;
        }
        if (!removing) {
            const char *err = can_build(g, q.kind, x, y);
            if (err && strncmp(err, "Plan only", 9) &&
                (!(q.flags & SITE_DIG) || can_excavate(g, q.kind, x, y))) {
                notice(g, GOLD, "%s", err);
                return;
            }
        }
    }
    if (removing && l->n && !dismantle(a, s)) return;
    Budget budget = {0};
    if (!removing && l->n) {
        if (site_room(g, l->n) < l->n) {
            notice(g, GOLD, "Machine limit reached");
            return;
        }
        budget = budget_for(a, l, (Point){s->x, s->y}, 0, false);
    }
    if (g->s.p.sandbox)
        for (int i = 0; i < l->m; i++) {
            Grain *q = &l->grain[redo ? i : l->m - 1 - i];
            Pos x = s->x + q->x, y = s->y + q->y;
            Cell old = read_cell(&g->w, x, y);
            if (old.id != M_FRAME) {
                put(&g->w, x, y, q->v);
                q->v = old;
            }
        }
    if (!removing) {
        uint32_t next = 0;
        for (int i = 0; i < l->n; i++) {
            Site q = l->site[i];
            Building *b = install(a, s->x + q.x, s->y + q.y, q, false, &budget);
            restore_contents(a, l, i, &next, b, false);
        }
    }
    e->index += redo ? 1 : -1;
    notice(g, CYAN, "%s   /   %d machines   %d cells", redo ? "Redone" : "Undone", l->n, l->m);
    report_budget(g, budget);
    chime(g, removing ? SND_REMOVE : SND_BUILD);
}

// Independent per-design files allow a damaged blueprint to be isolated.
// Bound all dimensions before allocating and verify the payload before use.
static uint32_t hash_bytes(uint32_t h, const void *buf, size_t size) {
    const unsigned char *p = buf;
    for (size_t i = 0; i < size; i++)
        h = (h ^ p[i]) * 16777619u;
    return h;
}
static uint32_t checksum(const Header *h, Layout *l) {
    uint32_t sum = hash_bytes(2166136261u, h, offsetof(Header, checksum));
    sum = hash_bytes(sum, l->site, l->n * sizeof(Site));
    sum = hash_bytes(sum, l->grain, l->m * sizeof(Grain));
    if (!l->loads) return sum;
    sum = hash_bytes(sum, &l->loads, sizeof l->loads);
    return hash_bytes(sum, l->load, l->loads * sizeof(Load));
}
static void path_for(App *a, int slot, char path[2100]) {
    snprintf(path, 2100, "%s/plan-%02d.dat", a->folder, slot + 1);
}
static bool store_plan(App *a, Layout *l, int slot, const char *name) {
    if (!a->folder[0] || (!l->n && !l->m) || slot < 0 || slot >= CUSTOM) return false;
    Header h = {"TTSCH01", "", l->w, l->h, l->n, l->m, ITEM_COUNT, B_COUNT, recipe_count};
    if (l->loads) memcpy(h.magic, "TTSCH02", sizeof h.magic);
    snprintf(h.name, NAME, "%.*s", NAME - 1, name[0] ? name : l->name);
    h.checksum = checksum(&h, l);
    char path[2100], tmp[2120];
    path_for(a, slot, path);
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) return false;
    bool ok = fwrite(&h, sizeof h, 1, f) == 1 &&
              (!l->n || fwrite(l->site, sizeof(Site), l->n, f) == (size_t)l->n) &&
              (!l->m || fwrite(l->grain, sizeof(Grain), l->m, f) == (size_t)l->m) &&
              (!l->loads || (fwrite(&l->loads, sizeof l->loads, 1, f) == 1 &&
                             fwrite(l->load, sizeof(Load), l->loads, f) == l->loads));
    if (fclose(f) || !ok || rename(tmp, path)) {
        remove(tmp);
        return false;
    }
    a->editor->saved[slot] = h;
    return true;
}
static bool read_plan(App *a, int slot, Layout *out) {
    if (!a->folder[0]) return false;
    char path[2100];
    path_for(a, slot, path);
    FILE *f = fopen(path, "rb");
    // Only a missing file means a free slot. Preserve unreadable designs.
    if (!out && (f || errno != ENOENT)) snprintf(a->editor->saved[slot].name, NAME, "Unreadable design");
    if (!f) return false;
    Header h;
    Layout l = {0};
    bool ok = false;
    if (fread(&h, sizeof h, 1, f) != 1) goto done;
    bool loaded = !memcmp(h.magic, "TTSCH02", 8);
    // New machines and recipes are appended. Check every record against
    // the layout's original bounds, even when the newer catalog is larger.
    enum { FIRST_CATALOG = 545 };
    if ((!loaded && memcmp(h.magic, "TTSCH01", 8)) || (loaded && !h.n) || !h.name[0] || h.name[NAME - 1] ||
        !h.w || !h.h || h.w > SPAN || h.h > SPAN || (!h.n && !h.m) || h.n > MAX_BUILDINGS || h.m > CELLS ||
        h.items != ITEM_COUNT || h.machines < B_ELEVATOR || h.machines > B_COUNT ||
        h.recipes < FIRST_CATALOG || h.recipes > (unsigned)recipe_count ||
        (h.n && (h.w % TILE || h.h % TILE)) || h.m > h.w * h.h || h.n > (h.w / TILE) * (h.h / TILE))
        goto done;
    if (!out) {
        a->editor->saved[slot] = h;
        ok = true;
        goto done;
    }
    l.w = h.w;
    l.h = h.h;
    l.n = l.sites = h.n;
    l.m = l.grains = h.m;
    memcpy(l.name, h.name, NAME);
    if (l.n) {
        l.site = malloc(l.n * sizeof(Site));
        if (!l.site || fread(l.site, sizeof(Site), l.n, f) != (size_t)l.n) goto done;
    }
    if (l.m) {
        l.grain = malloc(l.m * sizeof(Grain));
        if (!l.grain || fread(l.grain, sizeof(Grain), l.m, f) != (size_t)l.m) goto done;
    }
    if (loaded) {
        if (fread(&l.loads, sizeof l.loads, 1, f) != 1 || !l.loads || l.loads > h.n * (STOCK + 1)) goto done;
        l.capacity = l.loads;
        l.load = malloc(l.loads * sizeof(Load));
        if (!l.load || fread(l.load, sizeof(Load), l.loads, f) != l.loads) goto done;
    }
    if (fgetc(f) != EOF || ferror(f) || checksum(&h, &l) != h.checksum) goto done;
    for (int i = 0; i < l.n; i++) {
        Site q = l.site[i];
        if (q.x < 0 || q.y < 0 || q.x >= l.w || q.y >= l.h || q.x % TILE || q.y % TILE || !q.kind ||
            q.kind >= h.machines || q.dir > 3 || q.level > 3 || q.flags > SITE_OFF || q.recipe < STATION_DISPATCH ||
            (q.recipe == STATION_DISPATCH && (!processor(q.kind)||q.filter)) ||
            q.recipe >= (int)h.recipes || q.filter >= ITEM_COUNT)
            goto done;
    }
    for (int i = 0; i < l.m; i++) {
        Grain q = l.grain[i];
        if (q.x < 0 || q.y < 0 || q.x >= l.w || q.y >= l.h || !q.v.id || q.v.id >= MAT_COUNT ||
            q.v.id == M_FRAME || q.v.t < -273 || q.v.t > 9000)
            goto done;
    }
    for (uint32_t i = 0; i < l.loads; i++) {
        Load v = l.load[i];
        if (v.site >= l.n || !valid_load(l.site[v.site].kind, v)) goto done;
        if (i) {
            Load prev = l.load[i - 1];
            if (prev.site > v.site || (prev.site == v.site && prev.slot >= v.slot)) goto done;
        }
    }
    *out = l;
    ok = true;
done:
    if (!ok) drop(&l);
    fclose(f);
    return ok;
}

typedef struct {
    const char *name, *help;
    int icon;
} Example;
static const Example examples[EXAMPLES] = {
    {"Ore to wire",
     "Stock the left crate with copper ore. Add water and charcoal above the washer and furnace. Keep the "
     "solar arrays clear.",
     B_WIREMILL},
    {"Sixteen-bore mine",
     "Place over Malachite. Load water, coal and charcoal. Each bore needs level 1 and electricity. "
     "Keep solar panels clear.",
     B_DRILL},
    {"Gravity loader", "Drop loose material onto the hopper. Its belt feeds the field crate.", B_HOPPER},
    {"Glassworks",
     "Load sand on the left and charcoal at the top. Glass goes right and ash falls to the lower crate.",
     B_KILN},
    {"Steam plant",
     "Put water in the left crate and coal in the top one. Steam powers the turbine. Ash exits below.",
     B_TURBINE},
    {"Solar farm",
     "Keep 32 cells clear above the arrays. Use grid poles to connect this power bank to your machines.",
     B_SOLAR},
    {"First crusher",
     "Load Malachite or Cassiterite into the left crate. Collect crushed ore on the right. "
     "No fuel or electricity needed.",
     B_CRUSHER},
    {"Steam bore",
     "Aim the bore down at a vein. Load water on the left and coal at the top. Collect ore on the "
     "right and ash below the boiler.",
     B_DRILL},
    {"Four ore lines",
     "Load one ore per row on the left and water above each sluice. Collect concentrate on the right. "
     "Drain tailwater below.",
     B_WASHER},
    {"Deep outpost",
     "Place four bores over a seam. Load radon or tantalum dust in the top crate. The depot sends "
     "everything mined to your pack.",
     B_REACTOR},
    [FACTORIES + PACK_REFINERY] = {"Cell refinery",
     "Load eight units of heavy water into the 2,200 W stellar ring. "
     "The six processors are linked to Dispatch. Refill the ring as needed.",
     B_FUSION},
    [FACTORIES + DRONE_FOUNDRY] = {"Drone foundry",
     "44 processors linked to Dispatch. Set arrays at Y 64 or less. Keep 32 cells clear overhead. "
     "With 16 heliostats, the arrays supply 10,560 W day and night.",
     B_CHIP}};

static Example description(int id) {
    if (id>=PROCESS_PLANS && id<FACTORIES) {
        const ProcessLab *p=&processes[id-PROCESS_PLANS];
        return (Example){p->name,p->plan,p->icon};
    }
    return examples[id];
}
static bool factory_site(Layout *l, int x, int y, int kind) {
    l->w = max_i(l->w, (x + 1) * TILE);
    l->h = max_i(l->h, (y + 1) * TILE);
    int mode=processor(kind)?STATION_DISPATCH:STATION_INPUTS;
    return append_site(l, (Site){x * TILE, y * TILE, mode, 0, kind, 0, kind == B_FUSION ? 0 : 3});
}
static bool example(Layout *l, int id) {
    snprintf(l->name, NAME, "%s", description(id).name);
    if (id>=PROCESS_PLANS && id<FACTORIES) {
        const ProcessLab *p=&processes[id-PROCESS_PLANS];
        for (int i=0;i<p->count;i++) {
            const ProcessSite *s=p->sites+i;
            int x=s->x*TILE,y=s->y*TILE;
            Site q={x,y,process_recipe(s),s->filter,s->kind,s->dir};
            if (!append_site(l,q)) return false;
            l->w=max_i(l->w,x+TILE);l->h=max_i(l->h,y+TILE);
        }
        return true;
    }
    // Keep the build order of the two campaign trials. Neither supplies nor
    // orbital equipment belong in the blueprint.
    if (id == FACTORIES + PACK_REFINERY) {
        const int row[] = {B_DEPOT, B_FUSION, B_ASSEMBLER, B_KILN, B_SMELTER, B_WIREMILL, B_PRESS, B_BOILER};
        for (int i = 0; i < COUNT(row); i++)
            if (!factory_site(l, i, 0, row[i])) return false;
        return true;
    }
    if (id == FACTORIES + DRONE_FOUNDRY) {
        const int pair[][2] = {{B_ASSEMBLER, B_KILN}, {B_SMELTER, B_PRESS}, {B_CHIP, B_WIREMILL},
                               {B_BOILER, B_CRUSHER}, {B_WASHER, B_CENTRIFUGE}};
        const int end[] = {B_ELECTROLYZER, B_CHEM, B_REFINERY, B_ARC, B_DEPOT};
        for (int x = 0; x < 22; x++)
            if (!factory_site(l, x, 0, B_SOLAR)) return false;
        for (int x = 0; x < 8; x += 2)
            for (int y = 0; y < COUNT(pair); y++)
                for (int i = 0; i < 2; i++)
                    if (!factory_site(l, x + i, y + 1, pair[y][i])) return false;
        for (int y = 0; y < COUNT(end); y++)
            if (!factory_site(l, 8, y + 1, end[y])) return false;
        return true;
    }
    if (id == WIRE_LINE || id == MINE) {
        // Reuse the tested layouts from the two industrial labs, discarding
        // the demonstration world's ore deposits and preloaded supplies.
        Game *g = calloc(1, sizeof(Game));
        if (!g) return false;
        game_init(g, 1, EMPTY, true);
        g->silent = true;
        if (id == MINE)
            mining_field(g, 0, 10 * TILE);
        else
            starter_line(g, 0, 6 * TILE);
        bool ok = true;
        for (int i = 0; i < g->s.used; i++) {
            Building *b = &g->s.buildings[i];
            if (!append_site(l, settings(g, b, (int)b->x, (int)b->y))) {
                ok = false;
                break;
            }
            l->w = max_i(l->w, (int)b->x + TILE);
            l->h = max_i(l->h, (int)b->y + TILE);
        }
        game_free(g);
        free(g);
        return ok && l->n;
    }
    static const struct {
        int id, x, y, k, dir, filter, level;
    } pieces[] = {{LOADER, 0, 0, B_HOPPER},
                  {LOADER, 1, 0, B_BELT},
                  {LOADER, 2, 0, B_BELT},
                  {LOADER, 3, 0, B_CRATE},
                  {GLASSWORKS, 0, 2, B_CRATE},
                  {GLASSWORKS, 1, 2, B_BELT, 0, M_SAND},
                  {GLASSWORKS, 2, 2, B_KILN},
                  {GLASSWORKS, 2, 0, B_CRATE, 1},
                  {GLASSWORKS, 2, 1, B_BELT, 1, M_CHAR},
                  {GLASSWORKS, 3, 2, B_BELT, 0, M_GLASS},
                  {GLASSWORKS, 4, 2, B_CRATE},
                  {GLASSWORKS, 2, 3, B_BELT, 1, M_ASH},
                  {GLASSWORKS, 2, 4, B_CRATE},
                  {STEAM_PLANT, 0, 2, B_CRATE},
                  {STEAM_PLANT, 1, 2, B_PIPE, 0, M_WATER},
                  {STEAM_PLANT, 2, 2, B_BOILER},
                  {STEAM_PLANT, 2, 0, B_CRATE, 1},
                  {STEAM_PLANT, 2, 1, B_BELT, 1, M_COAL},
                  {STEAM_PLANT, 3, 2, B_PIPE, 0, M_STEAM},
                  {STEAM_PLANT, 4, 2, B_TURBINE},
                  {STEAM_PLANT, 5, 2, B_BATTERY},
                  {STEAM_PLANT, 6, 2, B_POLE},
                  {STEAM_PLANT, 2, 3, B_BELT, 1, M_ASH},
                  {STEAM_PLANT, 2, 4, B_CRATE},
                  {SOLAR_FARM, 0, 0, B_SOLAR},
                  {SOLAR_FARM, 1, 0, B_SOLAR},
                  {SOLAR_FARM, 2, 0, B_SOLAR},
                  {SOLAR_FARM, 3, 0, B_SOLAR},
                  {SOLAR_FARM, 4, 0, B_SOLAR},
                  {SOLAR_FARM, 5, 0, B_SOLAR},
                  {SOLAR_FARM, 6, 0, B_SOLAR},
                  {SOLAR_FARM, 7, 0, B_SOLAR},
                  {SOLAR_FARM, 1, 1, B_BATTERY},
                  {SOLAR_FARM, 3, 1, B_POLE},
                  {SOLAR_FARM, 4, 1, B_POLE},
                  {SOLAR_FARM, 6, 1, B_BATTERY},
                  {CRUSHING, 0, 0, B_CRATE},
                  {CRUSHING, 1, 0, B_BELT},
                  {CRUSHING, 2, 0, B_CRUSHER},
                  {CRUSHING, 3, 0, B_BELT},
                  {CRUSHING, 4, 0, B_CRATE},
                  {STEAM_BORE, 0, 2, B_CRATE},
                  {STEAM_BORE, 1, 2, B_PIPE, 0, M_WATER},
                  {STEAM_BORE, 2, 2, B_BOILER},
                  {STEAM_BORE, 2, 0, B_CRATE, 1},
                  {STEAM_BORE, 2, 1, B_BELT, 1, M_COAL},
                  {STEAM_BORE, 3, 2, B_PIPE, 0, M_STEAM},
                  {STEAM_BORE, 4, 2, B_DRILL, 1},
                  {STEAM_BORE, 5, 2, B_BELT},
                  {STEAM_BORE, 6, 2, B_CRATE},
                  {STEAM_BORE, 2, 3, B_BELT, 1, M_ASH},
                  {STEAM_BORE, 2, 4, B_CRATE},
                  {BULK_WASH, 0, 2, B_CRATE},
                  {BULK_WASH, 1, 2, B_LIFT},
                  {BULK_WASH, 2, 2, B_CRUSHER, 0, 0, 3},
                  {BULK_WASH, 3, 2, B_LIFT},
                  {BULK_WASH, 4, 2, B_WASHER, 0, 0, 3},
                  {BULK_WASH, 5, 2, B_LIFT},
                  {BULK_WASH, 6, 2, B_CRATE},
                  {BULK_WASH, 4, 0, B_CRATE, 1},
                  {BULK_WASH, 4, 1, B_PIPE, 1, M_WATER},
                  {BULK_WASH, 4, 3, B_PIPE, 1, M_DIRTY},
                  {BULK_WASH, 4, 4, B_CRATE},
                  {OUTPOST, 0, 3, B_DRILL, 1, 0, 3},
                  {OUTPOST, 1, 3, B_DRILL, 1, 0, 3},
                  {OUTPOST, 2, 3, B_DRILL, 1, 0, 3},
                  {OUTPOST, 3, 3, B_DRILL, 1, 0, 3},
                  // Arms collect several cuts per packet so four full-speed
                  // drills can share the same horizontal lift.
                  {OUTPOST, 0, 2, B_ARM, 3},
                  {OUTPOST, 1, 2, B_ARM, 3},
                  {OUTPOST, 2, 2, B_ARM, 3},
                  {OUTPOST, 3, 2, B_ARM, 3},
                  {OUTPOST, 0, 1, B_LIFT},
                  {OUTPOST, 1, 1, B_LIFT},
                  {OUTPOST, 2, 1, B_LIFT},
                  {OUTPOST, 3, 1, B_LIFT},
                  {OUTPOST, 4, 1, B_DEPOT},
                  {OUTPOST, 0, 0, B_CRATE},
                  {OUTPOST, 1, 0, B_BELT},
                  {OUTPOST, 2, 0, B_REACTOR}};
    for (int i = 0; i < COUNT(pieces); i++)
        if (pieces[i].id == id) {
            for (int j = 0; j < (id == BULK_WASH ? 4 : 1); j++) {
                int x = pieces[i].x * TILE, y = (pieces[i].y + 5 * j) * TILE;
                Site q = {x, y, -1, pieces[i].filter, pieces[i].k, pieces[i].dir, pieces[i].level};
                if (!append_site(l, q)) return false;
                l->w = max_i(l->w, x + TILE);
                l->h = max_i(l->h, y + TILE);
            }
        }
    return true;
}
static bool copying_contents(App *a) {
    return a->g->s.p.sandbox && (a->editor->copy_contents || a->in.alt);
}
static void capture(App *a) {
    Game *g = a->g;
    Editor *e = a->editor;
    Layout l = {0};
    Pos x = a->wx < a->drag_x ? a->wx : a->drag_x, y = a->wy < a->drag_y ? a->wy : a->drag_y;
    Pos x1 = a->wx + a->drag_x - x, y1 = a->wy + a->drag_y - y;
    bool particles = g->s.p.sandbox && !a->in.shift;
    if (snap(x1) - snap(x) + TILE > SPAN || snap(y1) - snap(y) + TILE > SPAN) goto too_big;
    for (int i = 0; i < g->s.used; i++) {
        Building *b = &g->s.buildings[i];
        if (b->kind && b->x >= snap(x) && b->x <= x1 && b->y >= snap(y) && b->y <= y1) {
            if (!append_site(&l, settings(g, b, (int)(b->x - snap(x)), (int)(b->y - snap(y))))) goto too_big;
            if (copying_contents(a) && !b->ghost && !capture_contents(&l, b)) {
                drop(&l);
                notice(g, GOLD, "Could not copy the contents. Previous selection kept.");
                return;
            }
        }
    }
    Pos ox = l.n ? snap(x) : x, oy = l.n ? snap(y) : y;
    l.w = (int)(l.n ? snap(x1) + TILE - ox : x1 + 1 - x);
    l.h = (int)(l.n ? snap(y1) + TILE - oy : y1 + 1 - y);
    if (particles) {
        if ((x1 - x + 1) * (y1 - y + 1) > 4 * CELLS) goto too_big;
        for (Pos j = y; j <= y1; j++)
            for (Pos i = x; i <= x1; i++) {
                Cell v = read_cell(&g->w, i, j);
                if (v.id > M_FRAME && !append_grain(&l, (Grain){i - ox, j - oy, v}, CELLS)) goto too_big;
            }
    }
    if (!l.n && !l.m) {
        notice(g, GOLD, particles ? "Selection is empty" : "Select at least one machine");
        drop(&l);
        return;
    }
    snprintf(l.name, NAME, "%s", l.n ? machines[l.site[0].kind].name : name_of(l.grain[0].v.id));
    drop(&e->clip);
    e->clip = l;
    e->choice = e->offset = e->parts_offset = 0;
    notice(g, CYAN, "Copied %d machines%s and %d cells   /   R rotates   /   Click to place",
           l.n, l.loads ? " with contents" : "", l.m);
    select_tool(a, PASTE, 0);
    chime(g, SND_SCAN);
    return;
too_big:
    drop(&l);
    notice(g, GOLD, "Selection too large. Try a smaller area or Shift for machines only.");
}
static Point origin(App *a, Layout *l) {
    int w = (a->dir & 1) ? l->h : l->w, h = (a->dir & 1) ? l->w : l->h;
    if (l->n) return (Point){snap(a->wx) - w / (2 * TILE) * TILE, snap(a->wy) - h / (2 * TILE) * TILE};
    return (Point){a->wx - w / 2, a->wy - h / 2};
}
static Point rotate(Layout *l, int d, Point p, int x, int y, int size) {
    switch (d & 3) {
    case 1:
        return (Point){p.x + l->h - size - y, p.y + x};
    case 2:
        return (Point){p.x + l->w - size - x, p.y + l->h - size - y};
    case 3:
        return (Point){p.x + y, p.y + l->w - size - x};
    default:
        return (Point){p.x + x, p.y + y};
    }
}
// Keep enough plates to build every accepted base, even a plan
// waiting on other parts. Job reservations already live outside the pack.
static Budget budget_for(App *a, Layout *l, Point p, int dir, bool dig) {
    Game *g = a->g;
    Budget result = {.plates = inventory(g, P_PLATE)};
    if (g->s.p.sandbox) return result;
    for (int i = 0; i < l->n && result.plates > 0; i++) {
        Site q = l->site[i];
        const Stack *cost = machines[q.kind].cost;
        for (int j = 0; j < 3; j++) {
            if (cost[j].id != P_PLATE) continue;
            Point at = rotate(l, dir, p, q.x, q.y, TILE);
            if (!near_tile(a, at.x, at.y)) continue;
            const char *err = can_build(g, q.kind, at.x, at.y);
            if (!err || !strncmp(err, "Plan only", 9) ||
                ((dig || (q.flags & SITE_DIG)) && !can_excavate(g, q.kind, at.x, at.y)))
                result.plates -= cost[j].n;
        }
    }
    return result;
}
static void write_cell(App *a, Pos x, Pos y, Cell val) {
    if (llabs(x) >= LIMIT || llabs(y) >= LIMIT) return;
    World *w = &a->g->w;
    Cell before = read_cell(w, x, y);
    if (before.id == M_FRAME || !memcmp(&before, &val, sizeof val)) return;
    record(a, x, y, before);
    put(w, x, y, val);
}
// A sample rack, including a test pulse, is one undoable sandbox edit.
bool edit_stencil(App *a, Point center, const Point *to, const Cell *cells, int count) {
    if (!a->g->s.p.sandbox || count < 1 || count > CIRCUIT_KIT) return false;
    Editor *e = editor(a);
    if (!e) return false;
    finish(a);
    for (int i = 0; i < count; i++) {
        Point p = to[i];
        if (llabs(p.x-center.x) > 8 || llabs(p.y-center.y) > 8 ||
            !at(&a->g->w,p.x,p.y) || matter(&a->g->w,p.x,p.y) == M_FRAME) return false;
    }
    e->current.x = center.x;
    e->current.y = center.y;
    // Include unchanged inlets and outlets touched by the test pulse.
    for (int i = 0; i < count; i++) {
        record(a, to[i].x, to[i].y, read_cell(&a->g->w, to[i].x, to[i].y));
        put(&a->g->w, to[i].x, to[i].y, cells[i]);
    }
    finish(a);
    return true;
}
// Ctrl is deliberate. A refused order must never fall through to partial
// local placement, even where the layout crosses the edge of robot reach.
static FieldQuote remote_order(App *a, Layout *l, Point p, bool commit) {
    if (l->m) return (FieldQuote){"Remote orders need a machines-only blueprint"};
    if (l->n > FIELD_MAX || l->w > FIELD_SIDE * TILE || l->h > FIELD_SIDE * TILE)
        return (FieldQuote){"Too large for one depot"};
    FieldSite *sites = a->editor->field;
    for (int i = 0; i < l->n; i++) {
        Site q = l->site[i];
        Point at = rotate(l, a->dir, p, q.x, q.y, TILE);
        sites[i] = (FieldSite){at, q.kind, (q.dir + a->dir) & 3, q.level};
    }
    return field_order(a->g, sites, l->n, dig_stamp(a), commit);
}
static void remote_stamp(App *a, Layout *l, Point p) {
    Game *g = a->g;
    if (a->ui_off) {
        notice(g, GOLD, "Show the preview with F2 before sending a remote order");
        return;
    }
    FieldQuote q = remote_order(a, l, p, true);
    if (q.error) {
        notice(g, GOLD, "%s", q.error);
        return;
    }
    // History records ordinary sites. Undo and redo still require the
    // robot to be near every site, and neither carries the dispatch fee.
    for (int i = 0; i < l->n; i++) {
        Point at = a->editor->field[i].at;
        Building *b = building_at(g, at.x, at.y);
        configure(g, b, l->site[i]);
        record_site(a, at.x, at.y, history_site(g, b));
    }
    notice(g, CYAN, "Remote order   /   %d queued   /   %d to clear   /   Spent %d cell %s",
           l->n, q.digging, q.packs, q.packs == 1 ? "pack" : "packs");
    chime(g, SND_BUILD);
}
static void stamp(App *a) {
    Game *g = a->g;
    Layout *l = &a->editor->clip;
    Point p = origin(a, l);
    if (!l->n && (!l->m || !g->s.p.sandbox)) {
        open_panel(a, SCHEMATICS);
        return;
    }
    int locked=program_lock(g,l);
    if (locked) {
        notice(g,GOLD,"Research %s before placing this program.",techs[locked].name);
        return;
    }
    if (a->in.ctrl && !g->s.p.sandbox) {
        remote_stamp(a, l, p);
        return;
    }
    int built = 0, plans = 0, digging = 0;
    bool dig = dig_stamp(a);
    Budget budget = budget_for(a, l, p, a->dir, dig);
    if (g->s.p.sandbox)
        for (int j = 0; j < l->m; j++) {
            Grain q = l->grain[j];
            Point at = rotate(l, a->dir, p, q.x, q.y, 1);
            if (circuit_modes(q.v.id)) q.v = circuit_rotate(q.v,a->dir);
            else for (int i = 0; i < (a->dir & 3); i++) {
                int vx = q.v.vx;
                q.v.vx = bound(-q.v.vy, -127, 127);
                q.v.vy = vx;
            }
            write_cell(a, at.x, at.y, q.v);
        }
    uint32_t next = 0;
    for (int j = 0; j < l->n; j++) {
        Site q = l->site[j];
        Point at = rotate(l, a->dir, p, q.x, q.y, TILE);
        q.dir = (q.dir + a->dir) & 3;
        if (dig) q.flags |= SITE_DIG;
        Building *b = install(a, at.x, at.y, q, true, &budget);
        restore_contents(a, l, j, &next, b, true);
        if (b) {
            if (excavating(b)) digging++;
            if (b->ghost)
                plans++;
            else
                built++;
        }
    }
    int cells = a->editor->current.l.m;
    char report[144];
    snprintf(report, sizeof report, "%d built  /  %d planned  /  %d skipped", built, plans, l->n - built - plans);
    if (digging)
        snprintf(report + strlen(report), sizeof report - strlen(report), "  /  %d to clear", digging);
    if (cells) snprintf(report + strlen(report), sizeof report - strlen(report), "  /  %d cells edited", cells);
    notice(g, budget.queued || plans || built < l->n ? GOLD : CYAN, "%s", report);
    report_budget(g, budget);
    if (built + plans + cells) chime(g, SND_BUILD);
}

// Tools use world coordinates even when the camera moves during a gesture.
static bool deleting(App *a) {
    return a->tool == REMOVE || (a->tool == BUILD && a->erasing);
}
static bool erase_matter(App *a) {
    return a->tool == DRILL ? !a->erasing : a->erasing;
}
static int radius(App *a) {
    return bound(a->radius, 0, brush_limit(a));
}
static void site_step(App *a, Pos x, Pos y, int dir, bool first) {
    Game *g = a->g;
    if (!near_tile(a, x, y)) {
        if (first) notice(g, GOLD, "Move closer to build here");
        return;
    }
    if (deleting(a)) {
        Building *b = building_at(g, x, y);
        if (b) {
            Site removed = history_site(g, b);
            if (!remove_building(g, b)) return;
            record_site(a, x, y, removed);
            if (first) chime(g, SND_REMOVE);
        }
        return;
    }
    Site s = {.kind = a->kind, .dir = dir, .recipe = -1};
    Building *b = install(a, x, y, s, true, NULL);
    if (!b && first) {
        const char *err = can_build(g, a->kind, x, y);
        if (err) notice(g, GOLD, "%s", err);
    } else if (b && first) {
        if (b->ghost) notice(g, GOLD, "Plan placed. Collect the missing parts to build.");
        chime(g, SND_BUILD);
    }
}
static void lay_line(App *a, bool first) {
    Stroke *s = &a->editor->current;
    Pos x = snap(a->last_x), y = snap(a->last_y), u = snap(a->wx), v = snap(a->wy);
    if (first) site_step(a, x, y, a->dir, true);
    int k = a->kind;
    bool route = !s->removing && !a->in.shift && (k == B_BELT || k == B_PIPE || k == B_LIFT);
    // Travel by cardinal steps. Adjacent tiles stay connected on fast
    // diagonal drags. Only turn the last tile we just placed ourselves.
    while (x != u || y != v) {
        int d = llabs(u - x) >= llabs(v - y) ? (u > x ? 0 : 2) : (v > y ? 1 : 3);
        if (route && s->l.n) {
            Site *q = &s->l.site[s->l.n - 1];
            if (s->x + q->x == x && s->y + q->y == y && q->kind == k) {
                Building *b = building_at(a->g, x, y);
                if (b) b->dir = q->dir = d;
            }
        }
        x += dx[d] * TILE;
        y += dy[d] * TILE;
        site_step(a, x, y, route ? d : a->dir, false);
    }
}
static bool brush_ready(App *a) {
    Editor *e = a->editor;
    uint32_t now = a->g->w.tick;
    if (e->used_brush && now - e->brush_tick < 2) return false;
    e->used_brush = true;
    e->brush_tick = now;
    return true;
}
// Short clicks underfoot line up the shaft automatically. Holding Descend
// widens the targeting area so the player can keep drilling as the view moves.
static bool shaft_aim(App *a) {
    if (a->tool != DRILL || a->in.right || a->g->s.p.sandbox || radius(a)<3 || a->cam.detached) return false;
    const Robot *b=&a->g->s.bot;
    Pos x=llabs(a->wx-(Pos)floor(b->x)),y=a->wy-(Pos)floor(b->y);
    return (x<=3 && y>=0 && y<=4) || (descending(a) && x<=24 && y>=-5 && y<=96);
}
static void campaign_brush(App *a, bool first) {
    Pos x = a->wx, y = a->wy;
    Game *g = a->g;
    if (!check_range(a, x, y)) {
        if (first) notice(g, GOLD, "Move closer to reach this area");
        return;
    }
    // A paused tick never advances the continuous brush cooldown. Each
    // separate paint click still pays in full. Mining keeps its rate cap.
    if (!(first && a->paused && a->tool == PAINT && !erase_matter(a)) && !brush_ready(a)) return;
    if (erase_matter(a)) {
        bool shaft=shaft_aim(a);
        int count=shaft?cut_shaft(g,radius(a),a->in.shift):cut_with_drill(g,x,y,radius(a),a->in.shift);
        if (!count && first) {
            if(shaft){x=(Pos)floor(g->s.bot.x);y=(Pos)floor(g->s.bot.y);}
            Id id = matter(&g->w, x, y);
            if (id > M_FRAME && !diggable(id, rank_of(g)))
                notice(g, GOLD, "%s requires drill tier %d", name_of(id), mat[id].hardness);
        }
    } else if (a->material > M_FRAME && a->material < MAT_COUNT) {
        if (first && !inventory(g, a->material)) notice(g, GOLD, "No %s in your pack", name_of(a->material));
        if (spray_configured(g, x, y, radius(a), a->material, a->paint_mode[a->material],
                             a->paint_turn[a->material]) && first) chime(g, SND_SPLASH);
    }
}
static void brush_pixel(App *a, Pos x, Pos y) {
    if (erase_matter(a)) {
        write_cell(a, x, y, cell(M_AIR));
        return;
    }
    if (a->tool == PAINT || a->tool == DRILL) {
        if (a->material > M_FRAME && a->material < MAT_COUNT) write_cell(a, x, y, brush_sample(a));
        return;
    }
    Cell c = read_cell(&a->g->w, x, y);
    if (c.id <= M_FRAME) return;
    if (a->tool == WIND) {
        if (circuit_modes(c.id)) return;
        c.vx = bound(c.vx + 6 * dx[a->dir & 3], -16, 16);
        c.vy = bound(c.vy + 6 * dy[a->dir & 3], -16, 16);
    } else
        c.t = bound(c.t + (a->tool == HEAT ? 80 : -80), -273, 9000);
    write_cell(a, x, y, c);
}
static void stroke_line(App *a, Pos x, Pos y, Pos u, Pos v) {
    // Fill one span per scanline of the swept brush. This visits each cell
    // once, even for a thick line, so heat is uniform along the segment.
    int ax = (int)llabs(u - x), ay = (int)llabs(v - y), r = radius(a);
    bool swap = ax > ay;
    int len = max_i(ax, ay);
    int delta = (int)(swap ? v - y : u - x), sign = (swap ? u - x : v - y) < 0 ? -1 : 1;
    for (int i = -r; i <= len + r; i++) {
        int lo = INT_MAX, hi = INT_MIN;
        for (int j = max_i(0, i - r); j <= min_i(i + r, len); j++) {
            int span = (int)sqrt(r * r - (i - j) * (i - j));
            int mid = len ? (int)round(delta * (double)j / len) : 0;
            lo = min_i(lo, mid - span);
            hi = max_i(hi, mid + span);
        }
        for (int k = lo; k <= hi; k++)
            brush_pixel(a, x + (swap ? i * sign : k), y + (swap ? k : i * sign));
    }
}
static void rectangle(App *a) {
    Pos x = a->drag_x, y = a->drag_y;
    int w = (int)llabs(a->wx - x) + 1, h = (int)llabs(a->wy - y) + 1;
    if (a->wx < x) x = a->wx;
    if (a->wy < y) y = a->wy;
    int rim = radius(a) + 1;
    if ((int64_t)w * h > 2 * CELLS) {
        notice(a->g, GOLD, "Draw a smaller rectangle");
        return;
    }
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            if (a->editor->shape == FILL_RECT || i < rim || i >= w - rim || j < rim || j >= h - rim)
                brush_pixel(a, x + i, y + j);
}
static void flood(App *a) {
    // The viewport bounds a spill into open sky. Mark on enqueue, so the
    // work list is bounded even when heating a region of unchanged matter.
    int z = a->cam.zoom;
    int w = (a->screen.w + a->cam.crop_x + z - 1) / z;
    int h = (a->screen.h + a->cam.crop_y + z - 1) / z;
    int x = (int)(a->wx - a->cam.left), y = (int)(a->wy - a->cam.top);
    if (x < 0 || x >= w || y < 0 || y >= h) return;
    if ((int64_t)w * h > 2 * CELLS) {
        notice(a->g, GOLD, "Zoom in before flood filling");
        return;
    }
    Id id = matter(&a->g->w, a->wx, a->wy);
    if (id == M_FRAME || (!id && erase_matter(a))) return;
    int *queue = malloc(sizeof(int) * w * h);
    uint8_t *seen = calloc(w * h, 1);
    if (!queue || !seen) {
        free(queue);
        free(seen);
        notice(a->g, RED, "Could not allocate flood fill");
        return;
    }
    int n = 1;
    queue[0] = y * w + x;
    seen[queue[0]] = 1;
    for (int i = 0; i < n; i++) {
        int u = queue[i] % w, v = queue[i] / w;
        brush_pixel(a, a->cam.left + u, a->cam.top + v);
        for (int d = 0; d < 4; d++) {
            int j = u + dx[d], k = v + dy[d];
            if (j < 0 || j >= w || k < 0 || k >= h || seen[k * w + j]) continue;
            seen[k * w + j] = 1;
            if (matter(&a->g->w, a->cam.left + j, a->cam.top + k) == id) queue[n++] = k * w + j;
        }
    }
    free(queue);
    free(seen);
}
static void inspect(App *a, Building *b) {
    if (b) {
        inspect_machine(a,b);
    } else {
        Id m = matter(&a->g->w, a->wx, a->wy);
        if (!check_range(a, a->wx, a->wy) && !unlocked(a->g, T_SONAR))
            notice(a->g, GOLD, "Out of scanner range");
        else if (m > M_FRAME) {
            discover(a->g, m);
            Cell c = read_cell(&a->g->w, a->wx, a->wy);
            if (circuit_samples(c)) open_stencil(a, (Point){a->wx, a->wy}, c);
            else pick_item(a, m);
        } else
            notice(a->g, MUTED, "Aim at material or a machine");
    }
}
void world_tools(App *a) {
    Input *in = &a->in;
    Game *g = a->g;
    Editor *e = editor(a);
    if (!e) return;
    if (a->page != RUNNING || a->panel != CLOSED || in->ui || in->consumed || in->middle ||
        llabs(a->wx) > LIMIT - 4096 || llabs(a->wy) > LIMIT - 4096) {
        finish(a);
        return;
    }
    if (a->dragging && e->tool != a->tool) finish(a);
    bool first = in->lc || in->rc;
    if (first) {
        finish(a);
        Building *b = building_at(g, a->wx, a->wy);
        if (a->find_site) {
            if (in->rc) open_panel(a,CLOSED);
            else if (b) inspect_machine(a,b);
            else notice(g,GOLD,"Click the machine, or press Esc to cancel.");
            return;
        }
        if (a->tool == SCAN || ((a->tool == DRILL || a->tool == BUILD) && in->lc && b)) {
            if(in->shift_click&&station_ready(b)){
                int n;
                const char *why=station_collect(g,b,&n);
                if(why)notice(g,GOLD,"%s",why);
                else notice(g,CYAN,"%s   /   Collected %d",machines[b->kind].name,n);
                if(n&&!a->headless)chime(g,SND_CRAFT);
            }else inspect(a,b);
            return;
        }
        if (in->rc && (a->tool == SELECT || a->tool == PASTE)) {
            select_tool(a, g->s.p.sandbox ? PAINT : DRILL, a->material);
            return;
        }
        a->dragging = true;
        a->erasing = in->rc;
        e->tool = a->tool;
        e->shape = g->s.p.sandbox ? a->shape : ROUND;
        e->current.removing = deleting(a);
        e->current.x = a->drag_x = a->last_x = a->wx;
        e->current.y = a->drag_y = a->last_y = a->wy;
    }
    if (!a->dragging) return;
    // A jump can leave the cursor thousands of tiles from the previous
    // frame. End the edit before interpolating any part of that distance.
    if (llabs(a->wx - a->drag_x) > SPAN || llabs(a->wy - a->drag_y) > SPAN ||
        llabs(a->wx - a->last_x) > 4096 || llabs(a->wy - a->last_y) > 4096) {
        finish(a);
        notice(g, GOLD, "Begin another stroke to continue");
        return;
    }
    bool end = a->erasing ? (in->ru || !in->right) : (in->lu || !in->left);
    bool moved = a->wx != a->last_x || a->wy != a->last_y;
    if (a->tool == SELECT) {
        if (end) capture(a);
    } else if (a->tool == PASTE) {
        if (a->kit.id) place_example(a,true);
        else stamp(a);
        end = true;
    } else if (a->tool == BUILD || a->tool == REMOVE)
        lay_line(a, first);
    else if (!g->s.p.sandbox) {
        if (a->tool == DRILL || a->tool == PAINT) campaign_brush(a, first);
    } else if (e->shape == FLOOD) {
        flood(a);
        end = true;
    } else if (e->shape == SEGMENT) {
        if (end) stroke_line(a, a->drag_x, a->drag_y, a->wx, a->wy);
    } else if (e->shape == FILL_RECT || e->shape == OUTLINE) {
        if (end) rectangle(a);
    } else if (first || moved || brush_ready(a)) {
        stroke_line(a, a->last_x, a->last_y, a->wx, a->wy);
        e->used_brush = true;
        e->brush_tick = g->w.tick;
    }
    a->last_x = a->wx;
    a->last_y = a->wy;
    if (end) finish(a);
}

// World preview. Place the caption away from the active cell and below the
// HUD in draw order. Violet stripes mark sites that will be excavated.
static void caption(App *a, int x, int y, const char *s, Color ink, const char *detail, Color accent) {
    Canvas *c = &a->screen;
    int w = max_i(width(BOLD, 16, s), detail ? width(BOLD, 16, detail) : 0);
    w = min_i(w + 18, c->w - 8);
    int h = detail ? 49 : 27, top = detail ? 146 : 4, bottom = c->h - h - (detail ? 235 : 4);
    if (a->g->s.p.sandbox && (a->tool == SELECT || a->tool == PASTE)) {
        top = 146;
        bottom = c->h - h - 112;
    }
    int u = bound(x, 4, c->w - w - 4), v = bound(y, top, bottom);
    if (inside((Rect){u - 3, v - 3, w + 6, h + 7}, a->in.mx, a->in.my)) {
        v = a->in.my - h - 9;
        if (v < top) v = a->in.my + 9;
    }
    panel_box(c, (Rect){u, v, w, h}, UI_DARK, mix(UI_EDGE, ink, 120));
    fit(c, u + 9, v + 4, w - 18, BOLD, 16, ink, s);
    if (detail) fit(c, u + 9, v + 26, w - 18, BOLD, 16, accent, detail);
}
static void badge(App *a, int x, int y, const char *s, Color ink) {
    caption(a, x, y, s, ink, NULL, ink);
}
static void arrow(Canvas *c, int x, int y, int size, int d, Color ink, bool intake) {
    int i = dx[d], j = dy[d], len = max_i(3, size / 5), wing = max_i(2, len / 2);
    x += size / 2 + i * (size / 2 - 2);
    y += size / 2 + j * (size / 2 - 2);
    if (intake) {
        x -= len * i;
        y -= len * j;
        i = -i;
        j = -j;
    }
    for (int t = 1; t >= 0; t--) {
        Color color = t ? UI_DARK : ink;
        line(c, x, y + t, x - i * len, y + t - j * len, color);
        for (int side = -1; side <= 1; side += 2)
            line(c, x, y + t, x - i * wing + j * wing * side, y + t - j * wing - i * wing * side, color);
    }
}
static void tile_preview(App *a, int kind, int d, int level, Pos x, Pos y, Color ink, bool art) {
    int u = sx(a, x), v = sy(a, y), size = TILE * a->cam.zoom;
    Canvas *c = &a->screen;
    if (u >= c->w || v >= c->h || u + size <= 0 || v + size <= 0) return;
    if (art && kind > 0 && kind < B_COUNT) {
        machine_art(c, kind, u, v, size, d, level, 0, false, 0);
        shade(c, u, v, size, size, UI_DARK, 78);
    }
    shade(c, u, v, size, size, ink, 48);
    if (ink == LILAC)
        for (int i = 4; i < size * 2; i += 8) {
            int start = max_i(0, i - size + 1), end = min_i(i, size - 1);
            line(c, u + start, v + end, u + end, v + start, LILAC);
        }
    border(c, u, v, size, size, ink);
    if (art) {
        if ((kind <= B_DRILL && kind != B_CRATE) || kind == B_WARP || kind == B_SUPPLY || kind >= B_HEATER)
            arrow(c, u, v, size, d, ink, false);
        if (kind == B_SPLITTER || kind == B_SORTER) arrow(c, u, v, size, (d + 1) & 3, GOLD, false);
        if (kind == B_ARM || kind == B_PUMP || kind == B_OUTLET) arrow(c, u, v, size, d ^ 2, BLUE, true);
        if (kind == B_HOPPER) arrow(c, u, v, size, 3, BLUE, true);
    }
}
static const char *constraint(App *a, int k, Pos x, Pos y) {
    return near_tile(a, x, y) ? can_build(a->g, k, x, y) : "Out of reach";
}
static Color status_color(const char *why) {
    return !why ? GREEN : !strncmp(why, "Plan only", 9) ? GOLD : RED;
}
static void preview_remote(App *a, Layout *l, Point p, int u, int v) {
    FieldQuote q = remote_order(a, l, p, false);
    int available = automation_stock(a->g, P_BATTERY);
    char line1[144], line2[144];
    if (q.packs)
        for (int i = 0; i < l->n; i++) {
            FieldSite s = a->editor->field[i];
            Color ink = !q.checked || s.blocked ? RED : s.dig ? LILAC : GOLD;
            tile_preview(a, s.kind, s.dir, 0, s.at.x, s.at.y, ink, l->n <= 1000);
        }
    if (q.error)
        snprintf(line1, sizeof line1, "Remote order blocked   /   %s", q.error);
    else
        snprintf(line1, sizeof line1, "Ctrl%s-click to queue %d   /   Parts and upgrades paid as built",
                 q.digging ? "+Shift" : "", l->n);
    if (!q.checked && q.packs)
        snprintf(line2, sizeof line2, "One powered depot within %d tiles of all machines   /   Order costs %d cell %s",
                 FIELD_RADIUS, q.packs, q.packs == 1 ? "pack" : "packs");
    else if (!q.checked)
        snprintf(line2, sizeof line2, "Use machines only, up to %d x %d tiles", FIELD_SIDE, FIELD_SIDE);
    else {
        snprintf(line2, sizeof line2, "Cell packs   /   %d now   /   %d above reserve", q.packs, available);
        size_t len = strlen(line2);
        if (q.digging)
            snprintf(line2 + len, sizeof line2 - len, "   /   +%d later to clear %d striped %s",
                     q.dig_packs, q.digging, q.digging == 1 ? "site" : "sites");
        else if (!a->in.shift)
            snprintf(line2 + len, sizeof line2 - len, "   /   Add Shift to dig");
    }
    caption(a, u, v, line1, q.error ? RED : CYAN, line2,
            q.packs + q.dig_packs > available ? GOLD : q.digging ? LILAC : WHITE);
}
static void preview_stamp(App *a) {
    Canvas *c = &a->screen;
    Layout *l = &a->editor->clip;
    Game *g = a->g;
    int z = a->cam.zoom;
    Point p = origin(a, l);
    int locked=program_lock(g,l);
    if (locked) {
        char msg[144];
        snprintf(msg,sizeof msg,"Research %s before placing this program",techs[locked].name);
        badge(a,a->in.mx+15,a->in.my+18,msg,GOLD);
        return;
    }
    int n = l->n, m = g->s.p.sandbox ? l->m : 0;
    if (!n && !m) {
        badge(a, a->in.mx + 15, a->in.my + 18, "Click to choose a blueprint", GOLD);
        return;
    }
    int w = (a->dir & 1 ? l->h : l->w) * z, h = (a->dir & 1 ? l->w : l->h) * z;
    int u = sx(a, p.x), v = sy(a, p.y);
    border(c, u - 1, v - 1, w + 2, h + 2, CYAN);
    if (n && !a->grid && a->overlay != BLOCKS) {
        for (int i = mod(-a->cam.left, TILE) * z - a->cam.crop_x; i < c->w; i += TILE * z)
            shade(c, i, 0, 1, c->h, BLUE, 44);
        for (int j = mod(-a->cam.top, TILE) * z - a->cam.crop_y; j < c->h; j += TILE * z)
            shade(c, 0, j, c->w, 1, BLUE, 44);
    }
    if (a->in.ctrl && !g->s.p.sandbox) {
        preview_remote(a, l, p, u, v < 200 ? v + h + 5 : v - 54);
        return;
    }
    int step = 1 + m / 120000;
    for (int i = 0; i < m; i += step) {
        Grain q = l->grain[i];
        Point at = rotate(l, a->dir, p, q.x, q.y, 1);
        int x = sx(a, at.x), y = sy(a, at.y);
        if (x < 0 || y < 0 || x >= c->w || y >= c->h) continue;
        shade(c, x, y, z, z, matter(&g->w, at.x, at.y) == M_FRAME ? RED : mat[q.v.id].color, 147);
    }
    int stock[ITEM_COUNT];
    memcpy(stock, g->s.p.amount, sizeof stock);
    int blocked = 0, plans = 0, digging = 0, room = site_room(g, n);
    int distant = 0;
    bool dig = dig_stamp(a);
    Budget budget = budget_for(a, l, p, a->dir, dig);
    for (int i = 0; i < n; i++) {
        Site q = l->site[i];
        Point at = rotate(l, a->dir, p, q.x, q.y, TILE);
        Color ink = room ? status_color(constraint(a, q.kind, at.x, at.y)) : RED;
        if (room && dig && ink == RED && near_tile(a, at.x, at.y) && !can_excavate(g, q.kind, at.x, at.y)) {
            ink = LILAC;
            digging++;
        }
        if (!g->s.p.sandbox && ink == GREEN) {
            const Stack *cost = machines[q.kind].cost;
            for (int j = 0; j < 3; j++)
                if (stock[cost[j].id] < cost[j].n) ink = GOLD;
            if (ink == GREEN)
                for (int j = 0; j < 3; j++)
                    stock[cost[j].id] -= cost[j].n;
        }
        if (ink == RED) {
            blocked++;
            if (!near_tile(a, at.x, at.y)) distant++;
        } else room--;
        if (ink == GOLD || ink == LILAC) plans++;
        int level = ink == RED ? 0 : fit_levels(g, &budget, q, ink == GREEN, NULL);
        if (ink == GREEN && level < q.level) ink = GOLD;
        tile_preview(a, q.kind, (q.dir + a->dir) & 3, level, at.x, at.y, ink, n <= 1000);
    }
    char buf[160];
    if (n)
        snprintf(buf, sizeof buf, "%d ready  /  %d planned  /  %d blocked  /  R rotate",
                 n - plans - blocked, plans, blocked);
    else
        snprintf(buf, sizeof buf, "%d cells   /   R rotate", m);
    if (l->loads)
        snprintf(buf + strlen(buf), sizeof buf - strlen(buf), "  /  %s",
                 g->s.p.sandbox ? "With contents" : "Starts empty");
    if (budget.queued)
        snprintf(buf + strlen(buf), sizeof buf - strlen(buf), "  /  Upgrades queued for %d", budget.queued);
    char power[80];
    power_text(power, sizeof power, budget);
    if (*power) snprintf(buf + strlen(buf), sizeof buf - strlen(buf), "  /  %s", power);
    Color ink = blocked ? RED : plans || budget.queued ? GOLD : CYAN;
    if (g->s.p.sandbox || (!dig && !blocked)) {
        badge(a, max_i(4, u), v < 34 ? v + h + 5 : v - 32, buf, ink);
        return;
    }
    char detail[144];
    Color accent = LILAC;
    if (distant && !l->m && supply_unlocked(g)) {
        snprintf(detail, sizeof detail, "%d out of reach   /   Hold Ctrl to preview a paid order from a powered depot",
                 distant);
        accent = CYAN;
    } else if (dig && digging) {
        int batch = excavation_batch(g);
        int unpaid = max_i(0, g->excavations - g->s.p.excavation_credit);
        int extra = excavation_cost(g, digging);
        int total = (unpaid + batch - 1) / batch + extra;
        if (total > stock[P_BATTERY]) accent = GOLD;
        snprintf(detail, sizeof detail,
                 "Shift-click to dig %d striped %s   /   Cell packs for digging   +%d, %d total, %d available",
                 digging, digging == 1 ? "site" : "sites", extra, total, stock[P_BATTERY]);
    } else if (dig)
        snprintf(detail, sizeof detail, "No sites to dig. Click to place on clear ground only.");
    else if (unlocked(g, T_ROBOTICS))
        snprintf(detail, sizeof detail, "Hold Shift to preview digging costs. Click to skip blocked sites.");
    else
        snprintf(detail, sizeof detail, "Clear sites first. Research %s to dig with Shift-click.", techs[T_ROBOTICS].name);
    caption(a, u, v < 200 ? v + h + 5 : v - 54, buf, ink, detail, accent);
}
void preview_tool(App *a) {
    if (a->in.middle || a->ui_off || a->page != RUNNING || a->panel != CLOSED || !editor(a) || idle_pointer(a)) return;
    Game *g = a->g;
    Canvas *c = &a->screen;
    Pos x = a->wx, y = a->wy;
    if (llabs(x) > LIMIT - 4096 || llabs(y) > LIMIT - 4096) return;
    int z = a->cam.zoom, u = sx(a, x), v = sy(a, y), r = radius(a), size = z * TILE;
    bool drag = a->dragging && a->tool == a->editor->tool && llabs(x - a->drag_x) <= SPAN &&
                llabs(y - a->drag_y) <= SPAN;
    int x0 = drag ? sx(a, a->drag_x) : u, y0 = drag ? sy(a, a->drag_y) : v;
    int left = min_i(x0, u), top = min_i(y0, v), w = abs(x0 - u) + z, h = abs(y0 - v) + z;
    char buf[144];
    if (a->tool == PASTE) {
        if (a->kit.id) place_example(a,false);
        else preview_stamp(a);
        return;
    }
    if (a->tool == SELECT) {
        shade(c, left, top, w, h, CYAN, 44);
        border(c, left, top, w, h, CYAN);
        if (drag)
            snprintf(buf, sizeof buf, "%d x %d   /   %s", w / z, h / z,
                     g->s.p.sandbox && !a->in.shift ? "Machines + matter" : "Machines only");
        else
            snprintf(buf, sizeof buf, "Drag to copy%s",
                     g->s.p.sandbox ? "   /   Shift for machines only" : " machines");
        if (g->s.p.sandbox)
            snprintf(buf + strlen(buf), sizeof buf - strlen(buf), "   /   %s",
                     copying_contents(a) ? "With contents" : "Alt / Option for contents");
        badge(a, left + 6, top + 10, buf, CYAN);
        return;
    }
    Building *b = building_at(g, x, y);
    if (a->tool == BUILD || a->tool == REMOVE) {
        x = snap(x);
        y = snap(y);
        bool del = a->tool == REMOVE || (a->tool == BUILD && a->in.right);
        const char *why = del ? (!near_tile(a, x, y) ? "Out of reach"
                                 : !b                ? "Select a machine"
                                                     : NULL)
                              : constraint(a, a->kind, x, y);
        Color ink = del ? (b ? RED : MUTED) : status_color(why);
        tile_preview(a, a->kind, a->dir, 0, x, y, ink, !del && !b);
        if (why)
            snprintf(buf, sizeof buf, "%s", why);
        else if (del && b && excavating(b))
            snprintf(buf, sizeof buf, "Cancel excavation   /   Spent cell packs are not refunded");
        else if (del && b)
            snprintf(buf, sizeof buf, "Remove %s", machines[b->kind].name);
        else
            snprintf(buf, sizeof buf, "%s   /   R rotate", machines[a->kind].name);
        if (!drag) badge(a, sx(a, x), sy(a, y) + size + 6, buf, ink);
        return;
    }
    if (b && (a->tool == SCAN || (a->tool == DRILL && !drag))) {
        tile_preview(a, 0, 0, 0, b->x, b->y, CYAN, false);
        snprintf(buf, sizeof buf, "%s   /   %s", machines[b->kind].name,
                 excavating(b) ? "Queued to dig   /   Dismantle to cancel" : b->ghost ? "Planned" : "Inspect");
        badge(a, sx(a, b->x), sy(a, b->y) + size + 6, buf, CYAN);
        return;
    }
    Id id = matter(&g->w, x, y);
    bool near = check_range(a, x, y);
    if (a->tool == SCAN) {
        bool ok = near || unlocked(g, T_SONAR);
        border(c, u - 2, v - 2, z + 4, z + 4, ok ? CYAN : RED);
        if (ok)
            snprintf(buf, sizeof buf, "%s   /   %d C   /   %s", name_of(id), read_cell(&g->w, x, y).t,
                     states[mat[id].state]);
        else
            snprintf(buf, sizeof buf, "Out of scanner range");
        badge(a, u + 14, v + 14, buf, ok ? CYAN : RED);
        return;
    }
    if(shaft_aim(a)){
        Pos bx=(Pos)floor(g->s.bot.x),by=(Pos)floor(g->s.bot.y);
        int px=sx(a,bx),py=sy(a,by),width=(2*r+1)*z;
        if(r==3){
            border(c,px-r*z-1,py-1,width+2,4*z+2,UI_DARK);
            border(c,px-r*z,py,width,4*z,CYAN);
        }else{
            int rad=r*z+z/2;
            ring(c,px+z/2,py+(r/2)*z+z/2,rad+1,UI_DARK);
            ring(c,px+z/2,py+(r/2)*z+z/2,rad,CYAN);
        }
        badge(a,px+r*z+9,py+6,"Shaft",CYAN);
        return;
    }
    bool erase = a->tool == DRILL ? !a->in.right : a->in.right;
    int shape = g->s.p.sandbox ? (drag ? a->editor->shape : a->shape) : ROUND;
    int mat_id = bound(a->material, 0, MAT_COUNT - 1);
    bool hard = !g->s.p.sandbox && erase && id && !diggable(id, rank_of(g));
    bool empty = !g->s.p.sandbox && !erase && !inventory(g, mat_id);
    bool drill = a->tool == DRILL && !g->s.p.sandbox && erase;
    // Keep an idle pointer quiet over empty sky, particularly near the HUD.
    if (drill && !near && !id && !drag) return;
    Color ink = !near && drill ? GOLD
                : !near || hard || empty ? RED
                : erase                ? (a->tool == DRILL ? WHITE : RED)
                : a->tool == HEAT      ? GOLD
                : a->tool == CHILL     ? BLUE
                : a->tool == WIND      ? CYAN
                                       : mix(mat[mat_id].color, WHITE, 115);
    if (shape == FILL_RECT || shape == OUTLINE) {
        border(c, left, top, w, h, ink);
        if (shape == FILL_RECT)
            shade(c, left, top, w, h, ink, 60);
        else {
            int t = min_i(min_i(w, h) / 2, (r + 1) * z);
            shade(c, left, top, w, t, ink, 90);
            shade(c, left, top + h - t, w, t, ink, 90);
            shade(c, left, top + t, t, h - 2 * t, ink, 90);
            shade(c, left + w - t, top + t, t, h - 2 * t, ink, 90);
        }
        if (drag) {
            snprintf(buf, sizeof buf, "%d x %d", w / z, h / z);
            badge(a, u + 10, v + 10, buf, ink);
        }
    } else if (shape == FLOOD) {
        border(c, u - 2, v - 2, z + 4, z + 4, ink);
        badge(a, u + 10, v + 10, "Fill connected cells in view", ink);
    } else {
        int rad = r * z + z / 2;
        // The drill covers several cells. Its reticle can follow the mouse
        // exactly as the terrain scrolls. Pixel brushes stay cell-aligned.
        u = drill && r ? a->in.mx : u + z / 2;
        v = drill && r ? a->in.my : v + z / 2;
        if (shape == SEGMENT && drag) {
            x0 += z / 2;
            y0 += z / 2;
            ring(c, x0, y0, rad, ink);
            double length = hypot(u - x0, v - y0);
            if (length > 0) {
                int i = (int)round(rad * (v - y0) / length), j = (int)round(rad * (x0 - u) / length);
                line(c, x0 + i, y0 + j, u + i, v + j, ink);
                line(c, x0 - i, y0 - j, u - i, v - j, ink);
            }
        }
        ring(c, u, v, rad + 1, UI_DARK);
        ring(c, u, v, rad, ink);
        if (a->tool == WIND) arrow(c, u - rad, v - rad, 2 * rad, a->dir & 3, ink, false);
        if (a->tool == PAINT && !erase && circuit_modes(mat_id)) {
            int face = circuit_facing(brush_sample(a));
            if (face >= 0) {
                int len = rad + 13;
                arrow(c, u + dx[face]*len - 8, v + dy[face]*len - 8, 16, face, ink, false);
            }
        }
        if (!drag && !near && drill) {
            double dx = x - g->s.bot.x, dy = y - g->s.bot.y + 8;
            if (fabs(dx) >= fabs(dy))
                snprintf(buf, sizeof buf, "Move %s  /  %s", dx < 0 ? "left" : "right",
                         binding(a, dx < 0 ? "Move left" : "Move right"));
            else if (dy < 0) snprintf(buf, sizeof buf, "Fly up  /  %s", binding(a, "Jetpack"));
            else snprintf(buf, sizeof buf, "Drill underfoot  /  %s", binding(a, "Descend"));
            badge(a, u + rad + 7, v + 8, a->cam.detached ? "Esc to return to robot" : buf, GOLD);
        } else if (!drag && (!near || hard || empty))
            badge(a, u + rad + 6, v + 8, !near ? "Out of reach" : hard ? "Harder drill needed" : "No stock", RED);
    }
}

// Library IDs: zero is the current clipboard, then examples, then disk slots.
static int slot_of(int id) {
    return id - EXAMPLES - 1;
}
static Layout *view_plan(App *a) {
    Editor *e = a->editor;
    if (!e->choice) return &e->clip;
    if (e->shown_id != e->choice) {
        drop(&e->shown);
        e->shown_id = e->choice;
        int i = slot_of(e->choice);
        if (!(i < 0 ? example(&e->shown, e->choice - 1) : read_plan(a, i, &e->shown))) drop(&e->shown);
    }
    return &e->shown;
}
static void choose_plan(App *a, int id) {
    Editor *e = a->editor;
    e->choice = id;
    e->parts_offset = 0;
    a->editing = false;
    a->modal = 0;
    a->search[0] = 0;
}
void factory_blueprint(App *a, int plan) {
    if (plan < 0 || plan >= FACTORY_COUNT || !editor(a)) return;
    open_panel(a, SCHEMATICS);
    choose_plan(a, FACTORIES + 1 + plan);
}
void process_blueprint(App *a,int plan) {
    if (plan<0||plan>=PROCESS_COUNT||!editor(a))return;
    open_panel(a,SCHEMATICS);
    choose_plan(a,PROCESS_PLANS+1+plan);
    // Process designs are the last scrollable rows in the library.
    a->editor->offset=CUSTOM+EXAMPLES;
}
static int example_tech(int id) {
    if(id>=PROCESS_PLANS&&id<FACTORIES){
        const ProcessLab *p=&processes[id-PROCESS_PLANS];
        int t=T_FREE;
        for(int i=0;i<p->count;i++){
            const ProcessSite *site=&p->sites[i];
            int recipe=process_recipe(site);
            t=max_i(t,machines[site->kind].tech);
            if(recipe>=0)t=max_i(t,recipes[recipe].tech);
        }
        return t;
    }
    return machines[description(id).icon].tech;
}
static bool copy_to_clipboard(App *a, Layout *l) {
    Editor *e = a->editor;
    if (l == &e->clip) return true;
    Layout copy = *l;
    copy.site = l->n ? malloc(sizeof(Site) * l->n) : NULL;
    copy.sites = l->n;
    copy.grain = l->m ? malloc(sizeof(Grain) * l->m) : NULL;
    copy.grains = l->m;
    copy.load = l->loads ? malloc(sizeof(Load) * l->loads) : NULL;
    copy.capacity = l->loads;
    if ((l->n && !copy.site) || (l->m && !copy.grain) || (l->loads && !copy.load)) {
        drop(&copy);
        return false;
    }
    if (l->n) memcpy(copy.site, l->site, sizeof(Site) * l->n);
    if (l->m) memcpy(copy.grain, l->grain, sizeof(Grain) * l->m);
    if (l->loads) memcpy(copy.load, l->load, sizeof(Load) * l->loads);
    drop(&e->clip);
    e->clip = copy;
    return true;
}
static void library_list(App *a, Rect r) {
    Editor *e = a->editor;
    Canvas *c = &a->screen;
    if (!e->listed) {
        for (int i = 0; i < CUSTOM; i++)
            read_plan(a, i, NULL);
        e->listed = true;
    }
    int ids[1 + CUSTOM + EXAMPLES], n = 0;
    if (e->clip.n || e->clip.m) ids[n++] = 0;
    for (int i = 0; i < CUSTOM; i++)
        if (e->saved[i].name[0]) ids[n++] = EXAMPLES + 1 + i;
    static const int order[] = {CRUSHING, STEAM_BORE, LOADER, GLASSWORKS, STEAM_PLANT,
                                SOLAR_FARM, WIRE_LINE, BULK_WASH, OUTPOST, MINE};
    for (int i = 0; i < COUNT(order); i++)
        ids[n++] = order[i] + 1;
    for (int j=0;j<PROCESS_COUNT;j++)ids[n++]=PROCESS_PLANS+1+j;
    if (e->choice == 0 && ids[0] != 0) choose_plan(a, ids[0]);
    // Keep the two order presets in view even with all 48 save slots full.
    r.h -= FACTORY_COUNT * 55;
    int visible = bound(r.h / 55, 1, n);
    scroll_bar(a, r, n, visible, &e->offset);
    for (int j = 0; j < visible + FACTORY_COUNT; j++) {
        bool pinned = j >= visible;
        int id = pinned ? FACTORIES + 1 + j - visible : ids[j + e->offset], slot = slot_of(id);
        bool builtin = id > 0 && slot < 0;
        int top = pinned ? r.h + (j - visible) * 55 : j * 55;
        Rect row = {r.x, r.y + top, r.w - 10, 51};
        Color ink = id == 0 ? CYAN : pinned ? GREEN : builtin ? BLUE : GOLD;
        bool active = id == e->choice, on = over(a, row);
        panel_box(c, row, active ? mix(UI_DARK, ink, 44) : on ? UI_HOVER : UI_SHEET, active ? ink : UI_EDGE);
        int x = row.x + 10, y = row.y;
        if (builtin)
            machine_art(c, description(id - 1).icon, x, y + 10, 32, 0, 0, 0, false, 0);
        else
            tool_icon(c, id ? PASTE : SELECT, x, y + 10, 31, ink);
        const char *name = id == 0 ? "Clipboard" : builtin ? description(id - 1).name : e->saved[slot].name;
        bool loaded = id == 0 ? e->clip.loads != 0 : !builtin && !memcmp(e->saved[slot].magic, "TTSCH02", 8);
        fit(c, x + 42, y + 4, row.w - 62, BOLD, 19, active ? ink : WHITE, name);
        fit(c, x + 42, y + 27, row.w - 62, REG, 16, active ? WHITE : MUTED,
             loaded    ? (a->g->s.p.sandbox ? "With contents" : "Starts empty")
             : id == 0 ? "Latest selection"
             : pinned  ? (j - visible == PACK_REFINERY ? "Factory   /   8 sites" : "Factory   /   67 sites")
             : builtin ? techs[example_tech(id - 1)].name
                       : "Saved design");
        if (click(a, row)) choose_plan(a, id);
    }
}
static void miniature(App *a, Layout *l, Rect r) {
    Canvas *c = &a->screen;
    panel_box(c, r, UI_DARK, UI_EDGE);
    if (!l->w || !l->h) {
        center(c, r, REG, 18, RED, "Cannot read this design");
        return;
    }
    double scale = fmin((r.w - 42.) / l->w, (r.h - 42.) / l->h);
    scale = fmin(5., scale);
    int w = (int)round(l->w * scale), h = (int)round(l->h * scale);
    int x = r.x + (r.w - w) / 2, y = r.y + (r.h - h) / 2;
    int size = max_i(1, (int)round(scale * TILE));
    int step = max_i(12, size);
    for (int j = r.y + r.h / 2 % step; j < r.y + r.h - 1; j += step)
        for (int i = r.x + r.w / 2 % step; i < r.x + r.w - 1; i += step)
            px(c, i, j, 0x355264);
    border(c, x - 6, y - 6, w + 12, h + 12, 0x2b525e);
    for (int k = 0; k < 4; k++) {
        int i = k & 1 ? x + w + 5 : x - 6, j = k & 2 ? y + h + 5 : y - 6;
        line(c, i, j, i + (k & 1 ? -7 : 7), j, CYAN);
        line(c, i, j, i, j + (k & 2 ? -7 : 7), CYAN);
    }
    for (int i = 0; i < l->m; i++) {
        Grain q = l->grain[i];
        int u = x + (int)(q.x * scale), v = y + (int)(q.y * scale);
        box(c, u, v, max_i(1, x + (int)((q.x + 1) * scale) - u), max_i(1, y + (int)((q.y + 1) * scale) - v),
            mat[q.v.id].color);
    }
    for (int i = 0; i < l->n; i++) {
        Site q = l->site[i];
        Rect tile = {x + (int)round(q.x * scale), y + (int)round(q.y * scale), size, size};
        if (size < 6)
            box(c, tile.x, tile.y, size, size, q.kind == B_BELT ? BLUE : CYAN);
        else
            machine_art(c, q.kind, tile.x, tile.y, size, q.dir, q.level, 0, false, 0);
        if (site_lock(a->g,q) || !unlocked(a->g, machines[q.kind].tech)) border(c, tile.x, tile.y, size, size, RED);
        else if (q.level && rank_of(a->g) < 2 * q.level - 1) border(c, tile.x, tile.y, size, size, GOLD);
        if (over(a, tile)) {
            border(c, tile.x, tile.y, size, size, CYAN);
            const char *filter = q.filter ? name_of(q.filter) : "Any";
            tip(a, machines[q.kind].name, "Level %d    /    Filter  %s    /    %s", q.level, filter,
                machines[q.kind].help);
        }
    }
}
static void bill(App *a, Layout *l, Rect r) {
    Canvas *c = &a->screen;
    Editor *e = a->editor;
    const char *tabs[] = {"Machines", "Parts", "Stock"};
    int tabs_n = l->loads && a->g->s.p.sandbox ? 3 : 2;
    int t = tab_buttons(a, (Rect){r.x, r.y, r.w, 33}, tabs, tabs_n, e->parts_tab < tabs_n ? e->parts_tab : 0);
    if (t != e->parts_tab) {
        e->parts_tab = t;
        e->parts_offset = 0;
    }
    int counts[ITEM_COUNT] = {0}, ids[ITEM_COUNT], n = 0, plates = 0, tier = 0;
    if (t == 2) {
        for (uint32_t i = 0; i < l->loads; i++)
            counts[l->load[i].id] += l->load[i].n;
    } else {
        for (int i = 0; i < l->n; i++) {
            int k = l->site[i].kind, level = l->site[i].level;
            plates += level * (level + 1);
            tier = max_i(tier, 2 * level - 1);
            if (t)
                for (int j = 0; j < 3; j++) {
                    Stack s = machines[k].cost[j];
                    counts[s.id] += s.n;
                }
            else
                counts[k]++;
        }
        if (t) counts[P_PLATE] += plates;
    }
    for (int i = 1; i < (t ? ITEM_COUNT : B_COUNT); i++)
        if (counts[i]) ids[n++] = i;
    r.y += 41;
    r.h -= 41;
    if (plates) {
        char summary[96];
        bool locked = rank_of(a->g) < tier;
        bool shortfall = !a->g->s.p.sandbox && t && inventory(a->g, P_PLATE) < counts[P_PLATE];
        if (t)
            snprintf(summary, sizeof summary, "%d plates incl. %d for upgrades", counts[P_PLATE], plates);
        else
            snprintf(summary, sizeof summary, "Full upgrades need %s", ages[tier]);
        fit(c, r.x, r.y + 2, r.w, BOLD, 16, (t ? shortfall : locked) ? GOLD : CYAN, summary);
        r.y += 29;
        r.h -= 29;
    }
    int visible = max_i(1, r.h / 31);
    scroll_bar(a, r, n, visible, &e->parts_offset);
    if (!n) center(c, r, REG, 18, MUTED, "No machines");
    for (int j = 0; j < visible && j + e->parts_offset < n; j++) {
        int i = ids[j + e->parts_offset], y = r.y + j * 31;
        bool ok = t ? inventory(a->g, i) >= counts[i] || a->g->s.p.sandbox : unlocked(a->g, machines[i].tech);
        const char *name = t ? name_of(i) : machines[i].name;
        if (t)
            icon(c, i, r.x + 1, y + 1, 25);
        else
            machine_art(c, i, r.x + 1, y + 1, 25, 0, 0, 0, false, 0);
        char buf[24];
        snprintf(buf, sizeof buf, "%d", counts[i]);
        fit(c, r.x + 33, y + 4, r.w - 50 - width(BOLD, 17, buf), REG, 17, ok ? WHITE : GOLD, name);
        right_text(c, r.x + r.w - 11, y + 4, BOLD, 17, ok ? CYAN : GOLD, buf);
        if (over(a, (Rect){r.x, y, r.w, 30})) {
            if (t == 2)
                tip(a, name, "Each copy starts with %d", counts[i]);
            else if (t)
                tip(a, name, "Required %d    /    In pack %d", counts[i], inventory(a->g, i));
            else if (!ok)
                tip(a, name, "Research %s", techs[machines[i].tech].name);
            else
                tip(a, name, "%s", machines[i].help);
        }
    }
}
enum { SAVE_NEW = 1, RENAME, REPLACE, DELETE_PLAN, FAILED };
static void plan_actions(App *a, Layout *l, Rect r) {
    Editor *e = a->editor;
    Canvas *c = &a->screen;
    int slot = slot_of(e->choice), empty = -1;
    for (int i = 0; i < CUSTOM; i++)
        if (!e->saved[i].name[0]) {
            empty = i;
            break;
        }
    int x = r.x, y = r.y, right = r.x + r.w;
    if (a->modal) {
        int mode = a->modal;
        bool confirm = false;
        if (mode == SAVE_NEW || mode == RENAME) {
            Rect input = {x, y, r.w - 250, 40};
            if (click(a, input))
                a->editing = true;
            else if (a->in.lc)
                a->editing = false;
            a->search[NAME - 1] = 0;
            panel_box(c, input, UI_DARK, a->editing ? CYAN : UI_EDGE);
            char s[NAME + 4];
            snprintf(s, sizeof s, "%.*s%s", NAME - 1, a->search,
                     a->editing && ((int)(a->time * 2) % 2 == 0) ? "|" : "");
            fit(c, x + 11, y + 9, input.w - 22, REG, 19, WHITE, s);
            confirm = action(a, (Rect){right - 238, y, 115, 40}, "Save", GOLD, a->search[0]) ||
                      (key(a, SDL_SCANCODE_RETURN) && a->search[0]);
        } else {
            fit(c, x, y + 9, r.w - 255, BOLD, 19, mode == REPLACE ? GOLD : RED,
                mode == DELETE_PLAN ? "Delete this saved design?"
                : mode == REPLACE   ? "Replace with clipboard contents?"
                                    : "Could not update the library.");
            if (mode != FAILED)
                confirm = action(a, (Rect){right - 238, y, 115, 40}, mode == REPLACE ? "Replace" : "Delete",
                                 RED, true);
        }
        if (button(a, (Rect){right - 112, y, 112, 40}, mode == FAILED ? "Close" : "Cancel", WHITE, false))
            choose_plan(a, e->choice);
        if (!confirm) return;
        int target = mode == SAVE_NEW ? empty : slot;
        if (target < 0) {
            a->modal = FAILED;
            return;
        }
        if (mode == DELETE_PLAN) {
            char path[2100];
            path_for(a, target, path);
            if (remove(path)) {
                a->modal = FAILED;
                return;
            }
            e->saved[target] = (Header){0};
            choose_plan(a, 0);
            e->offset = 0;
        } else {
            Layout *src = mode == REPLACE ? &e->clip : l;
            if (!store_plan(a, src, target, mode == REPLACE ? e->saved[target].name : a->search)) {
                a->modal = FAILED;
                a->editing = false;
                return;
            }
            choose_plan(a, EXAMPLES + 1 + target);
            int pos = !!(e->clip.n || e->clip.m);
            for (int i = 0; i < target; i++)
                if (e->saved[i].name[0]) pos++;
            e->offset = max_i(0, pos - 2);
        }
        e->shown_id = 0;
        chime(a->g, SND_SAVE);
        return;
    }
    bool valid = l->n || l->m;
    if (slot < 0) {
        if (action(a, (Rect){x, y, 175, 40}, empty < 0 ? "Library full" : "Save as...", CYAN,
                   valid && empty >= 0)) {
            a->modal = SAVE_NEW;
            a->editing = true;
            a->search[0] = 0;
        }
    } else {
        if (action(a, (Rect){x, y, 104, 40}, "Rename", CYAN, valid)) {
            a->modal = RENAME;
            a->editing = true;
            snprintf(a->search, sizeof a->search, "%s", l->name);
        }
        if (action(a, (Rect){x + 114, y, 158, 40}, "Use clipboard", BLUE, e->clip.n || e->clip.m))
            a->modal = REPLACE;
        if (button(a, (Rect){x + 282, y, 91, 40}, "Delete", RED, false)) a->modal = DELETE_PLAN;
    }
    int plan = e->choice - 1 - FACTORIES;
    if (!a->g->s.p.sandbox && plan >= 0 && plan < FACTORY_COUNT &&
        button(a, (Rect){x + 186, y, 198, 40}, "Factory orders", GREEN, false)) {
        stock_contracts(a, plan);
        return;
    }
    int locked=program_lock(a->g,l);
    if (locked) {
        if (button(a,(Rect){right-205,y,205,40},"View research  >",GOLD,false))pick_tech(a,locked);
        return;
    }
    bool usable = l->n || (a->g->s.p.sandbox && l->m);
    if (action(a, (Rect){right - 205, y, 205, 40}, usable ? "Place blueprint" : "Unavailable", GOLD,
               usable)) {
        if (copy_to_clipboard(a, l))
            select_tool(a, PASTE, 0);
        else
            a->modal = FAILED;
    }
}
void schematic_panel(App *a, Rect area) {
    Editor *e = editor(a);
    if (!e) return;
    Canvas *c = &a->screen;
    int x = area.x, y = area.y, w = area.w, h = area.h, bottom = y + h;
    int list = bound(w / 4, 224, 270);
    bool campaign = !a->g->s.p.sandbox;
    library_list(a, (Rect){x, y, list, h - (campaign ? 55 : 98)});
    if (!campaign) {
        Rect toggle = {x, bottom - 84, list - 10, 36};
        if (button(a, toggle, e->copy_contents ? "Copy contents     ON" : "Copy contents     OFF",
                   CYAN, e->copy_contents))
            e->copy_contents = !e->copy_contents;
        if (over(a, toggle))
            tip(a, "New copies", "Include machine stock and cargo. To do this once, hold Alt or Option while dragging.");
    }
    if (campaign && button(a, (Rect){x + list / 2, bottom - 40, list / 2 - 10, 40}, "U  Supplies", GOLD, false)) {
        open_panel(a, SUPPLIES);a->tab=1;
        return;
    }
    if (action(a, (Rect){x, bottom - 40, (campaign ? list / 2 : list) - 10, 40},
               campaign ? "Copy area" : "Copy area    Ctrl+C", CYAN, true)) {
        select_tool(a, SELECT, 0);
        return;
    }
    Layout *l = view_plan(a);
    x += list + 12;
    w -= list + 12;
    char info[120];
    if (e->choice > FACTORIES && e->choice <= EXAMPLES)
        snprintf(info, sizeof info, "%d x %d tiles    /    %d machines", l->w / TILE, l->h / TILE, l->n);
    else
        snprintf(info, sizeof info, "%d x %d    /    %d machines    /    %d cells", l->w, l->h, l->n, l->m);
    fit(c, x, y, w - width(REG, 17, info) - 18, BOLD, 26, WHITE, l->name);
    right_text(c, x + w, y + 6, REG, 17, MUTED, info);
    int parts = bound(w / 3, 216, 255);
    int extra = campaign ? 24 : 0;
    miniature(a, l, (Rect){x, y + 42, w - parts - 14, h - 190 - extra});
    bill(a, l, (Rect){x + w - parts, y + 42, parts, h - 190 - extra});
    const char *help;
    if (e->choice > 0 && e->choice <= EXAMPLES)
        help = description(e->choice - 1).help;
    else if (!campaign && l->loads)
        help = "Each copy starts with the saved stock and cargo. The Copy contents switch affects new selections only.";
    else if (!campaign)
        help = "Turn on Copy contents before selecting machines to include their stock and cargo. "
               "Hold Shift to leave out loose matter.";
    else if (l->loads)
        help = "Expedition builds machines only. Stock and cargo stay in the design for Sandbox and Laboratory. "
               "Parts and upgrades still cost materials.";
    else
        help = "Click to build on clear ground. Plans wait for parts and upgrade when plates "
               "are available. Undo cancels plans but cannot restore terrain or spent fuel.";
    wrap(c, x, bottom - 139 - extra, w, REG, 18, WHITE, help);
    char hint[144];
    int locked=program_lock(a->g,l);
    if (locked)
        snprintf(hint,sizeof hint,"This program requires %s. Select View research for details.",techs[locked].name);
    else if (a->g->s.p.sandbox)
        snprintf(hint, sizeof hint, "R rotates. Right-click to finish. %s",
                 l->loads ? "Stock shows what each copy contains." : l->n ? "Machines start empty." : "");
    else if (unlocked(a->g, T_ROBOTICS))
        snprintf(hint, sizeof hint, "Shift-click to dig, then build. One cell pack clears %d sites. Dismantle to cancel.",
                 excavation_batch(a->g));
    else
        snprintf(hint, sizeof hint, "Red needs research. Unlock %s to dig with Shift-click and cell packs.",
                 techs[T_ROBOTICS].name);
    fit(c, x, bottom - 79 - extra, w, BOLD, 17, CYAN, hint);
    if (campaign) {
        if (l->m)
            snprintf(hint, sizeof hint, "Remote orders require a blueprint with machines only.");
        else if (supply_unlocked(a->g))
            snprintf(hint, sizeof hint, "Ctrl/Cmd-click beyond reach   /   Powered depot within %d tiles   /   1 cell pack per %d machines",
                     FIELD_RADIUS, field_batch(a->g));
        else
            snprintf(hint, sizeof hint, "Research Remote construction and Automatic control to send plans from a powered depot.");
        fit(c, x, bottom - 79, w, BOLD, 17, GOLD, hint);
    }
    plan_actions(a, l, (Rect){x, bottom - 40, w, 40});
}
