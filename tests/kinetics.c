#define _POSIX_C_SOURCE 200809L
#include "circuit.h"
#include "game.h"
#include <unistd.h>

// Use the same fixture in four orientations at a negative four-chunk corner.
// Local +x is the output, local +y is clockwise from the output.
typedef struct {
    Game *g;
    int dx, dy, offset;
} Rig;

static Point position(Rig *r, int x, int y) {
    x -= r->offset;
    return (Point){-CH + r->dx * x - r->dy * y, -CH + r->dy * x + r->dx * y};
}

static Cell get(Rig *r, int x, int y) {
    Point p = position(r, x, y);
    return read_cell(&r->g->w, p.x, p.y);
}

static void set(Rig *r, int x, int y, Cell c) {
    Point p = position(r, x, y);
    put(&r->g->w, p.x, p.y, c);
}

#define CHECK(cond)                                                                                          \
    do {                                                                                                     \
        if (!(cond)) {                                                                                       \
            Cell c = get(r, 0, 0);                                                                           \
            fprintf(stderr, "kinetics %s line %d, tick %u, %s turn %d: %s\n", __func__, __LINE__,            \
                    r->g->w.tick, circuit_mode(c.id, circuit_setting(c)), circuit_turn(c), #cond);           \
            return false;                                                                                    \
        }                                                                                                    \
    } while (0)

static void setup(Rig *r, Id id, int mode, int turn) {
    static const int dx[] = {1, 0, -1, 0}, dy[] = {0, 1, 0, -1};
    world_free(&r->g->w);
    world_init(&r->g->w, 832, EMPTY);
    r->g->w.gravity = 0;
    r->g->w.creative = true;
    r->dx = dx[turn];
    r->dy = dy[turn];
    // Place long strokes across a chunk edge, with the pump six cells back.
    r->offset = id == M_PUMP && (mode == PUMP_PULL || mode == PUMP_PUSH) ? 6 : 0;
    set(r, 0, 0, circuit_cell(id, mode, turn + (id == M_PUMP)));
}

static void run(Rig *r, int ticks) {
    while (ticks--) {
        tick_clock(&r->g->w);
        sim_tick(&r->g->w, -CH, -CH, CH, CH);
    }
}

static void pulse(Rig *r, int x, int y) {
    Cell c = cell(M_WIRE);
    c.aux = 12;
    set(r, x, y, c);
    run(r, 1);
}

static bool ports(Rig *r) {
    const Id devices[] = {M_PUMP, M_COPY};
    for (int i = 0; i < COUNT(devices); i++) {
        Id id = devices[i];
        for (int mode = 1; mode < circuit_modes(id); mode++) {
            bool stroke = id == M_PUMP && mode <= PUMP_SHUTTLE;
            int x = stroke ? -1 : 0, y = stroke ? 0 : id == M_COPY ? 1 : -1;
            setup(r, id, mode, 0);
            // Direct light on the input must not count as electricity.
            Cell beam = cell(M_BEAM);
            beam.vx = -x;
            beam.vy = -y;
            set(r, x, y, beam);
            run(r, 1);
            CHECK(!get(r, 0, 0).aux && !get(r, x, y).id);
            // Energize every wrong face at once.
            for (int a = -1; a <= 1; a++) {
                for (int b = -1; b <= 1; b++) {
                    if (abs(a) + abs(b) != 1 || (a == x && b == y)) continue;
                    Cell c = cell(M_WIRE);
                    c.aux = 12;
                    set(r, a, b, c);
                }
            }
            run(r, 2);
            CHECK(!get(r, 0, 0).aux && !get(r, 0, 0).age && !get(r, 0, 0).vy);
            pulse(r, x, y);
            CHECK(get(r, 0, 0).aux == 12);
            set(r, x, y, cell(M_LAMP));
            run(r, 1);
            CHECK(!get(r, x, y).aux && get(r, 0, 0).vy);
            run(r, 10);
            CHECK(get(r, 0, 0).aux == 1 && get(r, 0, 0).vy);
            run(r, 1);
            CHECK(!get(r, 0, 0).aux && !get(r, 0, 0).vy);
        }
    }
    return true;
}

static bool strokes(Rig *r) {
    const Id row[] = {M_PLASTEEL, M_HULL_GLASS, M_GLASS, M_MIRROR, M_INSULATOR, M_MEMBRANE,
                      M_SIEVE, M_VENT, M_SPONGE, M_FULL_SPONGE, M_GLASS, M_PLASTEEL};
    for (int turn = 0; turn < 4; turn++) {
        for (int pull = 0; pull <= 1; pull++) {
            int start = 1 + pull, end = 2 - pull;
            setup(r, M_PUMP, pull ? PUMP_PULL : PUMP_PUSH, turn);
            for (int i = 0; i < COUNT(row); i++)
                set(r, start + i, 0, circuit_cell(row[i], 0, 1));
            set(r, 0, 1, cell(M_LAMP));
            run(r, 3);
            pulse(r, -1, 0);
            CHECK(!get(r, 0, 0).age && get(r, start, 0).id == row[0]);
            run(r, 1);
            CHECK(get(r, 0, 0).age == 1 && !get(r, 0, 0).vy && !get(r, 0, 1).aux);
            CHECK(!get(r, pull ? 13 : 1, 0).id);
            for (int i = 0; i < COUNT(row); i++)
                CHECK(get(r, end + i, 0).id == row[i]);
            CHECK(circuit_turn(get(r, end + 3, 0)) == 1);
        }
    }
    for (int pull = 0; pull <= 1; pull++) {
        setup(r, M_PUMP, pull ? PUMP_PULL : PUMP_PUSH, 2);
        for (int i = 1; i <= 13; i++) set(r, i + pull, 0, cell(M_GLASS));
        pulse(r, -1, 0);
        run(r, 1);
        CHECK(!get(r, 0, 0).age && get(r, 0, 0).vy);
        for (int i = 1; i <= 13; i++) CHECK(get(r, i + pull, 0).id == M_GLASS);
        CHECK(!get(r, pull ? 1 : 14, 0).id);
    }
    const Id stops[] = {M_CU_ORE, M_PUMP, M_FRAME, M_SAND};
    for (int i = 0; i < COUNT(stops); i++) {
        setup(r, M_PUMP, PUMP_PUSH, 1);
        set(r, 1, 0, cell(M_GLASS));
        set(r, 2, 0, cell(stops[i]));
        pulse(r, -1, 0);
        run(r, 1);
        CHECK(!get(r, 0, 0).age && get(r, 0, 0).vy);
        CHECK(get(r, 1, 0).id == M_GLASS && get(r, 2, 0).id == stops[i] && !get(r, 3, 0).id);
    }
    return true;
}

// Evict every test chunk before saving. The queued work must resume from
// compressed bytes alone, including a pulse received on the last tick.
static bool checkpoint(Rig *r) {
    Game *g = r->g;
    Cell before = get(r, 0, 0);
    tick_clock(&g->w);
    CHECK(chunk_at(&g->w, 8, 8));
    world_trim(&g->w, 1);
    CHECK(g->w.resident == 1 && g->w.stored && !g->w.io_error);
    char path[] = "/tmp/starfall-kinetics-XXXXXX";
    int fd = mkstemp(path);
    CHECK(fd >= 0);
    close(fd);
    bool ok = save_game(g, path) && load_game(g, path);
    unlink(path);
    CHECK(ok);
    Cell after = get(r, 0, 0);
    CHECK(!memcmp(&before, &after, sizeof before));
    return true;
}

static bool shuttle(Rig *r) {
    setup(r, M_PUMP, PUMP_SHUTTLE, 3);
    set(r, 1, 0, cell(M_GLASS));
    set(r, 2, 0, cell(M_VENT));
    set(r, 7, 0, cell(M_STASIS)); // Freeze only the far end.
    pulse(r, -1, 0);
    run(r, 1);
    CHECK(get(r, 0, 0).vy && !get(r, 0, 0).age);
    CHECK(get(r, 1, 0).id == M_GLASS && get(r, 2, 0).id == M_VENT && !get(r, 3, 0).id);
    set(r, 7, 0, cell(M_AIR));
    pulse(r, -1, 0); // Ignored during cooldown. Removing the obstacle cannot restart a stroke.
    CHECK(checkpoint(r));
    run(r, 11);
    CHECK(!get(r, 0, 0).age && !get(r, 0, 0).aux && !get(r, 0, 0).vy);
    pulse(r, -1, 0);
    run(r, 1);
    CHECK(get(r, 0, 0).age == 1 && !get(r, 1, 0).id && get(r, 3, 0).id == M_VENT);
    set(r, 1, 0, cell(M_PLASTEEL));
    run(r, 12);
    pulse(r, -1, 0);
    run(r, 1);
    CHECK(get(r, 0, 0).age == 1 && get(r, 0, 0).vy && get(r, 1, 0).id == M_PLASTEEL);
    set(r, 1, 0, cell(M_AIR));
    run(r, 12);
    pulse(r, -1, 0);
    CHECK(get(r, 0, 0).aux == 12);
    CHECK(checkpoint(r));
    run(r, 1);
    CHECK(get(r, 0, 0).age == 2 && !get(r, 0, 0).vy);
    CHECK(get(r, 1, 0).id == M_GLASS && get(r, 2, 0).id == M_VENT && !get(r, 3, 0).id);
    return true;
}

static bool sorting(Rig *r) {
    const struct {
        int mode;
        Id sample, input;
        int temp;
        bool match;
    } cases[] = {
        {PUMP_SORT, M_WATER, M_WATER, 19, true},
        {PUMP_SORT, M_CU_GRIT, M_CU_PURE, 20, false},
        {PUMP_SORT, M_OXYGEN, M_OXYGEN, 20, true},
        {PUMP_SORT, M_SAND, M_SPARK, 540, false},
        {PUMP_FAMILY, M_CU_ORE, M_CU_PURE, 20, true},
        {PUMP_FAMILY, M_CU_DUST, M_CU_MELT, 1200, true},
        {PUMP_FAMILY, M_CU_ORE, M_SN_GRIT, 20, false},
        {PUMP_FAMILY, M_SAND, M_SAND, 21, true},
        {PUMP_FAMILY, M_SAND, M_SALT, 21, false},
        {PUMP_HEAT, M_GLASS, M_SAND, 210, false},
        {PUMP_HEAT, M_GLASS, M_SAND, 211, true},
        {PUMP_HEAT, M_GLASS, M_SAND, 212, true},
        {PUMP_SORT, M_STARDUST, M_STARDUST, 91, true},
    };
    for (int i = 0; i < COUNT(cases); i++) {
        setup(r, M_PUMP, cases[i].mode, i % 4);
        set(r, 0, -8, cell(M_STASIS));
        set(r, 1, -7, heated(cases[i].sample, 211));
        pulse(r, 0, -1);
        // Load on the action tick so even a spark cannot drift away before the stroke.
        Cell c = heated(cases[i].input, cases[i].temp);
        c.age = 3;
        if (c.id == M_STARDUST) c.aux = 8;
        set(r, -1, 0, c);
        run(r, 1);
        int x = cases[i].match;
        Cell out = get(r, x, 1 - x);
        CHECK(get(r, 0, 0).age == 1 && !get(r, -1, 0).id && !get(r, 1 - x, x).id);
        CHECK(out.id == c.id && out.t == c.t && out.age == c.age && out.aux == c.aux);
        CHECK(out.vx == 3 * (x ? r->dx : -r->dy) && out.vy == 3 * (x ? r->dy : r->dx));
        CHECK(get(r, 1, -7).id == cases[i].sample && get(r, 1, -7).t == 211);
    }
    enum { MATCH_BLOCKED, REJECT_BLOCKED, SOLID_INPUT, NO_SAMPLE, THAWED, FROZEN_INPUT };
    for (int i = MATCH_BLOCKED; i <= FROZEN_INPUT; i++) {
        setup(r, M_PUMP, PUMP_SORT, 3);
        Id id = i == SOLID_INPUT ? M_CU_ORE : M_SAND;
        set(r, -1, 0, cell(id));
        if (i != THAWED) set(r, 0, -8, cell(M_STASIS));
        if (i != NO_SAMPLE) set(r, 1, -7, cell(i == REJECT_BLOCKED ? M_SALT : id));
        if (i == FROZEN_INPUT) set(r, -6, 0, cell(M_STASIS));
        if (i == MATCH_BLOCKED) set(r, 1, 0, cell(M_GLASS));
        if (i == REJECT_BLOCKED) set(r, 0, 1, cell(M_GLASS));
        pulse(r, 0, -1);
        run(r, 1);
        CHECK(!get(r, 0, 0).age && get(r, -1, 0).id == id);
        CHECK(get(r, 1, 0).id == (i == MATCH_BLOCKED ? M_GLASS : M_AIR));
        CHECK(get(r, 0, 1).id == (i == REJECT_BLOCKED ? M_GLASS : M_AIR));
        CHECK(get(r, 0, 0).vy);
    }
    return true;
}

static bool printing(Rig *r) {
    for (int turn = 0; turn < 4; turn++) {
        setup(r, M_COPY, LOOM_COPY, turn);
        set(r, -1, 0, cell(M_SAND));
        run(r, 2);
        CHECK(!get(r, 1, 0).id);
        run(r, 1);
        Cell out = get(r, 1, 0);
        CHECK(out.id == M_SAND && get(r, -1, 0).id == M_SAND);
        CHECK(out.vx == 2 * r->dx && out.vy == 2 * r->dy);

        setup(r, M_COPY, LOOM_PULSE, turn);
        r->g->w.creative = false;
        set(r, -1, 0, cell(M_CU_ORE));
        set(r, 0, -1, cell(M_STARDUST));
        run(r, 6);
        pulse(r, 0, 1);
        CHECK(!get(r, 1, 0).id && get(r, 0, -1).id == M_STARDUST);
        run(r, 1);
        CHECK(get(r, 0, 0).age == 1 && !get(r, 0, -1).id);
        CHECK(get(r, 1, 0).id == M_CU_ORE && get(r, 1, 0).age == REDEPOSITED_ORE);
        CHECK(get(r, -1, 0).id == M_CU_ORE && !get(r, -1, 0).age);
        set(r, 1, 0, cell(M_AIR));
        run(r, 12);
        pulse(r, 0, 1);
        run(r, 1);
        CHECK(!get(r, 1, 0).id && get(r, 0, 0).age == 1);
    }
    setup(r, M_COPY, LOOM_PULSE, 0);
    Cell sample = circuit_cell(M_DIODE, GATE_XOR, 3);
    sample.age = 42;
    sample.aux = 7;
    set(r, -1, 0, sample);
    set(r, 0, -1, cell(M_STARDUST));
    pulse(r, 0, 1);
    run(r, 1);
    CHECK(circuit_setting(get(r, 1, 0)) == GATE_XOR && circuit_turn(get(r, 1, 0)) == 3);
    CHECK(!get(r, 1, 0).age && !get(r, 1, 0).aux && !get(r, 1, 0).vy);
    CHECK(get(r, 0, -1).id == M_STARDUST && !get(r, 0, -1).aux);
    set(r, 1, 0, cell(M_AIR));
    run(r, 16);
    CHECK(!get(r, 1, 0).id && get(r, 0, 0).age == 1);
    return true;
}

static bool pairs(Rig *r) {
    enum { VALID, MISMATCH, MISSING, FRAME, LOOM, ICE, THAWED, PARTIAL, FROZEN_INPUT, CAMPAIGN };
    const int cases[] = {VALID, VALID, VALID, VALID, MISMATCH, MISSING, FRAME, LOOM, ICE,
                         THAWED, PARTIAL, FROZEN_INPUT, CAMPAIGN};
    for (int n = 0; n < COUNT(cases); n++) {
        int i = cases[n];
        setup(r, M_COPY, LOOM_PAIR, n % 4);
        r->g->w.creative = i != CAMPAIGN;
        set(r, 0, -1, cell(M_STARDUST));
        if (i != THAWED) set(r, i == PARTIAL ? 5 : 0, -8, cell(M_STASIS));
        if (i == FROZEN_INPUT) set(r, 6, 0, cell(M_STASIS));
        set(r, -2, -7, cell(M_SAND));
        set(r, -1, -7, cell(M_SALT));
        Cell product = heated(M_WIRE, 231);
        product.aux = 12;
        product.age = 42;
        set(r, 1, -7, product);
        Id other = M_GLASS;
        if (i == MISSING) other = M_AIR;
        if (i == FRAME) other = M_FRAME;
        if (i == LOOM) other = M_COPY;
        if (i == ICE) other = M_STASIS;
        set(r, 2, -7, heated(other, -12));
        set(r, -1, 0, heated(M_SAND, 36));
        Id right = i == MISMATCH ? M_SAND : M_SALT;
        set(r, 1, 0, cell(right));
        pulse(r, 0, 1);
        CHECK(get(r, -1, 0).id == M_SAND && get(r, 1, 0).id == right);
        run(r, 1);
        CHECK(get(r, 0, -1).id == M_STARDUST);
        if (i == VALID) {
            Cell out = get(r, -1, 0);
            CHECK(out.id == M_WIRE && out.t == 231 && !out.age && !out.aux);
            CHECK(get(r, 1, 0).id == M_GLASS && get(r, 1, 0).t == -12);
            CHECK(get(r, 0, 0).age == 1 && get(r, 1, -7).aux == 12 && get(r, 1, -7).age == 42);
        } else {
            CHECK(!get(r, 0, 0).age && get(r, -1, 0).id == M_SAND && get(r, 1, 0).id == right);
        }
    }
    return true;
}

static bool costs(Rig *r) {
    enum { PAID, UNPAID, FROZEN_FEE, BLOCKED };
    const int modes[] = {LOOM_PULSE, LOOM_REACT};
    for (int m = 0; m < COUNT(modes); m++) {
        for (int i = PAID; i <= BLOCKED; i++) {
            setup(r, M_COPY, modes[m], i);
            r->g->w.creative = false;
            bool react = modes[m] == LOOM_REACT;
            Id right = i == BLOCKED ? M_GLASS : react ? M_SPONGE : M_AIR;
            if (i != UNPAID) set(r, 0, -1, cell(M_STARDUST));
            if (i == FROZEN_FEE) set(r, 0, -6, cell(M_STASIS));
            set(r, -1, 0, cell(M_WATER));
            set(r, 1, 0, cell(right));
            pulse(r, 0, 1);
            run(r, 1);
            if (i == PAID) {
                CHECK(!get(r, 0, -1).id && get(r, 0, 0).age == 1);
                CHECK(get(r, -1, 0).id == (react ? M_AIR : M_WATER));
                CHECK(get(r, 1, 0).id == (react ? M_FULL_SPONGE : M_WATER));
            } else {
                CHECK(get(r, 0, -1).id == (i == UNPAID ? M_AIR : M_STARDUST));
                CHECK(!get(r, 0, 0).age && get(r, 0, 0).vy);
                CHECK(get(r, -1, 0).id == M_WATER && get(r, 1, 0).id == right);
            }
        }
    }
    return true;
}

static bool reactions_at_loom(Rig *r) {
    // Reversing input order reverses the products. The registry adds 105 C.
    for (int turn = 0; turn < 4; turn++) {
        setup(r, M_COPY, LOOM_REACT, turn);
        int side = turn % 2 ? 1 : -1;
        pulse(r, 0, 1);
        set(r, side, 0, heated(M_ACID, 80));
        set(r, -side, 0, heated(M_LIME, 40));
        run(r, 1);
        CHECK(get(r, 0, 0).age == 1 && !get(r, 0, 0).vy);
        CHECK(get(r, side, 0).id == M_SALT && get(r, side, 0).t == 165);
        CHECK(get(r, -side, 0).id == M_STEAM);
    }

    // The bronze recipe requires either input at 115 C and succeeds one time in two.
    // Vary the seed deterministically and require both outcomes at the threshold.
    int successes = 0;
    for (int i = 0; i < 32; i++) {
        setup(r, M_COPY, LOOM_REACT, 0);
        r->g->w.creative = false;
        r->g->w.seed += i;
        pulse(r, 0, 1);
        set(r, 0, -1, cell(M_STARDUST));
        set(r, -1, 0, heated(M_CU_DUST, 20));
        set(r, 1, 0, heated(M_SN_DUST, i < 16 ? 114 : 115));
        run(r, 1);
        if (get(r, 0, 0).age) {
            CHECK(i >= 16 && !get(r, 0, -1).id);
            CHECK(get(r, -1, 0).id == M_BRONZE_DUST && get(r, 1, 0).id == M_BRONZE_DUST);
            CHECK(get(r, -1, 0).t == 77 && get(r, 1, 0).t == 77);
            ++successes;
        } else {
            CHECK(get(r, 0, 0).vy && get(r, 0, -1).id == M_STARDUST);
            CHECK(get(r, -1, 0).id == M_CU_DUST && get(r, 1, 0).id == M_SN_DUST);
        }
    }
    CHECK(successes > 0 && successes < 16);
    return true;
}

static bool placement(Rig *r) {
    Game *g = r->g;
    game_free(g);
    game_init(g, 832, EMPTY, false);
    gain(g, M_COPY, 1);
    CHECK(!spray_configured(g, -CH, -CH, 0, M_COPY, LOOM_PAIR, 1));
    CHECK(!get(r, 0, 0).id && inventory(g, M_COPY) == 1);
    CHECK(spray_configured(g, -CH, -CH, 0, M_COPY, LOOM_REACT, 1));
    CHECK(circuit_setting(get(r, 0, 0)) == LOOM_REACT && !inventory(g, M_COPY));
    return true;
}

// Every layout offered by Z must run with live gravity, in any direction,
// without a hand-timed click or a lattice of invisible support pixels.
static bool examples(void) {
    int count = 0;
    const Id devices[] = {M_PUMP, M_COPY};
    for (int k=0;k<COUNT(devices);k++) {
        Id id=devices[k];
        for(int lab=0;lab<2;lab++)for(int mode=id==M_PUMP;mode<circuit_modes(id);mode++)
            for(int turn=0;turn<4;turn++) {
                Cell v=circuit_cell(id,mode,turn);
                CircuitPart parts[CIRCUIT_KIT];
                int n=circuit_kit(v,lab,parts);
                if(!lab&&id==M_COPY&&mode==LOOM_PAIR){if(n)return false;continue;}
                if(n<2||n>CIRCUIT_KIT)return false;
                for(int seed=1;seed<=16;seed++) {
                    World w;
                    world_init(&w,seed,EMPTY);
                    w.creative=lab;
                    Point origin={-64,64};
                    for(int j=0;j<n;j++){
                        Point p=circuit_offset(v,origin,parts[j].forward,parts[j].right);
                        if(matter(&w,p.x,p.y)!=M_AIR)return false;
                        put(&w,p.x,p.y,j?cell(parts[j].id):v);
                    }
                    for(int t=0;t<17;t++){tick_clock(&w);sim_tick(&w,origin.x,origin.y,64,64);}
                    Point out=circuit_offset(v,origin,1,0);
                    bool ok=mode?read_cell(&w,origin.x,origin.y).age>0:matter(&w,out.x,out.y)==M_AMETHYST;
                    world_free(&w);
                    if(!ok){
                        fprintf(stderr,"Example %s turn %d seed %d sandbox %d failed\n",circuit_mode(id,mode),turn,seed,lab);
                        return false;
                    }
                    count++;
                }
            }
    }
    printf("%d physical kit tests passed under gravity.\n",count);
    return true;
}
int test_kinetics(void) {
    Rig rig = {.g = calloc(1, sizeof(Game))};
    if (!rig.g) return 1;
    game_init(rig.g, 832, EMPTY, true);
    bool ok = ports(&rig) && strokes(&rig) && shuttle(&rig) && sorting(&rig) &&
              printing(&rig) && pairs(&rig) && costs(&rig) && reactions_at_loom(&rig) && placement(&rig) && examples();
    game_free(rig.g);
    free(rig.g);
    return ok ? 0 : 1;
}
