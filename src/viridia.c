#include "lands.h"

// Viridia. Coordinates are local to the clearing. Keep the same noise
// samples on both sides of every chunk boundary, including shifted chunks.
static float smooth(float t) { return t * t * (3 - 2 * t); }

static float ridge(int x, int period, uint32_t seed) {
    int g = (int)div_floor(x, period);
    float t = smooth((float)(x - g * period) / period);
    float a = (float)unit(scramble((uint32_t)g * 17589u + seed));
    float b = (float)unit(scramble((uint32_t)(g + 1) * 17589u + seed));
    return a + t * (b - a) - .5f;
}

static int canopy_floor(int x, uint32_t seed) {
    int d = max_i(x - 159, -224 - x);
    if (d <= 0) return 0;
    float r = x / 1576.f;
    float slope = 1 - sqrtf(fmaxf(0, 1 - r * r));
    float rise = 130 * ridge(x, 240, seed + 21) + 37 * ridge(x, 65, seed + 22) + 9 * ridge(x, 18, seed + 23);
    return (int)roundf(smooth(min_i(d, 170) / 170.f) * (350 * slope * slope + rise - 28));
}

static void column(LandPatch *p, int x, int y, int end, Id id) {
    if ((unsigned)(x - p->x) >= CH) return;
    end = min_i(end, p->y + CH - 1);
    for (int j = max_i(y, p->y); j <= end; j++) p->cells[(j - p->y) * CH + x - p->x] = cell(id);
}

// Interpolate each noise lattice vertically, then across the row.
static void grain(LandPatch *p, float out[AREA], int w, int h, uint32_t s) {
    float blend[CH];
    for (int i = 0; i < CH; i++) blend[i] = smooth((float)mod(p->x + i, w) / w);
    for (int y = p->y; y < p->y + CH; y++) {
        int v = (int)div_floor(y, h);
        float t = smooth((float)(y - v * h) / h);
        float previous = 0;
        for (int u = (int)div_floor(p->x, w); (u - 1) * w < p->x + CH; u++) {
            float a = (float)unit(hash2(u, v, s)), b = (float)unit(hash2(u, v + 1, s));
            float z = a + t * (b - a) - .5f;
            for (int x = max_i(p->x, (u - 1) * w); x < min_i(p->x + CH, u * w); x++) {
                float f = blend[x - p->x];
                out[(y - p->y) * CH + x - p->x] = previous + f * (z - previous);
            }
            previous = z;
        }
    }
}

static void bedrock(LandPatch *p) {
    uint32_t s = p->seed;
    float coarse[AREA], fine[AREA], dust[AREA];
    grain(p, coarse, 89, 67, s + 80);
    grain(p, fine, 29, 19, s + 81);
    grain(p, dust, 8, 6, s + 82);
    for (int x = p->x; x < p->x + CH; x++) {
        if (abs(x) >= 1576) continue;
        int top = canopy_floor(x, s);
        float r = x / 1576.f;
        int bottom = (int)(350 + 790 * sqrtf(1 - r * r) + 90 * ridge(x, 92, s + 24) + 31 * ridge(x, 17, s + 25));
        int end = min_i(bottom, p->y + CH - 1);
        if (end < top || bottom < p->y) continue;
        int fold = (int)(63 * ridge(x, 130, s + 26) + 12 * ridge(x, 42, s + 27) + 5 * ridge(x, 9, s + 28));
        int loam = (int)(18 + 11 * ridge(x, 47, s + 29) + 5 * ridge(x, 11, s + 30));
        column(p, x, top, min_i(top + 1, bottom), M_GRASS);
        column(p, x, top + 2, min_i(top + loam, bottom), M_SOIL);
        for (int y = max_i(top + loam + 1, p->y); y <= end; y++) {
            int k = (y - p->y) * CH + x - p->x;
            float a = coarse[k], b = fine[k], c = dust[k];
            int warp = (int)(82 * a + 21 * b + 7 * c);
            int layer = mod(y + fold + warp, 115);
            float mix = a + .67f * b + .29f * c;
            Id rock = y + warp < 260 ? M_SHALE : y + warp < 620 ? M_BASALT : M_DEEPSTONE;
            if (layer < 19)
                rock = y < 430 ? M_GRANITE : M_GLIMMER;
            else if (layer > 88)
                rock = y < 450 ? M_BASALT : M_OBSIDIAN;
            if (mix < -.41f) rock = M_COAL_SEAM;
            if (mix > .39f) rock = y > 520 ? M_RIFTSTONE : M_GRANITE;
            if (mix > .51f) rock = y > 540 ? M_NB_ORE : M_CU_ORE;
            if (mix < -.56f) rock = y > 490 ? M_TI_ORE : M_NI_ORE;
            if (layer < 5 && b > .09f) rock = y > 680 ? M_AU_ORE : M_MN_ORE;
            if (layer > 110 && a < -.1f) rock = y > 550 ? M_ND_ORE : M_LI_ORE;
            if (mix > .70f) rock = y > 650 ? M_AMETHYST : M_CRYSTAL;
            p->cells[k] = cell(rock);
        }
    }
}

// Five lenses. Each guarantees at least 97 columns of 53 cells of
// monazite even with maximum tilt and erosion (25,705 cells in all).
static void monazite(LandPatch *p) {
    for (int i = -2; i <= 2; i++) {
        uint32_t s = hash2(i, 43, p->seed);
        int cx = 193 * i + (int)(s % 35) - 17, cy = 151 + (int)((s >> 7) % 242);
        if (!land_intersects(p, cx, cy, 88, 112)) continue;
        float tilt = (int)((s >> 18) % 83) * .01f - .41f;
        for (int x = max_i(cx - 86, p->x); x <= min_i(cx + 86, p->x + CH - 1); x++) {
            int dx = x - cx;
            float q = dx / 87.f;
            int y = cy + (int)(dx * tilt + 26 * ridge(x, 57, s) + 6 * ridge(x, 13, s + 1));
            int h = (int)(43 * sqrtf(1 - q * q) + 13 * ridge(x, 23, s + 2) + 5 * ridge(x, 6, s + 3));
            if (h <= 0) continue;
            int edge = 4 + (int)(9 * ridge(x, 29, s + 4));
            column(p, x, y - h - edge, y + h + edge, M_MN_ORE);
            column(p, x, y - h, y + h, M_ND_ORE);
        }
    }
}

static void oval(LandPatch *p, int x, int y, int rx, int ry, Id id) {
    if (!land_intersects(p, x, y, rx, ry)) return;
    for (int i = max_i(-rx, p->x - x); i <= min_i(rx, p->x + CH - 1 - x); i++) {
        int h = (int)(ry * sqrtf(1 - i * i / ((float)rx * rx + 1)));
        column(p, x + i, y - h, y + h, id);
    }
}

// The same curved profile forms a leaf, petal or sepal. Large leaves
// have slits opening from the central rib and a luminous leading edge.
static void blade(LandPatch *p, int x, int y, int dx, int dy, int bend, int w, bool pink) {
    bool up = abs(dy) > abs(dx);
    int n = up ? abs(dy) : abs(dx), dir = (up ? dy : dx) < 0 ? -1 : 1;
    int start = up ? p->y - y : p->x - x;
    int lo = max_i(0, dir > 0 ? start : 1 - CH - start);
    int hi = min_i(n, dir > 0 ? start + CH - 1 : -start);
    for (int i = lo; i <= hi; i++) {
        float t = (float)i / n, bulge = 4 * t * (1 - t);
        int c = (int)roundf(t * (up ? dx : dy) + bulge * bend);
        int h = (int)roundf(w * bulge * (1.35f - .7f * t));
        if (!pink && w >= 8 && i > n / 3 && i % 11 < 2) h = h / 2 + 1;
        for (int j = -h; j <= h; j++) {
            Id m;
            if (pink)
                m = (j == -h || j == 0 || i * 4 > n * 3) ? M_CAP : (j < 0 ? M_PETAL : M_CORAL);
            else
                m = (j == 0 || j == -h) ? M_MOSS : j < 0 ? M_LEAF : M_PINE;
            land_set(p, x + (up ? c + j : i * dir), y + (up ? i * dir : c + j), m);
        }
    }
}

static void orchid(LandPatch *p, int x, int y, int r, uint32_t seed) {
    if (!land_intersects(p, x, y, r + 6, r + 8)) return;
    int lean = (int)(seed % 9) - 4;
    for (int side = -1; side <= 1; side += 2) {
        blade(p, x, y, side * r, r / 4, -r / 6, r / 7 + 1, false);
        blade(p, x, y, side * r, -r / 3, r / 4, r / 6 + 1, true);
        blade(p, x, y, side * r * 2 / 3 + lean, -r * 4 / 5, side * r / 6, r / 5 + 1, true);
    }
    blade(p, x, y, lean, -r, -lean, r / 5 + 1, true);
    for (int i = -1; i <= 1; i++) {
        int h = r * (5 - abs(i)) / 8;
        for (int j = 0; j < h; j++) land_set(p, x + i * j / 2, y - j, M_CAP);
        oval(p, x + i * h / 2, y - h, 1 + r / 17, 1 + r / 14, M_PETAL);
    }
    oval(p, x, y, r / 3 + 1, r / 6 + 1, M_CAP);
    oval(p, x, y - 2, r / 6 + 1, r / 9 + 1, M_PETAL);
}

static void tassel(LandPatch *p, int x, int y, int h, uint32_t seed) {
    if (!land_intersects(p, x, y + h / 2, 9, h / 2 + 10)) return;
    int u = x;
    for (int j = 0; j < h; j++) {
        u = x + (int)roundf(5 * ridge(y + j, 19, seed));
        land_set(p, u, y + j, M_PINE);
        if (j % 11 == 3) oval(p, u + ((j & 1) ? 2 : -2), y + j, 2, 3, M_LEAF);
        if (j % 13 == 8) land_set(p, u, y + j, M_MOSS);
    }
    oval(p, u, y + h, 2, 4, M_CAP);
    land_set(p, u, y + h + 1, M_PETAL);
    land_set(p, u, y + h + 4, M_VINE);
}

static void crown(LandPatch *p, int x, int y, int r, uint32_t s) {
    if (!land_intersects(p, x, y, r + 8, r + 105)) return;
    for (int side = -1; side <= 1; side += 2) {
        uint32_t h = scramble(s + side);
        for (int j = 0; j < 3; j++) {
            int spread = r * (10 - j * 2) / 10 - (int)((h >> 6) % 11);
            int drop = r * (3 - j * 4) / 10 - (int)((h >> (j * 5)) % 22);
            blade(p, x, y, side * spread, drop, -r / 4, r / 7, false);
            tassel(p, x + side * spread, y + drop, 18 + (int)((h >> (j * 6)) % 62), h + j);
        }
        blade(p, x, y, side * r / 2, r / 2, -r / 12, r / 9, false);
    }
    if (r > 86 || s % 3)
        orchid(p, x, y - r / 4, r / 3 + (int)(s % 11), s);
    else {
        blade(p, x, y, r / 3, -r / 2, -r / 7, r / 7, false);
        blade(p, x, y, -r / 5, -r * 2 / 3, -r / 7, r / 8, false);
        for (int i = -2; i <= 2; i++) {
            int v = y - r / 2 - (int)(scramble(s + i) % 26);
            column(p, x + i * 3, v, y - r / 5, M_LEAF);
            oval(p, x + i * 3, v, 2, 4, M_PETAL);
        }
    }
}

// Lean and fluting are sampled in height above the root. Branches start
// on the actual curved trunk, even on a patch containing only a twig.
static int lean(int j, uint32_t s) { return (int)(41 * ridge(j, 148, s) + 12 * ridge(j, 55, s + 1)); }

static void tree(LandPatch *p, int x, int y, int h, uint32_t s) {
    if (!land_intersects(p, x, y - h / 2, 246, h / 2 + 320)) return;
    int w = 13 + h / 21;
    for (int j = max_i(0, y - p->y - CH + 1); j <= min_i(h, y - p->y); j++) {
        int cx = x + lean(j, s);
        int r = 6 + w * (h - j) / h + (int)(8 * ridge(j, 36, s + 3));
        int swirl = (int)(36 * ridge(j, 89, s + 4) + 6 * ridge(j, 18, s + 5));
        for (int i = max_i(-r, p->x - cx); i <= min_i(r, p->x + CH - 1 - cx); i++) {
            int k = mod(i + swirl, 21);
            Id m = i > r / 3 || abs(i) > r - 4 || k < 5 ? M_BARK : k < 9 ? M_RESIN_WOOD : M_WOOD;
            if (k == 6 && ridge(j, 27, s + i / 21) > .2f) m = M_MOSS;
            land_set(p, cx + i, y - j, m);
        }
    }
    for (int dir = -1; dir <= 1; dir += 2) {
        int root = x + lean(0, s);
        if (land_intersects(p, root + dir * 77, y, 78, 320))
            for (int i = 0; i < 3; i++) {
                int n = 48 + i * 40 + (int)(scramble(s + i) % 27);
                int end = canopy_floor(root + dir * n, p->seed) + 8;
                for (int j = 0; j < n; j++) {
                    float t = (float)j / n;
                    int u = root + dir * j, v = (int)(y + (end - y) * t - 4 * t * (1 - t) * (10 + i * 6));
                    int r = 4 + (int)((1 - t) * (w / 2));
                    column(p, u, v - r, v + r, M_BARK);
                    column(p, u, v - r + 2, v, M_WOOD);
                }
            }
        int levels = 1 + h / 156 + (int)(scramble(s + dir) % 2);
        for (int i = 0; i < levels; i++) {
            uint32_t a = hash2(i, dir, s);
            int start = (i + 1) * h / (levels + 2) + (int)(a % 43) - 20;
            int u = x + lean(start, s), v = y - start;
            int len = 58 + (int)((a >> 7) % 65), lift = 21 + (int)((a >> 15) % 74);
            if (!land_intersects(p, u + dir * len / 2, v - lift / 2, 160, 192)) continue;
            for (int j = 0; j <= len; j++) {
                float t = (float)j / len;
                int cy = v - (int)(lift * t * t + 8 * ridge(j, 35, a));
                int r = 3 + (int)((1 - t) * (w / 3));
                column(p, u + dir * j, cy - r, cy + r, M_BARK);
                column(p, u + dir * j, cy - r, cy - r / 3, M_WOOD);
                if (j % 24 == 9) tassel(p, u + dir * j, cy + r, 12 + (int)(scramble(a + j) % 48), a + j);
            }
            crown(p, u + dir * len, v - lift, 49 + (int)((a >> 20) % 32), a);
        }
    }
    crown(p, x + lean(h, s), y - h, 101, s);
}

static void jungle(LandPatch *p) {
    for (int dir = -1; dir <= 1; dir += 2) {
        for (int i = 0; i < 3; i++) {
            uint32_t s = hash2(dir, i, p->seed + 714);
            int x = dir * ((i == 0 ? (dir < 0 ? 492 : 425) : i == 1 ? 795 : 1280) + (int)(s % 53) - 26);
            int h = 285 + (int)((s >> 8) % 311);
            tree(p, x, canopy_floor(x, p->seed), h, s);
        }
        for (int i = 0; i < 37; i++) {
            uint32_t s = hash2(dir, i, p->seed + 535);
            int x = dir * ((dir < 0 ? 256 : 192) + i * 35 + (int)(s % 15));
            if (!land_intersects(p, x, 0, 48, 316)) continue;
            int y = canopy_floor(x, p->seed), h = i == 0 ? 55 : 10 + (int)((s >> 8) % 67);
            int r = i == 0 ? 22 : 6 + (int)((s >> 16) % 18);
            column(p, x - 1, y - h, y - 1, M_PINE);
            column(p, x, y - h, y - 1, M_LEAF);
            for (int side = -1; side <= 1; side += 2) {
                int len = i == 0 ? 23 : 15 + (int)(scramble(s + side) % 26);
                blade(p, x, y - 2, side * len, -len / 2, -len / 3, len / 7, false);
                blade(p, x, y - 3, side * len / 2, -len, side * len / 6, len / 8, false);
            }
            if (h > 17 && (i == 0 || s % 3))
                orchid(p, x, y - h, r, s);
            else {
                for (int j = 0; j < h; j += 5) {
                    int side = (j & 1) ? -1 : 1;
                    blade(p, x, y - j, side * (6 + (h - j) / 4), -6, -4, 3, false);
                }
                oval(p, x, y - h, 2, 5, M_CAP);
            }
        }
    }
}

// An uninterrupted rock rind holds the garden pools in place. Decorations
// use the same ceiling and floor heights as the cavity, across patch edges.
static void grotto(LandPatch *p, int cx, int cy, int w, int h, uint32_t s, bool shrine) {
    if (!land_intersects(p, cx, cy, w + 24, h + 72)) return;
    bool geode = !shrine && cy > 190 && (s >> 16) % 3 == 1;
    bool dry = !shrine && cy > 100 && (s >> 10) % 5 < 2;
    int pond = cy + (dry || geode ? h + 56 : h * 2 / 3);
    int tilt = shrine || cy < 130 ? 0 : (int)((s >> 14) % 67) - 33;
    for (int pass = 0; pass < 2; pass++)
        for (int x = max_i(cx - w, p->x - 19); x <= min_i(cx + w, p->x + CH + 18); x++) {
            float t = (float)(x - cx) / w;
            float r = sqrtf(1 - t * t);
            int level = cy + (int)(t * tilt);
            int top = level - (int)((h + 40 * ridge(x, 43, s) + 9 * ridge(x, 8, s + 1)) * r);
            int bed = level + (int)((h + 28 * ridge(x, 57, s + 2) + 8 * ridge(x, 7, s + 3)) * r);
            uint32_t a = hash2(x, cy, s);
            if (geode) {
                if (pass) continue;
                int tooth = abs(mod(x, 17) - 8);
                int u = top + (int)(r * (3 * tooth + 10 * ridge(x, 21, s)));
                int v = bed - (int)(r * (16 - 2 * tooth + 10 * ridge(x, 29, s + 3)));
                column(p, x, top - 4, bed + 3, M_GLIMMER);
                column(p, x, top - 2, bed + 2, M_NB_ORE);
                column(p, x, top, u, tooth > 4 ? M_AMETHYST : M_QUARTZ);
                column(p, x, v, bed, tooth < 4 ? M_CRYSTAL : M_QUARTZ);
                column(p, x, u + 1, v - 1, M_AIR);
                continue;
            }
            if (!pass) {
                column(p, x, top - 5, bed + 6, M_OBSIDIAN);
                column(p, x, top - 2, top, M_PINE);
                column(p, x, top + 1, bed - 1, M_AIR);
                column(p, x, bed, bed + 3, M_LEAF);
                if (a % 5 < 2) land_set(p, x, top, M_MOSS);
                if (bed > pond && bed > top + 1) {
                    column(p, x, max_i(pond, top + 1), bed - 1, M_WATER);
                    if (a % 21 == 1) land_set(p, x, bed - 1, M_PLANKTON);
                } else
                    land_set(p, x, bed, a % 4 ? M_GRASS : M_MOSS);
                continue;
            }
            int room = min_i(pond, bed) - top;
            if (room > 23 && a % 13 == 0 && (!shrine || abs(x - cx) > 75))
                tassel(p, x, top, 6 + (int)((a >> 8) % (room - 18)), a);
            if (room > 37 && a % 47 == 4) land_set(p, x, top + 15, M_SPORE);
            if (bed >= pond || room < 28) continue;
            if (a % 29 == 2) {
                int n = 5 + (int)((a >> 9) % 13);
                column(p, x, bed - n, bed - 1, M_LEAF);
                orchid(p, x, bed - n, 6 + (int)((a >> 16) % 7), a);
            } else if (a % 13 == 5) {
                int n = 3 + (int)((a >> 9) % 8);
                column(p, x, bed - n, bed - 1, M_MYCO);
                oval(p, x, bed - n, 3 + n / 5, 2, M_CAP);
            } else if (a % 19 == 8)
                land_set(p, x, bed - 1, M_FUNGUS);
        }
}

// The old observatory records an eclipse. Two inclined hoops, small
// satellites and a broken outer dial surround the amber crescent.
static void observatory(LandPatch *p, int cx, int cy, bool buried, uint32_t s) {
    if (!land_intersects(p, cx, cy + 98, 104, 197)) return;
    int direction = (s & 1) ? 1 : -1;
    for (int i = max_i(-90, p->x - cx); i <= min_i(90, p->x + CH - 1 - cx); i++) {
        int x = cx + i, d = abs(i);
        int terrace = cy + 59 + min_i(5, d / 15) * 3;
        int foot = buried ? cy + 167 : canopy_floor(x, p->seed) + 6;
        int pillar = abs(d - 47);
        if (pillar < 8) {
            column(p, x, terrace, foot, pillar < 5 ? M_GLIMMER : M_OBSIDIAN);
            if (pillar == 4) column(p, x, terrace, foot, M_RELIC);
        }
        if (pillar < 14) column(p, x, terrace, terrace + 22 - pillar / 2, M_SKYROCK);
        if (d < 40) column(p, x, terrace, cy + 112 - (int)sqrtf(1600 - d * d), M_GLIMMER);
        column(p, x, terrace, terrace + 10, M_OBSIDIAN);
        column(p, x, terrace, terrace + 1, M_RELIC);
        if (d % 10 == 2) land_set(p, x, terrace + 4, M_SHARD);
        if (d > 54 && d < 70) {
            int top = cy - 23 + (d - 61) * (d - 61) / 2;
            column(p, x, top, terrace - 1, abs(d - 61) < 4 ? M_GLIMMER : M_OBSIDIAN);
            if (d == 61) column(p, x, top, terrace - 1, M_SHARD);
        }
        for (int j = max_i(-72, p->y - cy); j <= min_i(68, p->y + CH - 1 - cy); j++) {
            int r = i * i + j * j, y = cy + j;
            if (r > 55 * 55 && r <= 62 * 62) {
                if (i * direction > 17 && i * direction < 41 && j < 0) continue;
                land_set(p, x, y, r < 57 * 57 || r > 60 * 60 ? M_RELIC : M_OBSIDIAN);
            }
            int a = i * direction - 2 * j, b = 2 * i * direction + j;
            if (abs(a * a + 8 * b * b - 14800) < 950 || abs(b * b + 12 * a * a - 40500) < 1750)
                land_set(p, x, y, M_RELIC);
            if (r <= 21 * 21)
                land_set(p, x, y,
                         (i - 8 * direction) * (i - 8 * direction) + (j + 4) * (j + 4) < 17 * 17 ? M_OBSIDIAN
                                                                                                 : M_OPAL);
        }
    }
    for (int i = 0; i < 24; i++) {
        if (i == 2 || i == 3) continue;
        float angle = i * .26179939f;
        int x = cx + direction * (int)roundf(62 * sinf(angle)), y = cy - (int)roundf(62 * cosf(angle));
        int r = i % 6 == 0 ? 6 : i % 3 == 0 ? 3 : 1;
        oval(p, x, y, r + 1, r + 1, M_OBSIDIAN);
        oval(p, x, y, r, r, r == 6 ? M_CRYSTAL : M_SHARD);
    }
    oval(p, cx + direction * 33, cy - 31, 5, 5, M_AMETHYST);
    oval(p, cx - direction * 32, cy + 26, 3, 3, M_CRYSTAL);
    for (int side = -1; side <= 1; side += 2) {
        for (int j = 0; j < 4; j++) {
            int x = cx + side * (66 + 7 * j);
            tassel(p, x, cy + 79, 9 + (int)(scramble(s + x) % 32), s + x);
        }
        orchid(p, cx + side * 78, cy + 73, 14, s + side);
    }
}

static void caves(LandPatch *p) {
    for (int row = 0; row < 5; row++)
        for (int i = -4; i <= 4; i++) {
            uint32_t s = hash2(i, row, p->seed + 702);
            int x = 297 * i + (int)(s % 169) - 84;
            int y = 176 + 183 * row + (int)((s >> 10) % 117) - 58;
            int w = 55 + (int)((s >> 18) % 97), h = 26 + (int)((s >> 25) % 46);
            if ((row || i) && s % 5 == 0) continue;
            if (row > 1 && i == 0) continue;
            if (row == 0) {
                if (!i) {
                    y = 72;
                    h = 29;
                    w = 109;
                    x /= 2;
                } else
                    y = max_i(y, 172 + abs(i) * 14);
                if (abs(i) > 3) continue;
            }
            if ((row == 4 && abs(i) >= 3) || (row == 3 && abs(i) > 3)) continue;
            if (row > 0 && abs(i) <= 1 && abs(x) < w + 226 && abs(y - 666) < h + 194) continue;
            if (row == 4) y = min_i(y, abs(i) > 1 ? 855 : 899);
            if (row == 3) y = min_i(y, abs(i) > 2 ? 682 : 765);
            if (row == 2 && abs(i) > 3) y = min_i(y, 511);
            grotto(p, x, y, w, h, s, false);
        }
    int x = (int)(p->seed % 99) - 49;
    grotto(p, x, 666, 210, 146, p->seed + 213, true);
    observatory(p, x, 666, true, p->seed + 213);
}

void viridia_generate(LandPatch *p) {
    if (p->y + CH > -120) bedrock(p);
    if (p->y + CH > 12 && p->y < 1100) caves(p);
    if (p->y + CH > 38 && p->y < 506) monazite(p);
    if (p->y < 320) jungle(p);
    int x = (p->seed & 1 ? 1 : -1) * (1023 + (int)(p->seed % 41));
    observatory(p, x, -180, false, p->seed);
    // Roots and leaves are permeable. Keep the walking surface unbroken,
    // and use soft petals instead of hard coral in reach of the robot.
    if (p->y + CH <= -145 || p->y >= 325) return;
    for (int u = p->x; u < p->x + CH; u++) {
        if (abs(u) > 1540 || (u >= -224 && u < 160)) continue;
        int y = canopy_floor(u, p->seed);
        land_set(p, u, y, M_GRASS);
        for (int v = max_i(y - 23, p->y); v < min_i(y, p->y + CH); v++) {
            Cell *c = land_cell(p, u, v);
            if (c->id == M_CORAL) *c = cell(M_CAP);
        }
    }
}
