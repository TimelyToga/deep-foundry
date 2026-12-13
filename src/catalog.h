#pragma once
#include "world.h"

// Items below MAT_COUNT are physical world cells. Parts are discrete cargo.
enum Item {
 P_START=MAT_COUNT-1,
 P_BRICK_MOLD, P_WIRE, P_BRONZE_GEAR, P_TUBE, P_PLATE, P_GLASS, P_RUBBER, P_COIL, P_PISTON, P_MOTOR,
 P_CABLE, P_CIRCUIT, P_BATTERY, P_CAPACITOR, P_WAFER, P_BOARD, P_ROTOR, P_FRAME, P_FILTER, P_FIBER,
 P_POLY, P_PUMP, P_VALVE, P_SENSOR, P_CORE, P_ARM, P_LENS, P_COOLANT, P_RADIATOR, P_TURBINE,
 P_COMPOSITE, P_CHIP, P_ARRAY, P_MAGNET, P_GUIDE, P_LATTICE, P_LASER, P_DRONE, P_PROCESSOR, P_SHIELD,
 P_FUSION, P_CONDENSATE, P_SUPERCONDUCTOR, P_CAVITY, P_CUBE, P_PLASMA, P_RELAY, P_SAIL, P_MATRIX, P_SPOOL,
 P_GYRO, P_KEY, P_ANCHOR, P_SINGULARITY, P_ANTIMATTER, P_SIGNAL, P_BEACON,
 P_KIT0, P_KIT1, P_KIT2, P_KIT3, P_KIT4, P_KIT5, P_KIT6, P_KIT7, ITEM_COUNT
};
enum Building {
 B_NONE, B_BELT, B_ARM, B_CRATE, B_HOPPER, B_PUMP, B_PIPE, B_OUTLET, B_SPLITTER, B_SORTER, B_LIFT,
 B_DRILL, B_KILN, B_CRUSHER, B_PRESS, B_WASHER, B_SMELTER, B_WIREMILL, B_ASSEMBLER, B_LAB,
 B_BOILER, B_TURBINE, B_SOLAR, B_POLE, B_BATTERY, B_GENERATOR, B_GEO, B_REACTOR, B_FUSION,
 B_ELECTROLYZER, B_CENTRIFUGE, B_CHEM, B_REFINERY, B_ARC, B_CHIP, B_CRYO, B_SYNTH, B_ACCEL, B_TAP,
 B_DEPOT, B_SUPPLY, B_WARP, B_LAMP, B_HEATER, B_CHILLER, B_FAN, B_MAGNET, B_EMITTER, B_SENSOR, B_SWITCH,
 B_KILN_ROOM, B_BLAST_ROOM, B_PLASMA_ROOM, B_ELEVATOR, B_COMPUTER, B_COUNT
};
enum Technology {
 T_FREE, T_POTTERY,T_BRONZE,T_CAST,T_MILL,T_STUDY,T_HARVEST,T_JETS,
 T_STEAM,T_LOGISTICS,T_WASH,T_IRON,T_STEEL,T_PRESS,T_RUBBER,T_BORE,
 T_ELECTRIC,T_WIRING,T_SOLAR,T_CELLS,T_LOGIC,T_MOTORS,T_NETWORK,T_SONAR,
 T_REFINING,T_ORGANIC,T_ALUMINIUM,T_ALLOYS,T_FLUIDS,T_ROBOTICS,T_GEOTHERMAL,T_SUIT,
 T_ARC,T_TITANIUM,T_CARBIDE,T_OPTICS,T_CHIPS,T_MAGNETS,T_DRONES,T_SHIELDS,
 T_CRYO,T_ISOTOPES,T_CONTAIN,T_FUSION,T_SUPER,T_QUANTUM,T_BEAMS,T_TELEPORT,
 T_CORE,T_STARS,T_DARK,T_FIELD,T_PHASE,T_SPIN,T_LATTICE,T_GRAVITY,
 T_RIFT,T_PRISM,T_NEGATIVE,T_FOLD,T_RESONANCE,T_ORBIT,T_TRANSMIT,T_HOME,
 TECH_COUNT
};
typedef struct {Id id;int n;} Stack;
typedef struct {const char *name;Color color;} Part;
typedef struct {
    const char *name,*help;
    int tech,watts;
    Stack cost[3];
} Machine;
typedef struct {
    const char *name,*info;
    int requires[3];
    Stack cost[3];
    int seconds;
} Tech;
typedef struct {
    const char *name,*story;
    int requires[3];
    Stack cost[4];
} Stage;
typedef struct {
    int machine, tech;
    Stack out,by;
    Stack in[4];
    int ticks; // 30 Hz
} Recipe;
enum {MAX_RECIPES=640};
extern const Part parts[ITEM_COUNT];
extern const Machine machines[B_COUNT];
extern const Tech techs[TECH_COUNT];
extern const Stage stages[TIERS];
extern const char *ages[TIERS];
extern Recipe recipes[MAX_RECIPES];
extern int recipe_count;
void define_catalog(void);
static inline const char *name_of(Id id){return id<MAT_COUNT?mat[id].name:parts[id].name;}
static inline Color tint_of(Id id){return id<MAT_COUNT?mat[id].color:parts[id].color;}
static inline int tech_tier(int tech){return tech/8;}
static inline bool processor(int b){
    return (b>=B_KILN && b<=B_ASSEMBLER) || (b>=B_ELECTROLYZER && b<=B_TAP)
        || b==B_LAB || b==B_BOILER || (b>=B_KILN_ROOM && b<=B_PLASMA_ROOM);
}
