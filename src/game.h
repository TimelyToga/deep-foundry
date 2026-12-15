#pragma once
#include "catalog.h"

enum { MAX_BUILDINGS=65536, SITE_BUCKETS=131072, STOCK=12, MAX_TASKS=48, MAX_FX=2048, MAX_MARKS=12, LOG_N=6 };
enum Status { IDLE, WORKING, NO_INPUT, FULL, NO_POWER, PAUSED, NEED_ROOM, OVERHEAT, WRONG_MATERIAL };
enum { BATCH=999, STATION_INPUTS_END=8 };
// Production machines start in local mode. A recipe number pins one
// method. Only an explicit Dispatch link lets a paid job use this site.
enum { STATION_DISPATCH=-2, STATION_INPUTS=-1 };
typedef struct {
    Pos x,y; // WORLD CELL coords of top left. Multiples of TILE.
    int kind,dir; // 0 right, 1 down, 2 left, 3 up. kind 0 = unused.
    int level; // overclock setting 0..3
    int recipe; // STATION_INPUTS, STATION_DISPATCH or a catalog index
    Id filter;
    bool disabled,ghost;
    Stack slots[STOCK]; // local storage. Pullers can take completed products.
    Stack cargo;
    int progress, target;
    union { int fuel; int service_time; }; // Independent of the normal depot transfer clock.
    int energy, signal;
    union { int counter; int tender; }; // B_DEPOT stores its fuel service setting here.
    int status, network, fraction; // satisfaction 0..100
    uint64_t made;
} Building;
enum {MAX_TARGETS=24, PROJECTS=8};
typedef struct {
    int recipe,target; // Final recipe and number of units to maintain
    int paused;
} Order;
typedef struct {
    int crew,moves; // max crew, signed limit per new ground run. Zero crew disables.
    int once; // pause the order when this much stock is actually in the pack
} MineRule;
typedef struct {
    const char *name,*task,*reward;
    int goal,extra;
    Stack cost[2];
} Project;
extern const Project projects[PROJECTS];
typedef struct {
    Id raw; // Physical cell to extract. mined(raw) goes in the depot.
    int drones,hold,goal; // 0 goal means fill available pack space.
    int charge,cargo,travel,flight; // charge in cuts, travel in work cycles
    int cursor,scanned; // total cells in the last search without a hit
    Point source; // last launch location
    uint64_t recovered;
} Wing;
enum { SHIP_TYPES=4, SHIP_RANKS=8 };
typedef struct {
    int commissioned[SHIP_TYPES];
    int cargo[SHIP_TYPES][4],freight[SHIP_TYPES];
    int64_t work[SHIP_TYPES];
    int active,flight,launch_left;
} Starport;
enum { HELIOS_WATTS=4096, HELIOS_SECONDS=60, HELIOS_WORK=HELIOS_SECONDS*3000,
       HELIOS_ORE=32768, HELIOS_BATCHES=256 };
typedef struct {
    int paid,running,work; // Four first-system relays. Work advances at the weakest grid's rate.
    int overdrive,credit;
    uint64_t batches; // Extra, fully supplied production batches.
    int depot[SHIP_TYPES]; // Slot + 1, revalidated each powered tick.
} Helios;
typedef struct {
    int left[SHIP_TYPES],next,running;
} Convoy;
enum { YARD_PARTS=1, YARD_INPUTS=2, YARD_ORE=4, YARD_ALL=7 };
typedef struct {
    int mode,crews,size,west; // zero size and crew count use the queue defaults
    int relays; // Exact set of Helios installations approved with this queue.
    int ore_marks,input_marks; // only while a finite order is in the field
    int outposts; // remaining solar deliveries authorized for this queue
    uint64_t groups,jobs,inputs; // lifetime paid orders of each kind
} YardSupply;
typedef struct {
    int goal,running,craft,managed,credit;
} Studies;
// Independent, paid restoration work. A completed system stays lit when
// the player commissions another voyage. Each verified cut is spent once.
typedef struct {
    int system,primed,paid,restored,active;
    int left[4];
    uint64_t cuts[4];
} Dawn;
typedef struct {
    int amount[ITEM_COUNT];
    bool seen[ITEM_COUNT],tech[TECH_COUNT];
    uint64_t harvested[ITEM_COUNT],made[ITEM_COUNT];
    uint64_t line_made[ITEM_COUNT],drilled,delivered,folded,conveyed;
    Order orders[MAX_TARGETS];
    int order_count,dispatch_next,shipments_left,fold_charge;
    uint64_t shipments;
    int tier, research, research_left, mastered;
    bool sandbox, won;
    uint64_t elapsed;
    int dives, discovered;
    int furthest;
    int orbital[4]; // orbital infrastructure paid for after the signal
    uint64_t cargo_sent;
    int launch, launch_left, transport_cooldown, drill_charge;
    int scenario; // -1 open world, otherwise a stable laboratory index
    int64_t cam_x,cam_y;
    int cam_zoom;
    int hot_type[10],hot_id[10];
    // V2 appends to the first release so old checkpoints still load.
    Pos mark_radius[MAX_MARKS];
    char mark_name[MAX_MARKS][24];
    bool discard_excess[MAT_COUNT];
    int beacon_mask, path_to, tuned_mask;
    Point relay[TIERS];
    uint64_t rides;
    uint8_t wanted[MAX_BUILDINGS/4]; // 2 bits per site, cleared after the last paid upgrade
    int excavation_credit;
    uint64_t cleared_sites;
    Wing wings[MAX_MARKS];
    uint64_t drone_ore;
    // V3. Every ore counter is credited at extraction, before transport.
    uint64_t belt_ore[8];
    Pos belt_sector,crown_sector;
    int belt_target,crown_mask,crown_project,crown_left;
    uint64_t belt_flights;
    int auto_supply,supply_cursor;
    int manifest_kind,manifest_id,manifest_level,manifest_auto;
    int manifest_mine; // 0 off, 1 estimated shortages, 2 at least 128 per ground run
    // Zero maintains stock, positive counts the units still to be delivered,
    // -1 waits for pack space to return the crew after a one-time order.
    int wing_lot[MAX_MARKS];
    int wing_step[MAX_MARKS]; // opt-in belt route, -1 west or +1 east
    int guide_marks;
    int reserve_packs;
    Starport port;
    // V4. Hundredths of a powered tick, below two full service periods.
    int wing_power[MAX_MARKS];
    // V6. Signed limits for paid ground exploration. No new charges on
    // older worlds. A remembered automatic site is not a second waypoint.
    int ground_moves[MAX_MARKS],manifest_moves;
    Point ground_site[MAT_COUNT];
    int ground_radius[MAT_COUNT];
    // V7. Keep the original Order layout intact for earlier expeditions.
    _Alignas(uint64_t) MineRule mine_rules[MAX_TARGETS];
    int mine_next;
    _Alignas(uint64_t) Dawn dawn;
    _Alignas(uint64_t) Convoy convoy;
    _Alignas(uint64_t) Studies studies;
    // V11. New automation is off until explicitly requested.
    _Alignas(uint64_t) int reserve_steam;
    int bore_freight,freight_cursor,study_mine;
    int refinery_guard,keep_hub_crew;
    uint64_t bore_shipped,bore_shipping_steam;
    // V12. First-system relays and prepaid parallel production.
    Helios helios;
    // V13. Starport orders never own the player's current manifest.
    _Alignas(uint64_t) YardSupply yard;
} Progress;
typedef struct {
    double x,y,vx,vy; // Feet center
    float hp,jet,shield;
    int facing,damage,flight,tool,grounded;
    double gait;
} Robot;
typedef struct {
    int recipe, remaining; // requested recipe and its unfinished batches
    int ticks, station; // current batch, -1 for handwork or waiting for a station
    int power, step, count;
    struct { int recipe, batches, keep_out, keep_by; } steps[1024];
    int held[ITEM_COUNT]; // paid ingredients and completed parts still needed
} Job;
typedef struct {Pos x,y; bool active;} Mark;
typedef struct {
    Progress p;
    Robot bot;
    Building buildings[MAX_BUILDINGS];
    int used;
    Job jobs[MAX_TASKS];
    int job_count;
    Mark marks[MAX_MARKS];
    int target_item, target_tech;
    uint64_t achievements;
} State;
typedef struct { int generated, demand, battery, capacity, percent, port, rated, lift, links, deficit; bool energized; } Network;
typedef struct {
    double x,y;
    float vx,vy,life,total;
    Color color;
    int kind;
} Fx;
typedef struct {char text[144]; int ticks; Color color;} Log;
typedef struct {
    World w;
    State s;
    Network networks[MAX_BUILDINGS+1];
    int network_count;
    struct Factory *factory;
    struct SaveTask *saving;
    int site_head[SITE_BUCKETS],site_next[MAX_BUILDINGS],placed[B_COUNT],free_hint;
    int full_warning, logistics_tick;
    Id drill_full;  // The first blocked material in the most recent drill stroke
    int drill_warning;
    bool rubble_trip,rubble_deep; // One descent, manual drill only. Never saved.
    int plans,excavations,upgrades,next_plan,upgrade_cursor;
    Pos view_x,view_y;
    bool remote_view,auto_cell;
    bool legacy_orders; // Show instructions once after loading a pre-link world.
    bool power_dirty;
    Fx fx[MAX_FX];
    int fx_head;
    Log log[LOG_N];
    bool silent;
    int victory, new_tier, last_sound;
    int focus_rx,focus_ry;
    int order_status[MAX_TARGETS];
    Id order_blocked[MAX_TARGETS];
    int supply_status,supply_recipe;
    int manifest_status,manifest_recipe;
    const char *mining_hold,*stock_hold[MAX_TARGETS];
    const char *study_hold,*freight_hold;
    char yard_parts[132],yard_ore[132];
    int study_item,study_station,study_fix;
    int freight_assembler,freight_scan,freight_ticks,freight_count,freight_stops[64];
    int freight_idle,freight_last;
    uint64_t drone_packs,shipping_packs; // session telemetry, never used to grant credit
    int crown_depot,dawn_depot;
    int port_watts,port_capacity,lift_watts,charged_lift;
    int computer,study_rate,study_status,study_recipe;
    int wing_status[MAX_MARKS],wing_dock[MAX_MARKS];
    unsigned wing_demand;
    int stranded; // Number of unpowered fuel stations with cargo at the last check.
} Game;
extern const int dx[4],dy[4];
enum {D_IDLE,D_HOLD,D_STOCKED,D_RUNNING,D_BUSY,D_STATION,D_MISSING,D_FUEL,D_ASSEMBLER,D_FULL,D_OFF,D_LINK};
static inline bool project_done(const Game *g,int i){return !!(g->s.achievements&(UINT64_C(1)<<i));}
int order_limit(Game *g);
int shipment_size(Game *g);
int order_pending(Game *g,Id item);
const char *order_set(Game *g,int recipe,int target);
void order_clear(Game *g,int index);
int dispatch_issue(Game *g,Order o);
int dispatch_protected(Game *g,Order o,int held_packs,int held_steam,bool study);
void tick_dispatch(Game *g);
bool dispatch_valid(Game *g);
int project_amount(Game *g,int i);
int project_extra(Game *g,int i);
bool commission(Game *g,int project);
extern const char *status_name[];
static inline int inventory(Game *g,Id id){return g->s.p.amount[id];}
static inline int spare_steam(Game *g){return max_i(0,inventory(g,M_STEAM)-g->s.p.reserve_steam);}
static inline int automation_stock(const Game *g,Id id){
    int keep=id==P_BATTERY?g->s.p.reserve_packs:id==M_STEAM?g->s.p.reserve_steam:0;
    return max_i(0,g->s.p.amount[id]-keep);
}
static inline bool helios_on(const Game *g){return g->s.p.helios.work==HELIOS_WORK;}
static inline bool unlocked(const Game *g,int t){return !t||g->s.p.tech[t]||g->s.p.sandbox;}
static inline int rank_of(Game *g){return g->s.p.sandbox?TIERS-1:g->s.p.tier;}
static inline Pos snap(Pos p){return div_floor(p,TILE)*TILE;}
static inline Id mined(Id i){return i==M_COAL_SEAM?M_COAL:i==M_SAPLING?M_SEED:i;}
void notice(Game *g,Color color,const char *fmt,...) __attribute__((format(printf,3,4)));
void effect(Game *g,double x,double y,float vx,float vy,int ticks,Color color,int kind);
void chime(Game *g,int event);
void discover(Game *g,Id id);
void gain(Game *g,Id id,int n);
void crafted(Game *g,Id id,int n);
bool afford(Game *g,const Stack *items,int len,int times);
void pay(Game *g,const Stack *items,int len,int times);
Building *building_at(Game *g,Pos x,Pos y);
void rebuild_sites(Game *g);
void factory_free(Game *g);
int storage_capacity(Game *g,Id id);
int free_space(Game *g,Id id);
bool loose_rubble(Id id);
void set_rubble_trip(Game *g,bool on);
Id blocked_drill(Game *g);
int reach(Game *g);
bool travel(Game *g,Pos x,Pos y);
float sky_daylight(uint32_t tick);
Building *first_machine(Game *g,int kind);
const char *can_build(Game *g,int kind,Pos x,Pos y); // NULL = valid
Building *place(Game *g,int kind,Pos x,Pos y,int dir,bool allow_ghost);
const char *check_plan_site(Game *g,int kind,Pos x,Pos y,bool allow_cut,bool *needs_dig);
Building *queue_plan_site(Game *g,int kind,Pos x,Pos y,int dir,int level,bool needs_dig);
const char *can_excavate(Game *g,int kind,Pos x,Pos y);
Building *plan_excavation(Game *g,int kind,Pos x,Pos y,int dir,int level);
uint32_t excavation_cost(Game *g,int sites);
int excavation_batch(const Game *g);
bool excavating(const Building *b);
// Site condition only. Copy the text before asking about another plan.
const char *plan_obstruction(Game *g,const Building *b);
const char *plan_status(Game *g,const Building *b,Id *shortage);
const char *order_clearance(Game *g,Building *b,bool commit);
bool want_level(Game *g,Building *b,int level);
int target_level(const Game *g,const Building *b);
bool may_remove(Game *g,Building **sites,int count);
bool remove_building(Game *g,Building *b);
bool upgrade_machine(Game *g,Building *b);
void game_init(Game *g,uint32_t seed,int terrain,bool sandbox);
void game_free(Game *g);
void tick_game(Game *g,int ax,int ay,bool thrust);
bool launch_module(Game *g,int module);
int launch_cost(Game *g,int module,Stack out[4]);
int dig(Game *g,Pos x,Pos y,int radius);
int cut_with_drill(Game *g,Pos x,Pos y,int radius,bool boost);
int cut_shaft(Game *g,int radius,bool boost);
bool spray(Game *g,Pos x,Pos y,int radius,Id id);
bool spray_configured(Game *g,Pos x,Pos y,int radius,Id id,int mode,int turn);
void warp(Game *g,Pos x,Pos y);
bool has_lab(Game *g);
int research_cost(Game *g,int tech);
bool can_research(Game *g,int tech);
bool research(Game *g,int tech);
bool deliver(Game *g);
// Player orders and funded Dispatch use separate entry points.
const char *queue_handwork(Game *g,int recipe,int n);
const char *queue_job(Game *g,int recipe,int n);
bool accepts_orders(const Building *b);
const char *station_set(Game *g,Building *b,int recipe,bool load_one);
void cancel_job(Game *g,int idx);
bool valid_job(const Game *g,const Job *job);
Id blocked_output(Game *g,const Recipe *r);
int recipe_for(Game *g,Id output,bool available);
int craftable(Game *g,int recipe);
bool station_online(Game *g,Building *b);
int batch_ticks(Game *g,Building *b,int ri,int steps);
bool reserved(Game *g,Building *b);
void tick_factory(Game *g);
int stock_count(const Building *b,Id id);
int station_shortfall(const Building *b,Id id);
typedef struct {
    Stack need[4];  // Additional inputs from the pack, combined by item.
    int count,loaded;
    Id missing;
} StationLoad;
const char *station_load(Game *g,Building *b,int batches,StationLoad *bill,bool commit);
int station_limit(Game *g,Building *b);
bool station_ready(const Building *b);
const char *station_collect(Game *g,Building *b,int *units);
int stock_add(Building *b,Id id,int n); // quantity actually stored
int stock_take(Building *b,Id id,int n); // quantity removed
int watts_used(const Building *b);
int burn_time(int k,Id id);
int bank_size(Building *b);
int drill_depth(Game *g,Building *b);
int recipe_ticks(Game *g,Building *b,int recipe);
int room_check(Game *g,Building *b,int *temp);
void fire_room(Game *g,Building *b);
void starter_line(Game *g,Pos x,Pos y);
enum SaveResult { SAVE_IDLE, SAVE_BUSY, SAVE_FAILED, SAVE_DONE };
bool start_autosave(Game *g,const char *path);
enum SaveResult finish_autosave(Game *g,bool wait);
bool save_game(Game *g,const char *path);
bool load_game(Game *g,const char *path);
void tick_production(Game *g);
const char *plan_job(Game *g,int recipe,int n);
const char *preview_chain(Game *g,int recipe,int n,Job *out);
bool can_plan(Game *g,int recipe,int n);
bool station_accepts(Game *g,Building *b,Id id);
void mining_field(Game *g,Pos x,Pos y);
