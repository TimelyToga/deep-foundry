#pragma once
#include "game.h"
#include "draw.h"
#include "sound.h"
#include "labs.h"
#include "mining_plan.h"
#include "outpost.h"
#include "probe.h"
#include "procure.h"
#include "boreline.h"
#include "circuit.h"
#include <SDL.h>

// Game simulation never depends on UI state, input hardware or frame timing.
typedef enum { START, CHOOSE, EXPERIMENTS, RUNNING, PAUSE, SAVES, SETTINGS, ENDING, CONFIRM } Page;
typedef enum { CLOSED, PACK, FABRICATE, CONSTRUCT, PALETTE, RESEARCH, GUIDE, STATION, SURVEY, HELP, FLEET, SCHEMATICS, ORBIT, DISPATCHER, CIRCUITS, SUPPLIES, STENCIL } Panel;
enum {CRAFT_BROWSE,CRAFT_COMPARE};
typedef enum { DRILL, PAINT, BUILD, REMOVE, SCAN, HEAT, CHILL, WIND, SELECT, PASTE, TOOL_COUNT } Tool;
enum { ROUND, SEGMENT, FILL_RECT, OUTLINE, FLOOD, SHAPES };
enum { NORMAL, TEMP, ELECTRIC, GEOLOGY, BLOCKS, OVERLAYS };
enum { POINTS=10, LAB_AUTO=6, SLOTS=7 };
enum { UI_BG=0x0d1828,UI_EDGE=0x394959,UI_SHEET=0x152335,UI_DARK=0x0a1422,UI_HOVER=0x263e50,
    WHITE=0xf3f6f5,MUTED=0xa4b5c7,DIM=0x8194a8,GOLD=0xffc373,CYAN=0x65ebe0,RED=0xff8d77,
    BLUE=0x91befa, GREEN=0x95ecaa, LILAC=0xc4adff };
typedef struct {int tool,id,mode,turn;} Shortcut;
typedef struct {
    int mx,my,px,py,scroll;
    double wheel_fraction,wheel_time,wheel_step;
    int wheel_context;
    bool left,right,middle,lc,rc,mc,lu,ru,mu,pan_drag;
    bool ctrl,shift,alt,ui,consumed;
    bool shift_click,quick_enter,find_key,find,has_search,select_all;
    bool down[SDL_NUM_SCANCODES],pressed[SDL_NUM_SCANCODES];
    char typed[64];
} Input;
typedef struct {
    int zoom; // integer pixels per cell
    double x,y;
    Pos left,top; // first cell, possibly clipped along its upper and left edges
    int crop_x,crop_y;
    bool detached;
    int aim_face,fall_ticks;
    double foot_y,scroll_until,pointer_until;
    // Presentation only. Physics, mining range and saves use the authoritative robot.
    Robot previous,pose;
    double target_x,target_y,center_x;
    uint64_t tick;
    int dives;
    bool sampled,following,aiming;
} Camera;
typedef struct {
    float volume,music,sfx;
    bool fullscreen,vsync,fps,reduced,auto_save,tips,grid,auto_cell;
    int zoom;
    SDL_Scancode keys[32];
} Settings;
typedef struct {
    uint32_t seed;
    int tier,kind;
    uint64_t played;
    char name[64];
    bool present;
} Slot;
typedef struct {
    Point center;
    Cell device, samples[4];
    int slot;
} Stencil;
typedef struct App {
    Game *g;
    Canvas screen,view;
    Canvas postcards,prospect;
    Pos prospect_sector;
    int prospect_site,prospect_mask;
    uint32_t prospect_seed;
    Input in;
    Camera cam;
    Settings prefs;
    Page page,back;
    Panel panel,previous;
    Tool tool;
    int shape,radius,material,kind,dir,overlay;
    bool grid,paused,step,quit,hidden,headless,ui_off,started,moved;
    int speed,lab,lab_page,slot,choose,hotkey,bind,confirm,slot_action;
    uint8_t paint_mode[MAT_COUNT],paint_turn[MAT_COUNT];
    int last_slot,selection,mode,settings_tab,boot;
    int theme;
    bool has_music,theme_error;
    uint64_t last_saved;
    bool pending_save, resume_started,wing_once,steam_control;
    int wing_step,ground_moves,ground_original,age_lot;
    struct GridUI *grid_ui;
    Stencil stencil;
    Cell kit;
    BorePlan bore_review;
    BoreFleet bore_service;
    ProbePlan probe_review;
    bool probe_sent;
    bool stock_once; // Uncommitted pause-at-target preference
    MineRule stock_draft;
    int stock_back; // signed target when inspecting a Factory orders recipe
    Id quoted_ore;
    uint64_t quoted_tick;
    int site_cursor;
    double time,fps,accum,ms,ui_fraction;
    uint32_t seed;
    Slot slots[SLOTS],pending_slot;
    int pending_index;
    char assets[2048],folder[2048];
    char hint[228],title[112],search[96],seed_edit[16];
    int tooltip_x,tooltip_y;
    int tab,scroll,detail,sub,selected,focus,filter,modal,age,recipe,qty;
    Job bench_review;
    MiningPlan group_review;
    DropOrder drop;
    DropPlan drop_review;
    int drop_crew;
    bool drop_sent;
    int bench_cost_scroll,bench_product_scroll;
    int trip_goal;
    int find_recipe, find_site, find_qty; // Temporary, one-based world locator. No order or reservation.
    int station_hint; // recipe highlighted by an explicit lookup, one-based
    int last_study; // one-based selection, local to this session
    int guide_tab, guide_note, guide_kind; // read-only handbook bookmark
    Id trip_item;
    bool editing,search_focus,search_selected;
    Pos wx,wy,mouse_x,mouse_y,last_x,last_y,drag_x,drag_y;
    bool dragging,erasing;
    Shortcut bar[POINTS];
    int brush_ticks,transition,seen_stage,mark,notify,flash,alert,help_scroll;
    uint64_t frames;
    struct Editor *editor;
    struct Painter *painter;
    struct Fleet *fleet;
    struct Industry *industry;
    struct Experiment *experiment;
} App;
static inline bool key(App *a,int k){return k>0&&k<SDL_NUM_SCANCODES&&a->in.pressed[k];}
static inline bool held(App *a,int k){return k>0&&k<SDL_NUM_SCANCODES&&a->in.down[k];}
static inline bool over(App *a,Rect r){return inside(r,a->in.mx,a->in.my);}
// Reading each passing material produces a flashing label while running.
// Keep the reticle and readout immediate for deliberate mouse input.
static inline bool idle_pointer(const App *a){
    const Input *in=&a->in;
    return a->tool==DRILL&&!a->g->s.p.sandbox&&a->overlay==NORMAL&&!a->paused&&
           !a->dragging&&!in->left&&!in->right&&!in->lc&&!in->rc&&!in->shift&&
           a->time<a->cam.scroll_until&&a->time>=a->cam.pointer_until;
}
static inline Pos cursor_x(App *a){return a->cam.left+div_floor(a->in.mx+a->cam.crop_x,a->cam.zoom);}
static inline Pos cursor_y(App *a){return a->cam.top+div_floor(a->in.my+a->cam.crop_y,a->cam.zoom);}
static inline int sx(App *a,Pos x){return (int)((x-a->cam.left)*a->cam.zoom)-a->cam.crop_x;}
static inline int sy(App *a,Pos y){return (int)((y-a->cam.top)*a->cam.zoom)-a->cam.crop_y;}
static inline const Robot *display_robot(const App *a){
    const Camera *c=&a->cam;
    return c->sampled&&c->tick==a->g->s.p.elapsed&&c->dives==a->g->s.p.dives?&c->pose:&a->g->s.bot;
}

void setup(App *a,const char *assets,const char *folder,int w,int h);
void teardown(App *a);
void resize_screen(App *a,int w,int h);
void new_game(App *a,uint32_t seed,bool sandbox,int terrain,int lab);
void open_panel(App *a,Panel panel);
void open_stencil(App *a,Point center,Cell device);
void stencil_panel(App *a,Rect area);
void bench_panel(App *a,Rect area,const SupplyBill *bill);
void place_example(App *a,bool commit);
bool edit_stencil(App *a,Point center,const Point *to,const Cell *cells,int count);
void pick_item(App *a,Id id);
void pick_recipe(App *a,int recipe);
void inspect_machine(App *a,Building *b);
void locate_machine(App *a,int ri,int qty);
void highlight_station_recipe(App *a,int ri);
void pick_tech(App *a,int tech);
void pick_building(App *a,int kind);
void select_tool(App *a,int tool,int id);
void assign_shortcut(App *a,int slot,int tool,int id);
void activate_shortcut(App *a,int slot);
void choose_circuit(App *a,Id id);
void circuit_panel(App *a,Rect area);
void supply_panel(App *a,Rect area);
void review_stock(App *a,int recipe,int target);
void close_stock_inputs(App *a);
bool stock_input(App *a);
void plan_trip(App *a,Id item,int more,Point site);
void circuit_hud(App *a);
void circuit_tweak(App *a,Id id,bool mode);
void circuit_caption(Cell v,char *buf,int size);
int circuit_facing(Cell v);
static inline Cell brush_sample(App *a){
    return circuit_cell(a->material,a->paint_mode[a->material],a->paint_turn[a->material]);
}
void industry_reset(App *a);
void industry_destroy(App *a);
void focus_camera(App *a,Pos x,Pos y);
bool save_slot(App *a,int slot);
bool autosave_slot(App *a);
void finish_slot(App *a,bool wait);
bool load_slot(App *a,int slot);
void read_slots(App *a);
void write_config(App *a);
void frame(App *a,double dt);
void begin_input(App *a);
void handle_input(App *a,const SDL_Event *event);
void paint_world(App *a);
void painter_destroy(App *a);
void hud(App *a);
void menu(App *a);
void panels(App *a);
void leave_panel(App *a);
void controls(App *a);
void world_tools(App *a);
bool descending(App *a);
void preview_tool(App *a);
void editor_destroy(App *a);
void editor_clear_history(App *a);
void edit_undo(App *a,bool redo);
void schematic_panel(App *a,Rect area);
void fleet_panel(App *a,Rect area);
void survey_panel(App *a,Rect area);
void bore_view(App *a,Id raw);
void bore_panel(App *a,Rect area);
void grid_view(App *a,int site);
void grid_panel(App *a,Rect area);
void grid_ui_destroy(App *a);
void probe_view(App *a,int mark,Id raw);
void probe_panel(App *a,Rect area);
void study_view(App *a,int tech);
void study_panel(App *a,Rect area);
void lift_view(App *a,int from);
void lift_panel(App *a,Rect area);
void orbit_sky(App *a);
extern const char *module_name[4];
void orbit_panel(App *a,Rect area);
void crown_panel(App *a,Rect area);
void port_panel(App *a,Rect area);
void port_view(App *a,int type);
void convoy_view(App *a,int type);
void convoy_panel(App *a,Rect area);
void dawn_view(App *a,int k);
void dawn_panel(App *a,Rect r);
void helios_view(App *a,int k);
void helios_panel(App *a,Rect r);
void routes_view(App *a,int mark);
void routes_panel(App *a,Rect area);
void service_view(App *a,int mark);
void service_panel(App *a,Rect area);
void open_land_outpost(App *a,int k);
void open_mining_plan(App *a);
void fleet_adjust(App *a,Rect r,int *value,int maximum,bool double_step);
void mining_plan_panel(App *a,Rect r);
void crown_view(App *a,int section);
void open_outposts(App *a,int site,Pos sector,int crew);
void outpost_panel(App *a,Rect area);
void close_outposts(App *a);
void draw_prospect(App *a,Rect r,int site);
bool lab_catalog(App *a,const char *path);
bool lab_card(App *a,int index,Rect r);
void dispatch_panel(App *a,Rect area);
void stock_contracts(App *a,int plan);
void factory_orders_panel(App *a,Rect area);
void factory_blueprint(App *a,int plan);
void process_blueprint(App *a,int plan);
void drone_run(App *a,Rect rect,int i);
void relay_hud(App *a);
void relay_panel(App *a,Rect l,Rect r);
void drone_panel(App *a,Rect l,Rect r);
void choose_wing(App *a,int mark,Id suggested);
void prepare_manifest(App *a,int kind,int id);
void mine_lot(App *a,int mark,Id raw,int amount);
void pick_order(App *a,int recipe,int units);
void fleet_tick(App *a);
void fleet_destroy(App *a);
void guide_panel(App *a,Rect area);
void descent_panel(App *a,Rect area);
void research_panel(App *a,Rect area);
void station_panel(App *a,Rect area);
void industry_panel(App *a,Rect area);
void guide_hint(App *a,char *label,int llen,char *hint,int hlen,Point *target);
void hub_log(App *a);
void locate_building(App *a,int kind,int recipe,int qty);
void locate_dispatch(App *a,int kind);
Rect age_tabs(App *a,Rect r);

// Shared UI drawing. All text origins are top left.
void panel_box(Canvas *c,Rect r,Color fill,Color rim);
void label(Canvas *c,int x,int y,int w,const char *s,Color color);
void center(Canvas *c,Rect r,int face,int size,Color color,const char *s);
void right_text(Canvas *c,int right,int y,int face,int size,Color color,const char *str);
void bar(Canvas *c,Rect r,float pct,Color color);
bool click(App *a,Rect r);
bool button(App *a,Rect r,const char *s,Color tint,bool selected);
bool action(App *a,Rect r,const char *s,Color color,bool enabled);
void tip(App *a,const char *title,const char *fmt,...) __attribute__((format(printf,3,4)));
void tooltip(App *a);
void scroll_bar(App *a,Rect r,int total,int visible,int *offset);
void search_field(App *a,Rect r,const char *placeholder);
bool matches(const char *str,const char *query);
void count_text(char *s,int size,int n);
void stack_row(App *a,Rect r,Stack stack,bool links);
int tab_buttons(App *a,Rect area,const char **names,int n,int tab);
bool check_range(App *a,Pos x,Pos y);
int brush_limit(App *a);
void push_page(App *a,Page page);
void leave_menu(App *a);
void restart_lab(App *a);
void exit_to_title(App *a);
void save_and_exit(App *a);
void reset_keys(App *a);
const char *key_name(App *a,int keycode);
const char *action_name(int action);
const char *binding(App *a,const char *action);
int settings_key_count(void);
bool slash_search(const App *a);
const char *tool_name(int t);
void tool_icon(Canvas *c,int tool,int x,int y,int size,Color color);
