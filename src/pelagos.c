#include "lands.h"

// Pelagos. Two sheltered shallows give way to a pair of steep-sided sounds.
// Keep each body of water at one level, even across page boundaries.
static float swell(int x, int period, uint32_t seed) {
    int i = (x + 4096) / period;
    float t = ((x + 4096) % period) / (float)period;
    float a = (float)unit(scramble(i + seed)), b = (float)unit(scramble(i + 1 + seed));
    return a + (b - a) * (t * t * (3 - 2 * t)) - .5f;
}
static float cap(float t) { return t * t >= 1 ? 0 : 1 - t * t; }
static int shore(int x, uint32_t seed) {
    int r = abs(x), d = x < 0 ? r - 224 : r - 159;
    if (d <= 0) return 0;
    uint32_t h = scramble(seed + (x < 0));
    float chop = 54 * swell(x, 89, h) + 23 * swell(x, 24, h + 925) + 7 * swell(x, 7, h + 151);
    if (r < 515) {
        float reef = cap((d - 70 - (int)(h % 22)) / 35.f);
        return (int)((98 - 104 * reef + chop) * (1 - cap(d / 48.f)) * (1 - cap((515 - r) / 68.f)));
    }
    int peak = 625 + h % 82, rim = 1210 + (h >> 9) % 115;
    float a = cap((r - peak) / 106.f), b = cap((r - rim) / 151.f);
    return (int)((chop + 123 * swell(x, 140, h + 221) - (175 + h % 98) * a * a -
                  (260 + (int)(h >> 17) % 135) * b * b + 310 * cap((r - 949) / 257.f)) *
                 (1 - cap((r - 515) / 59.f)));
}

// Three scales of erosion open galleries along the folded beds. Evaluate
// noise by lattice cell so the page origin never affects the result.
static void erosion(const LandPatch *p, float *out, int w, int h, uint32_t salt) {
    for (int gy = (int)div_floor(p->y, h); gy * h < p->y + CH; gy++)
        for (int gx = (int)div_floor(p->x, w); gx * w < p->x + CH; gx++) {
            float a = unit(hash2(gx, gy, p->seed + salt)) - .5f;
            float b = unit(hash2(gx + 1, gy, p->seed + salt)) - .5f;
            float c = unit(hash2(gx, gy + 1, p->seed + salt)) - .5f;
            float d = unit(hash2(gx + 1, gy + 1, p->seed + salt)) - .5f;
            int u = gx * w - p->x, v = gy * h - p->y;
            for (int j = max_i(v, 0); j < min_i(CH, v + h); j++) {
                float t = (j - v) / (float)h;
                t = t * t * (3 - 2 * t);
                float l = a + (c - a) * t, r = b + (d - b) * t;
                for (int i = max_i(u, 0); i < min_i(CH, u + w); i++) {
                    float f = (i - u) / (float)w;
                    out[j * CH + i] = l + (r - l) * (f * f * (3 - 2 * f));
                }
            }
        }
}

static Id mineral(int x, int y, uint32_t seed) {
    static const Id ores[] = {M_TI_ORE, M_LI_ORE, M_CO_ORE, M_MO_ORE, M_NI_ORE, M_MN_ORE,
                              M_CU_ORE, M_AU_ORE, M_ZR_ORE, M_IR_ORE, M_OS_ORE, M_TA_ORE};
    return ores[hash2(x / 280, y / 160, seed) % (y > 570 ? 12 : 8)];
}

static void seabed(LandPatch *p) {
    uint32_t s = p->seed;
    if (p->y + CH < -510 || p->y > 1200) return;
    float a[AREA], b[AREA], c[AREA];
    erosion(p, a, 91, 54, 4741);
    erosion(p, b, 39, 23, 7943);
    erosion(p, c, 10, 7, 1436);
    for (int x = p->x; x < p->x + CH; x++) {
        float arc = cap(x / 1540.f);
        if (!arc) continue;
        float chop = 59 * swell(x, 125, s + 221) + 20 * swell(x, 23, s + 814) + 7 * swell(x, 6, s + 35);
        int floor = 325 + (int)(sqrtf(arc) * (825 + chop));
        int top = shore(x, s);
        if (abs(x) > 1350) top += (int)((325 + chop - top) * (1 - cap((abs(x) - 1350) / 190.f)));
        int tide = abs(x) < 515 ? 12 : abs(x) < 1260 ? 49 : top;
        int first = max_i(p->y, min_i(tide, top)), last = min_i(p->y + CH, floor);
        float fold = 94 * swell(x, 144, s + 937) + 35 * swell(x, 79, s + 328) + chop * .6f;
        for (int y = first; y < last; y++) {
            int k = (y - p->y) * CH + x - p->x, z = y - top;
            float wave = a[k] + .47f * b[k] + .19f * c[k];
            int band = mod(y + (int)(fold + wave * 58 + b[k] * 12), 127);
            Id m;
            if (x >= -224 && x < 160 && y <= 12) m = !y ? M_GRASS : y < 4 ? M_LIME_ROCK : M_STONE;
            else if (z < 0) m = M_WATER;
            else if (z < 10 + 6 * b[k]) {
                if (z < 2) m = y < tide ? M_LEAF : M_PINE;
                else m = z < 4 + 3 * c[k] ? M_LIME_ROCK : M_STONE;
            } else if (z > 47 && floor - y > 44 && wave > .33f) m = M_AIR;
            else if (z > 25 && (wave < -.39f || (band > 61 && band < 73 && b[k] > .21f)))
                m = mineral(x, y, s);
            else if (wave > .297f && z > 40) m = c[k] > .22f ? M_CRYSTAL : M_PINE;
            else if (wave < -.29f) m = band < 19 ? M_LIME_ROCK : M_SKYROCK;
            else if (b[k] > .21f) m = band > 78 ? M_STONE : M_GNEISS;
            else if (band < 3) m = b[k] > 0 ? M_PINE : M_GLIMMER;
            else if (band < 31) m = a[k] > .03f ? M_BASALT : M_GLIMMER;
            else if (band < 64) m = M_DEEPSTONE;
            else if (band < 83) m = b[k] < 0 ? M_OBSIDIAN : M_SKYROCK;
            else if (band < 90) m = M_BASALT;
            else m = b[k] < -.13f ? M_SHALE : M_OBSIDIAN;
            p->cells[k] = heated(m, 19);
        }
    }
}
// Two pearl-bearing seams. Each has an uninterrupted 17-cell heart across
// 721 columns, for at least 24,514 cells in reach of the landing-site bores.
static void pearls(LandPatch *p) {
    if (!land_intersects(p, 0, 270, 466, 230)) return;
    for (int k = 0; k < 2; k++) {
        uint32_t s = p->seed + 83421 * k;
        for (int x = max_i(-460, p->x); x < min_i(461, p->x + CH); x++) {
            int cy = 188 + k * 172 +
                     (int)(78 * swell(x, 159, s) + 28 * swell(x, 68, s + 64) + 12 * swell(x, 19, s + 175));
            float taper = cap(max_i(0, abs(x) - 360) / 100.f);
            int w = (int)(taper * (10 + 12 * swell(x, 89, s + 32) + 7 * swell(x, 17, s + 544)));
            if (!w && abs(x) > 360) continue;
            w = max_i(w, abs(x) <= 360 ? 8 : 1);
            int rim = (int)(7 * swell(x, 6, s + 72) + 14 * swell(x, 49, s + 852));
            for (int y = max_i(cy - w - 14, p->y); y <= min_i(cy + w + 14, p->y + CH - 1); y++) {
                int d = abs(y - cy);
                if (d <= w || (rim > 0 && d > w + 4 && d <= w + 4 + rim)) {
                    Id m = d <= 8 || hash2(x, y, s) % 5 ? M_PT_ORE : M_GNEISS;
                    p->cells[(y - p->y) * CH + x - p->x] = heated(m, 19);
                }
            }
        }
    }
}

static void stone(LandPatch *p, int x, int y, Id m) {
    Cell *v = land_cell(p, x, y);
    if (v) *v = heated(m, 19);
}
static void bead(LandPatch *p, int x, int y, int r, Id m) {
    if (!land_intersects(p, x, y, r, r)) return;
    for (int i = -r; i <= r; i++)
        for (int j = -r; j <= r; j++)
            if (i * i + j * j <= r * r + r / 2) stone(p, x + i, y + j, m);
}

// A sea fan divides into smaller and smaller upward-curving antlers.
// On land, individual polyps look like little chains of lanterns.
static void antler(LandPatch *p, int x, int y, int dx, int h, int depth, uint32_t seed, bool blue) {
    int w = depth + 1;
    if (!depth && !land_intersects(p, x + dx / 2, y - h / 2, abs(dx) / 2 + w + 3, h / 2 + w + 3)) return;
    for (int i = 0; i <= h; i++) {
        int u = x + (int)(dx * (float)(i * (2 * h - i)) / (h * h));
        int r = w - (i > h / 2);
        Id m = blue ? (depth ? M_PINE : M_LEAF) : (depth > 1 ? M_GRANITE : M_CORAL);
        bead(p, u, y - i, r, m);
        if (depth) bead(p, u - 1, y - i, r / 2, blue ? M_CRYSTAL : M_CORAL);
        if (i > 2 && i % 5 == 1) bead(p, u + (i % 2 ? 1 : -1) * r, y - i, 1, blue ? M_CRYSTAL : M_PETAL);
    }
    if (!depth) {
        bead(p, x + dx, y - h, 2, blue ? M_CRYSTAL : M_PETAL);
        return;
    }
    int span = h * 3 / 5 + (int)(seed % 5) - 2;
    int length = h * 3 / 4;
    for (int side = -1; side <= 1; side++) {
        uint32_t q = scramble(seed + side);
        int offset = side * span + dx / 4 + (int)(q % 5) - 2;
        antler(p, x + dx, y - h, offset, max_i(4, length + (int)((q >> 7) % 7) - 3), depth - 1, q, blue);
    }
}

static void garden(LandPatch *p) {
    if (p->y > 440 || p->y + CH < -620 || !land_intersects(p, 0, -90, 1430, 530)) return;
    for (int side = -1; side <= 1; side += 2) {
        int edge = side < 0 ? -224 : 159;
        uint32_t h = scramble(p->seed + (side < 0));
        int island = edge + side * (70 + (int)(h % 22));
        if (land_intersects(p, island, 0, 115, 206)) {
            antler(p, island, shore(island, p->seed) + 4, side * 9, 32 + h % 5, 3, h, false);
            int x = island + side * 20;
            antler(p, x, shore(x, p->seed) + 3, side * 11, 27, 2, scramble(h), true);
        }
        // A mix of thick seagrass and stands of branched coral.
        for (int i = max_i(p->x - 68, -1340); i < p->x + CH + 68 && i < 1340; i++) {
            if ((i - edge) * side < 39) continue;
            uint32_t a = scramble(i + p->seed + 1759);
            if (a % 6) continue;
            int y = shore(i, p->seed);
            if (y < p->y - 8 || y > p->y + CH + 104) continue;
            if (a % 54 == 0 && abs(i - island) > 65 && abs(i - edge) > 68) {
                antler(p, i, y + 3, (int)(a >> 20) % 17 - 8, 14 + (a >> 6) % 15, 2, a, (a >> 16) & 1);
            } else {
                if (!land_intersects(p, i, y - 22, 14, 26)) continue;
                int hgt = 6 + (a >> 8) % 31;
                float wave = .21f * (i % 47);
                for (int j = 0; j < hgt; j++) {
                    int x = i + (int)(j * .23f * sinf(wave + j * .13f));
                    stone(p, x, y - j, M_PINE);
                    stone(p, x + 1, y - j, j + 4 < hgt ? M_LEAF : M_GRASS);
                    if (j % 3 == 0) stone(p, x + (j % 2 ? 2 : -1), y - j, M_LEAF);
                }
                if ((a >> 12) % 3 == 1)
                    bead(p, i + (int)(hgt * .23f * sinf(wave + hgt * .13f)), y - hgt, 2,
                         (a >> 21) & 1 ? M_PETAL : M_CRYSTAL);
            }
        }
    }
}

static void tendril(LandPatch *p, int x, int y, int len, int drift, uint32_t h, Id m) {
    if (!land_intersects(p, x, y + len / 2, abs(drift) + 15, len / 2 + 5)) return;
    for (int i = 0; i < len; i++) {
        float t = i / (float)len;
        int u = x + (int)(t * (drift + 10 * sinf(i * .094f + .37f * (h % 17))));
        stone(p, u, y + i, M_PINE);
        stone(p, u + 1, y + i, m);
        if (i % 13 == 0 || i == len - 1)
            bead(p, u, y + i, i == len - 1 ? 3 : 2, m == M_CORAL ? M_PETAL : M_CRYSTAL);
    }
}

// Each medusa carries a sealed sea inside its bell. The shell breaks open
// if mined, releasing real water into the lagoons below.
static void medusa(LandPatch *p, int cx, int cy, int r, uint32_t h) {
    if (!land_intersects(p, cx, cy + r / 2, r + 52, r * 2 + 15)) return;
    for (int x = max_i(cx - r, p->x); x < min_i(cx + r + 1, p->x + CH); x++) {
        float u = (x - cx) / (float)r;
        int dome = (int)(r * .64f * sqrtf(cap(u)));
        int skirt = (int)(r * .103f * cap(u) + r * .072f * cosf(u * 15.708f));
        for (int y = max_i(p->y, cy - dome); y <= min_i(p->y + CH - 1, cy + skirt + 6); y++) {
            int a = y - cy + dome, b = skirt + cy + 6 - y;
            Id m = M_WATER;
            if (b <= 1) m = M_CRYSTAL;
            else if (b < 5) m = M_PINE;
            else if (b < 8 || r - abs(x - cx) <= 4) m = M_CORAL;
            else if (a < 2) m = M_CRYSTAL;
            else if (a < 6) m = M_LEAF;
            else if (a < 9 || fabsf(cosf(11 * u + (cy - y) * u * .043f)) > .994f) m = M_GRASS;
            stone(p, x, y, m);
        }
    }
    for (int i = -4; i <= 4; i++) {
        uint32_t q = scramble(h + i);
        int x = cx + i * r / 5;
        int length = r * (74 + (int)(q % 79) - abs(i) * 9) / 100;
        tendril(p, x, cy - r / 15, length, i * r / 14 + (int)((q >> 12) % 21) - 10, q,
                i % 2 ? M_CORAL : M_LEAF);
    }
}

static void flotilla(LandPatch *p) {
    if (p->y > 0) return;
    for (int side = -1; side <= 1; side += 2) {
        uint32_t s = scramble(p->seed + side * 23);
        medusa(p, side * (385 + (int)(s % 46)), -155 - (int)(s >> 12) % 71, 68 + s % 19, s);
        medusa(p, side * (332 + (int)(s % 73)), -430 - (int)(s >> 12) % 114, 38 + s % 27, s + 1);
        medusa(p, side * (872 + (int)(s % 172)), -378 - (int)(s >> 11) % 167, 136 + s % 57, s + 2);
        medusa(p, side * (624 + (int)(s % 80)), -733 + (int)(s >> 14) % 108, 89 + s % 24, s + 3);
        medusa(p, side * (1190 + (int)(s % 134)), -658 - (int)(s >> 13) % 127, 57 + s % 21, s + 4);
    }
}

static void cavern_limits(int x, uint32_t s, int *arch, int *bed) {
    float t = sqrtf(cap((x + 29) / 177.f));
    float ripple = 19 * swell(x, 51, s + 91) + 10 * swell(x, 11, s + 48);
    *arch = max_i(18, 64 + (int)(t * (ripple - 37)));
    *bed = 64 + (int)(t * (42 + 21 * swell(x, 61, s + 45) + 6 * swell(x, 9, s + 11)));
}

// The first grotto sits below the entire workshop, with its own freshwater
// pool. Give it a continuous rock lip, even where a gallery crosses it.
static void grotto(LandPatch *p) {
    if (!land_intersects(p, -29, 69, 185, 65)) return;
    uint32_t s = p->seed;
    for (int x = max_i(p->x, -206); x < min_i(p->x + CH, 149); x++) {
        int arch, bed;
        cavern_limits(x, s, &arch, &bed);
        int lip = 9;
        for (int y = max_i(p->y, arch - lip); y <= min_i(p->y + CH - 1, bed + lip); y++) {
            int d = min_i(y - arch, bed - y);
            Id m = d >= 0 ? (y < 73 ? M_AIR : M_WATER) : d == -1 ? M_LEAF : d > -5 ? M_PINE : M_GNEISS;
            if (y >= 13) stone(p, x, y, m);
        }
    }
    for (int x = -172; x <= 118; x += 7) {
        uint32_t h = scramble(s + x);
        int arch, bed;
        cavern_limits(x, s, &arch, &bed);
        if (h % 3)
            tendril(p, x, arch - 2, 6 + (h >> 12) % 23, (int)(h >> 6) % 10 - 5, h, h % 5 ? M_LEAF : M_CORAL);
        if (abs(x + 25) > 51 && h % 5 == 1)
            antler(p, x, bed + 3, (int)(h >> 8) % 9 - 4, 9 + (h >> 13) % 8, 1, h, (h >> 19) & 1);
    }
    // The open shell and its pearl, nested in fluted lips.
    int cx = -25 + (int)(s % 29) - 14;
    if (!land_intersects(p, cx, 78, 50, 39)) return;
    for (int i = -5; i <= 5; i++) {
        float a = i * .237f;
        for (int d = 4; d <= 47; d++) {
            int x = cx + (int)(sinf(a) * d), y = 97 - (int)(cosf(a) * d);
            int w = 1 + d / 9;
            bead(p, x, y, w, M_GRANITE);
            bead(p, x, y, w - 1, i % 2 ? M_CORAL : M_PETAL);
        }
    }
    for (int i = -48; i <= 48; i++) {
        float t = i / 48.f;
        int rim = 93 - (int)(t * t * 16), bottom = 107 - (int)(t * t * 26) - abs(i % 11) / 3;
        for (int y = rim; y <= bottom; y++)
            stone(p, cx + i, y,
                  y == rim         ? M_PETAL
                  : y < rim + 4    ? M_CORAL
                  : y > bottom - 2 ? M_MARBLE
                                   : M_GRANITE);
    }
    bead(p, cx, 75, 16, M_QUARTZ);
    bead(p, cx, 74, 14, M_PT_ORE);
    bead(p, cx - 5, 69, 5, M_DIAMOND);
    bead(p, cx + 3, 66, 2, M_CRYSTAL);
}

// Broken moon gates on the beds of the two deep sounds. Both ends of the
// arch descend into the seabed. A diver can breach the inlay for the gold.
static void gate(LandPatch *p, int side) {
    uint32_t s = scramble(p->seed + side * 272);
    int cx = side * (910 + (int)(s % 92)), cy = 175 + s % 36;
    if (!land_intersects(p, cx, cy + 55, 145, 202)) return;
    int crack = (int)(s % 87) - 43;
    for (int x = max_i(cx - 128, p->x); x < min_i(cx + 129, p->x + CH); x++) {
        int u = x - cx, dx = abs(u);
        int shore_base = max_i(cy + 54, shore(x, p->seed) + 18);
        for (int y = max_i(cy - 128, p->y); y < min_i(cy + 233, p->y + CH); y++) {
            int v = y - cy;
            int r = (int)sqrtf((float)(u * u + v * v));
            Id m;
            if (v >= 0 && dx >= 66 && dx < 103) {
                if (y > shore_base) continue;
                if (v < 10 || v % 65 < 4 || y > shore_base - 4) m = v % 5 == 0 ? M_SHARD : M_LIME_ROCK;
                else
                    m = dx < 73 || dx >= 96    ? M_GNEISS
                        : dx == 74 || dx == 95 ? M_RELIC
                        : dx % 5               ? M_SKYROCK
                                               : M_STONE;
            } else if (v < 0 && r >= 69 && r <= 100) {
                if (abs(u - crack + v / 6) < 5 + swell(y, 6, s) * 7) continue;
                m = r < 72 || r > 97   ? M_MARBLE
                    : r == 76          ? M_CRYSTAL
                    : r > 84 && r < 89 ? M_RELIC
                                       : M_DEEPSTONE;
                if ((u + v / 3) % 14 == 0) m = M_STONE;
            } else if (r >= 51 && r < 55) m = M_RELIC;
            else if (r == 46) m = M_CRYSTAL;
            else if (r + dx < 30) m = r + dx < 14 ? M_SHARD : M_AU_ORE;
            else continue;
            stone(p, x, y, m);
        }
    }
    for (int i = -4; i <= 4; i++) {
        float t = i * .392699f;
        int x = cx + (int)(84 * sinf(t)), y = cy - (int)(84 * cosf(t));
        if (abs(x - cx - crack + (y - cy) / 6) < 13) continue;
        bead(p, x, y, 9, M_RELIC);
        bead(p, x, y, 6, M_DEEPSTONE);
        bead(p, x, y, 4, i % 2 ? M_CRYSTAL : M_OPAL);
        if (i % 2) tendril(p, x, y + 13, 25 + scramble(s + i) % 35, i * 2, s + i, M_LEAF);
    }
}

// Concentric chambers of a giant ammonite. Radius grows by one pitch in a
// full turn. Curved radial walls separate the chambers and enclose brine.
static void fossil(LandPatch *p, int cx, int cy, int size, int side) {
    if (!land_intersects(p, cx, cy, size, size)) return;
    const float tau = 6.2831853f;
    for (int y = max_i(cy - size, p->y); y <= min_i(cy + size, p->y + CH - 1); y++) {
        for (int x = max_i(cx - size, p->x); x <= min_i(cx + size, p->x + CH - 1); x++) {
            int u = (x - cx) * side, v = y - cy;
            float r = sqrtf((float)(u * u + v * v)) / size;
            if (r > 1) continue;
            float phase = atan2f(v, u) / tau + .5f;
            float turn = 3 * r - phase;
            int end = u + size * 5 / 6;
            int mouth = end * end + v * v;
            if (turn > 2 && mouth > size * size / 36) continue;
            float f = turn - floorf(turn);
            float rib = phase * 17 + f * (1 - f) * 1.7f;
            rib -= floorf(rib);
            Id m;
            if (turn > 2 && mouth > (size / 6 - 4) * (size / 6 - 4)) m = M_QUARTZ;
            else if (r < .10f) m = r < .07f ? M_OPAL : M_AU_ORE;
            else if (f < .08f || f > .93f) m = M_QUARTZ;
            else if (f < .11f) m = M_CRYSTAL;
            else if (f < .19f || f > .83f) m = M_GRANITE;
            else if (rib < .12f) m = M_LIME_ROCK;
            else if (rib < .19f) m = M_SKYROCK;
            else if (rib < .3f && f > .63f) m = M_IR_ORE;
            else m = M_BRINE;
            stone(p, x, y, m);
        }
    }
}

void pelagos_generate(LandPatch *p) {
    int face = p->seed % 2 ? 1 : -1;
    int cx = face * (int)(p->seed % 281), radius = 224 + p->seed % 41;
    // Everything inside two full turns belongs to the fossil. Skip the
    // entire rock pass when all four corners lie within that radius.
    int dx = abs(p->x + CH / 2 - cx) + CH / 2;
    int dy = abs(p->y + CH / 2 - 736) + CH / 2;
    if (9 * (dx * dx + dy * dy) <= 4 * radius * radius) {
        fossil(p, cx, 736, radius, face);
        return;
    }
    seabed(p);
    gate(p, 1);
    gate(p, -1);
    fossil(p, cx, 736, radius, face);
    fossil(p, -42 + (int)(p->seed % 89), 274, 61, -face);
    garden(p);
    flotilla(p);
    grotto(p);
    pearls(p);
}
