#define _POSIX_C_SOURCE 200809L
#include "game.h"
#include <unistd.h>
#include <zlib.h>

#define CHECK(test)                                                            \
  do {                                                                         \
    if (!(test)) {                                                             \
      fprintf(stderr, "Production test failed at %s:%d: %s\n", __FILE__,       \
              __LINE__, #test);                                                \
      return false;                                                            \
    }                                                                          \
  } while (0)

static void advance(Game *g, int n) {
  while (n-- > 0)
    tick_production(g);
}

// v13 and v14 share the same layout. Represent an order assigned to a
// local kiln by v13 and recalculate the file checksum before migration.
static bool legacy_reservation(Game *g, char *path) {
  CHECK(save_game(g, path));
  FILE *f = fopen(path, "r+b");
  CHECK(f && !fseek(f, 0, SEEK_END));
  long length = ftell(f);
  CHECK(length > 16 && length < 16777216 && !fseek(f, 0, SEEK_SET));
  unsigned char *data = malloc((size_t)length);
  CHECK(data && fread(data,1,length,f)==(size_t)length);
  uint32_t version = 13;
  memcpy(data+8, &version, 4);
  uint32_t crc = crc32(0L, data, (uInt)length-4);
  memcpy(data+length-4, &crc, 4);
  CHECK(!fseek(f,0,SEEK_SET) && fwrite(data,1,length,f)==(size_t)length && !fclose(f));
  free(data);
  return load_game(g, path);
}

static bool catalog_jobs(Game *g) {
  CHECK(recipe_for(g, P_GLASS, false) < 0);
  CHECK(!can_research(g, T_POTTERY));
  const Tech *pottery = &techs[T_POTTERY];
  for (int i = 0; i < COUNT(pottery->cost); i++)
    gain(g, pottery->cost[i].id, pottery->cost[i].n);
  CHECK(research(g, T_POTTERY) && !inventory(g, M_CLAY));
  CHECK(!research(g, T_POTTERY));
  advance(g, research_cost(g, T_POTTERY) - 1);
  CHECK(!unlocked(g, T_POTTERY));
  tick_production(g);
  CHECK(unlocked(g, T_POTTERY) && !can_research(g, T_POTTERY));
  int vial = recipe_for(g, P_GLASS, false);
  CHECK(vial >= 0);
  gain(g, M_WATER, 1);
  gain(g, M_SAND, 3);
  CHECK(!can_plan(g, vial, 1) && plan_job(g, vial, 1)); // no kiln
  Building *b = &g->s.buildings[g->s.used++];
  *b = (Building){.kind = B_KILN, .fraction = 100, .recipe = -1};
  CHECK(!can_plan(g,vial,1)); // an idle local kiln cannot be borrowed
  b->recipe=STATION_DISPATCH;
  CHECK(queue_job(g, vial, 1)); // no finished glass
  Progress before = g->s.p;
  CHECK(can_plan(g, vial, 1) && !g->s.job_count &&
        !memcmp(&before, &g->s.p, sizeof before));
  CHECK(!plan_job(g, vial, 1));
  CHECK(valid_job(g, g->s.jobs));
  cancel_job(g, 0);
  CHECK(!memcmp(&before, &g->s.p, sizeof before));
  CHECK(!plan_job(g, vial, 1));
  Job *j = g->s.jobs;
  CHECK(j->count == 3);
  int ticks = 0;
  int charcoal = 0, glass = 0;
  for (int i = 0; i < j->count; i++) {
    const Recipe *r = &recipes[j->steps[i].recipe];
    int n = j->steps[i].batches;
    ticks += (r->ticks + (r->ticks + 2) / 3) * n;
    if (r->out.id == M_CHAR)
      charcoal += r->out.n * n;
    if (r->out.id == M_GLASS)
      glass += r->out.n * n;
  }
  // A v13 order had already started using the kiln. Loading must stop it
  // until the player links a machine. Keep its materials and partial time.
  int elapsed = j->ticks;
  CHECK(j->station==0 && elapsed>1);
  advance(g,1);
  b->recipe = STATION_INPUTS;
  char old[] = "/tmp/starfall-legacy-XXXXXX";
  int legacy = mkstemp(old);
  CHECK(legacy >= 0);
  close(legacy);
  Job paused = *j;
  paused.station = -1;
  bool migrated = legacy_reservation(g,old);
  unlink(old);
  CHECK(migrated && g->legacy_orders && !memcmp(j,&paused,sizeof paused));
  advance(g, 2*elapsed);
  CHECK(!memcmp(j,&paused,sizeof paused) && !reserved(g,b));
  b->recipe = STATION_DISPATCH;
  advance(g, elapsed-1);
  CHECK(valid_job(g, j) && j->step == 1);
  b->recipe = vial;
  CHECK(stock_add(b, M_GLASS, 2) == 2);
  // The scheduler must give up its claim even if a machine changed
  // mode outside the normal station UI.
  tick_production(g);
  CHECK(b->progress == 0 && stock_count(b, M_GLASS) == 2);
  Job saved = *j;
  char path[] = "/tmp/starfall-jobs-XXXXXX";
  int fd = mkstemp(path);
  CHECK(fd >= 0);
  close(fd);
  bool wrote = save_game(g, path);
  cancel_job(g, 0);
  bool restored = wrote && load_game(g, path);
  unlink(path);
  CHECK(restored && valid_job(g, j) && !memcmp(&saved, j, sizeof saved));
  CHECK(j->station==-1);
  int held_ticks=j->ticks;
  for(int i=0;i<recipes[vial].ticks;i++){tick_factory(g);tick_production(g);}
  CHECK(j->ticks==held_ticks&&j->station==-1&&!inventory(g,P_GLASS));
  CHECK(stock_take(b,P_GLASS,recipes[vial].out.n)==recipes[vial].out.n&&!stock_count(b,M_GLASS));
  b->recipe=STATION_DISPATCH;
  advance(g, ticks - elapsed - 1);
  CHECK(!inventory(g, P_GLASS) && valid_job(g, j));
  tick_production(g);
  CHECK(!g->s.job_count && inventory(g, P_GLASS) == recipes[vial].out.n);
  CHECK(g->s.p.made[M_CHAR] == (unsigned)charcoal &&
        g->s.p.made[M_GLASS] == (unsigned)glass &&
        g->s.p.made[P_GLASS] == 2u*recipes[vial].out.n);
  CHECK(inventory(g, M_CHAR) == charcoal - 1 && inventory(g, M_ASH) == 1 &&
        inventory(g, M_CO2) == 1);
  CHECK(!g->s.p.harvested[M_GLASS] && g->s.p.seen[M_GLASS]);
  CHECK(!stock_count(b,P_GLASS) && inventory(g,P_GLASS)==recipes[vial].out.n);

  // Research needs a functioning bench throughout. Losing it never charges
  // twice.
  const Tech *t = &techs[T_STEAM];
  for (int i = 0; i < COUNT(t->cost); i++)
    gain(g, t->cost[i].id, t->cost[i].n);
  for (int i = 0; i < COUNT(t->requires); i++)
    if (t->requires[i] > 0)
      g->s.p.tech[t->requires[i]] = true;
  g->s.p.tech[T_STUDY] = true;
  CHECK(!can_research(g, T_STEAM));
  g->s.p.tier = 1;
  CHECK(!can_research(g, T_STEAM));
  *b = (Building){.kind = B_LAB, .fraction = 100, .recipe = -1};
  CHECK(research(g, T_STEAM));
  int delay = g->s.p.research_left;
  b->disabled = true;
  advance(g, 20);
  CHECK(g->s.p.research_left == delay);
  b->disabled = false;
  advance(g, delay);
  CHECK(unlocked(g, T_STEAM));

  g->s.p.tier = TIERS - 1;
  const Stage *last = &stages[TIERS - 1];
  for (int i = 0; i < COUNT(last->cost); i++)
    gain(g, last->cost[i].id, last->cost[i].n * 2);
  for (int i = 0; i < COUNT(last->requires); i++)
    if (last->requires[i] > 0)
      g->s.p.tech[last->requires[i]] = true;
  CHECK(deliver(g) && g->s.p.won);
  before = g->s.p;
  CHECK(!deliver(g) && !memcmp(&before, &g->s.p, sizeof before));
  return true;
}

// Tiny deterministic chain to check every batch boundary, including cases
// whose costs or machines are intentionally unusual in the live catalog.
enum { CYCLE, MILL, PRESS, HAND, FIXTURE_COUNT };
static void setup(Game *g) {
  memset(&g->s, 0, sizeof g->s);
  g->s.p.sandbox = true;
  g->s.used = 2;
  g->s.buildings[0] = (Building){.kind = B_CRUSHER, .fraction = 50, .recipe = STATION_DISPATCH};
  g->s.buildings[1] =
      (Building){.kind = B_PRESS, .fraction = 100, .recipe = STATION_DISPATCH, .level = 1};
  recipe_count = FIXTURE_COUNT;
  recipes[CYCLE] =
      (Recipe){.ticks = 1, .out = {P_WIRE, 1}, .in = {{P_WIRE, 1}}};
  recipes[MILL] = (Recipe){.ticks = 2,
                           .machine = B_CRUSHER,
                           .out = {P_WIRE, 3},
                           .by = {M_ASH, 2},
                           .in = {{M_WOOD, 1}}};
  recipes[PRESS] = (Recipe){.ticks = 6,
                            .machine = B_PRESS,
                            .out = {P_COIL, 3},
                            .by = {M_CO2, 1},
                            .in = {{P_WIRE, 1}, {P_WIRE, 2}, {M_ASH, 1}}};
  recipes[HAND] = (Recipe){.ticks = 2, .out = {P_TUBE, 2}, .in = {{M_WOOD, 1}}};
  gain(g, P_WIRE, 1);
  gain(g, M_WOOD, 2);
}

static bool chain(Game *g) {
  setup(g);
  Job *j = g->s.jobs;
  Building *a = g->s.buildings, *b = a + 1;
  Progress before = g->s.p;
  a->fraction = 0;
  CHECK(plan_job(g, PRESS, 5));
  a->fraction = 50;
  CHECK(plan_job(g, PRESS, INT_MAX) && plan_job(g, PRESS, -1));
  CHECK(plan_job(g, PRESS, 7) && queue_job(g, PRESS, 5));
  CHECK(!memcmp(&before, &g->s.p, sizeof before) && !g->s.job_count);
  CHECK(!plan_job(g, PRESS, 5) && valid_job(g, j));
  CHECK(j->count == 2 && j->recipe == PRESS && j->remaining == 2 &&
        j->station == 0);
  CHECK(reserved(g, a) && !reserved(g, b));
  CHECK(!inventory(g, M_WOOD) && inventory(g, P_WIRE) == 1);
  j->held[M_WOOD]++;
  CHECK(!valid_job(g, j));
  j->held[M_WOOD]--;
  j->steps[1].recipe = -1;
  CHECK(!valid_job(g, j));
  j->steps[1].recipe = PRESS;
  advance(g, 5);
  CHECK(!a->made && j->ticks == 1 && j->power == 50);
  a->fraction = 0;
  advance(g, 10);
  CHECK(!a->made && a->status == NO_POWER);
  a->fraction = 50;
  tick_production(g);
  CHECK(a->made == 3 && j->held[M_WOOD] == 1 && valid_job(g, j));
  cancel_job(g, 0);
  CHECK(inventory(g, M_WOOD) == 1 && inventory(g, P_WIRE) == 4 &&
        inventory(g, M_ASH) == 2);
  CHECK(!inventory(g, P_COIL) && g->s.p.made[P_WIRE] == 3 &&
        !g->s.p.harvested[M_WOOD]);

  setup(g);
  CHECK(!plan_job(g, PRESS, 5));
  b->kind = B_NONE;
  advance(g, 20);
  CHECK(a->made == 6 && j->step == 1 && j->station == -1 && valid_job(g, j));
  CHECK(inventory(g, M_ASH) == 2 && !inventory(g, P_COIL));
  b->kind = B_PRESS;
  tick_production(g);
  CHECK(j->station == 1 && j->ticks == 3 && reserved(g, b));
  b->disabled = true;
  advance(g, 2);
  CHECK(j->ticks == 3 && b->status == PAUSED);
  b->disabled = false;
  advance(g, 3);
  CHECK(inventory(g, P_COIL) == 3 && j->remaining == 1 && valid_job(g, j));
  cancel_job(g, 0);
  CHECK(inventory(g, P_COIL) == 3 && inventory(g, M_CO2) == 1);
  CHECK(inventory(g, P_WIRE) == 4 && inventory(g, M_ASH) == 3 &&
        !inventory(g, M_WOOD));

  setup(g);
  CHECK(!plan_job(g, PRESS, 5));
  advance(g, 20);
  CHECK(!g->s.job_count && inventory(g, P_COIL) == 6 &&
        inventory(g, M_CO2) == 2);
  CHECK(inventory(g, P_WIRE) == 1 && inventory(g, M_ASH) == 2 &&
        !inventory(g, M_WOOD));
  CHECK(g->s.p.made[P_WIRE] == 6 && g->s.p.made[M_ASH] == 4);
  return true;
}

// Protect a later ingredient while trying alternative recipes, and roll a
// failed branch back before trying another. There is only enough wood to
// make the tube, so the wire must instead be made from copper.
static bool alternate(Game *g) {
  setup(g);
  g->s.p.amount[P_WIRE] = 0;
  g->s.p.amount[M_WOOD] = 1;
  gain(g, M_CU, 1);
  recipes[CYCLE] =
      (Recipe){.ticks = 1, .out = {P_WIRE, 1}, .in = {{M_WOOD, 1}}};
  recipes[MILL] = (Recipe){.ticks = 1, .out = {P_WIRE, 1}, .in = {{M_CU, 1}}};
  recipes[PRESS] = (Recipe){
      .ticks = 1, .out = {P_COIL, 1}, .in = {{P_WIRE, 1}, {P_TUBE, 1}}};
  CHECK(!plan_job(g, PRESS, 1) && valid_job(g, g->s.jobs));
  CHECK(!inventory(g, M_WOOD) && !inventory(g, M_CU));
  advance(g, 20);
  CHECK(!g->s.job_count && inventory(g, P_COIL) == 1 &&
        inventory(g, P_TUBE) == 1);
  CHECK(g->s.p.made[P_WIRE] == 1 && g->s.p.made[P_TUBE] == 2);
  // The chosen final recipe may depend on an earlier recipe for a smaller
  // quantity of the same item (for example, refining copper using a cable).
  setup(g);
  recipes[PRESS] =
      (Recipe){.ticks = 1, .out = {P_WIRE, 5}, .in = {{P_WIRE, 3}}};
  CHECK(!plan_job(g, PRESS, 1) && valid_job(g, g->s.jobs));
  advance(g, 20);
  CHECK(!g->s.job_count && inventory(g, P_WIRE) == 6 &&
        inventory(g, M_WOOD) == 1);
  return true;
}

static bool direct(Game *g) {
  setup(g);
  gain(g, M_ASH, 10);
  gain(g, P_WIRE, 1);
  CHECK(!craftable(g, PRESS) && queue_job(g, PRESS, 1));
  gain(g, P_WIRE, 4);
  CHECK(craftable(g, PRESS) == 2 && !queue_job(g, PRESS, 4));
  advance(g, 3);
  cancel_job(g, 0);
  CHECK(inventory(g, P_COIL) == 3 && inventory(g, P_WIRE) == 3 &&
        inventory(g, M_ASH) == 9);
  CHECK(!queue_job(g, HAND, 1) && !queue_job(g, HAND, 2));
  advance(g, 3);
  CHECK(g->s.job_count == 1 && inventory(g, P_TUBE) == 2 &&
        g->s.jobs[0].ticks == 3);
  gain(g, M_WOOD, INT_MAX);
  cancel_job(g, 0);
  CHECK(inventory(g, M_WOOD) == 100000000);
  setup(g);
  CHECK(!queue_job(g, MILL, 1) && !queue_job(g, MILL, 1));
  CHECK(g->s.jobs[0].station == 0 && g->s.jobs[1].station < 0);
  advance(g, 4);
  CHECK(g->s.job_count == 1 && g->s.jobs->station == 0 &&
        g->s.jobs->power == 0);
  CHECK(g->s.buildings->made == 3 && inventory(g, P_WIRE) == 4);
  advance(g, 4);
  CHECK(!g->s.job_count && inventory(g, P_WIRE) == 7);
  setup(g);
  gain(g, M_WOOD, MAX_TASKS);
  for (int i = 0; i < MAX_TASKS; ++i)
    CHECK(!queue_job(g, HAND, 1));
  CHECK(queue_job(g, HAND, 1) && inventory(g, M_WOOD) == 2);
  while (g->s.job_count)
    cancel_job(g, g->s.job_count / 2);
  CHECK(inventory(g, M_WOOD) == MAX_TASKS + 2);
  return true;
}

int test_jobs(void) {
  Game *g = calloc(1, sizeof *g);
  if (!g)
    return 1;
  game_init(g, 47, EMPTY, false);
  g->silent = true;
  bool ok = catalog_jobs(g) && chain(g) && alternate(g) && direct(g);
  game_free(g);
  free(g);
  define_catalog();
  return !ok;
}
