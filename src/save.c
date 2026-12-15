#define _POSIX_C_SOURCE 200809L
#include "game.h"
#include "service.h"
#include "helios.h"
#include "labs.h"
#include "relay.h"
#include "drones.h"
#include "crown.h"
#include "port.h"
#include "convoy.h"
#include "dawn.h"
#include "procure.h"
#include "studies.h"
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdint.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>

/* The format is deliberately versioned and checksummed. It stores simulation
 * objects as fixed-size records. The layout signature rejects saves made by
 * an incompatible build before any record is used. */
enum {
  SAVE_VERSION = 14,
  SAVE_MAX_CHUNKS = 1048576
};
static const uint64_t SAVE_MAX_BYTES = UINT64_C(8) << 30;
static const unsigned char magic[8] = {'T', 'I', 'M', 'S', 'T', 'A', 'R', 0};
typedef struct {
  uint32_t version, endian, cell_size, bool_size, material_count, item_count,
      tech_count;
  uint32_t progress_size, robot_size, building_size, job_size, mark_size;
  uint32_t used, job_count, terrain, gravity, tick, frame, pollution;
  uint32_t observed_size, chunk_count;
  uint64_t changed, transitions;
  uint32_t seed;
} SaveHeader;

typedef struct {
  FILE *f;
  uLong crc;
  uint64_t bytes;
  bool ok;
} Stream;
static bool transfer(Stream *s, void *p, size_t n, bool writing) {
  if (!s->ok || n > UINT_MAX ||
      s->bytes + n > SAVE_MAX_BYTES - sizeof(uint32_t)) {
    s->ok = false;
    return false;
  }
  size_t k = writing ? fwrite(p, 1, n, s->f) : fread(p, 1, n, s->f);
  if (k != n) {
    s->ok = false;
    return false;
  }
  s->crc = crc32(s->crc, (const Bytef *)p, (uInt)n);
  s->bytes += n;
  return true;
}
static bool record(Stream *s, void *p, size_t n, bool wr) {
  return transfer(s, p, n, wr);
}
static bool bool_valid(const bool *p) {
  unsigned char v = 0;
  memcpy(&v, p, sizeof(bool));
  return v <= 1;
}
static bool bool_array_valid(const bool *p, size_t n) {
  for (size_t i = 0; i < n; i++)
    if (!bool_valid(p + i))
      return false;
  return true;
}
static bool valid_item(Id id) { return id > 0 && id < ITEM_COUNT; }
static bool valid_stack(Stack s) {
  return (!s.id && !s.n) || (valid_item(s.id) && s.n >= 0 && s.n <= 100000000);
}
static bool validate_game(Game *g) {
  if (!g || g->w.terrain < PLANET || g->w.terrain > EMPTY || g->w.gravity < -1 ||
      g->w.gravity > 2 || g->s.used < 0 || g->s.used > MAX_BUILDINGS ||
      g->s.job_count < 0 || g->s.job_count > MAX_TASKS || g->s.p.tier < 0 ||
      g->s.p.tier >= TIERS || g->s.p.research < 0 ||
      g->s.p.research >= TECH_COUNT || g->s.p.mastered < 0 ||
      g->s.p.mastered >= TECH_COUNT || g->s.target_item < 0 ||
      g->s.target_item >= ITEM_COUNT || g->s.target_tech < 0 ||
      g->s.target_tech >= TECH_COUNT || !isfinite(g->s.bot.x) ||
      !isfinite(g->s.bot.y) || fabs(g->s.bot.y)>LIMIT-4096 || fabs(g->s.bot.x)>LIMIT-4096 || !isfinite(g->s.bot.vx) ||
      !isfinite(g->s.bot.vy) || !isfinite(g->s.bot.gait) ||
      !isfinite(g->s.bot.hp) || !isfinite(g->s.bot.jet) ||
      !isfinite(g->s.bot.shield) || g->s.bot.hp < 0 || g->s.bot.hp > 1000 ||
      g->s.bot.jet < 0 || g->s.bot.jet > 1000 || g->s.bot.shield < 0 ||
      g->s.bot.shield > 1000 || g->s.bot.facing < 0 || g->s.bot.facing > 1 ||
      g->s.bot.flight < 0 || g->s.bot.flight > 100 || g->s.bot.grounded < 0 ||
      g->s.bot.grounded > 1 || g->s.p.discovered < 0 ||
      g->s.p.discovered > MAT_COUNT || g->network_count < 0 ||
      g->network_count > MAX_BUILDINGS + 1)
    return false;
  const Progress *p = &g->s.p;
  if (p->excavation_credit < 0 || p->excavation_credit >= 256 ||
      p->drill_charge < 0 || p->drill_charge > 128 ||
      p->launch < 0 || p->launch > 4 || p->launch_left < 0 ||
      p->launch_left > 120*30 || (!!p->launch != !!p->launch_left) ||
      p->transport_cooldown < 0 || p->transport_cooldown > 900 ||
      p->cam_x <= -LIMIT || p->cam_x >= LIMIT || p->cam_y <= -LIMIT ||
      p->cam_y >= LIMIT || p->scenario < -1 || p->scenario >= LAB_COUNT)
    return false;
  for (int i = 0; i < 4; ++i)
    if (p->orbital[i] < 0 || p->orbital[i] > 16 ||
        (p->launch == i + 1 && p->orbital[i] >= 16))
      return false;
  if (!bool_valid(&g->s.p.sandbox) || !bool_valid(&g->s.p.won) ||
      !bool_array_valid(g->s.p.seen, ITEM_COUNT) ||
      !bool_array_valid(g->s.p.tech, TECH_COUNT))
    return false;
  if(!studies_valid(g)||!manifest_valid(g)||!crown_valid(g)||!port_valid(g)||!convoy_valid(g)||!dawn_valid(g)||!helios_valid(g)||p->reserve_packs<0||p->reserve_packs>100000000)return false;
  if(p->reserve_steam<0 || p->reserve_steam>100000000 ||
     p->freight_cursor<0 || p->freight_cursor>=MAX_BUILDINGS ||
     (unsigned)p->bore_freight>1 || (p->bore_freight&&(p->sandbox||!p->tech[T_BORE]||!order_limit(g))) ||
     (unsigned)p->study_mine>1 || (unsigned)p->keep_hub_crew>1 ||
     (p->keep_hub_crew&&(p->sandbox||p->tier>MINING_HUB)) ||
     p->refinery_guard<0 || p->refinery_guard>=(1<<MAX_MARKS))return false;
  if(p->supply_cursor<0 || p->supply_cursor>=ITEM_COUNT || p->auto_supply<0 || p->auto_supply>1 ||
     (p->auto_supply && (p->sandbox||!p->tech[T_DRONES]||!p->tech[T_NETWORK])))return false;
  if (!dispatch_valid(g) || !bool_array_valid(p->discard_excess,MAT_COUNT) ||
      p->beacon_mask<0 || p->beacon_mask>255 || p->path_to<0 || p->path_to>TIERS ||
      p->tuned_mask<0 || p->tuned_mask>255 || (p->beacon_mask & ~p->tuned_mask))
    return false;
  for(int i=0;i<MAX_MARKS;i++){
    Pos r=p->mark_radius[i];
    if ((r && (r<32 || r>2048 || (r&(r-1)))) ||
        !memchr(p->mark_name[i],0,sizeof p->mark_name[i]))
      return false;
  }
  for(int i=0;i<TIERS;i++){
    Point q=p->relay[i];
    if(q.x<=-LIMIT || q.x>=LIMIT || q.y<=-LIMIT || q.y>=LIMIT)return false;
    if(calibrated(g,i)||p->path_to==i+1){
      Point expected=relay_site(g->w.seed,i,div_floor(q.x+SECTOR/2,SECTOR));
      if(q.x!=expected.x || q.y!=expected.y || llabs(q.x)>LIMIT-8192 || g->w.terrain!=PLANET)return false;
    }
  }
  for (int i = 0; i < ITEM_COUNT; i++)
    if (g->s.p.amount[i] < 0 || g->s.p.amount[i] > 100000000)
      return false;
  for (int i = 0; i < g->s.used; i++) {
    const Building *b = &g->s.buildings[i];
    if (!bool_valid(&b->disabled) || !bool_valid(&b->ghost) || b->kind < 0 ||
        b->kind >= B_COUNT || b->dir < 0 || b->dir > 3 || b->level < 0 ||
        b->level > 3 || b->recipe < STATION_DISPATCH || b->recipe >= recipe_count ||
        b->filter >= ITEM_COUNT || b->progress < 0 || b->target < 0 ||
        b->fuel < 0 || b->energy < 0 || b->counter < 0 || b->status < 0 ||
        b->status > WRONG_MATERIAL || b->fraction < 0 || b->fraction > 100 ||
        b->network < 0 || b->network > MAX_BUILDINGS || b->signal < 0 ||
        b->signal > 1000000 || b->x <= -LIMIT || b->x >= LIMIT ||
        b->y <= -LIMIT || b->y >= LIMIT || b->x%TILE || b->y%TILE || !valid_stack(b->cargo))
      return false;
    if (b->recipe==STATION_DISPATCH &&
        (!processor(b->kind) || b->filter || (!b->ghost && !accepts_orders(b))))return false;
    if (b->kind==B_ELEVATOR && b->progress>LIFT_CHARGE)return false;
    if (b->kind==B_DEPOT && !b->ghost && (b->tender>TENDER_OFF ||
        b->service_time>TENDER_SECONDS || (b->service_time && b->tender!=TENDER_ON) ||
        (b->tender && (p->sandbox || !p->tech[T_DRONES] || !p->tech[T_ORGANIC])))) return false;
    if (b->ghost && (b->target>1 || (b->target==1 && !p->tech[T_ROBOTICS]) ||
        b->level || b->progress>=ITEM_COUNT || !b->kind || p->sandbox))return false;
    for (int j = 0; j < STOCK; j++)
      if (!valid_stack(b->slots[j]))
        return false;
  }
  for(int i=0;i<MAX_BUILDINGS;i++){
    int desired=p->wanted[i>>2] >> (2*(i&3)) & 3;
    if(!desired)continue;
    if(i>=g->s.used || !g->s.buildings[i].kind || desired<=g->s.buildings[i].level)return false;
  }
  for (int i = 0; i < g->s.job_count; i++) {
    const Job *j = &g->s.jobs[i];
    if (!valid_job(g,j))
      return false;
  }
  for (int i = 0; i < MAX_MARKS; i++)
    if (!bool_valid(&g->s.marks[i].active) ||
        (g->s.marks[i].active &&
         (g->s.marks[i].x <= -LIMIT || g->s.marks[i].x >= LIMIT ||
          g->s.marks[i].y <= -LIMIT || g->s.marks[i].y >= LIMIT)))
      return false;
  return wings_valid(g);
}

static bool prepare_save(Game *g, const char *path, SaveHeader *header, size_t *raw) {
  if (!path || !*path || strlen(path) > 3500 || !validate_game(g)) {
    fprintf(stderr, "Save refused: game state is invalid.\n");
    return false;
  }
  World *w = &g->w;
  uint32_t chunks = w->archived;
  for (Chunk *c = w->head; c; c = c->next) {
    if (!(c->dirty || c->awake || c->pending)) continue;
    chunks++;
    if (raw && !c->packed) (*raw)++;
  }
  if (chunks > SAVE_MAX_CHUNKS) {
    fprintf(stderr, "Save refused: more than %d changed chunks.\n", SAVE_MAX_CHUNKS);
    return false;
  }
  SaveHeader h = {0};
  h.version = SAVE_VERSION;
  h.endian = 0x01020304;
  h.cell_size = sizeof(Cell);
  h.bool_size = sizeof(bool);
  h.material_count = MAT_COUNT;
  h.item_count = ITEM_COUNT;
  h.tech_count = TECH_COUNT;
  h.progress_size = sizeof(Progress);
  h.robot_size = sizeof(Robot);
  h.building_size = sizeof(Building);
  h.job_size = sizeof(Job);
  h.mark_size = sizeof(Mark);
  h.used = (uint32_t)g->s.used;
  h.job_count = (uint32_t)g->s.job_count;
  h.terrain = (uint32_t)w->terrain;
  h.gravity = (uint32_t)w->gravity;
  h.tick = w->tick;
  h.frame = w->frame;
  h.pollution = (uint32_t)w->pollution;
  h.observed_size = MAT_COUNT;
  h.chunk_count = chunks;
  h.changed = w->changed;
  h.transitions = w->transitions;
  h.seed = w->seed;
  *header = h;
  return true;
}

// Retain the previous format before the first save with a newer writer.
// Files are replaced by rename, never edited in place, so a sibling hard
// link preserves even a multi-gigabyte world without another full copy.
static bool keep_older_save(const char *path) {
  struct stat st;
  if (lstat(path, &st) != 0) return errno == ENOENT;
  if (!S_ISREG(st.st_mode)) return false;
  if (st.st_size < (off_t)(sizeof(magic) + sizeof(uint32_t))) return true;
  FILE *f = fopen(path, "rb");
  if (!f) return false;
  unsigned char tag[sizeof(magic)];
  uint32_t version = 0;
  bool ok = fread(tag, sizeof(tag), 1, f) == 1 && fread(&version, sizeof(version), 1, f) == 1;
  fclose(f);
  if (!ok) return false;
  if (memcmp(tag, magic, sizeof(tag)) != 0 || version == SAVE_VERSION) return true;
  if (version > SAVE_VERSION) {
    fprintf(stderr, "Cannot replace a world from a newer version of Starfall.\n");
    return false;
  }
  for (int i = 0; i < 1000; i++) {
    char name[4096];
    if (!i) snprintf(name, sizeof(name), "%s.v%u.bak", path, version);
    else snprintf(name, sizeof(name), "%s.v%u.%d.bak", path, version, i);
    if (link(path, name) == 0) return true;
    if (errno != EEXIST) return false;
    struct stat old;
    if (!lstat(name, &old) && st.st_dev == old.st_dev && st.st_ino == old.st_ino) return true;
  }
  return false;
}

static bool write_save(World *w, State *state, int *docks, SaveHeader h, const char *path) {
  char temp[4096];
  int z = snprintf(temp, sizeof(temp), "%s.tmp.XXXXXX", path);
  if (z < 0 || (size_t)z >= sizeof(temp)) {
    fprintf(stderr, "Save path is too long.\n");
    return false;
  }
  int fd = mkstemp(temp);
  if (fd < 0) {
    fprintf(stderr, "Cannot create save beside %s: %s\n", path,
            strerror(errno));
    return false;
  }
  FILE *f = fdopen(fd, "wb");
  if (!f) {
    fprintf(stderr, "Cannot open temporary save: %s\n", strerror(errno));
    close(fd);
    unlink(temp);
    return false;
  }
  Stream s = {.f = f, .crc = crc32(0L, Z_NULL, 0), .ok = true};
  transfer(&s, (void *)magic, sizeof(magic), true);
  record(&s, &h, sizeof(h), true);
  record(&s, &state->p, sizeof(state->p), true);
  record(&s, &state->bot, sizeof(state->bot), true);
  record(&s, &state->used, sizeof(state->used), true);
  record(&s, state->buildings, (size_t)state->used * sizeof(Building), true);
  record(&s, &state->job_count, sizeof(state->job_count), true);
  record(&s, state->jobs, (size_t)state->job_count * sizeof(Job), true);
  record(&s, state->marks, sizeof(state->marks), true);
  // A loaded crew may be flying past the nearest depot to avoid a brownout.
  record(&s, docks, MAX_MARKS * sizeof(*docks), true);
  record(&s, &state->target_item, sizeof(state->target_item), true);
  record(&s, &state->target_tech, sizeof(state->target_tech), true);
  record(&s, &state->achievements, sizeof(state->achievements), true);
  record(&s, w->observed, sizeof(w->observed), true);
  uLong bound = compressBound(sizeof(Cell) * AREA);
  unsigned char *packed = malloc(bound);
  if (!packed) s.ok = false;
  Chunk *live = w->head;
  int row = 0;
  uint32_t written = 0;
  while (s.ok && (live || row < w->stored)) {
    Chunk disk, *c;
    if (live) {
      c = live;
      live = live->next;
      if (!(c->dirty || c->awake || c->pending)) continue;
    } else {
      const DiskPage *p = &w->directory[row++];
      if (!p->length) continue;
      disk = (Chunk){.x=p->x, .y=p->y, .awake=p->awake, .pending=p->pending,
                     .packed=true, .length=p->length, .capacity=p->length,
                     .offset=p->offset, .checksum=p->checksum};
      c = &disk;
    }
    uint32_t length = 0;
    if (!world_pack(w, c, packed, &length) || length > bound) {
      s.ok = false;
      break;
    }
    uint32_t checksum = c->packed ? c->checksum : (uint32_t)crc32(0L, packed, length);
    record(&s, &c->x, sizeof(c->x), true);
    record(&s, &c->y, sizeof(c->y), true);
    record(&s, &c->awake, sizeof(c->awake), true);
    record(&s, &c->pending, sizeof(c->pending), true);
    record(&s, &length, sizeof(length), true);
    record(&s, &checksum, sizeof(checksum), true);
    if (s.ok) transfer(&s, packed, length, true);
    written++;
  }
  if (written != h.chunk_count) s.ok = false;
  free(packed);
  uint32_t final_crc = (uint32_t)s.crc;
  bool ok = s.ok &&
            fwrite(&final_crc, 1, sizeof(final_crc), f) == sizeof(final_crc) &&
            fflush(f) == 0 && fsync(fileno(f)) == 0;
  if (fclose(f) != 0)
    ok = false;
  if (ok && !keep_older_save(path)) ok = false;
  if (ok && rename(temp, path) != 0) {
    fprintf(stderr, "Cannot replace save %s: %s\n", path, strerror(errno));
    ok = false;
  }
  if (!ok) {
    fprintf(stderr,
            "Could not complete save %s. The previous save is unchanged.\n",
            path);
    unlink(temp);
    return false;
  }
  return true;
}

// The worker owns every byte it reads. Only the compressed cache file is
// shared, via a duplicate descriptor and read-only, pinned byte ranges.
// The foreground game can continue to edit, evict and reload those pages.
typedef struct {
  SaveHeader h;
  State state;
  int docks[MAX_MARKS];
  World pages;
  Chunk *index;
  Cell *cells;
  char path[3501];
} SaveImage;

struct SaveTask {
  pthread_t thread;
  atomic_bool done;
  bool ok, cache_error;
  SaveImage *image;
};

static void release_image(SaveImage *im) {
  if (!im) return;
  if (im->pages.cache) fclose(im->pages.cache);
  free(im->pages.directory);
  free(im->index);
  free(im->cells);
  free(im);
}

static bool snapshot(Game *g, const char *path, SaveImage *im) {
  size_t raw = 0;
  if (!prepare_save(g, path, &im->h, &raw)) return false;
  strcpy(im->path, path);
  State *s = &im->state, *src = &g->s;
  s->p = src->p;
  s->bot = src->bot;
  s->used = src->used;
  memcpy(s->buildings, src->buildings, (size_t)s->used * sizeof(Building));
  s->job_count = src->job_count;
  memcpy(s->jobs, src->jobs, (size_t)s->job_count * sizeof(Job));
  memcpy(s->marks, src->marks, sizeof(s->marks));
  s->target_item = src->target_item;
  s->target_tech = src->target_tech;
  s->achievements = src->achievements;
  memcpy(im->docks, g->wing_dock, sizeof(im->docks));
  memcpy(im->pages.observed, g->w.observed, sizeof(im->pages.observed));
  if (!im->h.chunk_count) return true;
  uint32_t live = im->h.chunk_count - g->w.archived;
  if (live) im->index = calloc(live, sizeof(Chunk));
  if (raw) im->cells = malloc(raw * AREA * sizeof(Cell));
  if ((live && !im->index) || (raw && !im->cells)) return false;
  if (g->w.archived) {
    size_t n = (size_t)g->w.stored * sizeof(DiskPage);
    im->pages.directory = malloc(n);
    if (!im->pages.directory) return false;
    memcpy(im->pages.directory, g->w.directory, n);
    im->pages.stored = g->w.stored;
  }
  if (raw < im->h.chunk_count) {
    if (!g->w.cache) return false;
    int fd = dup(fileno(g->w.cache));
    if (fd < 0) return false;
    im->pages.cache = fdopen(fd, "rb");
    if (!im->pages.cache) {
      close(fd);
      return false;
    }
  }
  uint32_t count = 0;
  Cell *cells = im->cells;
  Chunk **tail = &im->pages.head;
  for (Chunk *c = g->w.head; c; c = c->next) {
    c->pinned = false;
    if (!(c->dirty || c->awake || c->pending)) continue;
    Chunk *next = &im->index[count++];
    next->x = c->x;
    next->y = c->y;
    next->awake = c->awake;
    next->pending = c->pending;
    next->dirty = c->dirty;
    if (c->packed) {
      next->packed = c->pinned = true;
      next->offset = c->offset;
      next->capacity = c->capacity;
      next->length = c->length;
      next->checksum = c->checksum;
    } else {
      if (!c->c) return false;
      next->c = cells;
      memcpy(cells, c->c, AREA * sizeof(Cell));
      cells += AREA;
    }
    *tail = next;
    tail = &next->next;
  }
  return count == live;
}

static void *write_snapshot(void *arg) {
  struct SaveTask *task = arg;
  SaveImage *im = task->image;
  task->ok = write_save(&im->pages, &im->state, im->docks, im->h, im->path);
  task->cache_error = im->pages.io_error;
  release_image(im);
  atomic_store_explicit(&task->done, true, memory_order_release);
  return NULL;
}

bool start_autosave(Game *g, const char *path) {
  if (!g || g->saving || g->w.io_error) return false;
  struct SaveTask *task = calloc(1, sizeof(*task));
  if (!task) return false;
  atomic_init(&task->done, false);
  task->image = calloc(1, sizeof(SaveImage));
  if (!task->image || !snapshot(g, path, task->image) ||
      pthread_create(&task->thread, NULL, write_snapshot, task) != 0) {
    release_image(task->image);
    free(task);
    return false;
  }
  g->saving = task;
  g->w.saving = true;
  return true;
}

enum SaveResult finish_autosave(Game *g, bool wait) {
  struct SaveTask *task = g ? g->saving : NULL;
  if (!task) return SAVE_IDLE;
  if (!wait && !atomic_load_explicit(&task->done, memory_order_acquire)) return SAVE_BUSY;
  pthread_join(task->thread, NULL);
  enum SaveResult result = task->ok ? SAVE_DONE : SAVE_FAILED;
  if (task->cache_error) g->w.io_error = true;
  g->w.saving = false;
  g->saving = NULL;
  free(task);
  return result;
}

bool save_game(Game *g, const char *path) {
  finish_autosave(g, true);
  SaveHeader h;
  return g && !g->w.io_error && prepare_save(g, path, &h, NULL) &&
         write_save(&g->w, &g->s, g->wing_dock, h, path);
}

bool load_game(Game *g, const char *path) {
  if (!g || !path || !*path || strlen(path) > 3500)
    return false;
  finish_autosave(g, true);
  FILE *f = fopen(path, "rb");
  if (!f) {
    fprintf(stderr, "Cannot open save %s: %s\n", path, strerror(errno));
    return false;
  }
  struct stat st;
  if (fstat(fileno(f), &st) != 0 || st.st_size < 0 ||
      (uint64_t)st.st_size > SAVE_MAX_BYTES) {
    fprintf(stderr, "Save has an invalid or excessive file size.\n");
    fclose(f);
    return false;
  }
  Game *tmp = calloc(1, sizeof(*tmp));
  if (!tmp) {
    fclose(f);
    return false;
  }
  Stream s = {.f = f, .crc = crc32(0L, Z_NULL, 0), .ok = true};
  unsigned char got_magic[8] = {0};
  SaveHeader h = {0};
  transfer(&s, got_magic, sizeof(got_magic), false);
  record(&s, &h, sizeof(h), false);
  bool initial = h.version == 1 && h.progress_size == offsetof(Progress,mark_radius);
  bool second = h.version == 2 && h.progress_size == offsetof(Progress,belt_ore);
  bool third = h.version == 3 && h.progress_size == offsetof(Progress,wing_power);
  bool fourth = h.version == 4 && h.progress_size == offsetof(Progress,ground_moves);
  bool fifth = h.version == 5 && h.progress_size == offsetof(Progress,ground_moves);
  bool sixth = h.version == 6 && h.progress_size == offsetof(Progress,mine_rules);
  bool seventh = h.version == 7 && h.progress_size == offsetof(Progress,dawn);
  bool eighth = h.version == 8 && h.progress_size == offsetof(Progress,convoy);
  bool ninth = h.version == 9 && h.progress_size == offsetof(Progress,studies);
  bool tenth = h.version == 10 && h.progress_size == offsetof(Progress,reserve_steam);
  bool eleventh = h.version == 11 && h.progress_size == offsetof(Progress,helios);
  bool twelfth = h.version == 12 && h.progress_size == offsetof(Progress,yard);
  bool current = (h.version == SAVE_VERSION || h.version == 13) && h.progress_size == sizeof(Progress);
  if (!s.ok || memcmp(got_magic, magic, sizeof(magic)) ||
      (!initial && !second && !third && !fourth && !fifth && !sixth && !seventh && !eighth && !ninth && !tenth && !eleventh && !twelfth && !current) || h.endian != 0x01020304 ||
      h.cell_size != sizeof(Cell) || h.bool_size != sizeof(bool) ||
      h.material_count != MAT_COUNT || h.item_count != ITEM_COUNT ||
      h.tech_count != TECH_COUNT ||
      h.robot_size != sizeof(Robot) || h.building_size != sizeof(Building) ||
      h.job_size != sizeof(Job) || h.mark_size != sizeof(Mark) ||
      h.used > MAX_BUILDINGS || h.job_count > MAX_TASKS || h.terrain > EMPTY ||
      (int32_t)h.gravity < -1 || (int32_t)h.gravity > 2 || h.observed_size != MAT_COUNT ||
      h.chunk_count > SAVE_MAX_CHUNKS) {
    fprintf(stderr, "Save is incompatible or has an invalid header.\n");
    goto fail;
  }
  world_init(&tmp->w, h.seed, (int)h.terrain);
  tmp->w.gravity = (int32_t)h.gravity;
  tmp->w.tick = h.tick;
  tmp->w.frame = h.frame ? h.frame : 1;
  tmp->w.pollution = (int32_t)h.pollution;
  tmp->w.changed = h.changed;
  tmp->w.transitions = h.transitions;
  record(&s, &tmp->s.p, h.progress_size, false);
  record(&s, &tmp->s.bot, sizeof(tmp->s.bot), false);
  int used = 0, jobs = 0;
  record(&s, &used, sizeof(used), false);
  if (used < 0 || used > MAX_BUILDINGS || used != (int)h.used) {
    fprintf(stderr, "Save building count does not match its header.\n");
    goto fail;
  }
  tmp->s.used = used;
  record(&s, tmp->s.buildings, (size_t)used * sizeof(Building), false);
  record(&s, &jobs, sizeof(jobs), false);
  if (jobs < 0 || jobs > MAX_TASKS || jobs != (int)h.job_count) {
    fprintf(stderr, "Save job count does not match its header.\n");
    goto fail;
  }
  tmp->s.job_count = jobs;
  record(&s, tmp->s.jobs, (size_t)jobs * sizeof(Job), false);
  record(&s, tmp->s.marks, sizeof(tmp->s.marks), false);
  int docks[MAX_MARKS];
  if (current || twelfth || eleventh || tenth || ninth || eighth || seventh || sixth || fifth) record(&s, docks, sizeof(docks), false);
  record(&s, &tmp->s.target_item, sizeof(tmp->s.target_item), false);
  record(&s, &tmp->s.target_tech, sizeof(tmp->s.target_tech), false);
  record(&s, &tmp->s.achievements, sizeof(tmp->s.achievements), false);
  record(&s, tmp->w.observed, sizeof(tmp->w.observed), false);
  if (s.ok)
    for (int i = 0; i < MAT_COUNT; i++)
      if (tmp->w.observed[i] > 1) {
        s.ok = false;
        break;
      }
  unsigned char *packed = malloc(compressBound(sizeof(Cell) * AREA));
  if (!packed) s.ok = false;
  for (uint32_t i = 0; s.ok && i < h.chunk_count; i++) {
    Pos x, y;
    uint64_t awake, pending;
    uint32_t length, checksum;
    record(&s, &x, sizeof(x), false);
    record(&s, &y, sizeof(y), false);
    record(&s, &awake, sizeof(awake), false);
    record(&s, &pending, sizeof(pending), false);
    record(&s, &length, sizeof(length), false);
    record(&s, &checksum, sizeof(checksum), false);
    if (!s.ok)
      break;
    if (length == 0 || length > compressBound(sizeof(Cell) * AREA) ||
        s.bytes + length + sizeof(uint32_t) > (uint64_t)st.st_size) {
      s.ok = false;
      break;
    }
    transfer(&s, packed, length, false);
    if (s.ok && (uint32_t)crc32(0L, packed, length) != checksum)
      s.ok = false;
    if (s.ok) {
      ++tmp->w.frame;
      if (!world_unpack(&tmp->w, x, y, awake, pending, packed, length))
        s.ok = false;
    }
    if (s.ok) world_trim(&tmp->w, 128);
    if (tmp->w.io_error) s.ok = false;
  }
  free(packed);
  uint32_t stored_crc = 0;
  if (s.ok &&
      fread(&stored_crc, 1, sizeof(stored_crc), f) != sizeof(stored_crc))
    s.ok = false;
  if (s.ok && (uint32_t)s.crc != stored_crc)
    s.ok = false;
  if (s.ok && (fgetc(f) != EOF || ferror(f)))
    s.ok = false;
  fclose(f);
  f = NULL;
  if (!s.ok) {
    fprintf(
        stderr,
        "Save is truncated, corrupt, or contains an invalid world chunk.\n");
    goto fail_closed;
  }
  if (!validate_game(tmp)) {
    fprintf(stderr, "Save contains invalid game state.\n");
    goto fail_closed;
  }
  // Earlier versions let the global queue reserve a local machine.
  // Release the reservation, never the escrow or work already completed.
  // Keep interrupted orders visible and cancellable in Craft.
  if (h.version < 14) {
    tmp->legacy_orders = tmp->s.p.order_count > 0;
    for (int i = 0; i < tmp->s.job_count; i++) {
      Job *j = tmp->s.jobs + i;
      if (j->station >= 0) {
        tmp->s.buildings[j->station].status = IDLE;
        j->station = -1;
      }
      for (int k = j->step; k < j->count; k++)
        if (recipes[j->steps[k].recipe].machine) tmp->legacy_orders = true;
    }
  }
  // Paging advanced the residence clock only to evict old input rows.
  // Restore the recorded frame so loads never advance the world clock.
  tmp->w.frame = h.frame ? h.frame : 1;
  for (Chunk *c = tmp->w.head; c; c = c->next) c->seen = tmp->w.frame;
  tmp->w.creative=tmp->s.p.sandbox;
  tmp->network_count = 0;
  tmp->power_dirty = true;
  tmp->fx_head = 0;
  tmp->silent=g->silent;
  tmp->focus_rx=340;tmp->focus_ry=213;
  rebuild_sites(tmp);
  if (current || twelfth || eleventh || tenth || ninth || eighth || seventh || sixth || fifth) restore_wing_depots(tmp, docks);
  game_free(g);
  *g = *tmp;
  free(tmp);
  return true;
fail:
  fclose(f);
fail_closed:
  world_free(&tmp->w);
  free(tmp);
  return false;
}
