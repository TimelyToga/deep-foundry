#include "world.h"
#include "relay.h"
#include "belt_world.h"
#include "lands.h"

const int depths[TIERS] = {0, 180, 420, 760, 1160, 1660, 2240, 2880};
const char *strata[TIERS] = {"VERDANT REACH", "SILT CANYONS", "FROSTGLASS",  "THE FEN",
                             "EMBER MANTLE",  "LUMEN ABYSS",  "RIFTED CORE", "EVENT HORIZON"};
const char *biomes[BIOMES] = {"The Garden", "Glass Dunes", "Blue Tundra", "The Murk",
                              "Cinderfall", "Aster Reef",  "Sky Crown",   "Old Orbit"};

int layer(Pos y) {
    for (int i = 1; i < TIERS; i++)
        if (y < depths[i]) return i - 1;
    return TIERS - 1;
}
int ambient(Pos y) {
    if (y < 0) return 13;
    static const int base[] = {19, 24, 48, 104, 211, 326, 580, 980};
    int l = layer(y);
    return base[l] + (l > 2 && l < 7 ? (int)((y - depths[l]) * 150 / (depths[l + 1] - depths[l] + 1)) : 0);
}

// Each formation has a world-space anchor. Only clip the final brush strokes,
// so branches, faults and structures cross chunk boundaries in either direction.
typedef struct {
    Pos x, y;
    uint32_t seed;
    Cell *cells;
} Patch;
static bool touches(Patch *p, Pos x, Pos y, int rx, int ry) {
    return x + rx >= p->x && x - rx < p->x + CH && y + ry >= p->y && y - ry < p->y + CH;
}
static inline void set(Patch *p, Pos x, Pos y, Id m) {
    if ((uint64_t)(x - p->x) < CH && (uint64_t)(y - p->y) < CH) p->cells[index_in(x, y)] = cell(m);
}
static void span(Patch *p, Pos x, Pos y, Pos end, Id m) {
    if (x < p->x || x >= p->x + CH) return;
    if (y < p->y) y = p->y;
    if (end >= p->y + CH) end = p->y + CH - 1;
    for (; y <= end; y++) p->cells[index_in(x, y)] = cell(m);
}
static void brush(Patch *p, Pos x, Pos y, int r, Id m) {
    for (int i = -r; i <= r; i++) {
        int h = r - abs(i) / 2;
        span(p, x + i, y - h, y + h, m);
    }
}
static double smooth(double t) {
    return t * t * (3. - 2. * t);
}
static double ridge(Pos x, int period, uint32_t seed) {
    Pos i = div_floor(x, period);
    double t = smooth((double)(x - i * period) / period);
    return (1. - t) * unit(hash2(i, 0, seed)) + t * unit(hash2(i + 1, 0, seed)) - .5;
}
int biome(uint32_t seed, Pos x) {
    Pos b = div_floor(x + 384, 768);
    if (!b) return GARDEN;
    // The first seven regions on either side visit every climate.
    if (b >= -7 && b <= 7) return 1 + mod(b * (b > 0 ? 3 : 2) + (seed % 7), 7);
    return hash2(b, 191, seed) % BIOMES;
}
int surface(uint32_t seed, Pos x) {
    if (x >= -115 && x <= 183) return 0;
    int b = biome(seed, x);
    double a = ridge(x, 185, seed + 11) * 33 + ridge(x, 41, seed + 12) * 15 + ridge(x, 8, seed + 13) * 4;
    double shape = 0;
    switch (b) {
    case DUNES:
        shape = 12 + ridge(x, 77, seed + 81) * 29;
        break;
    case FROST:
        shape = -22 + ridge(x, 44, seed + 82) * 31;
        break;
    case FEN:
        shape = 12 - a * .72;
        break;
    case REEF:
        shape = 19 - a * .5 + ridge(x, 51, seed + 83) * 55;
        break;
    case CINDER:
        shape = -15 + ridge(x, 89, seed + 84) * 90;
        break;
    case SPIRES:
        shape = -86 * clamp(ridge(x, 44, seed + 85) * 2.9, 0, 1);
        break;
    case RUINS:
        shape = round(a / 9) * 9 - a;
        break;
    }
    int rim = abs(mod(x, 768) - 384);
    double h = a + shape * smooth(min_i(52, rim) / 52.);
    if (x >= -194 && x <= 262) h *= smooth((x < 0 ? -115 - x : x - 183) / 79.);
    return (int)round(h);
}

// Interpolate noise one lattice square at a time. Only the small distances
// inside the square are floating point, even near the coordinate limits.
static void field(Patch *p, float *out, int sx, int sy, uint32_t salt) {
    for (Pos gy = div_floor(p->y, sy); gy * sy < p->y + CH; gy++) {
        for (Pos gx = div_floor(p->x, sx); gx * sx < p->x + CH; gx++) {
            float v[2][2];
            for (int j = 0; j <= 1; j++)
                for (int i = 0; i <= 1; i++) v[j][i] = (float)unit(hash2(gx + i, gy + j, p->seed + salt));
            int x0 = (int)(gx * sx - p->x), y0 = (int)(gy * sy - p->y);
            for (int y = max_i(0, y0); y < min_i(CH, y0 + sy); y++) {
                float t = (float)smooth((y - y0) / (double)sy);
                float a = v[0][0] + t * (v[1][0] - v[0][0]);
                float b = v[0][1] + t * (v[1][1] - v[0][1]);
                for (int x = max_i(0, x0); x < min_i(CH, x0 + sx); x++)
                    out[y * CH + x] = a + (b - a) * (float)smooth((x - x0) / (double)sx);
            }
        }
    }
}
static const Id beds[][5] = {{M_STONE, M_STONE, M_LIME_ROCK, M_SOIL, M_SANDSTONE},
                             {M_SHALE, M_GNEISS, M_MARBLE, M_SANDSTONE, M_LIME_ROCK},
                             {M_GNEISS, M_GRANITE, M_MARBLE, M_PERMAFROST, M_ICE},
                             {M_BASALT, M_OBSIDIAN, M_GRANITE, M_SHALE, M_PITCH},
                             {M_GLIMMER, M_BASALT, M_GRANITE, M_OBSIDIAN, M_GLIMMER},
                             {M_DEEPSTONE, M_GLIMMER, M_GNEISS, M_OBSIDIAN, M_ECHO},
                             {M_CORESTONE, M_DEEPSTONE, M_BASALT, M_OBSIDIAN, M_CORESTONE},
                             {M_RIFTSTONE, M_CORESTONE, M_DEEPSTONE, M_OBSIDIAN, M_RIFTSTONE},
                             {M_GLIMMER, M_RIFTSTONE, M_ECHO, M_GLIMMER, M_SKYROCK},
                             {M_RIFTSTONE, M_DEEPSTONE, M_STASIS, M_CRYO_ICE, M_OBSIDIAN},
                             {M_CORESTONE, M_OBSIDIAN, M_RIFTSTONE, M_BASALT, M_CORE},
                             {M_OBSIDIAN, M_RIFTSTONE, M_SKYROCK, M_DEEPSTONE, M_GLIMMER}};
static int province(uint32_t seed, Pos x, Pos y) {
    return y < 3200 ? layer(y) : 7 + hash2(div_floor(x, 576), div_floor(y, 416), seed + 821) % 5;
}
static Id topsoil(int b, int z, int thick) {
    switch (b) {
    case DUNES:
        return z < thick ? M_SAND : M_SANDSTONE;
    case FROST:
        return z < 3 ? M_SNOW : z < thick ? M_ICE : M_PERMAFROST;
    case FEN:
        return !z ? M_BOG : z < thick ? M_PEAT : M_CLAY;
    case REEF:
        return z < thick ? M_SAND : M_LIME_ROCK;
    case SPIRES:
        return z ? M_SKYROCK : M_MOSS;
    case RUINS:
        return z < 4 ? M_GRAVEL : M_CONCRETE;
    case CINDER:
        return z < 4 ? M_ASH : M_BASALT;
    default:
        return z == 0 ? M_GRASS : z < thick ? M_SOIL : z < thick + 3 ? M_SILT : M_SOIL;
    }
}
static void ground(Patch *p) {
    float a[AREA], b[AREA], f[AREA];
    field(p, a, 83, 49, 13);
    field(p, b, 26, 17, 214);
    field(p, f, 7, 5, 367);
    for (int i = 0; i < CH; i++) {
        Pos x = p->x + i;
        int sy = surface(p->seed, x), region = biome(p->seed, x);
        int fold = (int)(ridge(x, 77, p->seed + 303) * 28 + ridge(x, 17, p->seed + 304) * 7);
        for (int j = 0; j < CH; j++) {
            Pos y = p->y + j;
            int k = j * CH + i;
            float twist = (a[k] - .5f) * 25 + (b[k] - .5f) * 14 + (f[k] - .5f) * 5;
            Pos z = y - sy;
            int thick = 9 + (int)(twist * .4f);
            Id id;
            if (z < 0)
                id = region == REEF && y >= 0 ? M_WATER : M_AIR;
            else if (z < 24 + twist * .72f)
                id = topsoil(region, (int)z, thick);
            else {
                int l = province(p->seed, x + (int)(twist * 4), y + (int)twist);
                int stripe = mod(y + fold + (int)twist, 53);
                double mix = a[k] * .52 + b[k] * .35 + f[k] * .13;
                int band = mix < .28 ? 4 : mix > .74 ? 3 : mix < .46 ? 1 : 0;
                if (stripe < 2 || (stripe > 5 && stripe < 13 && b[k] > .48)) band = 2;
                id = beds[l][band];
                if (z > 76 && y > 116 && (mix > .704 || (a[k] > .53 && fabs(b[k] + f[k] * .25 - .60) < .066)))
                    id = M_AIR;
            }
            p->cells[k] = cell(id);
        }
    }
    // Deep faults meander between neighbouring strata. Some widen to shafts.
    for (Pos g = div_floor(p->x - 158, 386); g * 386 < p->x + CH + 158; g++) {
        for (int j = 0; j < CH; j++) {
            Pos y = p->y + j;
            uint32_t h = hash2(g, 0, p->seed + 914);
            if (y < 120 + (int)(h % 133)) continue;
            int width = (int)(ridge(y, 203, h + 1) * 36 + ridge(y, 39, h + 2) * 8 + 11);
            if (width < 1) continue;
            Pos cx = g * 386 +
                     (int)(ridge(y, 351, h + 3) * 163 + ridge(y, 63, h + 4) * 47 + ridge(y, 11, h + 5) * 9);
            int d = (int)(cx - p->x);
            for (int i = max_i(0, d - width); i <= min_i(CH - 1, d + width); i++)
                p->cells[j * CH + i] = cell(M_AIR);
        }
    }
}

typedef struct {
    Pos x, y;
    int rx, ry;
    Id id;
} Lode;
static const Lode landmarks[] = {
    {-64, 18, 17, 11, M_CU_ORE},      {-28, 22, 13, 11, M_SN_ORE},     {52, 25, 17, 12, M_COAL_SEAM},
    {101, 9, 20, 6, M_SAND},          {-107, 12, 17, 8, M_CLAY},       {78, 42, 13, 9, M_QUARTZ},
    {9, 39, 19, 8, M_LIME_ROCK},      {-15, 84, 23, 14, M_GRAVEL},     {-336, 61, 45, 20, M_SAND},
    {323, 42, 40, 19, M_SAND},        {-270, 38, 32, 15, M_CLAY},      {283, 105, 34, 16, M_CLAY},
    {90, 238, 24, 18, M_FE_ORE},      {-108, 292, 24, 16, M_ZN_ORE},   {204, 327, 26, 14, M_QUARTZ},
    {-265, 231, 29, 20, M_COAL_SEAM}, {-17, 364, 27, 14, M_SULFUR},    {-330, 324, 28, 19, M_OIL},
    {-137, 510, 22, 17, M_AU_ORE},    {148, 486, 24, 18, M_LI_ORE},    {-32, 568, 23, 17, M_SI_ORE},
    {-214, 645, 20, 16, M_PB_ORE},    {52, 687, 22, 15, M_AG_ORE},     {261, 603, 24, 16, M_MG_ORE},
    {20, 462, 31, 20, M_ICE},         {-90, 693, 25, 18, M_SALT},      {-281, 490, 27, 17, M_CRYSTAL},
    {112, 845, 22, 19, M_NI_ORE},     {-136, 830, 22, 17, M_AL_ORE},   {-43, 924, 20, 19, M_CO_ORE},
    {221, 1058, 21, 18, M_CR_ORE},    {-166, 1090, 19, 17, M_MN_ORE},  {80, 999, 32, 19, M_OIL},
    {-108, 1260, 21, 17, M_W_ORE},    {118, 1236, 24, 18, M_TI_ORE},   {63, 1433, 21, 17, M_PT_ORE},
    {-62, 1516, 24, 18, M_ND_ORE},    {199, 1330, 23, 17, M_MO_ORE},   {-207, 1376, 25, 19, M_V_ORE},
    {-25, 1337, 34, 22, M_LAVA},      {135, 1780, 25, 18, M_NB_ORE},   {-124, 1762, 23, 16, M_ZR_ORE},
    {-38, 1853, 21, 15, M_IR_ORE},    {83, 1944, 21, 17, M_OS_ORE},    {-86, 2017, 23, 16, M_TA_ORE},
    {169, 2098, 25, 18, M_STASIS},    {-183, 2140, 22, 16, M_ECHO},    {-83, 2305, 23, 17, M_AX_ORE},
    {174, 2378, 22, 19, M_SOL_ORE},   {-176, 2482, 22, 17, M_UMB_ORE}, {12, 2400, 27, 19, M_CORE},
    {23, 2670, 24, 19, M_STARDUST},   {75, 2975, 29, 19, M_AE_ORE},    {345, 133, 23, 15, M_SN_ORE},
    {-328, 138, 27, 14, M_CU_ORE}};
// Seed-independent survey marks for the field guide. These describe the
// original planet, so a mined-out site stays in the same place on the map.
bool terrain_source(Id id, Point *out) {
    if (!out) return false;
    if (id == M_COAL) id = M_COAL_SEAM;
    static const struct {
        Id id;
        Point site;
    } surface_sites[] = {
        {M_WOOD, {-95, -4}}, {M_RESIN_WOOD, {-141, -7}}, {M_LEAF, {-121, -72}},
        {M_MOSS, {-139, -68}}, {M_PETAL, {-100, -35}}, {M_BARK, {-95, -13}},
        {M_WATER, {149, 4}}, {M_CRYSTAL, {104, 94}}, {M_SHARD, {-225, 154}}
    };
    for (int i = 0; i < COUNT(surface_sites); i++) {
        if (surface_sites[i].id == id) {
            *out = surface_sites[i].site;
            return true;
        }
    }
    for (int i = 0; i < COUNT(landmarks); i++) {
        if (landmarks[i].id == id) {
            *out = (Point){landmarks[i].x, landmarks[i].y};
            return true;
        }
    }
    return false;
}

// Each lens has a continuous centre, two tapering tails and fractured edges.
static void lode(Patch *p, Lode v, uint32_t h, bool required) {
    if (!touches(p, v.x, v.y, v.rx + 6, v.ry * 2 + 6)) return;
    int slope = (int)(h % 9) - 4;
    for (int i = -v.rx - 4; i <= v.rx + 4; i++) {
        Pos x = v.x + i;
        if (x < p->x || x >= p->x + CH) continue;
        int mid = i * slope * v.ry / (6 * v.rx) + (int)(ridge(x, 7, h + 1) * 4);
        int half = (int)(v.ry * (1. - .86 * i * i / (v.rx * v.rx)));
        int lo = mid - half + (int)(ridge(x, 4, h + 2) * 7);
        int hi = mid + half + (int)(ridge(x, 5, h + 3) * 7);
        for (int j = lo; j <= hi; j++) {
            Pos y = v.y + j;
            if (y < p->y || y >= p->y + CH) continue;
            Cell *c = &p->cells[index_in(x, y)];
            if (!required && (!c->id || (v.y < 3200 && layer(y) != layer(v.y)))) continue;
            if (required && v.y < 40 && y <= 1) continue;
            if ((j == lo || j == hi) && (hash2(x, y, h) & 3) == 0) continue;
            *c = cell(v.id);
        }
    }
}
static const Id resources[][9] = {
    {M_CU_ORE, M_SN_ORE, M_COAL_SEAM, M_COAL_SEAM, M_SAND, M_CLAY, M_GRAVEL, M_QUARTZ, M_CU_ORE},
    {M_FE_ORE, M_ZN_ORE, M_COAL_SEAM, M_FE_ORE, M_QUARTZ, M_SULFUR, M_OIL, M_METHANE, M_ZN_ORE},
    {M_PB_ORE, M_AG_ORE, M_AU_ORE, M_SI_ORE, M_MG_ORE, M_LI_ORE, M_SALT, M_ICE, M_SAPPHIRE},
    {M_NI_ORE, M_AL_ORE, M_CR_ORE, M_CO_ORE, M_MN_ORE, M_OIL, M_METHANE, M_DIAMOND, M_TAR},
    {M_TI_ORE, M_W_ORE, M_PT_ORE, M_MO_ORE, M_V_ORE, M_ND_ORE, M_LAVA, M_RUBY, M_SULFUR},
    {M_NB_ORE, M_ZR_ORE, M_IR_ORE, M_OS_ORE, M_TA_ORE, M_STASIS, M_OPAL, M_ECHO, M_AMETHYST},
    {M_AX_ORE, M_SOL_ORE, M_UMB_ORE, M_CORE, M_CORE, M_CORIUM, M_LAVA, M_STARDUST, M_FLUX},
    {M_AE_ORE, M_UMB_ORE, M_AX_ORE, M_SOL_ORE, M_CORE, M_STARDUST, M_NEGATIVE, M_FLUX, M_AE_ORE},
    {M_AMETHYST, M_AE_ORE, M_SAPPHIRE, M_OPAL, M_AX_ORE, M_DIAMOND, M_CRYSTAL, M_LUMEN, M_UMB_ORE},
    {M_AX_ORE, M_AE_ORE, M_STASIS, M_CRYO_ICE, M_SAPPHIRE, M_CRYO, M_ICE, M_STASIS, M_ECHO},
    {M_LAVA, M_CORE, M_RUBY, M_FLUX, M_SOL_ORE, M_CORIUM, M_STARDUST, M_OPAL, M_CORE},
    {M_UMB_ORE, M_AE_ORE, M_FLOAT, M_NEGATIVE, M_AETHER, M_ANTIFLUID, M_ECHO, M_STARDUST, M_AX_ORE}};
static void deposits(Patch *p) {
    for (Pos u = div_floor(p->x - 40, 84); u * 84 < p->x + CH + 40; u++) {
        for (Pos v = div_floor(p->y - 47, 56); v * 56 < p->y + CH + 47; v++) {
            uint32_t h = hash2(u, v, p->seed + 419);
            Pos x = u * 84 + h % 73, y = v * 56 + ((h >> 8) % 52);
            if (y < surface(p->seed, x) + 42 || (y < 118 && x > -222 && x < 260)) continue;
            int l = province(p->seed, x, y);
            Id id = resources[l][(h >> 16) % 9];
            lode(p, (Lode){x, y, 13 + (int)(h >> 24) % 17, 5 + (int)(h >> 20) % 13, id}, scramble(h), false);
        }
    }
}

// Broken pressure domes with a glass gallery, archive pedestal and a mast.
static void habitat(Patch *p, Pos x, Pos y, int r, uint32_t h) {
    if (!touches(p, x, y, r + 5, r + 18)) return;
    int side = h & 1 ? 1 : -1;
    for (int i = -r - 4; i <= r + 4; i++) {
        Pos u = x + i;
        int d = abs(i);
        int ht = 6 + (int)(sqrt(max_i(0, r * r - i * i)) * .57);
        if (d <= r) {
            span(p, u, y - ht, y - 1, M_AIR);
            if (d > r - 3) span(p, u, y - ht, y - 1, M_PLATING);
            if (d == r - 7) span(p, u, y - ht, y - 1, M_RELIC);
            int broken = i * side > r / 2 && i * side < r - 2 && (h % 3);
            if (!broken) {
                span(p, u, y - ht - 2, y - ht, d % 11 < 2 ? M_RELIC : M_HULL_GLASS);
                set(p, u, y - ht - 3, M_PLATING);
            }
            if (d > 9 && d < r - 3) {
                span(p, u, y - 5, y - 4, M_PLATING);
                if (d % 5 < 3) span(p, u, y - 3, y - 1, M_ECHO);
            }
            if (d < 8) span(p, u, y - 2, y - 1, M_RELIC);
            if (d <= 5) span(p, u, y - 15 + (d * 6) / 5, y - 3 - d * 6 / 5, M_SHARD);
        }
        span(p, u, y, y + 2, M_PLATING);
        if (d < r) set(p, u, y + 1, d % 8 < 3 ? M_RELIC : M_WIRE);
        if (d <= r - 5 && d >= r - 9) span(p, u, y + 3, y + 8, M_RELIC);
    }
    Pos mast = x - side * (r - 6);
    span(p, mast, y - r - 11, y - 7, M_PLATING);
    for (int i = -5; i <= 5; i++) set(p, mast + i, y - r - 6 - i * i / 7, M_RELIC);
    brush(p, mast, y - r - 11, 1, M_SHARD);
}
static void stalactite(Patch *p, Pos x, Pos y, int h, int lean, Id a, Id b) {
    for (int i = 0; i < abs(h); i++) {
        int w = 1 + (abs(h) - i) / 6;
        Pos u = x + lean * i / 6, v = y + (h > 0 ? i : -i);
        for (int j = -w; j < w; j++)
            if (i + abs(j) < abs(h)) set(p, u + j, v, j < 0 ? a : b);
    }
}
// Moon caps grow at different heights and lean toward the centre of a chamber.
static void mushroom(Patch *p, Pos x, Pos y, int n, int lean) {
    int r = 3 + n / 4;
    for (int j = 0; j <= n; j++) {
        int width = 1 + (n - j) / 10;
        Pos u = x + lean * j / n;
        for (int i = -width; i <= width; i++) set(p, u + i, y - j, i < 0 ? M_FUNGUS : M_MYCO);
    }
    for (int j = -r; j <= r; j++) {
        int arch = (r * r - j * j) / (r + 2);
        Pos u = x + lean + j;
        span(p, u, y - n - arch, y - n, M_FUNGUS);
        span(p, u, y - n - arch, y - n - arch + 1, M_CAP);
        if (abs(j) % 5 < 2 && arch > 2) set(p, u, y - n - arch + 2, M_MOSS);
    }
}
static int cave_floor(Pos x, int h, double arch, uint32_t s) {
    return (int)((h * .83 + ridge(x, 24, s + 2) * 19 + ridge(x, 7, s + 3) * 6) * arch);
}
static void cavern(Patch *p, Pos x, Pos y, int r, int h, uint32_t s, bool starter) {
    if (!touches(p, x, y, r + 16, h + 28)) return;
    int l = province(p->seed, x, y);
    static const Id pool[] = {M_WATER,  M_BRINE, M_ICE,   M_OIL,  M_LAVA, M_LUMEN,
                              M_CORIUM, M_FLUX,  M_FERRO, M_CRYO, M_LAVA, M_NEGATIVE};
    static const Id gem[] = {M_CRYSTAL, M_QUARTZ, M_SAPPHIRE, M_AMETHYST, M_RUBY,    M_OPAL,
                             M_CORE,    M_AX_ORE, M_AMETHYST, M_CRYO_ICE, M_SOL_ORE, M_UMB_ORE};
    Id shell = l == 0 ? M_STONE : beds[l][0];
    bool garden = starter ? x < 0 : l == 3 && s % 3;
    bool dry = garden || (!starter && (s & 4));
    Pos water = y + (dry ? h + 16 : h / 2);
    int curvature = starter ? (garden ? 16 : 8) : 15 + (int)(s % 19);
    for (int i = -r; i <= r; i++) {
        Pos u = x + i;
        double arch = sqrt(r * r - i * i) / (double)r;
        int tip = abs(mod(u + 13, 21) - 10);
        int drop = max_i(0, 8 - 4 * tip);
        int ceiling =
            (int)(h * arch + ridge(u, 30, s + 6) * curvature + ridge(u, 10, s) * 9 + ridge(u, 4, s + 1) * 4) -
            drop;
        if (!starter && (s & 16)) ceiling -= max_i(0, h * 2 / 3 - abs(i - r / 5));
        int bottom = cave_floor(u, h, arch, s);
        if (ceiling + bottom < 4) continue;
        Pos top = y - ceiling, bed = y + bottom;
        span(p, u, top - 4, top - 1, shell);
        span(p, u, top, bed, M_AIR);
        span(p, u, bed + 1, bed + 5, shell);

        span(p, u, water, bed, pool[l]);
        uint32_t z = hash2(u, y, s);
        if (l == 0 || l == 3) {
            if (ridge(u, 8, s + 4) > -.22) span(p, u, top, top + z % 3, M_PINE);
            if (z % 8 == 0 && bottom + ceiling > 19) {
                int n = 4 + (int)(z >> 8) % 14;
                span(p, u, top, top + n, M_VINE);
                set(p, u, top + n, M_MOSS);
                if (garden) brush(p, u, top + n, 1, M_CAP);
            }
            if (bed < water) span(p, u, bed, bed + 1, M_MOSS);
        }
        if (l >= 2 && mod(i, 29) == 0 && ceiling > 8)
            stalactite(p, u, top - 1, 5 + (int)(z % 13), 0, gem[l], shell);
        if (l == 4 && mod(i, 19) < 3) set(p, u, bed + 1, M_HOT_ROCK);
        if (l == 2 && mod(i, 23) < 2) set(p, u, bed + 1, M_COLD_ROCK);
    }
    for (int k = -3; k <= 3; k++) {
        if (!starter && (scramble(s + k + 2) & 1)) continue;
        int i = (k * r) / 4 + ((int)(scramble(s + k) % 13) - 6);
        Pos u = x + i;
        double arch = sqrt(r * r - i * i) / (double)r;
        int bottom = cave_floor(u, h, arch, s);
        int ht = (int)(scramble(s + k + 1) % 13) + 11;
        Id edge = l == 0 ? M_MOSS : l == 2 ? M_ICE : l == 4 ? M_OPAL : gem[l];
        if (garden) {
            mushroom(p, u, y + bottom + 1, k == 0 ? 30 : ht, k > 0 ? -4 : 4);
            continue;
        }
        if (k == 0 && starter) continue;
        for (int j = -1; j <= 1; j++)
            stalactite(p, u + j * 3, y + bottom + 2, -(ht - abs(j) * 6), j * 3, edge, gem[l]);
    }
    if (starter && !garden) {
        for (int i = -2; i <= 2; i++) {
            Pos u = x - r / 3 + i * 5;
            int n = 6 + (int)(scramble(s + i) % 8);
            span(p, u, y + h / 2 - n, y + h / 2 + 2, M_KELP);
            set(p, u + 1, y + h / 2 - n + 1, M_MOSS);
        }
    }
}
static void underworld(Patch *p) {
    for (Pos u = div_floor(p->x - 110, 324); u * 324 < p->x + CH + 110; u++) {
        for (Pos v = div_floor(p->y - 112, 223); v * 223 < p->y + CH + 112; v++) {
            uint32_t h = hash2(u, v, p->seed + 147);
            Pos x = u * 324 + 40 + h % 238, y = v * 223 + ((h >> 9) % 117) + 46;
            if (y < 196) continue;
            if (h % 4 == 0)
                habitat(p, x, y, 25 + h % 21, h);
            else
                cavern(p, x, y, 55 + (int)((h >> 16) % 48), 28 + (int)((h >> 24) % 26), h, false);
        }
    }
    if (p->x >= 512 || p->x + CH < -512 || p->y > 3100) return;
    cavern(p, 153, 72, 76, 38, 1082, true);
    cavern(p, -140, 82, 62, 32, 735, true);
    habitat(p, -225, 165, 34, p->seed);
    habitat(p, 313, 384, 37, p->seed + 7);
}

// Tapered quadratic branches with a dark bark rim and a raised amber edge.
static void limb(Patch *p, Pos x, Pos y, int dx, int dy, int bend, int radius, Id wood) {
    int n = max_i(abs(dx), abs(dy)) * 2 + 1;
    for (int pass = 0; pass < 2; pass++)
        for (int j = 0; j <= n; j++) {
            double t = j / (double)n;
            int r = (int)(radius * (1. - .79 * t)) + (1 - pass);
            int bow = (int)(4 * bend * t * (1 - t));
            Pos u = x + (int)round(dx * t) + (abs(dy) > abs(dx) ? bow : 0);
            Pos v = y + (int)round(dy * t) + (abs(dy) > abs(dx) ? 0 : bow);
            brush(p, u, v, r, pass ? wood : M_BARK);
            if (pass && r > 1) set(p, u - r, v, M_RESIN_WOOD);
        }
}
static void plume(Patch *p, Pos x, Pos y, int r, uint32_t h, bool frost) {
    if (!touches(p, x, y, r + 5, r + 23)) return;
    int a = 2 + r / 3;
    for (int i = -r; i <= r; i++) {
        Pos u = x + i;
        double arch = sqrt(r * r - i * i) / (double)r;
        int n = (int)(arch * a);
        int j = (int)(ridge(u, 5, h) * 7 + ridge(u, 2, h + 2) * 3);
        Pos top = y - n + j, base = y + n / 2 + (int)(ridge(u, 4, h + 1) * 5);
        if (top >= base) continue;
        span(p, u, top, base, M_PINE);
        span(p, u, top, base - 2 - abs(j), M_LEAF);
        span(p, u, top, top + min_i((int)(base - top), 1 + (hash2(u, 1, h) & 1)), frost ? M_SNOW : M_GRASS);
        uint32_t z = hash2(u, y, h);
        if (z % 13 == 0) {
            brush(p, u, top, 1, frost ? M_ICE : M_PETAL);
            set(p, u, top - 1, frost ? M_SNOW : M_HONEY);
        }
        if (z % 11 == 0 && r > 10) {
            int len = 4 + (int)(z >> 8) % 18;
            span(p, u, base, base + len, M_VINE);
            if (z & 2)
                brush(p, u, base + len, 1, M_MOSS);
            else {
                span(p, u, base + len, base + len + 3, M_PETAL);
                set(p, u + 1, base + len + 1, M_HONEY);
            }
        }
    }
}
static void tree(Patch *p, Pos x, Pos y, int height, uint32_t h, Id wood, bool frost) {
    if (!touches(p, x, y, height + 12, height + 44)) return;
    int r = height / 15, lean = (int)(h % 17) - 8;
    for (int i = -3; i <= 3; i++)
        if (i) limb(p, x, y - 4, i * r * 2, 9 + (int)(scramble(h + i) % 8), 3, r / 2, wood);
    limb(p, x, y, lean, -height, -lean, r, wood);
    // Split grain in the main trunk. Use the same curve as its centre line.
    for (int j = 1; j < height * 2 / 3; j++) {
        double t = j / (double)height;
        Pos u = x + (int)round(lean * t) + (int)(-4 * lean * t * (1 - t));
        int thick = (int)(r * (1. - .79 * t));
        if (thick < 2) continue;
        set(p, u - thick + 1, y - j, wood == M_WOOD ? M_RESIN_WOOD : M_WOOD);
        if (ridge(y - j, 11, h) > .02) set(p, u + thick - 1, y - j, M_BARK);
        if (ridge(y - j, 13, h + 1) > .23) set(p, u, y - j, M_WOOD);
    }
    Point crowns[8];
    for (int i = 0; i < 7; i++) {
        int side = i % 2 ? 1 : -1;
        int reach = height * (22 + (int)(scramble(h + i) % 19)) / 100;
        int level = height * (27 + i * 8) / 100;
        int rise = height * (21 + (int)(scramble(h + i + 7) % 15)) / 100;
        double t = level / (double)height;
        int tx = (int)round(lean * t) + (int)(-4 * lean * t * (1 - t));
        limb(p, x + tx, y - level, side * reach, -rise, height / 13, r / 2, wood);
        limb(p, x + tx + side * reach / 2, y - level - rise / 2 + height / 13, side * reach / 4, -rise / 2, 2,
             1, wood);
        crowns[i] = (Point){x + tx + side * reach, y - level - rise};
    }
    crowns[7] = (Point){x + lean, y - height};
    for (int i = 0; i < COUNT(crowns); i++) {
        Pos u = crowns[i].x, v = crowns[i].y;
        for (int j = -1; j <= 1; j++)
            plume(p, u + j * height / 10, v + abs(j) * height / 16, height / (j ? 7 : 5),
                  scramble(h + 3 * i + j), frost);
    }
}
static void pond(Patch *p) {
    for (int i = -29; i <= 29; i++) {
        int x = 149 + i;
        int bed = 1 + (int)(16 * sqrt(29 * 29 - i * i) / 29 + ridge(x, 7, 98) * 4);
        span(p, x, -8, -1, M_AIR);
        span(p, x, 0, bed, M_WATER);
        span(p, x, bed + 1, bed + 3, M_GRAVEL);
        span(p, x, bed + 4, bed + 6, M_WET_SAND);
        if (abs(i) > 18 && i % 3 == 0) {
            span(p, x, -2, bed, M_KELP);
            set(p, x, -3, M_PETAL);
        }
    }
}
static void conifer(Patch *p, Pos x, int y, int height, uint32_t h) {
    if (!touches(p, x, y, height / 2, height + 7)) return;
    limb(p, x, y + 2, 0, -height, 0, 3, M_WOOD);
    for (int j = 1; j <= 6; j++) {
        int r = height * (8 - j) / 25;
        int v = y - j * height / 7;
        for (int i = -r; i <= r; i++) {
            int lower = v + abs(i) / 2 + (int)(hash2(x + i, j, h) % 4);
            int upper = v - r + abs(i) * 4 / 3;
            span(p, x + i, upper, lower, M_PINE);
            span(p, x + i, upper, upper + 2, M_SNOW);
        }
    }
}
static void spire(Patch *p, Pos x, int y, int b, uint32_t h) {
    if (!touches(p, x, y, 44, 78)) return;
    if (b == DUNES) {
        // Eroded sandstone arches. Sink each foot into the local slope.
        int r = 10 + (int)(h % 21);
        for (int i = -r - 5; i <= r + 5; i++) {
            int edge = abs(i);
            int span_y = y - 20 - (int)(ridge(x + i, 9, h) * 7);
            int opening = surface(p->seed, x + i);
            if (edge < r) opening = span_y + 5 + (r - (int)sqrt(r * r - i * i));
            span(p, x + i, span_y, opening, M_SANDSTONE);
            span(p, x + i, span_y, span_y + 1, M_LIME_ROCK);
        }
    } else {
        for (int i = -2; i <= 2; i++) {
            int base = surface(p->seed, x + i * 5);
            Id m = b == CINDER ? M_HOT_ROCK : M_CRYSTAL;
            stalactite(p, x + i * 5, base + 4, -(18 + (int)(scramble(h + i) % 41)), i, M_BASALT, m);
        }
        if (b == CINDER) lode(p, (Lode){x, y + 22, 17, 10, M_LAVA}, h, true);
    }
}
static void flora(Patch *p) {
    for (Pos x = p->x; x < p->x + CH; x++) {
        if (x >= -70 && x <= 115) continue;
        if (x >= 120 && x <= 178) continue;
        uint32_t h = hash2(x, 13, p->seed);
        int y = surface(p->seed, x);
        int b = biome(p->seed, x);
        if (b == GARDEN || b == FEN) {
            int n = 1 + (int)(h % 4) + (int)(ridge(x, 12, p->seed + 19) * 5);
            n = max_i(1, n);
            span(p, x, y - n, y - 1, M_LEAF);
            span(p, x, y - n - 1, y - n, M_GRASS);
            if (h % 7 == 0) {
                span(p, x, y - 7, y - 1, M_LEAF);
                span(p, x, y - 9, y - 8, M_PETAL);
            }
        }
        if (b == REEF && y > 3 && h % 5 == 0) span(p, x, y - 2 - (int)(h % 9), y - 1, h & 1 ? M_CORAL : M_KELP);
    }
    for (Pos k = div_floor(p->x - 142, 117); k * 117 < p->x + CH + 142; k++) {
        uint32_t h = hash2(k, 13, p->seed + 385);
        Pos x = k * 117 + h % 65;
        if (x >= -243 && x <= 293) continue;
        int y = surface(p->seed, x), b = biome(p->seed, x);
        if (b == RUINS)
            habitat(p, x, y, 22 + h % 18, h);
        else if (b == GARDEN || b == FEN)
            tree(p, x, y, 39 + h % 60, h, h & 1 ? M_RESIN_WOOD : M_WOOD, false);
        else if (b == FROST) {
            conifer(p, x, y, 50 + h % 54, h);
            if (h % 3)
                conifer(p, x - 39, surface(p->seed, x - 39), 27 + h % 24, h + 1);
            else
                tree(p, x - 39, surface(p->seed, x - 39), 37, h + 1, M_WOOD, true);
        } else if (b == SPIRES || b == CINDER || b == DUNES)
            spire(p, x, y, b, h);
    }
    if (p->x > 320 || p->x + CH < -256) return;
    tree(p, -142, 0, 93, 842, M_RESIN_WOOD, false);
    tree(p, 209, surface(p->seed, 209), 78, 26, M_WOOD, false);
    tree(p, -96, 0, 35, 328, M_WOOD, false);
    // The landing strip must stay clear, and underground targets stay exposed.
    for (int i = 0; i < CH; i++) {
        Pos x = p->x + i;
        if (x >= -70 && x <= 115) {
            span(p, x, -62, -1, M_AIR);
            set(p, x, 0, M_GRASS);
        }
    }
}
// Reconstruct just the vegetation layer. Older saves also use star grass
// for both a walkable lawn and the tips of tall leaves. Keep the actual
// cells intact so they can still be cut, burned or harvested.
bool natural_plant(World *w, Pos x, Pos y, Id id) {
    if (w->terrain != PLANET || y < -256 || y >= 128) return false;
    Pos cx = div_floor(x, CH), cy = div_floor(y, CH);
    // A 7 by 15 hull can overlap at most two pages on each axis.
    FloraPage *page = &w->flora[(cx & 1) + 2 * (cy & 1)];
    if (!page->valid || page->x != cx || page->y != cy) {
        *page = (FloraPage){.valid = true, .x = cx, .y = cy};
        Cell cells[AREA] = {0};
        Patch p = {cx * CH, cy * CH, w->seed, cells};
        flora(&p);
        for (int u = 0; u < CH; u++) {
            Pos ground = surface(w->seed, p.x + u) - p.y;
            uint64_t bit = 1ull << u;
            for (int v = 0; v < CH && v <= ground; v++) {
                Id m = cells[v * CH + u].id;
                if (v == ground) {
                    if (m == M_BARK || m == M_WOOD || m == M_RESIN_WOOD) page->root[v] |= bit;
                } else if (m == M_GRASS) page->grass[v] |= bit;
                else if (m == M_HONEY) page->honey[v] |= bit;
            }
        }
    }
    uint64_t *rows = id == M_GRASS ? page->grass : id == M_HONEY ? page->honey : page->root;
    return (rows[y & (CH - 1)] & (1ull << (x & (CH - 1)))) != 0;
}
static void island(Patch *p, Pos x, Pos y, int r, uint32_t h, bool settlement) {
    if (!touches(p, x, y, r + 8, r + 44)) return;
    for (int i = -r; i <= r; i++) {
        Pos u = x + i;
        int d = r - abs(i);
        int n = d * 2 / 3 + (int)(ridge(u, 6, h) * 12 + ridge(u, 17, h + 1) * 12);
        int top = (int)(ridge(u, 11, h + 2) * 7);
        if (n <= top) continue;
        span(p, u, y + top, y + n, M_SKYROCK);
        span(p, u, y + top, y + top + 2, M_PINE);
        set(p, u, y + top, M_GRASS);
        if (n > 5 && abs(i) < r / 3) span(p, u, y + n - 3, y + n, M_FLOAT);
        if (hash2(i, 1, h) % 9 == 0) {
            int len = 4 + (int)(hash2(i, 2, h) % 19);
            span(p, u, y + n + 1, y + n + len, M_VINE);
            set(p, u, y + n + len, M_MOSS);
        }
    }
    if (settlement)
        habitat(p, x, y - 1, min_i(37, r - 6), h);
    else if (y < -240 && (h & 1)) {
        // A broken ring above the stone, flanked by two landing pylons.
        int radius = min_i(30, r / 2);
        for (int i = -radius; i <= radius; i++) {
            int high = (int)sqrt(radius * radius - i * i);
            int low = (int)sqrt(max_i(0, (radius - 4) * (radius - 4) - i * i));
            for (int side = -1; side <= 1; side += 2) {
                if (side < 0 && i > 0 && i < radius / 2) continue;
                Pos v = y - radius - 4;
                span(p, x + i, v + (side < 0 ? -high : low), v + (side < 0 ? -low : high), M_PLATING);
                set(p, x + i, v + side * low, abs(i) % 9 < 4 ? M_SHARD : M_RELIC);
            }
            if (abs(i) == radius - 1) span(p, x + i, y - radius, y + 3, M_RELIC);
        }
        brush(p, x, y - radius - 4, 3, M_STASIS);
    } else
        tree(p, x, y + 2, min_i(44, r), h, M_RESIN_WOOD, false);
}
static void orbit(Patch *p) {
    for (Pos u = div_floor(p->x - 94, 282); u * 282 < p->x + CH + 94; u++)
        for (Pos v = div_floor(p->y - 134, 218); v * 218 < p->y + CH + 134; v++) {
            uint32_t h = hash2(u, v, p->seed + 888);
            Pos x = u * 282 + h % 209, y = v * 218 + (h >> 9) % 125;
            if (y > -168 || (x > -348 && x < 348 && y > -280) || h % 6 == 0) continue;
            island(p, x, y, 26 + (h >> 16) % 62, h, h % 3 == 1);
        }
    island(p, -57, -106, 28, 467, false);
}
// Each design is built above the same deck. The diamond at y-38 is where the
// receiver projects its status light. Keep a clear path below it to the pad.
static void lintel(Patch *p, Pos x, Pos y, int radius, Id m) {
    for (int i = -radius; i <= radius; ++i)
        set(p, x + i, y, m);
}

static void raincatcher(Patch *p, Pos x, Pos y) {
    // Bridge the cut in the hillside, with steps the robot can climb.
    int rise = surface(p->seed, x - 91) - y;
    for (int i = 1; i <= 29; ++i) {
        Pos u = x - 61 - i, v = y + rise * i / 30;
        span(p, u, v - 40, v - 1, M_AIR);
        span(p, u, v, v + 4, M_SKYROCK);
        set(p, u, v, M_PLATING);
        if (i % 6 == 1) set(p, u, v + 2, M_MOSS);
    }
    // A folded, upturned collector hung from the eastern mast. Its long
    // tension cable leaves the western skyline and the approach open.
    for (int i = -57; i <= 58; ++i) {
        int h = 52 + (i - 14) * (i - 14) / 350;
        int depth = min_i(8, min_i(58 - i, i + 57) / 3 + 1);
        span(p, x + i, y - h, y - h + depth, M_SKYROCK);
        set(p, x + i, y - h, M_MARBLE);
        set(p, x + i, y - h + depth, M_STONE);
        if (i % 8 == 0) set(p, x + i, y - h + depth - 1, M_MOSS);
        if (i >= -42 && i <= 44) set(p, x + i, y - 60 - (i + 42) * (i + 42) / 820, M_RELIC);
        if (i >= -14 && i <= 44) set(p, x + i, y - 54 - (i + 14) / 4, M_RELIC);
    }
    for (int i = -9; i <= 9; ++i) {
        int h = 65 - abs(i) * 3;
        span(p, x + 46 + i, y - h, y - 1, abs(i) > 6 ? M_STONE : M_SKYROCK);
        if (abs(i) == 6 || i == 1) span(p, x + 46 + i, y - h, y - 1, M_PLATING);
        if (i >= -4 && i <= -2) span(p, x + 46 + i, y - h + 5, y - 9, M_MOSS);
        for (int j = 6; j <= 47; j += 10)
            set(p, x + 46 + i, y - j, M_RELIC);
    }
    span(p, x + 44, y - 73, y - 59, M_PLATING);
    set(p, x + 44, y - 74, M_PETAL);
    for (int i = -54; i <= -20; i += 4) {
        int h = 52 + (i - 14) * (i - 14) / 350 - 1;
        int tip = 28 + abs(i + 42) * 2 / 3 + (i * i % 9);
        int root = h - min_i(8, (i + 57) / 3 + 1);
        span(p, x + i, y - root, y - tip, M_PINE);
        for (int j = tip + 3; j < root - 2; j += 6) {
            span(p, x + i - 1, y - j - 2, y - j, M_LEAF);
            span(p, x + i + 1, y - j, y - j + 1, M_LEAF);
        }
        set(p, x + i, y - tip, M_MOSS);
    }
    for (int i = -10; i <= 10; ++i) {
        int h = 11 - abs(i);
        span(p, x + i, y - 38 - h, y - 38 + h, abs(i) > 8 ? M_PLATING : M_STONE);
        set(p, x + i, y - 38 + h, M_MOSS);
    }
}

static void tin_whistle(Patch *p, Pos x, Pos y) {
    // Staggered stacks with flared lips feed a pressure gauge and boiler.
    static const int pipe[] = {29, 43, 54, 48, 36};
    for (int n = 0; n < COUNT(pipe); ++n) {
        Pos u = x - 57 + n * 9, v = y - pipe[n];
        for (int i = -3; i <= 3; ++i) {
            span(p, u + i, v, y - 1, i == -2 ? M_LIME_ROCK : i < 1 ? M_RELIC : M_SHALE);
            if (abs(i) < 2) span(p, u + i, v + 5, v + 9, M_PETAL);
        }
        for (int j = 0; j <= 12; j += 12) {
            lintel(p, u, v + j, 4, M_PLATING);
            lintel(p, u, v + j + 1, 4, M_RELIC);
        }
    }
    for (int s = -1; s <= 1; s += 2)
        for (int i = 9; i <= 48; ++i) {
            int h = 38 - max_i(0, i - 25) / 2;
            span(p, x + s * i, y - h, y - h + 4, M_SHALE);
            set(p, x + s * i, y - h, i % 7 ? M_RELIC : M_LIME_ROCK);
            set(p, x + s * i, y - h + 4, M_RELIC);
        }
    for (int i = -12; i <= 12; ++i) {
        int h = 24 + (int)sqrt(144 - i * i);
        span(p, x + 48 + i, y - h, y - 1, i < -8 ? M_RELIC : M_SHALE);
        set(p, x + 48 + i, y - h, M_LIME_ROCK);
        for (int j = 4; j <= 24; j += 10)
            set(p, x + 48 + i, y - j, i % 5 ? M_RELIC : M_PLATING);
        if (abs(i) < 8) span(p, x + 48 + i, y - 20, y - 18, i % 3 ? M_PETAL : M_SHALE);
        for (int j = -12; j <= 12; ++j) {
            int d = i * i + j * j;
            if (d <= 144) set(p, x + i, y - 38 + j, d > 121 ? M_LIME_ROCK : d > 91 ? M_RELIC : M_SHALE);
        }
    }
    for (int i = -8; i <= 8; ++i)
        set(p, x + i, y - 38 - (int)sqrt(81 - i * i), i % 3 ? M_PETAL : M_MARBLE);
}

static void long_wave(Patch *p, Pos x, Pos y) {
    // Two opposed reflectors, each with a focal horn and three wave fronts.
    for (int s = -1; s <= 1; s += 2) {
        for (int i = -8; i <= 8; ++i) {
            int h = 38 - abs(i) * 3;
            span(p, x + s * (51 + i), y - h, y - 1, abs(i) == 6 ? M_PLATING : M_STONE);
            if (!i) span(p, x + s * 51, y - 30, y - 6, M_SAPPHIRE);
            for (int j = 4; j < 18; j += 6)
                set(p, x + s * (51 + i), y - j, M_PLATING);
        }
        for (int j = -20; j <= 20; ++j) {
            int a = 51 - j * j / 25;
            for (int i = -1; i <= 4; ++i)
                set(p, x + s * (a + i), y - 38 + j,
                    i < 0    ? M_SAPPHIRE
                    : i == 0 ? M_MARBLE
                    : i == 4 ? M_PLATING
                             : M_STONE);
            if (abs(j) < 15) set(p, x + s * (30 + abs(j)), y - 38 + j, M_RELIC);
            for (int n = 0; n < 3; ++n)
                if (abs(j) <= 5 + 4 * n) set(p, x + s * (25 - 6 * n + j * j / (16 + 6 * n)), y - 38 + j, M_SAPPHIRE);
        }
        brush(p, x + s * 30, y - 38, 2, M_PLATING);
        span(p, x + s * 28, y - 40, y - 36, M_MARBLE);
    }
}

static void salt_cathedral(Patch *p, Pos x, Pos y) {
    // Lancet windows flank a rose of eight inset rubies.
    for (int s = -1; s <= 1; s += 2) {
        for (int n = 0; n < 3; ++n) {
            Pos u = x + s * (31 + n * 13);
            int h = 60 - n * 10;
            for (int i = -6; i <= 6; ++i) {
                int top = h - abs(i) * 2;
                int bottom = abs(i) >= 5 ? (n ? 1 : 23) : top - 5;
                span(p, u + i, y - top, y - bottom, abs(i) == 6 ? M_RELIC : M_OBSIDIAN);
                span(p, u + i, y - top, y - top + 1, M_MARBLE);
                if (abs(i) < 4) span(p, u + i, y - top + 6, y - h + 20, i ? M_RUBY : M_RELIC);
            }
            span(p, u, y - h - 4, y - h, M_RELIC);
            set(p, u, y - h - 4, M_RUBY);
        }
        for (int i = 0; i <= 25; ++i) {
            int h = 64 - i - i * i / 42;
            span(p, x + s * i, y - h, y - h + 4, M_OBSIDIAN);
            set(p, x + s * i, y - h, M_RELIC);
            span(p, x + s * i, y - h + 3, y - h + 4, M_RUBY);
        }
    }
    for (int i = -14; i <= 14; ++i)
        for (int j = -14; j <= 14; ++j) {
            int d = i * i + j * j;
            if (d > 196 || d < 56) continue;
            int a = min_i(abs(i), abs(j)), b = max_i(abs(i), abs(j));
            set(p, x + i, y - 38 + j, d >= 169 ? M_RELIC : d < 144 && min_i(a, b - a) <= 1 ? M_RUBY : M_OBSIDIAN);
        }
}

static void lumen_choir(Patch *p, Pos x, Pos y) {
    // A fan of split crystal faces. Each pair points at a different pitch.
    for (int s = -1; s <= 1; s += 2) {
        static const int height[] = {41, 58, 31};
        for (int n = 0; n < 3; ++n)
            for (int j = 1; j <= height[n]; ++j) {
                int offset = max_i(0, j - 15);
                Pos u = x + s * (40 + 6 * n + (n - 1) * offset / 2);
                int w = min_i(6, (height[n] - j) / 2);
                for (int i = -w; i <= w; ++i)
                    set(p, u + i, y - j, abs(i) == w ? M_AMETHYST : i < 0 ? M_GLIMMER : M_OBSIDIAN);
                if (j >= height[n] - 12) {
                    set(p, u, y - j, M_MARBLE);
                    if (n != 1) set(p, u + s * (n - 1) * ((height[n] - j + 1) / 2), y - j, M_AMETHYST);
                }
            }
    }
    for (int i = -12; i <= 12; ++i) {
        int h = 18 - abs(i) * 3 / 2;
        span(p, x + i, y - 38 - h, y - 38 + h, i < 0 ? M_GLIMMER : M_OBSIDIAN);
        for (int s = -1; s <= 1; s += 2) {
            set(p, x + i, y - 38 + s * h, M_AMETHYST);
            if (h > 1) set(p, x + i, y - 38 + s * (h - 1), M_AMETHYST);
            set(p, x + i, y - 38 + s * h / 3, M_AMETHYST);
        }
    }
}

static void winter_engine(Patch *p, Pos x, Pos y) {
    // A turbine carried on a finned heat exchanger.
    for (int i = -67; i <= 67; ++i) {
        Pos u = x + i;
        int a = abs(i);
        if (a > 58) {
            span(p, u, y - min_i(40, 67 - (a - 44) * 3 / 2), y - 31, M_STONE);
            set(p, u, y - 33, M_PLATING);
            continue;
        }
        span(p, u, y - 42, y - 34, M_GLIMMER);
        set(p, u, y - 42, M_PLATING);
        set(p, u, y - 34, M_PLATING);
        if (a > 20) {
            int h = 11 + (60 - a) / 6;
            if (a % 6 < 4) span(p, u, y - 38 - h, y - 38 + h, a % 6 == 0 ? M_MARBLE : M_STONE);
            if (a % 6 == 2) span(p, u, y - 38 - h, y - 38 + h, M_SAPPHIRE);
        }
    }
    for (int i = -21; i <= 21; ++i)
        for (int j = -21; j <= 21; ++j) {
            int d = i * i + j * j;
            int a = min_i(abs(i), abs(j)), b = max_i(abs(i), abs(j));
            if (d > 324 && (d > 399 || min_i(a, b - a) > 3)) continue;
            Id m = d > 289 ? M_PLATING : d > 225 ? M_GLIMMER : d > 196 ? M_SAPPHIRE : M_DEEPSTONE;
            if (d < 196 && (a == 0 || a == b || (b == 9 && a < 4) || (a == 5 && b <= 8))) m = M_MARBLE;
            set(p, x + i, y - 38 + j, m);
        }
}

static void reverse_falls(Patch *p, Pos x, Pos y) {
    // Descending towers hang from a stepped ceiling. The flecks of light
    // between their spires climb towards the upper chevrons.
    for (int s = -1; s <= 1; s += 2) {
        for (int n = 0; n < 4; ++n) {
            int a = 19 + 11 * n, tip = 39 - 9 * n;
            for (int i = -5; i <= 5; ++i) {
                int h = 67 - max_i(0, a + i - 44) * 3 / 2;
                Pos u = x + s * (a + i);
                span(p, u, y - h, y - tip - 2 * abs(i), i < 0 ? M_CORESTONE : M_BASALT);
                if (abs(i) == 5) span(p, u, y - h, y - tip - 10, M_RELIC);
                if (abs(i) == 2) span(p, u, y - tip - 16, y - tip - 6, M_RUBY);
                if (i == 0) span(p, u, y - tip - 6, y - tip, M_MARBLE);
            }
            for (int i = 0; i < 3; ++i)
                set(p, x + s * a, y - tip + 3 + i * 4, M_AMETHYST);
        }
        for (int i = 0; i < 14; ++i)
            for (int j = 0; j < 2; ++j) {
                int h = 60 - 6 * j - i * 2 / 3;
                span(p, x + s * i, y - h, y - h + 2, j ? M_RELIC : M_AMETHYST);
            }
    }
}

static void afterimage(Patch *p, Pos x, Pos y) {
    // An eclipsed sun, its edge repeated in a pair of horizontal ellipses.
    for (int i = -59; i <= 59; ++i) {
        int a = abs(i);
        if (a <= 20) {
            int h = (int)round(sqrt(400 - i * i));
            span(p, x + i, y - 40 - h, y - 40 + h, M_RIFTSTONE);
            set(p, x + i, y - 40 - h, M_AMETHYST);
            set(p, x + i, y - 40 + h, M_RUBY);
            if (a < 17) set(p, x + i, y - 43 - h, M_RELIC);
            if (a == 20) {
                span(p, x + i, y - 44, y - 40, M_AMETHYST);
                span(p, x + i, y - 39, y - 36, M_RUBY);
            }
        }
        for (int r = 42; r <= 59; r += 17) {
            if (a > r) continue;
            int h = (int)sqrt(r * r - i * i) / 5;
            if (a > 18) set(p, x + i, y - 38 - h, r == 42 ? M_AMETHYST : M_RELIC);
            set(p, x + i, y - 38 + h, r == 42 ? M_RUBY : M_AMETHYST);
            if (r == 59 && a > 25 && a % 9 <= 2) set(p, x + i, y - 35 + h, M_RELIC);
        }
    }
}

static void signal_vault(Patch *p, Point q, int k) {
    Pos x = q.x, y = q.y;
    if (!touches(p, x, y - 29, k ? 72 : 91, k ? 49 : 144)) return;
    static const Id beacon[TIERS] = {M_MOSS, M_PETAL, M_SAPPHIRE, M_RUBY, M_AMETHYST, M_SAPPHIRE, M_RUBY, M_AMETHYST};
    static const Id body[TIERS] = {M_SKYROCK, M_SHALE,   M_STONE,     M_OBSIDIAN,
                                   M_GLIMMER, M_GLIMMER, M_CORESTONE, M_RIFTSTONE};
    Id dark = body[k], light = beacon[k];
    for (int i = -70; i <= 70; i++) {
        int a = abs(i);
        // Bevel the cavity, seal the ceiling against falling powder, and
        // leave a wide entrance on the west side of the surface relay.
        int h = 67 - (a > 44 ? (a - 44) * 3 / 2 : 0);
        span(p, x + i, y - h, y + 3, M_AIR);
        if (k) {
            span(p, x + i, y - h - 2, y - h, dark);
            if (a >= 68) span(p, x + i, y - h, y + 4, dark);
            if (a < 68 && (a % 12) < 8) set(p, x + i, y - h + 1, M_PLATING);
        }
        if (a <= 61) {
            int keel = 5 + (61 - a) / 8;
            span(p, x + i, y, y + keel, dark);
            set(p, x + i, y, a < 7 ? M_CERAMIC : M_PLATING);
            set(p, x + i, y + 1, a < 9 ? light : M_RELIC);
            if (a % 16 < 3) span(p, x + i, y + 2, y + keel + 2, M_PLATING);
            if (a % 16 == 2) set(p, x + i, y + 4, light);
        }
    }
    switch (k) {
    case 0: raincatcher(p, x, y); break;
    case 1: tin_whistle(p, x, y); break;
    case 2: long_wave(p, x, y); break;
    case 3: salt_cathedral(p, x, y); break;
    case 4: lumen_choir(p, x, y); break;
    case 5: winter_engine(p, x, y); break;
    case 6: reverse_falls(p, x, y); break;
    case 7: afterimage(p, x, y); break;
    }
    for (int i = -7; i <= 7; ++i)
        for (int j = -7; j <= 7; ++j) {
            int d = abs(i) + abs(j);
            if (d == 7) set(p, x + i, y - 38 + j, M_RELIC);
            if (d < 4) set(p, x + i, y - 38 + j, d < 2 ? M_CERAMIC : light);
        }
    for (int i = -12; i <= 12; i++) {
        int h = abs(i) - 8;
        if (h > 0) span(p, x + i, y - h, y - 1, h == 4 ? M_RELIC : M_PLATING);
        if (h == 3) set(p, x + i, y - h - 1, light);
    }
    // The tank has a non-conductive lining. It stays electrically isolated
    // from both the floor and the decorative lights, even at chunk seams.
    for (int i = -2; i <= PORT_W + 1; i++)
        for (int j = -2; j <= PORT_H + 1; j++) {
            bool outer = i == -2 || i == PORT_W + 1 || j == -2 || j == PORT_H + 1;
            Id m = outer ? M_CERAMIC : M_GLASS;
            if (i >= 0 && i < PORT_W && j >= 0 && j < PORT_H) {
                m = M_AIR;
                if ((k == 3 || k == 5) && j >= PORT_H - 3) m = M_WATER;
                if (k == 4 && j >= PORT_H - 3) m = M_BRINE;
                if (k == 7 && (j == PORT_H - 1 || (j == 7 && (i < 5 || i > 10)))) m = M_QUARTZ;
            }
            if (k == 2 && j == 7 && (i == -1 || i == PORT_W)) m = i < 0 ? M_CELL : M_LAMP;
            set(p, x + PORT_X + i, y + PORT_Y + j, m);
        }
}
static void signals(Patch *p){
    if(p->y+CH < -146 || p->y > depths[TIERS-1]+205)return;
    Pos sector=div_floor(p->x+SECTOR/2,SECTOR);
    if(llabs(p->x-sector*SECTOR)<680)return;
    for(int k=0;k<TIERS;k++){
        if(k && (p->y+CH<depths[k]+8 || p->y>depths[k]+190))continue;
        if(!k && p->y>128)continue;
        signal_vault(p,relay_site(p->seed,k,sector),k);
    }
}
// Buried rock starts in thermal equilibrium with the surrounding strata.
// Otherwise waking a single block lets the different paint temperatures
// drive conduction through every adjacent seam. Keep vents, ice, pools and
// other reactive deposits at their own temperatures.
static bool bedrock(Id m) {
    return (m >= M_STONE && m <= M_RIFTSTONE) || has(m, VEIN) || m == M_SANDSTONE || m == M_MARBLE ||
           m == M_SKYROCK || m == M_ECHO || m == M_QUARTZ || m == M_CRYSTAL || m == M_DIAMOND ||
           m == M_AMETHYST || m == M_OPAL || m == M_RUBY;
}
void generate(World *w, Chunk *c) {
    Patch p = {c->x * CH, c->y * CH, w->seed, c->c};
    c->pending = 0;
    c->dirty = false;
    if (w->terrain != PLANET || p.y < -128) {
        Cell fill = cell(w->terrain == FLAT && p.y >= 64 ? M_CONCRETE : M_AIR);
        for (int i = 0; i < AREA; i++) p.cells[i] = fill;
        if (w->terrain != PLANET) return;
    } else {
        ground(&p);
        if (p.y >= -64) deposits(&p);
        if (p.y >= 0) underworld(&p);
    }
    if (p.y >= -256 && p.y <= 64) flora(&p);
    // A cave, root or structure must never erase a campaign seam.
    if (p.x < 512 && p.x + CH >= -512 && p.y >= 0 && p.y <= 3100) {
        for (int i = 0; i < COUNT(landmarks); i++) lode(&p, landmarks[i], scramble(p.seed + i), true);
    }
    if (touches(&p, 149, 0, 30, 27)) pond(&p);
    if (p.y >= LAND_TOP && p.y < LAND_BOTTOM) land_generate(w,c);
    else if (p.y >= BELT_TOP && p.y < BELT_BOTTOM) belt_generate(w,c);
    else if (p.y <= -64) orbit(&p);
    signals(&p);
    for (int y = 0; y < CH; y++) {
        bool buried = p.y + y >= depths[1];
        int t = ambient(p.y + y);
        for (int x = 0; x < CH; x++) {
            Cell *v = &p.cells[y * CH + x];
            Id m = v->id;
            if (buried && bedrock(m) && (!mat[m].hot || t < mat[m].melt)) v->t = t;
            if (m == M_HOT_ROCK || m == M_COLD_ROCK || m == M_GEYSER || m == M_STORM || m == M_EMBER)
                c->pending |= block_bit(x, y);
        }
    }
}
