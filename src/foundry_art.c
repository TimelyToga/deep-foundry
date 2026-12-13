#include "foundry_art.h"

#define TURN 6.283185307179586

enum { INK = 0x070d21, DARK = 0x162241, STEEL = 0x41577c, EDGE = 0x8ea9c4,
       WHITE = 0xfffde6, ICE = 0x72fff9, GOLD = 0xffbe37, FIRE = 0xff5831 };

typedef struct { Color rim, face, side, base; } Metal;
static const Metal brass = {0xfff5b1, GOLD, 0xde6926, 0x783342},
                   steel = {EDGE, STEEL, 0x29395b, DARK},
                   blue = {0xacebff, 0x4c90e4, 0x2450a1, 0x1e2758},
                   mint = {0xdafff6, 0x49e5c5, 0x179999, 0x1d5264};

static double phase(double t) { return t - floor(t); }
static double ease(double t) {
    t = clamp(t, 0, 1);
    return t * t * (3 - 2 * t);
}

static void plate(Canvas *c, int x, int y, int w, int h, Metal p) {
    int bevel = min_i(4, min_i(w, h) / 3);
    for (int j = -1; j <= h; j++) {
        int b = max_i(0, bevel - min_i(j, h - 1 - j)), l = x + b, n = w - b * 2;
        box(c, l - 1, y + j, n + 2, 1, INK);
        if (j < 0 || j >= h) continue;
        Color col = j == 0 ? p.rim : j * 5 < h * 3 ? p.face : j * 5 < h * 4 ? p.side : p.base;
        box(c, l, y + j, n, 1, col);
        if (j * 2 < h) px(c, l, y + j, p.rim);
        if (j) px(c, l + n - 1, y + j, j * 2 < h ? p.side : p.base);
    }
}

static void flare(Canvas *c, int x, int y, Color col, int size) {
    glow(c, x, y, size * 2, col, 110);
    for (int j = -size; j <= size; j++) {
        dot(c, x + j, y, col, 255 - 240 * abs(j) / size);
        dot(c, x, y + j, col, 255 - 260 * abs(j) / size);
    }
    px(c, x, y, WHITE);
}

static void horizon(Canvas *c, int deck, bool factory, double t) {
    Color dawn = factory ? 0xff8d72 : 0x51cfdc, dust = factory ? 0x613978 : 0x13417a;
    for (int y = 0; y < c->h; y++) {
        double v = (double)y / deck;
        Color sky = mix(0x060c27, dust, 255 * v);
        box(c, 0, y, c->w, 1, mix(sky, dawn, 245 * v * v * v));
    }
    for (int i = 0; i < c->w; i++) {
        unsigned s = scramble(234 + i);
        int x = s % c->w, y = (s >> 12) % deck;
        if (i % 27 == 0) flare(c, x, y, 0x9fdcff, 2);
        else dot(c, x, y, WHITE, 60 + (s >> 25) + 42 * sin(t * TURN + i));
    }
    // A gas giant lit from the upper left. Bands bow at the limb.
    int r = deck / 4, cx = c->w * (factory ? 64 : 19) / 100, cy = deck / 4;
    glow(c, cx, cy, r * 2, dawn, 53);
    for (int y = -r; y <= r; y++)
        for (int x = -r; x <= r; x++) {
            int d = r * r - x * x - y * y;
            if (d < 0) continue;
            double z = sqrt(d), light = (-x - y - z * .75) / r;
            int band = (int)(y + x * .43 + z * .38);
            Color col = mix(dawn, WHITE, 30 + (scramble(band) >> 26));
            col = mix(0x191c46, col, 65 + 151 * light);
            if (z < 0.4 * r) col = mix(col, WHITE, 60 + light * 98);
            px(c, cx + x, cy + y, col);
        }
    for (int layer = 0; layer < 2; layer++)
        for (int x = -4; x < c->w; x += 8) {
            unsigned s = hash2(x, layer, 63);
            int y = deck - 3 - s % (deck / 4) + (layer ? 4 : -4);
            Color col = layer ? DARK : mix(DARK, dust, 149);
            box(c, x, y, 5 + s % 8, deck, col);
            if (s & 16) {
                box(c, x + 3, y - 7, 1, 7, col);
                px(c, x + 3, y - 7, FIRE);
            }
            for (int j = 0; j < 4; j++)
                if (s & (256u << j)) box(c, x + 1, y + 2 + 3 * j, 3, 1, (s & 32) ? 0xb06d53 : 0x46729c);
        }
}

static void sparks(Canvas *c, int x, int y, double t) {
    for (int i = 0; i < 18; i++) {
        unsigned s = scramble(7 + i);
        double u = phase(12 * t + unit(s));
        int a = x + ((int)(s % 31) - 15) * u, b = y - u * (6 + (s >> 28) - u * 13);
        dot(c, a, b, i & 1 ? GOLD : WHITE, 320 - 290 * u);
    }
    flare(c, x, y, GOLD, 4 + (int)(3 * phase(64 * t)));
}

// Twin copper turbine pods fold out from the chassis as the drone powers up.
static void drone(Canvas *c, int x, int y, double power, double t) {
    for (int side = -1; side <= 1; side += 2) {
        int a = x + 9 * side, b = y - 2 - (int)round(2 * fmax(0, power));
        line(c, x + side * 3, y + 2, x + side * 6, y + 5, EDGE);
        box(c, x + side * 6 - 1, y + 5, 3, 1, INK);
        line(c, x, y + 2, a, b, INK);
        line(c, x, y + 1, a, b - 1, WHITE);
        if (power > 0) {
            int n = (int)(power * (8 + 3 * sin(48 * TURN * t)));
            glow(c, a, b + 3, 6, ICE, 128 * power);
            for (int j = 0; j < n; j++) dot(c, a, b + 3 + j, ICE, 255 - 255 * j / n);
            int span = 3 + (int)(2 * cos(32 * TURN * t));
            box(c, a - span, b - 2, 2 * span + 1, 1, 0xaffff9);
        }
        plate(c, a - 2, b - 1, 5, 4, power < 0 ? steel : brass);
        box(c, a - 1, b + 2, 3, 1, power > .3 ? WHITE : STEEL);
    }
    plate(c, x - 5, y - 4, 11, 8, power < 0 ? steel : mint);
    box(c, x - 3, y - 1, 7, 3, INK);
    for (int i = -2; i <= 2; i += 4) box(c, x + i, y, 1, 1, power > 0 ? ICE : power < 0 ? STEEL : GOLD);
    px(c, x, y - 3, WHITE);
}

static void tank(Canvas *c, int x, int y, int h, double t) {
    plate(c, x - 9, y - h, 19, h, steel);
    box(c, x - 6, y - h + 4, 13, h - 8, 0x142657);
    for (int i = -6; i <= 6; i++) {
        int top = y - h + 8 + (int)round(sin(i * .49 + TURN * 4 * t));
        box(c, x + i, top, 1, y - top - 4, mix(0x155ac7, ICE, 148 - 24 * abs(i + 2)));
        px(c, x + i, top, ICE);
    }
    for (int i = 0; i < 9; i++)
        dot(c, x + i * 3 % 11 - 5, y - 5 - (int)((h - 13) * phase(7 * t + i * .37)), WHITE, 170);
    shade(c, x - 5, y - h + 5, 2, h - 10, WHITE, 92);
    plate(c, x - 6, y - h - 3, 13, 5, steel);
    box(c, x - 3, y - h - 2, 7, 1, ICE);
    plate(c, x - 10, y - 5, 21, 5, steel);
}

static void reactor(Canvas *c, int x, int y, int r, double t) {
    glow(c, x, y, r + 18, FIRE, 128);
    disk(c, x, y, r + 1, INK);
    disk(c, x, y, r, STEEL);
    ring(c, x, y, r, EDGE);
    disk(c, x, y, r - 3, DARK);
    disk(c, x, y, r - 5, 0x631f45);
    ring(c, x, y, r - 5, FIRE);
    disk(c, x, y, r - 7, GOLD);
    disk(c, x, y, r - 8, WHITE);
    disk(c, x, y, r - 10, FIRE);
    disk(c, x, y, r - 11, 0x58203b);
    disk(c, x, y, r - 13, DARK);
    for (int i = 0; i < 12; i++) {
        double a = TURN * i / 12;
        int u = x + (int)round((r - 2) * cos(a)), v = y + (int)round((r - 2) * sin(a));
        plate(c, u - 3, v - 3, 7, 7, i % 3 ? steel : brass);
        box(c, u - 1, v - 1, 3, 2, INK);
        px(c, u, v, i % 3 ? ICE : WHITE);
    }
    for (int i = 0; i < 4; i++)
        for (int j = 12; j >= 0; j--) {
            double a = TURN * (i * .25 + t * 3) - .044 * j;
            int u = x + (int)round((r - 8) * cos(a)), v = y + (int)round((r - 8) * sin(a));
            if (!j) flare(c, u, v, GOLD, 7);
            else dot(c, u, v, WHITE, 240 - j * 15);
        }
    // Short arcs from the inner electrodes to the pack's contacts.
    int shift = (int)round(1.5 * sin(t * TURN * 4));
    for (int side = -1; side <= 1; side += 2) {
        int u = x + side * (r - 10), v = y;
        for (int i = 1; i <= 5; i++) {
            int a = x + side * (r - 10 - (r - 20) * i / 5);
            int b = y + shift + (i == 5 ? 0 : (int)round(2.5 * sin(13 * TURN * t + i * 4)));
            line(c, u, v + 1, a, b + 1, 0x3f9bff);
            line(c, u, v, a, b, ICE);
            u = a;
            v = b;
        }
        glow(c, u, v, 9, ICE, 80);
    }
    // A charged pack rises off its contact pads.
    int b = y + shift;
    glow(c, x, b, 18, GOLD, 109);
    for (int i = -5; i <= 5; i += 10) plate(c, x + i - 2, b - 9, 5, 5, brass);
    plate(c, x - 9, b - 5, 19, 14, steel);
    box(c, x - 7, b - 3, 15, 9, INK);
    for (int j = 0; j < 7; j++)
        box(c, x - 6, b - 2 + j, 13, 1, j < 5 - 7 * phase(4 * t + .74) ? 0x81632f : j ? GOLD : WHITE);
    box(c, x - 2, b + 1, 5, 1, INK);
    box(c, x, b - 1, 1, 5, INK);
}

static void refinery(Canvas *c, int deck, double t) {
    int x = c->w / 2, r = min_i(42, deck / 2 - 3), y = deck - r - 1;
    int island = r + 33;
    for (int side = -1; side <= 1; side += 2) {
        int tank_x = x + side * (r + 18), h = deck * 3 / 5;
        int mine = x + side * min_i(x - 19, (x + island) / 2);
        // Local ore veins and broken edges of the mining shelf.
        for (int i = 0; i < x - island + 5; i++) {
            int u = x + side * (x - i - 1);
            int v = deck - max_i(0, 14 - i) / 2 + (int)(scramble(i / 3) % 4) - 2;
            for (int j = v; j < c->h; j++) {
                unsigned s = hash2(u / 2, (j + i / 2) / 2, 9);
                Color col = mix(0x121325, 0x544560, (s >> 24) - 9 * (j - v));
                if ((s & 7) < 2) col = (s & 8) ? 0xc25a42 : 0xffb557;
                if (j == v) col = 0xffc67c;
                px(c, u, j, col);
            }
        }
        double a = TURN * 3 * t + side;
        int dx = mine + (int)round(6 * sin(a)), dy = deck / 2 + (int)round(3 * cos(a));
        int cut = mine + (int)round(11 * cos(a * 2));
        for (int i = -1; i <= 1; i++)
            line(c, dx + i, dy + 3, cut + i, deck, i ? FIRE : WHITE);
        sparks(c, cut, deck, t + side * .17);
        drone(c, dx, dy, 1, t);
        // Hot fragments travel from the cut to the intake.
        for (int i = 0; i < 5; i++) {
            double u = phase(6 * t + i / 5.);
            int q = cut + (int)((tank_x - cut) * u), v = deck - (int)(u * (1 - u) * 42);
            box(c, q, v, 2, 2, GOLD);
            px(c, q, v, WHITE);
        }
        plate(c, min_i(x, tank_x), deck - h / 2 - 8, abs(x - tank_x), 9, steel);
        for (int j = 0; j < 3; j++)
            box(c, tank_x - side * (int)(26 * phase(t * 8 + j / 3.)), deck - h / 2 - 5, 3, 2, ICE);
        tank(c, tank_x, deck + 1, h, t + side * .21);
    }
    box(c, x - island, deck, 2 * island, c->h - deck, INK);
    plate(c, x - island, deck, 2 * island, 7, steel);
    for (int i = 5; i < 2 * island - 5; i += 9) {
        box(c, x - island + i, deck + 2, 5, 2, DARK);
        box(c, x - island + i, deck + 8, 5, 2, 0x2e4b6e);
    }
    for (int i = -1; i <= 1; i += 2) {
        int foot = x + i * (r - 4);
        plate(c, foot - 6, deck - 14, 13, 20, blue);
        for (int j = 0; j < 3; j++) box(c, foot - 3, deck - 6 + j * 3, 7, 2, DARK);
        box(c, foot - 2, deck + 3, 5, 1, GOLD);
    }
    reactor(c, x, y, r, t);
}

static void joint(Canvas *c, int x, int y, int r) {
    disk(c, x, y, r + 1, INK);
    disk(c, x, y, r, GOLD);
    ring(c, x, y, r, 0xf09632);
    disk(c, x, y, r - 2, DARK);
    disk(c, x, y, r - 3, STEEL);
    px(c, x, y - 1, ICE);
}

static void piston(Canvas *c, int x, int y, int a, int b) {
    int n = max_i(abs(x - a), abs(y - b));
    if (!n) return;
    for (int pass = 0; pass < 3; pass++)
        for (int j = 0; j <= n; j++) {
            int u = x + j * (a - x) / n, v = y + j * (b - y) / n;
            Metal p = j * 3 < n * 2 ? brass : steel;
            if (!pass) disk(c, u, v, 4, INK);
            else if (pass == 1) disk(c, u, v, 3, p.side);
            else disk(c, u, v - 1, 2, p.face);
        }
    line(c, x - 1, y - 2, a - 1, b - 2, WHITE);
}

// The robot watches its tools, raises them for the next belt step, then welds.
static void welder(Canvas *c, int x, int deck, double u, double t) {
    int y = deck / 3 + (int)round(2 * sin(u * TURN)), head = x - 16;
    plate(c, head - 18, y + 8, 37, deck - y - 9, blue);
    plate(c, head - 14, y + 16, 29, deck - y - 17, steel);
    for (int i = 0; i < 5; i++)
        for (int j = 0; j < 4; j++)
            box(c, head - 12 + i * 5 + 2 - j, deck - 16 + j, 3, 1, GOLD);
    for (int j = y + 28; j < deck - 18; j += 4)
        box(c, head - 7, j, (int)(7 + 6 * sin(u * TURN + j / 6.)), 2, ICE);
    plate(c, head - 11, y + 10, 23, 16, steel);
    for (int j = 0; j < 4; j++) box(c, head - 7, y + 13 + j * 3, 15, 1, INK);
    box(c, head - 14, y - 17, 2, 10, EDGE);
    flare(c, head - 13, y - 17, FIRE, 3);
    plate(c, head - 22, y - 10, 45, 22, brass);
    plate(c, head - 24, y - 4, 8, 13, blue);
    plate(c, head + 19, y - 4, 7, 13, blue);
    for (int j = 0; j < 3; j++) box(c, head - 20, y - 1 + 3 * j, 5, 1, DARK);
    box(c, head - 9, y - 9, 16, 1, WHITE);
    plate(c, head - 11, y - 5, 28, 14, steel);
    box(c, head - 9, y - 3, 24, 8, INK);
    for (int i = 0; i < 2; i++) {
        int eye = head - 3 + i * 11 + (int)round(2 * sin(TURN * u));
        glow(c, eye, y + 2, 7, ICE, 118);
        box(c, eye - 1, y, 3, 4, ICE);
        box(c, eye - 1, y, 2, 3, WHITE);
    }
    for (int i = -5; i <= 1; i++) {
        double pos = i + ease((u - .40) * 3);
        int dx = x + (int)round(30 * pos);
        // The first tool closes the shell. The second powers up the sensors.
        double power = i < -1 || (i == -1 && u < .07) ? -1 : .6 * ease(pos);
        drone(c, dx, deck - 6, power, t);
    }
    for (int side = -1; side <= 1; side += 2) {
        int shoulder = head + side * 19, elbow = head + side * 39;
        double lift = ease((u - .22) * 6) - ease((u - .77) * 6);
        int tip = x + (side < 0 ? -30 : 0) + (int)round(3 * sin(TURN * u));
        int h = deck - 12 - (int)round(lift * min_i(9, deck / 2 - 24)), j = deck / 2 - (int)round(lift * 5);
        piston(c, shoulder, y + 15, elbow, j);
        piston(c, elbow, j, tip, h - 7);
        joint(c, shoulder, y + 15, 7);
        joint(c, elbow, j, 6);
        plate(c, tip - 4, h - 10, 9, 7, blue);
        box(c, tip - 1, h - 3, 3, 4, EDGE);
        if (lift < .16) sparks(c, tip, h + 1, t + .15 * side);
    }
}

static void assembly(Canvas *c, int deck, double t) {
    int start = c->w * 39 / 100, pad = start + 60;
    double u = phase(t * 4 + .05), step = ease((u - .40) * 3);
    // Distant wing crossing above the service towers.
    for (int i = 0; i < 5; i++) {
        int x = (int)((c->w + 20) * phase(t + .43 + i * .037)) - 10;
        int y = deck / 3 + abs(i - 2) * 4 - x / 16;
        for (int j = 1; j < 11; j++) dot(c, x - j, y + j / 8, ICE, 150 - j * 13);
        box(c, x - 3, y - 1, 7, 1, ICE);
        box(c, x - 1, y, 4, 2, DARK);
        px(c, x + 1, y, WHITE);
    }
    // A second row awaits launch across the service dock.
    int shelf = deck + 4;
    plate(c, pad + 12, shelf, c->w - pad, 11, steel);
    for (int x = pad + 27; x < c->w; x += 17) {
        box(c, x - 5, shelf - 5, 11, 2, DARK);
        plate(c, x - 3, shelf - 6, 7, 5, mint);
        box(c, x - 2, shelf - 4, 5, 2, INK);
        box(c, x - 1, shelf - 4, 3, 1, ICE);
        for (int side = -1; side <= 1; side += 2) {
            box(c, x + side * 6 - 1, shelf - 6, 3, 2, GOLD);
            px(c, x + side * 5, shelf - 7, WHITE);
        }
    }
    for (int x = pad + 25; x < c->w; x += 9) {
        box(c, x, shelf + 3, 6, 3, DARK);
        box(c, x, shelf + 3, 4, 1, GOLD);
    }
    plate(c, -6, deck, pad + 26, 16, steel);
    box(c, 0, deck + 2, pad + 16, 8, INK);
    for (int x = -10; x < pad + 13; x += 10) {
        disk(c, x + 5, deck + 5, 3, STEEL);
        px(c, x + 4, deck + 4, EDGE);
        disk(c, x + 5, deck + 5, 1, DARK);
        box(c, x + (int)round(step * 30) % 10, deck, 7, 1, GOLD);
    }
    // The previous unit clears the pad before its successor arrives.
    // Keep both airborne units on the same path through the cycle boundary.
    for (int i = 1; i >= 0; i--) {
        double f = (u + i) / 2;
        int x = pad + (int)round((c->w - pad + 19) * f * f);
        int y = deck - 6 - (int)round((deck - 14) * (1 - (1 - f) * (1 - f)));
        drone(c, x, y, .6 + .4 * ease(f * 6), t);
        if (f > .12 && f < .8) flare(c, x + 9, y - 5, ICE, 3);
    }
    welder(c, start, deck, u, t);
}

void foundry_art(Canvas *c, Rect r, int plan, double seconds) {
    int l = max_i(c->clip.x, r.x), top = max_i(c->clip.y, r.y);
    int end = min_i(c->clip.x + c->clip.w, r.x + r.w);
    int bottom = min_i(c->clip.y + c->clip.h, r.y + r.h);
    if (l >= end || top >= bottom) return;

    // Keep one source pixel per 2x2 screen block at typical panel sizes.
    static Color pixels[270 * 120];
    int w = bound((r.w + 1) / 2, 200, 270), h = bound((r.h + 1) / 2, 67, 120);
    Canvas art = {pixels, w, h, {0, 0, w, h}};
    int deck = h - 13;
    double t = phase(seconds / 8);
    horizon(&art, deck, plan == 1, t);
    if (plan == 1) assembly(&art, deck, t);
    else refinery(&art, deck, t);
    for (int y = top; y < bottom; y++) {
        Color *row = pixels + (y - r.y) * h / r.h * w;
        for (int x = l; x < end; x++) c->pixels[y * c->w + x] = row[(x - r.x) * w / r.w];
    }
}
