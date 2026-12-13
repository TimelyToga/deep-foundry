#pragma once
#include "world.h"

// Diode mode numbers are part of the saved cell. Append new modes at the end.
enum Gate {
    GATE_PASS, GATE_AND, GATE_XOR, GATE_TOGGLE, GATE_DIV2, GATE_DIV4,
    GATE_DELAY8, GATE_OR, GATE_LATCH, GATE_INHIBIT, GATE_CROSS
};

int circuit_modes(Id id);
const char *circuit_mode(Id id, int mode);
const char *circuit_help(Id id, int mode);
int circuit_turns(Id id);
Cell circuit_cell(Id id, int mode, int turn);
int circuit_setting(Cell c);
int circuit_turn(Cell c);
Cell circuit_rotate(Cell c, int quarter_turns);

// Simulation helpers. Gate input bits 0 and 1 are the rear and side ports.
// The same bits on output mean forward and across, respectively.
int circuit_period(Cell c);
bool circuit_senses(Cell c, Id sample);
int circuit_logic(Cell *p, int inputs);
