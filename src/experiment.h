#pragma once
#include "app.h"

// Creative mode only. Histories use simulation ticks, never rendered frames.
enum { CHANNELS=MAX_PROBES, TRACE_TICKS=3600, TRACE_GAP=INT_MIN };
enum Metric { CHARGE, HEAT_READING, SPEED_READING, PRESENCE, SIGNAL, BUSY, STOCK_LEVEL, PRODUCTION, GRID_LEVEL };
typedef struct {
    int samples[TRACE_TICKS];
    uint64_t first,last;
    bool valid;
} Trace;
typedef struct {
    Point cell;
    int mode;
    bool set,machine;
    Trace live,previous;
} Channel;
typedef struct {
    Camera camera;
    PulseSamples pulses;
    char path[2200];
    uint64_t tick,elapsed;
    bool valid;
} Snapshot;
typedef struct Experiment {
    Snapshot start,undo;
    Channel channel[CHANNELS];
    int placing,span,trigger; // one-based channels, zero is off
    bool visible,release,compare,seeded,right;
    double replace_until;
    uint64_t stopped;
} Experiment;

static inline int scope_width(const App *a){return bound(a->screen.w/3-20,328,430);}
Experiment *experiment_get(App *a);
void experiment_destroy(App *a);
bool experiment_keys(App *a);
void experiment_bar(App *a,Rect r);
void experiment_tick(App *a);
bool experiment_pointer(App *a);
bool experiment_placing(const App *a);
void experiment_pause(App *a);
bool experiment_set(App *a);
bool experiment_reset(App *a,bool undo);
void scope_show(App *a,bool visible);
void scope_bind(App *a,int i,Point point,int mode);
void scope_panel(App *a,Rect r);
void scope_tick(App *a);
void scope_restart(App *a,bool compare);
int trace_read(const Trace *trace,uint64_t tick);
