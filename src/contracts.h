#pragma once
#include "game.h"

enum { PACK_REFINERY, DRONE_FOUNDRY, FACTORY_COUNT, FACTORY_LINES=3 };
typedef struct {
    Order job;
    MineRule rule;
    int index; // current Dispatch slot, -1 for a new order
    bool changed;
} FactoryLine;
typedef struct {
    FactoryLine lines[FACTORY_LINES];
    int count,created,changed,research;
    const char *error;
} FactoryQuote;

// Offered from Dispatch and the matching paid layout. A quote neither
// installs buildings nor spends parts. Charges start with the first job.
FactoryQuote quote_factory(Game *g,int plan,int quantity);
const char *start_factory(Game *g,int plan,int quantity);
