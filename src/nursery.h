#pragma once
#include "game.h"
#include "lands.h"

enum { NURSERY_FEEDS=3, NURSERY_TARGETS=2 };
typedef struct {
    const char *name,*hint;
    Stack feed[NURSERY_FEEDS];     // one charge per button, zero ends list
    Stack target[NURSERY_TARGETS]; // required live cells
} Nursery;
extern const Nursery nurseries[LAND_COUNT];

void nursery_generate(LandPatch *p,int k);
const char *nursery_feed(Game *g,int k,Point site,int reagent); // zero-based
bool nursery_sample(Game *g,int k,Point site,int counts[NURSERY_TARGETS]);

// Quote in glass cells. Campaign also charges one cell pack per flush.
// -1 means the site is invalid or obstructed.
int nursery_glass(Game *g,int k,Point site);
const char *nursery_rebuild(Game *g,int k,Point site,int quoted);
