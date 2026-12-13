#include "drop_art.h"
#include "belt_world.h"

#define TURN 6.283185307179586

enum {
    INK = 0x070d21,
    SHADE = 0x18213d,
    STEEL = 0x49587c,
    EDGE = 0x97b2cd,
    WHITE = 0xfffce1,
    GOLD = 0xffbc40,
    RED = 0xfb6536,
    ICE = 0x74fffb
};

static double ease(double a, double b, double x) {
    double t = clamp((x - a) / (b - a), 0, 1);
    return t * t * (3 - 2 * t);
}

static float noise(float x, float y, uint32_t seed) {
    int i = (int)floorf(x), j = (int)floorf(y);
    float u = x - i, v = y - j;
    u *= u * (3 - 2 * u);
    v *= v * (3 - 2 * v);
    float p = (hash2(i, j, seed) >> 24) * (1 - u) + (hash2(i + 1, j, seed) >> 24) * u;
    float q = (hash2(i, j + 1, seed) >> 24) * (1 - u) + (hash2(i + 1, j + 1, seed) >> 24) * u;
    return (p + (q - p) * v) / 128.f - 1;
}

static void space(Canvas *c, int site) {
    static const Color gas[] = {0xac3f68, 0x207ea2, 0x218781, 0x8b417f,
                                0x5a4da8, 0xbd523e, 0x78359e, 0x384caf};
    Color tint = asteroids[site].tint;
    int w = c->w, h = c->h, cy = h * 29 / 100;
    double tall = ease(.48, .84, (double)h / w);
    int cx = w * (.16 - .025 * tall), radius = min_i(h / 5, w * (1. / 13 + .024 * tall));
    float depth = 6.f / fmaxf(w, h * 1.8f);
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            float x = i * 6.f / w, y = j * 6.f / w;
            float a = noise(x, y, site), b = noise(2 * x + a, 2 * y, site + 5);
            float u = x + .24f * a, v = y + .25f * b;
            float f = noise(6 * u, 6 * v, site) + .5f * noise(13 * u, 13 * v, site) +
                      .28f * noise(26 * u, 26 * v, site);
            float d = j * depth - 1.66f + .76f * fabsf(x - 3) + .41f * a + .25f * b + .09f * f;
            float k = 1 / (1 + 4 * d * d), rift = d + .14f * f + .09f * b;
            Color col = mix(0x03081a, 0x1c275a, 42 + 22 * a + 17 * f + 153 * k);
            col = mix(col, gas[site], k * (135 + 56 * a + 70 * b + 45 * f));
            col = mix(col, tint, (129 + 62 * f + 52 * b) / (1 + 33 * rift * rift) - 52);
            c->pixels[j * w + i] = col;
        }
    }
    for (int i = 0; i < w * h / 96; i++) {
        uint32_t s = hash2(i, site, 14);
        int x = s % w, y = scramble(s) % h;
        Color col = s & 64 ? 0xb0daff : 0xffdbbf;
        if ((s >> 24) < 9) {
            glow(c, x, y, 6, col, 38);
            for (int k = -2; k <= 2; k++) {
                dot(c, x + k, y, col, 251 / (1 + 3 * abs(k)));
                dot(c, x, y + k, col, 251 / (1 + abs(k)));
            }
        } else
            dot(c, x, y, col, 25 + (s >> 25));
    }

    // Nacre. Clouds follow the curvature of the disk. Its night side has
    // small clusters of amber lights along the coasts.
    glow(c, cx, cy, 2 * radius, 0x458afb, 83);
    glow(c, cx + radius / 4, cy - radius / 4, radius * 3 / 2, 0x6df2ff, 105);
    for (int j = -radius; j <= radius; j++) {
        for (int i = -radius; i <= radius; i++) {
            float x = (float)i / radius, y = (float)j / radius;
            float d = x * x + y * y;
            if (d > 1) continue;
            float z = sqrtf(1 - d), light = .67f * x - .69f * y - .27f * z;
            float u = atan2f(x, z) * 3, v = 4 * y + z * .8f + .4f * x;
            float a = noise(u, v, site) + .48f * noise(u * 3, v * 3, site);
            float b = noise(2 * u, 4 * v + a, site + 6) + .64f * noise(4 * u, 9 * v + a, site);
            Color base = a > .12f ? 0x4db8ae : 0x2675d8;
            base = mix(base, 0xebffff, 42 + 246 * b);
            Color col = mix(0x090f2b, base, 29 + 268 * light);
            if (light < -.15f && a > .10f && a < .33f && (hash2(i, j, site) & 3) == 1)
                col = mix(col, 0xffbe69, 98 + (hash2(i, j, 4) >> 25));
            col = mix(col, 0x6cdaff, fmaxf(0, 1 - 2.4f * z) * (89 + 238 * light));
            if (d > .91f) col = mix(col, 0xedfff4, 323 * light);
            px(c, cx + i, cy + j, col);
        }
    }
}

// Faceted fragments of the local ore body. The light strikes the left rim.
static void rock(Canvas *c, int x, int y, int size, Color tint, int seed) {
    for (int i = -size; i <= size; i++) {
        int a = abs(i + size / 4);
        int top = max_i(abs(i) - size, a / 3 - size * 3 / 4) + (int)(hash2(i / 3, 0, seed) % 3) - 1;
        int end = min_i(2 * (size - abs(i)), size / 2 - i / 5) + (int)(hash2(i / 4, 19, seed) % 3) - 1;
        int facet = abs(i + size / 2) * 2 - size;
        for (int j = top; j <= end; j++) {
            int cut = j + size / 3 + i / 4, b = i + (int)(hash2(i / 3, j / 3, seed) % 3);
            Color col = cut < 0 ? 0x484866 : j < b / 2 ? 0x222849 : 0x151832;
            if (j < facet && b > -size / 4) col = mix(col, INK, 116);
            if (cut < 0 && i < -size / 6) col = mix(col, tint, 75);
            if (j == top || i == -size) col = mix(col, tint, 109);
            px(c, x + i, y + j, col);
        }
    }
}

static void terrain(Canvas *c, int site, int floor_y) {
    int w = c->w, h = c->h;
    Color tint = asteroids[site].tint;
    for (int i = 0; i < 34; i++) {
        uint32_t s = hash2(i, site, 279);
        int x = (s & 1) ? w * (70 + (s >> 8) % 31) / 100 : w * ((s >> 8) % 31) / 100;
        int y = h * (42 + (s >> 16) % 27) / 100 - (x > w / 2 ? h / 4 : 0);
        rock(c, x, y, (s >> 28) / 3 + 1, tint, i);
    }
    rock(c, w * 82 / 100, h * 29 / 100, w / 28, tint, site);
    rock(c, w * 89 / 100, h * 19 / 100, w / 55, tint, site + 1);
    // Two ridges in shadow behind the landing shelf.
    for (int layer = 0; layer < 2; layer++) {
        for (int i = 0; i < w; i++) {
            int distance = min_i(i, w - i);
            float k = fmaxf(0, 1 - distance * 5.f / w);
            float a = noise(i * .025f, layer, site), b = noise(i * .1f, layer, site);
            int top = floor_y - h * (.22f * k + .087f * a + .035f * b + .13f - .065f * layer);
            Color col = layer ? 0x11162b : mix(0x191d3a, tint, 31);
            for (int j = top; j <= floor_y + 8; j++) {
                float v = noise((i + j * .34f) * .083f, j * .056f, site + layer);
                int n = (v + .45f) * 4;
                Color shade = mix(col, tint, 7 * n - (j - top) / 2);
                if (j == top || (v > .04f && j < top + 3)) shade = mix(col, tint, 62 + 7 * n);
                px(c, i, j, shade);
            }
        }
    }
    for (int x = 0; x < w; x++) {
        int side = min_i(x, w - x);
        int start = floor_y + 2 + (int)(3 * noise(x * .15f, 0, site)) - max_i(0, w / 20 - side) * 3 / 2;
        for (int y = start; y < h; y++) {
            float a = noise(x * .066f, y * .097f, site);
            float b = noise(x * .20f, y * .21f, site) + .58f * noise(x * .55f, y * .52f, site);
            int d = y - start, seam = (int)(y + .18f * x + 7 * a + 2 * b) % 25;
            Color col = mix(0x14182b, 0x566684, 72 + 69 * a + 64 * b);
            if (seam <= 4 && a > -.35f) col = mix(col, tint, 102 + 117 * b);
            col = mix(col, INK, d * 4);
            if (d < 2) col = mix(col, tint, 143 - 60 * d);
            px(c, x, y, col);
        }
    }
}

typedef struct {
    Color top, light, mid, dark;
} Paint;
static const Paint pearl = {WHITE, 0xdbe5e1, 0x899fbd, 0x394c70},
                   amber = {0xfff199, GOLD, 0xee7729, 0x833340},
                   aqua = {0xbcfffa, 0x4bdacb, 0x1784a3, 0x1d3f6a}, iron = {EDGE, STEEL, 0x303c60, SHADE};

static void casing(Canvas *c, int x, int y, int w, int h, Paint p) {
    int bevel = min_i(5, min_i(w, h) / 4);
    for (int j = 0; j < h; j++) {
        int cut = max_i(0, bevel - min_i(j, h - 1 - j));
        Color col = !j ? p.top : j < h / 2 ? p.light : j < 3 * h / 4 ? p.mid : j == h - 1 ? INK : p.dark;
        box(c, x + cut, y + j, w - 2 * cut, 1, col);
        if (j && j < h - 1) {
            px(c, x + cut, y + j, j < h / 2 ? p.top : p.mid);
            px(c, x + w - cut - 1, y + j, j < h / 2 ? p.mid : p.dark);
        }
    }
}

static void stripes(Canvas *c, int x, int y, int n) {
    box(c, x - 1, y - 1, n * 6 + 3, 6, INK);
    for (int i = 0; i < n; i++)
        for (int j = 0; j < 4; j++) box(c, x + 6 * i + 3 - j, y + j, 3, 1, j < 3 ? GOLD : RED);
}

static void lamp(Canvas *c, int x, int y, Color col, int strength) {
    glow(c, x, y, 8, col, strength / 2);
    box(c, x - 1, y, 3, 2, col);
    px(c, x, y, WHITE);
}

// Three rows of cells catch the light across a tilted glass face.
static void array(Canvas *c, int x, int y, int size, double a) {
    int width = size * 4 / 5, height = width * 3 / 5, cell = width / 5;
    int top = y - height - size / 4;
    casing(c, x - size / 4, y - 5, size / 2, 6, iron);
    casing(c, x - 3, top + height - 1, 7, y - top - height, pearl);
    for (int j = -1; j <= height + 2; j++) {
        int left = x - width / 2 + height / 8 - j / 4;
        box(c, left - 1, top + j, width + 3, 1, INK);
        if (j < 0 || j > height) continue;
        for (int i = 0; i <= width; i++) {
            int k = abs(i + j + 1 - width * 2 / 3);
            Color col = mix(0x273498, 0x408bda, 212 - 171 * j / height);
            if (k < cell || (k > cell + 1 && k < cell + 4)) col = mix(col, 0x97efff, 101);
            if (i * 5 % width < 5 || j * 3 % height < 3) col = 0x86cef5;
            if (j == 0 || i == 0) col = 0xe6fcff;
            if (j == height || i == width) col = EDGE;
            px(c, left + i, top + j, col);
        }
    }
    box(c, x - 2, y - 4, 5, 1, ICE);
    box(c, x - 1, y - size / 4 + 3, 3, 2, 0xc37a40);
    double f = 2 * a - TURN * x / c->w;
    int shine = 2900 * (cos(f) - .91);
    if (shine > 0) {
        int u = x + cell * (1 + sin(f)), v = top + cell;
        glow(c, u, v, cell, WHITE, shine / 2);
        for (int j = -3; j <= 3; j++) {
            dot(c, u, v + j, WHITE, shine * 2 / (abs(j) + 1));
            dot(c, u + j, v, WHITE, shine / (abs(j) + 1));
        }
    }
}

static void depot(Canvas *c, int x, int y, int size) {
    int r = size / 2 - 2, top = y - r * 3 / 2;
    casing(c, x - r, top, 2 * r + 1, y - top + 1, iron);
    box(c, x - r + 3, top + 4, 2 * r - 5, y - top - 9, INK);
    for (int j = top + 6; j < y - 8; j += 4) box(c, x - r + 5, j, 2 * r - 9, 2, 0x213952);
    int n = (2 * r - 9) / 4;
    for (int j = 0; j < n; j++) box(c, x - 2 * n + 4 * j, y - 4, 2, 1, j % 4 ? EDGE : ICE);
    for (int i = -1; i <= 1; i += 2) {
        int u = x + i * (r - 5);
        for (int j = 0; j < r / 4; j++) {
            line(c, u, top + 4 + j, x - i * (r - 5), y - 7 - r / 4 + j, j ? STEEL : EDGE);
        }
        casing(c, x + i * (r - 2) - 2, top + 1, 5, y - top - 2, pearl);
        casing(c, u - 3, top + 3, 7, 5, iron);
        casing(c, u - 3, y - 10, 7, 6, amber);
        box(c, u - 1, y - 9, 3, 2, INK);
        casing(c, x + i * (r - 2) - 3, top - 7, 7, 9, iron);
        box(c, x + i * (r - 2) - 2, top - 6, 5, 2, WHITE);
        px(c, x + i * (r - 3), y - 4, GOLD);
    }
    casing(c, x - 6, (y + top) / 2 - 5, 13, 9, aqua);
    box(c, x - 4, (y + top) / 2 - 2, 9, 2, ICE);
    casing(c, x - r + 4, top - 5, 2 * r - 7, 6, amber);
    box(c, x - 4, top - 2, 9, 3, INK);
    box(c, x - 3, top - 1, 7, 1, ICE);
    glow(c, x, (y + top) / 2, 12, 0x18cafb, 64);
}

static void terminal(Canvas *c, int x, int y, int r, double a) {
    casing(c, x - r + 2, y - 7, 2 * r - 3, 8, iron);
    casing(c, x - 5, y - 2 * r, 11, 2 * r - 5, pearl);
    box(c, x - 2, y - r, 4, r - 5, INK);
    for (int j = 0; j < 3; j++) box(c, x - 1, y - r + 3 * j, 2, 1, ICE);
    int cy = y - r * 3 / 2 - 6;
    for (int j = 0; j < 3; j++) {
        int d = r * (2 + j) / 5;
        ring(c, x, cy, d + 1, 0x1f5d81);
        ring(c, x, cy, d, mix(0x2b9bae, 0xcdffff, 125 + 120 * cos(4 * a - j * TURN / 3)));
    }
    disk(c, x, cy, 6, INK);
    disk(c, x, cy, 5, 0xe46e26);
    disk(c, x, cy - 1, 4, GOLD);
    disk(c, x - 1, cy - 2, 2, WHITE);
    glow(c, x, cy, 16, 0xffab45, 72);
}

static void stellar(Canvas *c, int x, int y, int r, double a) {
    int cy = y - r - 3;
    casing(c, x - r, y - 9, 2 * r + 1, 10, iron);
    disk(c, x, cy, r + 1, INK);
    disk(c, x, cy, r, STEEL);
    ring(c, x, cy, r - 1, EDGE);
    disk(c, x, cy, r - 4, INK);
    ring(c, x, cy, r - 5, RED);
    ring(c, x, cy, r - 6, GOLD);
    for (int i = 0; i < 12; i++) {
        double t = TURN * i / 12;
        int u = x + round((r - 2) * cos(t)), v = cy + round((r - 2) * sin(t));
        casing(c, u - 3, v - 4, 7, 9, i % 3 ? iron : amber);
        box(c, u - 1, v - 1, 3, 2, i % 3 ? EDGE : WHITE);
    }
    for (int i = 0; i < 84; i++) {
        double t = TURN * i / 84;
        int d = r / 2 + 2 * sin(3 * t + 3 * a) + 2 * sin(7 * t - 5 * a);
        px(c, x + d * cos(t), cy + d * sin(t), i % 4 ? 0xe3471c : 0xffad3e);
    }
    glow(c, x, cy, r + 10, 0xff4932, 120);
    glow(c, x, cy, r - 4, 0xff9217, 202);
    disk(c, x, cy, r / 4 + sin(5 * a), GOLD);
    disk(c, x, cy, r / 6, WHITE);
    line(c, x - r / 2, cy, x + r / 2, cy, WHITE);
    line(c, x, cy - r / 3, x, cy + r / 3, WHITE);
}

static void station(Canvas *c, int y, int m, bool fusion, double a) {
    int x = c->w / 2, gap = fusion ? m / 5 : 0, pad = m * (fusion ? 3 : 5) + gap, left = x - pad - 7,
        width = 2 * pad + 15;
    // Stanchions, the exposed power line and the lip of the shelf.
    box(c, left, y, width, 11, INK);
    int bays = fusion ? 6 : 10;
    box(c, x - pad, y + 7, 2 * pad, 1, 0x316d84);
    for (int k = 0; k <= bays; k++) {
        int i = x - pad + 2 * pad * k / bays;
        casing(c, i - 5, y + 5, 11, m / 3, iron);
        if (k < bays) {
            line(c, i + 3, y + 11, i + 10, y + 4, STEEL);
            box(c, i + 11, y + 7, m / 3, 1, 0x73dedc);
        }
    }
    box(c, left, y, width, 4, STEEL);
    box(c, left, y, width, 1, EDGE);
    for (int i = left + 2; i < left + width - 9; i += 10) box(c, i, y + 1, 8, 1, 0x8094ac);
    for (int i = 0; i < (fusion ? 1 : 3); i++) array(c, x - gap - 5 * m / 2 - i * m, y, m, a);
    depot(c, x - gap - 3 * m / 2, y, m);
    if (fusion) {
        terminal(c, x + gap + 3 * m / 2, y, m / 2 - 2, a);
        stellar(c, x + gap + 5 * m / 2, y, m / 2 - 1, a);
    } else {
        for (int i = 0; i < 4; i++) array(c, x + 3 * m / 2 + i * m, y, m, a);
    }
    for (int side = -1; side <= 1; side += 2) {
        int u = x + side * (pad + 2);
        casing(c, u - 3, y - 10, 7, 16, iron);
        box(c, u - 1, y - 22, 3, 14, STEEL);
        box(c, u - 1, y - 22, 1, 13, EDGE);
        lamp(c, u, y - 23, RED, 163 + 90 * sin(a * 5 + .85));
        u = x + side * (m - 6);
        casing(c, u - 6, y - 7, 13, 19, iron);
        stripes(c, u - 5, y + 1, 2);
    }
}

// Barge sprite. The engines pivot on separate yokes so their nozzles
// project below the cargo bay. All coordinates here are in hull pixels.
enum { HULL_W = 160, HULL_H = 56 };

static void pod(Canvas *c, int x) {
    casing(c, x - 12, 30, 25, 22, iron);
    for (int j = 0; j < 3; j++) {
        box(c, x - 8 - j, 49 + 2 * j, 17 + 2 * j, 2, INK);
        box(c, x - 7 - j, 49 + 2 * j, 15 + 2 * j, 1, j == 2 ? ICE : STEEL);
    }
    casing(c, x - 14, 19, 29, 28, amber);
    casing(c, x - 12, 17, 25, 7, pearl);
    for (int j = -1; j <= 1; j++) {
        box(c, x + j * 4 - 1, 19, 3, 3, SHADE);
        box(c, x + j * 4 - 1, 19, 2, 1, EDGE);
    }
    disk(c, x, 34, 10, INK);
    disk(c, x, 34, 9, STEEL);
    ring(c, x, 34, 8, EDGE);
    disk(c, x, 34, 7, 0x0e2543);
    ring(c, x, 34, 5, 0x22c8c5);
    disk(c, x, 34, 3, 0x2c829e);
    disk(c, x, 33, 2, ICE);
    px(c, x - 1, 32, WHITE);
    for (int j = -1; j <= 1; j += 2) {
        box(c, x + 11 * j - 1, 29, 3, 9, amber.dark);
        box(c, x + 11 * j - 1, 29, 3, 4, WHITE);
    }
    box(c, x - 6, 46, 13, 1, 0x51cde2);
}

static void hull(Canvas *c) {
    // Stern fins, lateral engine and segmented load-bearing spine.
    for (int j = 0; j < 19; j++) {
        int u = 9 + j / 4;
        box(c, u, 6 + j, 10 + j, 1, j < 4 ? pearl.light : j < 12 ? GOLD : RED);
        px(c, u, 6 + j, WHITE);
        px(c, u + 8 + j, 6 + j, amber.top);
    }
    box(c, 12, 10, 5, 2, amber.dark);
    box(c, 11, 6, 8, 1, WHITE);
    casing(c, 13, 23, 126, 20, iron);
    casing(c, 3, 24, 17, 18, iron);
    for (int i = 5; i <= 17; i += 4) {
        box(c, i, 25, 2, 16, INK);
        box(c, i + 1, 26, 1, 11, i == 5 ? ICE : EDGE);
    }
    box(c, 3, 27, 2, 12, ICE);
    box(c, 3, 29, 1, 8, WHITE);
    casing(c, 40, 13, 76, 21, iron);
    for (int i = 0; i < 5; i++) {
        int u = 46 + 14 * i;
        Paint p = i == 2 ? amber : i & 1 ? pearl : aqua;
        casing(c, u, 10 + (i == 2 ? 0 : 2), 13, 23, p);
        box(c, u + 2, 18, 9, 12, p.dark);
        for (int j = 0; j < 3; j++) box(c, u + 3 + 3 * j, 18, 1, 10, p.mid);
        box(c, u + 3, 14, 6, 1, p.top);
    }
    casing(c, 39, 30, 81, 15, pearl);
    casing(c, 47, 33, 66, 10, amber);
    for (int i = 0; i < 2; i++) {
        int x = 49 + i * 45;
        box(c, x, 35, 16, 5, INK);
        for (int j = 0; j < 4; j++) box(c, x + 1 + j * 4, 36, 2, 2, j == 3 ? GOLD : ICE);
    }
    casing(c, 65, 26, 30, 19, amber);
    stripes(c, 70, 37, 3);
    box(c, 69, 29, 22, 4, amber.mid);
    box(c, 70, 29, 20, 2, WHITE);
    casing(c, 57, 43, 46, 8, iron);
    box(c, 62, 46, 36, 5, INK);
    for (int i = -1; i <= 1; i += 2) {
        casing(c, 76 + 15 * i, 42, 8, 10, pearl);
        box(c, 78 + 15 * i, 47, 4, 3, INK);
        box(c, 78 + 15 * i, 48, 4, 1, ICE);
    }
    // Raised sensor mast, sloping wheelhouse and wraparound glass.
    box(c, 102, 2, 1, 13, EDGE);
    box(c, 99, 6, 7, 1, WHITE);
    box(c, 106, 5, 1, 10, STEEL);
    box(c, 101, 1, 3, 2, RED);
    casing(c, 110, 6, 17, 8, iron);
    box(c, 114, 8, 11, 2, 0xbdf9ff);
    for (int j = 0; j < 33; j++) {
        int u = 131 + min_i(22, min_i(j * 3 / 2, (33 - j) * 2));
        Color col = !j ? WHITE : j < 15 ? pearl.light : j < 23 ? pearl.mid : pearl.dark;
        if (j >= 6 && j <= 14) col = INK;
        if (j >= 7 && j <= 12) col = j < 10 ? ICE : 0x1d96b6;
        box(c, 108, 10 + j, u - 107, 1, col);
        px(c, u, 10 + j, j < 16 ? WHITE : EDGE);
    }
    for (int i = 0; i < 3; i++) {
        int u = 116 + i * 8;
        line(c, u, 16, u + 3, 23, INK);
        line(c, u + 1, 16, u + 4, 23, INK);
        px(c, u + 3, 17, WHITE);
    }
    line(c, 132, 11, 140, 16, WHITE);
    casing(c, 143, 26, 14, 11, amber);
    box(c, 146, 29, 10, 3, INK);
    box(c, 152, 29, 4, 2, ICE);
    box(c, 140, 36, 7, 1, 0x52b9cf);
    pod(c, 29);
    pod(c, 131);
}

static void jet(Canvas *c, int x, int y, int side, double scale, double a) {
    int length = scale * (21 + 3 * sin(43 * a + side) + 2 * cos(27 * a));
    int w = 8 * scale;
    for (int j = 0; j < length; j++) {
        double p = (double)j / length;
        int d = w * (1 - p) * (.86 + .12 * cos(j * .85 - 37 * a));
        int u = x + j * side / 6;
        for (int i = -d; i <= d; i++) {
            Color col = abs(i) < d * .55 && p < .53 ? 0xeaffff : abs(i) < d * .82 ? 0x42fffc : 0x1f85ff;
            dot(c, u + i, y + j, col, 289 * (1 - p));
        }
    }
    glow(c, x, y, 3 * w, 0x37deff, 107);
    glow(c, x, y, w, ICE, 130);
    box(c, x - w, y, w * 2 + 1, 1, WHITE);
}

// The survey drone circles the shelf on the planet side of the carrier.
static void survey(Canvas *c, double a) {
    int x = c->w * (.254 + .014 * cos(a)), y = c->h * (.41 - .04 * cos(a)) + 2 * sin(a * 3);
    int r = c->w / 72;
    for (int k = -1; k <= 1; k += 2) {
        int u = x + k * r;
        casing(c, u - 2, y - 2, 5, 6, amber);
        box(c, u - 1, y + 4, 3, 1, ICE);
        box(c, u, y + 5, 1, 2 + sin(16 * a), ICE);
        glow(c, u, y + 5, 5, 0x1deaff, 94);
    }
    casing(c, x - r + 2, y - r / 2 - 2, 2 * r - 3, r + 5, pearl);
    box(c, x - r + 3, y - 2, 2 * r - 5, 4, INK);
    box(c, x - r + 4, y - 1, 2 * r - 7, 2, ICE);
    box(c, x, y - r / 2 - 5, 1, 4, EDGE);
    px(c, x, y - r / 2 - 5, RED);
}

static void barge(Canvas *c, int x, int y, double scale, double a) {
    static Color pixels[HULL_H][HULL_W];
    static bool ready;
    if (!ready) {
        Canvas local = {&pixels[0][0], HULL_W, HULL_H, {0, 0, HULL_W, HULL_H}};
        hull(&local);
        ready = true;
    }
    int w = round(HULL_W * scale), h = round(HULL_H * scale);
    for (int j = 0; j < h; j++) {
        int v = j * HULL_H / h;
        for (int i = 0; i < w; i++) {
            int u = i * HULL_W / w;
            Color col = pixels[v][u];
            if (!col && ((u > 0 && pixels[v][u - 1]) || (u < HULL_W - 1 && pixels[v][u + 1]) ||
                         (v > 0 && pixels[v - 1][u]) || (v < HULL_H - 1 && pixels[v + 1][u])))
                col = INK;
            if (col) px(c, x - w / 2 + i, y + j, col);
        }
    }
    for (int i = -1; i <= 1; i += 2) jet(c, x + i * round(51 * scale), y + round(53 * scale), i, scale, a);
    glow(c, x + 54 * scale, y + 19 * scale, 14 * scale, 0x21dbfd, 65);
    glow(c, x + 74 * scale, y + 29 * scale, 10 * scale, 0x82fafa, 91);
    glow(c, x - 76 * scale, y + 32 * scale, 14 * scale, 0x35faff, 84);
    lamp(c, x + 22 * scale, y + 2 * scale, RED, 132 + 98 * sin(6 * a));
}

static void cargo(Canvas *c, int x, int y, int w, int h) {
    casing(c, x - w, y, 2 * w + 1, h, amber);
    box(c, x - w + 3, y + 4, 2 * w - 5, h - 8, amber.dark);
    for (int i = -w + 5; i < w - 3; i += 4) {
        box(c, x + i, y + 4, 2, h - 9, amber.mid);
        box(c, x + i, y + 4, 1, h - 10, GOLD);
    }
    for (int i = -1; i <= 1; i += 2) {
        int u = x + i * (w - 4);
        casing(c, u - 2, y, 5, h, pearl);
        box(c, u - 1, y + h - 6, 3, 3, INK);
        box(c, u - 1, y + h - 5, 3, 1, ICE);
    }
    casing(c, x - 7, y + h / 2 - 6, 15, 13, iron);
    box(c, x - 5, y + h / 2 - 4, 11, 8, INK);
    box(c, x - 3, y + h / 2 - 2, 7, 4, 0x23bcd5);
    box(c, x - 2, y + h / 2 - 2, 5, 2, ICE);
    glow(c, x, y + h / 2, 10, ICE, 59);
}

// Once released, the pallet descends into the shelf. Clip it at the hatch
// sill while the two empty hooks rewind and take the next load.
static void delivery(Canvas *c, int y, int m, double t) {
    double tall = ease(.48, .84, (double)c->h / c->w);
    double a = TURN * t, scale = fmin(c->w * (.44 + .055 * tall) / HULL_W, c->h * .395 / HULL_H);
    double lower = ease(.03, .59, t), rewind = ease(.64, .884, t);
    int x = c->w / 2, base = c->h * (.076 + .045 * tall - .017 * cos(a)) + 1.3 * sin(3 * a);
    int winch = base + round(49 * scale), w = min_i(m - 11, round(19 * scale)), h = round(21 * scale);
    int bottom = y - 1, start = winch + 3;
    int hook = round(start + (bottom - h - start) * lower * (1 - rewind));
    int pallet = bottom + round((h + 6) * ease(.68, .93, t));
    int sway = round(2 * sin(a * 2) * (1 - ease(.28, .53, t)));
    int slot = min_i(m - 9, w + 6);
    box(c, x - slot, y - 1, slot * 2 + 1, 10, INK);
    box(c, x - slot, y + 7, slot * 2 + 1, 1, STEEL);
    for (int k = -1; k <= 1; k += 2) {
        int u = x + k * (m - 6);
        lamp(c, u, y - 6, lower == 1 && !rewind ? ICE : GOLD, 153 + 90 * sin(a * 6));
    }
    Rect clip_before = c->clip;
    clip(c, (Rect){x - slot, 0, slot * 2 + 1, y + 6});
    if (t < .64)
        cargo(c, x + sway, hook, w, h);
    else if (pallet - h < y + 6)
        cargo(c, x, pallet - h, w, h);
    if (t > .88) cargo(c, x, start - (int)round((h + 5) * (1 - ease(.88, 1, t))), w, h);
    int tray = round((pallet - bottom) * (1 - ease(.91, 1, t)));
    casing(c, x - slot + 1, bottom + tray, slot * 2 - 1, 6, iron);
    for (int k = -2; k <= 2; k++) box(c, x + k * 7 - 2, bottom + tray + 2, 4, 1, ICE);
    c->clip = clip_before;
    for (int k = -1; k <= 1; k += 2) {
        int p = x + k * round(15 * scale), q = x + sway + k * (w - 4);
        line(c, p - 1, winch, q - 1, hook, INK);
        line(c, p, winch, q, hook, EDGE);
        line(c, p + 1, winch, q + 1, hook, STEEL);
        casing(c, q - 3, hook - 4, 7, 6, aqua);
    }
    barge(c, x, base, scale, a);
    // Grains kicked outwards by the wash, and a shorter burst on contact.
    for (int i = 0; i < 70; i++) {
        uint32_t s = scramble(i + 17);
        int side = i % 2 ? 1 : -1;
        double age = i < 34 ? fmod(6 * t + unit(s), 1) : (t - .58) * 5 - .21 * unit(s);
        if (age < 0 || age > 1) continue;
        int u = x + side * (w + age * (s % 51 + 14));
        int v = y - 1 - age * (1 - age) * (16 + (s >> 25) / 3);
        dot(c, u, v, i % 4 ? 0xffcf83 : WHITE, 165 * (1 - age));
    }
}

// Both the wide order form and the taller receipt fit at native resolution.
// The cycle starts partway through the drop, with the tethers visible.
enum { MAX_W = 576, MAX_H = 432, FPS = 60, PERIOD = 8, LOOP = PERIOD * FPS, HERO = LOOP * 35 / 100 };

void draw_drop(Canvas *c, Rect r, int site, bool fusion, double time, bool reduced) {
    if (!c || !c->pixels || r.w <= 0 || r.h <= 0) return;
    Rect old = c->clip;
    int left = max_i(old.x, r.x), top = max_i(old.y, r.y);
    int right = min_i(old.x + old.w, r.x + r.w), bottom = min_i(old.y + old.h, r.y + r.h);
    if (left >= right || top >= bottom) return;

    static Color background[MAX_W * MAX_H], frame[MAX_W * MAX_H];
    static int prev_w, prev_h, prev_site, prev_tick;
    static bool prev_fusion;
    int w = bound(r.w, 360, MAX_W), h = bound(r.h, 132, MAX_H);
    int y = h * 81 / 100, m = fusion ? min_i(w / 8, h / 3) : w * 17 / 200;
    site = bound(site, 0, BELT_COUNT - 1);
    Canvas local = {background, w, h, {0, 0, w, h}};
    // Cache the scenery independently so changing the power source only
    // redraws the foreground. The frozen preview reuses the entire frame.
    if (prev_w != w || prev_h != h || prev_site != site) {
        space(&local, site);
        terrain(&local, site, y);
        prev_w = w;
        prev_h = h;
        prev_site = site;
        prev_tick = -1;
    }
    int tick = reduced ? HERO : mod(HERO + lround(fmod(time, PERIOD) * FPS), LOOP);
    if (tick != prev_tick || fusion != prev_fusion) {
        memcpy(frame, background, sizeof(Color) * w * h);
        local.pixels = frame;
        double t = (double)tick / LOOP, a = TURN * t;
        station(&local, y, m, fusion, a);
        survey(&local, a);
        delivery(&local, y, m, t);
        prev_fusion = fusion;
        prev_tick = tick;
    }
    for (int j = top; j < bottom; j++) {
        Color *row = c->pixels + j * c->w;
        Color *src = frame + ((j - r.y) * h / r.h) * w;
        if (w == r.w)
            memcpy(row + left, src + (left - r.x), sizeof(Color) * (right - left));
        else
            for (int i = left; i < right; i++) row[i] = src[(i - r.x) * w / r.w];
    }
}
