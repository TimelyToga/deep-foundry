#include "game.h"
#include "relay.h"
#include "drones.h"
#include "crown.h"
#include "port.h"
#include "lift.h"
#include "dawn.h"
#include "helios.h"
#include "solar.h"

const int dx[4] = {1, 0, -1, 0}, dy[4] = {0, 1, 0, -1};
const char *status_name[] = {"Standby", "Running",   "Needs input", "Output full",   "No power",
                             "Paused",  "Room open", "Overheated",  "Wrong material"};

enum { INPUTS = STATION_INPUTS_END, WALL_RADIUS = 32, GRID_REACH = 6 };
typedef struct {
    int parent, grid, gate;
    bool held, blocked, ready;
} Node;

// Scratch data only. Work in progress, power reserves and cargo live on the
// building so a save at any tick (including a blocked transfer) is resumable.
typedef struct Factory {
    Node nodes[MAX_BUILDINGS];
    int64_t balance[MAX_BUILDINGS + 1];
    int supply[MAX_BUILDINGS + 1];
    int first[B_COUNT], next[MAX_RECIPES];
    bool accepts[B_COUNT][ITEM_COUNT];
    int recipes;
    bool tech[TECH_COUNT], sandbox;
} Factory;

void factory_free(Game *g) {
    free(g->factory);
    g->factory = NULL;
}
static int speed(const Building *b) {
    return 1 << bound(b->level, 0, 3);
}
static bool live(const Building *b) {
    return b && b->kind && !b->ghost && !b->disabled;
}
static Node *node(Game *g, const Building *b) {
    return &g->factory->nodes[b - g->s.buildings];
}
static bool active(Game *g, Building *b) {
    return live(b) && !node(g, b)->blocked;
}
static Building *adjacent(Game *g, Building *b, int d) {
    return building_at(g, b->x + TILE * dx[d], b->y + TILE * dy[d]);
}
// Coordinates start on the outside edge even on the two negative axes.
static Point face(Building *b, int d, int lane, int depth) {
    int edge = (d < 2 ? TILE + depth : -1 - depth);
    return (Point){b->x + (dx[d] ? edge : lane), b->y + (dy[d] ? edge : lane)};
}
static int sat_add(int a, int n) {
    return n > INT_MAX - a ? INT_MAX : a + n;
}
static bool item(Id id) {
    return id && id < ITEM_COUNT && id != M_FRAME;
}
static bool lane(int k) {
    return k == B_BELT || k == B_LIFT || k == B_SPLITTER || k == B_SORTER || k == B_PIPE;
}
static int count(const Stack *slots, int len, Id id) {
    int n = 0;
    for (int i = 0; i < len; i++)
        if (slots[i].id == id) n = sat_add(n, slots[i].n);
    return n;
}
static int add(Stack *slots, int len, Id id, int n) {
    int left = n;
    for (int pass = 0; pass < 2 && left; pass++)
        for (int i = 0; i < len && left; i++) {
            Stack *s = &slots[i];
            if ((pass ? s->id != 0 : s->id != id) || s->n >= BATCH) continue;
            int a = min_i(left, BATCH - s->n);
            s->id = id;
            s->n += a;
            left -= a;
        }
    return n - left;
}
static int take(Stack *slots, int len, Id id, int n) {
    int left = n;
    for (int i = len - 1; i >= 0 && left; i--) {
        Stack *s = &slots[i];
        if (s->id != id) continue;
        int a = min_i(left, s->n);
        s->n -= a;
        left -= a;
        if (!s->n) *s = (Stack){0};
    }
    return n - left;
}
int stock_count(const Building *b, Id id) {
    if (!b || !item(id)) return 0;
    return sat_add(count(b->slots, STOCK, id), count(&b->cargo, 1, id));
}
// Only the input slots feed a fixed recipe. An output of the same item
// must still be collected or routed back to the input side.
int station_shortfall(const Building *b, Id id) {
    if (!b || !item(id) || !processor(b->kind) || b->recipe < 0 || b->recipe >= recipe_count) return 0;
    const Recipe *q = recipes + b->recipe;
    return max_i(0, count(q->in, COUNT(q->in), id) - count(b->slots, INPUTS, id));
}
int stock_add(Building *b, Id id, int n) {
    if (!b || !item(id) || n <= 0) return 0;
    if (lane(b->kind)) return add(&b->cargo, 1, id, n);
    if (b->kind == B_DRILL) {
        if (id == M_STEAM) return add(b->slots + STOCK - 1, 1, id, n);
        return add(b->slots, STOCK - 1, id, n);
    }
    // Automatic machines have four separate dispatch bins. Ingredients cannot
    // displace a pending byproduct, or be stolen by the next belt.
    return add(b->slots, processor(b->kind) ? INPUTS : STOCK, id, n);
}
static bool in_station_range(Game *g,const Building *b) {
    return g->s.p.sandbox || unlocked(g,T_DRONES) ||
           hypot(b->x+8.0-g->s.bot.x,b->y+16.0-g->s.bot.y)<=reach(g);
}

bool station_ready(const Building *b) {
    if (!b || b->ghost || !processor(b->kind)) return false;
    for (int i=INPUTS;i<STOCK;i++) if (b->slots[i].n) return true;
    return false;
}

// Never pull from the input side, even if an input and an output have
// the same material. Leave overflow in place for collection or a belt.
const char *station_collect(Game *g,Building *b,int *units) {
    if (units) *units=0;
    if (!g || !station_ready(b) || building_at(g,b->x,b->y)!=b) return "No finished products.";
    if (!in_station_range(g,b)) return "Move closer to collect output.";
    int moved=0;
    for (int i=INPUTS;i<STOCK;i++) {
        Stack *s=b->slots+i;
        if (!s->n) continue;
        int before=inventory(g,s->id);
        gain(g,s->id,min_i(s->n,free_space(g,s->id)));
        int n=inventory(g,s->id)-before;
        moved+=n;
        s->n-=n;
        if (!s->n) *s=(Stack){0};
    }
    if (units) *units=moved;
    return station_ready(b) ? "Pack full. Some output remains here." : NULL;
}

// Fill the input side up to a target number of complete local batches.
// Stage all slot writes on a copy. A failed load never strands half a bill,
// spends materials or changes the recipe. Production runs in process().
const char *station_load(Game *g, Building *b, int batches, StationLoad *bill, bool commit) {
    StationLoad load = {0};
    if (!bill) bill = &load;
    *bill = (StationLoad){0};
    if (!g || !b || b->ghost || building_at(g,b->x,b->y) != b || !processor(b->kind) || b->recipe < 0 ||
        b->recipe >= recipe_count || recipes[b->recipe].machine != b->kind)
        return "Select a machine recipe.";
    if (batches < 1 || batches > BATCH) return "Invalid batch count.";
    const Recipe *r = &recipes[b->recipe];
    if (!unlocked(g, r->tech) || !unlocked(g, machines[b->kind].tech))
        return "Research this recipe first.";
    if (!in_station_range(g,b)) return "Move closer to load this machine.";
    if (reserved(g,b)) return "A paid order is running. Wait or cancel in Queue.";
    Building next = *b;
    bill->loaded = INT_MAX;
    for (int i = 0; i < COUNT(r->in); i++) {
        Id id = r->in[i].id;
        if (!id || count(r->in, i, id)) continue;
        int units = count(r->in, COUNT(r->in), id);
        int here = count(b->slots, INPUTS, id);
        bill->loaded = min_i(bill->loaded, here / units);
        int n = max_i(0, units * batches - here);
        if (!n) continue;
        bill->need[bill->count++] = (Stack){id,n};
        if (!g->s.p.sandbox && inventory(g,id) < n && !bill->missing) bill->missing = id;
    }
    if (!bill->count) return "Already loaded.";
    if (bill->missing) return "Missing ingredients.";
    for (int i = 0; i < bill->count; i++) {
        Stack s = bill->need[i];
        if (!station_accepts(g,b,s.id)) return "Check the input filter.";
        if (stock_add(&next,s.id,s.n) != s.n) return "Clear space in the inputs.";
    }
    Stack output[STOCK-INPUTS];
    memcpy(output,b->slots+INPUTS,sizeof output);
    // A manual load must be able to finish even without an output belt.
    int out=r->out.n*batches,by=r->by.n*batches;
    if (add(output,COUNT(output),r->out.id,out)!=out ||
        (by && add(output,COUNT(output),r->by.id,by)!=by))
        return batches>1 ? "Use fewer batches or collect output." : "Collect the output first.";
    if (commit) {
        if (!g->s.p.sandbox) pay(g,bill->need,bill->count,1);
        memcpy(b->slots,next.slots,INPUTS*sizeof(Stack));
    }
    return NULL;
}

// A normal click changes the local program. Shift-click also prepays
// one additional batch. A failed quick load preserves the previous setup.
const char *station_set(Game *g, Building *b, int recipe, bool load_one) {
    if (!g || !b || b->ghost || !processor(b->kind) || building_at(g,b->x,b->y)!=b ||
        recipe < STATION_DISPATCH || recipe >= recipe_count || (load_one && recipe < 0))
        return "Choose a production machine.";
    if (recipe >= 0 && (recipes[recipe].machine!=b->kind || !unlocked(g,recipes[recipe].tech)))
        return "Choose an unlocked recipe for this machine.";
    if (reserved(g,b)) return "A paid order is running. Wait or cancel in Queue.";
    if (!in_station_range(g,b)) return "Move closer to configure this machine.";
    if (b->recipe == STATION_DISPATCH && recipe >= 0)
        return "Select From inputs to leave Dispatch first.";
    if (recipe == STATION_DISPATCH) {
        if (!order_limit(g)) return "Research A moving line first.";
        if (b->filter) return "Clear the filter before linking Dispatch.";
        for (int i=0;i<STOCK;i++) if (b->slots[i].id) return "Take all before linking Dispatch.";
    }
    int old=b->recipe;
    bool switching = old!=recipe && !(recipe>=0 && b->counter==recipe+1);
    if (switching && b->progress && (load_one || !b->disabled))
        return "Finish the batch or pause before changing recipes.";
    b->recipe=recipe;
    if (load_one) {
        StationLoad bill;
        station_load(g,b,1,&bill,false);
        const char *why=station_load(g,b,bill.loaded+1,&bill,true);
        if (why) { b->recipe=old; return why; }
    }
    if (switching) b->progress=b->counter=b->energy=b->target=0;
    return NULL;
}

// The feasible range starts just above what the machine already holds.
int station_limit(Game *g, Building *b) {
    StationLoad plan;
    station_load(g,b,1,&plan,false);
    int lo = min_i(plan.loaded,BATCH), hi = BATCH;
    while (lo < hi) {
        int n = (lo + hi + 1) / 2;
        if (station_load(g,b,n,NULL,false)) hi = n-1;
        else lo = n;
    }
    return lo;
}

int stock_take(Building *b, Id id, int n) {
    if (!b || !item(id) || n <= 0) return 0;
    int done = take(&b->cargo, 1, id, n);
    return done + take(b->slots, STOCK, id, n - done);
}

static bool generator(int k) {
    return k == B_SOLAR || k == B_TURBINE || k == B_GENERATOR || k == B_GEO || k == B_REACTOR ||
           k == B_FUSION;
}
static bool hub(int k) {
    return generator(k) || k == B_BATTERY || k == B_POLE;
}
int watts_used(const Building *b) {
    if (!live(b) || hub(b->kind)) return 0;
    if (b->kind == B_DRILL) {
        Stack tank = b->slots[STOCK - 1];
        return b->level && !b->fuel && !(tank.id == M_STEAM && tank.n) ? 24 * speed(b) : 0;
    }
    return machines[b->kind].watts * speed(b);
}
int recipe_ticks(Game *g, Building *b, int ri) {
    if (ri < 0 || ri >= recipe_count) return 1;
    int scale = b ? speed(b)*(4+g->s.p.orbital[3]+4*ship_rank(g,FORGE)) : 4;
    return max_i(1, (4*recipes[ri].ticks + scale - 1) / scale);
}

// A flood begins at the centre of the controller's working face. Only the
// controller itself may substitute for a wall. First trace through *all*
// contents (including solid charges). If it leaks, repeat with any solid
// acting as a wall to distinguish a wrong lining from an open room.
enum { SIDE = 2 * WALL_RADIUS + 1 };
typedef struct {
    int8_t x, y;
} Offset;
static int chamber(Game *g, Building *b, Id wall, int *temp, int heat) {
    bool seen[SIDE][SIDE] = {{false}};
    Offset q[SIDE * SIDE];
    Point start = face(b, b->dir, 8, 0);
    int head = 0, len = 1, total = 0, n = 0;
    q[0] = (Offset){0, 0};
    seen[WALL_RADIUS][WALL_RADIUS] = true;
    while (head < len) {
        Offset o = q[head++];
        Pos x = start.x + o.x, y = start.y + o.y;
        Cell c = read_cell(&g->w, x, y);
        if (x >= b->x && x < b->x + TILE && y >= b->y && y < b->y + TILE) continue;
        if (wall ? c.id == wall : rigid(c.id)) continue;
        if (abs(o.x) == WALL_RADIUS || abs(o.y) == WALL_RADIUS || n >= 1024) return 0;
        total += c.t;
        n++;
        for (int d = 0; d < 4; d++) {
            int u = o.x + dx[d], v = o.y + dy[d];
            if (!seen[u + WALL_RADIUS][v + WALL_RADIUS]) {
                seen[u + WALL_RADIUS][v + WALL_RADIUS] = true;
                q[len++] = (Offset){(int8_t)u, (int8_t)v};
            }
        }
    }
    if (n < 4) return 0;
    if (temp) *temp = total / n;
    if (heat)
        for (int i = 0; i < len; i++) {
            Pos x = start.x + q[i].x, y = start.y + q[i].y;
            Cell c = read_cell(&g->w, x, y);
            if (c.id == wall || c.id == M_FRAME || !c.id || c.t >= heat) continue;
            c.t = heat;
            put(&g->w, x, y, c);
            sim_anchor(&g->w, x, y);
        }
    return n;
}
static int check_room(Game *g, Building *b, int *temp, bool fire) {
    if (temp) *temp = 0;
    if (!g || !b || b->kind < B_KILN_ROOM || b->kind > B_PLASMA_ROOM) return 0;
    Id wall = b->kind == B_KILN_ROOM ? M_BRICK : b->kind == B_BLAST_ROOM ? M_FIREBRICK : M_CERAMIC;
    int heat = b->kind == B_KILN_ROOM ? 1000 : b->kind == B_BLAST_ROOM ? 1950 : 4800;
    if (chamber(g, b, wall, temp, fire ? heat : 0)) return 1;
    return chamber(g, b, 0, temp, 0) ? -1 : 0;
}
int room_check(Game *g, Building *b, int *temp) {
    return check_room(g, b, temp, false);
}
// Both production paths call this once after consuming a batch. Heating
// during preparation would let a cancelled order fire a room for free.
void fire_room(Game *g, Building *b) {
    check_room(g, b, NULL, true);
}

static void catalog_index(Game *g) {
    Factory *f = g->factory;
    f->sandbox = g->s.p.sandbox;
    memcpy(f->tech, g->s.p.tech, sizeof f->tech);
    memset(f->first, 0, sizeof f->first);
    memset(f->accepts, 0, sizeof f->accepts);
    f->recipes = recipe_count;
    for (int i = recipe_count - 1; i >= 0; i--) {
        Recipe *r = &recipes[i];
        if (!unlocked(g, r->tech)) continue;
        f->next[i] = f->first[r->machine];
        f->first[r->machine] = i + 1;
        for (int j = 0; j < 4; j++)
            if (r->in[j].n) f->accepts[r->machine][r->in[j].id] = true;
    }
}
static bool eligible(Game *g, Building *b, int i) {
    return i >= 0 && i < recipe_count && recipes[i].machine == b->kind && unlocked(g, recipes[i].tech);
}
static bool supplied(Building *b, Recipe *r) {
    for (int j = 0; j < 4; j++) {
        Stack s = r->in[j];
        if (!s.n) continue;
        for (int k = 0; k < j; k++)
            if (r->in[k].id == s.id) s.n += r->in[k].n;
        if (count(b->slots, INPUTS, s.id) < s.n) return false;
    }
    return true;
}
static int choose(Game *g, Building *b) {
    if (b->recipe >= 0) return eligible(g, b, b->recipe) ? b->recipe : -1;
    if (b->counter && eligible(g, b, b->counter - 1) && supplied(b, &recipes[b->counter - 1]))
        return b->counter - 1;
    int j = 0;
    while (j < INPUTS && !b->slots[j].id) j++;
    if (j == INPUTS) return -1;
    Factory *f = g->factory;
    for (int link = f->first[b->kind]; link; link = f->next[link - 1]) {
        int i = link - 1;
        if (eligible(g, b, i) && supplied(b, &recipes[i])) return i;
    }
    return -1;
}
static void record_units(uint64_t *total, int units) {
    if (units <= 0) return;
    *total = UINT64_MAX - *total < (uint64_t)units ? UINT64_MAX : *total + units;
}
static void made(Game *g, Stack s) {
    if (!s.n) return;
    record_units(&g->s.p.made[s.id], s.n);
    record_units(&g->s.p.line_made[s.id], s.n);
    discover(g, s.id);
}
static void process(Game *g, Building *b) {
    bool room = b->kind >= B_KILN_ROOM;
    if (node(g, b)->held) return;
    if (b->recipe==STATION_DISPATCH) { b->status=IDLE; return; }
    int i = choose(g, b);
    if (i + 1 != b->counter) {
        b->counter = i + 1;
        b->progress = b->energy = 0;
    }
    b->target = i >= 0 ? recipe_ticks(g, b, i) : 0;
    if (room) {
        // An idle open shell is the expensive case. UI and queued work
        // always check the live enclosure, even between background checks.
        if (i < 0 && b->status == NEED_ROOM && (g->w.tick + (unsigned)(b - g->s.buildings)) % 15) return;
        int ok = room_check(g, b, NULL);
        if (ok != 1) {
            b->status = ok ? WRONG_MATERIAL : NEED_ROOM;
            return;
        }
    }
    if (i < 0 || !supplied(b, &recipes[i])) {
        b->status = NO_INPUT;
        return;
    }
    const Recipe *r = &recipes[i];
    Stack result[STOCK - INPUTS];
    memcpy(result, &b->slots[INPUTS], sizeof result);
    if (add(result, COUNT(result), r->out.id, r->out.n) != r->out.n ||
        (r->by.n && add(result, COUNT(result), r->by.id, r->by.n) != r->by.n)) {
        b->status = FULL;
        return;
    }
    b->status = WORKING;
    b->energy = b->energy % 100 + b->fraction;
    if (b->energy < 100) return;
    b->energy -= 100;
    if (b->progress < b->target) b->progress++;
    if (b->progress < b->target) return;
    for (int j = 0; j < 4; j++)
        if (r->in[j].n) take(b->slots, INPUTS, r->in[j].id, r->in[j].n);
    if (room) fire_room(g, b);
    memcpy(&b->slots[INPUTS], result, sizeof result);
    made(g, r->out);
    made(g, r->by);
    b->made += r->out.n;
    b->progress = 0;
    effect(g, b->x + 8, b->y + 5, 0, -.25f, 12, tint_of(r->out.id), 1);
}

// Only a supply, pole or bank extends reach. Connect sites with local grid
// probes on topology changes. Per-tick accounting never scans a network twice.
static int root(Node *a, int i) {
    while (i != a[i].parent) {
        a[i].parent = a[a[i].parent].parent;
        i = a[i].parent;
    }
    return i;
}
static bool electrical(Building *b) {
    return live(b) && (hub(b->kind) || machines[b->kind].watts || (b->kind == B_DRILL && b->level));
}
int drill_depth(Game *g, Building *b) {
    return 64 * speed(b) * (1 + g->s.p.orbital[1]) + 8 * link_count(g) + 128 * ship_rank(g,PROSPECTOR);
}
// A new building can seal a shaft behind the drill's cursor. Footprints
// cover whole tiles, so recheck the site index only when rebuilding grids.
static void check_shaft(Game *g, Building *b) {
    b->counter %= drill_depth(g, b);
    for (int depth = 0; depth < b->counter; depth += TILE) {
        Point p = face(b, b->dir, TILE / 2, depth);
        Building *site = building_at(g, p.x, p.y);
        if (site && !site->ghost) {
            b->counter = depth;
            break;
        }
    }
}
// Seven tiles per bucket. A hub can only link to its own bucket and
// its eight neighbours. Index hubs only, so empty land and passive
// conveyors do not turn into long lists of unsuccessful site lookups.
enum { GRID_BUCKETS = 32768, GRID_SPAN = (GRID_REACH + 1) * TILE };
static int grid_bucket(Pos x, Pos y) {
    return hash2(x, y, 121) & (GRID_BUCKETS - 1);
}
static void connect(Game *g) {
    Factory *f = g->factory;
    Node *a = f->nodes;
    int n = g->s.used;
    // The per-network supply map is unused until all the sets are joined.
    _Static_assert(GRID_BUCKETS <= MAX_BUILDINGS, "Grid scratch map is too small");
    int *heads = f->supply;
    memset(heads, 0, GRID_BUCKETS * sizeof(*heads));
    g->network_count = 0;
    for (int i = 0; i < n; i++) {
        a[i].parent = i;
        Building *b = &g->s.buildings[i];
        b->network = 0;
        if (b->kind == B_DRILL && b->counter) check_shaft(g, b);
        if (!live(b) || !hub(b->kind)) continue;
        int h = grid_bucket(div_floor(b->x, GRID_SPAN), div_floor(b->y, GRID_SPAN));
        a[i].grid = heads[h];
        heads[h] = i + 1;
    }
    for (int i = 0; i < n; i++) {
        Building *b = &g->s.buildings[i];
        if (!electrical(b)) continue;
        Pos bx = div_floor(b->x, GRID_SPAN), by = div_floor(b->y, GRID_SPAN);
        for (int y = -1; y <= 1; y++)
            for (int x = -1; x <= 1; x++) {
                int h = grid_bucket(bx + x, by + y);
                for (int link = heads[h]; link; link = a[link - 1].grid) {
                    int j = link - 1;
                    if (j == i) continue;
                    Building *p = &g->s.buildings[j];
                    if (llabs(p->x - b->x) > GRID_REACH * TILE || llabs(p->y - b->y) > GRID_REACH * TILE)
                        continue;
                    int l = root(a, i), r = root(a, j);
                    if (l != r) a[max_i(l, r)].parent = min_i(l, r);
                }
            }
    }
    for (int i = 0; i < n; i++) a[i].grid = 0;
    for (int i = 0; i < n; i++) {
        Building *b = &g->s.buildings[i];
        if (!electrical(b)) continue;
        int j = root(a, i);
        if (!a[j].grid) a[j].grid = ++g->network_count;
        b->network = a[j].grid;
        if (generator(b->kind) || b->kind == B_BATTERY) f->supply[b->network] = i;
    }
    g->power_dirty = false;
}
int burn_time(int k, Id id) {
    switch (k) {
    case B_TURBINE:
        return id == M_STEAM ? 8 : 0;
    case B_GEO:
        return id == M_WATER ? 300 : 0;
    case B_GENERATOR:
        if (id == M_LIGHT_OIL) return 300;
        if (id == M_OIL || id == M_METHANE || id == M_COAL_GAS || id == M_HYDROGEN) return 150;
        break;
    case B_REACTOR:
        return id == M_RADON || id == M_TA_DUST ? 900 : 0;
    case B_FUSION:
        return id == M_DEUTERIUM ? 1500 : 0;
    }
    return 0;
}
static int sunlight(Game *g, Building *b, int i, float light) {
    if (light <= 0 || b->y > 64) return 0;
    // Sample live roofs in rotation. Evicted pages keep their solar mask.
    if (!b->counter || (g->w.tick + (unsigned)i) % 15 == 0)
        b->counter = 1 + solar_clear(&g->w, b);
    return solar_output(b, light, b->counter - 1);
}
static int geothermal(Game *g, Building *b, int need) {
    int output = 0;
    for (int d = 0; d < 4 && output < need; d++)
        for (int depth = 0; depth < 4 && output < need; depth++)
            for (int j = 0; j < TILE && output < need; j++) {
                Point p = face(b, d, j, depth);
                Cell c = read_cell(&g->w, p.x, p.y);
                if (!c.id || c.id == M_FRAME || c.t < 120) continue;
                int dt = min_i(c.t - 119, (need - output + 31) / 32);
                c.t -= dt;
                put(&g->w, p.x, p.y, c);
                output += dt * 32;
            }
    return min_i(need, output);
}
static int generate_power(Game *g, Building *b, int need) {
    int k = b->kind;
    int rate = min_i(need, machines[k].watts * speed(b));
    // Refuel when this tick needs more than the unit still burning.
    // Even the shortest fuel lasts a full tick at maximum upgrade speed.
    if (b->fuel < rate)
        for (int i = 0; i < STOCK; i++) {
            Id id = b->slots[i].id;
            int ticks = burn_time(k, id);
            if (!ticks || (b->filter && b->filter != id)) continue;
            if (stock_take(b, id, 1))
                b->fuel += ticks * machines[k].watts * (installed(g,C_HEAT) && k!=B_GEO ? 2 : 1);
            break;
        }
    int n = min_i(rate, b->fuel);
    if (k == B_GEO && n) n = geothermal(g, b, n);
    b->fuel -= n;
    return n;
}
int bank_size(Building *b) {
    return machines[B_BATTERY].watts * (120 + 60 * b->level);
}
static int bank_rate(Building *b) {
    return machines[B_BATTERY].watts * speed(b);
}
static void power(Game *g) {
    Factory *f = g->factory;
    if (g->power_dirty) connect(g);
    memset(g->networks, 0, (g->network_count + 1) * sizeof(Network));
    memset(f->balance, 0, (g->network_count + 1) * sizeof(*f->balance));
    float light = solar_light(g);
    for (int i = 0; i < g->s.used; i++) {
        Building *b = &g->s.buildings[i];
        if (!active(g, b)) {
            b->fraction = 0;
            b->status = PAUSED;
            continue;
        }
        // An enabled passive station, such as a crate, may have no other
        // state transition after a switch releases it.
        if (b->status == PAUSED) b->status = IDLE;
        b->fraction = 100;
        if (!b->network) continue;
        Network *net = &g->networks[b->network];
        int w = watts_used(b);
        if (b->kind == B_DRILL && w && !unlocked(g, T_ELECTRIC)) {
            b->fraction = 0;
            b->status = NO_INPUT;
            continue;
        }
        if (b->kind == B_SOLAR) {
            int n = sunlight(g, b, i, light);
            net->generated += n;
            net->rated = sat_add(net->rated,n);
            b->status = n ? WORKING : NO_INPUT;
        } else if (b->kind == B_BATTERY) {
            net->capacity = sat_add(net->capacity, bank_size(b));
            f->balance[b->network] += min_i(bank_rate(b), max_i(0, bank_size(b) - b->energy));
        } else if (b->kind == B_POLE) b->status = WORKING;
        if (b->kind == B_DEPOT) {
            net->links++;
            if (g->s.p.port.active) net->port += 256 * speed(b);
        }
        if (b->kind == B_ELEVATOR) net->lift += lift_capacity(b);
        net->demand += w;
    }
    g->lift_watts = g->charged_lift = 0;
    g->computer = g->study_rate = 0;
    if (g->placed[B_ELEVATOR]) for (int j = 1; j <= g->network_count; j++) {
        Network *net = &g->networks[j];
        if (!net->links) continue;
        g->lift_watts += net->lift;
        if (g->s.p.port.active) net->port += net->lift;
    }
    if (g->s.p.port.active) port_load(g);
    power_wings(g);
    if(g->s.p.crown_project)crown_power(g);
    if(g->s.p.dawn.active)dawn_power(g);
    if(g->s.p.helios.running)helios_power(g);
    // Dispatch fuel only against real loads and available charging room.
    for (int i = 0; i < g->s.used; i++) {
        Building *b = &g->s.buildings[i];
        if (!b->network || !generator(b->kind) || b->kind == B_SOLAR || !active(g, b)) continue;
        Network *net = &g->networks[b->network];
        // Estimate sustained capacity at the current sunlight, assuming
        // enough generator fuel, before extra mining crews are assigned.
        net->rated = sat_add(net->rated,machines[b->kind].watts*speed(b));
        int64_t want = net->demand - net->generated + f->balance[b->network];
        int n = want > 0 ? generate_power(g, b, (int)want) : 0;
        net->generated += n;
        b->status = n ? WORKING : want > 0 ? NO_INPUT : IDLE;
    }
    for (int j = 1; j <= g->network_count; j++)
        f->balance[j] = g->networks[j].generated - g->networks[j].demand;
    for (int i = 0; i < g->s.used; i++) {
        Building *b = &g->s.buildings[i];
        if (!b->network || b->kind != B_BATTERY || !active(g, b)) continue;
        Network *net = &g->networks[b->network];
        int rate = bank_rate(b);
        int n = bound((int)f->balance[b->network], -min_i(rate, b->energy),
                      min_i(rate, max_i(0, bank_size(b) - b->energy)));
        b->energy += n;
        f->balance[b->network] -= n;
        net->battery = sat_add(net->battery, b->energy);
        b->status = n ? WORKING : IDLE;
    }
    for (int j = 1; j <= g->network_count; j++) {
        Network *net = &g->networks[j];
        int64_t available = net->demand + f->balance[j];
        // A live grid may deliver a rounded 0% pulse between work ticks.
        net->energized = available > 0;
        net->deficit = f->balance[j] < 0 ? (int)-f->balance[j] : 0;
        if (available >= net->demand) net->percent = 100;
        else if (available > 0) {
            // One supply holds the grid's unused hundredths of a watt-tick.
            // Keep it in the save with that building. All loads receive the
            // same share, including grids below one percent of rated power.
            Building *supply = &g->s.buildings[f->supply[j]];
            int64_t budget = 100 * available + supply->progress;
            net->percent = min_i(100, (int)(budget / net->demand));
            supply->progress = (int)(budget - (int64_t)net->percent * net->demand);
        }
    }
    for (int i = 0; i < g->s.used; i++) {
        Building *b = &g->s.buildings[i];
        if (!b->network || !b->fraction || !watts_used(b)) continue;
        b->fraction = g->networks[b->network].percent;
        if (!b->fraction) b->status = NO_POWER;
    }
}

// Belts have an in-flight packet and one waiting place. A tick spends credit
// only on the old packet. Even a long chain built in order cannot move cargo
// through multiple lifts in one tick.
static int packet(Game *g,Building *b) {
    int k = b->kind;
    int n = k == B_LIFT || k == B_PIPE ? 16 : k == B_ARM || k == B_SUPPLY ? 8 : 4;
    return n * speed(b) * (installed(g,C_FREIGHT) ? 4 : 1);
}
bool station_accepts(Game *g, Building *b, Id id) {
    if (!g || !b || b->ghost) return false;
    int k = b->kind;
    if (!item(id)) return false;
    if (k != B_SORTER && k != B_DRILL && b->filter && id != b->filter) return false;
    if (k == B_PIPE) return id < MAT_COUNT && fluid(id);
    if (k == B_OUTLET) return id < MAT_COUNT;
    if (k == B_DRILL) return id == M_STEAM;
    if (generator(k)) return burn_time(k, id) > 0;
    if (processor(k)) {
        if (b->recipe == STATION_DISPATCH) return false;
        Factory *f = g->factory;
        // A study can finish after this tick's factory pass. A pinned
        // recipe must be usable immediately, even if the player pauses.
        if (b->recipe >= 0) {
            if (!eligible(g, b, b->recipe)) return false;
            for (int i = 0; i < 4; i++)
                if (recipes[b->recipe].in[i].id == id) return true;
            return false;
        }
        if (f && f->recipes == recipe_count && f->sandbox == g->s.p.sandbox &&
            !memcmp(f->tech, g->s.p.tech, sizeof f->tech)) return f->accepts[k][id];
        for (int i = 0; i < recipe_count; i++)
            if (eligible(g, b, i))
                for (int j = 0; j < 4; j++)
                    if (recipes[i].in[j].id == id) return true;
        return false;
    }
    return lane(k) || k == B_CRATE || k == B_DEPOT || k == B_WARP || k == B_ARM;
}
static int receive(Game *g, Building *dst, Id id, int n) {
    if (!active(g, dst) || !station_accepts(g, dst, id)) return 0;
    if (lane(dst->kind)) {
        Stack *q = !dst->cargo.id ? &dst->cargo : &dst->slots[0];
        if (q->id) return 0;
        return add(q, 1, id, min_i(n, packet(g, dst)));
    }
    // Long-running generators only need two fuel units in reserve. Cap all
    // accepted fuel types together so the first site cannot drain the fleet.
    // Manual loading still accepts a bulk shipment before a long voyage.
    if (dst->kind == B_FUSION || dst->kind == B_REACTOR) {
        int waiting = 0;
        for (int i = 0; i < STOCK; i++)
            if (burn_time(dst->kind, dst->slots[i].id)) waiting += dst->slots[i].n;
        n = min_i(n, max_i(0, 2 - waiting));
    }
    // Reserve separate input bins for the other ingredients. This is a
    // routing limit. Quick-loading from the inspector still uses stock_add.
    if (processor(dst->kind) || dst->kind == B_DRILL)
        n = min_i(n, max_i(0, BATCH - count(dst->slots, processor(dst->kind) ? INPUTS : STOCK, id)));
    return stock_add(dst, id, n);
}
static int move_packet(Game *g, Stack *s, Building *dst, int limit) {
    if (!s->id || !s->n) return 0;
    int moved = receive(g, dst, s->id, min_i(s->n, limit));
    if (moved) take(s, 1, s->id, moved);
    return moved;
}
static bool source(int k) {
    return processor(k) || k == B_CRATE || k == B_PUMP || k == B_HOPPER || k == B_MAGNET || k == B_DRILL;
}
// Return -1 for a blocked output and 0 for no matching input.
static int transfer(Game *g, Building *src, Building *dst, Id filter, int limit) {
    if (!active(g, src) || src == dst) return 0;
    int first = processor(src->kind) ? INPUTS : 0;
    bool found = false;
    int end = src->kind == B_DRILL ? STOCK - 1 : STOCK;
    // Mixed crates rotate through their stacks. A four-input machine can
    // use one feeder and still leave room for a dedicated output belt.
    int offset = src->kind == B_CRATE ? src->counter % STOCK : 0;
    for (int j = first; j < end; j++) {
        int index = (j + offset) % STOCK;
        Stack *s = &src->slots[index];
        if (!s->id || (filter && filter != s->id)) continue;
        found = true;
        int n = move_packet(g, s, dst, limit);
        if (n) {
            if (src->kind == B_CRATE) src->counter = (index + 1) % STOCK;
            return n;
        }
    }
    return found ? -1 : 0;
}
static void flow_status(Building *b, int moved) {
    b->status = moved > 0 ? WORKING : moved < 0 ? FULL : NO_INPUT;
    if (moved > 0) b->made += moved;
}
static void belt_step(Game *g, Building *b) {
    if (!node(g, b)->ready) return;
    int d = b->dir, side = (d + 1) & 3;
    bool split = b->kind == B_SPLITTER;
    if ((split && b->counter) || (b->kind == B_SORTER && b->cargo.id == b->filter)) d = side;
    int n = move_packet(g, &b->cargo, adjacent(g, b, d), packet(g, b));
    if (!n && split) {
        d = d == side ? b->dir : side;
        n = move_packet(g, &b->cargo, adjacent(g, b, d), packet(g, b));
    }
    if (n) {
        if (b->kind == B_BELT) record_units(&g->s.p.conveyed, n);
        if (split) b->counter = d == b->dir;
        b->progress = 0;
        if (!b->cargo.id) {
            b->cargo = b->slots[0];
            b->slots[0] = (Stack){0};
        }
    }
    flow_status(b, n ? n : -1);
}
static void depot(Game *g, Building *b) {
    int left = 16 * speed(b) * (1 + ship_rank(g,CARRIER)), moved = 0;
    bool any = false;
    for (int i = 0; i < STOCK && left; i++) {
        Stack *s = &b->slots[i];
        if (!s->id) continue;
        any = true;
        int n = min_i(free_space(g, s->id), min_i(s->n, left));
        if (!n) continue;
        int before = inventory(g, s->id);
        gain(g, s->id, n);
        n = inventory(g, s->id) - before;
        take(s, 1, s->id, n);
        moved += n;
        left -= n;
    }
    record_units(&g->s.p.delivered, moved);
    flow_status(b, moved ? moved : any ? -1 : 0);
}
static void supply(Game *g, Building *b) {
    if (!item(b->filter)) {
        b->status = WRONG_MATERIAL;
        return;
    }
    int n = min_i(packet(g, b), automation_stock(g, b->filter));
    if (!n) {
        b->status = NO_INPUT;
        return;
    }
    n = receive(g, adjacent(g, b, b->dir), b->filter, n);
    g->s.p.amount[b->filter] -= n;
    flow_status(b, n ? n : -1);
}
static void dispatch(Game *g, Building *b) {
    bool warp = b->kind == B_WARP;
    Building *out = b;
    if (warp) {
        int link = node(g, b)->gate;
        if (!link) {
            b->status = NO_INPUT;
            return;
        }
        out = &g->s.buildings[link - 1];
        if (!out->fraction) {
            b->status = NO_POWER;
            return;
        }
    }
    Building *dst = adjacent(g, out, out->dir);
    int n = transfer(g, b, dst, b->filter, warp ? 32 * speed(b) : packet(g, b));
    if (!n && !warp) {
        Building *src = adjacent(g, b, b->dir ^ 2);
        if (src && source(src->kind)) n = transfer(g, src, dst, b->filter, packet(g, b));
        else if (active(g, src) && lane(src->kind) && (!b->filter || b->filter == src->cargo.id)) {
            n = move_packet(g, &src->cargo, dst, packet(g, b));
            if (!src->cargo.id) {
                src->progress = 0;
                node(g, src)->ready = false;
            }
        }
    }
    if (n > 0 && warp) {
        record_units(&g->s.p.folded, n);
        effect(g, out->x + 8, out->y + 8, 0, -.25f, 14, 0xbb98ff, 3);
    }
    flow_status(b, n);
}
static void outlet(Game *g, Building *b) {
    Building *behind = adjacent(g, b, b->dir ^ 2);
    if (behind && source(behind->kind)) transfer(g, behind, b, b->filter, packet(g, b));
    for (int i = 0; i < STOCK; i++) {
        Stack *s = &b->slots[i];
        if (!s->id || s->id >= MAT_COUNT || s->id == M_FRAME) continue;
        int n = 0;
        for (int j = 0; j < TILE && s->id && n < packet(g, b); j++) {
            Point p = face(b, b->dir, (j + 8) % TILE, 0);
            if (matter(&g->w, p.x, p.y)) continue;
            Cell drop = cell(s->id);
            put(&g->w, p.x, p.y, g->s.p.sandbox ? drop : deposited(drop));
            take(s, 1, s->id, 1);
            n++;
        }
        flow_status(b, n ? n : -1);
        return;
    }
    b->status = NO_INPUT;
}
static bool capture(Game *g, Building *b, Point p, Cell raw) {
    Id id = mined(raw.id);
    int done = b->kind == B_DRILL ? add(b->slots, STOCK - 1, id, 1) : stock_add(b, id, 1);
    if (done != 1) return false;
    put(&g->w, p.x, p.y, cell(M_AIR));
    b->made++;
    if (b->kind == B_DRILL) {
        record_units(&g->s.p.drilled, 1);
        if(p.y<=BELT_BOTTOM)crown_extract(g,p.x,p.y,raw);
    }
    g->s.p.harvested[id]++;
    discover(g, id);
    return true;
}
static void gather(Game *g, Building *b) {
    int k = b->kind, d = k == B_PUMP ? b->dir ^ 2 : k == B_HOPPER ? 3 : b->dir;
    int depth = k == B_MAGNET ? 16 : 1;
    int n = 0;
    b->status = NO_INPUT;
    for (int r = 0; r < depth && n < packet(g, b); r++)
        for (int j = 0; j < TILE && n < packet(g, b); j++) {
            Point p = face(b, d, (j + g->w.tick) % TILE, r);
            Cell cut = read_cell(&g->w, p.x, p.y);
            Id id = cut.id;
            if (!id || (b->filter && b->filter != id)) continue;
            if (k == B_PUMP ? !fluid(id) : k == B_HOPPER ? !loose(id) : !(loose(id) && has(id, MAGNETIC)))
                continue;
            if (!capture(g, b, p, cut)) {
                b->status = FULL;
                continue;
            }
            n++;
            b->status = WORKING;
        }
    if (k != B_MAGNET) {
        Building *to = adjacent(g, b, b->dir);
        if (to && transfer(g, b, to, b->filter, packet(g, b)) > 0) b->status = WORKING;
    }
}
static void drill(Game *g, Building *b) {
    Stack *tank = &b->slots[STOCK - 1];
    bool steam = b->fuel || (tank->id == M_STEAM && tank->n);
    if (!steam && (!b->level || !unlocked(g, T_ELECTRIC))) {
        b->status = NO_INPUT;
        return;
    }
    int width = 2 * speed(b), limit = drill_depth(g, b);
    if (b->signal != 1 + b->dir + 4 * b->level) {
        b->signal = 1 + b->dir + 4 * b->level;
        b->counter = 0;
    }
    b->status = NO_INPUT;
    // Remember the active row. Don't scan a whole empty shaft per tick,
    // or cut through a hard layer on the way to a filtered vein.
    for (int step = 0; step < 64 / width; step++) {
        int depth = b->counter % limit;
        Point center = face(b, b->dir, TILE / 2, depth);
        // A tile-aligned row fits in a single chunk. The longest orbital
        // bores can reach the edge of the survey even from a valid site.
        Chunk *chunk = at(&g->w, center.x, center.y);
        if (!chunk || center.x <= -LIMIT || center.y <= -LIMIT) {
            b->status = WRONG_MATERIAL;
            return;
        }
        for (int j = 0; j < width; j++) {
            int offset = (j & 1) ? -(j + 1) / 2 : j / 2;
            Point p = face(b, b->dir, TILE / 2 + offset, depth);
            Cell cut = chunk->c[index_in(p.x, p.y)];
            Id raw = cut.id;
            if (!raw) continue;
            if (!diggable(raw, rank_of(g))) {
                b->status = WRONG_MATERIAL;
                continue;
            }
            if (b->filter && raw != b->filter && mined(raw) != b->filter) continue;
            if (!capture(g, b, p, cut)) {
                b->status = FULL;
                return;
            }
            if (steam) {
                if (!b->fuel) {
                    take(tank, 1, M_STEAM, 1);
                    b->fuel = 8;
                }
                b->fuel--;
            }
            b->status = WORKING;
            effect(g, p.x, p.y, dx[b->dir] * .15f, -.25f, 9, tint_of(raw), 1);
            return;
        }
        if (b->status == WRONG_MATERIAL) return;
        b->counter = (depth + 1) % limit;
    }
}

static void device(Game *g, Building *b) {
    if (b->kind == B_LAMP) {
        b->status = WORKING;
        b->signal = 1;
        if (g->w.tick % 10 == 0) effect(g, b->x + 8, b->y + 6, 0, -.12f, 12, 0xffda83, 2);
        return;
    }
    if (b->kind == B_EMITTER) {
        Point p = face(b, b->dir, 8, 0);
        if (matter(&g->w, p.x, p.y)) {
            b->status = FULL;
            return;
        }
        Cell c = cell(M_BEAM);
        c.vx = dx[b->dir];
        c.vy = dy[b->dir];
        put(&g->w, p.x, p.y, c);
        b->status = WORKING;
        return;
    }
    b->status = NO_INPUT;
    for (int depth = 0; depth < (b->kind == B_FAN ? 10 : 3); depth++)
        for (int j = 0; j < TILE; j++) {
            Point p = face(b, b->dir, j, depth);
            Cell c = read_cell(&g->w, p.x, p.y);
            if (!c.id || c.id == M_FRAME || (b->filter && c.id != b->filter)) continue;
            if (b->kind == B_FAN) {
                if (rigid(c.id)) continue;
                c.vx = bound(c.vx + dx[b->dir] * 4, -16, 16);
                c.vy = bound(c.vy + dy[b->dir] * 4, -16, 16);
            } else c.t = bound(c.t + (b->kind == B_HEATER ? 30 : -30) * speed(b), -273, 9000);
            put(&g->w, p.x, p.y, c);
            b->status = WORKING;
        }
}
static bool sense(Game *g, Building *b) {
    Building *front = adjacent(g, b, b->dir);
    if (live(front)) {
        if (b->filter) return stock_count(front, b->filter) > 0;
        if (front->cargo.id) return true;
        for (int i = 0; i < STOCK; i++)
            if (front->slots[i].id) return true;
        return false;
    }
    for (int j = 0; j < TILE; j++) {
        Point p = face(b, b->dir, j, 0);
        Cell c = read_cell(&g->w, p.x, p.y);
        if (b->filter ? c.id == b->filter : c.id && (fluid(c.id) || c.t >= 85)) return true;
    }
    return false;
}
// Only the middle pixel just outside the rear face connects to the circuit.
// An attached wire keeps its own chunk active off screen. Never generate a
// page to look for one, or follow a wire through distant sleeping chunks.
static bool circuit_port(World *w, Building *b, bool emit) {
    Point p = face(b, b->dir ^ 2, TILE / 2, 0);
    const Chunk *c = world_probe(w, div_floor(p.x, CH), div_floor(p.y, CH));
    if (!c) return false;
    if (!c->c) {
        if (!emit && !c->awake && !c->pending) return false;
        c = chunk_at(w, c->x, c->y);
        if (!c) return false;
    }
    Cell pin = c->c[index_in(p.x, p.y)];
    if (pin.id != M_WIRE && pin.id != M_LAMP) return false;
    sim_anchor(w, p.x, p.y);
    if (emit && !pin.aux) {
        pin.aux = 12;
        put(w, p.x, p.y, pin);
    }
    return pin.aux == 12;
}
static bool switch_input(Game *g, Building *b) {
    // Both fields are saved. On a switch, energy remembers the previous
    // leading edge so a single frozen pulse cannot keep restarting the timer.
    bool pulse = circuit_port(&g->w, b, false);
    if (!b->fraction) b->counter = 0;
    else if (pulse && !b->energy) b->counter = 20;
    else if (b->counter) b->counter--;
    b->energy = pulse;
    return b->counter > 0;
}
static void prepare(Game *g) {
    Factory *f = g->factory;
    int first[ITEM_COUNT] = {0}, last[ITEM_COUNT] = {0};
    for (int i = 0; i < g->s.used; i++) {
        Building *b = &g->s.buildings[i];
        Node *p = &f->nodes[i];
        p->blocked = p->held = p->ready = false;
        if (!live(b)) {
            if (b->kind == B_SWITCH) b->counter = 0;
            b->signal = 0;
            continue;
        }
        if (b->kind == B_SENSOR) b->signal = b->fraction && sense(g, b);
        if (b->kind == B_WARP) {
            Id id = b->filter;
            p->gate = 0;
            if (!first[id]) first[id] = i + 1;
            else {
                f->nodes[last[id] - 1].gate = i + 1;
                p->gate = first[id];
            }
            last[id] = i + 1;
        }
    }
    // Sensor and switch electronics use last tick's power. Their output
    // inhibits a target for this tick without changing the player's pause.
    if (g->placed[B_SWITCH])
        for (int i = 0; i < g->s.used; i++) {
            Building *b = &g->s.buildings[i];
            if (b->kind != B_SWITCH || !live(b)) continue;
            b->signal = switch_input(g, b);
            for (int d = 0; d < 4; d++) {
                Building *s = adjacent(g, b, d);
                if (live(s) && s->kind == B_SENSOR && s->signal && b->fraction) b->signal = 1;
            }
            Building *out = adjacent(g, b, b->dir);
            if (!b->signal && live(out) && out->kind != B_SWITCH) node(g, out)->blocked = true;
        }
    for (int j = 0; j < g->s.job_count; j++) {
        int index = g->s.jobs[j].station;
        if (index >= 0 && index < g->s.used) f->nodes[index].held = true;
    }
}
// Synchronized drills can all reach their first seam on the same tick
// after loading a save. Spread the reads over their paid wind-up time.
// Do not create terrain, move a cursor or award ore during prefetch.
static void warm_shaft(Game *g, Building *b) {
    if (g->placed[B_DRILL] < 128 || !g->w.stored || b->target < 2) return;
    unsigned slot = scramble((unsigned)(b - g->s.buildings)) % (unsigned)b->target;
    if (b->progress != 1 + (int)slot) return;
    int depth = b->signal == 1 + b->dir + 4 * b->level ? b->counter % drill_depth(g, b) : 0;
    Point p = face(b, b->dir, TILE / 2, depth);
    const Chunk *c = world_probe(&g->w, div_floor(p.x,CH), div_floor(p.y,CH));
    if (c && !c->c) chunk_at(&g->w, c->x, c->y);
}
static void advance(Game *g, Building *b) {
    int k = b->kind;
    if (k == B_SENSOR || k == B_SWITCH) {
        if (k == B_SENSOR) circuit_port(&g->w, b, b->signal && g->w.tick % 16 == 0);
        b->status = b->signal ? WORKING : IDLE;
        return;
    }
    if (k == B_LAB && !g->factory->first[k]) {
        b->status = IDLE;
        return;
    }
    if (processor(k)) {
        uint64_t before = b->made;
        process(g, b);
        if (g->s.p.helios.overdrive && b->made != before && b->target == 1 && b->fraction == 100) {
            // Only repeat a complete batch of the same recipe. Each pass
            // checks the actual materials, chamber and output space again.
            int ri = b->counter - 1;
            for (int j = 0; j < forge_limit(g) && forge_available(g); ++j) {
                if (ri < 0 || !supplied(b, &recipes[ri])) break;
                uint64_t last = b->made;
                process(g, b);
                if (last == b->made) break;
                forge_spend(g);
            }
        }
        return;
    }
    if (hub(k) || k == B_CRATE) return;
    if (k == B_COMPUTER) {
        int rate = 2 * speed(b) * b->fraction;
        if (rate > g->study_rate) {
            g->study_rate = rate;
            g->computer = (int)(b - g->s.buildings) + 1;
        }
        b->status = g->s.p.studies.managed ? WORKING : IDLE;
        return;
    }
    if (k == B_ELEVATOR) {
        b->target = LIFT_CHARGE;
        if (!b->network || !g->networks[b->network].links) {
            b->status = NO_INPUT;
            return;
        }
        b->progress = min_i(LIFT_CHARGE, b->progress + speed(b) * b->fraction);
        b->status = b->progress < LIFT_CHARGE ? WORKING : IDLE;
        if (!g->charged_lift && b->status == IDLE && g->networks[b->network].energized)
            g->charged_lift = (int)(b - g->s.buildings) + 1;
        return;
    }
    if (lane(k) && !b->cargo.id) {
        b->progress = 0;
        if (b->slots[0].id) {
            b->cargo = b->slots[0];
            b->slots[0] = (Stack){0};
        } else {
            Building *src = adjacent(g, b, b->dir ^ 2);
            if (src && source(src->kind)) transfer(g, src, b, k == B_SORTER ? 0 : b->filter, packet(g, b));
        }
        if (!b->cargo.id) {
            b->status = IDLE;
            return;
        }
    }
    int interval = k == B_DRILL                                ? 8
                   : k == B_WARP                               ? 12
                   : k == B_ARM                                ? 6
                   : k == B_LIFT || k == B_PIPE || k == B_LAMP ? 1
                                                               : 4;
    b->target = max_i(1, interval / speed(b));
    if (b->progress < b->target) {
        b->energy = b->energy % 100 + b->fraction;
        if (b->energy < 100) return;
        b->energy -= 100;
        b->progress++;
    }
    if (lane(k)) {
        b->status = WORKING;
        node(g, b)->ready = b->progress >= b->target;
        return;
    }
    if (b->progress < b->target) {
        if (k == B_DRILL) warm_shaft(g, b);
        return;
    }
    b->progress = 0;
    switch (k) {
    case B_ARM:
    case B_WARP:
        dispatch(g, b);
        break;
    case B_HOPPER:
    case B_PUMP:
    case B_MAGNET:
        gather(g, b);
        break;
    case B_DRILL:
        drill(g, b);
        break;
    case B_OUTLET:
        outlet(g, b);
        break;
    case B_SUPPLY:
        supply(g, b);
        break;
    case B_DEPOT:
        depot(g, b);
        break;
    case B_LAMP:
    case B_FAN:
    case B_HEATER:
    case B_CHILLER:
    case B_EMITTER:
        device(g, b);
        break;
    }
}
void tick_factory(Game *g) {
    if (!g) return;
    if (!g->s.used) {
        g->network_count = g->lift_watts = 0;
        return;
    }
    if (!g->factory) {
        g->factory = calloc(1, sizeof(Factory));
        if (!g->factory) {
            notice(g, 0xff9966, "Insufficient memory for factory");
            return;
        }
        g->power_dirty = true;
    }
    if (g->factory->recipes != recipe_count || g->factory->sandbox != g->s.p.sandbox ||
        memcmp(g->factory->tech, g->s.p.tech, sizeof g->s.p.tech))
        catalog_index(g);
    prepare(g);
    power(g);
    bool study = g->s.p.research > 0 && (g->s.p.studies.managed || tech_tier(g->s.p.research) > 0);
    for (int i = 0; i < g->s.used; i++) {
        Building *b = &g->s.buildings[i];
        if (!b->fraction) continue;
        if (study && b->kind == B_LAB && !node(g, b)->held) {
            b->status = WORKING;
            study = false;
            continue;
        }
        // Off-screen grain simulations are needed only at active interfaces.
        int k = b->kind;
        if (k == B_HOPPER || k == B_PUMP || k == B_OUTLET || k == B_GEO || (k >= B_HEATER && k <= B_SENSOR) ||
            (k >= B_KILN_ROOM && k <= B_PLASMA_ROOM)) {
            int d = k == B_HOPPER ? 3 : k == B_PUMP ? b->dir ^ 2 : b->dir;
            Point p = face(b, d, 8, 0);
            sim_anchor(&g->w, p.x, p.y);
        }
        advance(g, b);
    }
    // Alternate priority at contested merges.
    bool reverse = g->w.tick & 4;
    for (int j = 0; j < g->s.used; j++) {
        int i = reverse ? g->s.used - j - 1 : j;
        if (g->factory->nodes[i].ready) belt_step(g, &g->s.buildings[i]);
    }
}

// This demonstration owns only its sandbox tiles. All three feeder crates
// contain finite stock, and nothing is refilled after installation.
void starter_line(Game *g, Pos x, Pos y) {
    if (!g || !g->s.p.sandbox) return;
    x = snap(x);
    y = snap(y);
    static const struct {
        int col, row, kind, dir;
        Id filter, load;
    } layout[] = {
        {0, 3, B_CRATE, 0, 0, M_CU_ORE}, {1, 3, B_BELT, 0, M_CU_ORE, 0}, {2, 3, B_CRUSHER, 0, 0, 0},
        {3, 3, B_BELT, 0, M_CU_GRIT, 0}, {4, 3, B_BELT, 0, 0, 0},        {5, 3, B_WASHER, 0, 0, 0},
        {6, 3, B_BELT, 0, M_CU_PURE, 0}, {7, 3, B_BELT, 0, 0, 0},        {8, 3, B_SMELTER, 0, 0, 0},
        {9, 3, B_BELT, 0, M_CU, 0},      {10, 3, B_BELT, 0, 0, 0},       {11, 3, B_WIREMILL, 0, 0, 0},
        {12, 3, B_BELT, 0, P_WIRE, 0},   {13, 3, B_DEPOT, 0, 0, 0},      {5, 5, B_CRATE, 1, 0, M_WATER},
        {5, 4, B_PIPE, 1, M_WATER, 0},   {8, 5, B_CRATE, 1, 0, M_CHAR},  {8, 4, B_ARM, 1, M_CHAR, 0},
        {5, 2, B_PIPE, 1, M_DIRTY, 0},   {5, 1, B_CRATE, 0, 0, 0},       {8, 2, B_BELT, 1, M_SLAG, 0},
        {8, 1, B_CRATE, 0, 0, 0},        {10, 6, B_SOLAR, 0, 0, 0},      {11, 6, B_SOLAR, 0, 0, 0},
        {12, 6, B_SOLAR, 0, 0, 0},       {11, 5, B_BATTERY, 0, 0, 0},    {12, 5, B_POLE, 0, 0, 0},
        {1, 1, B_LAMP, 0, 0, 0},         {12, 1, B_LAMP, 0, 0, 0}};
    for (int i = 0; i < COUNT(layout); i++)
        if (can_build(g, layout[i].kind, x + layout[i].col * TILE, y - layout[i].row * TILE)) return;
    for (int i = 0; i < COUNT(layout); i++) {
        Building *b = place(g, layout[i].kind, x + layout[i].col * TILE, y - layout[i].row * TILE,
                            layout[i].dir, false);
        if (!b) break;
        b->filter = layout[i].filter;
        if (layout[i].load) stock_add(b, layout[i].load, BATCH);
        if (b->kind == B_WIREMILL) b->level = 2;
    }
}

static Building *demo_site(Game *g, Pos x, Pos y, int col, int row, int k, int dir, int level, Id filter) {
    Building *b = place(g, k, x + TILE * col, y - TILE * row, dir, false);
    if (b) {
        b->filter = filter;
        b->level = level;
    }
    return b;
}

// The mine is built once on a fresh sandbox map. Every grain in the ore bins
// subsequently comes from a real vein. No special update path for this scene.
void mining_field(Game *g, Pos x, Pos y) {
    if (!g || !g->s.p.sandbox || g->s.used) return;
    x = snap(x);
    y = snap(y);
    if (llabs(x) > LIMIT - 16384 || llabs(y) > LIMIT - 16384) return;
#define SITE(c, r, k, d, l, f) demo_site(g, x, y, c, r, B_##k, d, l, f)
    for (int i = 0; i < 16; i++) {
        int c = i * 2;
        // Wavy ore lenses in alternating bands of rock. The four centre
        // columns are always exposed to the cutter.
        for (int j = 0; j < 64; j++) {
            int radius = 5 + (int)(3 * sin(.22 * j + i * 1.3));
            for (int u = -11; u <= 10; u++) {
                Id m = u >= -radius && u < radius ? M_CU_ORE : j < 16 ? M_STONE : M_SHALE;
                if (u >= -8 || i) put(&g->w, x + c * TILE + 8 + u, y + j, cell(m));
            }
        }
        SITE(c, 1, DRILL, 1, 1, M_CU_ORE);
        SITE(c, 2, ARM, 3, 0, M_CU_ORE);
        SITE(c, 3, LIFT, 3, 0, 0);
        SITE(c, 4, LIFT, 3, 0, 0);
        SITE(c, 5, LIFT, 3, 0, 0);
        SITE(c, 6, LIFT, 0, 0, 0);
        if (i < 15) SITE(c + 1, 6, LIFT, 0, 0, 0);
    }
    for (int c = 0; c < 32; c += 8) {
        // Four isolated steam plants share a grid. A full bank lets the
        // turbine stop until evening while the boiler can build a reserve.
        stock_add(SITE(c, 8, CRATE, 0, 0, 0), M_WATER, 960);
        SITE(c + 1, 8, PIPE, 0, 0, M_WATER);
        SITE(c + 2, 8, BOILER, 0, 0, 0);
        SITE(c + 2, 9, ARM, 1, 0, M_COAL);
        stock_add(SITE(c + 2, 10, CRATE, 1, 0, 0), M_COAL, 240);
        SITE(c + 3, 8, PIPE, 0, 0, M_STEAM);
        SITE(c + 4, 8, TURBINE, 0, 0, 0);
        SITE(c + 5, 8, BATTERY, 0, 1, 0);
        SITE(c + 6, 8, POLE, 0, 0, 0);
        SITE(c, 10, SOLAR, 0, 0, 0);
        SITE(c + 1, 10, SOLAR, 0, 0, 0);
        SITE(c + 4, 10, SOLAR, 0, 0, 0);
        SITE(c + 5, 10, SOLAR, 0, 0, 0);
        SITE(c + 3, 1, LAMP, 0, 0, 0);
        SITE(c + 3, 5, POLE, 0, 0, 0);
    }
    for (int c = 32; c < 48; c += 6) {
        SITE(c, 10, SOLAR, 0, 0, 0);
        SITE(c + 1, 10, SOLAR, 0, 0, 0);
        SITE(c + 2, 10, SOLAR, 0, 0, 0);
        SITE(c + 1, 8, POLE, 0, 0, 0);
    }
    SITE(31, 6, SPLITTER, 0, 3, 0);
    for (int row = 5; row >= 3; row--) SITE(31, row, LIFT, 1, 0, 0);
    SITE(31, 2, BELT, 0, 2, 0);
    for (int row = 2; row <= 6; row += 4) {
        int washer = row == 6 ? 35 : 34, furnace = washer + 3;
        SITE(32, row, CRUSHER, 0, 2, 0);
        for (int j = 33; j < washer; j++) SITE(j, row, BELT, 0, 1, M_CU_GRIT);
        SITE(washer, row, WASHER, 0, 2, 0);
        SITE(washer, row + 1, PIPE, 1, 0, M_WATER);
        stock_add(SITE(washer, row + 2, CRATE, 1, 0, 0), M_WATER, BATCH);
        for (int j = washer + 1; j < furnace; j++) SITE(j, row, BELT, 0, 1, M_CU_PURE);
        SITE(furnace, row, SMELTER, 0, 2, 0);
        SITE(furnace, row + 1, ARM, 1, 0, M_CHAR);
        stock_add(SITE(furnace, row + 2, CRATE, 1, 0, 0), M_CHAR, BATCH);
        for (int j = furnace + 1; j < 42; j++) SITE(j, row, BELT, 0, 1, M_CU);
        SITE(42, row, WIREMILL, 0, 3, 0);
        for (int j = 43; j < 47; j++) SITE(j, row, BELT, 0, 2, P_WIRE);
        SITE(47, row, DEPOT, 0, 1, 0);
    }
    SITE(35, 5, PIPE, 1, 0, M_DIRTY);
    SITE(35, 4, CRATE, 0, 0, 0);
    SITE(38, 5, BELT, 1, 0, M_SLAG);
    SITE(38, 4, CRATE, 0, 0, 0);
    SITE(34, 1, PIPE, 1, 0, M_DIRTY);
    SITE(34, 0, CRATE, 0, 0, 0);
    SITE(37, 1, BELT, 1, 0, M_SLAG);
    SITE(37, 0, CRATE, 0, 0, 0);
    SITE(46, 4, POLE, 0, 0, 0);
#undef SITE
}
