#pragma once
#include "crown.h"

enum { CARRIER, PROSPECTOR, SAILSHIP, FORGE, LAUNCH_TICKS=180, SHIP_LIMIT=1000000 };
typedef struct {
    const char *name,*service;
    int site[2];
    Stack part[2];
    Color color;
} Ship;
extern const Ship ships[SHIP_TYPES];
static inline bool port_open(const Game *g){
    return g->s.p.crown_mask==255&&!g->s.p.sandbox;
}
static inline int ship_rank(const Game *g,int type){
    return min_i(SHIP_RANKS,g->s.p.port.commissioned[type]);
}
bool port_valid(const Game *g);
int ship_serial(const Game *g);
int ship_watts(const Game *g,int type);
int ship_rate(const Game *g,int type);
int ship_seconds(const Game *g,int type);
int64_t ship_energy(const Game *g,int type);
void ship_bill(const Game *g,int type,Stack bill[4]);
void ship_quote(const Game *g,int type,int ahead,Stack bill[4]);
int ship_credit(const Game *g,int type,int lane);
bool ship_supplied(Game *g,int type);
void ship_idle(Game *g);
int ship_unproven(const Game *g,int type,int lane);
bool ship_loaded(const Game *g,int type);
bool ship_start(Game *g,int type);
void ship_pause(Game *g);
bool ship_launch(Game *g,int type);
void port_load(Game *g);
void port_tick(Game *g);
