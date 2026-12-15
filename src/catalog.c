#include "catalog.h"

const Part parts[ITEM_COUNT] = {
 [P_BRICK_MOLD]={"Casting mold",0xc98b72}, [P_WIRE]={"Copper wire",0xe7a37d},
 [P_BRONZE_GEAR]={"Bronze gear",0xe6a04e}, [P_TUBE]={"Bronze tube",0xc6a788},
 [P_PLATE]={"Metal plate",0xaab9ca}, [P_GLASS]={"Glass vial",0x93cfe4},
 [P_RUBBER]={"Rubber sheet",0x473b58}, [P_COIL]={"Copper coil",0xe1a372},
 [P_PISTON]={"Steam piston",0x93a1b3}, [P_MOTOR]={"Electric motor",0x83d1e1},
 [P_CABLE]={"Insulated cable",0x8ed3da}, [P_CIRCUIT]={"Logic board",0x78db9f},
 [P_BATTERY]={"Cell pack",0xe6dc75}, [P_CAPACITOR]={"Flux capacitor",0xa6a4f6},
 [P_WAFER]={"Silicon wafer",0x9c90bd}, [P_BOARD]={"Circuit board",0x78c9a0},
 [P_ROTOR]={"Turbine rotor",0xa5b6c8}, [P_FRAME]={"Alloy frame",0xe6bc90},
 [P_FILTER]={"Carbon filter",0x8f8b9f}, [P_FIBER]={"Resin fiber",0x9ce0b7},
 [P_POLY]={"Polymer pellet",0xc3e7d7}, [P_PUMP]={"Pressure pump",0x5acbcf},
 [P_VALVE]={"Pressure valve",0xb8b6ac}, [P_SENSOR]={"Field sensor",0xaf9df4},
 [P_CORE]={"Power core",0xffbd66}, [P_ARM]={"Servo arm",0xe6c07e},
 [P_LENS]={"Prism lens",0x8cf8ee}, [P_COOLANT]={"Coolant canister",0x5cabe9},
 [P_RADIATOR]={"Heat radiator",0x7bc4d0}, [P_TURBINE]={"Fusion turbine",0xf5a66d},
 [P_COMPOSITE]={"Composite shell",0xabc4d8}, [P_CHIP]={"Photonic chip",0xd690ef},
 [P_ARRAY]={"Sensor array",0x9fd6ef}, [P_MAGNET]={"Flux magnet",0xdf7dc1},
 [P_GUIDE]={"Drill guide",0xc5d3c1}, [P_LATTICE]={"Crystal lattice",0x8ef7ea},
 [P_LASER]={"Excimer laser",0xcc91fa}, [P_DRONE]={"Survey drone",0xa8c5b0},
 [P_PROCESSOR]={"Quantum processor",0xd7a9f8}, [P_SHIELD]={"Radiation shield",0x90baae},
 [P_FUSION]={"Fusion cell",0xffab87}, [P_CONDENSATE]={"Cryo condensate",0x7bbcff},
 [P_SUPERCONDUCTOR]={"Superconductor",0x91eff5}, [P_CAVITY]={"Resonance cavity",0x9881d7},
 [P_CUBE]={"Phase cube",0xbfa0f4}, [P_PLASMA]={"Plasma bottle",0xffb2a2},
 [P_RELAY]={"Signal relay",0xd4e27c}, [P_SAIL]={"Solar sail",0xf0dc9d},
 [P_MATRIX]={"Memory matrix",0xf1bc76}, [P_SPOOL]={"Aether spool",0x8f82ff},
 [P_GYRO]={"Gyro lattice",0xa8e4c4}, [P_KEY]={"Beacon key",0xffdd9d},
 [P_ANCHOR]={"World anchor",0xc5a5ff}, [P_SINGULARITY]={"Contained singularity",0x422b67},
 [P_ANTIMATTER]={"Antimatter capsule",0xc367f5}, [P_SIGNAL]={"Star signal",0xffd371},
 [P_BEACON]={"Orbital beacon",0xffc3aa},
 [P_KIT0]={"Field notes",0xd9c9a4}, [P_KIT1]={"Foundry data",0xffbc86},
 [P_KIT2]={"Circuit records",0x92d4eb}, [P_KIT3]={"Arc research",0xe8a7e8},
 [P_KIT4]={"Crystal survey",0x8df5ea}, [P_KIT5]={"Quantum model",0xc5a8f3},
 [P_KIT6]={"Core theory",0xffbf78}, [P_KIT7]={"Aether equations",0x98a5ff},
};

// Prices include all installation materials. Watts are rated output on sources,
// rated draw on consumers. Mechanical stations spend fuel in their recipes.
#define M(id,n) {M_##id,n}
#define P(id,n) {P_##id,n}
const Machine machines[B_COUNT] = {
 [B_NONE]={"Handwork","Craft directly from your pack.",T_FREE,0,{{0,0}}},
 [B_BELT]={"Wooden belt","Moves cargo one tile in the arrow direction.",T_FREE,0,{M(WOOD,2)}},
 [B_ARM]={"Transfer arm","Passes selected cargo from behind to the front.",T_LOGISTICS,0,{P(BRONZE_GEAR,1),P(TUBE,1),M(WOOD,2)}},
 [B_CRATE]={"Field crate","Stores cargo and expands your inventory.",T_FREE,0,{M(WOOD,12)}},
 [B_HOPPER]={"Gravity hopper","Collects loose material from above.",T_POTTERY,0,{M(BRICK,3),M(WOOD,2)}},
 [B_PUMP]={"Intake pump","Draws fluid from behind and sends it forward.",T_STEAM,0,{P(PUMP,1),P(TUBE,2)}},
 [B_PIPE]={"Ceramic pipe","Moves liquids and gases, including steam.",T_POTTERY,0,{M(CERAMIC,1),M(CLAY,1)}},
 [B_OUTLET]={"Fluid outlet","Releases pipe contents into the world.",T_STEAM,0,{M(CERAMIC,2),P(TUBE,1)}},
 [B_SPLITTER]={"Fork splitter","Alternates forward and clockwise outputs.",T_LOGISTICS,0,{P(TUBE,1),P(BRONZE_GEAR,2)}},
 [B_SORTER]={"Material sorter","Turns matching cargo clockwise. Other cargo goes straight.",T_LOGISTICS,0,{P(BRONZE_GEAR,2),P(VALVE,1),P(GLASS,1)}},
 [B_LIFT]={"Bucket lift","Lifts a stream of cargo.",T_LOGISTICS,0,{P(TUBE,2),P(BRONZE_GEAR,1),M(WOOD,2)}},
 [B_DRILL]={"Steam bore","Feed steam to mine ahead. Upgraded bores can also draw power.",T_BORE,0,{P(GUIDE,1),P(PUMP,1),P(PISTON,2)}},
 [B_KILN]={"Clay kiln","Fires brick, charcoal, glass and ceramics.",T_POTTERY,0,{M(BRICK,8),M(CLAY,4)}},
 [B_CRUSHER]={"Stamp crusher","Cracks ore for washing. Crush slag for road fill.",T_MILL,0,{M(WOOD,5),P(BRONZE_GEAR,2),P(PLATE,1)}},
 [B_PRESS]={"Swing press","Forms sheets, tubes, gears and precision parts.",T_CAST,0,{P(BRONZE_GEAR,2),M(BRONZE,2),M(WOOD,4)}},
 [B_WASHER]={"Sluice table","Adds water to crushed ore for double yield.",T_WASH,0,{M(WOOD,5),P(TUBE,2),P(PLATE,1)}},
 [B_SMELTER]={"Ceramic furnace","Burns charcoal to refine ores and blend alloys.",T_BRONZE,0,{M(BRICK,6),M(CLAY,4),P(BRICK_MOLD,1)}},
 [B_WIREMILL]={"Wire drawbench","Draws copper into fine wire at twice the hand yield.",T_MOTORS,20,{M(STEEL,4),P(MOTOR,1),P(PLATE,2)}},
 [B_ASSEMBLER]={"Steam assembler","Runs on steam. Makes parts and research kits in batches.",T_LOGISTICS,0,{P(BRONZE_GEAR,3),P(TUBE,3),P(PISTON,2)}},
 [B_LAB]={"Research bench","Keep one active for all research after surface craft.",T_STUDY,0,{M(WOOD,4),M(CLAY,4),P(GLASS,2)}},
 [B_BOILER]={"Low pressure boiler","Heats water with coal, charcoal or coke to make steam.",T_STEAM,0,{P(PLATE,3),P(TUBE,2),M(FIREBRICK,2)}},
 [B_TURBINE]={"Steam turbine","Consumes stored steam to supply the grid.",T_ELECTRIC,160,{P(ROTOR,2),P(PLATE,4),P(WIRE,4)}},
 [B_SOLAR]={"Silicon array","Needs 32 clear cells overhead. Output varies with daylight.",T_SOLAR,60,{M(GLASS,4),P(WAFER,2),P(WIRE,4)}},
 [B_POLE]={"Grid pole","Extends a local power network.",T_WIRING,0,{P(WIRE,3),M(WOOD,2)}},
 [B_BATTERY]={"Buffer bank","Stores excess charge for peak loads.",T_CELLS,160,{P(BATTERY,3),P(CABLE,2),P(PLATE,4)}},
 [B_GENERATOR]={"Gas generator","Burns oil, light oil, methane, coal gas or hydrogen.",T_ORGANIC,240,{P(MOTOR,2),P(PLATE,4),P(CABLE,2)}},
 [B_GEO]={"Vent turbine","Feed water. Place within four cells of a heat source at 120 C or above.",T_GEOTHERMAL,320,{P(ROTOR,4),P(RADIATOR,2),P(FRAME,3)}},
 [B_REACTOR]={"Isotope pile","Runs on radon or tantalum dust.",T_ISOTOPES,950,{P(SHIELD,6),P(CHIP,4),P(RADIATOR,5)}},
 [B_FUSION]={"Stellar ring","Burns heavy water in a magnetic bottle.",T_FUSION,2200,{P(TURBINE,3),P(FUSION,2),P(SHIELD,6)}},
 [B_ELECTROLYZER]={"Electrolyzer","Splits water, brine and light metal ores with current.",T_REFINING,40,{P(CABLE,3),P(PLATE,4),P(GLASS,3)}},
 [B_CENTRIFUGE]={"Density centrifuge","Recovers trace metals and separates isotopes.",T_REFINING,48,{P(MOTOR,2),P(ROTOR,2),P(PLATE,3)}},
 [B_CHEM]={"Pressure reactor","Leaches concentrates and makes polymers and reagents.",T_FLUIDS,36,{P(VALVE,3),P(FILTER,2),P(PLATE,3)}},
 [B_REFINERY]={"Fraction tower","Distills crude oil, coal tar and gases.",T_ORGANIC,44,{P(TUBE,6),P(PLATE,5),P(FILTER,2)}},
 [B_ARC]={"Plasma arc furnace","Refines refractory ores with graphite electrodes.",T_ARC,110,{P(COIL,4),P(COOLANT,2),P(CIRCUIT,4)}},
 [B_CHIP]={"Photon foundry","Patterns chips, arrays and optical processors.",T_CHIPS,80,{P(LENS,4),P(WAFER,6),P(CIRCUIT,4)}},
 [B_CRYO]={"Cryogenic column","Liquefies gases and grows superconductors.",T_CRYO,130,{P(COOLANT,6),P(RADIATOR,3),P(VALVE,4)}},
 [B_SYNTH]={"Matter synthesizer","Forms phase alloys and structures that alter gravity.",T_PHASE,270,{P(LATTICE,6),P(PLASMA,4),P(CUBE,2)}},
 [B_ACCEL]={"Particle ring","Collides plasma to make exotic matter.",T_SPIN,400,{P(MAGNET,8),P(CAVITY,4),P(COOLANT,6)}},
 [B_TAP]={"Mantle extractor","Cuts core matter and separates deep ores.",T_CORE,220,{P(COMPOSITE,6),M(CARBIDE,8),P(COOLANT,6)}},
 [B_DEPOT]={"Construction depot","Returns incoming cargo to inventory for building and crafting.",T_DRONES,4,{P(DRONE,1),P(BOARD,2),P(FRAME,2)}},
 [B_SUPPLY]={"Supply terminal","Feeds a selected item from inventory into the line ahead.",T_DRONES,4,{P(DRONE,1),P(RELAY,1),P(FRAME,2)}},
 [B_WARP]={"Fold gate","Links to the next gate with the same filter.",T_TELEPORT,40,{P(ANCHOR,1),P(CUBE,2),P(CORE,1)}},
 [B_LAMP]={"Moss lantern","Lights a tunnel with captive glow moss.",T_HARVEST,0,{M(MOSS,2),P(GLASS,1)}},
 [B_HEATER]={"Pulse heater","Heats material at its front face.",T_LOGIC,18,{P(COIL,2),P(CABLE,2),P(CIRCUIT,1)}},
 [B_CHILLER]={"Cryo plate","Cools material at its front face.",T_CRYO,30,{P(COOLANT,2),P(CABLE,3),P(PLATE,2)}},
 [B_FAN]={"Duct fan","Blows loose material and gases forward.",T_MOTORS,8,{P(ROTOR,1),P(MOTOR,1),P(PLATE,2)}},
 [B_MAGNET]={"Field magnet","Collects magnetic grains in front of the coil.",T_MAGNETS,24,{P(MAGNET,2),P(COIL,4),P(CIRCUIT,1)}},
 [B_EMITTER]={"Photon emitter","Sends photons through mirrors and prisms.",T_BEAMS,40,{P(LASER,2),P(CHIP,2),P(LENS,2)}},
 [B_SENSOR]={"Thermal sensor","Senses a matching item, hot matter or fluid in front. Pulses a wire at the rear every 16 ticks.",T_LOGIC,0,{P(CIRCUIT,1),P(GLASS,1),P(COIL,1)}},
 [B_SWITCH]={"Signal switch","Controls the machine in front. An adjacent sensor or a pulse on a rear wire turns it on.",T_NETWORK,0,{P(RELAY,1),P(CIRCUIT,1),P(PLATE,1)}},
 [B_KILN_ROOM]={"Ceramic kiln room","Enclose the space ahead in brick for bulk firing.",T_POTTERY,0,{M(BRICK,8),M(CLAY,8)}},
 [B_BLAST_ROOM]={"Iron bloomery","Enclose the space ahead in dense firebrick to smelt in bulk.",T_IRON,0,{M(FIREBRICK,12),P(PLATE,4),P(TUBE,4)}},
 [B_PLASMA_ROOM]={"Plasma crucible","Enclose the space ahead in ceramic for plasma batches.",T_FIELD,0,{M(CERAMIC,16),P(SUPERCONDUCTOR,6),P(CUBE,3)}},
 [B_ELEVATOR]={"Orbital lift","Build on a powered depot grid. Travel between charged lifts and boost the Starport.",T_TELEPORT,64,{P(ANCHOR,2),P(PLASMA,2),P(SUPERCONDUCTOR,6)}},
 [B_COMPUTER]={"Research mainframe","Run a study program with grid power and a research bench.",T_ELECTRIC,32,{P(COIL,3),M(GLASS,6),P(PLATE,4)}},
};
#undef M
#undef P

// Each age uses the previous age's research kit. Kits are copied in bulk,
// so one early production line can continue to supply the final observatory.
#define TECH(name,info,r0,r1,r2,sec,a,b,c,d,e,f) \
 {name,info,{r0,r1,r2},{{a,b},{c,d},{e,f}},sec}
const Tech techs[TECH_COUNT]={
 [T_FREE]=TECH("Wreck salvage","You have wood for belts and crates. Dig red clay west of the Hub.",-1,-1,-1,0,0,0,0,0,0,0),
 [T_POTTERY]=TECH("Warm clay","Fire bricks by hand. Build a clay kiln for charcoal and glass.",T_FREE,-1,-1,3,M_CLAY,6,0,0,0,0),
 [T_BRONZE]=TECH("Green seams","Smelt green malachite and blue cassiterite. Mix three copper with one tin.",T_POTTERY,-1,-1,5,P_BRICK_MOLD,1,M_CU_ORE,2,M_SN_ORE,1),
 [T_CAST]=TECH("Pattern casting","Cast a pair of gears and build a press to make parts in batches.",T_BRONZE,-1,-1,5,M_BRONZE,2,M_CLAY,2,0,0),
 [T_MILL]=TECH("Stamp mill","Crush ore for better yields. Fire slag, ash and glass into phosphor in the clay kiln.",T_CAST,-1,-1,6,P_BRONZE_GEAR,1,M_STONE,4,0,0),
 [T_STUDY]=TECH("Field science","Seal samples in glass vials. Build a research bench for the next age.",T_POTTERY,-1,-1,4,P_GLASS,1,M_SOIL,3,0,0),
 [T_HARVEST]=TECH("Tunnel lights","Dig faster, carry more and light shafts with moss lanterns.",T_POTTERY,-1,-1,4,M_WOOD,3,M_SAND,4,0,0),
 [T_JETS]=TECH("Courier thrusters","Upgrade your jets for the return trip from deep mines.",T_CAST,-1,-1,6,P_TUBE,2,P_WIRE,3,0,0),

 [T_STEAM]=TECH("Boiler works","Heat water with coal in a boiler. Pipe steam to the workshop.",T_CAST,T_STUDY,-1,8,P_KIT0,1,P_TUBE,2,P_PLATE,2),
 [T_LOGISTICS]=TECH("A moving line","Link machines to Dispatch for paid stock targets. Expand storage, split and sort cargo.",T_STEAM,-1,-1,9,P_KIT0,2,P_PISTON,1,P_VALVE,2),
 [T_WASH]=TECH("Heavy grains","Wash crushed ore before firing to double the direct yield.",T_MILL,-1,-1,7,P_KIT0,1,M_WATER,4,M_CU_GRIT,2),
 [T_IRON]=TECH("A hot iron bloom","Coke fires the bloomery. Fire limestone to make flux for steel.",T_STEAM,T_WASH,-1,10,P_KIT0,2,M_FE_ORE,4,M_COKE,2),
 [T_STEEL]=TECH("Carbon control","Temper iron with coke and lime. A walled bloomery saves fuel.",T_IRON,-1,-1,12,P_KIT0,2,M_FE,6,M_LIME,2),
 [T_PRESS]=TECH("Power stamping","Form iron plates, brass valves and balanced turbine rotors.",T_IRON,T_LOGISTICS,-1,9,P_KIT0,2,M_FE,4,P_PISTON,2),
 [T_RUBBER]=TECH("Amber resin","Extract resin from timber. Press it with phosphor for sun jelly, or fire it for rubber.",T_STUDY,-1,-1,7,P_KIT0,1,M_WOOD,4,M_CHAR,2),
 [T_BORE]=TECH("Shale auger","Cut a wider tunnel and run a bank of steam bores.",T_PRESS,T_STEEL,-1,11,P_KIT0,3,M_STEEL,4,P_ROTOR,1),

 [T_ELECTRIC]=TECH("A wheel of steam","Fit a turbine to the boiler. Refine the metal seams in folded gneiss.",T_STEEL,T_PRESS,-1,12,P_KIT1,2,P_ROTOR,2,P_WIRE,6),
 [T_WIRING]=TECH("Buried lines","Cover wire in rubber and extend the grid with poles.",T_RUBBER,T_ELECTRIC,-1,10,P_KIT1,2,P_WIRE,8,P_RUBBER,3),
 [T_SOLAR]=TECH("Cloud window","Cut silicon wafers for solar arrays. Leave the sky above them clear.",T_ELECTRIC,-1,-1,12,P_KIT1,2,M_QUARTZ,6,M_GLASS,4),
 [T_CELLS]=TECH("Charge storage","Store power for peak loads. Enable cell packs for flight in Settings.",T_WIRING,-1,-1,12,P_KIT1,3,M_PB,4,M_SALT,4),
 [T_LOGIC]=TECH("Printed logic","Print circuits and build sensors that react to real materials.",T_WIRING,T_SOLAR,-1,14,P_KIT1,3,P_WAFER,3,P_CABLE,4),
 [T_MOTORS]=TECH("Coils and motion","Fit an electric drawbench to the copper line. Motors also drive fans.",T_LOGIC,T_CELLS,-1,13,P_KIT1,3,P_CIRCUIT,2,P_COIL,3),
 [T_NETWORK]=TECH("Automatic control","Expand storage and link sensors to automatic switches.",T_MOTORS,T_CELLS,-1,14,P_KIT1,4,P_BATTERY,2,P_RELAY,2),
 [T_SONAR]=TECH("Echo mapping","Survey ore from the map. Bind sun jelly to electrum to carry the signal through flux gel.",T_LOGIC,-1,-1,12,P_KIT1,3,P_SENSOR,2,M_AG,4),

 [T_REFINING]=TECH("Wet concentration","Separate gases, recover trace metals and split water with current.",T_MOTORS,T_WASH,-1,15,P_KIT2,3,P_MOTOR,2,M_SALT,6),
 [T_ORGANIC]=TECH("Coal and crude","Distill crude oil or coal tar. Burn the gas and save the light oil.",T_REFINING,-1,-1,14,P_KIT2,3,P_FILTER,4,M_TAR,3),
 [T_ALUMINIUM]=TECH("Bright metal","Split bauxite for light plates and high capacity radiators.",T_REFINING,-1,-1,15,P_KIT2,3,M_AL_ORE,6,M_GRAPHITE,3),
 [T_ALLOYS]=TECH("Precision alloys","Blend invar frames and stainless steel for heat exchangers.",T_REFINING,-1,-1,16,P_KIT2,4,M_NI,4,M_CR,4),
 [T_FLUIDS]=TECH("Closed cycle","Grow glass coral from plankton and salt. Make coolant, polymers and rich ore concentrate.",T_ORGANIC,T_ALUMINIUM,-1,16,P_KIT2,4,P_VALVE,4,M_LIGHT_OIL,4),
 [T_ROBOTICS]=TECH("Servo control","Build servo arms for automated surveys and construction drones.",T_NETWORK,T_ALLOYS,T_FLUIDS,18,P_KIT2,5,P_FRAME,3,P_POLY,6),
 [T_GEOTHERMAL]=TECH("Vent power","Place a turbine near a thermal vent to run a deep factory.",T_ALLOYS,T_FLUIDS,-1,16,P_KIT2,4,P_RADIATOR,3,P_COOLANT,4),
 [T_SUIT]=TECH("Thermal seal","Cool the suit and seal the joints against the hostile lower layers.",T_FLUIDS,T_ALLOYS,-1,17,P_KIT2,4,M_STAINLESS,6,P_COOLANT,4),

 [T_ARC]=TECH("An open arc","Use graphite electrodes to refine metals from prism schist.",T_SUIT,T_ELECTRIC,-1,18,P_KIT3,4,M_GRAPHITE,8,P_COIL,4),
 [T_TITANIUM]=TECH("Titanium sponge","Reduce ilmenite and bind titanium to nickel in a superalloy.",T_ARC,-1,-1,18,P_KIT3,4,M_TI_ORE,6,M_MG,3),
 [T_CARBIDE]=TECH("Diamond crown","Bind tungsten to carbon for mantle tooling and composite shells.",T_TITANIUM,-1,-1,19,P_KIT3,5,M_W,6,M_SUPER,4),
 [T_OPTICS]=TECH("Prism optics","Polish crystal lenses. Guide light with mirrors and prisms.",T_ARC,-1,-1,17,P_KIT3,4,M_CRYSTAL,8,M_GLASS,6),
 [T_CHIPS]=TECH("Photonic logic","Use lenses to pattern light guides on gold contacts.",T_OPTICS,T_LOGIC,-1,20,P_KIT3,6,P_LENS,4,M_ELECTRUM,6),
 [T_MAGNETS]=TECH("Magnetic sorting","Pull magnetic grains from moving streams without stopping the line.",T_ARC,T_ALLOYS,-1,18,P_KIT3,4,M_ND,4,P_COIL,6),
 [T_DRONES]=TECH("Remote construction","Expand storage and build range. Connect pack supplies and factory output.",T_ROBOTICS,T_CHIPS,T_SONAR,22,P_KIT3,6,P_CHIP,4,P_ARM,3),
 [T_SHIELDS]=TECH("Self-healing field","Regenerate your shield and contain the next generation of reactors.",T_CARBIDE,T_MAGNETS,T_CHIPS,20,P_KIT3,6,P_COMPOSITE,4,P_MAGNET,3),

 [T_CRYO]=TECH("Cold separation","Separate liquid gases and condense coolant for the abyss.",T_CHIPS,T_SHIELDS,-1,21,P_KIT4,5,P_COOLANT,8,P_RADIATOR,4),
 [T_ISOTOPES]=TECH("A steady nucleus","Separate heavy water. Fuel an isotope pile with tantalum dust.",T_SHIELDS,T_REFINING,-1,22,P_KIT4,5,M_DEEPSTONE,10,P_SHIELD,4),
 [T_CONTAIN]=TECH("Plasma bottles","Hold a plasma discharge inside a mirrored cavity.",T_ISOTOPES,T_CRYO,-1,22,P_KIT4,6,M_ZR,6,P_CONDENSATE,4),
 [T_FUSION]=TECH("A captive star","Build fusion turbines and run a stellar ring on heavy water.",T_CONTAIN,T_SUPER,-1,26,P_KIT4,7,M_DEUTERIUM,10,P_CAVITY,4),
 [T_SUPER]=TECH("Zero resistance","Quench niobium in cryogenic liquid to carry current without loss.",T_CRYO,T_ISOTOPES,-1,23,P_KIT4,6,M_NB,8,M_LIQ_N,6),
 [T_QUANTUM]=TECH("Quantum memory","Expand storage with echo glass. Build processors and phase cubes.",T_CONTAIN,T_SUPER,-1,24,P_KIT4,7,P_LATTICE,6,P_SUPERCONDUCTOR,4),
 [T_BEAMS]=TECH("Guided photons","Make lasers for emitters and capture their light in gel.",T_OPTICS,T_CONTAIN,-1,22,P_KIT4,5,P_ARRAY,4,P_PLASMA,3),
 [T_TELEPORT]=TECH("A paired fold","Jump to marks with cell packs, link filtered cargo gates and build powered orbital lifts.",T_QUANTUM,T_BEAMS,-1,26,P_KIT4,8,P_PROCESSOR,4,P_LASER,3),

 [T_CORE]=TECH("Mantle tapping","Tap the core beneath abyssal rock. Keep a coolant line nearby.",T_CARBIDE,T_FUSION,-1,24,P_KIT5,6,M_CORESTONE,12,P_FUSION,3),
 [T_STARS]=TECH("The orbital loom","Draw solarium into sailcloth to catch the light of the star.",T_CORE,T_BEAMS,-1,25,P_KIT5,6,M_SOL,8,P_COMPOSITE,6),
 [T_DARK]=TECH("Negative light","Cool umbrium in a phase cube. Separate dusk dust from rising lift dust.",T_CORE,T_QUANTUM,-1,26,P_KIT5,6,M_UMB,8,P_CUBE,4),
 [T_FIELD]=TECH("Shaped gravity","Extend build range, wind gyros and open the plasma crucible.",T_STARS,T_DARK,-1,26,P_KIT5,8,M_DUSK,8,M_STARMETAL,6),
 [T_PHASE]=TECH("Matter synthesis","Tune a field with a gyroscope to grow time ice and echo glass.",T_FIELD,-1,-1,28,P_KIT5,8,P_GYRO,4,M_CORE,12),
 [T_SPIN]=TECH("Matter collisions","Drive a particle ring to turn plasma into stardust.",T_CORE,T_SUPER,-1,26,P_KIT5,7,P_MAGNET,8,P_TURBINE,3),
 [T_LATTICE]=TECH("Living lattice","Grow a memory matrix to carry the surface archive into orbit.",T_PHASE,T_SPIN,-1,28,P_KIT5,9,M_STASIS,6,M_STARDUST,10),
 [T_GRAVITY]=TECH("A patient horizon","Contain a singularity. Cancel your weight and fly freely.",T_LATTICE,T_TELEPORT,-1,30,P_KIT5,10,P_MATRIX,4,P_GYRO,6),

 [T_RIFT]=TECH("A seam in the sky","Tap the aether knots under foldstone and spin the gas into thread.",T_GRAVITY,-1,-1,28,P_KIT6,8,M_RIFTSTONE,12,P_ANCHOR,4),
 [T_PRISM]=TECH("The last colour","Bend starlight through aether and temper transparent hulls.",T_RIFT,T_BEAMS,-1,28,P_KIT6,8,M_AETHER,10,P_LASER,6),
 [T_NEGATIVE]=TECH("Opposite signs","Pair two kinds of matter in the ring. Catch the negative half.",T_RIFT,T_DARK,-1,30,P_KIT6,9,M_DUSK,12,M_AE,8),
 [T_FOLD]=TECH("The short road","Stitch two distant places to one anchor with phase alloy.",T_RIFT,T_PHASE,-1,30,P_KIT6,10,P_SPOOL,8,P_ANCHOR,6),
 [T_RESONANCE]=TECH("A voice in the static","Encode a memory matrix on a pulse of light.",T_PRISM,T_STARS,-1,32,P_KIT6,10,P_MATRIX,8,M_HULL_GLASS,8),
 [T_ORBIT]=TECH("Sail deployment","Fold a solar sail into an orbital beacon. Save room for the key.",T_FOLD,T_RESONANCE,-1,34,P_KIT6,12,P_SAIL,10,P_GYRO,6),
 [T_TRANSMIT]=TECH("One pulse, every age","Package negative matter to power the return transmission.",T_NEGATIVE,T_RESONANCE,-1,34,P_KIT7,8,M_NEGATIVE,8,P_SIGNAL,6),
 [T_HOME]=TECH("The return address","Forge a beacon key. The Hub can finally tell the fleet where to land.",T_ORBIT,T_TRANSMIT,-1,40,P_KIT7,12,P_BEACON,1,P_ANTIMATTER,4),
};
#undef TECH

const char *ages[TIERS]={
 "Surface craft","Steam & bloom","The electric grid","Deep chemistry",
 "Crystal foundries","Quantum frontier","Planet core","The open sky"
};
const Stage stages[TIERS]={
 {"Wake the Hub","The door is jammed. Cast new gears. Fire the slag and ash into phosphor to relight the Hub.",
  {T_CAST,T_MILL,T_STUDY},{{P_BRONZE_GEAR,4},{M_BRICK,8},{M_PHOSPHOR,4},{P_KIT0,2}}},
 {"Drain the shaft","Sun jelly glows under the flooded hatch. Steam lifts it. One pilot on the log. Two sets of boot prints.",
  {T_PRESS,T_STEEL,T_RUBBER},{{P_KIT1,4},{P_PISTON,6},{M_PHOTON_GEL,6},{M_STEEL,20}}},
 {"Power the receiver","Flux gel carries six pulses through the rock. Your ship used the same call on its way down.",
  {T_NETWORK,T_MOTORS,T_SONAR},{{P_MOTOR,8},{P_BATTERY,12},{M_ELECTRUM_GEL,12},{P_CABLE,60}}},
 {"Cross the black shelf","A relay still runs under the basalt. A shell of glass coral will protect the servos from the heat.",
  {T_ROBOTICS,T_SUIT,T_GEOTHERMAL},{{P_ARM,16},{P_FRAME,24},{M_CORAL,18},{M_STAINLESS,60}}},
 {"Read the crystal sea","Each crystal holds a second of flight data. Reassemble the last minute before the crash.",
  {T_CHIPS,T_SHIELDS,T_DRONES},{{P_DRONE,16},{P_SHIELD,30},{P_ARRAY,25},{P_CHIP,48}}},
 {"Recover the other log","The other pilot landed here tomorrow. A gate can carry a warning across the missing day.",
  {T_TELEPORT,T_FUSION,T_BEAMS},{{P_ANCHOR,16},{P_FUSION,20},{P_PROCESSOR,36},{P_SUPERCONDUCTOR,80}}},
 {"Hold the sky open","The star is rising twice. Anchor one horizon to the mantle before the two mornings meet.",
  {T_GRAVITY,T_LATTICE,T_SPIN},{{P_SINGULARITY,12},{P_MATRIX,40},{P_SAIL,60},{M_STARMETAL,180}}},
 {"The signal home","Six pulses return from orbit. Then a voice you know by heart. 'I see your lights. Coming in now.'",
  {T_HOME,T_ORBIT,T_TRANSMIT},{{P_BEACON,8},{P_KEY,1},{P_SIGNAL,72},{P_ANTIMATTER,32}}},
};

Recipe recipes[MAX_RECIPES];
int recipe_count;
static void add(Recipe recipe){
    if(recipe_count>=MAX_RECIPES)abort();
    recipes[recipe_count++]=recipe;
}

#define M(id,n) {M_##id,n}
#define P(id,n) {P_##id,n}
#define X {0,0}
// Station, unlock, work ticks at 30 Hz, primary output, byproduct, inputs.
// Earlier alternatives are preferred for automatic fabrication.
#define R(station,unlock,time,out,by,...) \
    add((Recipe){B_##station,T_##unlock,out,by,{__VA_ARGS__},time})

static void surface_recipes(void){
    R(NONE,FREE,21,M(SAWDUST,3),X,M(WOOD,1));
    R(NONE,FREE,30,M(WOOD,2),M(RESIN,1),M(RESIN_WOOD,3));
    R(NONE,FREE,36,M(CLAY,4),M(SAND,1),M(SILT,4),M(WATER,1));
    R(NONE,FREE,21,M(MUD,5),X,M(SOIL,3),M(WATER,2));
    R(NONE,FREE,30,M(SAND,4),X,M(SANDSTONE,3));
    R(NONE,FREE,24,M(SAND,3),M(WATER,1),M(WET_SAND,4));
    R(NONE,FREE,24,M(WATER,3),X,M(SNOW,4));
    R(NONE,FREE,30,M(WATER,4),M(STONE,1),M(PERMAFROST,5));

    R(KILN,POTTERY,24,M(BRICK,10),M(ASH,1),M(CLAY,5),M(COAL,1));
    R(NONE,POTTERY,30,M(BRICK,4),X,M(CLAY,2),M(WOOD,1));
    R(KILN,POTTERY,42,M(CHAR,6),M(CO2,1),M(WOOD,3),M(WATER,1));
    R(KILN,POTTERY,48,M(CHAR,4),M(ASH,1),M(SAWDUST,5),M(WOOD,1));
    R(KILN,POTTERY,36,M(GLASS,4),M(ASH,1),M(SAND,3),M(CHAR,1));
    R(KILN,POTTERY,24,P(GLASS,4),X,M(GLASS,2));
    R(KILN,POTTERY,36,M(CERAMIC,6),M(ASH,1),M(CLAY,3),M(SAND,2),M(CHAR,1));
    R(KILN,POTTERY,36,M(FIREBRICK,6),M(ASH,1),M(BRICK,4),M(SAND,2),M(COAL,1));
    R(KILN,MILL,21,P(BRICK_MOLD,8),X,M(BRICK,3),M(SAND,2),M(CHAR,1));
    R(NONE,POTTERY,24,P(BRICK_MOLD,2),X,M(BRICK,2),M(SAND,1));
    R(KILN,MILL,36,M(GLASS,6),X,M(GLASS_DUST,5),M(COAL,1));
    R(NONE,STUDY,36,P(KIT0,6),X,P(GLASS,1),M(SOIL,2),M(CLAY,1));
    R(NONE,HARVEST,30,M(SEED,4),M(SAWDUST,2),M(LEAF,4),M(SOIL,1));
    R(NONE,HARVEST,30,M(SEED,4),M(RESIN,1),M(PINE,4),M(SOIL,1));
    R(NONE,HARVEST,45,M(MOSS,4),M(SPORE,1),M(GRASS,3),M(WATER,1),M(ASH,1));

    R(SMELTER,BRONZE,42,M(BRONZE,4),X,M(CU,3),M(SN,1),M(CHAR,1));
    R(PRESS,CAST,24,P(BRONZE_GEAR,5),X,M(BRONZE,3),P(BRICK_MOLD,1));
    R(PRESS,CAST,20,P(TUBE,6),X,M(BRONZE,2));
    R(PRESS,CAST,18,P(PLATE,5),X,M(BRONZE,2));
    R(NONE,CAST,36,P(BRONZE_GEAR,2),X,M(BRONZE,2),M(CLAY,1));
    R(NONE,CAST,36,P(TUBE,3),X,M(BRONZE,2),M(CLAY,1));
    R(NONE,CAST,36,P(PLATE,3),X,M(BRONZE,2),M(CLAY,1));
    R(WIREMILL,MOTORS,24,P(WIRE,12),X,M(CU,2));
    R(NONE,CAST,39,P(WIRE,3),X,M(CU,1));
    R(CRUSHER,MILL,21,M(GRAVEL,5),M(SAND,2),M(STONE,5));
    R(CRUSHER,MILL,18,M(GRAVEL,4),M(GLASS_DUST,2),M(SLAG,4));
    R(CRUSHER,MILL,21,M(SAND,6),M(FLINT,1),M(GRAVEL,5));
    R(CRUSHER,MILL,18,M(GLASS_DUST,4),X,M(GLASS,4));
    R(CRUSHER,MILL,24,M(SAWDUST,10),M(BARK,2),M(WOOD,3));
    R(CRUSHER,MILL,24,M(CLAY,6),M(SAND,2),M(SOIL,6),M(WATER,1));
    R(CRUSHER,MILL,24,M(SAND,8),M(FLINT,2),M(SANDSTONE,6));
}

static void steam(void){
    R(BOILER,STEAM,30,M(STEAM,8),M(ASH,1),M(WATER,4),M(COAL,1));
    R(BOILER,STEAM,30,M(STEAM,8),M(ASH,1),M(WATER,4),M(CHAR,1));
    R(BOILER,STEAM,42,M(STEAM,20),M(ASH,1),M(WATER,10),M(COKE,1));
    R(KILN,STEAM,48,M(COKE,6),M(TAR,3),M(COAL,4));
    R(KILN,STEAM,54,M(COKE,4),M(COAL_GAS,2),M(CHAR,6));
    R(KILN,IRON,33,M(LIME,6),M(CO2,3),M(LIME_ROCK,4),M(CHAR,1));
    R(KILN,IRON,45,M(LIME,3),M(CO2,1),M(ASH,4),M(CLAY,3),M(CHAR,1));
    R(SMELTER,IRON,42,M(BRASS,6),X,M(CU,4),M(ZN,2),M(CHAR,1));
    R(SMELTER,STEEL,54,M(STEEL,6),M(SLAG,2),M(FE,6),M(COKE,1),M(LIME,1));
    R(SMELTER,STEEL,42,M(STEEL,4),M(SLAG,1),M(FE_DUST,4),M(COKE,1));
    R(PRESS,PRESS,18,P(PLATE,8),X,M(FE,2));
    R(PRESS,STEEL,18,P(PLATE,12),X,M(STEEL,2));
    R(PRESS,PRESS,24,P(VALVE,8),X,M(BRASS,3),P(TUBE,1));
    R(PRESS,PRESS,36,P(ROTOR,4),X,M(FE,3),P(PLATE,2),P(BRONZE_GEAR,1));
    R(PRESS,BORE,42,P(GUIDE,4),X,M(STEEL,3),M(QUARTZ,2),P(PLATE,2));
    R(PRESS,STEEL,30,M(SIEVE,6),X,M(STEEL,2),P(WIRE,3));
    R(ASSEMBLER,LOGISTICS,24,P(VALVE,5),X,P(TUBE,1),P(PLATE,1),M(STEAM,1));
    R(ASSEMBLER,LOGISTICS,30,P(PUMP,4),X,P(TUBE,2),P(BRONZE_GEAR,2),P(VALVE,1),M(STEAM,1));
    R(ASSEMBLER,LOGISTICS,27,P(PISTON,4),X,P(TUBE,2),P(PLATE,2),M(STEAM,1));
    R(NONE,STEAM,39,P(VALVE,2),X,P(TUBE,1),P(PLATE,1));
    R(NONE,STEAM,54,P(PUMP,1),X,P(TUBE,1),P(BRONZE_GEAR,1),P(VALVE,1));
    R(NONE,STEAM,45,P(PISTON,2),X,P(TUBE,2),P(PLATE,2));
    R(ASSEMBLER,LOGISTICS,30,P(KIT0,16),X,P(GLASS,2),M(SOIL,4),M(STEAM,1));
    R(ASSEMBLER,PRESS,45,P(KIT1,10),X,P(KIT0,2),P(ROTOR,1),M(FE,3),M(STEAM,2));
    R(WASHER,WASH,36,M(WATER,6),M(SILT,2),M(DIRTY,8),M(CHAR,1));
    R(WASHER,WASH,33,M(QUARTZ,4),M(DIRTY,1),M(SAND,6),M(WATER,1));
    R(WASHER,WASH,27,M(CLAY,6),M(DIRTY,2),M(MUD,6),M(WATER,1));
    R(WASHER,WASH,36,M(SAND,6),M(DIRTY,2),M(SILT,6),M(WATER,1));
    R(PRESS,RUBBER,24,M(RESIN,8),M(SAWDUST,3),M(RESIN_WOOD,3));
    R(PRESS,RUBBER,27,M(RESIN,5),M(SAWDUST,2),M(WOOD,4),M(WATER,1));
    R(NONE,RUBBER,42,M(RESIN,3),M(BARK,2),M(WOOD,4),M(WATER,1));
    R(KILN,RUBBER,30,M(RUBBER,6),M(ASH,1),M(RESIN,5),M(CHAR,1));
    R(PRESS,RUBBER,18,P(RUBBER,10),X,M(RUBBER,4));
    R(NONE,RUBBER,45,P(RUBBER,3),X,M(RESIN,3),M(CHAR,1));
    R(PRESS,RUBBER,21,P(FIBER,6),X,M(RESIN,2),M(SAWDUST,3));
    R(NONE,RUBBER,30,P(FIBER,4),X,M(RESIN,2),M(LEAF,2));
    R(NONE,IRON,30,M(CHALK,6),X,M(LIME,4),M(WATER,2));
    R(KILN,IRON,30,M(CEMENT,10),M(CO2,1),M(LIME,3),M(CLAY,3),M(SLAG,3));
    R(WASHER,IRON,24,M(CONCRETE_WET,48),X,M(CEMENT,10),M(GRAVEL,24),M(WATER,14));
    R(NONE,IRON,27,M(CONCRETE_WET,20),X,M(CEMENT,5),M(GRAVEL,10),M(WATER,5));
    R(PRESS,PRESS,24,M(CONCRETE,18),M(WATER,2),M(CONCRETE_WET,20));
}

static void electric(void){
    R(SMELTER,ELECTRIC,42,M(ELECTRUM,6),X,M(AU,3),M(AG,3),M(CHAR,1));
    R(SMELTER,ELECTRIC,48,M(SI,4),M(SLAG,1),M(QUARTZ,4),M(COKE,1));
    R(PRESS,SOLAR,30,P(WAFER,8),M(GLASS_DUST,1),M(SI,3),M(QUARTZ,1));
    R(ASSEMBLER,SOLAR,36,M(SOLAR,6),X,P(WAFER,2),P(WIRE,2),M(GLASS,2),M(STEAM,1));
    R(ASSEMBLER,ELECTRIC,24,P(COIL,5),X,P(WIRE,6),P(TUBE,1),M(STEAM,1));
    R(WIREMILL,MOTORS,18,P(COIL,8),X,P(WIRE,8),P(TUBE,1));
    R(WIREMILL,MOTORS,18,P(CABLE,12),X,P(WIRE,8),P(RUBBER,2));
    R(ASSEMBLER,WIRING,24,P(CABLE,6),X,P(WIRE,4),P(RUBBER,1),M(STEAM,1));
    R(ASSEMBLER,WIRING,18,M(WIRE,16),X,P(WIRE,3),M(STEAM,1));
    R(ASSEMBLER,CELLS,30,M(CELL,6),X,M(PB,2),M(ZN,2),M(BRINE,2),M(STEAM,1));
    R(ASSEMBLER,CELLS,36,P(BATTERY,4),X,M(CELL,4),P(PLATE,2),P(CABLE,2),M(STEAM,1));
    R(ASSEMBLER,CELLS,30,P(BATTERY,8),X,M(LI,3),M(MG,2),P(CABLE,3),M(STEAM,1));
    R(ASSEMBLER,CELLS,30,P(CAPACITOR,6),X,P(WIRE,3),M(CERAMIC,2),M(AG,1),M(STEAM,1));
    R(WASHER,CELLS,21,M(BRINE,20),X,M(WATER,14),M(SALT,6));
    R(NONE,CELLS,24,M(BRINE,8),X,M(WATER,6),M(SALT,2));
    R(ASSEMBLER,LOGIC,27,P(BOARD,6),X,P(FIBER,2),P(WIRE,4),M(SN,1),M(STEAM,1));
    R(ASSEMBLER,LOGIC,33,P(CIRCUIT,5),X,P(WAFER,2),P(BOARD,3),P(CABLE,2),M(STEAM,1));
    R(ASSEMBLER,LOGIC,30,P(SENSOR,4),X,P(CIRCUIT,2),P(GLASS,2),M(AG,1),M(STEAM,1));
    R(ASSEMBLER,MOTORS,39,P(MOTOR,4),X,P(COIL,3),P(ROTOR,2),P(CIRCUIT,1),M(STEAM,2));
    R(WIREMILL,MOTORS,30,P(RELAY,5),X,P(CAPACITOR,2),P(CIRCUIT,2),P(COIL,1));
    R(ASSEMBLER,NETWORK,48,P(KIT2,12),X,P(KIT1,2),P(CIRCUIT,2),P(RELAY,1),M(STEAM,2));
    R(ASSEMBLER,LOGIC,27,M(DIODE,12),X,P(WAFER,2),P(WIRE,2),M(STEAM,1));
    R(ASSEMBLER,LOGIC,27,M(LAMP,12),X,M(GLASS,3),P(WIRE,2),M(MOSS,1),M(STEAM,1));
    R(ASSEMBLER,LOGIC,27,M(HEATER,8),X,P(COIL,2),M(CERAMIC,2),M(STEAM,1));
    R(ASSEMBLER,LOGIC,27,M(COOLER,8),X,P(COIL,2),M(QUARTZ,2),M(STEAM,1));
    R(ASSEMBLER,LOGIC,27,M(THERMAL,8),X,P(SENSOR,1),M(DIODE,2),M(STEAM,1));
    R(ASSEMBLER,MOTORS,30,M(PUMP,8),X,P(PUMP,2),P(CABLE,1),M(STEAM,1));
    R(ASSEMBLER,NETWORK,30,M(VENT,10),X,P(VALVE,2),M(SIEVE,1),M(STEAM,1));
    R(ASSEMBLER,NETWORK,30,M(MEMBRANE,10),X,P(FIBER,2),P(RUBBER,2),M(STEAM,1));
    R(ASSEMBLER,SONAR,30,M(SPONGE,8),X,P(FIBER,2),M(MOSS,2),M(STEAM,1));
    R(PRESS,SONAR,24,M(WATER,2),M(SPONGE,2),M(FULL_SPONGE,2));
}

static void chemistry(void){
    R(KILN,REFINING,42,M(GRAPHITE,8),M(COAL_GAS,2),M(COKE,4),M(CLAY,1));
    R(ASSEMBLER,REFINING,33,P(FILTER,6),X,M(CHAR,3),P(FIBER,2),M(STEAM,1));
    R(ELECTROLYZER,REFINING,42,M(HYDROGEN,8),M(OXYGEN,4),M(WATER,12));
    R(ELECTROLYZER,REFINING,39,M(ALKALI,4),M(HYDROGEN,2),M(BRINE,6));
    R(CENTRIFUGE,REFINING,36,M(SULFUR,5),M(COAL_GAS,3),M(COAL,6));
    R(CENTRIFUGE,REFINING,30,M(OXYGEN,6),M(HYDROGEN,2),M(WATER,8),P(FILTER,1));
    R(CENTRIFUGE,REFINING,30,M(NITROGEN,8),M(ARGON,2),M(STEAM,3),P(FILTER,1));
    R(CENTRIFUGE,REFINING,27,M(WATER,10),M(QUARTZ,2),M(DIRTY,12));
    R(CENTRIFUGE,REFINING,36,M(CO,4),M(NI_DUST,4),M(NI_PURE,4),M(WATER,2));
    R(CENTRIFUGE,REFINING,39,M(AG,4),M(PB_DUST,5),M(PB_PURE,4),M(WATER,2));
    R(CENTRIFUGE,REFINING,42,M(AU,2),M(CU_DUST,6),M(CU_PURE,4),M(WATER,2));
    R(CENTRIFUGE,REFINING,45,M(LI,4),M(SALT,4),M(BRINE,12),P(FILTER,1));
    R(CENTRIFUGE,REFINING,45,M(MG,4),M(SALT,4),M(LIME_ROCK,8),M(BRINE,4));
    R(REFINERY,ORGANIC,45,M(OIL,8),M(METHANE,4),M(TAR,4),M(STEAM,2));
    R(REFINERY,ORGANIC,36,M(OIL,12),M(METHANE,4),M(SHALE,8),M(STEAM,2));
    R(REFINERY,ORGANIC,30,M(OIL,10),M(METHANE,6),M(PEAT,6),M(STEAM,2));
    R(REFINERY,ORGANIC,39,M(LIGHT_OIL,8),M(CREOSOTE,3),M(OIL,8),M(STEAM,2));
    R(REFINERY,ORGANIC,36,M(LUBE,8),M(PITCH,2),M(OIL,6),P(FILTER,1));
    R(REFINERY,ORGANIC,30,M(VAPOR,10),M(COAL_GAS,2),M(LIGHT_OIL,6),M(STEAM,2));
    R(REFINERY,ORGANIC,36,M(CREOSOTE,6),M(PITCH,2),M(TAR,6),M(STEAM,2));
    R(REFINERY,ORGANIC,36,M(NEON,4),M(HELIUM,4),M(ARGON,2),M(NITROGEN,4));
    R(REFINERY,ORGANIC,33,M(METHANE,8),M(CO2,2),M(BOG,6),M(STEAM,2));
    R(REFINERY,ORGANIC,39,M(RUBBER,12),M(COAL_GAS,2),M(CREOSOTE,3),M(SULFUR,1),M(VAPOR,3));
    R(PRESS,ALUMINIUM,21,P(PLATE,16),X,M(AL,3));
    R(ASSEMBLER,ALUMINIUM,36,P(RADIATOR,5),X,M(AL,3),P(TUBE,2),P(PLATE,2),M(STEAM,1));
    R(SMELTER,ALLOYS,42,M(INVAR,8),X,M(FE,5),M(NI,3),M(COKE,1));
    R(SMELTER,ALLOYS,48,M(STAINLESS,10),M(SLAG,1),M(STEEL,6),M(CR,2),M(MN,2),M(COKE,1));
    R(ASSEMBLER,ALLOYS,36,P(FRAME,6),X,M(INVAR,4),P(PLATE,4),P(TUBE,2),M(STEAM,2));
    R(CHEM,FLUIDS,36,M(ACID,10),M(FUME,1),M(SULFUR,2),M(WATER,6),M(OXYGEN,2));
    R(CHEM,FLUIDS,30,M(ACID,6),M(DIRTY,1),M(FUME,4),M(WATER,4),P(FILTER,1));
    R(CHEM,FLUIDS,42,M(STRONG_ACID,6),M(FUME,1),M(ACID,5),M(SALT,2),M(STEAM,2));
    R(CHEM,FLUIDS,39,M(POLYMER,12),M(FUME,1),M(VAPOR,6),M(HYDROGEN,2),M(SULFUR,1));
    R(CHEM,FLUIDS,30,M(POLYMER,8),M(CO2,2),M(RESIN,4),M(ALKALI,2),M(CREOSOTE,2));
    R(PRESS,FLUIDS,24,P(POLY,12),X,M(POLYMER,6));
    R(CHEM,FLUIDS,33,P(COOLANT,8),M(DIRTY,1),M(WATER,6),M(BRINE,2),P(GLASS,2),P(POLY,1));
    R(CHEM,FLUIDS,24,P(COOLANT,12),X,M(ICE,6),P(GLASS,2),P(POLY,1));
    R(CHEM,FLUIDS,36,M(INSULATOR,10),M(CO2,2),P(POLY,3),M(GLASS_DUST,4),M(ALKALI,1));
    R(CHEM,FLUIDS,36,M(PLASTEEL,12),X,M(STEEL,6),P(POLY,4),M(PITCH,2));
    R(ASSEMBLER,ROBOTICS,42,P(ARM,4),X,P(MOTOR,2),P(FRAME,2),M(LUBE,2),M(STEAM,2));
    R(ASSEMBLER,ROBOTICS,45,P(KIT3,12),X,P(KIT2,2),P(ARM,1),M(STAINLESS,3),M(STEAM,2));
    R(ASSEMBLER,GEOTHERMAL,42,P(CORE,5),X,P(BATTERY,2),P(RADIATOR,1),M(CO,2),M(STEAM,2));
}

static void crystals(void){
    R(ARC,ARC,45,M(DIAMOND,5),M(CO2,1),M(GRAPHITE,4),M(QUARTZ,2),P(COOLANT,1));
    R(ARC,ARC,48,M(STEEL,16),M(SLAG,2),M(FE,14),M(MN,2),M(GRAPHITE,1));
    R(ARC,TITANIUM,54,M(SUPER,10),M(SLAG,1),M(TI,5),M(NI,3),M(V,2),M(GRAPHITE,1));
    R(ARC,CARBIDE,54,M(CARBIDE,8),M(CO2,2),M(W,5),M(GRAPHITE,3),M(MO,1));
    R(PRESS,CARBIDE,36,P(GUIDE,12),X,M(CARBIDE,3),M(DIAMOND,2),P(PLATE,3));
    R(PRESS,CARBIDE,42,P(COMPOSITE,6),X,M(SUPER,3),M(CARBIDE,2),P(POLY,4),P(FIBER,3));
    R(CHEM,OPTICS,42,M(LUMEN,8),M(PHOSPHOR,2),M(CRYSTAL,4),M(ACID,2),M(WATER,3));
    R(CHEM,OPTICS,42,M(CRYSTAL_SEED,8),M(PHOSPHOR,2),M(CRYSTAL,3),M(SAND,4),M(ALKALI,1));
    R(CHEM,OPTICS,42,M(CRYSTAL,8),M(DIRTY,2),M(GLIMMER,8),M(ACID,2));
    R(CHEM,OPTICS,39,M(LUMEN,12),M(NEON,2),M(AMETHYST,4),M(ACID,2),M(OXYGEN,2));
    R(PRESS,OPTICS,33,P(LENS,6),M(GLASS_DUST,2),M(GLASS,4),M(CRYSTAL,3),M(DIAMOND,1));
    R(PRESS,OPTICS,24,M(MIRROR,10),X,M(GLASS,4),M(AG,2));
    R(PRESS,OPTICS,27,M(PRISM,8),X,P(LENS,2),M(QUARTZ,4));
    R(CHIP,CHIPS,42,P(CHIP,6),M(GLASS_DUST,1),P(WAFER,3),P(CIRCUIT,2),M(ELECTRUM,2),M(PT,1));
    R(CHIP,CHIPS,36,P(ARRAY,5),X,P(SENSOR,3),P(LENS,2),P(CHIP,1));
    R(CHIP,CHIPS,30,P(CIRCUIT,16),X,P(WAFER,4),P(BOARD,4),M(AU,2));
    R(CHIP,CHIPS,30,P(BOARD,16),X,P(POLY,4),M(CU,4),M(ACID,2));
    R(CHEM,MAGNETS,42,M(FERRO,10),X,M(FE_DUST,3),M(LUBE,3),M(CO,2));
    R(ASSEMBLER,MAGNETS,39,P(MAGNET,6),X,M(ND,3),P(COIL,4),M(CO,2),M(STEAM,2));
    R(PRESS,MAGNETS,27,M(MAGNET,6),X,P(MAGNET,2),M(FE,3));
    R(PRESS,MAGNETS,27,M(REPULSOR,6),X,P(MAGNET,2),M(NI,3));
    R(ASSEMBLER,DRONES,54,P(DRONE,4),X,P(ARM,2),P(ARRAY,1),P(CORE,1),M(STEAM,3));
    R(ASSEMBLER,SHIELDS,48,P(SHIELD,6),X,M(PB,5),P(COMPOSITE,2),P(MAGNET,1),M(STEAM,2));
    R(CHIP,SHIELDS,54,P(KIT4,14),X,P(KIT3,2),P(SHIELD,2),M(CRYSTAL,4),P(ARRAY,1));
    R(CHIP,SHIELDS,48,P(LATTICE,6),X,M(CRYSTAL,5),M(LUMEN,3),P(LENS,2));
}

static void quantum(void){
    R(CRYO,CRYO,42,M(LIQ_N,10),M(ARGON,2),M(NITROGEN,8),P(COOLANT,1));
    R(CRYO,CRYO,42,M(LIQ_O,10),M(ICE,2),M(OXYGEN,8),P(COOLANT,1));
    R(CRYO,CRYO,45,M(LIQ_HE,6),M(NEON,2),M(HELIUM,4),M(LIQ_N,2));
    R(CRYO,CRYO,33,M(ICE,12),X,M(WATER,12));
    R(CRYO,CRYO,36,M(DRY_ICE,6),X,M(CO2,6));
    R(CRYO,CRYO,48,M(CRYO,8),M(DRY_ICE,2),M(LIQ_N,4),M(LUMEN,3),P(POLY,2));
    R(CRYO,CRYO,45,P(CONDENSATE,6),X,M(CRYO,4),P(COOLANT,2),P(GLASS,2));
    R(CRYO,CRYO,36,M(CRYO_ICE,8),X,M(CRYO,6),M(LIQ_O,2));
    R(CENTRIFUGE,ISOTOPES,60,M(DEUTERIUM,10),M(HYDROGEN,4),M(WATER,16),P(FILTER,1));
    R(CENTRIFUGE,ISOTOPES,54,M(RADON,6),M(TA_DUST,3),M(TA_PURE,4),M(ACID,2));
    R(CENTRIFUGE,ISOTOPES,54,M(HELIUM,8),M(DEUTERIUM,4),M(RADON,2),M(HYDROGEN,8));
    R(ARC,CONTAIN,54,P(CAVITY,6),X,M(ZR,4),M(TA,2),M(CERAMIC,4),M(MIRROR,2));
    R(ARC,CONTAIN,60,P(PLASMA,6),M(ION,2),P(CAVITY,2),M(HYDROGEN,6),M(ARGON,2),P(CONDENSATE,1));
    R(ARC,CONTAIN,45,M(PLASMA,12),M(STARFIRE,2),P(PLASMA,2),M(LIQ_O,2));
    R(CRYO,SUPER,51,P(SUPERCONDUCTOR,10),X,M(NB,5),M(LIQ_HE,2),P(CABLE,3),M(TI,2));
    R(ASSEMBLER,FUSION,60,P(TURBINE,4),X,P(ROTOR,3),P(SUPERCONDUCTOR,2),M(SUPER,3),M(STEAM,3));
    R(ARC,FUSION,72,P(FUSION,5),M(PLASMA,2),P(CAVITY,2),P(SUPERCONDUCTOR,3),P(PLASMA,2),M(DEUTERIUM,5));
    R(CRYO,QUANTUM,45,M(ECHO,8),M(SHARD,2),M(GLASS,4),M(OPAL,3),P(CONDENSATE,1));
    R(CRYO,QUANTUM,54,M(ECHO,6),M(SHARD,1),M(GLASS,4),M(CRYSTAL,3),P(CONDENSATE,2));
    R(CHIP,QUANTUM,54,P(PROCESSOR,6),X,P(CHIP,4),P(LATTICE,2),M(IR,2),M(ECHO,2));
    R(CRYO,QUANTUM,60,P(CUBE,5),M(ION,1),P(PROCESSOR,2),M(ECHO,4),P(SUPERCONDUCTOR,2),M(OS,2));
    R(CHIP,BEAMS,54,P(LASER,6),X,P(ARRAY,2),P(PLASMA,2),M(NEON,3),P(LENS,2));
    R(CHEM,BEAMS,45,M(PHOTON_GEL,8),M(ION,2),M(LUMEN,4),M(NEON,2),M(POLYMER,2));
    R(CHIP,TELEPORT,63,P(ANCHOR,4),X,P(CUBE,2),P(LASER,1),P(MAGNET,2),P(CORE,1));
    R(CHIP,TELEPORT,60,P(KIT5,16),X,P(KIT4,3),P(PROCESSOR,2),P(CUBE,1),M(ECHO,4));
}

static void mantle(void){
    R(TAP,CORE,60,M(CORE,10),M(CORIUM,2),M(CORESTONE,8),M(CARBIDE,2),P(COOLANT,3));
    R(TAP,CORE,48,M(FLUX,10),M(CORE,4),M(CORIUM,6),P(CONDENSATE,2));
    R(TAP,CORE,57,M(FLUX,8),M(CORIUM,1),M(CORESTONE,8),P(PLASMA,2));
    R(ARC,STARS,66,M(STARMETAL,10),M(STARFIRE,1),M(SOL,5),M(AX,5),M(FLUX,2));
    R(ASSEMBLER,STARS,60,P(SAIL,6),X,M(STARMETAL,3),P(COMPOSITE,2),M(PHOTON_GEL,2),M(STEAM,3));
    R(CRYO,DARK,60,M(DUSK,10),M(LEVITATE,3),M(UMB,5),P(CUBE,1),P(CONDENSATE,2));
    R(TAP,FIELD,54,M(FLOAT,8),M(LEVITATE,3),M(AX,4),M(DUSK,3),M(CORE,2));
    R(CHIP,FIELD,60,P(GYRO,5),X,M(FLOAT,4),P(MAGNET,2),P(ARRAY,2),M(STARMETAL,2));
    R(ACCEL,SPIN,66,M(STARDUST,12),M(STARFIRE,3),P(PLASMA,3),M(SOL,4),M(DEUTERIUM,4));
    R(ACCEL,SPIN,72,M(STARFIRE,12),M(STARDUST,4),P(FUSION,2),M(FLUX,4));
    R(SYNTH,PHASE,60,M(STASIS,8),M(ECHO,3),M(CRYO_ICE,4),M(DUSK,4),P(GYRO,1));
    R(SYNTH,PHASE,48,M(ECHO,16),M(SHARD,4),M(OBSIDIAN,8),M(AX,3),P(CUBE,1));
    R(SYNTH,PHASE,54,M(ANTIFLUID,12),M(LEVITATE,4),M(FLOAT,3),M(WATER,8),M(DUSK,2));
    R(SYNTH,LATTICE,66,P(MATRIX,5),M(SHARD,2),P(PROCESSOR,3),M(STASIS,3),M(STARDUST,4),P(LATTICE,2));
    R(SYNTH,LATTICE,48,P(LATTICE,16),X,M(CRYSTAL_SEED,5),M(AX,4),M(STARDUST,3));
    R(SYNTH,LATTICE,54,M(NANITES,10),M(ION,2),P(CHIP,2),M(FERRO,3),M(SHARD,2));
    R(SYNTH,LATTICE,48,M(MEND,12),X,M(NANITES,4),M(STAINLESS,3),M(LUMEN,3));
    R(ACCEL,GRAVITY,90,P(SINGULARITY,3),M(ION,4),P(GYRO,3),P(FUSION,2),M(CORE,6),M(DUSK,4));
    R(SYNTH,GRAVITY,60,M(SINGULARITY,3),X,P(SINGULARITY,1),M(FLOAT,3));
    R(SYNTH,GRAVITY,60,M(VOID,2),X,P(SINGULARITY,1),M(UMB,4));
    R(CHIP,GRAVITY,72,P(KIT6,18),X,P(KIT5,3),P(MATRIX,2),P(GYRO,2),M(CORE,6));
}

static void orbit(void){
    R(TAP,RIFT,63,M(AETHER,12),M(ION,3),M(AE,5),M(RIFTSTONE,6),P(CONDENSATE,2));
    R(WIREMILL,RIFT,54,P(SPOOL,8),M(DUSK,1),M(AETHER,6),P(SUPERCONDUCTOR,3),P(FIBER,4));
    R(SYNTH,PRISM,60,M(HULL_GLASS,12),M(ION,2),M(ECHO,6),M(AETHER,4),M(PLASTEEL,3));
    R(SYNTH,PRISM,54,M(SUNSTONE,6),M(LUMEN,3),M(STARDUST,4),M(SOL,4),M(PRISM,2));
    R(ACCEL,NEGATIVE,81,M(NEGATIVE,8),M(STARFIRE,4),M(AE,4),M(UMB,4),P(SINGULARITY,1),P(PLASMA,2));
    R(SYNTH,FOLD,72,M(PHASE,12),M(LEVITATE,4),M(UMB,6),M(AE,6),P(SPOOL,2));
    R(SYNTH,FOLD,69,P(ANCHOR,10),X,M(PHASE,4),P(CUBE,3),P(GYRO,2));
    R(CHIP,RESONANCE,72,P(SIGNAL,6),M(ION,3),P(MATRIX,2),P(LASER,2),P(RELAY,4),M(AETHER,4));
    R(CHIP,RESONANCE,81,P(KIT7,12),X,P(KIT6,3),P(SIGNAL,2),P(SPOOL,4),M(HULL_GLASS,4));
    R(SYNTH,ORBIT,150,P(BEACON,1),X,M(PHASE,8),P(SAIL,6),P(ANCHOR,3),P(SIGNAL,4));
    R(ACCEL,TRANSMIT,120,P(ANTIMATTER,4),M(STARFIRE,4),M(NEGATIVE,5),P(CAVITY,4),P(SHIELD,3),P(FUSION,2));
    R(SYNTH,HOME,210,P(KEY,1),M(SHARD,8),P(MATRIX,8),P(SINGULARITY,3),P(ANTIMATTER,4),P(KIT7,8));
    R(SYNTH,HOME,180,M(COPY,1),X,P(KEY,1),P(MATRIX,4),M(PHASE,8),P(SPOOL,4));
}

// Refinery technology follows the deposit, including the two metals that
// need a separate research step within their geological age.
static int metallurgy(Element e){
    static const int tier[TIERS]={T_BRONZE,T_IRON,T_ELECTRIC,T_REFINING,
                                   T_ARC,T_ISOTOPES,T_CORE,T_RIFT};
    if(e.metal==M_TI)return T_TITANIUM;
    if(e.metal==M_AL)return T_ALUMINIUM;
    return tier[e.tier];
}

static void metals(void){
    for(int i=0;i<element_count;i++){
        Element e=elements[i];
        if(!e.ore)continue;
        // Deep veins are leaner. Increase mining and transport volume,
        // keeping the number of smelting jobs per part constant.
        int amount=ore_load(e.tier), t=metallurgy(e), time=42+6*e.tier;
        Id ore=e.ore,grit=ore+1,pure=ore+2,dust=ore+3,bar=e.metal;
        int mill=e.tier?t:T_MILL, wash=e.tier?t:T_WASH;
        int leach=e.tier>3?t:T_FLUIDS;
        int furnace=e.tier<3?B_SMELTER:e.tier==3?B_ELECTROLYZER:e.tier<=5?B_ARC:B_TAP;
        Id fuel=e.tier<3?M_CHAR:e.tier==3?M_BRINE:e.tier<=5?M_GRAPHITE:P_COOLANT;
        add((Recipe){B_CRUSHER,mill,{grit,2},X,{{ore,amount}},24});
        add((Recipe){B_WASHER,wash,{pure,2},M(DIRTY,1),{{grit,2},M(WATER,1)},30});
        add((Recipe){B_CHEM,leach,{dust,6},M(FUME,1),{{pure,2},M(ACID,1)},36});
        // A simple furnace works on raw ore. A dedicated line gives 2x
        // with washing and 3x with a chemical bath. Dust is also a fuel
        // or ingredient in its own right, so it can be ground separately.
        add((Recipe){furnace,t,{bar,4},M(SLAG,1),{{ore,amount},{fuel,1}},time});
        add((Recipe){furnace,wash,{bar,8},X,{{pure,2},{fuel,1}},time-6});
        add((Recipe){furnace,mill,{bar,12},X,{{dust,6},{fuel,1}},time-9});
        add((Recipe){furnace,mill,{bar,6},M(SLAG,1),{{grit,2},{fuel,1}},time});
        add((Recipe){B_CRUSHER,mill,{dust,3},X,{{grit,2}},30});
        // Small-batch melting supplies pourable material for the world.
        add((Recipe){furnace,t,{bar+1,8},X,{{bar,8},{fuel,1}},time-12});
    }
}

// Industrial lines use additional resources to reduce machine time per
// unit. These are optional alternatives, after the small starter batches.
// Each is a complete process so a player can dedicate one machine to it.
static void bulk(void){
    R(ASSEMBLER,PRESS,39,P(TUBE,24),X,M(BRONZE,6),P(VALVE,1),M(STEAM,3));
    R(ASSEMBLER,PRESS,39,P(BRONZE_GEAR,24),X,M(BRONZE,12),P(BRICK_MOLD,2),M(STEAM,3));
    R(ASSEMBLER,BORE,45,P(PISTON,20),X,M(STEEL,6),P(TUBE,6),M(STEAM,4));
    R(PRESS,BORE,42,P(ROTOR,16),X,M(STEEL,6),M(BRASS,3),P(BRONZE_GEAR,2));
    R(WIREMILL,MOTORS,30,P(WIRE,48),X,M(CU,8),M(BRASS,1));
    R(WIREMILL,NETWORK,30,P(CABLE,36),X,P(WIRE,24),P(RUBBER,4),M(SN,1));
    R(ASSEMBLER,NETWORK,42,P(BATTERY,20),X,M(LI,6),M(ELECTRUM,2),P(CABLE,4),M(STEAM,3));
    R(ELECTROLYZER,REFINING,45,P(WAFER,32),M(GLASS_DUST,4),M(SI,10),M(ALKALI,2));
    R(REFINERY,ORGANIC,36,M(STEAM,48),M(CO2,2),M(WATER,24),M(LIGHT_OIL,2));
    R(PRESS,FLUIDS,30,P(FIBER,24),X,P(POLY,4),M(SAWDUST,8),M(ALKALI,2));
    R(CHEM,FLUIDS,36,P(RUBBER,32),M(FUME,1),M(VAPOR,8),M(SULFUR,2),M(HYDROGEN,3));
    R(CHEM,FLUIDS,36,M(BRINE,36),X,M(WATER,24),M(SALT,12));
    R(CHEM,FLUIDS,39,P(COOLANT,32),X,M(WATER,16),M(ALKALI,4),P(POLY,4),M(LUBE,2));
    R(ASSEMBLER,ROBOTICS,54,P(MOTOR,16),X,P(ROTOR,6),P(COIL,8),M(LUBE,2),M(STEAM,5));
    R(ASSEMBLER,ROBOTICS,48,P(FRAME,20),X,M(STAINLESS,6),M(AL,8),P(TUBE,4),M(STEAM,4));
    R(CHIP,CHIPS,54,P(CHIP,24),M(GLASS_DUST,3),P(WAFER,10),M(ELECTRUM,6),M(PT,2),M(STRONG_ACID,3));
    R(CHIP,DRONES,60,P(DRONE,12),X,P(ARM,5),P(ARRAY,3),P(CORE,2),P(CHIP,2));
    R(CRYO,SUPER,60,P(SUPERCONDUCTOR,36),X,M(NB,14),M(LIQ_HE,6),M(ELECTRUM,4),M(SUPER,4));
    R(CHIP,QUANTUM,72,P(PROCESSOR,20),X,P(CHIP,12),P(LATTICE,6),M(IR,6),M(SHARD,4));
    R(TAP,CORE,75,M(CORE,48),M(FLUX,4),M(CORESTONE,60),M(STRONG_ACID,4),P(CONDENSATE,5));
    R(SYNTH,PHASE,75,P(SAIL,24),X,M(STARMETAL,10),M(ANTIFLUID,4),P(COMPOSITE,5),M(PHOTON_GEL,5));
    R(SYNTH,LATTICE,90,P(MATRIX,18),M(SHARD,5),P(PROCESSOR,8),M(STASIS,8),M(STARDUST,12),M(MEND,4));
    R(ACCEL,GRAVITY,120,P(SINGULARITY,10),M(ION,8),P(GYRO,8),P(FUSION,5),M(CORE,24),M(ANTIFLUID,6));
    R(ACCEL,RESONANCE,90,P(SIGNAL,24),M(ION,8),P(MATRIX,6),M(SUNSTONE,6),P(RELAY,8),P(SPOOL,4));
    R(SYNTH,HOME,180,P(BEACON,4),M(SHARD,6),P(ANCHOR,10),P(SAIL,16),M(PHASE,24),P(SIGNAL,12));
}

static void chambers(void){
    // Rooms offer a footprint vs. throughput choice. No technology or Hub
    // delivery requires a room or the surrender of a one-off artifact.
    R(KILN_ROOM,POTTERY,45,M(BRICK,48),M(ASH,2),M(CLAY,20),M(COAL,2));
    R(KILN_ROOM,POTTERY,45,M(CHAR,32),M(CO2,4),M(WOOD,12),M(WATER,2));
    R(KILN_ROOM,POTTERY,48,M(GLASS,32),M(ASH,2),M(SAND,18),M(CHAR,3));
    R(KILN_ROOM,POTTERY,48,M(CERAMIC,36),M(ASH,2),M(CLAY,14),M(SAND,8),M(CHAR,2));
    R(KILN_ROOM,POTTERY,51,M(FIREBRICK,36),M(ASH,2),M(BRICK,18),M(SAND,8),M(COAL,3));
    R(KILN_ROOM,STEAM,54,M(COKE,32),M(TAR,16),M(COAL,16));
    R(BLAST_ROOM,IRON,60,M(FE,40),M(SLAG,4),M(FE_PURE,8),M(COKE,2),M(LIME,2));
    R(BLAST_ROOM,IRON,60,M(BRONZE,36),M(SLAG,2),M(CU_PURE,6),M(SN_PURE,2),M(COKE,2));
    R(BLAST_ROOM,STEEL,72,M(STEEL,36),M(SLAG,4),M(FE_PURE,8),M(COKE,3),M(LIME,2));
    R(BLAST_ROOM,ALLOYS,72,M(STAINLESS,36),M(SLAG,4),M(STEEL,24),M(CR,6),M(MN,6),M(COKE,2));
    R(PLASMA_ROOM,FIELD,81,M(STARMETAL,40),M(STARFIRE,6),M(SOL,18),M(AX,18),P(PLASMA,2));
    R(PLASMA_ROOM,FIELD,81,M(CORE,48),M(CORIUM,8),M(CORESTONE,32),M(CARBIDE,4),P(PLASMA,2));
    R(PLASMA_ROOM,FIELD,84,P(FUSION,20),M(PLASMA,8),P(CAVITY,6),P(SUPERCONDUCTOR,8),P(PLASMA,6),M(DEUTERIUM,16));
    R(PLASMA_ROOM,FOLD,96,M(PHASE,48),M(LEVITATE,12),M(UMB,20),M(AE,20),P(SPOOL,4));
}
// Append new recipes to keep saved recipe numbers stable.
static void mainframe_supplies(void){
    R(ASSEMBLER,ELECTRIC,42,P(WIRE,9),X,M(CU,3),M(STEAM,1));
}
// The same substances that react in the world can also be processed in a line.
// All new routes follow the old catalog so a saved machine keeps its program.
static void luminous_materials(void){
    // The first lamp uses waste from smelting and blowing vials. A second
    // recipe lets a player who spent or discarded the waste make a fresh batch.
    R(KILN,MILL,42,M(PHOSPHOR,6),X,M(SLAG,2),M(ASH,1),M(GLASS,1));
    R(KILN,MILL,54,M(PHOSPHOR,4),M(ASH,1),M(CLAY,3),M(SAND,2),M(CHAR,1),M(GLASS,1));
    R(PRESS,RUBBER,30,M(PHOTON_GEL,4),X,M(PHOSPHOR,2),M(RESIN,2));
    R(WASHER,WASH,27,M(LUMEN,4),X,M(PHOSPHOR,2),M(WATER,2));
    R(PRESS,RUBBER,30,P(KIT0,12),X,M(PHOTON_GEL,1),P(GLASS,2),M(SOIL,2),M(LEAF,1));
    R(ASSEMBLER,PRESS,36,P(KIT1,12),X,P(KIT0,2),M(LUMEN,2),P(TUBE,1),M(STEAM,2));

    // Wet circuits trade the printed board line for conductive fluids.
    R(ASSEMBLER,SONAR,42,M(ELECTRUM_GEL,6),X,M(ELECTRUM,2),M(PHOTON_GEL,2),M(BRINE,1),M(STEAM,1));
    R(ASSEMBLER,SONAR,30,P(CIRCUIT,8),X,M(ELECTRUM_GEL,2),P(WAFER,2),P(WIRE,2),M(STEAM,1));
    R(WIREMILL,MOTORS,33,P(RELAY,8),X,M(ELECTRUM_GEL,2),M(CERAMIC,2),P(COIL,2));
    R(ASSEMBLER,NETWORK,36,P(BATTERY,8),X,M(ELECTRUM_GEL,3),M(ZN,2),P(CABLE,2),M(STEAM,1));
    R(ASSEMBLER,NETWORK,33,P(SENSOR,8),X,M(LUMEN,2),P(CIRCUIT,2),P(GLASS,2),M(STEAM,1));

    // Boiler exhaust and runoff feed a culture. The species can also be
    // collected directly, or grown in an open pond by contact.
    R(WASHER,CELLS,36,M(PLANKTON,6),M(SPORE,1),M(LEAF,3),M(ASH,1),M(WATER,3),M(CO2,1));
    R(WASHER,CELLS,27,M(PLANKTON,4),M(SPORE,2),M(MOSS,3),M(WATER,3));
    R(WASHER,CELLS,36,M(MOSS,6),X,M(SPORE,1),M(SOIL,2),M(DIRTY,3));
    R(WASHER,REFINING,36,M(NECTAR,6),M(SILT,1),M(LEAF,4),M(DIRTY,3),M(CO2,1));
    R(WASHER,FLUIDS,30,M(CORAL,6),X,M(PLANKTON,3),M(SALT,3));
    R(CHEM,FLUIDS,39,M(HIVE,6),X,M(NECTAR,3),M(MOSS,3));
    R(CHEM,FLUIDS,36,M(BIOGEL,6),X,M(NECTAR,3),M(PLANKTON,3));
    R(CHEM,FLUIDS,36,P(COOLANT,16),M(DIRTY,2),M(BIOGEL,3),M(WATER,8),P(GLASS,3));
    R(ASSEMBLER,ROBOTICS,36,P(FRAME,10),X,M(CORAL,4),M(STAINLESS,3),P(TUBE,3),M(STEAM,2));
    R(PRESS,CARBIDE,39,P(COMPOSITE,10),X,M(CORAL,4),M(HIVE,3),M(CARBIDE,2),P(FIBER,4));
    R(PRESS,OPTICS,30,P(LENS,8),M(GLASS_DUST,1),M(CORAL,4),M(LUMEN,2),M(QUARTZ,2));
    R(CHIP,CHIPS,39,P(CHIP,8),M(GLASS_DUST,1),P(WAFER,3),P(LENS,1),M(ELECTRUM_GEL,3),M(HIVE,2));
    R(CHIP,SHIELDS,45,P(LATTICE,8),X,M(CORAL,3),M(LUMEN,3),M(CRYSTAL,3),P(LENS,1));

    // Preserve the signal in an echo crystal, then copy it into living amber.
    R(CRYO,QUANTUM,42,M(ECHO,8),X,M(ELECTRUM_GEL,6),M(LIQ_N,2),M(GLASS,2));
    R(CHIP,QUANTUM,54,P(PROCESSOR,8),X,M(SHARD,3),M(ECHO,2),P(CHIP,4),P(LATTICE,2));
    R(SYNTH,SPIN,57,M(SHARD,8),M(HIVE,2),M(STARDUST,5),M(BIOGEL,5));
    R(ASSEMBLER,STARS,57,P(SAIL,10),X,M(STARMETAL,4),M(HIVE,4),M(PHOTON_GEL,3),M(STEAM,3));
    R(SYNTH,LATTICE,60,P(MATRIX,8),X,M(SHARD,4),M(STASIS,3),P(PROCESSOR,3),M(HIVE,4));
    R(CHIP,RESONANCE,66,P(SIGNAL,10),M(ION,2),P(MATRIX,2),M(ELECTRUM_GEL,4),P(LASER,2),M(SHARD,3));

    // Drones can gather moss, loam and water. An orchard can keep growing
    // without a manual leaf harvest. Spores feed back into moss cultivation.
    R(WASHER,FLUIDS,42,M(SEED,4),M(SPORE,2),M(MOSS,2),M(SOIL,2),M(WATER,2));

    // Allow the remaining hand products on physical lines. The sluice and
    // reactor preserve the product pairs of their world contact reactions.
    R(PRESS,RUBBER,36,M(WOOD,4),M(RESIN,2),M(RESIN_WOOD,6));
    R(WASHER,WASH,27,M(MUD,6),X,M(SILT,3),M(WATER,3));
    R(CHEM,FLUIDS,36,M(CHALK,6),M(STEAM,6),M(LIME,6),M(WATER,6));
}
#undef R
#undef X
#undef M
#undef P

void define_catalog(void){
    recipe_count=0;
    surface_recipes();
    steam();
    electric();
    chemistry();
    crystals();
    quantum();
    mantle();
    orbit();
    metals();
    bulk();
    chambers();
    mainframe_supplies();
    luminous_materials();
}
