#include "game.h"
#include "sound.h"
#include "procure.h"
#include "studies.h"
#include "helios.h"

#include <limits.h>
#include <string.h>

enum { MAX_STACK = 100000000, MAX_BATCHES = 1000000 };

static bool valid_item(Id id) { return id > 0 && id < ITEM_COUNT; }
static bool valid_tech(int t) { return t >= 0 && t < TECH_COUNT; }
static bool valid_recipe(int r) { return r >= 0 && r < recipe_count; }
// Keep space for cancellations even if inventory grows while a job runs.
static int room(Game *g, Id id) {
  return free_space(g,id);
}
static void count_made(Game *g, Id id, int n) {
  uint64_t old = g->s.p.made[id];
  g->s.p.made[id] =
      UINT64_MAX - old < (uint64_t)n ? UINT64_MAX : old + (uint64_t)n;
  discover(g, id);
}
void discover(Game *g, Id id) {
  if (!g || id == 0 || id >= MAT_COUNT || g->s.p.seen[id])
    return;
  g->s.p.seen[id] = true;
  if (g->s.p.discovered < MAT_COUNT)
    ++g->s.p.discovered;
  char const *label = mat[id].name ? mat[id].name : "Unknown material";
  notice(g, 0x74ebd6, "Discovered %s", label);
  chime(g, SND_SCAN);
}

void gain(Game *g, Id id, int n) {
  if (!g || !valid_item(id) || n <= 0)
    return;
  int add = min_i(n, room(g, id));
  if (add > 0) {
    g->s.p.amount[id] += add;
    discover(g, id);
  }
}

void crafted(Game *g, Id id, int n) {
  if (!g || !valid_item(id) || n <= 0)
    return;
  int add = min_i(n, room(g, id));
  if (add > 0) {
    g->s.p.amount[id] += add;
    count_made(g, id, add);
  }
}

// One recipe can list the same ingredient in more than one slot.
static int required(const Stack *items, int len, Id id) {
  int qty = 0;
  for (int i = 0; i < len; ++i) {
    if (items[i].id != id)
      continue;
    if (items[i].n < 0 || items[i].n > INT_MAX - qty)
      return INT_MAX;
    qty += items[i].n;
  }
  return qty;
}

bool afford(Game *g, const Stack *items, int len, int times) {
  if (!g || !items || len < 0 || len > 16 || times < 0)
    return false;
  for (int i = 0; i < len; i++) {
    Stack s = items[i];
    if (!s.id && !s.n)
      continue;
    if (!valid_item(s.id) || s.n < 0 ||
        (int64_t)required(items, len, s.id) * times > inventory(g, s.id))
      return false;
  }
  return true;
}

void pay(Game *g, const Stack *items, int len, int times) {
  if (!afford(g, items, len, times))
    return;
  for (int i = 0; i < len; ++i)
    if (items[i].id)
      g->s.p.amount[items[i].id] -= items[i].n * times;
}

static bool requirements_met(Game *g, const int *requirements, int count) {
  for (int i = 0; i < count; i++) {
    int req = requirements[i];
    if (req < 0)
      continue;
    if (req >= TECH_COUNT || !unlocked(g, req))
      return false;
  }
  return true;
}

static bool usable(const Building *b) {
  return !b->ghost && !b->disabled && b->fraction > 0;
}

bool has_lab(Game *g) {
  if (!unlocked(g, machines[B_LAB].tech))
    return false;
  for (int i = 0; i < g->s.used; i++) {
    Building *b = &g->s.buildings[i];
    if (b->kind == B_LAB && usable(b) && !reserved(g, b))
      return true;
  }
  return false;
}

int research_cost(Game *g, int tech) {
  if (!g || !valid_tech(tech) || tech == T_FREE || g->s.p.sandbox)
    return 0;
  return max_i(1, techs[tech].seconds * 30);
}

bool can_research(Game *g, int tech) {
  if (!g || !valid_tech(tech) || tech == T_FREE)
    return false;
  if (g->s.p.sandbox || g->s.p.tech[tech] || g->s.p.research > 0)
    return false;
  if (tech_tier(tech) > g->s.p.tier)
    return false;
  const Tech *t = &techs[tech];
  if (!requirements_met(g, t->requires, COUNT(t->requires)))
    return false;
  if (!afford(g, t->cost, COUNT(t->cost), 1))
    return false;
  if (tech_tier(tech) > 0 && !has_lab(g))
    return false;
  return true;
}

bool research(Game *g, int tech) {
  if (!can_research(g, tech)) {
    if (g && valid_tech(tech)) {
      if (g->s.p.research > 0)
        notice(g, 0xe8b978, "Research is already in progress.");
      else if (tech_tier(tech) > g->s.p.tier)
        notice(g, 0xe8b978, "Complete the Hub repair to access this age.");
      else if (!requirements_met(g, techs[tech].requires,
                                 COUNT(techs[tech].requires)))
        notice(g, 0xe8b978, "Research its prerequisites first.");
      else if (tech_tier(tech) > 0 && !has_lab(g))
        notice(g, 0xe8b978, "Research needs an available lab.");
      else
        notice(g, 0xe8b978, "You need more materials for this research.");
    }
    return false;
  }
  const Tech *t = &techs[tech];
  pay(g, t->cost, COUNT(t->cost), 1);
  g->s.p.research = tech;
  g->s.p.research_left = research_cost(g, tech);
  if (g->s.p.research_left < 1)
    g->s.p.research_left = 1;
  notice(g, 0x90d9fa, "Research started: %s",
         t->name ? t->name : "New technology");
  chime(g, SND_CLICK);
  return true;
}

bool deliver(Game *g) {
  if (!g || g->s.p.won || g->s.p.sandbox || g->s.p.tier < 0 ||
      g->s.p.tier >= TIERS)
    return false;
  int stage = g->s.p.tier;
  const Stage *s = &stages[stage];
  if (!requirements_met(g, s->requires, COUNT(s->requires))) {
    notice(g, 0xe8b978, "This Hub repair needs more technology.");
    return false;
  }
  if (!afford(g, s->cost, COUNT(s->cost), 1)) {
    notice(g, 0xe8b978, "The Hub needs more components for %s.",
           s->name ? s->name : "the repair");
    return false;
  }
  pay(g, s->cost, COUNT(s->cost), 1);
  if (stage == MINING_HUB) keep_hub_crew(g, false);
  if (stage < TIERS - 1) {
    g->s.p.tier = stage + 1;
    g->new_tier = stage + 1;
    notice(g, 0x73eed5, "Hub restored. Welcome to %s.", ages[stage + 1]);
    chime(g, SND_UNLOCK);
  } else {
    g->s.p.won = true;
    g->victory = 1;
    notice(g, 0xffd887, "%s",
           s->story ? s->story : "The beacon answers across the stars.");
    chime(g, SND_WIN);
  }
  return true;
}

static void finish_research(Game *g, int tech) {
  if (!valid_tech(tech))
    return;
  g->s.p.tech[tech] = true;
  g->s.p.research = 0;
  g->s.p.research_left = 0;
  g->s.p.studies.managed = g->s.p.studies.credit = 0;
  ++g->s.p.mastered;
  notice(g, 0x7ff0cd, "Technology unlocked: %s",
         techs[tech].name ? techs[tech].name : "New discovery");
  chime(g, SND_UNLOCK);
}

static bool available(const Game *g, int tech) {
  return valid_tech(tech) &&
         (!tech || g->s.p.sandbox ||
          (g->s.p.tech[tech] && tech_tier(tech) <= g->s.p.tier));
}

static bool recipe_valid(const Game *g, int recipe) {
  if (!g || !valid_recipe(recipe))
    return false;
  const Recipe *r = &recipes[recipe];
  if (!valid_item(r->out.id) || r->out.n <= 0 || r->out.n > MAX_STACK ||
      r->by.n < 0 || r->by.n > MAX_STACK ||
      (r->by.n && !valid_item(r->by.id)) || r->machine < B_NONE ||
      r->machine >= B_COUNT || !available(g, r->tech) ||
      !available(g, machines[r->machine].tech))
    return false;
  bool input = false;
  for (int i = 0; i < COUNT(r->in); ++i) {
    Stack s = r->in[i];
    if (!s.id && !s.n)
      continue;
    if (!valid_item(s.id) || s.n <= 0 || s.n > MAX_STACK)
      return false;
    input = true;
  }
  return input;
}

bool reserved(Game *g, Building *b) {
  if (!g || !b)
    return false;
  for (int i = 0; i < g->s.job_count; ++i) {
    int s = g->s.jobs[i].station;
    if (s >= 0 && s < g->s.used && &g->s.buildings[s] == b)
      return true;
  }
  return false;
}

bool station_online(Game *g, Building *b) {
  if (!b->kind || !usable(b))
    return false;
  if (b->kind >= B_KILN_ROOM && b->kind <= B_PLASMA_ROOM)
    return room_check(g, b, NULL) == 1;
  return true;
}

// The job scheduler has no claim on local machines, including idle ones.
bool accepts_orders(const Building *b) {
  if (!b || b->recipe != STATION_DISPATCH || b->filter || b->progress || b->cargo.id) return false;
  for (int i = 0; i < STOCK; ++i) if (b->slots[i].id) return false;
  return true;
}

static int station_for(Game *g, int machine, bool idle) {
  for (int i = 0; i < g->s.used; ++i) {
    Building *b = &g->s.buildings[i];
    if (b->kind == machine && (!idle || (accepts_orders(b) && !reserved(g, b))) && station_online(g,b))
      return i;
  }
  return -1;
}

int craftable(Game *g, int recipe) {
  if (!recipe_valid(g, recipe))
    return 0;
  const Recipe *r = &recipes[recipe];
  if (r->machine && station_for(g, r->machine, false) < 0)
    return 0;
  int batches = MAX_BATCHES;
  for (int i = 0; i < COUNT(r->in); ++i) {
    Id id = r->in[i].id;
    if (id)
      batches =
          min_i(batches, inventory(g, id) / required(r->in, COUNT(r->in), id));
  }
  return batches;
}

int recipe_for(Game *g, Id output, bool ready) {
  if (!g || !valid_item(output))
    return -1;
  int fallback = -1;
  for (int i = 0; i < recipe_count; ++i) {
    if (recipes[i].out.id != output || !recipe_valid(g, i))
      continue;
    if (ready) {
      if (craftable(g, i))
        return i;
      continue;
    }
    // A press can improve gear yields, but the first press needs gears.
    // Prefer a usable route when the player is preparing ingredients.
    if (fallback < 0)
      fallback = i;
    int kind = recipes[i].machine;
    if (!kind || station_for(g, kind, false) >= 0)
      return i;
  }
  return fallback;
}

// Search against a scratch inventory. A branch owns only the suffix of the
// step list it appends, so failed routes can be discarded without undoing
// anything in the world. Limit exploration even on a cyclic recipe graph.
typedef struct {
  Game *g;
  Job job;
  int stock[ITEM_COUNT], budget;
  bool hand_only, visiting[ITEM_COUNT];
  int stations[B_COUNT], scanned;
  // One-based linked lists of recipe indices, by main output and byproduct.
  uint16_t first[2][ITEM_COUNT], next[2][MAX_RECIPES];
} Plan;

static bool have_station(Plan *p, int kind) {
  if (!kind)
    return true;
  if (p->hand_only) return false;
  if (kind >= B_KILN_ROOM) {
    if (!p->stations[kind]) {
      p->stations[kind] = -1;
      for (int i = 0; i < p->g->s.used; ++i) {
        Building *b = &p->g->s.buildings[i];
        if (b->kind == kind && accepts_orders(b) && station_online(p->g,b)) {
          p->stations[kind] = 1;
          break;
        }
      }
    }
  } else {
    // Share a single incremental scan across all ingredients, including
    // alternative routes that eventually turn out to be impossible.
    while (!p->stations[kind] && p->scanned < p->g->s.used) {
      const Building *b = &p->g->s.buildings[p->scanned++];
      if (b->kind > 0 && b->kind < B_KILN_ROOM && usable(b) && accepts_orders(b))
        p->stations[b->kind] = 1;
    }
  }
  return p->stations[kind] > 0;
}

static void index_recipes(Plan *p) {
  // Prepend in reverse order to preserve the catalog's route preferences.
  for (int i = recipe_count - 1; i >= 0; --i) {
    for (int by = 0; by < 2; ++by) {
      Stack s = by ? recipes[i].by : recipes[i].out;
      if (!s.n || !valid_item(s.id))
        continue;
      p->next[by][i] = p->first[by][s.id];
      p->first[by][s.id] = (uint16_t)(i + 1);
    }
  }
}

static bool produce(Plan *p, int recipe, int batches, int depth);

static bool need(Plan *p, Id id, int n, int depth) {
  int take = min_i(n, p->stock[id]);
  p->stock[id] -= take;
  n -= take;
  if (!n)
    return true;
  if (p->visiting[id] || depth > 32 || p->budget <= 0)
    return false;
  p->visiting[id] = true;
  int saved[ITEM_COUNT], start = p->job.count;
  memcpy(saved, p->stock, sizeof saved);
  // Prefer the primary recipe. A useful byproduct can also supply a part.
  for (int by = 0; by < 2; ++by) {
    for (int link = p->first[by][id]; link && p->budget > 0;
         link = p->next[by][link - 1]) {
      int i = link - 1;
      const Recipe *r = &recipes[i];
      Stack product = by ? r->by : r->out;
      if (i == p->job.recipe || !recipe_valid(p->g, i) ||
          !have_station(p, r->machine))
        continue;
      int batches = 1 + (n - 1) / product.n;
      if (produce(p, i, batches, depth) && p->stock[id] >= n) {
        p->stock[id] -= n;
        p->visiting[id] = false;
        return true;
      }
      p->job.count = start;
      memcpy(p->stock, saved, sizeof saved);
    }
  }
  p->visiting[id] = false;
  return false;
}

static bool produce(Plan *p, int recipe, int batches, int depth) {
  const Recipe *r = &recipes[recipe];
  Job *job = &p->job;
  if (--p->budget < 0 || batches > MAX_BATCHES ||
      job->count >= COUNT(job->steps))
    return false;
  // Protect the stock reserved for sibling ingredients before choosing
  // subrecipes. For example a casting may need both a gear and loose bronze.
  Stack missing[COUNT(r->in)];
  int count = 0;
  for (int i = 0; i < COUNT(r->in); ++i) {
    Id id = r->in[i].id;
    if (!id || required(r->in, i, id))
      continue;
    int qty = required(r->in, COUNT(r->in), id);
    if (qty > MAX_STACK / batches)
      return false;
    qty *= batches;
    int take = min_i(qty, p->stock[id]);
    p->stock[id] -= take;
    if (take < qty)
      missing[count++] = (Stack){id, qty - take};
  }
  // If two routes compete for feedstock, try the blocked ingredient first.
  int saved[ITEM_COUNT], start = job->count;
  if (count > 1)
    memcpy(saved, p->stock, sizeof saved);
  for (int first = 0; first < count;) {
    int k = 0;
    for (; k < count; ++k) {
      Stack s = missing[(first + k) % count];
      if (!need(p, s.id, s.n, depth + 1))
        break;
    }
    if (k == count)
      break;
    if (!k || first + k >= count || p->budget <= 0)
      return false;
    first += k;
    job->count = start;
    memcpy(p->stock, saved, sizeof saved);
  }
  if (job->count >= COUNT(job->steps))
    return false;
  Stack products[] = {r->out, r->by};
  for (int i = 0; i < COUNT(products); ++i) {
    Stack s = products[i];
    if (!s.n)
      continue;
    if (s.n > (MAX_STACK - p->stock[s.id]) / batches)
      return false;
    p->stock[s.id] += s.n * batches;
  }
  job->steps[job->count].recipe = recipe;
  job->steps[job->count++].batches = batches;
  return true;
}

// Work backwards to find the exact initial payment. Products cover only
// inputs of later steps. Return any excess to the player as soon as it exists.
static int keep(int *needed, Stack s, int batches) {
  if (!s.n)
    return 0;
  int n = min_i(needed[s.id], s.n * batches);
  needed[s.id] -= n;
  return n;
}

static bool payment(Job *job) {
  for (int i = job->count - 1; i >= 0; --i) {
    const Recipe *r = &recipes[job->steps[i].recipe];
    int batches = job->steps[i].batches;
    if (r->out.n > MAX_STACK / batches || r->by.n > MAX_STACK / batches)
      return false;
    job->steps[i].keep_out = keep(job->held, r->out, batches);
    job->steps[i].keep_by = keep(job->held, r->by, batches);
    for (int k = 0; k < COUNT(r->in); ++k) {
      Stack s = r->in[k];
      if (s.n > (MAX_STACK - job->held[s.id]) / batches)
        return false;
      job->held[s.id] += s.n * batches;
    }
  }
  return true;
}

// Handwork and moving parts between steps take extra time. A connected
// production line runs at the station's full speed without these delays.
static int duration(int ticks, int kind, int steps) {
  int extra = (!kind) + (steps > 1);
  return ticks + extra * ((ticks + 2) / 3);
}

int batch_ticks(Game *g, Building *b, int ri, int steps) {
  return duration(recipe_ticks(g, b, ri), recipes[ri].machine, steps);
}

static void start_batch(Game *g, Job *job) {
  int ri = job->steps[job->step].recipe;
  int kind = recipes[ri].machine;
  if (job->station < 0 && kind)
    job->station = station_for(g, kind, true);
  Building *b = job->station < 0 ? NULL : &g->s.buildings[job->station];
  job->ticks = batch_ticks(g, b, ri, job->count);
}

static const char *prepare_order(Game *g, int recipe, int n, bool recursive,
                                 bool commit, Job *preview) {
  if (!g || !valid_recipe(recipe))
    return "That recipe does not exist.";
  if (!recipe_valid(g, recipe))
    return "That recipe is locked.";
  const Recipe *r = &recipes[recipe];
  if (n < 1 || n > MAX_STACK)
    return "Choose a valid amount.";
  int batches = 1 + (n - 1) / r->out.n;
  if (batches > MAX_BATCHES)
    return "Choose a smaller amount.";
  if (g->s.job_count >= MAX_TASKS)
    return "The fabrication queue is full.";

  Plan p = {.g = g, .budget = 4096};
  if (!have_station(&p, r->machine))
    return "Select Dispatch on an active, powered station.";
  Job *job = &p.job;
  job->recipe = recipe;
  job->remaining = batches;
  job->station = -1;
  if (recursive) {
    index_recipes(&p);
    memcpy(p.stock, g->s.p.amount, sizeof p.stock);
    if (!produce(&p, recipe, batches, 0))
      return "Cannot plan this order. Check materials, technologies and "
             "stations.";
  } else {
    if (!afford(g, r->in, COUNT(r->in), batches))
      return "Missing ingredients.";
    job->count = 1;
    job->steps[0].recipe = recipe;
    job->steps[0].batches = batches;
  }
  if (!payment(job))
    return "This order is too large.";
  for (int i = 1; i < ITEM_COUNT; ++i)
    if (job->held[i] > inventory(g, i))
      return "Missing ingredients.";
  if (!commit) {
    if (preview) *preview = *job;
    return NULL;
  }
  start_batch(g, job);
  for (int i = 1; i < ITEM_COUNT; ++i)
    g->s.p.amount[i] -= job->held[i];
  g->s.jobs[g->s.job_count++] = *job;
  notice(g, 0x9cebdc, "Queued %d %s (%d %s)", batches * r->out.n,
         name_of(r->out.id), job->count, job->count == 1 ? "step" : "steps");
  chime(g, SND_CRAFT);
  return NULL;
}

const char *queue_handwork(Game *g, int recipe, int n) {
  if (!valid_recipe(recipe)) return "That recipe does not exist.";
  if (recipes[recipe].machine) return "Choose this recipe at the machine.";
  return prepare_order(g, recipe, n, false, true, NULL);
}

const char *queue_job(Game *g, int recipe, int n) {
  return prepare_order(g, recipe, n, false, true, NULL);
}
const char *plan_job(Game *g, int recipe, int n) {
  return prepare_order(g, recipe, n, true, true, NULL);
}

const char *preview_chain(Game *g, int recipe, int n, Job *out) {
  return prepare_order(g, recipe, n, true, false, out);
}

bool can_plan(Game *g, int recipe, int n) {
  return preview_chain(g, recipe, n, NULL) == NULL;
}

// Assemble a set in one job. Keep finished cargo out of the ingredient
// search and share excess from earlier steps across all targets. A missing
// ingredient must roll back only its own stack, so independent work can start.
const char *bench_preview(Game *g, const SupplyBill *bill, BenchOrder *out) {
  memset(out, 0, sizeof *out);
  if (g->s.p.sandbox || !bill->count)
    return "Select a delivery or place some plans.";
  if (!unlocked(g, T_STUDY) || !first_machine(g, B_LAB))
    return "Build or enable a research bench.";
  if (g->s.job_count >= MAX_TASKS)
    return "The fabrication queue is full.";
  // A bench helps plan several hand recipes. It never hires processors,
  // even for a nested ingredient or a useful byproduct.
  Plan p = {.g = g, .budget = 8192, .hand_only = true};
  p.job.recipe = -1;
  p.job.station = -1;
  index_recipes(&p);
  int stock[ITEM_COUNT];
  const Progress *progress = &g->s.p;
  for (int i = 0; i < ITEM_COUNT; ++i) {
    int keep = supply_target(g, bill, i);
    if (i == P_BATTERY)
      keep = max_i(keep, progress->reserve_packs);
    if (i == M_STEAM)
      keep = max_i(keep, progress->reserve_steam);
    stock[i] = max_i(0, inventory(g, i) - keep);
  }
  for (int i = 0; i < progress->order_count; ++i) {
    Order o = progress->orders[i];
    Id item = recipes[o.recipe].out.id;
    if (!o.paused) stock[item] = min_i(stock[item], max_i(0, inventory(g,item) - o.target));
  }
  memcpy(p.stock, stock, sizeof stock);
  for (int i = 0; i < bill->count; ++i) {
    Id id = bill->ids[i];
    int n = shortfall(g,bill,id) - (id == P_PLATE ? bill->locked_plates : 0);
    if (n <= 0) continue;
    ++out->short_stacks;
    if (p.budget < 1) continue;
    int start = p.job.count, saved[ITEM_COUNT];
    memcpy(saved, p.stock, sizeof saved);
    // Avoid turning a very large blueprint into a single unbounded order.
    int batch = min_i(n, BATCH);
    if (!need(&p, id, batch, 0)) {
      memcpy(p.stock, saved, sizeof saved);
      p.job.count = start;
      continue;
    }
    ++out->stacks;
  }
  if (!p.job.count)
    return out->short_stacks ? "No hand recipes ready. Check Inputs for machine work." :
                               "All unlocked parts are stored or queued.";
  int last = p.job.count - 1;
  p.job.recipe = p.job.steps[last].recipe;
  p.job.remaining = p.job.steps[last].batches;
  if (!payment(&p.job))
    return "This order is too large.";
  for (int i = 1; i < ITEM_COUNT; ++i)
    if (p.job.held[i] > stock[i]) return "This batch would spend reserved items.";
  out->job = p.job;
  for (int i = 0; i < p.job.count; ++i) {
    const Recipe *r = &recipes[p.job.steps[i].recipe];
    int n = p.job.steps[i].batches;
    out->batches += n;
    out->ticks += (int64_t)n * duration(r->ticks,r->machine,p.job.count);
  }
  out->blocked = job_overflow(g,&p.job);
  return out->blocked ? "Make room for the highlighted output." : NULL;
}

const char *bench_queue(Game *g, const SupplyBill *bill, const Job *approved) {
  BenchOrder now;
  const char *why = bench_preview(g,bill,&now);
  if (why) return why;
  Job *job = &now.job;
  if (!approved || approved->count != job->count ||
      memcmp(approved->held,job->held,sizeof job->held) ||
      memcmp(approved->steps,job->steps,(size_t)job->count * sizeof job->steps[0]))
    return "Materials changed. Review the new order.";
  start_batch(g,job);
  for (int i = 1; i < ITEM_COUNT; ++i) g->s.p.amount[i] -= job->held[i];
  g->s.jobs[g->s.job_count++] = *job;
  notice(g,0x9cebdc,"Handwork queued   /   %d batches in %d steps",now.batches,job->count);
  chime(g,SND_CRAFT);
  return NULL;
}

// Validate a loaded job by replaying its remaining material transfers. Only
// the contents of held[] may ever be refunded or fed into an unfinished step.
bool valid_job(const Game *g, const Job *job) {
  if (!g || !job || job->count < 1 || job->count > COUNT(job->steps) ||
      job->step < 0 || job->step >= job->count ||
      job->recipe != job->steps[job->count - 1].recipe ||
      job->remaining != job->steps[job->count - 1].batches || job->ticks < 1 ||
      job->power < 0 || job->power >= 100 || job->station < -1 ||
      job->station >= g->s.used)
    return false;
  int stock[ITEM_COUNT];
  for (int i = 0; i < ITEM_COUNT; ++i) {
    stock[i] = job->held[i];
    if (stock[i] < 0 || stock[i] > MAX_STACK)
      return false;
    int64_t total = g->s.p.amount[i];
    for (int k = 0; k < g->s.job_count; ++k)
      total += g->s.jobs[k].held[i];
    if (total > MAX_STACK)
      return false;
  }
  for (int i = 0; i < job->count; ++i) {
    int ri = job->steps[i].recipe, n = job->steps[i].batches;
    if (!recipe_valid(g, ri) || n < 0 || n > MAX_BATCHES ||
        (i < job->step) != (n == 0))
      return false;
    const Recipe *r = &recipes[ri];
    if (i == job->step &&
        (job->ticks > duration(max_i(1, r->ticks), r->machine, job->count) ||
         (job->station >= 0 &&
          (!r->machine || g->s.buildings[job->station].kind != r->machine))))
      return false;
    for (int k = 0; k < COUNT(r->in); ++k) {
      Stack s = r->in[k];
      if ((int64_t)s.n * n > stock[s.id])
        return false;
      stock[s.id] -= s.n * n;
    }
    int out = job->steps[i].keep_out, by = job->steps[i].keep_by;
    if (out < 0 || out > (int64_t)r->out.n * n ||
        out > MAX_STACK - stock[r->out.id])
      return false;
    stock[r->out.id] += out;
    if (by < 0 || by > (int64_t)r->by.n * n)
      return false;
    if (by) {
      if (by > MAX_STACK - stock[r->by.id])
        return false;
      stock[r->by.id] += by;
    }
  }
  for (int i = 0; i < ITEM_COUNT; ++i)
    if (stock[i])
      return false;
  return true;
}

static void remove_job(Game *g, int idx) {
  g->s.job_count--;
  Job *job = &g->s.jobs[idx];
  if (idx < g->s.job_count)
    memmove(job, job + 1, (size_t)(g->s.job_count - idx) * sizeof(Job));
  memset(&g->s.jobs[g->s.job_count], 0, sizeof(Job));
}

void cancel_job(Game *g, int idx) {
  if (!g || idx < 0 || idx >= g->s.job_count)
    return;
  Job *job = &g->s.jobs[idx];
  if (job->station >= 0 && job->station < g->s.used)
    g->s.buildings[job->station].status = IDLE;
  for (int i = 1; i < ITEM_COUNT; ++i)
    g->s.p.amount[i] += job->held[i];
  remove_job(g, idx);
  notice(g, 0xaebdcd,
         "Order cancelled. Unused materials and finished parts returned.");
}

static void output(Game *g, Job *job, Stack s, int *keep_n) {
  if (!s.n)
    return;
  int n = min_i(*keep_n, s.n);
  *keep_n -= n;
  job->held[s.id] += n;
  g->s.p.amount[s.id] += s.n - n;
  count_made(g, s.id, s.n);
}

Id blocked_output(Game *g, const Recipe *r) {
  int out = r->out.n;
  if (r->by.n && r->by.id == r->out.id)
    out += r->by.n;
  else if (r->by.n &&
           room(g, r->by.id) + required(r->in, COUNT(r->in), r->by.id) <
               r->by.n)
    return r->by.id;
  return room(g, r->out.id) + required(r->in, COUNT(r->in), r->out.id) >= out ? 0 : r->out.id;
}

static void finish_batch(Game *g, Job *job, Building *b, const Recipe *r) {
  for (int i = 0; i < COUNT(r->in); ++i)
    job->held[r->in[i].id] -= r->in[i].n;
  output(g, job, r->out, &job->steps[job->step].keep_out);
  output(g, job, r->by, &job->steps[job->step].keep_by);
  if (b) {
    if (b->kind >= B_KILN_ROOM && b->kind <= B_PLASMA_ROOM) fire_room(g,b);
    b->made += (uint64_t)r->out.n;
    effect(g, b->x + TILE / 2., b->y + TILE / 2., 0, -.5, 18,
           tint_of(r->out.id), 1);
  }
  if (job->step == job->count - 1)
    --job->remaining;
  if (!--job->steps[job->step].batches) {
    if (b)
      b->status = IDLE;
    job->station = -1;
    job->power = 0;
    ++job->step;
  }
  if (job->remaining)
    start_batch(g, job);
}

void tick_production(Game *g) {
  if (!g)
    return;
  int t = g->s.p.research;
  bool manual_surface = !g->s.p.studies.managed && !tech_tier(t);
  if (t > 0 && valid_tech(t) && (manual_surface || has_lab(g))) {
    if (g->s.p.research_left > 0)
      g->s.p.research_left = max_i(0, g->s.p.research_left - studies_work(g));
    if (!g->s.p.research_left)
      finish_research(g, t);
  }
  if (!g->s.job_count)
    return;
  bool hand = false, unavailable[B_COUNT] = {false};
  uint64_t worked[(MAX_BUILDINGS + 63) / 64] = {0};
  for (int i = 0; i < g->s.job_count;) {
    Job *job = &g->s.jobs[i++];
    int ri = job->steps[job->step].recipe;
    const Recipe *r = &recipes[ri];
    Building *b = NULL;
    int power = 100;
    if (r->machine) {
      // A later step can lose its station while earlier work is running.
      // Keep the paid stock until the player rebuilds it or cancels.
      if (job->station >= g->s.used ||
          (job->station >= 0 &&
           (g->s.buildings[job->station].kind != r->machine ||
            !accepts_orders(&g->s.buildings[job->station]))))
        job->station = -1;
      if (job->station < 0) {
        if (unavailable[r->machine])
          continue;
        int left = job->ticks;
        start_batch(g, job);
        job->ticks = min_i(job->ticks, left);
        if (job->station < 0) {
          unavailable[r->machine] = true;
          continue;
        }
      }
      b = &g->s.buildings[job->station];
      uint64_t mask = UINT64_C(1) << (job->station % 64);
      if (worked[job->station / 64] & mask)
        continue;
      worked[job->station / 64] |= mask;
      if (b->disabled || b->ghost) {
        b->status = PAUSED;
        continue;
      }
      power = bound(b->fraction, 0, 100);
      if (!power) {
        b->status = NO_POWER;
        continue;
      }
      if (b->kind >= B_KILN_ROOM && b->kind <= B_PLASMA_ROOM) {
        int temp = 0, ok = room_check(g, b, &temp);
        if (ok != 1) {
          b->status = ok < 0 ? WRONG_MATERIAL : NEED_ROOM;
          continue;
        }
      }
      b->status = WORKING;
    } else {
      if (hand)
        continue;
      hand = true;
    }
    Id full=job->ticks==1?blocked_output(g,r):0;
    if (full) {
      if (b) b->status = FULL;
      if (!g->full_warning) {
        notice(g,0xffc373,"%s full. Build a crate or clear space in Pack.",name_of(full));
        g->full_warning=180;
      }
      continue;
    }
    job->power += power;
    if (job->power < 100)
      continue;
    job->power -= 100;
    if (--job->ticks)
      continue;
    int step = job->step;
    finish_batch(g, job, b, r);
    if (g->s.p.helios.overdrive && b && power == 100 && recipe_ticks(g, b, ri) == 1) {
      // Parallel lanes share this step's delivery. Wait for its full
      // transport time before firing. Never advance across a step change.
      for (int lane = 0; lane < forge_limit(g) && job->step == step; ++lane) {
        if (!forge_available(g) || blocked_output(g, r)) break;
        if (b->kind >= B_KILN_ROOM && b->kind <= B_PLASMA_ROOM && room_check(g, b, NULL) != 1) break;
        forge_spend(g);
        finish_batch(g, job, b, r);
      }
    }
    if (!job->remaining)
      remove_job(g, --i);
  }
}
