#pragma once
#include "dawn.h"

// The ring uses the first four colonies, even after the player charts another system.
bool helios_valid(const Game *g);
bool relay_open(const Game *g,int k);
void relay_bill(int k,Stack bill[4]);
const char *relay_block(Game *g,int k);
bool install_relay(Game *g,int k);
int helios_depot(const Game *g,int k);
const char *helios_start(Game *g);
void helios_power(Game *g);
void helios_tick(Game *g);
int forge_limit(const Game *g);
bool forge_available(const Game *g);
void forge_spend(Game *g);
