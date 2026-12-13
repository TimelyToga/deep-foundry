#include "belt_sky.h"

#define TAU 6.283185307179586

/* The palettes meet halfway between mining sites. Keep Nacre away from the
 * landing shelf and the upper corners occupied by the flight instruments. */
typedef struct {
    Color haze, gas, fire;
    int x, y; // center of Nacre, as percentages of the viewport
} RegionSky;

static const RegionSky sky_colors[BELT_COUNT] = {
    {0x291938, 0x742c47, 0xf18a67, 15, 29}, {0x132357, 0x13638f, 0x70e5e7, 84, 30},
    {0x132e4c, 0x116767, 0x94e7bc, 15, 32}, {0x251954, 0x692672, 0xf486b8, 16, 29},
    {0x141d50, 0x3a429d, 0xc69ffc, 85, 32}, {0x311e39, 0x783737, 0xffbf5b, 83, 33},
    {0x241546, 0x542788, 0xe66bf4, 17, 31}, {0x142353, 0x264fa9, 0x75caff, 79, 29},
};

typedef struct {
    Canvas *c;
    Pos x, y;
    uint32_t seed;
    double t;
    int fade, height;
    Color haze, gas, fire;
    int cx, cy, r;
} Space;

/* Smooth value noise. The largest octave has period 128*256. Reduce integer
 * coordinates first so fine detail is stable even at the edge of the world. */
static int8_t lattice[256][256];
static float octave(float x, float y, int period) {
    int i = (int)floorf(x), j = (int)floorf(y);
    float u = x - i, v = y - j;
    u = u * u * (3 - 2 * u);
    v = v * v * (3 - 2 * v);
    const int8_t *a = lattice[j & 255], *b = lattice[(j + 1) & 255];
    int k = (i + 1) & (period - 1);
    i &= period - 1;
    float p = a[i] + (a[k] - a[i]) * u, q = b[i] + (b[k] - b[i]) * u;
    return (p + (q - p) * v) / 128;
}

static float noise(float x, float y) {
    return octave(x, y, 256);
}

enum { TILE_SIZE = 64, MAX_RADIUS = 384 };
typedef struct {
    uint32_t seed;
    int x, y;
    bool valid;
    uint8_t values[TILE_SIZE][TILE_SIZE];
} Dust;

/* Wrinkled sheets of luminous gas separated by narrow dark rifts. Cache
 * density alone so temperature can change continuously as the camera pans. */
static const Dust *dust_tile(int tx, int ty, uint32_t seed) {
    // Allow partial tiles around a 2048 x 480 density field.
    static Dust cache[9][34];
    Dust *d = &cache[ty % COUNT(cache)][tx % COUNT(cache[0])];
    if (d->valid && d->seed == seed && d->x == tx && d->y == ty) return d;
    d->seed = seed;
    d->x = tx;
    d->y = ty;
    d->valid = true;
    for (int x = 0; x < TILE_SIZE; x++) {
        int i = tx * TILE_SIZE + x;
        float slope = 124 * sinf((i % 1024) * TAU / 1024);
        for (int y = 0; y < TILE_SIZE; y++) {
            int j = ty * TILE_SIZE + y;
            float a = noise(i / 128.f, j / 128.f), b = noise(i / 64.f, j / 64.f);
            float c = noise(i / 32.f + b, j / 32.f + a);
            float u = i + b * 24 + c * 11, v = j + a * 37 + b * 19 + c * 7;
            float curls = noise(u / 16, v / 16) + .58f * noise(u / 8, v / 8) +
                          .34f * noise(u / 4, v / 4) + .19f * noise(u / 2, v / 2);
            float band = (j % 512) + slope + a * 68 + b * 33 + c * 17 + curls * 8;
            band -= 512 * floorf(.5f + band / 512);
            float f = 1 - fabsf(band) / 202;
            float gas = 100 * f * f + 41 * a + 28 * b + 23 * c + 17 * curls;
            float rift = band + curls * 21 + b * 35;
            gas += 72 / (1 + .0018f * rift * rift) - 88 / (1 + .006f * (rift - 24) * (rift - 24));
            d->values[y][x] = bound(34 + gas, 0, 255);
        }
    }
    return d;
}

static void nebula(Space *s) {
    Canvas *c = s->c;
    Color pal[256], stops[] = {0x04081a, 0x0b1130, s->haze, s->gas, mix(s->gas, s->fire, 152)};
    for (int i = 0; i < 256; i++) pal[i] = mix(stops[i / 64], stops[i / 64 + 1], i % 64 * 4);

    int step = min_i(5, (c->h + 479) / 480);
    int ox = mod(div_floor(s->x, 32) - c->w / (2 * step), 65536);
    int oy = mod(div_floor(s->y + 6912, 32) - c->h / (2 * step), 65536);
    for (int y = 0; y < c->h; y += step) {
        int j = oy + y / step, h = min_i(step, c->h - y);
        Color *p = c->pixels + y * c->w;
        for (int x = 0; x < c->w;) {
            int i = ox + x / step;
            const Dust *d = dust_tile(i / TILE_SIZE, j / TILE_SIZE, s->seed);
            const uint8_t *row = d->values[j % TILE_SIZE];
            int k = i % TILE_SIZE;
            if (s->fade == 256) {
                int n = min_i(TILE_SIZE - k, (c->w - x) / step);
                for (int q = 0; q < n; q++) {
                    Color col = pal[row[k++]];
                    p[x] = col;
                    if (step >= 2) p[x + 1] = col;
                    if (step >= 3) p[x + 2] = col;
                    if (step >= 4) p[x + 3] = col;
                    if (step >= 5) p[x + 4] = col;
                    x += step;
                }
            }
            for (; k < TILE_SIZE && x < c->w; k++) {
                Color col = pal[row[k]];
                int end = min_i(c->w, x + step);
                if (s->fade == 256) {
                    for (; x < end; x++) p[x] = col;
                } else {
                    for (; x < end; x++)
                        for (int a = 0; a < h; a++) {
                            Color *q = p + x + a * c->w;
                            *q = mix(*q, col, s->fade);
                        }
                }
            }
        }
        if (s->fade == 256)
            for (int a = 1; a < h; a++) memcpy(p + a * c->w, p, sizeof(Color) * c->w);
    }
}

static void stars(Space *s, int plane) {
    Canvas *c = s->c;
    int depth = plane ? 13 : 58;
    Pos left = div_floor(s->x, depth) - c->w / 2, top = div_floor(s->y, depth) - c->h / 2;
    int gap = plane ? max_i(21, s->height / 17) : max_i(9, s->height / 50);
    int margin = max_i(34, s->height / 18);
    for (Pos j = div_floor(top - margin, gap); j * gap < top + c->h + margin; j++) {
        for (Pos i = div_floor(left - margin, gap); i * gap < left + c->w + margin; i++) {
            uint32_t h = hash2(i, j, s->seed + plane);
            int x = (int)(i * gap - left) + (int)(h & 65535) % gap;
            int y = (int)(j * gap - top) + (int)(h >> 16) % gap;
            h = scramble(h);
            Color tint = (h & 1) ? 0x9ed1ff : (h & 2) ? 0xffd8ab : 0xc7beff;
            int a = plane ? 84 + (h >> 24) / 2 : 16 + (h >> 24) / 3;
            if (plane) {
                if ((h & 7) == 6 && s->height > 450)
                    glow(c, x, y, s->height / 148, tint, s->fade / 7);
                a += (int)(21 * sin(s->t * (.6 + .1 * (h % 9)) + h % 137));
                if ((h & 31) == 3) {
                    tint = (h & 64) ? 0x85beff : 0xffdfb0;
                    int span = max_i(2, s->height / (62 + (int)(h >> 24) / 2));
                    glow(c, x, y, span * 3, tint, s->fade / 10);
                    glow(c, x, y, span, tint, s->fade / 3);
                    for (int k = -span; k <= span; k++) {
                        int v = s->fade / (1 + abs(k) * 2);
                        dot(c, x + k, y, tint, v);
                        dot(c, x, y + k, tint, v);
                    }
                    a = 242;
                }
            }
            dot(c, x, y, tint, a * s->fade / 256);
            if (!plane && s->height > 400 && (h & 127) == 4) {
                // Loose clusters break up the even distribution of field stars.
                for (int k = 0; k < 14; k++) {
                    h = scramble(h + 7);
                    int u = (int)(h & 31) + (int)(h >> 5 & 31) - 31;
                    int v = (int)(h >> 10 & 31) + (int)(h >> 15 & 31) - 31;
                    dot(c, x + u, y + v / 2 - u / 3, tint, (13 + (h >> 26)) * s->fade / 256);
                }
            }
        }
    }
}

/* Build a cylindrical map once per world. Its high byte stores city lights.
 * Wrap the longest octave in longitude, including its smaller harmonics. */
enum { MAP_W = 1024, MAP_H = 256 };
static Color albedo_map[MAP_H][MAP_W];

static void continents(uint32_t seed) {
    for (int x = 0; x < MAP_W; x++) {
        float u = x / 64.f;
        for (int y = 0; y < MAP_H; y++) {
            float v = y / 40.f;
            float a = octave(u, v, 16), b = octave(2 * u, 2 * v, 32), c = octave(4 * u, 4 * v, 64);
            float dust = octave(16 * u, 16 * v, 256);
            float field = a + .69f * b + .38f * c + .17f * dust;
            float jet = 3 * v + .77f * b + .41f * c + .23f * dust;
            float cloud = octave(u, jet, 16) + .56f * octave(4 * u, jet * 3, 64) +
                          .36f * octave(8 * u, jet * 5, 128);
            Color col = field > .07f     ? field > .49f ? 0x508aa5 : 0x55b49d
                        : field > -.014f ? 0x20b2d0
                                         : 0x1758ae;
            col = mix(col, 0xe6f6ff, (cloud - .08f) * 337);
            col = mix(col, 0x9ae3eb, (abs(y - MAP_H / 2) - 107 + dust * 5) * 10);
            int city = 0;
            if (field > .07f && field < .32f && cloud < .42f && c < .3f) {
                uint32_t k = hash2(x, y, seed);
                city = (k & 7) < 3 ? 68 + (k >> 25) : 20;
            }
            albedo_map[y][x] = col | ((Color)city << 24);
        }
    }
}

/* Cache the projection. Longitude follows the camera while the sun stays
 * on the same side. The bright blue rim is light through the atmosphere. */
static void nacre(Space *s) {
    enum { DIAMETER = 2 * MAX_RADIUS };
    typedef struct {
        int16_t lon;
        uint8_t sun, rim;
    } Sample;
    static Sample model[DIAMETER + 1][DIAMETER + 1];
    static int radius;
    Canvas *c = s->c;
    int r = s->r;
    bool build = radius != r;
    radius = r;
    int spin = mod(div_floor(s->x, 48), MAP_W);
    Color rim = mix(0x8ce7ff, s->fire, 89);
    for (int j = -r; j <= r; j++) {
        int half = (int)sqrt(r * r - j * j);
        Sample *src = &model[r + j][r];
        if (build)
            for (int i = -half; i <= half; i++) {
                float u = (float)i / r, v = (float)j / r, z = sqrtf(fmaxf(0, 1 - u * u - v * v));
                float light = .59f * u - .74f * v - .4f * z;
                float edge = fmaxf(0, 1 - 2.1f * z);
                src[i] = (Sample){(int)roundf(atan2f(u, z) * MAP_W / TAU),
                                  bound(38 + light * 284, 5, 255),
                                  bound(edge * edge * fmaxf(43, 174 + light * 343), 0, 255)};
            }
        int y = s->cy + j;
        if (y < 0 || y >= c->h) continue;
        int first = max_i(-half, -s->cx), last = min_i(half, c->w - 1 - s->cx);
        Color *p = c->pixels + y * c->w + s->cx;
        Color *row = albedo_map[(j + r) * (MAP_H - 1) / (2 * r)];
        for (int i = first; i <= last; i++) {
            Sample f = src[i];
            Color albedo = row[(spin + f.lon) & (MAP_W - 1)];
            Color col = mix(0x090e26, albedo, f.sun);
            if ((albedo >> 24) && f.sun == 5) col = mix(col, 0xffbd62, albedo >> 24);
            if (f.rim) col = mix(col, rim, f.rim);
            p[i] = s->fade == 256 ? col : mix(p[i], col, s->fade);
        }
    }
}

/* Invert the ellipse to sample the same radial profile at every azimuth.
 * Each of the eight industrial arcs has a docking bay and two power rails. */
static void crown(Space *s, int mask) {
    if (!mask) return;
    Canvas *c = s->c;
    int r = s->r;
    for (int y = -r * 5 / 4; y <= r * 5 / 4; y++) {
        for (int x = -2 * r; x <= 2 * r; x++) {
            float a = (.78f * x - .24f * y) / (1.443f * r),
                  b = (.52f * x + 1.69f * y) / (1.443f * r);
            float d = a * a + b * b;
            if (d < .76f || d > 1.28f || (b < 0 && x * x + y * y <= r * r)) continue;
            float t = atan2f(b, a) * (8 / TAU);
            if (t < 0) t += 8;
            int part = (int)t & 7;
            if (!(mask & (1 << part))) continue;
            int bay = (int)(t * 128) & 127;
            bool port = bay >= 54 && bay < 74;
            float radial = (sqrtf(d) - 1) * 100;
            if (fabsf(radial) > (port ? 12 : 7)) continue;
            Color lamp = asteroids[part].tint;
            Color steel = mix(0x39486c, 0xadc0d3, 106 + (a - b) * 52);
            Color col = 0x111830;
            if (port) {
                if (fabsf(radial) > 8)
                    col = steel;
                else if (fabsf(radial) < 3)
                    col = lamp;
                else
                    col = mix(0x273355, steel, 95);
            } else if (fabsf(radial) > 5)
                col = radial * b > 0 ? 0x354567 : steel;
            else if (fabsf(radial) < 1.1f)
                col = lamp;
            else if ((bay & 7) == 0)
                col = steel;
            if (bay <= 1 || bay >= 126) col = 0x788eab;
            dot(c, s->cx + x, s->cy + y, col, s->fade);
        }
    }
    for (int k = 0; k < 8; k++) {
        if (!(mask & (1 << k))) continue;
        double t = (k + .5) * TAU / 8;
        int x = (int)round((cos(t) * 1.69 + sin(t) * .24) * r);
        int y = (int)round((sin(t) * .78 - cos(t) * .52) * r);
        if (k >= 4 && x * x + y * y <= r * r) continue;
        int h = max_i(2, r / 7), a = (int)(163 + 72 * sin(s->t * 2 + k)) * s->fade / 256;
        Color lamp = asteroids[k].tint;
        shade(c, s->cx + x, s->cy + y - h, max_i(1, r / 65), h, 0xc4d5dd, s->fade);
        glow(c, s->cx + x, s->cy + y - h, h, lamp, a / 2);
        dot(c, s->cx + x, s->cy + y - h, lamp, a);
    }
}

/* The two large glows have long scanlines. Clip each line to the disk
 * before the inner loop so that every pixel uses the same blend. */
static void halo(Canvas *c, int x, int y, int r, Color col, int alpha) {
    float inv = 1.f / (r * r);
    for (int j = max_i(0, y - r); j < min_i(c->h, y + r); j++) {
        Color *p = c->pixels + j * c->w;
        int dy = (j - y) * (j - y), half = (int)sqrt(r * r - dy);
        int end = min_i(c->w, x + half + 1);
        for (int i = max_i(0, x - half); i < end; i++) {
            float a = 1 - ((i - x) * (i - x) + dy) * inv;
            p[i] = mix(p[i], col, (int)(alpha * a * a));
        }
    }
}

static void traffic(Space *s) {
    Canvas *c = s->c;
    for (int k = 0; k < 3; k++) {
        int speed = k == 1 ? -1 : 1;
        int gap = c->w + 2 * max_i(64, s->height / 15);
        int x = mod((Pos)floor(s->t * speed * (k + 2) * s->height / 215.) +
                        gap * (k * 39 + 7) / 100 - div_floor(s->x, 9),
                    gap) -
                (gap - c->w) / 2;
        int y = (int)(c->h * (.16 + .21 * k + .04 * sin(s->t * .12 + k))) - x / 14;
        int trail = max_i(6, s->height / 18);
        Color beam = k ? 0x82dcff : 0xffdb94;
        for (int i = 1; i <= trail; i++)
            dot(c, x - i * speed, y + i * speed / 14, beam, s->fade * 4 / (6 + i));
        if (k == 1 && trail >= 18) {
            int w = trail / 4;
            shade(c, x - w, y - 1, w, 3, 0x435373, s->fade * 3 / 4);
            shade(c, x - w, y - 1, w - 2, 1, 0xafcce5, s->fade * 3 / 4);
            shade(c, x - 3, y - 3, 2, 6, 0x6781a2, s->fade);
            dot(c, x - 3, y - 3, 0xff7b67, s->fade);
        }
        glow(c, x, y, trail / 5, beam, s->fade / 5);
        dot(c, x, y, 0xfff9de, s->fade);
    }
}

void belt_sky(Canvas *c, Pos left, Pos top, uint32_t seed, double seconds, int completed_mask) {
    if (!c || !c->pixels || c->w <= 0 || c->h <= 0 || top >= -3800) return;
    Pos x = left > INT64_MAX - c->w / 2 ? INT64_MAX : left + c->w / 2;
    Pos y = top + c->h / 2;
    if (y >= -3800) return;
    static uint32_t previous;
    static bool ready;
    if (!ready || seed != previous) {
        for (int i = 0; i < 256; i++)
            for (int j = 0; j < 256; j++) lattice[i][j] = (int)(hash2(i, j, seed) >> 24) - 128;
        continents(seed);
        ready = true;
        previous = seed;
    }

    int index = mod(div_floor(x, BELT_STRIDE) + 4, BELT_COUNT);
    int local = mod(x, BELT_STRIDE);
    const RegionSky *a = sky_colors + index;
    const RegionSky *b = sky_colors + mod(index + (local < BELT_STRIDE / 2 ? -1 : 1), BELT_COUNT);
    double u = clamp((abs(local - BELT_STRIDE / 2) - 840.) / (BELT_STRIDE / 2 - 840), 0, 1);
    double t = u * u * (3 - 2 * u) * .5;
    int h = min_i(c->h, c->w * 3 / 4);
    double inset = clamp((600 - h) / 360., 0, 1);
    double cx = (a->x + t * (b->x - a->x)) * .01;
    Space s = {.c = c,
               .x = x,
               .y = y,
               .seed = seed,
               .t = seconds,
               .fade = y <= -4900 ? 256 : (int)(-3800 - y) * 256 / 1100,
               .height = h,
               .haze = mix(a->haze, b->haze, 256 * t),
               .gas = mix(a->gas, b->gas, 256 * t),
               .fire = mix(a->fire, b->fire, 256 * t),
               .cx = (int)round(c->w * (cx + (.5 - cx) * inset * .24)),
               .cy = (int)round(c->h * ((a->y + t * (b->y - a->y)) * .01 + .052 * inset -
                                        .04 * sin(mod(y + 6912, 8192) * TAU / 8192))),
               .r = bound(h / 6, 1, MAX_RADIUS)};

    nebula(&s);
    stars(&s, 0);
    stars(&s, 1);
    halo(c, s.cx, s.cy, s.r * 2, s.gas, s.fade / 2);
    halo(c, s.cx + s.r / 7, s.cy - s.r / 6, s.r * 3 / 2, s.fire, s.fade / 3);
    nacre(&s);
    crown(&s, completed_mask);
    traffic(&s);
}
