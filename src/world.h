#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#define COUNT(a) ((int)(sizeof(a)/sizeof((a)[0])))
typedef int64_t Pos;
typedef uint32_t Color;
typedef uint16_t Id;
typedef struct { Pos x,y; } Point;
static inline int min_i(int a,int b){return a<b?a:b;}
static inline int max_i(int a,int b){return a>b?a:b;}
static inline int bound(int x,int lo,int hi){return min_i(hi,max_i(x,lo));}
static inline double clamp(double x,double lo,double hi){return x<lo?lo:x>hi?hi:x;}
static inline Pos div_floor(Pos a,int b){return a/b-(a%b<0);}
static inline int mod(Pos a,int b){return (int)((a%b+b)%b);}
static inline uint32_t scramble(uint32_t s){
    s ^= s>>16; s*=0x7feb352dU; s ^= s>>15; s*=0x846ca68bU; return s^(s>>16);
}
static inline uint32_t hash2(Pos x,Pos y,uint32_t seed){
    uint64_t a=(uint64_t)x*0x9e3779b185ebca87ull;
    uint64_t b=(uint64_t)y*0xc2b2ae3d27d4eb4full;
    uint64_t v=(a^(b>>31))+(b^(a>>33));
    return scramble((uint32_t)(v>>32)^(uint32_t)v^seed);
}
static inline double unit(uint32_t x){return (double)x/4294967296.;}

enum State {SOLID, POWDER, LIQUID, GAS, ENERGY, STATE_COUNT};
enum Property {
  SOFT=1, FUEL=2, LIT=4, WET=8, STICKY=16, FADES=32, FLASH=64,
  HOT=128, COLD=256, WIRE=512, MAGNETIC=1024, PULSE=2048, FIELD=4096,
  PROOF=8192, WINDOW=16384, TOXIC=32768, PLANT=65536, LIFE=131072, RISES=262144,
  METAL=524288, VEIN=1048576
};
enum Matter {
#define M(key,...) M_##key,
#include "matter.def"
#undef M
#define E(key,...) M_##key##_ORE,M_##key##_GRIT,M_##key##_PURE,M_##key##_DUST,M_##key,M_##key##_MELT,M_##key##_GAS,
#define A(key,...) M_##key##_DUST,M_##key,M_##key##_MELT,M_##key##_GAS,
#include "metals.def"
#undef A
#undef E
    MAT_COUNT
};
typedef struct {
    const char *name;
    Color color;
    int state, density, hardness, conduction, temp, flags;
    int freeze, melt; // thresholds. Disabled when the product is air.
    Id cold, hot, base;
} Material;
typedef struct {Id metal,ore,mixA,mixB; int tier;} Element;
typedef struct {Id a,b,outA,outB; int heat, odds, minimum;} Reaction;
extern Material mat[MAT_COUNT];
extern const char *states[];
extern const Element elements[];
extern const int element_count;
extern Reaction reactions[512];
extern int reaction_count;
extern int16_t contact[MAT_COUNT][MAT_COUNT];
void define_matter(void);
const char *behavior(Id id);
static inline bool has(Id id,int flags){return (mat[id].flags&flags)!=0;}
static inline bool fluid(Id id){return mat[id].state==GAS || mat[id].state==LIQUID;}
static inline bool rigid(Id id){return mat[id].state==SOLID;}
static inline bool loose(Id id){return mat[id].state==POWDER || mat[id].state==LIQUID;}
static inline bool diggable(Id id,int tier){return id && mat[id].hardness<=tier && id!=M_FRAME;}

typedef struct {
    Id id;
    int16_t t;
    uint8_t aux; // pulse and refractory time, or lifetime / growth
    int8_t vx,vy;
    uint8_t age;
} Cell;
_Static_assert(sizeof(Cell)==8,"The world format requires eight-byte cells");
static inline Cell cell(Id id){return (Cell){.id=id,.t=mat[id].temp};}
// Static ore never ages. Reserve this value for material already in the
// supply chain, so a placed or copied vein cannot pay a local mining quota.
enum { REDEPOSITED_ORE=UINT8_MAX };
static inline Cell deposited(Cell c){
    if(has(c.id,VEIN))c.age=REDEPOSITED_ORE;
    return c;
}
static inline Cell heated(Id id,int t){return (Cell){.id=id,.t=bound(t,-273,9000)};}
enum { CH=64, AREA=CH*CH, TILE=16, HASH_SIZE=8192, MAX_BURSTS=128 };
#define LIMIT ((Pos)1<<48)
typedef struct Chunk Chunk;
struct Chunk {
    Pos x,y; // chunk coordinates, never pixels
    Chunk *hash_next, *prev, *next;
    Cell *c;
    uint64_t awake, pending;
    uint32_t seen,anchor,epoch;
    uint64_t *moved, *frozen; // Resident only. Rebuilt every tick.
    bool dirty;  // Edited cells must be included in every save.
    bool packed; // The cache slot contains the current cells.
    uint32_t length, capacity, checksum;
    // At most one old disk slot is pinned while an autosave reads it.
    uint32_t spare_capacity,row;
    int64_t spare_offset;
    bool pinned;
    uint8_t sunlight[AREA/(TILE*TILE)]; // Exact solar transmission while evicted
    int64_t offset;
};
// One contiguous row per reusable disk slot. A zero length means the
// live resident page owns the current state, or nothing needs saving.
typedef struct {
    Pos x,y;
    uint64_t awake,pending;
    int64_t offset;
    uint32_t length,checksum;
} DiskPage;
typedef struct { Pos x,y; int size; Color color; } Burst;
enum Terrain { PLANET, FLAT, EMPTY };
// Transient, read-only observations. A paused cell cannot emit a pulse even
// if the world clock is at a multiple of its programmed period.
enum { MAX_PROBES=4 };
typedef struct {
    Pos x[MAX_PROBES],y[MAX_PROBES];
    unsigned enabled,high;
} PulseSamples;
// Collision distinguishes the natural tips of leaves from turf and from
// placed blocks of the same material. Only the pages at the robot are needed.
typedef struct {
    Pos x,y;
    bool valid;
    uint64_t grass[CH],honey[CH],root[CH];
} FloraPage;
typedef struct {
    uint32_t seed, tick, frame;
    int terrain, gravity;
    Chunk **table,*head,*tail,*last;
    int buckets,capacity;
    FILE *cache;
    uint8_t *cache_buf;
    int64_t cache_end;
    DiskPage *directory;
    int rows, archived;
    int resident, total, stored, active_blocks, active_cells;
    bool io_error,creative,saving;
    Burst bursts[MAX_BURSTS];
    int burst_count;
    uint64_t changed, transitions;
    int pollution;
    uint8_t observed[MAT_COUNT];
    PulseSamples pulses;
    FloraPage flora[4];
} World;
enum Region {GARDEN, DUNES, FROST, FEN, CINDER, REEF, SPIRES, RUINS, BIOMES};
enum {TIERS=8};
static inline int ore_load(int tier){
    static const int cells[TIERS]={2,4,6,10,14,20,36,48};
    return cells[bound(tier,0,TIERS-1)];
}
extern const int depths[TIERS];
extern const char *strata[TIERS], *biomes[BIOMES];
int biome(uint32_t seed,Pos x);
int layer(Pos y);
int ambient(Pos y);
int surface(uint32_t seed,Pos x);
bool natural_plant(World *w,Pos x,Pos y,Id id);
void generate(World *w,Chunk *chunk);
void world_init(World *w,uint32_t seed,int terrain);
void world_free(World *w);
Chunk *chunk_at(World *w,Pos x,Pos y);
void world_area(World *w,Pos left,Pos top,int width,int height);
void world_trim(World *w,int budget);
void world_maintain(World *w);
bool world_pack(World *w,Chunk *ch,void *out,uint32_t *len);
bool world_unpack(World *w,Pos x,Pos y,uint64_t awake,uint64_t pending,const void *data,uint32_t length);
static inline Chunk *at(World *w,Pos x,Pos y){
    Chunk *a=w->last;
    Pos cx=div_floor(x,CH),cy=div_floor(y,CH);
    if(a && a->x==cx && a->y==cy){a->seen=w->frame;return a;}
    return chunk_at(w,cx,cy);
}
static inline int index_in(Pos x,Pos y){return ((int)y&63)*64+((int)x&63);}
static inline uint64_t block_bit(Pos x,Pos y){return 1ull<<(((int)y&56)+(((int)x&63)>>3));}
static inline Cell read_cell(World *w,Pos x,Pos y){return at(w,x,y)->c[index_in(x,y)];}
static inline Id matter(World *w,Pos x,Pos y){return read_cell(w,x,y).id;}
void wake(World *w,Pos x,Pos y);
void put(World *w,Pos x,Pos y,Cell v);
void rect_cells(World *w,Pos x,Pos y,int dx,int dy,Id m);
void line_cells(World *w,Pos x,Pos y,Pos x1,Pos y1,int radius,Id m);
void burst(World *w,Pos x,Pos y,int radius,Color color);
void impulse(World *w,Pos x,Pos y,int radius,int force);
void sim_tick(World *w,Pos focus_x,Pos focus_y,int rx,int ry);
void sim_anchor(World *w,Pos x,Pos y);
void tick_clock(World *w);

bool terrain_source(Id id,Point *out);
const Chunk *world_probe(const World *w,Pos cx,Pos cy);
