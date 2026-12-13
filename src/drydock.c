#include "drydock.h"

#define TURN 6.283185307179586

static double ease(double a, double b, double x) {
    double u = clamp((x - a) / (b - a), 0, 1);
    return u * u * (3 - 2 * u);
}

static double noise(double x, double y, uint32_t seed) {
    int i = (int)floor(x), j = (int)floor(y);
    double u = ease(0, 1, x - i), v = ease(0, 1, y - j);
    return (1 - v) * ((1 - u) * unit(hash2(i, j, seed)) + u * unit(hash2(i + 1, j, seed))) +
           v * ((1 - u) * unit(hash2(i, j + 1, seed)) + u * unit(hash2(i + 1, j + 1, seed)));
}

// Cache the distant scenery at a fixed resolution. Only the moving layers
// need to be painted every frame.
enum { SKY_W = 288, SKY_H = 176 };
static void sky_plate(Color sky[SKY_H][SKY_W], uint32_t seed, double aspect) {
    static const Color hues[][3] = {{0x54317a, 0xc45180, 0xffbb87},
                                    {0x204f84, 0x39919a, 0xb9f7cf},
                                    {0x59377e, 0x8055c4, 0xffb6dd},
                                    {0x3d4089, 0x737acc, 0xabcaff},
                                    {0x633659, 0xca6848, 0xffda81}};
    const Color *p = hues[seed % COUNT(hues)];
    int cx = 246 + (int)(scramble(seed) % 9), cy = 25, radius = 13 + (int)(scramble(seed + 3) % 7);
    for (int y = 0; y < SKY_H; y++)
        for (int x = 0; x < SKY_W; x++) {
            double a = x / 54., b = y / 42.;
            double warp = noise(a, b, seed) - .5, k = 0;
            for (int q = 1; q <= 16; q *= 2)
                k += (noise((a + warp) * q, (b + warp) * q, seed + 15) - .5) / sqrt(q);
            double d = b + .46 * a - 2.8 + warp * 1.9 + k * .5;
            double light = 1 / (1 + d * d * 3);
            Color col = mix(0x030819, 0x182857, 52 + 38 * k + light * 137);
            col = mix(col, p[0], light * (115 + 130 * k));
            col = mix(col, p[1], light * light * (64 + 145 * k) - 30);
            double u = (x - cx) * aspect / radius, v = (double)(y - cy) / radius;
            double r = sqrt(u * u + v * v);
            col = mix(col, p[1], 84 * ease(2.3, .8, r));
            if (r <= 1) {
                double z = sqrt(1 - r * r), sun = -u * .72 - v * .78 - z * .26;
                double band = 3 * (v - u * .36) + .42 * z + .18 * noise(u * 6, v * 5, seed);
                double h = noise(0, band * 3, seed) * .52 + noise(0, band * 18, seed + 76) * .48;
                Color lit = mix(p[1], p[2], 70 + 170 * h);
                Color dark = mix(0x0d1133, p[0], h * 115);
                col = mix(dark, lit, 230 * ease(-.35, .84, sun));
                col = mix(col, p[2], ease(.83, 1, r) * (72 + 108 * sun));
                if (r > .95 && sun > 0) col = mix(col, 0xfff6cf, 223 * sun);
            }
            double ring = sqrt(.88 * pow(u - v * .36, 2) + 15 * pow(v + u * .36, 2));
            if ((r > 1 || v + u * .36 > 0) && ring > 1.38 && ring < 1.97 && seed % 3 != 1) {
                int opacity = ring < 1.48 ? 65 : ring < 1.76 ? 165 : ring < 1.83 ? 18 : ring < 1.91 ? 132 : 60;
                col = mix(col, p[2], opacity * (.6 + .5 * noise(0, ring * 40, seed)));
            }
            sky[y][x] = col;
        }
}

static void backdrop(Canvas *c, Rect r, uint32_t serial, double t, double speed, double streak) {
    static Color sky[SKY_H][SKY_W];
    static uint32_t last;
    static double last_aspect;
    double aspect = (double)r.w / r.h * SKY_H / SKY_W;
    if (serial != last || aspect != last_aspect) {
        sky_plate(sky, serial, aspect);
        last = serial;
        last_aspect = aspect;
    }
    Rect crop = c->clip;
    for (int y = crop.y; y < crop.y + crop.h; y++) {
        Color *row = sky[(y - r.y) * SKY_H / r.h], *p = c->pixels + y * c->w;
        for (int x = crop.x; x < crop.x + crop.w; x++) p[x] = row[(x - r.x) * SKY_W / r.w];
    }
    for (int i = 1; i <= 570; i++) {
        uint32_t s = scramble(i + serial * 709u);
        double f = unit(s), g = unit(scramble(s));
        if (f > .75 && g < .28 && hypot((f - .87) * 1.64 * aspect, g - .14) < .12) continue;
        int x = r.x + mod((int)(f * r.w - speed * (90 + i % 127)), r.w), y = r.y + (int)(g * r.h);
        Color col = (s & 4) ? 0xbdefff : 0xffddb6;
        int alpha = 34 + (s >> 25) + 20 * sin(t * 1.4 + i);
        int length = (int)(streak * (4 + i % 57));
        for (int j = 1; j <= length; j++) dot(c, x - j, y + j / 9, col, alpha * (length - j) / length);
        if (i % 31 == 0) {
            glow(c, x, y, 9, col, 45);
            for (int j = -3; j <= 3; j++) {
                dot(c, x + j, y, col, 190 / (1 + abs(j) * 2));
                dot(c, x, y + j, col, 190 / (1 + abs(j)));
            }
            alpha = 250;
        }
        dot(c, x, y, col, alpha);
    }
}

// Ship coordinates are in sprite pixels. The common axis is y=58.
enum {
    W = 192,
    H = 116,
    INK = 0x080f25,
    SHADOW = 0x1c2744,
    STEEL = 0x435675,
    EDGE = 0x839eb2,
    WHITE = 0xfff8db,
    ICE = 0x79fcff,
    GOLD = 0xffbe48
};
typedef struct {
    Color top, lit, side, shade;
} Paint;
static const Paint pearl = {0xfff7db, 0xc4d5db, 0x7186a5, 0x374366},
                   rust = {0xffd28b, 0xf5823f, 0xb54435, 0x653246},
                   ochre = {0xffec9f, 0xffb53f, 0xc3652d, 0x633545},
                   marine = {0x88fff7, 0x36b5be, 0x266289, 0x213960},
                   iron = {0xa0b4c6, 0x546783, 0x303a56, 0x131d36};

typedef struct {
    int x, y;
} Vertex;
// Solid convex facets.
static void facet(Canvas *c, Color col, const Vertex *v, int n) {
    int first = H, last = 0;
    for (int i = 0; i < n; i++) {
        first = min_i(first, v[i].y);
        last = max_i(last, v[i].y);
    }
    for (int y = first; y <= last; y++) {
        int lo = W, hi = -1;
        for (int i = 0; i < n; i++) {
            Vertex a = v[i], b = v[(i + 1) % n];
            if (y < min_i(a.y, b.y) || y > max_i(a.y, b.y)) continue;
            int x = a.x;
            if (b.y != a.y)
                x += (b.x - a.x) * (y - a.y) / (b.y - a.y);
            else {
                lo = min_i(lo, b.x);
                hi = max_i(hi, b.x);
            }
            lo = min_i(lo, x);
            hi = max_i(hi, x);
        }
        if (lo <= hi) box(c, lo, y, hi - lo + 1, 1, col);
    }
}
#define FACE(col, ...) facet(c, col, (Vertex[]){__VA_ARGS__}, COUNT(((Vertex[]){__VA_ARGS__})))

static void panel(Canvas *c, int x, int y, int w, int h, Paint p) {
    int bevel = min_i(4, min_i(h / 3, w / 4));
    for (int i = 0; i < h; i++) {
        int cut = max_i(0, bevel - min_i(i, h - i - 1));
        Color a = i == 0 ? p.top : i < h * 4 / 10 ? p.lit : i < h * 7 / 10 ? p.side : p.shade;
        box(c, x + cut, y + i, w - 2 * cut, 1, a);
        px(c, x + cut, y + i, i < h / 2 ? p.top : p.side);
        px(c, x + w - 1 - cut, y + i, i < h / 2 ? p.side : p.shade);
    }
    box(c, x + bevel, y + h - 1, w - 2 * bevel, 1, INK);
    if (w > 10 && h > 7) box(c, x + w / 4, y + h - 2, w / 3, 1, mix(p.side, ICE, 60));
}

static void truss(Canvas *c, int x, int y, int w, int h) {
    for (int i = 0; i < w - h; i += h) {
        line(c, x + i, y, x + i + h, y + h, STEEL);
        line(c, x + i + h, y, x + i, y + h, EDGE);
    }
    for (int i = 0; i <= h; i += h) {
        box(c, x, y + i, w, 3, INK);
        box(c, x, y + i, w, 1, EDGE);
    }
}

static void lamps(Canvas *c, int x, int y, int n, Color col) {
    box(c, x - 1, y - 1, n * 3, 3, INK);
    for (int i = 0; i < n; i++)
        if (i % 5 != 3) box(c, x + i * 3, y, 2, 1, col);
}

static void drive(Canvas *c, int x, int y, int w, int h, Paint p, Color beam) {
    int a = y - h / 2;
    panel(c, x + 3, a + 1, w - 3, h - 2, iron);
    for (int i = x + 4; i < x + w / 2; i += 3) {
        box(c, i, a + 2, 1, h - 5, INK);
        px(c, i + 1, a + 2, WHITE);
    }
    panel(c, x + w / 3, a, w - w / 3, h, p);
    box(c, x + w / 3 + 4, a + 1, 2, h - 3, SHADOW);
    box(c, x + w / 3 + 7, a + 1, 1, h - 3, SHADOW);
    box(c, x + w - 7, a + h / 2, 5, 2, INK);
    box(c, x + w - 6, a + h / 2, 2, 1, GOLD);
    for (int i = 0; i < 3; i++) line(c, x + w - 10 - i * 3, a + 2, x + w - 12 - i * 3, a + 4, p.side);
    box(c, x, a + 2, 4, h - 4, INK);
    box(c, x + 1, a + 2, 2, h - 4, beam);
    box(c, x, a + 4, 2, h - 8, WHITE);
    box(c, x + 4, a + 1, 1, h - 2, STEEL);
    box(c, x + 8, a + 2, 1, h - 5, beam);
}

static void bridge(Canvas *c, int x, int y, Paint p) {
    // Elevated command deck and wraparound glass.
    box(c, x + 6, y - 12, 1, 14, EDGE);
    box(c, x + 4, y - 8, 1, 9, STEEL);
    box(c, x + 6, y - 13, 1, 2, 0xff714b);
    box(c, x + 5, y - 6, 5, 1, WHITE);
    box(c, x + 12, y - 4, 3, 6, STEEL);
    panel(c, x + 3, y - 3, 13, 5, iron);
    panel(c, x, y, 28, 13, p);
    box(c, x + 1, y + 4, 27, 6, INK);
    for (int i = 0; i < 6; i++) {
        box(c, x + 4 + i * 4, y + 5, 3, 4, 0x13759b);
        box(c, x + 4 + i * 4, y + 5, 3, 2, ICE);
        px(c, x + 4 + i * 4, y + 5, WHITE);
    }
    box(c, x + 4, y + 1, 19, 1, WHITE);
    box(c, x + 21, y + 10, 9, 2, p.lit);
}

static void freighter(Canvas *c) {
    truss(c, 31, 40, 119, 14);
    panel(c, 32, 48, 122, 26, iron);
    panel(c, 22, 33, 24, 54, rust);
    for (int i = 0; i < 3; i++) drive(c, i == 1 ? 5 : 10, 39 + i * 20, 35, 17, pearl, ICE);
    for (int y = 0; y < 2; y++)
        for (int i = 0; i < 4; i++) {
            int x = 49 + i * 22, a = 33 + 26 * y + ((i == 0 || i == 3) ? 4 : 0);
            Paint p = (i + y * 2) % 3 == 0 ? marine : (i == 1 && y == 0) ? ochre : rust;
            panel(c, x - 1, a - 1, 23, 27, iron);
            panel(c, x, a, 20, 24, p);
            box(c, x + 1, a + 5, 18, 16, p.side);
            for (int k = 3; k < 19; k += 3) {
                box(c, x + k, a + 5, 2, 15, p.shade);
                box(c, x + k, a + 5, 1, 13, p.lit);
            }
            box(c, x + 3, a + 2, 12, 1, p.top);
            box(c, x + 3, a + 16, 5, 3, SHADOW);
            box(c, x + 3, a + 16, 4, 1, WHITE);
            for (int k = 1; k < 20; k += 16) box(c, x + k, a + 21, 2, 2, p.lit);
        }
    panel(c, 38, 53, 111, 12, iron);
    for (int i = 0; i < 5; i++) {
        int x = 41 + 22 * i;
        panel(c, x, 51, 10, 16, pearl);
        box(c, x + 3, 55, 4, 8, SHADOW);
        box(c, x + 4, 56, 2, 4, GOLD);
        lamps(c, x + 11, 58, 3, ICE);
    }
    panel(c, 136, 34, 20, 43, iron);
    bridge(c, 133, 25, pearl);
    FACE(pearl.lit, {134, 40}, {162, 40}, {181, 53}, {181, 65}, {166, 78}, {144, 78}, {134, 67});
    FACE(pearl.side, {135, 53}, {181, 53}, {181, 65}, {166, 78}, {144, 78}, {135, 67});
    FACE(pearl.shade, {135, 63}, {181, 63}, {166, 78}, {144, 78}, {135, 67});
    line(c, 136, 40, 162, 40, WHITE);
    line(c, 162, 40, 181, 53, WHITE);
    panel(c, 136, 44, 12, 32, rust);
    panel(c, 149, 48, 9, 26, pearl);
    lamps(c, 160, 51, 5, ICE);
    lamps(c, 160, 55, 4, GOLD);
    box(c, 161, 62, 14, 1, SHADOW);
    box(c, 151, 43, 11, 1, pearl.side);
    box(c, 164, 64, 6, 2, STEEL);
    for (int i = 0; i < 3; i++) line(c, 145 + 3 * i, 73, 148 + 3 * i, 70, INK);
    line(c, 152, 76, 166, 76, 0x62cbea);
    panel(c, 177, 55, 8, 12, rust);
    panel(c, 145, 75, 19, 7, iron);
    box(c, 153, 81, 2, 9, STEEL);
    px(c, 153, 90, GOLD);
    panel(c, 21, 54, 19, 11, rust);
    lamps(c, 25, 59, 4, WHITE);
}

static void prospector(Canvas *c) {
    // Long split booms with fluted excavation heads.
    for (int j = 0; j < 2; j++) {
        int y = 35 + 46 * j;
        panel(c, 23, y - 7, 61, 15, iron);
        truss(c, 60, y - 3, 76, 6);
        panel(c, 109, y - 6, 39, 13, ochre);
        panel(c, 119, y - 4, 23, 9, iron);
        lamps(c, 124, y, 5, GOLD);
        for (int i = 0; i < 9; i++) {
            int h = 10 - i;
            panel(c, 146 + i * 4, y - h, 6, h * 2, i % 3 == 0 ? ochre : pearl);
        }
        box(c, 181, y - 1, 6, 2, WHITE);
        line(c, 62, y, 96, 58, EDGE);
        line(c, 62, y + 1, 96, 59, STEEL);
        drive(c, 7, y, 57, 17, ochre, ICE);
    }
    panel(c, 24, 39, 26, 39, iron);
    drive(c, 13, 58, 39, 19, pearl, ICE);
    panel(c, 47, 46, 78, 25, iron);
    truss(c, 89, 51, 59, 13);
    for (int i = 0; i < 4; i++) {
        panel(c, 45 + i * 11, 42, 10, 33, i == 3 ? ochre : pearl);
        box(c, 46 + i * 11, 50, 8, 3, SHADOW);
    }
    panel(c, 37, 54, 59, 12, ochre);
    for (int i = 0; i < 6; i++) {
        int x = 49 + 6 * i;
        for (int k = 0; k < 3; k++) line(c, x + k, 56, x + k - 3, 62, SHADOW);
    }
    panel(c, 91, 42, 37, 32, ochre);
    panel(c, 112, 46, 27, 24, iron);
    panel(c, 130, 51, 25, 14, pearl);
    lamps(c, 133, 57, 6, ICE);
    disk(c, 105, 57, 11, INK);
    disk(c, 105, 57, 9, STEEL);
    ring(c, 105, 57, 8, WHITE);
    disk(c, 105, 57, 6, 0x206188);
    disk(c, 105, 57, 4, ICE);
    disk(c, 104, 56, 2, WHITE);
    for (int i = 0; i < 4; i++) lamps(c, 47 + i * 11, 46, 2, WHITE);
    box(c, 78, 21, 3, 24, STEEL);
    box(c, 78, 19, 1, 23, WHITE);
    truss(c, 72, 25, 15, 9);
    // Dish aimed above the forward boom.
    FACE(iron.lit, {69, 9}, {91, 23}, {83, 26}, {73, 24}, {69, 19});
    line(c, 70, 15, 79, 22, EDGE);
    line(c, 71, 18, 74, 21, WHITE);
    line(c, 69, 9, 91, 23, ICE);
    line(c, 79, 16, 87, 6, EDGE);
    disk(c, 87, 6, 1, GOLD);
    panel(c, 45, 18, 22, 10, pearl);
    lamps(c, 49, 23, 5, ICE);
    panel(c, 33, 89, 24, 6, iron);
    box(c, 39, 95, 2, 10, EDGE);
    px(c, 39, 105, 0xff8a44);
}

static void sailship(Canvas *c, double time) {
    // Seamed, iridescent solar membranes stretched over four spars.
    for (int sign = -1; sign <= 1; sign += 2)
        for (int side = 0; side < 2; side++) {
            int base = side ? 127 : 81, span = side ? 36 : 52, lift = side ? 43 : 55;
            int tip = base - span + 8;
            line(c, tip, 58 + sign * lift, base + 38, 58, 0xe1acff);
            for (int j = lift; j >= 0; j--) {
                double t = (double)j / lift;
                int a = base - span * t - 31 * (1 - t) + 8 * t * t - 10 * sin(t * 3.1);
                int b = base + 16 - (span + 8) * t + 8 * sin(t * 3.1);
                int y = 58 + sign * j;
                for (int x = a; x <= b; x++) {
                    double u = (double)(x - a) / max_i(1, b - a);
                    double f = .5 + .5 * cos(4 * t + u * 3 + side + time * .6);
                    Color p = mix(0x4130a1, 0xca57ca, 175 * f);
                    p = mix(p, 0x48ecea, 215 * pow(1 - f, 3) + 165 * t * t);
                    p = mix(p, 0xfffac4, (int)(120 * fabs(2 * u - 1) * t));
                    if ((x - a) * 6 % max_i(1, b - a) < 5 || j % 9 == 0) p = mix(p, 0xfff7fa, 80);
                    if (j % 9 == 1) p = mix(p, SHADOW, 51);
                    px(c, x, y, p);
                }
                px(c, a, y, WHITE);
                px(c, a - 1, y, 0x888cf8);
                px(c, b, y, ICE);
            }
            disk(c, tip, 58 + sign * lift, 1, WHITE);
        }
    for (int j = 0; j < 2; j++) {
        int y = 38 + 40 * j;
        panel(c, 34, y - 4, 26, 9, pearl);
        drive(c, 18, y, 28, 11, marine, ICE);
        lamps(c, 46, y, 3, ICE);
        line(c, 28, y, 65, 58, GOLD);
    }
    drive(c, 6, 58, 55, 15, pearl, ICE);
    FACE(0xd1c9f1, {31, 58}, {67, 45}, {119, 47}, {173, 58}, {119, 68}, {67, 71});
    FACE(0x6d6396, {31, 58}, {173, 58}, {119, 68}, {67, 71});
    FACE(0x332b5b, {34, 59}, {72, 50}, {140, 53}, {173, 58}, {127, 62}, {82, 67});
    line(c, 67, 45, 119, 47, WHITE);
    line(c, 119, 47, 173, 58, WHITE);
    line(c, 67, 71, 119, 68, 0xef89bd);
    panel(c, 52, 52, 65, 12, pearl);
    lamps(c, 58, 58, 18, ICE);
    for (int i = 0; i < 3; i++) {
        int x = 72 + 18 * i;
        FACE(0xb16fa7, {x - 8, 48}, {x + 3, 48}, {x + 13, 58}, {x + 3, 68}, {x - 8, 68}, {x, 58});
        FACE(0x68467f, {x, 58}, {x + 13, 58}, {x + 3, 68}, {x - 8, 68});
        line(c, x - 1, 49, x + 6, 57, 0xffdfab);
        line(c, x + 6, 57, x - 2, 66, 0xe7a695);
        line(c, x - 7, 48, x + 1, 58, WHITE);
        line(c, x - 7, 68, x + 1, 58, GOLD);
    }
    FACE(0x157598, {113, 55}, {122, 49}, {137, 49}, {149, 55});
    line(c, 122, 49, 137, 49, ICE);
    line(c, 122, 50, 133, 50, WHITE);
    box(c, 120, 57, 69, 2, GOLD);
    box(c, 118, 57, 69, 1, WHITE);
    disk(c, 174, 57, 2, ICE);
    px(c, 174, 57, WHITE);
}

static void forge(Canvas *c, double time) {
    const int x = 96, y = 58;
    for (int side = -1; side <= 1; side += 2) {
        int a = y + side * 26;
        panel(c, 35, a - 8, 117, 17, iron);
        drive(c, 9, a, 50, 19, rust, GOLD);
        FACE(iron.lit, {132, a - 9}, {148, a - 9}, {171, a}, {148, a + 9}, {132, a + 9});
        panel(c, 137, a - 7, 14, 15, rust);
        lamps(c, 139, a, 3, GOLD);
        for (int i = 0; i < 4; i++) {
            int b = 27 + i * 10;
            int h = 12 + 3 * i;
            FACE(iron.side, {b, a}, {b + 7, a}, {b + 15, a + side * h}, {b + 9, a + side * h});
            line(c, b, a, b + 9, a + side * h, rust.lit);
        }
    }
    panel(c, 19, 42, 150, 32, iron);
    drive(c, 3, 58, 39, 22, pearl, GOLD);
    panel(c, 138, 39, 27, 38, pearl);
    panel(c, 158, 45, 18, 26, iron);
    lamps(c, 162, 50, 4, ICE);
    panel(c, 171, 54, 15, 10, rust);
    for (int i = 0; i < 3; i++) panel(c, 32 + i * 8, 40, 7, 36, ochre);

    disk(c, x, y, 44, INK);
    disk(c, x, y, 42, iron.side);
    ring(c, x, y, 41, EDGE);
    disk(c, x, y, 32, 0x34172a);
    ring(c, x, y, 32, 0xff722c);
    for (int i = 0; i < 16; i++) {
        double a = i * TURN / 16;
        double ca = cos(a), sa = sin(a);
        int cx = x + round(ca * 38), cy = y + round(sa * 38);
        for (int u = cx - 11; u <= cx + 11; u++)
            for (int v = cy - 11; v <= cy + 11; v++) {
                int d = (int)round((v - y) * ca - (u - x) * sa), r = (int)round((u - x) * ca + (v - y) * sa);
                if (abs(d) > 5 || r < 29 || r > 46) continue;
                Paint p = i % 4 == 0 ? pearl : i % 2 ? iron : rust;
                Color col = r < 31 ? GOLD : r < 34 ? INK : r > 43 ? p.shade : r > 40 ? p.side : p.lit;
                if (d == -5 || r == 34) col = p.top;
                if (abs(d) < 3 && r >= 37 && r < 42) col = SHADOW;
                if (abs(d) < 2 && r == 38) col = ICE;
                px(c, u, v, col);
            }
    }
    // The captive star and its orbiting filaments.
    for (int r = 26; r >= 0; r--) {
        Color col = mix(0xfff3ac, 0xf44617, r * 10);
        if (r > 18) col = mix(col, 0x761d33, (r - 18) * 29);
        disk(c, x, y, r, col);
    }
    for (int i = 0; i < 190; i++) {
        double a = i * TURN / 190;
        int r = 16 + 3 * sin(5 * a + time * 3) + 2 * sin(9 * a - time * 2);
        px(c, x + (int)(r * cos(a)), y + (int)(r * sin(a)), 0xffcf57);
        r = 22 + 2 * sin(4 * a - time * 2);
        if (i % 38 < 28) px(c, x + (int)(r * cos(a)), y + (int)(r * sin(a)), 0xff932f);
    }
    disk(c, x, y, 10 + sin(3 * time), 0xffdc66);
    disk(c, x, y, 7, WHITE);
}

typedef struct {
    Canvas *c;
    double x, y, scale, slope;
} View;

static int screen_x(View v, int x) { return (int)(v.x + (x - W / 2) * v.scale); }
static int screen_y(View v, int x, int y) { return (int)(v.y + (y - H / 2 - (x - W / 2) * v.slope) * v.scale); }

static void exhaust(View v, int type, double t, double burn) {
    static const int nozzle[][3] = {{10, 5, 10}, {7, 13, 7}, {18, 6, 18}, {9, 3, 9}};
    static const int distance[] = {20, 23, 20, 26};
    Color tint = type == 3 ? 0xff7137 : 0x31cffa;
    Canvas *c = v.c;
    for (int i = 0; i < 3; i++) {
        int u = nozzle[type][i], a = screen_x(v, u), b = screen_y(v, u, 58 + (i - 1) * distance[type]);
        int len = 1 + v.scale * (9 + burn * 86 + 4 * sin(19 * t + i));
        int thick = max_i(2, v.scale * (4 + 3 * burn));
        for (int dx = 1; dx < len; dx++) {
            double k = 1 - (double)dx / len;
            int y = b + dx * v.slope;
            int h = thick * sqrt(k) * (1 + .09 * cos(dx * .4 + t * 33));
            for (int dy = -h; dy <= h; dy++) {
                Color col = abs(dy) < h * .43 && dx < len * .61 ? 0xfbffea : tint;
                dot(c, a - dx, y + dy, col, k * (220 + 150 * burn));
            }
        }
        glow(c, a, b, thick * 3, tint, 130);
        glow(c, a, b, thick * 6, tint, 40 + 55 * burn);
    }
}

static void vessel(View v, int type, int hull, double t, double progress, double burn) {
    Color pixels[H][W] = {{0}};
    Canvas ship = {&pixels[0][0], W, H, {0, 0, W, H}};
    switch (type) {
    case 0:
        freighter(&ship);
        break;
    case 1:
        prospector(&ship);
        break;
    case 2:
        sailship(&ship, t);
        break;
    case 3:
        forge(&ship, t);
        break;
    }
    for (int i = 0; i < hull; i++) {
        if (type == 3) {
            double a = i * TURN / 8;
            disk(&ship, 96 + round(37 * cos(a)), 58 + round(37 * sin(a)), 1, WHITE);
        } else {
            const int row[] = {62, 64, 60};
            box(&ship, 63 + 3 * i, row[type], 2, 1, GOLD);
        }
    }
    Canvas *c = v.c;
    if (progress >= 1) exhaust(v, type, t, burn);
    // Reveal one frame at a time. The unbuilt section retains its silhouette
    // and the outlines of the armor plates as a cyan projection.
    int scan = (int)(fmod(t, H) * 25);
    for (int x = 0; x < W; x++) {
        int x0 = screen_x(v, x), x1 = screen_x(v, x + 1);
        if (x1 <= x0) continue;
        for (int y = 0; y < H; y++) {
            int y0 = screen_y(v, x, y), y1 = screen_y(v, x, y + 1);
            if (y1 <= y0) continue;
            Color col = pixels[y][x];
            bool l = x && pixels[y][x - 1], r = x + 1 < W && pixels[y][x + 1];
            bool a = y && pixels[y - 1][x], b = y + 1 < H && pixels[y + 1][x];
            if (!col) {
                if (!(l || r || a || b)) continue;
                col = INK;
            }
            int frontier = progress * (W + 7) - abs(y - H / 2) / 8;
            if (x >= frontier && progress < 1) {
                int value = ((col >> 16) + (col >> 8 & 255) + (col & 255)) / 3;
                Color ghost = mix(0x081830, 0x45cee4, value * 3 / 5);
                ghost = mix(ghost, col, 49);
                if (!(l && r && a && b) && col != INK) ghost = 0x89effa;
                if (y % 3 == 0) ghost = mix(ghost, 0x091936, 67);
                if (mod(y - scan, H) < 3) ghost = mix(ghost, ICE, 48);
                shade(c, x0, y0, x1 - x0, y1 - y0, ghost, 207);
            } else {
                if (col != INK && !a) col = mix(col, WHITE, 95);
                if (col != INK && !b) col = mix(col, type == 3 ? 0xff934b : 0x56bdec, 90);
                if (x == frontier - 1 && progress < 1) col = 0xefffff;
                box(c, x0, y0, x1 - x0, y1 - y0, col);
            }
        }
    }
    if (type == 3 && progress > .5) glow(c, v.x, v.y, v.scale * 31, 0xffb444, 70 + 15 * sin(t * 3));
    if (progress == 1 && type != 3) {
        int u = type == 0 ? 151 : type == 1 ? 105 : 134;
        int a = type == 0 ? 31 : type == 1 ? 57 : 50;
        glow(c, screen_x(v, u), screen_y(v, u, a), v.scale * 15, ICE, 63 + 25 * sin(t * 3));
    }
}

// The near work platform and both rails move independently of the ship.
static void gantry(Canvas *c, Rect r, int drop, double t) {
    int x = r.x - drop, y = r.y + r.h - 24 + drop;
    int w = r.w * 3 / 4;
    for (int i = 0; i < 2; i++) {
        int u = r.x + r.w * (i ? 68 : 32) / 100, b = y - r.h / 4 + drop * 2;
        if (b > y - 16) continue;
        box(c, u - 9, b, 19, y - b, INK);
        for (int j = b; j < y - 11; j += 10) {
            line(c, u - 5, j, u + 5, j + 10, STEEL);
            line(c, u + 5, j, u - 5, j + 10, EDGE);
        }
        for (int side = -1; side <= 1; side += 2) {
            box(c, u + side * 8 - 2, b, 4, y - b, STEEL);
            box(c, u + side * 8, b, 1, y - b, EDGE);
        }
        panel(c, u - 15, b - 3, 31, 12, iron);
        lamps(c, u - 12, b + 2, 8, ICE);
        panel(c, u - 18, y - 13, 37, 15, iron);
        for (int j = -15; j < 11; j += 5) line(c, u + j, y - 5, u + j + 4, y - 9, GOLD);
        glow(c, u, b + 1, 19, ICE, 63);
    }
    truss(c, x, y + 6, w, 15);
    box(c, x, y, w, 7, SHADOW);
    box(c, x, y, w, 1, EDGE);
    for (int i = 0; i < w - 30; i += 33) {
        box(c, x + i, y + 2, 31, 3, STEEL);
        box(c, x + i + 2, y + 2, 18, 1, 0x98ddf5);
    }
    for (int i = 0; i < 3; i++) {
        int a = x + i * w / 3;
        panel(c, a, y - 4, 43, 17, iron);
        lamps(c, a + 3, y + 3, 9, GOLD);
        box(c, a + 37, y - 9, 2, 6, STEEL);
        disk(c, a + 37, y - 10, 1, 0xff6543);
        glow(c, a + 37, y - 10, 8, 0xff7235, 120 + 70 * sin(t * 3 + i));
    }
    x = r.x - drop;
    y = r.y - drop;
    truss(c, x, y + 2, r.w * 2 / 5, 13);
    box(c, x, y + 15, r.w * 2 / 5, 4, SHADOW);
    box(c, x, y + 18, r.w * 2 / 5, 1, EDGE);
    panel(c, x + 16, y + 8, 68, 17, iron);
    box(c, x + 28, y + 22, 42, 2, ICE);
    glow(c, x + 49, y + 24, 28, 0x82dcff, 41);
    for (int i = 0; i < 3; i++) {
        int a = x + 21 + i * 13;
        line(c, a, y + 25, a, y + 56 - i * 10, STEEL);
        panel(c, a - 3, y + 52 - i * 10, 7, 8, iron);
    }
    panel(c, x + 4, y - 4, 13, 68, iron);
    lamps(c, x + 5, y + 56, 3, GOLD);
}

static void welder(View v, int x, int y, double t) {
    Canvas *c = v.c;
    int a = x - 13 + 8 * cos(t * 1.8), b = y + 25 + 6 * sin(t * 2);
    line(c, x, y, a, b, 0x71f7ff);
    glow(c, x, y, 17, 0x13edff, 142);
    for (int i = 0; i < 14; i++) {
        double age = fmod(t * 2 + i * .139, 1);
        int dx = 16 * cos(i * 2.7) * age, dy = 21 * sin(i) * age;
        dot(c, x + dx, y + dy, i & 1 ? 0xffb32b : WHITE, 255 * (1 - age));
    }
    disk(c, x, y, 2, WHITE);
    panel(c, a - 9, b - 3, 18, 8, ochre);
    panel(c, a - 5, b - 6, 10, 11, pearl);
    lamps(c, a - 3, b - 1, 2, ICE);
    for (int i = -1; i <= 1; i += 2) {
        box(c, a + i * 8, b + 2, 2, 4, ICE);
        glow(c, a + i * 8, b + 6, 6, ICE, 116);
    }
}

static void jump(Canvas *c, Rect r, int x, int y, double flight) {
    double p = ease(.73, .86, flight) * (1 - ease(.86, 1, flight));
    if (p <= 0) return;
    int rad = 8 + ease(.79, 1, flight) * r.h * .42;
    for (int i = 0; i < 350; i++) {
        double a = TURN * i / 350;
        int u = cos(a) * rad, v = sin(a) * rad;
        dot(c, x + u, y + v, ICE, p * 175);
        dot(c, x + u / 2, y + v / 2, WHITE, p * 100);
    }
    glow(c, x, y, r.h * .68, 0x488dff, p * 150);
    glow(c, x, y, r.h * .32, ICE, p * 190);
    glow(c, x, y, r.h * .17, WHITE, p * 255);
    for (int i = -r.w; i < r.w; i++) {
        dot(c, x + i, y, WHITE, p * 320 / (1 + abs(i) * .015));
        dot(c, x, y + i, WHITE, p * 290 / (1 + abs(i) * .07));
    }
    disk(c, x, y, 1 + p * 9, WHITE);
}

void draw_drydock(Canvas *c, Rect r, int type, int hull, int serial, double time, double progress, double flight) {
    Rect old = c->clip;
    int left = max_i(old.x, r.x), top = max_i(old.y, r.y);
    int right = min_i(old.x + old.w, r.x + r.w), bottom = min_i(old.y + old.h, r.y + r.h);
    if (right <= left || bottom <= top) return;
    clip(c, (Rect){left, top, right - left, bottom - top});
    type = bound(type, 0, 3);
    progress = flight > 0 ? 1 : clamp(progress, 0, 1);
    double speed = ease(.23, .81, flight);
    double depart = ease(.37, .86, flight);
    double burn = ease(.04, .42, flight);
    double zoom = 1 - ease(.40, .875, flight);
    double scale = fmin(.795 * r.w / W, .86 * r.h / H);
    if (scale >= 1.90 && scale <= 2.13) scale = 2;
    if (type == 2) scale = fmin(scale, r.h * .765 / H);
    int dx = r.x + r.w * .84, dy = r.y + r.h * .27;
    double x = r.x + r.w * (.515 + .035 * burn), y = r.y + r.h * .50 + 1.6 * sin(time * 1.15) - burn * 6;
    View v = {c, x + (dx - x) * depart, y + (dy - y) * depart, scale * zoom, .084 + .24 * speed};
    backdrop(c, r, serial, time, speed, speed * (1 - ease(.79, 1, flight)));
    gantry(c, r, ease(.03, .36, flight) * 87, time);
    if (v.scale > .01) vessel(v, type, bound(hull, 0, 8), time, progress, burn);
    if (progress > 0 && progress < 1) {
        int part = (int)(progress * W);
        welder(v, screen_x(v, part), screen_y(v, part, 63 + 14 * cos(time * 1.8)), time);
    }
    jump(c, r, dx, dy, flight);
    c->clip = old;
}
