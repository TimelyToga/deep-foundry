#pragma once

#include "game.h"

// Shared fixed survey references for the Guide and supply estimates.
bool guide_source(Id id,Point *site);

// Read-only hand drill target. True means a surviving cell or the original
// mark in untouched terrain. False means *site is only a view to scout.
bool drill_site(const Game *g,Id item,Point origin,Point *site);
