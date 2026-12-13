#include "circuit.h"

// A step freezes its work list first. Writes feed the NEXT list. The moved
// mask prevents a particle receiving another turn on crossing a chunk edge.
typedef struct {
    World *w;
    Chunk *ch;
    Pos x0, y0;
    Chunk *neighbours[9];
} Grid;
static const int xstep[4] = {1, 0, -1, 0}, ystep[4] = {0, 1, 0, -1};
static inline void prepare(Chunk *c, uint32_t epoch) {
    if (c->epoch != epoch) {
        c->epoch = epoch;
        memset(c->moved, 0, CH * sizeof(*c->moved));
        memset(c->frozen, 0, CH * sizeof(*c->frozen));
    }
}
// If a neighbouring page cannot be restored, keep particles in their
// current pages. The world retains the original data and reports the error.
static Chunk *blocked_page(World *w) {
    static Cell wall[AREA];
    static uint64_t moved[CH], frozen[CH];
    static Chunk unavailable = {.c = wall, .moved = moved, .frozen = frozen};
    if (!wall[0].id)
        for (int i = 0; i < AREA; i++) wall[i] = cell(M_FRAME);
    w->io_error = true;
    return &unavailable;
}
static inline Chunk *page(Grid *g, int x, int y) {
    if ((unsigned)(x | y) < CH) return g->ch;
    int dx = (x >= CH) - (x < 0), dy = (y >= CH) - (y < 0), slot = 4 + dx + dy * 3;
    Chunk *c = g->neighbours[slot];
    if (!c) {
        c = chunk_at(g->w, g->ch->x + dx, g->ch->y + dy);
        if (!c) c = blocked_page(g->w);
        prepare(c, g->w->frame);
        g->neighbours[slot] = c;
    }
    return c;
}
static inline Cell *ref(Grid *g, int x, int y) {
    return &page(g, x, y)->c[index_in(x, y)];
}
static inline bool busy(Grid *g, int x, int y) {
    Chunk *c = page(g, x, y);
    return ((c->moved[y & 63] | c->frozen[y & 63]) >> (x & 63)) & 1u;
}
static inline bool frozen(Grid *g, int x, int y) {
    return (page(g, x, y)->frozen[y & 63] >> (x & 63)) & 1u;
}
static inline void schedule(Grid *g, int x, int y) {
    page(g, x, y)->pending |= block_bit(x, y);
}
static inline void mark(Grid *g, int x, int y, bool moved) {
    Chunk *c = page(g, x, y);
    c->dirty = true;
    c->packed = false;
    if (moved) c->moved[y & 63] |= 1ull << (x & 63);
    c->pending |= block_bit(x, y);
    int i = x & 7, j = y & 7;
    if (i == 0 || i == 7) schedule(g, x + (i ? 1 : -1), y);
    if (j == 0 || j == 7) schedule(g, x, y + (j ? 1 : -1));
    if ((i == 0 || i == 7) && (j == 0 || j == 7)) schedule(g, x + (i ? 1 : -1), y + (j ? 1 : -1));
    ++g->w->changed;
}
static inline void change(Grid *g, int x, int y, Cell v) {
    *ref(g, x, y) = v;
    mark(g, x, y, true);
    if (v.id) {
        g->w->observed[v.id] = 1;
        g->w->transitions++;
    }
}
static inline int sign(int a) {
    return (a > 0) - (a < 0);
}
static inline int cap_temp(int t) {
    return bound(t, -273, 9000);
}
static inline int direction(uint32_t rand) {
    return (rand & 1) ? 1 : -1;
}
static inline bool chance(uint32_t rand, int n) {
    return n <= 1 || rand % (uint32_t)n == 0;
}
static inline void exchange(Grid *g, int x, int y, int u, int v, Cell a) {
    Cell *p = ref(g, x, y), *q = ref(g, u, v);
    // Empty space may be filled again on this tick. Only matter needs a turn
    // marker, otherwise every other row in a falling column gets stuck.
    *p = *q;
    *q = a;
    mark(g, x, y, p->id != M_AIR);
    mark(g, u, v, true);
}
void tick_clock(World *w) {
    ++w->tick;
    ++w->frame;
    if (!w->frame) w->frame = 1;
    w->burst_count = 0;
    w->pulses.high = 0;
}
void sim_anchor(World *w, Pos x, Pos y) {
    Chunk *c = at(w, x, y);
    if (c) c->anchor = w->frame;
}
void burst(World *w, Pos x, Pos y, int radius, Color color) {
    if (w->burst_count < MAX_BURSTS) w->bursts[w->burst_count++] = (Burst){x, y, radius, color};
}
void impulse(World *w, Pos x, Pos y, int radius, int force) {
    radius = bound(radius, 1, 32);
    if (x <= -LIMIT || x >= LIMIT || y <= -LIMIT || y >= LIMIT) return;
    force = bound(force, -1024, 1024);
    for (int dy = -radius; dy <= radius; dy++)
        for (int dx = -radius; dx <= radius; dx++) {
            int d = dx * dx + dy * dy;
            if (d > radius * radius || !d) continue;
            Chunk *ch = at(w, x + dx, y + dy);
            if (!ch || (ch->epoch == w->frame && (ch->frozen[(y + dy) & 63] >> ((x + dx) & 63) & 1)))
                continue;
            Cell c = ch->c[index_in(x + dx, y + dy)];
            if (!c.id || has(c.id, PROOF)) continue;
            int mag = (int)(force * (radius + 1 - sqrt(d)) / radius);
            if (rigid(c.id)) {
                if (mag < 6 || (!has(c.id, SOFT | PLANT) && mag < 12)) continue;
                c = heated(has(c.id, PLANT) ? M_SAWDUST : M_GRAVEL, c.t);
            }
            double k = mag / sqrt(d);
            c.vx = bound((int)(dx * k), -12, 12);
            c.vy = bound((int)(dy * k), -12, 12);
            put(w, x + dx, y + dy, c);
        }
}

static inline void observe_pulse(Grid *g, int x, int y) {
    PulseSamples *m = &g->w->pulses;
    if (!m->enabled) return;
    for (int i = 0; i < MAX_PROBES; i++)
        if ((m->enabled & (1u << i)) && m->x[i] == g->x0 + x && m->y[i] == g->y0 + y)
            m->high |= 1u << i;
}

// A fresh print keeps a sampled device's program and temperature, but no
// queued pulse, cooldown, latch or provenance from the source.
static Cell fresh_copy(Cell sample) {
    Cell c = circuit_cell(sample.id, circuit_setting(sample), circuit_turn(sample));
    c.t = sample.t;
    return c;
}
static bool print_sample(Grid *g, int x, int y, int dx, int dy, bool triggered) {
    Cell sample = *ref(g, x - dx, y - dy);
    if (!sample.id || sample.id == M_FRAME || sample.id == M_COPY || ref(g, x + dx, y + dy)->id)
        return false;
    if (triggered) sample = fresh_copy(sample);
    // Local left holds finite feedstock. Copies cannot satisfy mining contracts.
    if (!g->w->creative) {
        if (ref(g, x + dy, y - dx)->id != M_STARDUST || busy(g, x + dy, y - dx)) return false;
        change(g, x + dy, y - dx, cell(M_AIR));
        sample = deposited(sample);
    }
    if (sample.vx < 64 || !circuit_modes(sample.id)) {
        sample.vx = dx * 2;
        if (dy || triggered) sample.vy = dy * 2;
    }
    change(g, x + dx, y + dy, sample);
    return true;
}
static void field(Grid *g, int x, int y, Cell *p) {
    int id = p->id;
    World *w = g->w;
    uint32_t time = w->tick;
    // Solid fields are local. Only edge pixels of a painted mass do work.
    if (frozen(g, x, y)) return;
    if (id == M_SUNSTONE && circuit_setting(*p)) {
        // Pulses arrive in the particle pass, after every field has run.
        if (!p->vy) return;
        p->vy = 0;
        mark(g, x, y, false);
    } else if (ref(g, x + 1, y)->id == id && ref(g, x - 1, y)->id == id &&
               ref(g, x, y - 1)->id == id && ref(g, x, y + 1)->id == id)
        return;
    schedule(g, x, y);
    switch (id) {
    case M_HOT_ROCK:
    case M_COLD_ROCK:
        if (p->t != mat[id].temp) {
            p->t = mat[id].temp;
            mark(g, x, y, false);
        }
        break;
    case M_VOID:
        for (int i = 0; i < 4; i++) {
            int u = x + xstep[i], v = y + ystep[i];
            Id m = ref(g, u, v)->id;
            if (m && !rigid(m) && !frozen(g, u, v)) change(g, u, v, cell(M_AIR));
        }
        break;
    case M_COPY:
        if (time % 3 == 0) {
            int turn = circuit_turn(*p);
            print_sample(g, x, y, xstep[turn], ystep[turn], false);
        }
        break;
    case M_GEYSER:
        if (!ref(g, x, y - 1)->id && time % 2 == 0) {
            Cell a = cell(M_WATER);
            a.vy = -6;
            a.vx = (int)(hash2(g->x0 + x, g->y0 + y, time) % 3) - 1;
            change(g, x, y - 1, a);
        }
        break;
    case M_SUNSTONE: {
        int k = circuit_turn(*p);
        int u = x + xstep[k], v = y + ystep[k];
        if ((time % 6 == 0 || circuit_setting(*p)) && !ref(g, u, v)->id) {
            observe_pulse(g, x, y);
            Cell a = cell(M_BEAM);
            a.vx = xstep[k];
            a.vy = ystep[k];
            change(g, u, v, a);
        }
        break;
    }
    case M_FLOAT:
    case M_MAGNET:
    case M_REPULSOR:
    case M_SINGULARITY: {
        if ((g->x0 + x + g->y0 + y + time) % 3 && id != M_SINGULARITY) break;
        int mag = id == M_REPULSOR ? -1 : 1;
        for (int j = -14; j <= 14; j++)
            for (int i = -14; i <= 14; i++) {
                int d = i * i + j * j;
                if (d > 196 || !d) continue;
                Cell *q = ref(g, x + i, y + j);
                Id m = q->id;
                if (!m || rigid(m) || busy(g, x + i, y + j)) continue;
                if (id == M_FLOAT) {
                    if (!loose(m)) continue;
                    q->vy = -3;
                } else {
                    if (id != M_SINGULARITY && !has(m, MAGNETIC)) continue;
                    if (d < 3 && id == M_SINGULARITY) {
                        p->aux++;
                        mark(g, x, y, false);
                        change(g, x + i, y + j, cell(M_AIR));
                        if (p->aux >= 24) {
                            p->aux = 0;
                            change(g, x + i, y + j, cell(M_STARDUST));
                            burst(w, g->x0 + x, g->y0 + y, 9, 0xbe79ff);
                            impulse(w, g->x0 + x, g->y0 + y, 9, 8);
                        }
                        continue;
                    }
                    int speed = d < 56 ? 3 : 2;
                    q->vx = -mag * sign(i) * min_i(abs(i), speed);
                    q->vy = -mag * sign(j) * min_i(abs(j), speed) - g->w->gravity;
                }
                mark(g, x + i, y + j, false);
            }
        break;
    }
    default: break;
    }
}

// k is the direction the pulse is travelling, east first, clockwise.
// Passive wires retain their 12 tick refractory period. Logic ports collect
// independent arrivals without marking the gate moved or losing other inputs.
static void receive(Grid *g, int x, int y, Cell *q, int k, bool light) {
    if ((q->id == M_COPY || q->id == M_PUMP) && circuit_setting(*q)) {
        int offset = q->id == M_COPY || circuit_setting(*q) < PUMP_SORT ? 3 : 0;
        if (light || k != ((circuit_turn(*q) + offset) & 3)) return;
    } else if (q->id == M_DIODE) {
        int port = (k + 4 - circuit_turn(*q)) & 3;
        if (circuit_setting(*q)) {
            if (port < 2) {
                q->vy |= 1 << port;
                mark(g, x, y, false);
            }
            return;
        }
        if (port) return;
    } else if (q->id == M_SOLAR && circuit_setting(*q)) {
        if (!light || circuit_setting(*q) != 1 || k != circuit_turn(*q)) return;
    } else if (q->id == M_SUNSTONE) {
        if (circuit_setting(*q) && k == circuit_turn(*q)) {
            q->vy = 1;
            mark(g, x, y, false);
        }
        return;
    }
    if (q->aux) return;
    q->aux = 12;
    mark(g, x, y, true);
    if (!light && (q->id == M_NEON || q->id == M_ARGON)) q->t = 220;
}

static void energize(Grid *g, int x, int y, Id source, int output) {
    observe_pulse(g, x, y);
    for (int k = 0; k < 4; k++) {
        if (output >= 0 && k != output) continue;
        int u = x + xstep[k], v = y + ystep[k];
        Cell *q = ref(g, u, v);
        if (busy(g, u, v) || q->id == M_FRAME) continue;
        if (has(q->id, WIRE) || q->id == M_SUNSTONE || (q->id == M_COPY && circuit_setting(*q)))
            receive(g, u, v, q, k, false);
        if (source == M_HEATER || source == M_COOLER) {
            if (q->id && !has(q->id, WIRE | PROOF)) {
                q->t = cap_temp(q->t + (source == M_HEATER ? 550 : -100));
                mark(g, u, v, false);
            }
        }
        if (has(q->id, FLASH)) {
            change(g, u, v, cell(M_FIRE));
            impulse(g->w, g->x0 + u, g->y0 + v, 7, 7);
            burst(g->w, g->x0 + u, g->y0 + v, 7, 0xffbd62);
        }
    }
    if (source == M_PUMP) {
        int out = (circuit_turn(*ref(g, x, y)) + 3) & 3;
        int dx = xstep[out], dy = ystep[out];
        Cell c = *ref(g, x - dx, y - dy);
        if (mat[c.id].state == LIQUID && !ref(g, x + dx, y + dy)->id && !frozen(g, x - dx, y - dy)) {
            if (dx) c.vx = dx * 5;
            else c.vy = dy * 5;
            exchange(g, x - dx, y - dy, x + dx, y + dy, c);
        }
    }
}

static void logic(Grid *g, int x, int y, Cell *p) {
    int inputs = (p->vy >> 2) & 3;
    int mode = circuit_setting(*p);
    bool timed = mode == GATE_DELAY8 || mode == GATE_TOGGLE || mode == GATE_LATCH;
    if (!inputs && !p->aux && !(timed && p->age)) return;
    p->vy &= 3;
    int outputs = circuit_logic(p, inputs);
    if (outputs) {
        p->aux = 12;
        int k = circuit_turn(*p);
        if (outputs & 1) energize(g, x, y, M_DIODE, k);
        if (outputs & 2) energize(g, x, y, M_DIODE, (k + 1) & 3);
    } else if (p->aux) --p->aux;
    mark(g, x, y, false);
}

static void sensor(Grid *g, int x, int y, Cell *p) {
    int k = circuit_turn(*p);
    bool fire = false;
    if (circuit_setting(*p) == 1) {
        fire = p->aux == 12;
    } else if (circuit_senses(*p, ref(g, x - xstep[k], y - ystep[k])->id)) {
        schedule(g, x, y);
        fire = g->w->tick % 16 == 0;
        if (fire) p->aux = 12;
    }
    if (fire) energize(g, x, y, M_SOLAR, k);
    if (p->aux) {
        --p->aux;
        mark(g, x, y, false);
    }
}
static bool photon(Grid *g, int x, int y, Cell a, uint32_t rand) {
    if (!a.vx && !a.vy) a.vx = 1;
    int vx = sign(a.vx), vy = sign(a.vy), u = x, v = y;
    if (vx && vy) vy = 0;
    change(g, x, y, cell(M_AIR));
    if (++a.age > 163) return true;
    for (int i = 0; i < 9; i++) {
        u += vx;
        v += vy;
        Cell *q = ref(g, u, v);
        if (!q->id && (i >= 3 || ref(g, u + vx, v + vy)->id == M_BEAM)) {
            a.vx = vx;
            a.vy = vy;
            change(g, u, v, a);
            return true;
        }
        if (q->id && frozen(g, u, v)) return true;
        if (q->id == M_MIRROR || q->id == M_PRISM) {
            u -= vx;
            v -= vy;
            int turn = q->id == M_MIRROR && (q->aux & 1) ? 1 : -1;
            int tmp = vx;
            vx = vy * turn;
            vy = tmp * turn;
            if (q->id == M_PRISM && !ref(g, u - vx, v - vy)->id) {
                Cell b = a;
                b.vx = -vx;
                b.vy = -vy;
                change(g, u - vx, v - vy, b);
            }
        } else if (has(q->id, WIRE)) {
            int k = vx ? (vx == 1 ? 0 : 2) : (vy == 1 ? 1 : 3);
            receive(g, u, v, q, k, true);
            return true;
        } else if (q->id && q->id != M_BEAM && !has(q->id, WINDOW | WET) && mat[q->id].state != GAS) {
            if (!has(q->id, PROOF)) {
                q->t = cap_temp(q->t + 90);
                mark(g, u, v, false);
                if ((rand & 3) == 0) burst(g->w, g->x0 + u, g->y0 + v, 2, 0xffeca2);
            }
            return true;
        }
    }
    return true;
}

// Conduction conserves heat across each edge. Ambient exchange happens only
// on exposed surfaces. Small gradients rest until a neighbour changes.
static inline void conduct(Grid *g, int x, int y, Cell *p, int u, int v, Cell *q, uint32_t rng) {
    if (!mat[p->id].conduction || !mat[q->id].conduction) return;
    if (!q->id) {
        int d = p->t - ambient(g->y0 + y);
        if (abs(d) < 3 || has(p->id, FIELD | FADES)) return;
        if (chance(rng, 12)) {
            int loss = sign(d) * max_i(1, abs(d) / (mat[p->id].state == GAS ? 22 : 55));
            p->t = cap_temp(p->t - loss);
            mark(g, x, y, false);
        } else
            schedule(g, x, y);
        return;
    }
    int t = p->t - q->t;
    if (abs(t) < 5 || frozen(g, u, v)) return;
    int k = min_i(mat[p->id].conduction, mat[q->id].conduction);
    int flux = t * k / 224;
    if (!flux) {
        if (rng % 64 >= (uint32_t)k) {
            schedule(g, x, y);
            return;
        }
        flux = sign(t);
    }
    p->t = cap_temp(p->t - flux);
    q->t = cap_temp(q->t + flux);
    mark(g, x, y, false);
    mark(g, u, v, false);
}
// Only a newly frozen metal drop is mobile. Once it reaches a support,
// it stays cast even if the player removes the mold. Solid metals use
// age for this flag so a drop can finish falling after a save or page swap.
static Cell phase_cell(Id from, Id id, int temp) {
    Cell out = heated(id, temp);
    if (has(id, METAL) && rigid(id) && mat[id].hot == from) out.age = 1;
    return out;
}
static Cell product(Id from, Id id, int temp) {
    if (!id) return cell(M_AIR);
    if (id == M_STEAM || has(id, HOT) || mat[id].state == ENERGY) temp = max_i(temp, mat[id].temp);
    if (id == M_OBSIDIAN || id == M_ICE || id == M_BASALT || id == M_STASIS || (has(id, METAL) && rigid(id)))
        temp = min_i(mat[id].temp + 2, temp);
    if (id == M_WATER) temp = bound(temp, 3, 95);
    return phase_cell(from, id, temp);
}
static bool table_reaction(Grid *g, int x, int y, Cell *p, int u, int v, Cell *q, uint32_t rng) {
    Id a = p->id, b = q->id;
    int key = contact[a][b];
    if (key) {
        const Reaction *r = &reactions[abs(key) - 1];
        if (max_i(p->t, q->t) >= r->minimum) {
            if (!chance(rng, r->odds)) {
                schedule(g, x, y);
                return false;
            }
            Id m1 = key > 0 ? r->outA : r->outB, m2 = key > 0 ? r->outB : r->outA;
            // Deep deposits contain more gangue. Leaching raw rock in
            // the world recovers the same average fraction as a crusher.
            if (!g->w->creative && r->b == M_STRONG_ACID && has(r->a,VEIN) &&
                scramble(rng) % ore_load(mat[r->a].hardness) >= 2) {
                if (key > 0) m1=M_SILT; else m2=M_SILT;
            }
            int t = cap_temp((p->t + q->t) / 2 + r->heat);
            change(g, x, y, m1 == a ? *p : product(a, m1, t));
            change(g, u, v, m2 == b ? *q : product(b, m2, t));
            return true;
        }
    }
    return false;
}
static bool contact_pair(Grid *g, int x, int y, Cell *p, int u, int v, Cell *q, uint32_t rng) {
    Id a = p->id, b = q->id;
    if (a == b || !b || b == M_FRAME || busy(g, u, v)) return false;
    if (contact[a][b] && table_reaction(g, x, y, p, u, v, q, rng)) return true;
    if (a == M_NEGATIVE && !has(b, PROOF) && b != M_VOID && b != M_NEGATIVE) {
        change(g, x, y, cell(M_ION));
        change(g, u, v, cell(M_DUSK));
        burst(g->w, g->x0 + x, g->y0 + y, 10, 0xdb80ff);
        impulse(g->w, g->x0 + x, g->y0 + y, 8, 9);
        return true;
    }
    if ((a == M_ACID || a == M_STRONG_ACID) && !has(b, PROOF | WINDOW) && b != M_GLASS &&
        (has(b, METAL) || b == M_STONE || b == M_CONCRETE || b == M_SOIL ||
         (a == M_STRONG_ACID && rigid(b)))) {
        if (chance(rng, a == M_ACID ? 10 : 3)) {
            change(g, u, v, cell(has(b, METAL) ? M_FUME : M_SILT));
            if ((rng >> 8) % 3 == 0) change(g, x, y, cell(M_DIRTY));
            return true;
        }
        schedule(g, x, y);
    }
    if (a == M_NANITES && (has(b, METAL) || b == M_RELIC || b == M_WIRE || b == M_PLATING)) {
        if (chance(rng, 8)) {
            change(g, u, v, cell(M_NANITES));
            return true;
        }
        schedule(g, x, y);
    }
    if (a == M_MEND && b == M_RUST) {
        change(g, u, v, cell(M_FE));
        return true;
    }
    if (a == M_VIRUS && (has(b, PLANT) || b == M_BIOGEL)) {
        if (chance(rng, 6)) {
            change(g, u, v, cell(M_VIRUS));
            return true;
        }
        schedule(g, x, y);
    }
    if (a == M_VIRUS && (b == M_SNOW || b == M_ICE)) {
        change(g, x, y, cell(M_ASH));
        return true;
    }
    if (has(b, FUEL) && p->t > 305) {
        int threshold = has(b, FLASH) ? 1 : has(b, PLANT) ? 4 : 7;
        if (chance(rng, threshold)) {
            bool flash = has(b, FLASH);
            change(g, u, v, cell(flash ? M_FLAME : M_FIRE));
            if (flash && g->w->burst_count < 14) {
                burst(g->w, g->x0 + u, g->y0 + v, 8, 0xff9b56);
                impulse(g->w, g->x0 + u, g->y0 + v, 8, 9);
            }
        } else
            schedule(g, x, y);
    }
    return false;
}

// Growth has a limited budget per seed. Reproduction needs another resource.
static bool grow(Grid *g, int x, int y, Cell *p, uint32_t r) {
    int sx = direction(r), u = x + sx;
    switch (p->id) {
    case M_SAPLING:
        schedule(g, x, y);
        if (chance(r, 5)) {
            Cell next = *p;
            change(g, x, y, cell(M_WOOD));
            if (next.age++ < 12 + hash2(g->x0 + x, g->y0 + y, 82) % 12 && !ref(g, x, y - 1)->id) {
                change(g, x, y - 1, next);
                if (next.age > 6 && r % 3 == 0 && !ref(g, u, y - 1)->id) change(g, u, y - 1, cell(M_LEAF));
            } else {
                for (int j = -6; j < 4; j++)
                    for (int i = -8; i <= 8; i++) {
                        uint32_t h = hash2(x + i, y + j, r);
                        if (i * i + 2 * (j + 1) * (j + 1) < 48 + (int)(h % 19) && !ref(g, x + i, y + j)->id)
                            change(g, x + i, y + j, cell(h % 19 ? M_LEAF : M_PETAL));
                    }
            }
            return true;
        }
        break;
    case M_VINE:
        if (p->age >= 18 || ref(g, x, y + 1)->id) break;
        schedule(g, x, y);
        if (chance(r, 39)) {
            Cell child = *p;
            child.age++;
            change(g, x, y + 1, child);
            p->age = 25;
            mark(g, x, y, false);
            if (r % 5 == 0 && !ref(g, u, y + 1)->id) change(g, u, y + 1, cell(M_MOSS));
        }
        break;
    case M_FUNGUS:
        schedule(g, x, y);
        if (chance(r, 18)) {
            Cell child = *p;
            change(g, x, y, cell(M_MYCO));
            if (child.age++ < (int)(3 + (r >> 8) % 9) && !ref(g, x, y - 1)->id)
                change(g, x, y - 1, child);
            else
                for (int i = -4; i <= 4; i++) {
                    int v = y - 1 + (i * i) / 7;
                    if (!ref(g, x + i, v)->id) change(g, x + i, v, cell(M_CAP));
                }
            return true;
        }
        break;
    case M_KELP:
        if (p->age >= 20 || ref(g, x, y - 1)->id != M_WATER || busy(g, x, y - 1)) break;
        schedule(g, x, y);
        if (chance(r, 30)) {
            Cell child = *p;
            child.age++;
            change(g, x, y - 1, child);
            p->age = 21;
            mark(g, x, y, false);
        }
        break;
    case M_PLANKTON:
        if (p->age >= 6 || (ref(g, x + 1, y)->id != M_WATER && ref(g, x - 1, y)->id != M_WATER)) break;
        schedule(g, x, y);
        if (ref(g, u, y)->id == M_WATER && !busy(g, u, y) && chance(r, 83)) {
            p->age++;
            mark(g, x, y, false);
            change(g, u, y, *p);
        }
        break;
    case M_STORM:
        schedule(g, x, y);
        if (!ref(g, x, y + 1)->id && chance(r, 32)) {
            change(g, x, y + 1, cell((r >> 8) % 131 ? p->t < 1 ? M_SNOW : M_WATER : M_LIGHTNING));
        }
        break;
    default: break;
    }
    return false;
}
static bool update_lifetime(Grid *g, int x, int y, Cell *p, uint32_t r) {
    Id id = p->id;
    if (id == M_BEAM) return photon(g, x, y, *p, r);
    if (id == M_LIGHTNING) {
        int u = x + (int)(r % 3) - 1;
        change(g, x, y, cell(M_ARC));
        for (int i = 1; i <= 6; i++) {
            Cell *q = ref(g, u, y + i);
            if (q->id && frozen(g, u, y + i)) return true;
            if (q->id && mat[q->id].state != GAS) {
                energize(g, u, y + i - 1, id, 1);
                if (!has(q->id, PROOF)) {
                    q->t = cap_temp(q->t + 520);
                    mark(g, u, y + i, false);
                }
                burst(g->w, g->x0 + u, g->y0 + y + i, 6, 0xb7eaff);
                return true;
            }
            change(g, u, y + i, cell(i == 6 ? M_LIGHTNING : M_ARC));
            if (i == 4 && r % 6 == 0 && !ref(g, u + 2, y + i)->id) change(g, u + 2, y + i, cell(M_LIGHTNING));
        }
        return true;
    }
    int life = 45;
    switch (id) {
    case M_SPARK: life = 6; break;
    case M_ARC: life = 4; break;
    case M_FIRE: life = 19; break;
    case M_FLAME: life = 24; break;
    case M_EMBER: life = 86; break;
    case M_SMOKE: life = 91; break;
    case M_STARFIRE: life = 57; break;
    case M_PLASMA: life = 39; break;
    case M_RADON: life = 212; break;
    case M_FOAM: life = 122; break;
    default: break;
    }
    mark(g, x, y, false);
    if (++p->age >= life + (int)(r % 8)) {
        Id to = M_AIR;
        if (id == M_FIRE || id == M_FLAME) to = r % 4 ? M_SMOKE : M_ASH;
        if (id == M_EMBER) to = M_ASH;
        if (id == M_PLASMA) to = M_ION;
        if (id == M_STARFIRE) to = M_STARDUST;
        if (id == M_SMOKE) g->w->pollution = min_i(10000, g->w->pollution + 1);
        change(g, x, y, cell(to));
        return true;
    }
    if ((id == M_FIRE || id == M_FLAME || id == M_PLASMA) && chance(r, 5)) {
        p->t = mat[id].temp;
        int sx = direction(r);
        if (!ref(g, x + sx, y - 1)->id) {
            Cell s = cell(M_EMBER);
            s.vx = sx;
            s.vy = -2;
            s.age = 77;
            change(g, x + sx, y - 1, s);
        }
    }
    return false;
}
static bool thermal(Grid *g, int x, int y, Cell *p, uint32_t r) {
    Id id = p->id;
    const Material *m = &mat[id];
    Id next = 0;
    if (m->hot && p->t >= m->melt)
        next = m->hot;
    else if (m->cold && p->t <= m->freeze)
        next = m->cold;
    if (next) {
        if ((id == M_BRINE || id == M_DIRTY || id == M_WET_SAND) && p->t > 90) {
            Id residue = id == M_BRINE ? M_SALT : id == M_DIRTY ? M_SILT : M_SAND;
            if (!g->w->creative) {
                // A dissolved grain and a water cell make two cells of mixture.
                // Evaporating a vat must not produce two full vats of products.
                int fraction = id == M_WET_SAND ? 2 : 4;
                next = scramble(r) % fraction == 0 ? residue : M_STEAM;
            } else if (!ref(g, x, y - 1)->id) {
                change(g, x, y - 1, heated(M_STEAM, 123));
                next = residue;
            }
        }
        if (!g->w->creative && has(id,VEIN) && m->base &&
            scramble(r) % ore_load(m->hardness) >= 2) next=M_SLAG_MELT;
        Cell out = phase_cell(id, next, p->t);
        if (next == M_STEAM) out.vy = -3;
        if (id == M_ICE || id == M_SNOW) out.t = max_i(4, out.t);
        change(g, x, y, out);
        return true;
    }
    if (has(id, FUEL) && p->t > (has(id, FLASH) ? 220 : 311)) {
        if (has(id, FLASH)) {
            burst(g->w, g->x0 + x, g->y0 + y, 8, 0xff8460);
            impulse(g->w, g->x0 + x, g->y0 + y, 8, 9);
        }
        bool charcoal = (id == M_WOOD || id == M_RESIN_WOOD) && r % 4 == 0;
        change(g, x, y, cell(charcoal ? M_CHAR : M_FIRE));
        return true;
    }
    if (id == M_FULL_SPONGE && p->t > 99 && !ref(g, x, y - 1)->id) {
        change(g, x, y - 1, cell(M_STEAM));
        change(g, x, y, cell(M_SPONGE));
        return true;
    }
    if (id == M_CONCRETE_WET) {
        mark(g, x, y, false);
        if (++p->age >= 116) {
            change(g, x, y, cell(M_CONCRETE));
            return true;
        }
    }
    return false;
}
// Heavy grains and liquids settle below lighter fluids. Inverted gravity
// reverses the direction of travel without changing the density ordering.
static inline bool can_sink(Id a, Id b, int relative) {
    if (!b) return true;
    if (a == b || rigid(b)) return false;
    // A dense liquid can lift a submerged light grain. Two powders do
    // not sort through one another after their pile has come to rest.
    if (mat[b].state == POWDER) {
        // Metal flows over a sand mold until the grains themselves melt.
        if ((b == M_SAND || b == M_WET_SAND) && has(a, METAL)) return false;
        return mat[a].state == LIQUID && mat[a].density > mat[b].density;
    }
    if (has(a, RISES)) return true;
    if (mat[a].state == GAS || mat[a].state == ENERGY) {
        if (mat[b].state == LIQUID) return relative < 0;
        return relative < 0 ? mat[a].density < mat[b].density : mat[a].density > mat[b].density;
    }
    return mat[a].density > mat[b].density;
}
// Freshly solidified droplets need support before they lock into a cast.
static void settle_drop(Grid *g, int x, int y, Cell *p) {
    int relative = has(p->id, RISES) ? -1 : 1;
    int down = sign(g->w->gravity) * relative;
    if (down) {
        Cell b = *ref(g, x, y + down);
        if (can_sink(p->id, b.id, relative)) {
            if (busy(g, x, y + down)) schedule(g, x, y);
            else exchange(g, x, y, x, y + down, *p);
            return;
        }
        // A falling stack can straddle a page that has not had its turn.
        if (b.age && has(b.id, METAL) && rigid(b.id) && has(b.id, RISES) == (relative < 0)) {
            schedule(g, x, y);
            return;
        }
    }
    p->age = 0;
    mark(g, x, y, false);
}
static inline bool passes(Id id, int s) {
    return (id == M_MEMBRANE && s == LIQUID) || (id == M_SIEVE && s == POWDER) ||
           (id == M_VENT && (s == GAS || s == ENERGY));
}
static inline bool sealed_corner(Grid *g, int x, int y, int tx, int ty) {
    return tx != x && ty != y && rigid(ref(g, tx, y)->id) && rigid(ref(g, x, ty)->id);
}

// Trace a connected path below the surface. At a divider, follow the wall
// down until there is a channel, then look for a lower surface beyond it.
// Each successful transfer strictly lowers one pixel. Equal heights and a
// one-pixel step need no velocities, counters or permanently awake blocks.
static bool balance(Grid *g, int x, int y, Cell a, int d, int down) {
    int row = y + down;
    if (ref(g, x, row)->id != a.id || frozen(g, x, row)) return false;
    // Only the edge of a step needs to search across a long flat lake.
    // Rebase the grid each page so a long scan never aliases the near page.
    int limit = ref(g, x + d, y)->id == a.id ? 48 : 768;
    Grid cursor;
    Grid *path = g;
    int u = x;
    for (int i = 1; i <= limit; i++) {
        u += d;
        if ((unsigned)u >= CH) {
            if (llabs(path->x0 + d * CH) > LIMIT - 2 * CH) return false;
            Chunk *next = page(path, u, y);
            cursor = (Grid){.w = g->w, .ch = next, .x0 = next->x * CH, .y0 = g->y0};
            path = &cursor;
            u &= 63;
        }
        Id m = ref(path, u, row)->id;
        while (m && rigid(m)) {
            row += down;
            if (abs(row - y) > 56 || ref(path, u - d, row)->id != a.id || frozen(path, u - d, row))
                return false;
            m = ref(path, u, row)->id;
        }
        if (m) {
            if (m != a.id || frozen(path, u, row)) return false;
            while (row != y + down && ref(path, u, row - down)->id == a.id) {
                row -= down;
                if (frozen(path, u, row)) return false;
            }
            if (row == y + down || ref(path, u, row - down)->id) continue;
            row -= down;
        }
        if (busy(path, u, row)) return false;
        *ref(g, x, y) = cell(M_AIR);
        *ref(path, u, row) = a;
        mark(g, x, y, false);
        mark(path, u, row, true);
        return true;
    }
    return false;
}

// Momentum is integrated by tracing individual cells. Even a high-pressure jet
// cannot skip a wall. Swapping leaves the displaced material at the source.
static void flow(Grid *g, int x, int y, Cell *p, uint32_t r) {
    Cell a = *p;
    Id id = a.id;
    int s = mat[id].state;
    bool gas = s == GAS || s == ENERGY, sticky = has(id, STICKY);
    int relative = (gas && mat[id].density <= 10 && id != M_SPORE) || has(id, RISES) ? -1 : 1;
    int grav = g->w->gravity * relative, down = sign(grav);
    if (id == M_STORM && !a.vx && !a.vy) return;
    if (!grav && !a.vx && !a.vy && !gas) return;
    if (gas && !a.vy && r % 4 == 0) {
        schedule(g, x, y);
        return;
    }
    bool wait = sticky && r % 3 != 0 && abs(a.vy) < 2;
    bool metal = s == LIQUID && has(id, METAL);
    // A pouring column advances with the metal feeding it. Free drops,
    // pumped jets and external impulses still follow their own momentum.
    bool stream = metal && down && !a.vx && (a.vy == 0 || a.vy == down) && ref(g, x, y - down)->id == id;
    int speed = stream ? 1 : gas ? 2 : 6;
    // The last 100 degrees of cooling damp spray and pressure jets, but
    // the surface can still level until the moment it freezes.
    bool viscous = sticky || (metal && a.t < mat[id].freeze + 100);
    int v = bound(a.vy + grav, -speed, speed);
    int sx = a.vx ? sign(a.vx) : direction(r >> 4), sy = sign(v);
    int ax = min_i(12, abs(a.vx)), ay = abs(v), n = max_i(ax, ay);
    int u = x, b = y;
    // A spore drifts down, so it can reach soil even in a still chamber.
    if (id == M_SPORE && !a.vx && r % 3 == 0) {
        ax = 1;
        sx = direction(r >> 8);
    }
    for (int k = 1; k <= n; k++) {
        int tx = x + sx * ((ax * k + n / 2) / n), ty = y + sy * ((ay * k + n / 2) / n);
        if (sealed_corner(g, u, b, tx, ty)) break;
        Id m = ref(g, tx, ty)->id;
        if (passes(m, s)) {
            int ox = tx + (tx - u), oy = ty + (ty - b);
            if (!ref(g, ox, oy)->id && !sealed_corner(g, tx, ty, ox, oy)) {
                u = ox;
                b = oy;
            }
            break;
        }
        if (m) {
            if (u == x && b == y && ty - y == down && can_sink(id, m, relative) && !busy(g, tx, ty)) {
                if (wait) {
                    schedule(g, x, y);
                    return;
                }
                a.vy = 0;
                a.vx = 0;
                exchange(g, x, y, tx, ty, a);
                return;
            }
            break;
        }
        u = tx;
        b = ty;
    }
    if (u != x || b != y) {
        if (wait) {
            schedule(g, x, y);
            return;
        }
        a.vy = v;
        a.vx = bound(a.vx, -12, 12) - sign(a.vx);
        exchange(g, x, y, u, b, a);
        return;
    }
    // Convert some impact speed into horizontal spray. No new mass is added.
    int impact = s == LIQUID && !viscous && a.vy * down >= 3 ? min_i(3, abs(a.vy) / 2) : 0;
    if (a.vx || a.vy) {
        a.vx = a.vy = 0;
        *p = a;
        mark(g, x, y, false);
    }
    if (sticky && s == POWDER && ref(g, x, y + down)->id) return;
    if (down)
        for (int k = 0, d = sx; k < 2; k++, d = -d) {
            int tx = x + d, ty = y + down;
            if (!can_sink(id, ref(g, tx, ty)->id, relative) || busy(g, tx, ty) ||
                sealed_corner(g, x, y, tx, ty))
                continue;
            if (wait) {
                schedule(g, x, y);
                return;
            }
            a.vy = down;
            exchange(g, x, y, tx, ty, a);
            return;
        }
    if (s == POWDER || (!down && !gas)) return;
    bool head = down && ref(g, x, y - down)->id == id;
    bool surface = !gas && !sticky && !head && !ref(g, x, y - down)->id;
    for (int k = 0, d = sx; k < 2; k++, d = -d) {
        Id side = ref(g, x + d, y)->id;
        if (side == id) {
            if (surface && balance(g, x, y, a, d, down)) return;
            continue;
        }
        if (side && !passes(side, s)) {
            if (surface && rigid(side) && balance(g, x, y, a, d, down)) return;
            continue;
        }
        int dest = x, span = gas ? 1 : viscous ? 2 : 5;
        bool drop = false;
        for (int i = 1; i <= span; i++) {
            int tx = x + i * d;
            Id m = ref(g, tx, y)->id;
            if (passes(m, s) && !ref(g, tx + d, y)->id) {
                dest = tx + d;
                drop = down && !ref(g, dest, y + down)->id;
                break;
            }
            if (m || busy(g, tx, y)) break;
            dest = tx;
            if (down && !ref(g, tx, y + down)->id) {
                drop = true;
                break;
            }
        }
        if (dest == x) continue;
        if (!gas && !head && !impact && !drop) {
            if (surface && balance(g, x, y, a, d, down)) return;
            continue;
        }
        if (wait) {
            schedule(g, x, y);
            return;
        }
        if (head && !gas && !viscous) {
            int depth = 1;
            while (depth < 18 && ref(g, x, y - down * (depth + 1))->id == id) depth++;
            a.vx = d * (1 + depth / 4);
        } else if (impact) {
            a.vx = d * impact;
            if (impact >= 2 && !ref(g, dest, y - down)->id) a.vy = -down * (1 + impact / 2);
        }
        exchange(g, x, y, dest, y, a);
        return;
    }
}
// A stroke validates the whole row before moving any part. Pulls can
// detach a movable row from a fixed stop, including an opposing piston.
static bool stroke(Grid *g, int x, int y, int dx, int dy, bool pull) {
    int first = pull ? 2 : 1, i = first;
    if (pull && (ref(g, x + dx, y + dy)->id || busy(g, x + dx, y + dy))) return false;
    for (;; i++) {
        int u = x + i * dx, v = y + i * dy;
        Id id = ref(g, u, v)->id;
        if (!circuit_piece(id)) {
            if (!pull && (id || busy(g, u, v))) return false;
            break;
        }
        if (i - first >= 12 || busy(g, u, v)) return false;
    }
    if (i == first) return false;
    int step = pull ? -1 : 1, last = i - 1;
    for (int j = pull ? first : last; j >= first && j <= last; j -= step)
        change(g, x + (j + step) * dx, y + (j + step) * dy, *ref(g, x + j * dx, y + j * dy));
    int gap = pull ? last : first;
    change(g, x + gap * dx, y + gap * dy, cell(M_AIR));
    return true;
}
static bool read_sample(Grid *g, int x, int y, Cell device, int slot, Cell *out) {
    Point at = circuit_slot(device, (Point){x,y}, slot);
    Cell c = *ref(g, at.x, at.y);
    if (!circuit_specimen(c.id) || !frozen(g, at.x, at.y)) return false;
    *out = c;
    return true;
}
static bool pump(Grid *g, int x, int y, Cell p, int mode) {
    int k = (circuit_turn(p) + 3) & 3, dx = xstep[k], dy = ystep[k];
    if (mode < PUMP_SORT)
        return stroke(g, x, y, dx, dy, mode == PUMP_PULL || (mode == PUMP_SHUTTLE && (p.age & 1)));
    Cell input = *ref(g, x - dx, y - dy), sample;
    if (!input.id || rigid(input.id) || busy(g, x - dx, y - dy) ||
        !read_sample(g, x, y, p, 0, &sample)) return false;
    bool match = input.id == sample.id;
    if (mode == PUMP_FAMILY && mat[sample.id].base) match = mat[sample.id].base == mat[input.id].base;
    if (mode == PUMP_HEAT) match = input.t >= sample.t;
    int du = match ? dx : -dy, dv = match ? dy : dx;
    if (ref(g, x + du, y + dv)->id || busy(g, x + du, y + dv)) return false;
    input.vx = 3 * du;
    input.vy = 3 * dv;
    change(g, x + du, y + dv, input);
    change(g, x - dx, y - dy, cell(M_AIR));
    return true;
}
static bool weave(Grid *g, int x, int y, Cell p, int mode) {
    int k = circuit_turn(p), dx = xstep[k], dy = ystep[k];
    if (mode == LOOM_PULSE) return print_sample(g, x, y, dx, dy, true);
    int a = x - dx, b = y - dy, u = x + dx, v = y + dy;
    Cell *left = ref(g, a, b), *right = ref(g, u, v);
    if (!left->id || !right->id || busy(g, a, b) || busy(g, u, v)) return false;
    if (mode == LOOM_PAIR) {
        if (!g->w->creative) return false;
        Cell spec[4];
        for (int i = 0; i < 4; i++)
            if (!read_sample(g, x, y, p, i, &spec[i])) return false;
        if (left->id != spec[0].id || right->id != spec[1].id) return false;
        change(g, a, b, fresh_copy(spec[2]));
        change(g, u, v, fresh_copy(spec[3]));
        return true;
    }
    // Catalysts use exactly the same heat, dilution and odds as direct
    // contact. A failed attempt leaves the feed and both inputs intact.
    if (!g->w->creative && (ref(g, x + dy, y - dx)->id != M_STARDUST || busy(g, x + dy, y - dx)))
        return false;
    uint32_t rng = hash2(g->x0 + x, g->y0 + y, g->w->tick * 374761393u + g->w->seed);
    if (!table_reaction(g, a, b, left, u, v, right, rng)) return false;
    if (!g->w->creative) change(g, x + dy, y - dx, cell(M_AIR));
    return true;
}
static void mechanism(Grid *g, int x, int y, Cell *p) {
    if (p->aux == 12) {
        int mode = circuit_setting(*p);
        observe_pulse(g, x, y);
        bool ok = p->id == M_PUMP ? pump(g, x, y, *p, mode) : weave(g, x, y, *p, mode);
        if (ok) ++p->age;
        p->vy = !ok;
    }
    if (!--p->aux) p->vy = 0;
    // During a stroke the actuator took its turn. Do not conduct heat
    // straight back into a just-sorted grain or erase an empty outlet.
    mark(g, x, y, p->aux == 11);
}

static void update(Grid *g, int x, int y) {
    Cell *p = &g->ch->c[y * CH + x];
    Id a = p->id;
    if (!a || a == M_FRAME || ((g->ch->moved[y] | g->ch->frozen[y]) >> x & 1)) return;
    World *w = g->w;
    ++w->active_cells;
    // Dense water dominates the cost of filling or draining a basin. An
    // uncharged, isothermal interior has no exposed edges to interact with.
    if (a == M_WATER && !p->vx && !p->vy && p->t > mat[a].freeze && p->t < mat[a].melt && x > 0 &&
        x < CH - 1 && y > 0 && y < CH - 1 && p[-1].id == a && p[1].id == a && p[-CH].id == a &&
        p[CH].id == a && p[-1].t == p->t && p[1].t == p->t && p[-CH].t == p->t && p[CH].t == p->t &&
        p[CH - 1].id == a && p[CH + 1].id == a && p[-CH - 1].id == a && p[-CH + 1].id == a)
        return;
    uint32_t r = hash2(g->x0 + x, g->y0 + y, w->tick * 374761393u + w->seed);
    if (has(a, FADES) && update_lifetime(g, x, y, p, r)) return;
    if (has(a, LIFE) && grow(g, x, y, p, r)) return;
    if (a == M_CELL) {
        if (w->tick % circuit_period(*p) == 0) energize(g, x, y, a, -1);
    } else if (a == M_THERMAL) {
        if (w->tick % 16 == 0 && circuit_senses(*p, M_AIR)) energize(g, x, y, a, -1);
    } else if (has(a, PULSE)) energize(g, x, y, a, -1);
    if (a == M_DIODE && circuit_setting(*p)) logic(g, x, y, p);
    else if (a == M_SOLAR && circuit_setting(*p)) sensor(g, x, y, p);
    else if (has(a, WIRE) && p->aux && !(a == M_PUMP && circuit_setting(*p))) {
        if (p->aux == 12) energize(g, x, y, a, a == M_DIODE ? circuit_turn(*p) : -1);
        --p->aux;
        mark(g, x, y, false);
    }
    if (thermal(g, x, y, p, r)) return;
    for (int i = 0; i < 4; i++) {
        int k = (i + (int)(r & 3)) & 3, u = x + xstep[k], v = y + ystep[k];
        Cell *q = ref(g, u, v);
        if (q->id != a && q->id && contact_pair(g, x, y, p, u, v, q, scramble(r + (unsigned)i))) return;
        if (!q->id || p->t != q->t) conduct(g, x, y, p, u, v, q, scramble(r + 19u + (unsigned)i));
    }
    // A seed touching its growth medium stays attached between reaction
    // attempts. Sinking through it would strand pockets behind the crystal.
    if (a == M_CRYSTAL_SEED) {
        for (int i = 0; i < 4; i++) {
            Id m = ref(g, x + xstep[i], y + ystep[i])->id;
            if (contact[a][m]) return;
        }
    }
    if (!rigid(a)) flow(g, x, y, p, r);
    else if (p->age && has(a, METAL)) settle_drop(g, x, y, p);
}
static int order(const void *a, const void *b) {
    const Chunk *c = *(Chunk *const *)a, *d = *(Chunk *const *)b;
    if (c->y != d->y) return c->y > d->y ? -1 : 1;
    return (c->x > d->x) - (c->x < d->x);
}
// Collect time ice before applying any other fields. Keep occupied frozen
// blocks scheduled so that removing the last source releases them next tick.
static void suspend(Grid *g, int x, int y) {
    if (ref(g, x + 1, y)->id == M_STASIS && ref(g, x - 1, y)->id == M_STASIS &&
        ref(g, x, y + 1)->id == M_STASIS && ref(g, x, y - 1)->id == M_STASIS)
        return;
    schedule(g, x, y);
    for (int j = -5; j <= 5; j++)
        for (int i = -5; i <= 5; i++) {
            if (i * i + j * j > 25) continue;
            Chunk *c = page(g, x + i, y + j);
            Id m = c->c[index_in(x + i, y + j)].id;
            if (!m || m == M_STASIS) continue;
            c->frozen[(y + j) & 63] |= 1ull << ((x + i) & 63);
            c->pending |= block_bit(x + i, y + j);
        }
}
enum Pass { SUSPEND, FIELDS, PARTICLES };
static bool process(World *w, Chunk *c, enum Pass pass) {
    bool fields = false;
    Grid g = {.w = w, .ch = c, .x0 = c->x * CH, .y0 = c->y * CH};
    uint64_t scan = c->awake;
    while (scan) {
        int bit = 63 - __builtin_clzll(scan);
        scan ^= 1ull << bit;
        int x0 = (bit & 7) * 8, y0 = bit & 56;
        for (int y = y0 + 7; y >= y0; y--) {
            bool reverse = (((unsigned)y ^ w->tick) & 1) != 0;
            for (int k = 0; k < 8; k++) {
                int x = x0 + (reverse ? 7 - k : k);
                if (pass == PARTICLES)
                    update(&g, x, y);
                else {
                    Cell *p = &c->c[y * CH + x];
                    if (p->id == M_STASIS) {
                        if (pass == SUSPEND) suspend(&g, x, y);
                    } else if (p->id == M_DIODE && (p->vy & 3) && circuit_setting(*p)) {
                        // Snapshot both ports before the first pulse can travel.
                        // Reuse the field pass; sleeping gates need no work.
                        fields = true;
                        if (pass == FIELDS && !frozen(&g, x, y)) p->vy = (p->vy & 3) << 2;
                    } else if ((p->id == M_PUMP || p->id == M_COPY) && circuit_setting(*p)) {
                        if (p->aux) {
                            fields = true;
                            if (pass == FIELDS && !busy(&g, x, y)) mechanism(&g, x, y, p);
                        }
                    } else if (has(p->id, FIELD)) {
                        fields = true;
                        if (pass == FIELDS) field(&g, x, y, p);
                    }
                }
            }
        }
    }
    return fields;
}
void sim_tick(World *w, Pos focus_x, Pos focus_y, int rx, int ry) {
    w->active_blocks = w->active_cells = 0;
    // Wake edited pages when their coordinates reenter the active region.
    // In particular a save can have more active pages than fit in memory.
    if (w->stored) {
        Pos x0 = div_floor(focus_x - rx - CH, CH), y0 = div_floor(focus_y - ry - CH, CH);
        Pos x1 = div_floor(focus_x + rx, CH), y1 = div_floor(focus_y + ry, CH);
        for (Pos cy = y0; cy <= y1; ++cy) for (Pos cx = x0; cx <= x1; ++cx) {
            const Chunk *c = world_probe(w, cx, cy);
            if (c && !c->c && (c->pending || c->awake)) chunk_at(w, cx, cy);
        }
    }
    if (!w->resident) return;
    Chunk *stack[512];
    Chunk **list = w->resident <= COUNT(stack) ? stack : malloc((size_t)w->resident * sizeof(*list));
    if (!list) return;
    int count = 0;
    for (Chunk *c = w->head; c; c = c->next) {
        if (!(c->pending | c->awake)) continue;
        if (c->anchor != w->frame && (llabs(c->x * CH + CH / 2 - focus_x) > rx + CH / 2 ||
                                      llabs(c->y * CH + CH / 2 - focus_y) > ry + CH / 2))
            continue;
        if (llabs(c->x * CH) > LIMIT - CH * 2 || llabs(c->y * CH) > LIMIT - CH * 2) continue;
        c->seen = w->frame;
        c->awake |= c->pending;
        c->pending = 0;
        w->active_blocks += __builtin_popcountll(c->awake);
        prepare(c, w->frame);
        list[count++] = c;
    }
    qsort(list, (size_t)count, sizeof(*list), order);
    bool fields = false;
    for (int i = 0; i < count; i++) fields |= process(w, list[i], SUSPEND);
    if (fields)
        for (int i = 0; i < count; i++) process(w, list[i], FIELDS);
    for (int i = 0; i < count; i++) {
        process(w, list[i], PARTICLES);
        list[i]->awake = 0;
    }
    if (list != stack) free(list);
}
