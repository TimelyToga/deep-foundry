#include "circuit.h"

typedef struct {
    const char *name, *help;
    int value;
} Mode;

static const Mode gates[] = {
    [GATE_PASS] = {"One way", "Pass input A forward one tick later. Put this before a junction to stop the return pulse."},
    [GATE_AND] = {"AND", "A and B must pulse on the same tick. Output fires one tick later. Match the wire lengths to compare two clocks."},
    [GATE_XOR] = {"XOR", "Output fires one tick after A or B pulses alone. Two pulses on the same tick cancel. Try clocks of 16 and 32 ticks."},
    [GATE_TOGGLE] = {"Toggle", "A switches the output on or off. Output fires one tick after switch-on and every 16 ticks until switched off. Drive a bank of lamps."},
    [GATE_DIV2] = {"Divide by 2", "Every second pulse on A fires forward one tick later. Chain two dividers to count four pulses."},
    [GATE_DIV4] = {"Divide by 4", "Every fourth pulse on A fires forward one tick later. Run a pump once per four clock cycles."},
    [GATE_DELAY8] = {"Delay 8", "Pass input A forward eight ticks later. Put this on one branch of a clock line to stagger two rows of lights."},
    [GATE_OR] = {"OR", "A or B fires forward one tick later. Simultaneous inputs give one pulse. Join two sensor lines without feeding power back."},
    [GATE_LATCH] = {"Set / reset", "A starts output pulses one tick later, then every 16 ticks. B stops them and wins ties. Use water to set a tank alarm and sand to reset it."},
    [GATE_INHIBIT] = {"Inhibit", "A fires forward one tick later unless B pulses on the same tick. Use a liquid sensor to stop a clock when a tank is full."},
    [GATE_CROSS] = {"Crossing", "A goes forward and B goes across, each one tick later. Cross two tracks here without mixing their signals."}
};
static const Mode clocks[] = {
    {"16 ticks", "Pulse all four sides every 16 ticks. Connect trace wire to a light pixel.", 16},
    {"24 ticks", "Pulse all four sides every 24 ticks. Pair with a 16 tick clock for a coincidence every 48 ticks.", 24},
    {"32 ticks", "Pulse all four sides every 32 ticks. Connect to input B of an XOR with a 16 tick clock on A.", 32},
    {"48 ticks", "Pulse all four sides every 48 ticks. Space out a line of pump jets.", 48},
    {"64 ticks", "Pulse all four sides every 64 ticks. Feed a toggle for a long blink.", 64}
};
static const Mode thermostats[] = {
    {"Hot 85 C", "At 85 C or hotter, pulse all four sides every 16 ticks. Detect a hot water tank.", 85},
    {"Hot 200 C", "At 200 C or hotter, pulse all four sides every 16 ticks. Wire a warning lamp next to a heat exchanger.", 200},
    {"Hot 600 C", "At 600 C or hotter, pulse all four sides every 16 ticks. Monitor a furnace wall.", 600},
    {"Cold 0 C", "At 0 C or colder, pulse all four sides every 16 ticks. Switch on a heater to prevent freezing.", 0},
    {"Cold -80 C", "At -80 C or colder, pulse all four sides every 16 ticks. Signal when a deep freezer reaches temperature.", -80}
};
static const Mode optics[] = {
    {"Beacon", "Emit a photon forward every six ticks. Leave the next pixel empty and put a photo cell farther along the beam."},
    {"Triggered", "A rear pulse emits one photon forward one tick later if the outlet is clear. Send a clock signal across a gap."}
};
static const Mode sensors[] = {
    {"Photo cell", "Light or a wire pulse from any side fires all four sides one tick later. Put a lamp next to a beam receiver."},
    {"Light only", "A photon from behind fires forward one tick later. Wire pulses are ignored. Point a Sunstone at this receiver."},
    {"Liquid", "If the rear pixel holds liquid, pulse forward every 16 ticks. Detect the water level in a tank.", LIQUID},
    {"Powder", "If the rear pixel holds powder, pulse forward every 16 ticks. Signal when a sand hopper fills.", POWDER},
    {"Gas", "If the rear pixel holds gas, pulse forward every 16 ticks. Watch steam rise to the top of a boiler.", GAS},
    {"Occupied", "If the rear pixel is occupied, pulse forward every 16 ticks. Detect a growing crystal or a pile of sediment.", -1}
};
static const Mode pumps[] = {
    [PUMP_LIFT] = {"Lift", "A pulse on any side moves one liquid pixel from rear to front if clear. Feed power from the side. The pulse also passes to adjacent wires."},
    [PUMP_PUSH] = {"Push", "Pulse the rear to push a row of up to 12 pieces by one pixel. Leave a gap ahead. Try glass or a mirror."},
    [PUMP_PULL] = {"Pull", "Leave a gap ahead of the pump. A rear pulse draws up to 12 pieces one pixel closer."},
    [PUMP_SHUTTLE] = {"Shuttle", "Each rear pulse alternates push and pull. Place a mirror in front and connect a clock behind to sweep a beam."},
    [PUMP_SORT] = {"Sort", "Send matching material forward and other material to the right. Put the sample in time ice and pulse from the left side."},
    [PUMP_FAMILY] = {"Metal family", "Match every form of the sampled metal, from ore to vapour. Other samples match exactly. Feed at the rear."},
    [PUMP_HEAT] = {"Heat sort", "Send material at or above the sample temperature forward. Cooler material leaves to the right."}
};
static const Mode looms[] = {
    [LOOM_COPY] = {"Copy", "Print a copy of the rear sample every three ticks. In expeditions each print costs one stardust on the left side."},
    [LOOM_PULSE] = {"Pulse print", "Pulse the right side to print one copy of the rear sample. Expeditions use one stardust from the left side."},
    [LOOM_PAIR] = {"Custom pair", "Sandbox only. Set four samples in time ice. Pulse the right side to transform the two matching inputs into your products."},
    [LOOM_REACT] = {"Catalyst", "A pulse on the right side tests the two inputs for a contact reaction. Expeditions use one stardust per successful reaction."}
};
bool circuit_piece(Id id) {
    switch (id) {
    case M_PLASTEEL: case M_HULL_GLASS: case M_GLASS: case M_MIRROR: case M_INSULATOR:
    case M_MEMBRANE: case M_SIEVE: case M_VENT: case M_SPONGE: case M_FULL_SPONGE:
        return true;
    default: return false;
    }
}
static const Mode mirrors[] = {
    {"Reflect", "An eastbound beam turns north at a slash mirror or south at a backslash mirror. Rotate the mirror to aim at a photo cell."}
};
typedef struct { const Mode *options; int count, turns; } Device;
#define DEVICE(id, modes, turns) [M_##id] = {modes, COUNT(modes), turns}
static const Device devices[] = {
    DEVICE(DIODE, gates, 4), DEVICE(CELL, clocks, 1), DEVICE(THERMAL, thermostats, 1),
    DEVICE(SUNSTONE, optics, 4), DEVICE(MIRROR, mirrors, 2), DEVICE(PUMP, pumps, 4),
    DEVICE(SOLAR, sensors, 4), DEVICE(COPY, looms, 4)
};
#undef DEVICE
int circuit_modes(Id id) { return id < COUNT(devices) ? devices[id].count : 0; }
int circuit_turns(Id id) { return circuit_modes(id) ? devices[id].turns : 1; }
static const Mode *option(Id id, int mode) {
    static const Mode none = {"", ""};
    return (unsigned)mode < (unsigned)circuit_modes(id) ? &devices[id].options[mode] : &none;
}
const char *circuit_mode(Id id, int mode) { return option(id, mode)->name; }
const char *circuit_help(Id id, int mode) { return option(id, mode)->help; }

// Old saves can contain small launch velocities even on solids. Only vx >= 64
// denotes a configured device. The low two bits are clockwise quarter turns.
// Leave mirror orientation in aux so old mirrors and new ones are identical.
int circuit_setting(Cell c) {
    int mode = c.vx >= 64 ? (c.vx - 64) >> 2 : 0;
    return mode < circuit_modes(c.id) ? mode : 0;
}
int circuit_turn(Cell c) {
    if (c.id == M_MIRROR) return c.aux & 1;
    return c.vx >= 64 && circuit_turns(c.id) == 4 ? c.vx & 3 : 0;
}
static void configure(Cell *c, int mode, int turn) {
    if (c->id == M_MIRROR) c->aux = (c->aux & ~1) | turn;
    else c->vx = mode || turn ? 64 + 4 * mode + turn : 0;
}
Cell circuit_cell(Id id, int mode, int turn) {
    Cell c = cell(id < MAT_COUNT ? id : M_AIR);
    if (circuit_modes(id))
        configure(&c, (unsigned)mode < (unsigned)circuit_modes(id) ? mode : 0, mod(turn, circuit_turns(id)));
    return c;
}
Cell circuit_rotate(Cell c, int quarter_turns) {
    int n = circuit_turns(c.id);
    if (n > 1 && quarter_turns % n)
        configure(&c, circuit_setting(c), mod(circuit_turn(c) + quarter_turns % n, n));
    return c;
}
int circuit_period(Cell c) {
    return c.id == M_CELL ? clocks[circuit_setting(c)].value : 16;
}
bool circuit_senses(Cell c, Id sample) {
    int mode = circuit_setting(c);
    if (c.id == M_THERMAL) {
        int threshold = thermostats[mode].value;
        return threshold > 0 ? c.t >= threshold : c.t <= threshold;
    }
    if (c.id != M_SOLAR || mode < 2 || !sample) return false;
    int target = sensors[mode].value;
    return target < 0 || mat[sample].state == target;
}

int circuit_logic(Cell *p, int inputs) {
    int mode = circuit_setting(*p);
    bool rear = inputs & 1, side = inputs & 2;
    switch (mode) {
    case GATE_AND: return rear && side;
    case GATE_XOR: return rear != side;
    case GATE_OR: return rear || side;
    case GATE_INHIBIT: return rear && !side;
    case GATE_CROSS: return inputs;
    case GATE_DIV2:
    case GATE_DIV4:
        if (!rear) return 0;
        p->age = (p->age + 1) % (mode == GATE_DIV2 ? 2 : 4);
        return !p->age;
    case GATE_DELAY8:
        // Every pulse gets its own slot, even if another pulse is in flight.
        p->age = (p->age << 1) | rear;
        return p->age >> 7;
    case GATE_TOGGLE:
    case GATE_LATCH:
        // Zero is off. While on, count down to the next output pulse.
        if (mode == GATE_TOGGLE && rear) p->age = p->age ? 0 : 1;
        if (mode == GATE_LATCH) {
            if (side) p->age = 0;
            else if (rear && !p->age) p->age = 1;
        }
        if (!p->age || --p->age) return 0;
        p->age = 16;
        return 1;
    default: return rear;
    }
}

// Sample slots are real world cells. Both the preview and the simulator
// use this transform, even after rotating and pasting a blueprint.
int circuit_samples(Cell c) {
    if (c.id == M_COPY && circuit_setting(c) == LOOM_PAIR) return 4;
    if (c.id == M_PUMP && circuit_setting(c) >= PUMP_SORT) return 1;
    return 0;
}
bool circuit_specimen(Id id) {
    return id > M_FRAME && id < MAT_COUNT && id != M_COPY && id != M_STASIS;
}
Point circuit_offset(Cell c, Point center, int forward, int right) {
    static const int dx[] = {1, 0, -1, 0}, dy[] = {0, 1, 0, -1};
    int d = (circuit_turn(c) + (c.id == M_PUMP ? 3 : 0)) & 3;
    return (Point){center.x + forward * dx[d] - right * dy[d],
                   center.y + forward * dy[d] + right * dx[d]};
}
Point circuit_slot(Cell c, Point center, int i) {
    static const int slots[] = {-2, -1, 1, 2};
    if (i < 0) return circuit_offset(c, center, 0, -8);
    return circuit_offset(c, center, c.id == M_COPY ? slots[i & 3] : 1, -7);
}

// The diagram, stamp and gravity tests share a layout. Enclosing each
// loose input on all four sides keeps it in place until the clock ticks.
int circuit_kit(Cell device,bool sandbox,CircuitPart parts[CIRCUIT_KIT]) {
    int mode=circuit_setting(device),n=0;
    bool pump=device.id==M_PUMP,loom=device.id==M_COPY;
    if((!pump&&!loom)||(pump&&!mode)||(loom&&mode==LOOM_PAIR&&!sandbox))return 0;
#define AT(f,s,m) parts[n++]=(CircuitPart){(f),(s),(m)}
    AT(0,0,device.id);
    if(pump&&mode<=PUMP_SHUTTLE){
        int gap=mode==PUMP_PULL;
        AT(-1,0,M_CELL);
        AT(gap?1:4,0,M_AIR);
        AT(1+gap,0,M_PLASTEEL);AT(2+gap,0,M_GLASS);AT(3+gap,0,M_SPONGE);
    }else if(pump){
        AT(0,-1,M_CELL);AT(0,-8,M_STASIS);
        AT(1,-7,mode==PUMP_HEAT?M_WATER:mode==PUMP_FAMILY?M_CU:M_SAND);
        AT(-1,0,mode==PUMP_HEAT?M_STEAM:mode==PUMP_FAMILY?M_CU_DUST:M_SAND);
        AT(-2,0,M_INSULATOR);AT(-1,-1,M_INSULATOR);AT(-1,1,M_INSULATOR);
        AT(1,0,M_AIR);AT(0,1,M_AIR);
    }else{
        if(mode)AT(0,1,M_CELL);
        if(mode==LOOM_PAIR){
            AT(0,-8,M_STASIS);
            AT(-2,-7,M_AMETHYST);AT(-1,-7,M_GLASS);
            AT(1,-7,M_RUBY);AT(2,-7,M_SAPPHIRE);
            AT(-1,0,M_AMETHYST);AT(1,0,M_GLASS);
        }else if(mode==LOOM_REACT){
            AT(-1,0,M_WATER);AT(1,0,M_LIME);
            for(int i=-1;i<=1;i+=2){
                AT(i*2,0,M_INSULATOR);AT(i,1,M_INSULATOR);AT(i,-1,M_INSULATOR);
            }
        }else{
            AT(-1,0,M_AMETHYST);AT(1,0,M_AIR);
        }
        if(!sandbox){
            AT(0,-1,M_STARDUST);AT(0,-2,M_INSULATOR);
            if(mode!=LOOM_REACT){AT(1,-1,M_INSULATOR);AT(-1,-1,M_INSULATOR);}
        }
    }
#undef AT
    return n;
}
