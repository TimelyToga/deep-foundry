#include "world.h"

Material mat[MAT_COUNT];
const char *states[]={"Solid","Powder","Liquid","Gas","Energy"};
const Element elements[]={
#define E(k,n,o,a,b,d,f,v,l,p) {M_##k,M_##k##_ORE,0,0,l},
#define A(k,n,b,d,f,v,x,y,p) {M_##k,0,M_##x,M_##y,-1},
#include "metals.def"
#undef A
#undef E
};
const int element_count=COUNT(elements);
Reaction reactions[512];
int reaction_count;
int16_t contact[MAT_COUNT][MAT_COUNT];

static void changes(int id,int threshold,int hot,int cold_threshold,int cold){
    mat[id].melt=threshold; mat[id].hot=hot;
    mat[id].freeze=cold_threshold; mat[id].cold=cold;
}
static void phase(int solid,int liquid,int t){
    mat[solid].melt=t; mat[solid].hot=liquid;
    mat[liquid].freeze=t-4; mat[liquid].cold=solid;
}
static void add(int a,int b,int x,int y,int heat,int chance,int minimum){
    if(reaction_count>=COUNT(reactions) || contact[a][b]){
        fprintf(stderr,"Duplicate or excess rule for %s + %s\n",mat[a].name,mat[b].name);abort();
    }
    reactions[reaction_count]=(Reaction){a,b,x,y,heat,chance,minimum};
    ++reaction_count;
    contact[a][b]=reaction_count;
    contact[b][a]=-reaction_count;
}
static void metal(int id,const char *name,const char *dust,const char *melt,const char *vapor,Color tint,int density,int fusion,int boil,int prop){
    int ductile=prop|METAL|WIRE;
    int k= (id==M_CU || id==M_AU || id==M_AG)?20:12;
    mat[id-1]=(Material){dust,tint,POWDER,density*7/10,0,k,20,ductile};
    mat[id]=(Material){name,tint,SOLID,density,0,k,20,ductile};
    mat[id+1]=(Material){melt,tint,LIQUID,density*9/10,0,k+1,fusion+202,ductile|LIT|HOT};
    mat[id+2]=(Material){vapor,tint,GAS,6,0,4,boil+335,prop|LIT|HOT};
    for(int j=id-1;j<=id+2;j++) mat[j].base=id;
    phase(id,id+1,fusion);
    phase(id+1,id+2,boil);
    changes(id-1,fusion,id+1,0,0);
}
static void ore(int id,const char *name,const char *crushed,const char *washed,Color tint,int d,int level,int fusion,int traits){
    mat[id-4]=(Material){name,tint,SOLID,d/2+1120,level,9,ambient(depths[level]),VEIN|(traits&LIT)};
    mat[id-3]=(Material){crushed,tint,POWDER,d/2+590,0,6,20,traits};
    mat[id-2]=(Material){washed,tint,POWDER,d/2+750,0,8,20,traits};
    for(int j=id-4;j<=id-2;j++) mat[j].base=id;
    changes(id-4,fusion+380,id+1,0,0);
    changes(id-3,fusion+170,id+1,0,0);
    changes(id-2,fusion+30,id+1,0,0);
    add(id-3,M_WATER,id-2,M_DIRTY,0,5,-273);
    add(id-2,M_ACID,id-1,M_DIRTY,18,3,-273);
    add(id-3,M_CHAR,id+1,M_CO2,190,4,max_i(190,fusion-70));
    add(id-4,M_STRONG_ACID,id-2,M_FUME,10,3,-273);
}
void define_matter(void){
    memset(contact,0,sizeof(contact)); reaction_count=0;
#define M(k,n,c,s,d,h,a,t,p) mat[M_##k]=(Material){n,c,s,d,h,a,t,p};
#include "matter.def"
#undef M
#define E(k,n,o,a,b,d,f,v,l,p) metal(M_##k,n,n " dust","Molten " n,n " vapor",b,d,f,v,p); ore(M_##k,o,"Crushed " o,n " concentrate",a,d,l,f,p);
#define A(k,n,b,d,f,v,x,y,p) metal(M_##k,n,n " dust","Molten " n,n " vapor",b,d,f,v,p);
#include "metals.def"
#undef A
#undef E
    for(int i=0;i<element_count;i++){
        Element e=elements[i]; if(!e.mixA)continue;
        Id b=has(e.mixB,METAL)?e.mixB+1:e.mixB;
        add(e.mixA+1,b,e.metal+1,e.metal+1,35,2,-273);
        add(e.mixA-1,has(e.mixB,METAL)?e.mixB-1:b,e.metal-1,e.metal-1,10,2,115);
    }
    phase(M_ICE,M_WATER,2);
    phase(M_WATER,M_STEAM,100);
    phase(M_SALT,M_MOLTEN_SALT,801);
    phase(M_POLYMER,M_MELT_POLY,161);
    phase(M_SULFUR,M_SULFUR_MELT,116);
    phase(M_GLASS,M_GLASS_MELT,1460);
    phase(M_OBSIDIAN,M_LAVA,1060);
    phase(M_SLAG,M_SLAG_MELT,1220);
    phase(M_PITCH,M_TAR,52);
    phase(M_HONEY,M_NECTAR,41);
    phase(M_CRYO_ICE,M_CRYO,-142);
    phase(M_CRYO,M_MIST,-31);
    phase(M_LIQ_N,M_NITROGEN,-195);
    phase(M_LIQ_O,M_OXYGEN,-182);
    phase(M_LIQ_HE,M_HELIUM,-268);
    phase(M_DRY_ICE,M_CO2,-78);
    phase(M_CORE,M_FLUX,473);
#define HOTTER(a,t,b) changes(M_##a,t,M_##b,0,0)
    HOTTER(SNOW,2,WATER); HOTTER(SAND,1510,GLASS_MELT); HOTTER(QUARTZ,1540,GLASS_MELT);
    HOTTER(GLASS_DUST,1330,GLASS_MELT); HOTTER(SANDSTONE,1450,GLASS_MELT);
    HOTTER(GRANITE,1215,LAVA); HOTTER(BASALT,1150,LAVA); HOTTER(STONE,1270,LAVA);
    HOTTER(SHALE,1120,LAVA); HOTTER(GNEISS,1230,LAVA); HOTTER(GRAVEL,1250,LAVA);
    HOTTER(CLAY,490,BRICK); HOTTER(BRICK,1640,LAVA); HOTTER(MUD,123,CLAY);
    HOTTER(WET_SAND,103,SAND); HOTTER(PERMAFROST,4,MUD); HOTTER(LIME_ROCK,840,LIME);
    HOTTER(MARBLE,890,LIME); HOTTER(CHALK,460,LIME); HOTTER(RESIN,112,RUBBER);
    HOTTER(SULFUR_MELT,327,FUME); HOTTER(CONCRETE,1330,SLAG_MELT);
    HOTTER(CRYSTAL,1230,LUMEN); HOTTER(AMETHYST,1380,LUMEN);
    HOTTER(NANITES,322,SLAG); HOTTER(MEND,418,SLAG); HOTTER(VIRUS,90,ASH);
    HOTTER(CORAL,320,CHALK); HOTTER(PLANKTON,65,DIRTY); HOTTER(SPONGE,400,CHAR);
    HOTTER(BIOGEL,111,DIRTY); HOTTER(HIVE,138,NECTAR); HOTTER(STASIS,1110,ECHO);
    HOTTER(DUSK,860,AETHER); HOTTER(LEVITATE,470,FLOAT);
    HOTTER(PHOSPHOR,700,LUMEN); HOTTER(FERRO,470,FE_DUST); HOTTER(WIRE,1085,SLAG_MELT);
    HOTTER(RELIC,1402,ELECTRUM_MELT); HOTTER(PLATING,1500,STEEL_MELT);
    HOTTER(SHARD,770,STARDUST); HOTTER(DEUTERIUM,103,STEAM);
#undef HOTTER
    changes(M_SLUSH,6,M_WATER,-7,M_ICE);
    changes(M_OIL,237,M_VAPOR,-28,M_PITCH);
    changes(M_LIGHT_OIL,146,M_VAPOR,-56,M_PITCH);
    changes(M_LUBE,282,M_VAPOR,-41,M_PITCH);
    changes(M_CREOSOTE,263,M_VAPOR,-19,M_PITCH);
    changes(M_VAPOR,610,M_COAL_GAS,138,M_LIGHT_OIL);
    changes(M_BRINE,110,M_STEAM,-20,M_ICE);
    changes(M_DIRTY,106,M_STEAM,-6,M_ICE);
    changes(M_FOAM,81,M_STEAM,-10,M_SNOW);
    changes(M_FUME,920,M_ION,-33,M_SULFUR);
    changes(M_CORIUM,5300,M_PLASMA,1680,M_SLAG);
    changes(M_LUMEN,1610,M_ION,-7,M_CRYSTAL);
    changes(M_PHOTON_GEL,233,M_BEAM,0,M_SUNSTONE);
    changes(M_ELECTRUM_GEL,610,M_ELECTRUM_DUST,-24,M_ECHO);
    changes(M_ANTIFLUID,455,M_AETHER,-56,M_FLOAT);
    changes(M_AETHER,2370,M_PLASMA,-140,M_DUSK);
    changes(M_STARDUST,2270,M_STARFIRE,-76,M_SHARD);
#define R(a,b,c,d,h,n) add(M_##a,M_##b,M_##c,M_##d,h,n,-273)
    R(WATER,LAVA,STEAM,OBSIDIAN,0,1); R(WATER,FIRE,STEAM,SMOKE,-12,1);
    R(WATER,FLAME,STEAM,MIST,0,1); R(CO2,FIRE,CO2,SMOKE,-50,1);
    R(FOAM,FIRE,STEAM,MIST,-60,1); R(FIRE,OXYGEN,FLAME,FIRE,210,1);
    R(EMBER,OXYGEN,FIRE,FLAME,180,2); R(STEAM,ICE,WATER,WATER,0,2);
    R(LAVA,ICE,BASALT,STEAM,18,1); R(ICE,SALT,SLUSH,BRINE,-7,2);
    R(SALT,WATER,BRINE,BRINE,0,3); R(WATER,SAND,WET_SAND,WET_SAND,0,18);
    R(WATER,SOIL,MUD,MUD,0,69); R(WATER,SILT,MUD,MUD,0,4);
    R(WATER,ASH,DIRTY,SILT,0,3); R(DIRTY,CHAR,WATER,ASH,0,5);
    R(DIRTY,GRAVEL,WATER,SILT,0,31); R(WATER,LIME,STEAM,CHALK,126,1);
    R(CHALK,SAND,CEMENT,CEMENT,0,11); R(CEMENT,WATER,CONCRETE_WET,CONCRETE_WET,7,1);
    R(ACID,LIME,SALT,STEAM,105,1); R(ACID,ALKALI,BRINE,BRINE,44,1);
    R(ACID,LIME_ROCK,CO2,CHALK,22,2); R(FUME,WATER,ACID,ACID,12,4);
    R(ACID,BRINE,DIRTY,SALT,8,6); R(WATER,SPONGE,AIR,FULL_SPONGE,0,1);
    R(WATER,SAPPHIRE,ICE,SAPPHIRE,-14,4); R(WATER,RUBY,STEAM,RUBY,60,7);
    R(BRINE,FE,DIRTY,RUST,3,67); R(HYDROGEN,RUST,STEAM,FE_DUST,120,7);
    R(COAL,EMBER,COKE,COAL_GAS,9,5); R(WOOD,EMBER,CHAR,FIRE,43,6);
    // Chips bind to resin to recover one block. Two blocks here would
    // create a self-supplying press, kiln and boiler loop from five wood.
    R(RESIN,SAWDUST,WOOD,AIR,0,3); R(POLYMER,GLASS,HULL_GLASS,HULL_GLASS,0,20);
    R(WATER,SEED,AIR,SAPLING,0,2); R(SEED,MUD,SAPLING,SOIL,0,1);
    R(MOSS,WATER,SPORE,PLANKTON,0,30); R(KELP,BRINE,KELP,PLANKTON,0,40);
    R(PLANKTON,SALT,CORAL,CORAL,0,6); R(CORAL,PLANKTON,CORAL,CORAL,0,40);
    R(VINE,WATER,VINE,NECTAR,0,50); R(SPORE,SOIL,FUNGUS,MYCO,0,2);
    R(SPORE,MUD,FUNGUS,MYCO,0,1); R(SPORE,WOOD,CAP,MYCO,0,18);
    R(MYCO,PEAT,MYCO,FUNGUS,0,6); R(NECTAR,MOSS,HIVE,HIVE,0,8);
    R(NECTAR,PLANKTON,BIOGEL,BIOGEL,0,2); R(BIOGEL,SEED,SAPLING,SAPLING,0,1);
    R(BIOGEL,WOOD,VINE,VINE,0,4); R(BIOGEL,FUNGUS,CAP,SPORE,0,10);
    R(MEND,VIRUS,BIOGEL,MOSS,0,1); R(NANITES,MEND,SLAG,SPARK,21,1);
    R(CRYSTAL_SEED,BRINE,CRYSTAL,CRYSTAL_SEED,0,3);
    R(CRYSTAL_SEED,LUMEN,CRYSTAL,CRYSTAL,0,2);
    R(CRYSTAL_SEED,DIRTY,AMETHYST,CRYSTAL_SEED,0,3);
    add(M_SLAG,M_ASH,M_PHOSPHOR,M_GRAVEL,-58,3,240);
    R(PHOTON_GEL,ELECTRUM_DUST,ELECTRUM_GEL,ELECTRUM_GEL,12,3);
    R(ELECTRUM_GEL,CRYO,ECHO,CRYO_ICE,-116,1);
    R(SPORE,DIRTY,MOSS,MOSS,0,9);
    R(PHOSPHOR,WATER,LUMEN,LUMEN,0,4); R(PHOSPHOR,RESIN,PHOTON_GEL,PHOTON_GEL,0,4);
    R(FE_DUST,LUBE,FERRO,FERRO,0,1); R(MAGNET,FE_DUST,MAGNET,FERRO,1,100);
    R(SPARK,BRINE,HYDROGEN,OXYGEN,3,3); R(SPARK,NEON,ION,NEON,0,2);
    R(SPARK,ARGON,PLASMA,ARGON,210,4); R(SPARK,CRYSTAL,BEAM,CRYSTAL,0,2);
    R(SPARK,FERRO,MAGNET,FE,0,5); R(SPARK,LEVITATE,ANTIFLUID,ANTIFLUID,0,2);
    R(ARC,LUMEN,PLASMA,ION,321,3); R(PLASMA,DEUTERIUM,STARFIRE,HELIUM,255,2);
    R(PLASMA,HELIUM,STARFIRE,STARDUST,256,6); R(PLASMA,CRYO,STARDUST,ION,-147,1);
    R(CRYO,LAVA,OBSIDIAN,GLASS_DUST,-231,1); R(CRYO,WATER,SLUSH,ICE,-19,3);
    R(CRYO,LUMEN,STASIS,ECHO,-60,1); R(CRYO,ANTIFLUID,STASIS,DUSK,-44,2);
    R(ANTIFLUID,WATER,AETHER,MIST,0,3); R(AETHER,CRYSTAL,LEVITATE,FLOAT,0,5);
    R(DUSK,LUMEN,ECHO,NEGATIVE,1,1); R(FLUX,DUSK,CORE,STARDUST,0,3);
    R(FLUX,CRYO,CORE,STASIS,-112,1); R(STARDUST,BIOGEL,SHARD,HIVE,0,3);
    R(STARDUST,QUARTZ,PRISM,OPAL,0,2); R(RELIC,MEND,SHARD,MEND,1,2);
    R(CORIUM,WATER,SLAG,STEAM,65,3); R(RADON,MOSS,SPORE,VIRUS,1,6);
    R(SLAG_MELT,WATER,PUMICE,STEAM,24,2); R(ACID,RUST,DIRTY,FE_DUST,18,5);
    R(ACID,SLAG,DIRTY,GRAVEL,4,5); R(BIOGEL,ASH,SEED,SOIL,0,5);
    R(MUD,BOG,PEAT,METHANE,0,30); R(PLANKTON,OIL,CO2,FOAM,0,13);
#undef R
    for(int i=1;i<MAT_COUNT;i++) if(has(i,METAL) && mat[i].state==LIQUID){
        add(i,M_WATER,mat[i].base,M_STEAM,23,1,-273);
    }
}

// The field guide uses these hints alongside the live phase and reaction tables.
const char *behavior(Id id){
    switch(id){
    case M_FRAME:return "Remove this building with the dismantle tool.";
    case M_SAND:return "Forms sloped molds for metal. Wet grains stick. At 1510 °C it melts into glass.";
    case M_WATER:return "Flows into connected chambers. Pressure drives jets through pinholes.";
    case M_SEED:return "Water a seed or scatter it on mud to grow a new canopy.";
    case M_SAPLING:return "Climbs toward the sky, then fans out into leaves.";
    case M_SPORE:return "Settles on damp earth or wood and fruits into luminous mushrooms.";
    case M_VINE:return "Hangs in strands. A drop of water feeds nectar production.";
    case M_KELP:return "Grows toward the surface of water. Brine grows plankton.";
    case M_PLANKTON:return "Colonizes water in light. Feed salt to build a coral reef.";
    case M_CORAL:return "Builds reefs by capturing passing plankton.";
    case M_BIOGEL:return "Feeds living colonies and sprouts seeds. Heat sterilizes it.";
    case M_SLAG:return "Fire with ash and glass in the clay kiln. Loose slag touching ash at 240 C also gives phosphor and gravel.";
    case M_PHOSPHOR:return "Relights the Hub. Mix with water for liquid light or amber resin for sun jelly.";
    case M_LUMEN:return "Carries current. Crystal seeds absorb this light and solidify it.";
    case M_PHOTON_GEL:return "Mix with electrum dust to make flux gel. Heat releases a beam. Cold locks the light in sunstone.";
    case M_ELECTRUM_GEL:return "A conductive ink for wet circuits. Freeze below -24 C for echo glass.";
    case M_NECTAR:return "Feeds glow moss to form hive amber. Mix with starlight plankton for culture gel.";
    case M_HIVE:return "Living insulation. Use in photonic chips, solar sails or memory matrices.";
    case M_STARDUST:return "Contact with culture gel creates a memory shard and hive amber.";
    case M_MOSS:return "Touch water for spores and plankton. Add nectar instead to grow hive amber.";
    case M_CRYSTAL_SEED:return "Grows cyan in brine and violet in tailwater.";
    case M_CELL:return "Sends pulses to all four sides. Choose a period from 16 to 64 ticks in Circuits.";
    case M_WIRE:return "Carries a charge one pixel per tick. Insulate returning loops.";
    case M_DIODE:return "Passes a pulse forward. Open Circuits for gates, counters, delays, memory and crossings.";
    case M_LAMP:return "Glows gold for the duration of a passing electrical pulse.";
    case M_HEATER:return "Pulses heat nearby matter. Keep the feed wire cool.";
    case M_COOLER:return "Refrigerates adjacent cells while charged.";
    case M_PUMP:return "Lift liquid or open Z to move solid pieces, separate metals and sort by heat.";
    case M_THERMAL:return "Sends a pulse when hot or cold. Set the temperature in Circuits and connect a cooler or heater.";
    case M_SOLAR:return "Detects light. Use Circuits to sense liquid, powder, gas or any occupied pixel.";
    case M_PRISM:return "Splits an incoming photon into two perpendicular rays.";
    case M_MIRROR:return "Turns a photon at a right angle. Arrange mirrors in a loop.";
    case M_BEAM:return "Crosses glass, water and air. Charges conductors and heats opaque matter.";
    case M_LIGHTNING:return "Forks down through air and energizes the surface it strikes.";
    case M_MAGNET:return "Pulls iron dust, ferrofluid and magnetic grains through open space.";
    case M_REPULSOR:return "Pushes magnetic grains away. Pair with a lodestone.";
    case M_VENT:return "Gas passes through one pixel of this material. Liquids stay trapped.";
    case M_MEMBRANE:return "Passes liquid through a one-pixel wall and catches suspended grains.";
    case M_SIEVE:return "Passes powders through a single layer. Retains liquid.";
    case M_FOAM:return "Buoyant bubbles make a temporary firebreak on top of fuel.";
    case M_GEYSER:return "A spring that replenishes water when its top is clear.";
    case M_HOT_ROCK:return "An inexhaustible heat source. Power a geothermal generator nearby.";
    case M_COLD_ROCK:return "Absorbs heat indefinitely. Build a freezer around it.";
    case M_SUNSTONE:return "Emits photons in the selected direction. In triggered mode a wire pulse fires the beam.";
    case M_CONCRETE_WET:return "Pour it into forms. It sets in about four seconds.";
    case M_FULL_SPONGE:return "Heat above boiling to squeeze steam out of the sponge.";
    case M_ACID:return "Leaches concentrates, etches metals and dissolves stone. Glass contains it.";
    case M_STRONG_ACID:return "Digests even metal veins. Use ceramic or aerogel vessels.";
    case M_NANITES:return "Converts exposed metals into more swarm. Heat or repair swarms stop it.";
    case M_MEND:return "Reclaims rust and grey swarms. Repairs archive alloy.";
    case M_VIRUS:return "Consumes living matter. Heat, snow or repair swarms contain it.";
    case M_FLOAT:return "Lifts nearby loose material against gravity.";
    case M_STASIS:return "Suspends nearby motion. Cut a window in the field to release it.";
    case M_VOID:return "Erases adjacent loose matter. Use as a drain.";
    case M_COPY:return "Samples left and prints right. Feed stardust in expeditions. Open Z for clocked prints and reactions.";
    case M_SINGULARITY:return "Pulls loose matter inward. A dense core flashes into stardust.";
    case M_NEGATIVE:return "Cancels ordinary matter in a burst of light. Confine behind shield glass.";
    case M_STORM:return "Rains snow or water and occasionally forks into lightning.";
    case M_CORE:return "Inside the mantle. Feed it to a core tap to restore the orbital beacon.";
    case M_SHARD:return "Recover from buried observatories. Reduces research time at the Hub.";
    case M_COAL_SEAM:return "Mining releases coal. Fuel the kiln or process it into coke.";
    case M_INSULATOR:return "A heat barrier. Separates hot and cold compartments.";
    case M_RESIN_WOOD:return "Harvest amberwood and press it for resin.";
    case M_CRYO:return "Freezes water on contact. Quench liquid light to make time ice.";
    case M_DEUTERIUM:return "A fuel for contained fusion. Plasma splits it into starfire and helium.";
    case M_FERRO:return "Responds to magnets and carries current. Electrify to freeze into lodestone.";
    default: break;
    }
    Material m=mat[id];
    if(m.base){
        if(id==m.base-4)return "A mineral seam. Crush the ore, then wash and leach for higher yield.";
        if(id==m.base-3)return "Wash with water for concentrate. A hot charcoal bed also works.";
        if(id==m.base-2)return "Leach with acid to obtain fine metal dust.";
        if(id==m.base-1)return "Loose grains conduct heat and current. Melt them to pour a cast.";
        if(id==m.base+1){
            if(m.temp>=mat[M_SAND].melt)return "May melt sand. Use dense firebrick for the mold. Quench once the surface levels.";
            return "Pour into a sand mold. Quench with water once level, or mix two melts.";
        }
        if(id==m.base+2)return "Rises and condenses into droplets on a cold ceiling.";
        return "Refined metal conducts heat and current. Remelt or use in fabrication.";
    }
    if(has(id,FLASH))return "Volatile gas. Keep sparks out of enclosed pockets.";
    if(has(id,FUEL))return "Combustible. Heat spreads the fire. Water cools the surface.";
    if(has(id,RISES))return "Falls upward. Collect at the ceiling of a chamber.";
    if(has(id,WIRE))return "Carries current. Watch the charge overlay to trace a pulse.";
    if(has(id,LIT))return "Emits light. Can illuminate a buried workshop.";
    if(m.state==GAS)return m.density>10?"Dense gas pools in low spaces. Vent it from below.":"Drifts upward and expands into open chambers.";
    if(m.state==LIQUID)return "Flows around obstacles and separates into layers by density.";
    if(m.state==POWDER)return "Falls and settles into piles. A hopper can collect it.";
    if(m.state==ENERGY)return "Short lived. Transfers heat and energy on contact.";
    return "Holds its shape. Build a wall or carve channels into it.";
}
