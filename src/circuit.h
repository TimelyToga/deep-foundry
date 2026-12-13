#pragma once
#include "world.h"

// Diode mode numbers are part of the saved cell. Append new modes at the end.
enum Gate {
    GATE_PASS, GATE_AND, GATE_XOR, GATE_TOGGLE, GATE_DIV2, GATE_DIV4,
    GATE_DELAY8, GATE_OR, GATE_LATCH, GATE_INHIBIT, GATE_CROSS
};

enum PumpMode {
    PUMP_LIFT, PUMP_PUSH, PUMP_PULL, PUMP_SHUTTLE, PUMP_SORT, PUMP_FAMILY, PUMP_HEAT
};
enum LoomMode { LOOM_COPY, LOOM_PULSE, LOOM_PAIR, LOOM_REACT };
bool circuit_piece(Id id);
int circuit_samples(Cell c);
enum { CIRCUIT_KIT=16 };
typedef struct { int forward, right; Id id; } CircuitPart;
// Includes required empty spaces. Only the center cell has a program.
int circuit_kit(Cell device,bool sandbox,CircuitPart parts[CIRCUIT_KIT]);
bool circuit_specimen(Id id);
Point circuit_offset(Cell c, Point center, int forward, int right);
Point circuit_slot(Cell c, Point center, int i);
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
