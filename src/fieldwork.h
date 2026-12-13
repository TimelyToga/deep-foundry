#pragma once
#include "game.h"

// One powered depot must cover the entire order on both axes.
enum { FIELD_RADIUS = 24, FIELD_SIDE = 2 * FIELD_RADIUS + 1, FIELD_MAX = FIELD_SIDE * FIELD_SIDE - 1 };
typedef struct {
    Point at;
    int kind, dir, level;
    bool dig, blocked; // Filled during preflight for the editor preview.
} FieldSite;
typedef struct {
    const char *error;
    int packs, digging, dig_packs;
    bool checked; // Individual footprints have been checked.
} FieldQuote;

int field_batch(const Game *g);
// Passing commit repeats every check and queues the whole order or none of it.
FieldQuote field_order(Game *g, FieldSite *sites, int count, bool allow_dig, bool commit);
