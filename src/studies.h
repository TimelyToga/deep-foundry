#pragma once
#include "game.h"

enum { STUDY_HUB=TECH_COUNT, STUDY_AGE=TECH_COUNT+TIERS, STUDY_GOALS=TECH_COUNT+2*TIERS };
enum { STUDY_NONE, STUDY_CREW, STUDY_STATION, STUDY_ITEM, STUDY_PACK, STUDY_DRONE, STUDY_MINE, STUDY_RANGE };
typedef struct {
    int ids[TECH_COUNT],count,seconds;
    int cost[ITEM_COUNT];
} Curriculum;

// Goal = a technology, STUDY_HUB + age for its Hub prerequisites,
// or STUDY_AGE + age to finish that chapter. The Hub is paid manually.
int studies_age(int goal);
void studies_plan(Game *g,int goal,Curriculum *out);
int studies_next(Game *g);
bool studies_valid(const Game *g);
int studies_speed(const Game *g); // hundredths of one normal tick per tick
int studies_computer(const Game *g); // best powered site, -1 if none
const char *studies_block(Game *g,int goal); // NULL if program can start
const char *studies_status(Game *g); // live short message
bool studies_start(Game *g,int goal,bool craft);
bool studies_can_mine(const Game *g);
bool studies_start_mining(Game *g,int goal); // includes Auto craft
void studies_stop(Game *g); // a paid study continues by hand
int studies_work(Game *g);
void studies_tick(Game *g);
int studies_order(Game *g,int tech);
