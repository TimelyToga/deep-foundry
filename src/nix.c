#include "lands.h"

// Nix. Pressure ridges in the ice trace the folds in the rock beneath.
// All the buried material starts in thermal equilibrium with the glacier.
static void put_ice(LandPatch *p, int x, int y, Id id) {
    Cell *c = land_cell(p, x, y);
    if (c)
        *c = id ? heated(id, -38) : cell(M_AIR);
}

// Smooth signed noise, in [-1,1].
static float drift(int x, int step, uint32_t seed) {
    int i = (int)div_floor(x, step);
    float t = (x - i * step) / (float)step;
    float a = (float)unit(hash2(i, 0, seed)), b = (float)unit(hash2(i + 1, 0, seed));
    return 2 * (a + (b - a) * t * t * (3 - 2 * t)) - 1;
}

static int coast(int x, uint32_t s) {
    int d = x < 0 ? -224 - x : x - 159;
    if (d <= 0)
        return 0;
    float slope = min_i(d, 124) / 124.f;
    float swells = 51 * drift(x, 163, s) + 17 * drift(x, 56, s + 1) + 4 * drift(x, 13, s + 2);
    int a = max_i(0, abs(x) - 820);
    return (int)(slope * (swells - 22) + a * a * .00090f);
}

static void glacier(LandPatch *p) {
    if (p->y + CH <= -96)
        return;
    uint32_t s = p->seed;
    // Reuse each noise sample along a diagonal of the patch.
    int flow[CH * 2], shear[CH * 2];
    for (int k = 0; k < CH * 2; k++) {
        int u = p->x + p->y + k, v = p->x - p->y + k - CH;
        flow[k] = (int)(34 * drift(u, 162, s + 40) + 9 * drift(u, 35, s + 41) + 3 * drift(u, 8, s + 42));
        shear[k] = (int)(41 * drift(v, 183, s + 43) + 12 * drift(v, 46, s + 44));
    }
    int radius = 1510 + s % 66;
    for (int x = p->x; x < p->x + CH; x++) {
        if (abs(x) >= radius)
            continue;
        float a = x / (float)radius;
        int lo = coast(x, s);
        int hi = 431 + (int)(653 * sqrtf(1 - a * a) + 77 * drift(x, 164, s + 7) + 23 * drift(x, 35, s + 8) +
                             9 * drift(x, 10, s + 9));
        hi = min_i(hi, lo + (radius - abs(x)) * 6);
        if (lo >= p->y + CH || hi < p->y)
            continue;
        int fold = (int)(35 * drift(x, 145, s + 4) + 10 * drift(x, 42, s + 5) + 2 * drift(x, 8, s + 6));
        for (int y = max_i(lo, p->y); y <= min_i(hi, p->y + CH - 1); y++) {
            int d = y - lo;
            int r = min_i(d, hi - y);
            int u = flow[x - p->x + y - p->y];
            int v = shear[x - p->x - y + p->y + CH];
            int k = mod(y + fold + u + v, 157);
            Id rock = k < 35 ? M_GLIMMER : k < 68 ? M_RIFTSTONE : k < 84 ? M_SKYROCK : M_DEEPSTONE;
            if (k < 3 || (k == 68 && u > 0))
                rock = M_AMETHYST;
            if (k > 119 && v < -14)
                rock = M_OBSIDIAN;
            if (k > 101 && u > 13)
                rock = k > 151 ? M_ICE : M_PERMAFROST;
            if (v > 25 && k > 117)
                rock = k > 142 ? M_NB_ORE : M_ZR_ORE;
            if (r < 49 + fold / 2)
                rock = k < 13 || k > 115 ? M_QUARTZ : k < 57 ? M_PERMAFROST : M_GLIMMER;
            if (r < 19 + fold / 4)
                rock = M_ICE;
            if (r > 9 && r < 25 + u / 3 && mod(x + y, 37) < 5)
                rock = M_QUARTZ;
            if (r < 6 + fold / 9)
                rock = M_MARBLE;
            put_ice(p, x, y, rock);
        }
    }
}

// Eight separate folded lenses. Each has at least 121 columns of 25
// cells inside the bore field even at minimum thickness (24,200 total).
static void osmiridium(LandPatch *p) {
    if (!land_intersects(p, 0, 260, 510, 250))
        return;
    for (int i = 0; i < 8; i++) {
        uint32_t s = scramble(p->seed + 127 + i);
        int cx = -360 + (i % 4) * 240 + (int)(s % 41) - 20;
        int cy = 135 + (i / 4) * 218 + (int)(s >> 8 & 63) - 31;
        int rx = 90 + s % 27;
        if (!land_intersects(p, cx, cy, rx, 85))
            continue;
        for (int x = max_i(p->x, cx - rx); x <= min_i(p->x + CH - 1, cx + rx); x++) {
            float u = (x - cx) / (float)rx;
            int y = cy + (int)((s & 64 ? 22 : -22) * u + 19 * drift(x, 76, s) + 5 * drift(x, 21, s + 1));
            int w = (int)((1 - u * u) * (22 + 8 * drift(x, 39, s + 2) + 4 * drift(x, 9, s + 3)));
            if (abs(x - cx) <= 60)
                w = max_i(12, w);
            for (int v = max_i(p->y, y - w - 4); v <= min_i(p->y + CH - 1, y + w + 4); v++) {
                int b = abs(v - y) - w;
                put_ice(p, x, v, b <= 0 ? M_OS_ORE : b == 1 ? M_IR_ORE : M_GLIMMER);
            }
        }
    }
}

// A crystal has a long, shaded facet and two shorter faces at the tip.
// The same cut grows from the cave floor, the eaves or an exposed ridge.
static void shard(LandPatch *p, int x, int y, int lean, int height, int w, Id gem) {
    int h = abs(height), dir = height > 0 ? 1 : -1;
    if (!land_intersects(p, x + lean / 2, y + height / 2, w + abs(lean) / 2 + 1, h / 2 + 1))
        return;
    for (int j = max_i(p->y, min_i(y, y + height)); j <= min_i(p->y + CH - 1, max_i(y, y + height)); j++) {
        int d = h - dir * (j - y);
        int axis = x + lean * (h - d) / h;
        int r = min_i(w, d / 2);
        for (int i = max_i(p->x, axis - r); i <= min_i(p->x + CH - 1, axis + r); i++) {
            int u = i - axis;
            Id m = u < -w / 2 ? M_QUARTZ : u < 0 ? gem : u < w * 2 / 3 ? M_GLIMMER : M_RIFTSTONE;
            if (d < 3 * w - abs(u))
                m = u <= 0 ? M_MARBLE : gem;
            if (u == -r || u == r)
                m = d < 2 * w ? M_CRYSTAL : M_ICE;
            put_ice(p, i, j, m);
        }
    }
}

// Spires have a hollow lower gate, narrow windows and a flared gallery.
static void spire(LandPatch *p, int cx, int base, int w, int height, uint32_t s) {
    int h = abs(height), dir = height < 0 ? -1 : 1;
    if (!land_intersects(p, cx, base - height / 2, w + 7, h / 2 + 1))
        return;
    int crown = min_i(h / 2, w * 4);
    int tip = base - height;
    for (int y = max_i(p->y, min_i(base, tip)); y <= min_i(p->y + CH - 1, max_i(base, tip)); y++) {
        int d = dir * (y - tip), band = d - crown;
        int r = band < 0 ? d * d * w / (crown * crown) + 1 : w;
        if (abs(band) < 6)
            r += 6 - abs(band);
        if (band > 0 && h - d < w)
            r += (w - h + d) / 3;
        for (int i = max_i(p->x, cx - r); i <= min_i(p->x + CH - 1, cx + r); i++) {
            int u = i - cx, a = abs(u);
            Id m = u <= 0 ? M_QUARTZ : M_GLIMMER;
            if (band < -3) {
                m = u < -r / 3 ? M_MARBLE : u < r / 3 ? M_AMETHYST : M_RIFTSTONE;
                if (a == r)
                    m = M_ICE;
                if (d < 4)
                    m = M_OPAL;
            } else if (band < 5) {
                m = band < 0 ? M_MARBLE : band < 2 ? M_CRYSTAL : M_AMETHYST;
            } else {
                if (a < w - 2)
                    m = u < 0 ? M_GLIMMER : M_RIFTSTONE;
                if (a == w - 2 || a == w / 2)
                    m = M_AMETHYST;
                if (a < w - 3 && a % 6 < 3 && band % 15 < 9 && band % 15 > a % 6)
                    m = (hash2(a / 6, band / 15, s) & 3) ? M_OPAL : M_ECHO;
                if (a <= w / 2 && h - d < 2 * w - 2 * a)
                    m = a == w / 2 ? M_ICE : M_AIR;
            }
            put_ice(p, i, y, m);
        }
    }
}

static void city(LandPatch *p, int cx, int base, int h, uint32_t s) {
    if (!land_intersects(p, cx, base - h / 2, 173, h / 2 + 34))
        return;
    for (int k = -5; k <= 5; k++) {
        uint32_t t = scramble(s + k);
        int x = cx + k * 29 + (int)(t % 11) - 5;
        int tower = k ? h * (57 - abs(k) * 6 + (int)(t >> 7) % 33) / 100 : h;
        spire(p, x, base, k ? 8 + t % 8 : 20, tower, t);
    }
    for (int x = max_i(p->x, cx - 172); x <= min_i(p->x + CH - 1, cx + 172); x++) {
        int d = 172 - abs(x - cx);
        int foot = min_i(d, 22) + (int)(11 * drift(x, 15, s));
        for (int y = max_i(p->y, base); y <= min_i(p->y + CH - 1, base + foot); y++) {
            int z = y - base;
            put_ice(p, x, y, z < 3 ? M_MARBLE : z < 6 ? M_AMETHYST : z < 11 ? M_GLIMMER : M_RIFTSTONE);
        }
    }
}

// Fold the drawing plane into twelve sectors to grow the same star
// beneath each arch and in the heart of the glacier.
static void star(LandPatch *p, int cx, int cy, int r, bool buried) {
    if (!land_intersects(p, cx, cy, r, r))
        return;
    for (int y = max_i(cy - r, p->y); y <= min_i(cy + r, p->y + CH - 1); y++) {
        for (int x = max_i(cx - r, p->x); x <= min_i(cx + r, p->x + CH - 1); x++) {
            float u = abs(x - cx) * 100.f / r, v = abs(y - cy) * 100.f / r;
            float a = u * .8660254f + v * .5f, b = fabsf(u * .5f - v * .8660254f);
            if (a > v) {
                v = a;
                u = b;
            }
            float d = v * v + u * u;
            if (d > 10000)
                continue;
            Id m = M_AIR;
            if (d > 9025 && d < 9604)
                m = M_ICE;
            if (d > 7225 && d < 7744)
                m = M_AMETHYST;
            if (v < 97 &&
                (u < 4 || (fabsf(v - 37 - u * .6f) < 4 && u < 26) || (fabsf(v - 61 - u * .6f) < 3 && u < 19)))
                m = u < 1.5f ? M_CRYSTAL : M_QUARTZ;
            if (v < 30)
                m = v < 16 ? M_OPAL : v < 23 ? M_AMETHYST : M_RIFTSTONE;
            if (fabsf(v - 86) + 2 * u < 13)
                m = M_OPAL;
            if (buried || m)
                put_ice(p, x, y, m);
        }
    }
}

static void pendant(LandPatch *p, int cx, int h) {
    int cy = -h / 2 - 25, r = h * 23 / 100;
    for (int k = -2; k <= 2; k++) {
        int x = cx + k * r * 11 / 10;
        int y = cy - abs(k) * r / 4 - (k ? 0 : r);
        int top = -h - 15 + abs(k) * r / 4;
        if (!land_intersects(p, x, (y + top) / 2, 7, (y - top) / 2 + 26))
            continue;
        for (int j = top; j < y; j++) {
            put_ice(p, x, j, M_MARBLE);
            if (j % 18 == 0) {
                for (int i = -2; i <= 2; i++) {
                    put_ice(p, x + i, j - 2 + abs(i), M_OPAL);
                    put_ice(p, x + i, j + 2 - abs(i), M_OPAL);
                }
            }
        }
        if (k) {
            shard(p, x, y, 0, -10, 5, M_AMETHYST);
            shard(p, x, y, 0, 21, 5, M_AMETHYST);
        }
    }
    star(p, cx, cy, r, false);
}

// Fronds end in lantern caps. Root the nearest clusters on the arch
// itself to keep the approach from the landing area clear.
static void bloom(LandPatch *p, int x, int y, int h, uint32_t s) {
    if (!land_intersects(p, x, y - h / 2, 44, h / 2 + 18))
        return;
    for (int k = -2; k <= 2; k++) {
        uint32_t t = scramble(s + k);
        int len = h - abs(k) * h / 5 + (int)(t % 11) - 5;
        int dx = k * (10 + (int)(t % 7)) + (int)((t >> 9) % 9) - 4;
        for (int j = 0; j <= len; j++) {
            int u = x + dx * j * (2 * len - j) / (len * len);
            int v = y - j;
            for (int i = -1; i <= 1; i++)
                put_ice(p, u + i, v, i < 0 ? M_ICE : M_GLIMMER);
            if (j > 6 && j % 9 == 0 && j + 8 < len) {
                int side = j % 2 ? 1 : -1;
                shard(p, u, v, 6 * side, -8, 2, M_AMETHYST);
            }
        }
        int r = 4 + t % 4;
        for (int i = -r; i <= r; i++) {
            for (int j = -r; j <= r; j++) {
                if (i * i + j * j > r * r)
                    continue;
                Id m = i * i + j * j < r * r / 3 ? M_OPAL : j < 1 ? M_CAP : M_AMETHYST;
                put_ice(p, x + dx + i, y - len + j, m);
            }
        }
    }
}

static void shelves(LandPatch *p, int side) {
    if (!land_intersects(p, side * 840, -100, 700, 670))
        return;
    uint32_t s = scramble(p->seed + side * 197);
    int cx = side * (1040 + (int)(s % 147));
    int base = -124 - (int)((s >> 8) % 111);
    // One settlement hangs from the underside of the ice.
    bool hanging = (side > 0) == ((p->seed & 2) != 0);
    if (hanging)
        base -= 355;
    else
        city(p, cx, base, 147 + (s >> 16) % 169, s);
    for (int x = max_i(cx - 269, p->x); x <= min_i(cx + 269, p->x + CH - 1); x++) {
        int d = abs(x - cx);
        int top = base + max_i(0, d - 155) / 4 + (int)(4 * drift(x, 24, s + 1));
        int bottom = top + (int)((269 - d) * (.48f + .24f * drift(x, 55, s + 2) + .15f * drift(x, 12, s + 3)));
        for (int y = max_i(top, p->y); y <= min_i(bottom, p->y + CH - 1); y++) {
            int a = y - top, b = bottom - y;
            Id m = a < 7    ? M_MARBLE
                   : a < 17 ? M_ICE
                   : a < 31 ? M_PERMAFROST
                   : b < 7  ? M_AMETHYST
                   : b < 24 ? M_RIFTSTONE
                            : M_GLIMMER;
            if (b > 36 && a > 41)
                m = side < 0 ? M_IR_ORE : M_OS_ORE;
            put_ice(p, x, y, m);
        }
    }
    if (hanging) {
        for (int k = -4; k <= 4; k++) {
            uint32_t t = scramble(s + k);
            int x = cx + k * 46;
            spire(p, x, base + 18, 10 + t % 11, -335 + abs(k) * 44 + (int)(t % 75), t);
            shard(p, x, base + 7, k * 7, -(int)(30 + t % 121), 8 + t % 11, M_AMETHYST);
        }
    }
    for (int k = 0; k < 19; k++) {
        uint32_t t = scramble(s + k);
        int x = side * (380 + k * 56 + (int)(t % 31));
        if (!land_intersects(p, x, 15, 82, 420))
            continue;
        int y = coast(x, p->seed);
        if (abs(x) < 627) {
            if (k % 2 == 0)
                bloom(p, x, y + 3, 21 + t % 19, t);
        } else if (t % 3)
            bloom(p, x, y + 3, 32 + t % 51, t);
        else
            for (int j = -2; j <= 2; j++)
                shard(p, x + j * 11, y + 14, 17 * j, -(int)(75 + scramble(t + j) % 116), 9 + t % 7, M_AMETHYST);
    }
}

static void arch(LandPatch *p, int side) {
    uint32_t s = scramble(p->seed + side * 81);
    bool high = (p->seed & 1) == (side > 0);
    int r = (high ? 271 : 191) + s % 54;
    int h = (high ? 353 : 173) + (s >> 6) % 69;
    int cx = side * (r + (side > 0 ? 198 : 263));
    if (!land_intersects(p, cx, -380, r + 40, 481))
        return;
    if (high)
        city(p, cx, -h - 40, 290 + s % 83, s);
    for (int x = max_i(p->x, cx - r); x <= min_i(p->x + CH - 1, cx + r); x++) {
        float u = (x - cx) / (float)r, v = (x - cx) / (float)(r - 53);
        int w = (int)(10 * drift(x, 55, s + 2) + 4 * drift(x, 17, s + 3));
        int top = -37 - (int)(h * sqrtf(1 - u * u)) + w;
        int tip = abs(abs(x - cx) - r + 27);
        int edge = coast(x, p->seed) - (side * u < 0 ? 24 + tip : -10);
        int bottom = fabsf(v) < 1 ? min_i(edge, -37 - (int)((h - 36) * sqrtf(1 - v * v)) - w / 2) : edge;
        int len = max_i(1, bottom - top);
        for (int y = max_i(p->y, top); y <= min_i(p->y + CH - 1, bottom); y++) {
            int a = (y - top) * 100 / len;
            Id m = a < 12   ? M_MARBLE
                   : a < 28 ? M_ICE
                   : a < 40 ? M_PERMAFROST
                   : a < 50 ? M_QUARTZ
                   : a < 67 ? M_AMETHYST
                   : a < 83 ? M_GLIMMER
                            : M_RIFTSTONE;
            if (y == bottom)
                m = M_AMETHYST;
            put_ice(p, x, y, m);
        }
    }
    int toe = cx - side * (r - 26);
    int y = coast(toe, p->seed) - 48;
    shard(p, toe, y - 4, 0, 26, 6, M_AMETHYST);
    shard(p, toe - side * 17, y - 14, -side * 29, -78, 9, M_AMETHYST);
    bloom(p, toe - side * 18, y - 3, 51 + s % 30, s);
    for (int i = -r + 88; i < r - 88; i += 11) {
        uint32_t t = scramble(s + i);
        int x = cx + i + (int)(t % 7);
        if (x < p->x - 60 || x >= p->x + CH + 60)
            continue;
        float u = (x - cx) / (float)r, v = (x - cx) / (float)(r - 53);
        int top = -37 - (int)(h * sqrtf(1 - u * u));
        int base = -37 - (int)((h - 36) * sqrtf(1 - v * v));
        shard(p, x, base - 10, 0, 13 + t % (r - abs(i) < 92 || (!high && abs(i) <= 62) ? 16 : 45), 2 + t % 4,
              M_SAPPHIRE);
        if ((!high || abs(i) > 159) && t % 3 == 1)
            shard(p, x, top + 14, i / 6, -(int)(45 + t % 81), 6 + t % 9, M_AMETHYST);
    }
    pendant(p, cx, h);
}

static int chamber_radius(int x, int cx, int cy, int rx, int ry, uint32_t s, int *mid) {
    float u = (x - cx) / (float)rx;
    *mid = cy + (int)(ry * (.28f * drift(x, 71, s) + .09f * drift(x, 19, s + 1)));
    return (int)(ry * sqrtf(1 - u * u) * (.85f + .23f * drift(x, 38, s + 2) + .10f * drift(x, 8, s + 3)));
}

// Irregular chambers lined with mineral growth. The crystals follow the
// wall of the chamber, so tips can overlap where two chambers meet.
static void grotto(LandPatch *p, int cx, int cy, int rx, int ry, uint32_t s) {
    if (!land_intersects(p, cx, cy, rx + 20, 2 * ry + 20))
        return;
    static const Id veins[] = {M_TI_ORE, M_NB_ORE, M_IR_ORE, M_OS_ORE, M_ZR_ORE, M_W_ORE};
    Id ore = veins[s % COUNT(veins)];
    Id gem = s & 8 ? M_AMETHYST : M_SAPPHIRE;
    for (int x = max_i(p->x, cx - rx); x <= min_i(p->x + CH - 1, cx + rx); x++) {
        int mid, r = chamber_radius(x, cx, cy, rx, ry, s, &mid);
        int rind = min_i(r, 6 + (int)(5 * drift(x, 18, s + 4)));
        for (int y = max_i(p->y, mid - r); y <= min_i(p->y + CH - 1, mid + r); y++) {
            int d = r - abs(y - mid);
            Id m = d < rind ? ore : d == rind ? gem : d < rind + 4 ? M_QUARTZ : M_AIR;
            put_ice(p, x, y, m);
        }
    }
    for (int dx = -rx + 17; dx < rx - 15; dx += 13) {
        uint32_t t = scramble(s + dx);
        int x = cx + dx + (int)(t % 5), sign = t & 1 ? 1 : -1;
        if (x < p->x - 36 || x >= p->x + CH + 36)
            continue;
        int mid, r = chamber_radius(x, cx, cy, rx, ry, s, &mid);
        if (r > 12) {
            int len = 10 + (int)(t >> 4) % r;
            shard(p, x, mid + sign * (r - 4), (int)(t % 19) - 9, -sign * len, 2 + len / 9,
                  t % 4 ? gem : M_CRYSTAL);
        }
    }
}

static void caverns(LandPatch *p) {
    if (p->y + CH <= 15)
        return;
    for (int j = 0; j < 5; j++) {
        if (!land_intersects(p, 0, j * 176 + 160, 1450, 269))
            continue;
        for (int i = -5; i <= 5; i++) {
            if (i * 232 < p->x - 258 || i * 232 >= p->x + CH + 258)
                continue;
            uint32_t s = hash2(i, j, p->seed + 67);
            if (!j && abs(i) < 2)
                continue;
            int x = i * 232 + (int)(s % 149) - 74;
            int y = j * 176 + 160 + (int)((s >> 12) % 119) - 59;
            if (y > 920 - x * x / 6200 || y < 144 + max_i(0, abs(x) - 770) / 2)
                continue;
            if (j >= 2 && abs(x) < 290)
                continue;
            int rx = 74 + (s >> 10) % 91, ry = 34 + (s >> 18) % 61;
            if (!j)
                ry = min_i(53, ry);
            grotto(p, x, y, rx, ry, s);
        }
    }
    grotto(p, -91, 64, 97, 27, scramble(p->seed + 31));
    grotto(p, 77, 71, 69, 29, scramble(p->seed + 32));
    grotto(p, 15, 237, 192, 61, scramble(p->seed + 33));
    grotto(p, 0, 692, 278, 163, scramble(p->seed + 34));
}

void nix_generate(LandPatch *p) {
    // The heart replaces every cell inside the circle. Skip the rock
    // and cave work if even the farthest corner lies inside it.
    int dx = max_i(abs(p->x), abs(p->x + CH - 1));
    int dy = max_i(abs(p->y - 692), abs(p->y + CH - 1 - 692));
    if (dx * dx + dy * dy < 124 * 124) {
        star(p, 0, 692, 125, true);
        return;
    }
    glacier(p);
    caverns(p);
    star(p, 0, 692, 125, true);
    osmiridium(p);
    shelves(p, -1);
    shelves(p, 1);
    arch(p, -1);
    arch(p, 1);
}
