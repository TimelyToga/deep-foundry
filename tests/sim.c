// Headless regression tests. Use the same clock and page scheduling as play.
#include "world.h"

#define CHECK(expr)                                                                                          \
    do {                                                                                                     \
        if (!(expr)) {                                                                                       \
            fprintf(stderr, "simulation %s, line %d, tick %u: %s\n", __func__, __LINE__, w->tick, #expr);    \
            return false;                                                                                    \
        }                                                                                                    \
    } while (0)

static void step(World *w, int n) {
    while (n--) {
        tick_clock(w);
        sim_tick(w, 0, 48, 256, 176);
    }
}
static int count(const World *w, Id id) {
    int total = 0;
    for (const Chunk *c = w->head; c; c = c->next)
        for (int i = 0; i < AREA; i++) total += c->c[i].id == id;
    return total;
}
static void tank(World *w, int x, int y, int width, int height) {
    rect_cells(w, x - 1, y, 1, height, M_INSULATOR);
    rect_cells(w, x + width, y, 1, height, M_INSULATOR);
    rect_cells(w, x - 1, y + height, width + 2, 1, M_INSULATOR);
}
static bool wires(World *w) {
    // East and west pulses encounter both 8-cell block and 64-cell page
    // boundaries. The first pulse must advance exactly one wire per tick.
    put(w, -70, 63, cell(M_CELL));
    rect_cells(w, -69, 63, 77, 1, M_WIRE);
    put(w, -64, 63, cell(M_DIODE));
    put(w, 7, 63, cell(M_LAMP));
    put(w, 70, -65, cell(M_CELL));
    rect_cells(w, 55, -65, 15, 1, M_WIRE);
    put(w, 60, -65, cell(M_DIODE));
    step(w, 15);
    CHECK(!read_cell(w, -69, 63).aux);
    for (int i = 0; i < 77; i++) {
        step(w, 1);
        CHECK(read_cell(w, -69 + i, 63).aux == 12);
        CHECK(!read_cell(w, -68 + i, 63).aux);
        if (i < 9) CHECK(read_cell(w, 69 - i, -65).aux == 12);
        CHECK(!read_cell(w, 60, -65).aux);
        CHECK(!read_cell(w, 59, -65).aux);
        if (i >= 16) CHECK(read_cell(w, -85 + i, 63).aux == 12);
    }
    return true;
}
static bool optics(World *w) {
    put(w, -4, 10, cell(M_SUNSTONE));
    put(w, -1, 10, cell(M_GLASS));
    put(w, 0, 10, cell(M_SOLAR));
    put(w, 0, 11, cell(M_LAMP));
    step(w, 7);
    CHECK(read_cell(w, 0, 10).aux == 12);
    step(w, 1);
    CHECK(read_cell(w, 0, 11).aux == 12);
    step(w, 5);
    CHECK(read_cell(w, 0, 10).aux == 6);
    put(w, -1, 24, cell(M_BEAM));
    put(w, 0, 24, cell(M_PRISM));
    Cell mirror = cell(M_MIRROR);
    mirror.aux = 1;
    put(w, 5, 24, cell(M_BEAM));
    put(w, 6, 24, mirror);
    step(w, 1);
    CHECK(read_cell(w, -1, 21).vy == -1 && matter(w, -1, 21) == M_BEAM);
    CHECK(read_cell(w, -1, 25).vy == 1 && matter(w, -1, 25) == M_BEAM);
    CHECK(read_cell(w, 5, 27).vy == 1 && matter(w, 5, 27) == M_BEAM);
    return true;
}
static bool gravity(World *w) {
    put(w, -65, -1, cell(M_GRAVEL));
    step(w, 1);
    CHECK(matter(w, -65, 0) == M_GRAVEL);
    step(w, 3);
    CHECK(matter(w, -65, 9) == M_GRAVEL);
    w->gravity = 2;
    rect_cells(w, -24, 64, 48, 1, M_GLASS);
    Cell fast = cell(M_SAND);
    fast.vy = 12;
    fast.vx = 4;
    put(w, 0, 62, fast);
    // The diagonal path between two touching corners is sealed.
    rect_cells(w, 63, 64, 2, 1, M_GLASS);
    rect_cells(w, 62, 63, 1, 2, M_GLASS);
    put(w, 64, 63, cell(M_GLASS));
    put(w, 63, 63, fast);
    step(w, 5);
    CHECK(count(w, M_SAND) == 2 && matter(w, 63, 63) == M_SAND);
    CHECK(matter(w, 1, 63) == M_SAND);
    w->gravity = -1;
    put(w, 96, 64, cell(M_GRAVEL));
    step(w, 2);
    CHECK(matter(w, 96, 61) == M_GRAVEL);
    return true;
}
static bool piles(World *w) {
    tank(w, -50, 0, 100, 96);
    rect_cells(w, -6, 7, 12, 20, M_SAND);
    rect_cells(w, -35, 12, 6, 7, M_WET_SAND);
    step(w, 160);
    CHECK(count(w, M_SAND) == 240 && count(w, M_WET_SAND) == 42);
    int prev = 0, peak = 0;
    for (int x = -25; x <= 25; x++) {
        int h = 0;
        while (matter(w, x, 95 - h) == M_SAND) h++;
        CHECK(abs(h - prev) <= 1);
        peak = max_i(peak, h);
        prev = h;
    }
    CHECK(peak >= 10 && !w->active_blocks);
    put(w, 0, 96, cell(M_AIR));
    step(w, 3);
    CHECK(matter(w, 0, 96) == M_SAND || matter(w, 0, 97) == M_SAND);
    return true;
}
static bool water(World *w) {
    tank(w, -71, 30, 142, 40);
    rect_cells(w, -71, 50, 71, 20, M_WATER);
    step(w, 140);
    CHECK(count(w, M_WATER) == 1420);
    for (int x = -71; x <= 70; x++) {
        CHECK(matter(w, x, 59) == M_AIR);
        CHECK(matter(w, x, 60) == M_WATER && matter(w, x, 69) == M_WATER);
    }
    CHECK(!w->active_blocks);
    uint64_t before = w->changed;
    step(w, 8);
    CHECK(w->changed == before);
    // A hole in the wall releases a horizontal jet from the sleeping lake.
    put(w, 71, 69, cell(M_AIR));
    step(w, 1);
    Cell jet = read_cell(w, 72, 69);
    CHECK(jet.id == M_WATER && jet.vx >= 2);
    step(w, 3);
    CHECK(count(w, M_WATER) == 1420);
    return true;
}
static bool communicating(World *w) {
    tank(w, -15, 15, 31, 51);
    rect_cells(w, -2, 15, 5, 50, M_INSULATOR);
    rect_cells(w, -15, 36, 13, 30, M_WATER);
    rect_cells(w, -2, 65, 5, 1, M_WATER);
    rect_cells(w, 3, 64, 13, 2, M_WATER);
    step(w, 260);
    CHECK(count(w, M_WATER) == 421);
    for (int x = -15; x <= 15; x++) {
        if (abs(x) <= 2) continue;
        CHECK(!matter(w, x, 49) && matter(w, x, 50) == M_WATER);
    }
    CHECK(!w->active_blocks);
    return true;
}
static bool wood_recovery(World *w) {
    // Pressing four wood plus water gives five resin and two chips. Cutting a
    // fifth wood adds three chips. Recombining them must never give ten wood.
    for (int i = 0; i < 5; i++) {
        int x = i * 3;
        tank(w, x, 42, 1, 2);
        put(w, x, 42, cell(M_SAWDUST));
        put(w, x, 43, cell(M_RESIN));
    }
    step(w, 120);
    CHECK(count(w, M_WOOD) == 5 && !count(w, M_SAWDUST) && !count(w, M_RESIN));
    return true;
}
static bool layers(World *w) {
    tank(w, 0, 39, 1, 32);
    rect_cells(w, 0, 39, 1, 6, M_GRAVEL);
    rect_cells(w, 0, 45, 1, 14, M_WATER);
    rect_cells(w, 0, 59, 1, 12, M_LIGHT_OIL);
    tank(w, 16, 59, 1, 12);
    rect_cells(w, 16, 59, 1, 10, M_WATER);
    rect_cells(w, 16, 69, 1, 2, M_SAWDUST);
    step(w, 120);
    CHECK(matter(w, 16, 59) == M_SAWDUST && matter(w, 16, 60) == M_SAWDUST);
    CHECK(matter(w, 16, 70) == M_WATER);
    for (int y = 39; y < 71; y++)
        CHECK(matter(w, 0, y) == (y < 51 ? M_LIGHT_OIL : y < 65 ? M_WATER : M_GRAVEL));
    CHECK(!w->active_blocks);
    return true;
}
static bool filters(World *w) {
    Id barriers[] = {M_MEMBRANE, M_SIEVE, M_VENT};
    Id samples[] = {M_WATER, M_GRAVEL, M_HELIUM};
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            int x = 3 * (3 * i + j);
            tank(w, x, 59, 1, 10);
            put(w, x, 58, cell(M_INSULATOR));
            put(w, x, 64, cell(barriers[i]));
            put(w, x, j == 2 ? 65 : 63, cell(samples[j]));
        }
    step(w, 16);
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            int x = 3 * (3 * i + j);
            int y = i == j ? (j == 2 ? 59 : 68) : (j == 2 ? 65 : 63);
            CHECK(matter(w, x, y) == samples[j] && matter(w, x, 64) == barriers[i]);
        }
    return true;
}
static bool fields(World *w) {
    put(w, -1, 63, cell(M_STASIS));
    put(w, 3, 65, cell(M_SAND));
    put(w, 4, 63, cell(M_WATER));
    put(w, 5, 63, cell(M_HOT_ROCK));
    put(w, 1, 61, cell(M_FIRE));
    put(w, 0, 64, cell(M_GEYSER));
    step(w, 50);
    CHECK(read_cell(w, 4, 63).t == 19 && read_cell(w, 1, 61).age == 0);
    CHECK(matter(w, 3, 65) == M_SAND && count(w, M_WATER) == 1);
    put(w, -1, 63, cell(M_AIR));
    step(w, 1);
    CHECK(matter(w, 3, 66) == M_SAND && read_cell(w, 1, 60).age == 1);
    step(w, 5);
    CHECK(count(w, M_WATER) >= 2);
    w->gravity = 0;
    put(w, -64, 30, cell(M_MAGNET));
    put(w, -53, 30, cell(M_NI_DUST));
    put(w, -53, 31, cell(M_CU_DUST));
    put(w, 63, 30, cell(M_REPULSOR));
    put(w, 65, 30, cell(M_NI_DUST));
    step(w, 15);
    CHECK(matter(w, -63, 30) == M_NI_DUST && matter(w, -53, 31) == M_CU_DUST);
    CHECK(!matter(w, 65, 30) && count(w, M_NI_DUST) == 2);
    return true;
}
static bool heat(World *w) {
    w->gravity = 0;
    put(w, -1, 64, cell(M_WATER));
    put(w, 0, 64, cell(M_LAVA));
    put(w, -1, 33, cell(M_CU_MELT));
    put(w, 0, 33, cell(M_SN_MELT));
    put(w, 63, 32, cell(M_COLD_ROCK));
    put(w, 64, 32, cell(M_WATER));
    put(w, 91, 39, cell(M_HOT_ROCK));
    put(w, 92, 39, cell(M_WATER));
    put(w, -2, 29, cell(M_HOT_ROCK));
    put(w, -1, 29, cell(M_THERMAL));
    put(w, 0, 29, cell(M_LAMP));
    put(w, 7, 3, cell(M_THERMAL));
    put(w, 8, 3, cell(M_LAMP));
    step(w, 1);
    CHECK(matter(w, -1, 64) == M_STEAM && matter(w, 0, 64) == M_OBSIDIAN);
    step(w, 15);
    CHECK(read_cell(w, 0, 29).aux == 12 && !read_cell(w, 8, 3).aux);
    CHECK(w->observed[M_BRONZE_MELT] && count(w, M_BRONZE_MELT) + count(w, M_BRONZE) == 2);
    CHECK(matter(w, 64, 32) == M_ICE && w->observed[M_STEAM]);
    CHECK(matter(w, 92, 39) != M_WATER);
    return true;
}
static bool deep_seam(World *w) {
    // A cut into a resting seam should go back to sleep. An actual heat
    // source in the same opening must still conduct into the ore.
    w->terrain = PLANET;
    Point seam;
    CHECK(terrain_source(M_NB_ORE, &seam));
    Pos x = seam.x, y = seam.y;
    CHECK(matter(w, x, y) == M_NB_ORE && read_cell(w, x, y).t == ambient(y));
    put(w, x + 1, y, cell(M_AIR));
    for (int i = 0; i < 2; i++) {
        tick_clock(w);
        sim_tick(w, x, y, CH, CH);
    }
    CHECK(!w->active_blocks && read_cell(w, x, y).t == ambient(y));
    put(w, x + 1, y, cell(M_HOT_ROCK));
    tick_clock(w);
    sim_tick(w, x, y, CH, CH);
    CHECK(read_cell(w, x, y).t > ambient(y));
    CHECK(terrain_source(M_CORE, &seam));
    CHECK(read_cell(w, seam.x, seam.y).t == mat[M_CORE].temp);
    return true;
}
static bool life(World *w) {
    rect_cells(w, -30, 68, 25, 1, M_SOIL);
    put(w, -18, 46, cell(M_SPORE));
    put(w, 32, 64, cell(M_SEED));
    put(w, 32, 65, cell(M_MUD));
    tank(w, 63, 65, 1, 8);
    rect_cells(w, 63, 66, 1, 7, M_BRINE);
    put(w, 63, 65, cell(M_CRYSTAL_SEED));
    tank(w, 70, 65, 1, 8);
    rect_cells(w, 70, 66, 1, 7, M_DIRTY);
    put(w, 70, 65, cell(M_CRYSTAL_SEED));
    rect_cells(w, -50, 99, 9, 1, M_STORM);
    step(w, 450);
    CHECK(count(w, M_MYCO) > 1 && count(w, M_CAP) > 1);
    CHECK(count(w, M_WOOD) >= 12 && count(w, M_LEAF) > 20);
    CHECK(count(w, M_CRYSTAL) == 7 && count(w, M_AMETHYST) == 7);
    CHECK(count(w, M_STORM) == 9 && w->observed[M_WATER]);
    return true;
}
static bool actuators(World *w) {
    w->gravity = 0;
    put(w, -1, 63, cell(M_CELL));
    put(w, 0, 63, cell(M_PUMP));
    put(w, 0, 64, cell(M_WATER));
    put(w, -2, 63, cell(M_HEATER));
    put(w, -3, 63, cell(M_WATER));
    put(w, -1, 62, cell(M_COOLER));
    put(w, -1, 61, cell(M_WATER));
    step(w, 16);
    CHECK(read_cell(w, 0, 63).aux == 12 && matter(w, 0, 64) == M_WATER);
    step(w, 1);
    CHECK(read_cell(w, 0, 62).vy == -5 && !matter(w, 0, 64));
    step(w, 1);
    CHECK(matter(w, -1, 61) == M_ICE && w->observed[M_STEAM]);
    return true;
}
static bool transitions(World *w) {
    w->gravity = 0;
    put(w, -1, 32, cell(M_CRYO));
    put(w, 0, 32, cell(M_LUMEN));
    put(w, 63, 65, cell(M_WATER));
    put(w, 64, 65, cell(M_FIRE));
    put(w, 23, 12, cell(M_CONCRETE_WET));
    put(w, -10, 24, cell(M_FIRE));
    put(w, -11, 24, cell(M_OXYGEN));
    put(w, 51, 29, cell(M_SINGULARITY));
    step(w, 1);
    CHECK(matter(w, 63, 65) == M_STEAM && matter(w, 64, 65) == M_SMOKE);
    CHECK(matter(w, -10, 24) == M_FLAME && matter(w, -11, 24) == M_FIRE);
    for (int i = 1; i <= 24; i++) {
        put(w, 52, 29, cell(M_GRAVEL));
        step(w, 1);
        CHECK(read_cell(w, 51, 29).aux == i % 24);
    }
    CHECK(w->burst_count && matter(w, 52, 29) == M_STARDUST);
    CHECK(matter(w, -1, 32) == M_STASIS && matter(w, 0, 32) == M_ECHO);
    step(w, 90);
    CHECK(matter(w, 23, 12) == M_CONCRETE_WET);
    step(w, 1);
    CHECK(matter(w, 23, 12) == M_CONCRETE);
    CHECK(!count(w, M_FIRE) && !count(w, M_FLAME) && w->pollution > 0);
    return true;
}
static bool distant(World *w) {
    Pos x = -((Pos)1 << 42) - 1, y = -((Pos)1 << 40) - 1;
    put(w, x, y, cell(M_GRAVEL));
    step(w, 8);
    CHECK(matter(w, x, y) == M_GRAVEL && !w->active_cells);
    tick_clock(w);
    sim_anchor(w, x, y);
    sim_tick(w, 0, 0, 64, 64);
    CHECK(matter(w, x, y + 1) == M_GRAVEL);
    tick_clock(w);
    sim_tick(w, x, y, 64, 64);
    CHECK(matter(w, x, y + 3) == M_GRAVEL);
    CHECK(w->resident < 10 && !w->io_error);
    return true;
}
static bool replay(World *w) {
    // A reversed page allocation order must not affect the simulation.
    World repeat;
    world_init(&repeat, w->seed, EMPTY);
    for (int i = 0; i < 2; i++) {
        World *target = i ? &repeat : w;
        for (int y = -1; y <= 1; y++)
            for (int x = -1; x <= 1; x++) chunk_at(target, i ? -x : x, i ? -y : y);
        tank(target, -48, -20, 96, 90);
        for (int id = 1; id < MAT_COUNT; id++) put(target, id % 60 - 30, id / 60 - 4, cell(id));
        step(target, 24);
    }
    bool equal = w->resident == repeat.resident && w->changed == repeat.changed;
    for (Chunk *c = w->head; c && equal; c = c->next) {
        Chunk *d = chunk_at(&repeat, c->x, c->y);
        equal = c->pending == d->pending && !memcmp(c->c, d->c, AREA * sizeof(Cell));
    }
    world_free(&repeat);
    CHECK(equal);
    return true;
}
static bool light_chemistry(World *w) {
    // Each two-cell chamber straddles a chunk boundary. Only ordinary
    // contact reactions can create the products.
    struct { Id a,b,out,by; int ta,tb; } rows[] = {
        {M_SLAG,M_ASH,M_SLAG,M_ASH,21,21},
        {M_SLAG,M_ASH,M_PHOSPHOR,M_GRAVEL,470,470},
        {M_PHOTON_GEL,M_ELECTRUM_DUST,M_ELECTRUM_GEL,M_ELECTRUM_GEL,21,21},
        {M_ELECTRUM_GEL,M_CRYO,M_ECHO,M_CRYO_ICE,19,-120},
        {M_SPORE,M_DIRTY,M_MOSS,M_MOSS,21,21}
    };
    for(int i=0;i<COUNT(rows);i++){
        int y=i*6;
        rect_cells(w,-2,y-1,4,3,M_INSULATOR);
        Cell a=cell(rows[i].a),b=cell(rows[i].b);
        a.t=rows[i].ta;b.t=rows[i].tb;
        put(w,-1,y,a);put(w,0,y,b);
    }
    step(w,240);
    for(int i=0;i<COUNT(rows);i++){
        Id a=matter(w,-1,i*6),b=matter(w,0,i*6);
        if(!((a==rows[i].out&&b==rows[i].by)||(b==rows[i].out&&a==rows[i].by))){
            fprintf(stderr,"Chamber %d has %s and %s\n",i,mat[a].name,mat[b].name);
            return false;
        }
    }
    puts("Heat threshold, flux gel, echo glass and glow moss contact reactions passed.");
    return true;
}
int test_sim(void) {
    bool (*tests[])(World *) = {wires,         optics,    gravity,     piles,   water,
                                communicating, layers,    filters,     fields,  heat,
                                life,          actuators, transitions, distant, replay, deep_seam, wood_recovery, light_chemistry};
    int failures = 0;
    for (int i = 0; i < COUNT(tests); i++) {
        World world;
        world_init(&world, 42, EMPTY);
        failures += !tests[i](&world);
        world_free(&world);
    }
    return failures;
}
