#include "belt_world.h"

const Asteroid asteroids[BELT_COUNT]={
    {"Ferrum",M_FE_ORE,M_CU_ORE,0xff9c72},
    {"Lacuna",M_LI_ORE,M_SI_ORE,0x7de6f2},
    {"Borealis",M_TI_ORE,M_AL_ORE,0x7ff5bd},
    {"Vesper",M_W_ORE,M_NI_ORE,0xee8be5},
    {"Pilgrim",M_IR_ORE,M_NB_ORE,0xa09dfa},
    {"Solstice",M_SOL_ORE,M_AU_ORE,0xffc456},
    {"Penumbra",M_UMB_ORE,M_AX_ORE,0xd27fff},
    {"Asterion",M_AE_ORE,M_OS_ORE,0x719fff}
};

Point belt_site(uint32_t seed,int i,Pos sector){
    Pos zone=sector*BELT_COUNT+i-BELT_COUNT/2;
    uint32_t v=hash2(zone,38,seed+721);
    return (Point){zone*BELT_STRIDE+BELT_STRIDE/2+((int)(v%85)-42)*16,
                   -6080-((int)((v>>12)%110))*16};
}
int belt_at(uint32_t seed,Pos x,Pos y,Pos *sector){
    if(y<BELT_TOP||y>=BELT_BOTTOM)return -1;
    Pos zone=div_floor(x,BELT_STRIDE)+BELT_COUNT/2;
    int i=mod(zone,BELT_COUNT);Pos s=div_floor(zone,BELT_COUNT);
    Point q=belt_site(seed,i,s);
    if(llabs(q.x-x)>=BELT_RX||y<q.y-BELT_UP||y>=q.y+BELT_DOWN)return -1;
    if(sector)*sector=s;
    return i;
}

// All dimensions and brush strokes below are relative to the landing shelf.
// Only the final cell addresses are chunk-relative. This also keeps all the
// small-scale details intact millions of sectors from the origin.
typedef struct {
    int x, y;  // true position (fluids, crystal faces and fabricated parts)
    int u, v;  // folded bedding, cave walls and veins
    int grain; // fine erosion
} Sample;

static void noise_row(int left, int y, int scale, uint32_t seed, int *out) {
    int gy = (int)div_floor(y, scale);
    float t = mod(y, scale) / (float)scale;
    t = t * t * (3 - 2 * t);
    for (int i = 0; i < CH;) {
        int gx = (int)div_floor(left + i, scale);
        float ends[2];
        for (int n = 0; n < 2; n++) {
            int a = (int)(hash2(gx + n, gy, seed) & 31) - 16;
            int b = (int)(hash2(gx + n, gy + 1, seed) & 31) - 16;
            ends[n] = a + t * (b - a);
        }
        for (int k = left + i - gx * scale; k < scale && i < CH; k++) {
            float s = k / (float)scale;
            out[i++] = (int)(ends[0] + s * s * (3 - 2 * s) * (ends[1] - ends[0]));
        }
    }
}
static int sq(int a) {
    return a * a;
}
static bool oval(int x, int y, int rx, int ry) {
    return abs(x) < rx && abs(y) < ry && sq(x) * sq(ry) + sq(y) * sq(rx) < sq(rx) * sq(ry);
}

// Tapered mineral lenses with a thin parallel feeder seam along the footwall.
// Negative thickness marks an inclusion of the secondary mineral.
typedef struct {
    int x, y, width, thickness, rise;
} Lens;
static Id veins(Sample p, int site, const Lens *lodes, int n, Id host) {
    for (int i = 0; i < n; i++) {
        Lens l = lodes[i];
        int dx = p.u - l.x;
        if (abs(dx) >= l.width) continue;
        int h = abs(l.thickness) * 4 * (sq(l.width) - sq(dx)) / (5 * sq(l.width));
        int dy = p.v - l.y - dx * l.rise / l.width;
        if (abs(dy) <= h || (h > 5 && abs(dy - h - 6) <= 1))
            return l.thickness < 0 ? asteroids[site].secondary : asteroids[site].ore;
    }
    return host;
}

// Ferrum. A weathered arch and a pair of mesas over a fractured oil field.
static Id ferrum(Sample p) {
    int x = p.u, y = p.v, a = abs(x);
    int top = 12 + abs(x + 84) / 11;
    if (x < 0) {
        if (abs(x + 292) < 51)
            top = -148 + abs(x + 290) / 6;
        else if (abs(x + 296) < 76)
            top = -78;
        if (abs(x + 183) < 24) top = -99;
        if (abs(x + 259) < 151) top = min_i(top, -53 + abs(x + 280) / 7);
    } else if (abs(x - 251) < 109) {
        top = -126 + abs(x - 261) * 2 / 3;
    }
    int edge = 439 - max_i(0, 15 - y) / 3 - max_i(0, y - 148) * 7 / 10;
    int base = 420 - abs(x + 28) / 2 - abs(x - 115) / 7;
    if (a > edge || y < top || y > base) {
        if (!oval(x - 416, y + 62, 32, 28) && !oval(x + 404, y - 276, 42, 29) &&
            !oval(x - 257, y - 360, 69, 35) && !oval(x + 160, y - 420, 40, 21))
            return M_AIR;
    }
    if (oval(x - 248, y + 13, 62, 74) || oval(x + 235, y - 111, 104, 51)) return p.y >= 129 ? M_RUST : M_AIR;
    if (oval(x - 144, y - 137, 122, 41) || oval(x + 22, y - 247, 136, 62))
        return p.y >= 258 || (p.y >= 146 && p.y < 190) ? M_OIL : M_AIR;
    if ((y > 181 && abs(x + 340 - y / 2) < 19) || (y > 193 && abs(x - 161 - y / 2) < 15)) return M_AIR;
    if (x > 0 && y < 25 && a > 370 && y < top && abs(x - 416) < 12) return M_CU_ORE;
    int band = mod(y + x / 8 + sq(x) / 6100, 68);
    Id rock = band < 3    ? M_LIME_ROCK
              : band < 16 ? M_SANDSTONE
              : band < 21 ? M_GRANITE
              : band < 25 ? M_PITCH
              : band < 38 ? M_SHALE
              : band < 41 ? M_BRICK
              : band < 59 ? M_CORESTONE
                          : M_GRANITE;
    if (y >= top && y - top <= 4 && y < 35) return y - top < 2 ? M_OPAL : M_SANDSTONE;
    static const Lens l[] = {{-291, -46, 63, 29, -7}, {-225, 41, 141, 24, 19}, {254, -97, 78, -16, -9},
                             {260, 86, 126, 22, -16}, {-69, 137, 93, 19, -31}, {-203, 212, 91, -18, 20},
                             {148, 228, 99, 20, -38}, {-47, 333, 125, 24, -4}, {255, 360, 50, -13, -8}};
    return veins(p, 0, l, COUNT(l), rock);
}

// Lacuna. Two high coral headlands shelter the lagoons. A second tide line
// marks the partially flooded passages below their floors.
static Id reef(int x, int y, int height) {
    if (y < 0 || y > height) return M_AIR;
    int branch = height - y, dx = abs(x);
    if (dx <= 2 || (dx <= 11 && (abs(dx - y + 9) < 2 || abs(dx - y + 23) < 2)) ||
        (dx == 11 && y >= 19 && branch > 2))
        return M_CORAL;
    if ((dx < 4 && branch < 4) || (abs(dx - 11) < 3 && abs(branch - 2) < 2)) return M_MOSS;
    return M_AIR;
}
static Id lacuna(Sample p) {
    int x = p.u, y = p.v, a = abs(x);
    int rim = a - 320;
    int d = abs(p.x);
    if (d < 240) {
        Id tip = reef(d - 171, 95 - p.y, 47);
        if (!tip) tip = reef(d - 218, 93 - p.y, 30);
        if (!tip) tip = reef(d - 121, 26 - p.y, 54);
        if (!tip) tip = reef(d - 139, 357 - p.y, 47);
        if (tip) return tip;
    }
    int top = 37 + max_i(0, 114 - a) / 2;
    if (a > 248) top = min_i(top, -137 + sq(rim) / 44);
    if (a > 344) top = -123 + (a - 344) * 2;
    if (a < 136) top = (a - 108) * 2;
    top = max_i(a >= 245 ? -142 : 0, top);
    int floor = 424 - sq(a) / 655;
    if (a > 439 - max_i(0, 90 - y) / 3 || y > floor) {
        if (!oval(a - 364, y - 312, 51, 28) && !oval(a - 445, y - 155, 23, 36)) return M_AIR;
    }
    if (oval(a - 256, y + 63, 53, 67)) return M_AIR;
    if (y < top) {
        if (p.y >= 22 && a > 110 && a < 280) return M_BRINE;
        return M_AIR;
    }
    if (oval(a - 207, y - 28, 91, 58)) return p.y >= 22 ? M_BRINE : M_AIR;
    if (oval(a - 202, y - 178, 114, 53) || oval(x, y - 186, 117, 67)) return p.y >= 191 ? M_WATER : M_AIR;
    if (oval(x + 59, y - 305, 121, 40) || oval(x - 123, y - 291, 84, 54)) return p.y >= 298 ? M_BRINE : M_AIR;
    int band = mod(y + sq(a) / 970 - x / 13, 77);
    Id rock = band < 4    ? M_MARBLE
              : band < 16 ? M_SKYROCK
              : band < 45 ? M_GLIMMER
              : band < 48 ? M_SAPPHIRE
              : band < 64 ? M_GNEISS
                          : M_DEEPSTONE;
    if (y - top <= 5 && y >= top) return y - top <= 1 ? M_CRYSTAL : M_QUARTZ;
    if (abs(floor - y) <= 4) return M_QUARTZ;
    static const Lens l[] = {{-328, 3, 40, -42, 11},    {336, 17, 44, 52, -9},   {-212, 116, 116, 19, 6},
                             {242, 111, 120, -16, -20}, {-28, 104, 117, 24, 6},  {-266, 250, 91, 21, 8},
                             {175, 245, 120, 21, -14},  {36, 364, 140, 27, -12}, {-142, 347, 84, -13, 12}};
    return veins(p, 1, l, COUNT(l), rock);
}

// Borealis. Each leaning column has an independent cap, shaded facet,
// exposed ice core and tapered root. Some are split by a cryogel seam.
static Id borealis(Sample p) {
    int x = p.x + (p.y - 100) / 6, a = abs(x), y = p.y;
    int column = (a + 28) / 57, dx = a - column * 57;
    static const int crown[][9] = {{0, 0, -42, -123, -78, -154, -66, -42, 75},
                                   {0, 0, -56, -96, -153, -37, -122, 13, 91}};
    static const int root[] = {382, 448, 374, 423, 337, 389, 312, 243, 186};
    if (column >= COUNT(root)) return M_AIR;
    int top = crown[x > 0][column] + abs(dx) * 2 + p.grain / 4;
    int base = root[column] - abs(dx) * 3 + p.grain / 3;
    if (column < 2) top = 0;
    if (y < top || y > base) return M_AIR;
    int u = p.u, v = p.v;
    if (oval(u + 221, v - 110, 109, 51)) return y >= 122 ? M_CRYO : M_AIR;
    if (oval(u - 200, v - 160, 108, 65)) return y >= 181 ? M_GLASS_DUST : M_AIR;
    if (oval(u + 26, v - 239, 124, 64)) return y >= 250 ? M_CRYO : M_AIR;
    int edge = min_i(y - top, base - y);
    if (edge < 3) return M_MARBLE;
    if (edge < 11) return M_ICE;
    if ((v < 30 + abs(dx) / 2 && column > 1) || v > 328 - a / 5 || column > 5) {
        int width = min_i((y - crown[x > 0][column]) / 2, (root[column] - y) / 3);
        if (abs(dx) == 27 || dx == 5 || abs(dx) == width - 6) return M_CRYSTAL;
        if (abs(dx + 6) < 5 && edge < 57) return M_ICE;
        if (abs(dx - 13) < 7 && edge > 32) return M_TI_ORE;
        return dx > 5 ? M_GLIMMER : dx < -12 ? M_PERMAFROST : M_SAPPHIRE;
    }
    int d = mod(p.u + p.v / 5, 59);
    Id rock = d < 3 ? M_MARBLE : d < 10 ? M_SKYROCK : d < 28 ? M_GLIMMER : d < 42 ? M_GNEISS : M_SKYROCK;
    static const Lens l[] = {{-245, 35, 74, 22, 12},    {237, 55, 78, -26, -16},  {32, 125, 94, 33, -27},
                             {-195, 194, 99, -24, -42}, {169, 278, 114, 26, -36}, {-121, 302, 104, 29, -31}};
    return veins(p, 2, l, COUNT(l), rock);
}

// Vesper. The two chimneys feed offset rifts. Their cooled glass walls
// protect the veins alongside the molten channels until broken by a drill.
static Id vesper(Sample p) {
    int x = p.u, y = p.v, a = abs(x);
    int cone = x > 0 ? 245 : -280, d = abs(x - cone), peak = x > 0 ? -151 : -84;
    int top = max_i(peak, peak + d - 37);
    if (a < 129) top = min_i(top, 4);
    int base = 433 - abs(x + 21) * 3 / 5;
    if (y < top || y > base || a > 439) {
        if (!oval(x - 398, y - 301, 41, 66) && !oval(x + 353, y - 329, 52, 36) &&
            !oval(x - 286, y + 95, 22, 39))
            return M_AIR;
    }
    int pipe = abs(x - cone + (y - peak) / 7);
    if ((d < 32 && y < peak + 43) || (pipe < 12 && y < 136) || oval(x - 196, y - 103, 63, 38) ||
        oval(x + 301, y - 80, 89, 47) || oval(x - 21, y - 268, 139, 70)) {
        if (y < peak + 24) return M_AIR;
        if (y > 183 && p.y < 270) return M_AIR;
        return M_LAVA;
    }
    // A brittle ash pocket sits high above the eastern fault.
    if (oval(x - 345, y - 111, 56, 52)) return p.y > 130 ? M_ASH : M_AIR;
    int fault = abs(a - 108 - y / 3);
    if (y > 84 && fault < 23) return M_AIR;
    if (y > 82 && fault < 27) return M_RUBY;
    if (y < top + 39 && d < 175 && d > 32 && mod(y - top, 24) < 3) return M_RUBY;
    if (abs(x + 364) < 24 && y > 287 && y < 347) return M_W_ORE;
    if ((y - top < 6 && d < 139) || (pipe < 17 && y < 129)) return M_CORESTONE;
    int band = mod(y - a / 2 + x / 8, 76);
    Id rock = band < 4    ? M_GRANITE
              : band < 37 ? M_OBSIDIAN
              : band < 56 ? M_BASALT
              : band < 61 ? M_CORESTONE
                          : M_DEEPSTONE;
    static const Lens l[] = {{-337, 20, 56, -28, 13},  {-176, 26, 68, 26, -24}, {315, 22, 75, 32, 33},
                             {-75, 144, 126, 34, -25}, {163, 32, 59, -26, 20},  {296, 197, 77, 32, 4},
                             {-258, 207, 67, 28, 7},   {-94, 344, 91, -21, 28}, {15, 369, 104, 24, -12}};
    return veins(p, 3, l, COUNT(l), rock);
}

// Eight faceted petals around a star. Fold each octant onto the same axis.
static Id rose(int x, int y) {
    int a = max_i(abs(x), abs(y)), b = min_i(abs(x), abs(y)), r = sq(x) + sq(y);
    int axis = min_i(b, (a - b) * 7 / 10);
    if (r > sq(82)) return M_AIR;
    if (r > sq(78)) return M_AMETHYST;
    if (r > sq(74)) return M_QUARTZ;
    if (r > sq(69)) return M_RIFTSTONE;
    if (r < sq(10)) return M_CRYSTAL;
    if (r < sq(16)) return M_QUARTZ;
    if (r < sq(20)) return M_AMETHYST;
    if (axis < 2) return M_MARBLE;
    int petal = abs((int)sqrt(r) - 44) + axis * 2;
    if (petal < 24) return petal > 19 ? M_AMETHYST : axis < 6 ? M_ECHO : M_GLIMMER;
    return M_AIR;
}

// Pilgrim. A hollow geode with ribs of iridium growing into pointed arches.
// In the central cavity the crystal tips meet to form a rose window.
static Id pilgrim(Sample p) {
    int x = p.x, y = p.y, a = abs(x), u = abs(p.u), v = p.v;
    int pillar = a < 272 ? 180 : 341, d = abs(a - pillar);
    int top = (pillar == 180 ? -165 : -71) + d * 2;
    int base = 447 - u * 3 / 5;
    if (a > 439 || y < min_i(top, a < 123 ? 0 : 117) || v > base) return M_AIR;
    if (y < 74 && a > 111) {
        if (y - top < 4 || d == 48) return M_QUARTZ;
        if (y - top < 10 || d == 47) return M_AMETHYST;
        if (d < 38 && y > top + 46) {
            if (d < 2 || d == 32) return M_MARBLE;
            if (y < top + 53 || d == 31) return M_AMETHYST;
            int jewel = abs(y - (pillar == 180 ? -31 : 37)) + 2 * d;
            if (jewel < 29) return jewel > 23 ? M_MARBLE : x > 0 ? M_CRYSTAL : M_AMETHYST;
            if (abs(jewel - 42) < 2) return M_QUARTZ;
            if (y > 42 && d < 22 - y / 4) return x > 0 ? M_CRYSTAL : M_AMETHYST;
            return M_AIR;
        }
        if (d >= 50 && d <= 53) return M_IR_ORE;
        if (d < 46 && y < top + 36) return M_GLIMMER;
    }
    int arch = max_i(100 + a * 2 / 3 - y, y - 358 + a / 3);
    if (a < 154 && arch < 15) {
        if (arch >= 0 || a > 139) return arch < 5 || a > 148 ? M_AMETHYST : M_QUARTZ;
        if (y >= 326) return M_ELECTRUM_GEL;
        if (y < 219 && a <= 2) return M_MARBLE;
        return rose(x, y - 233);
    }
    if (oval(u - 270, v - 148, 77, 61)) return y > 164 ? M_DUSK : M_AIR;
    int facet = mod(v + u * 2, 95);
    Id rock = facet < 4    ? M_AMETHYST
              : facet < 23 ? M_GLIMMER
              : facet < 44 ? M_RIFTSTONE
              : facet < 74 ? M_DEEPSTONE
                           : M_OBSIDIAN;
    static const Lens l[] = {{-244, 65, 94, -22, 20}, {275, 65, 118, 27, -17},  {-178, 173, 37, 80, -33},
                             {178, 171, 34, -92, 28}, {-296, 253, 92, 26, -28}, {268, 241, 117, 27, 15},
                             {-95, 367, 67, -18, 26}, {49, 387, 119, 23, -21}};
    return veins(p, 4, l, COUNT(l), rock);
}

// Solstice. The spacing of adjacent hexes is 108 by 94. Pick the nearest
// centre of the staggered rows, leaving a continuous wax wall between cells.
static Id solstice(Sample p) {
    int x = p.x, y = p.y - 10;
    int col = 0, row = 0, r = INT_MAX;
    int start = (int)div_floor(y - 42, 94);
    for (int j = start; j <= start + 1; j++) {
        int cx = (int)div_floor(x + 54 - 54 * mod(j, 2), 108) * 108 + 54 * mod(j, 2);
        int dx = abs(x - cx), dy = abs(y - (42 + j * 94));
        int d = max_i(dx * 2, dx + dy * 12 / 7);
        if (d < r) {
            r = d;
            row = j;
            col = cx;
        }
    }
    int a = abs(col);
    if (row < -1 || row > 4 || (row == -1 && (a < 162 || col <= -270 || a >= 380)) ||
        (row == 0 && a >= 432) || (row == 1 && a > 380) || (row == 2 && a > 324) || (row == 3 && a > 270) ||
        (row == 4 && col != 0 && col != -108))
        return M_AIR;
    int cy = 42 + row * 94;
    int dx = p.u - col, dy = p.v - cy - 10;
    int bed = max_i(abs(dx) * 2, abs(dx) + abs(dy) * 12 / 7);
    uint32_t kind = hash2(col, row, 519) % 6;
    if (r >= 104) return M_PITCH;
    if (r >= 99) return M_SANDSTONE;
    if (r >= 95) return M_HONEY;
    if (r >= 91) return M_BRICK;
    if (row == 0 && a <= 108) return col < 0 ? M_CORESTONE : M_SHALE;
    if ((kind == 0 || kind == 1 || kind == 2) && row != 2) {
        if (r >= 77) return M_CORESTONE;
        if (r >= 73) return M_OPAL;
        if (y >= cy + (kind == 0 ? -4 : 20)) return kind == 1 ? M_PHOTON_GEL : M_NECTAR;
        int tooth = abs(x - col);
        if ((tooth <= 4 && y < cy - 16 + 2 * (int)kind) || (tooth >= 12 && tooth < 17 && y < cy - 27))
            return M_HONEY;
        return M_AIR;
    }
    if (row == 2 && a == 0) {
        if (r < 51) return M_PHOTON_GEL;
        if (r < 65) return M_OPAL;
        if (r < 78) return M_CORESTONE;
    }
    if (bed < 53 || (bed > 65 && bed <= 69))
        return kind == 3 || (row == 2 && a == 324) ? M_AU_ORE : M_SOL_ORE;
    return bed > 77 ? M_CORESTONE : M_SHALE;
}

// Penumbra. A thin luminous crescent orbits in the eye of the halo.
// Pockets of inverted sea collect on the ceilings of the inner galleries.
static Id penumbra(Sample p) {
    int x = p.x, y = p.y - 223, a = abs(x);
    int r = (int)sqrt(sq(y) + sq(x * 5 / 9));
    int ring = abs((int)sqrt(sq(x) + sq((y + x / 6) * 5)) - 357);
    if (r < 126) {
        int d = sq(x) + sq(y);
        if (d <= sq(84)) {
            if (sq(x - 23) + sq(y + 17) > sq(93)) return d > sq(80) ? M_CRYSTAL : M_AMETHYST;
            if (d > sq(81)) return M_RIFTSTONE;
            if (oval(p.u, p.v - 223, 57, 54)) return M_UMB_ORE;
            return M_OBSIDIAN;
        }
        if (ring < 5 && y + x / 6 > 0) return M_ECHO;
        if (abs(ring - 32) < 3 && y + x / 6 > 0) return M_AMETHYST;
        if (oval(a - 167, y - 27, 23, 26)) return a < 166 ? M_AX_ORE : M_GLIMMER;
        return M_AIR;
    }
    int u = abs(p.u), v = p.v - 223;
    int rad = (int)sqrt(sq(v) + sq(u * 5 / 9));
    if (rad > 238 || rad < 139) {
        if (oval(u - 442, v - 117, 30, 31) || oval(u - 398, v + 161, 50, 28))
            return p.grain > 4 ? M_AMETHYST : M_RIFTSTONE;
        if (ring < 5 && y + x / 6 > 0) return M_ECHO;
        return M_AIR;
    }
    if (rad < 144 || rad >= 236) return M_AMETHYST;
    if (rad < 148) return M_QUARTZ;
    if (oval(u - 348, v + 18, 53, 67)) return p.y < 181 ? M_ANTIFLUID : M_AIR;
    if (oval(u - 164, v - 157, 87, 31)) return p.y < 380 ? M_ANTIFLUID : M_AIR;
    if (abs(rad - 190) < 14 && abs(v) > 64 && u > 110) return v < 0 ? M_UMB_ORE : M_AX_ORE;
    if (rad > 209 && rad < 225 && u > 186 && v < 60) return M_UMB_ORE;
    int shade = mod(rad, 35);
    return shade < 4 ? M_GLIMMER : shade < 18 ? M_RIFTSTONE : shade < 27 ? M_OBSIDIAN : M_DEEPSTONE;
}

// Asterion. Torn array panels, coolant tanks and a radial reactor.
// The ore predates the station. Most of it is behind the service corridors.
static Id station(Sample p) {
    int x = p.x, y = p.y, a = abs(x), u = abs(p.u), v = p.v;
    if (y >= 161 && y <= 318 && a <= 300) {
        int wall = abs(a - 254);
        if (y >= 178 + wall && y <= 299 - wall && wall <= 37) {
            if (wall >= 34 || y >= 296 - wall || y <= 181 + wall) return M_PLATING;
            if (y >= 212 && y <= 269) return y < 239 ? M_AIR : M_FERRO;
            if (wall % 13 < 3) return M_CRYSTAL;
            return M_GRAPHITE;
        }
        if (a >= 204 && abs(y - 195) < 6) return M_PLATING;
    }
    if (a >= 215) {
        // The outer starboard array has sheared off and drifted downwards.
        int drop = x > 357 ? 52 + (x - 357) / 5 : 0;
        int h = y - drop - 93;
        if (x >= 347 && x <= 365) return M_AIR;
        if (a <= 481 && abs(h) < 9) return abs(h) > 6 ? M_PLATING : abs(h) < 2 ? M_OPAL : M_GRAPHITE;
        int i = (a - 215) % 45, j = (abs(h) - 12) % 68;
        if (a < 485 && abs(h) >= 12 && abs(h) < 148 && (x > 0 || v > -45 + max_i(0, u - 386) / 2) &&
            !(x > 410 && v > 210 && v + (x - 410) > 285)) {
            if (i > 42 || j > 64) return M_AIR;
            if (i < 2 || j < 2 || i >= 41 || j >= 63) return M_PLATING;
            if (i == 4 || j == 5) return M_CRYSTAL;
            if (i % 10 == 1 || j % 12 == 4) return M_GLIMMER;
            return M_DEEPSTONE;
        }
        if (a < 469 && abs(h) < 12 && i <= 5) return M_PLATING;
    }
    if (a >= 111 && a <= 209 && y < 26) {
        int dx = abs(a - 158);
        if (y >= -70 && y >= -95 + dx && dx <= 42) {
            if (dx >= 39 || y <= -90 + dx || y % 28 == 0) return M_PLATING;
            if (y >= -52 && y <= -35) return dx % 11 < 2 ? M_GRAPHITE : M_ECHO;
            if (y < -53 && dx < 30 && dx % 14 < 7) return M_OPAL;
            return dx < 33 ? M_GRAPHITE : M_STONE;
        }
        if (dx <= 2 && y >= -148) return y <= -143 ? M_RUBY : M_PLATING;
        if (x < 0 && abs(y + 97 + sq(dx) / 48) <= 3) return dx <= 35 ? M_MARBLE : M_PLATING;
        if (x > 0 && dx <= 19 && abs(y + 112) <= 2) return M_PLATING;
        if (x > 0 && dx < 22 && y < -81 && y > -142 && abs(y + 112) % 10 == 0 && dx < 16 - (abs(y + 112) / 3))
            return M_OPAL;
    }
    if (a < 209 && y >= 0 && y < 49) {
        if (y == 9 || y == 37 || a == 204) return M_PLATING;
        if (a > 100 && y >= 16 && y <= 31) return a % 16 < 6 ? M_ECHO : M_GRAPHITE;
        if (y >= 16 && y <= 26 && a < 94 && a % 14 < 8) return y == 16 ? M_CRYSTAL : M_ECHO;
        if (y < 38) return M_GRAPHITE;
    }
    int r = (int)sqrt(sq(x) + sq(y - 208));
    if (r < 107) {
        if (r >= 101 || (r >= 77 && r <= 81)) return M_PLATING;
        if (r == 92 || r == 93) return M_RUBY;
        if (r >= 82) return M_GRAPHITE;
        if (r <= 47) return r <= 40 ? M_AE_ORE : M_CRYSTAL;
        if (min_i(min_i(a, abs(y - 208)), abs(a - abs(y - 208))) < 5) return M_PLATING;
        return M_AIR;
    }
    if ((u > 216 || v > 427 - u / 2 || y < 16) && !oval(u - 300, v - 361, 57, 43)) return M_AIR;
    if (abs(y - 151) < 15 && a > 120) return M_AIR;
    if (abs(y - 151) < 18 && a > 120) return M_PLATING;
    int seam = mod(v - u / 2, 57);
    Id rock = seam < 3 ? M_ECHO : seam < 26 ? M_GLIMMER : seam < 41 ? M_DEEPSTONE : M_STONE;
    static const Lens l[] = {{105, 81, 108, -22, -11}, {-151, 81, 78, 27, -19}, {-143, 231, 75, 41, -33},
                             {166, 219, 43, 52, 2},    {114, 304, 83, -26, 7},  {-18, 351, 130, 24, 6},
                             {-300, 365, 52, 22, -16}, {298, 356, 42, -21, 6}};
    return veins(p, 7, l, COUNT(l), rock);
}

// The landing cut is level across thirteen factory tiles. The inlaid
// chevrons mark the pad centre without blocking construction or drilling.
static Id landing(Sample p, int site, Id id) {
    static const Id tile[] = {M_SANDSTONE, M_MARBLE, M_GLIMMER,  M_CORESTONE,
                              M_RIFTSTONE, M_BRICK,  M_OBSIDIAN, M_PLATING};
    static const Id beacon[] = {M_OPAL, M_CRYSTAL, M_MOSS, M_RUBY, M_AMETHYST, M_OPAL, M_AMETHYST, M_CRYSTAL};
    int a = abs(p.x), y = p.y;
    if (y < 0) return M_AIR;
    if (y <= 1) return a < 3 || (a > 87 && a % 6 < 3) ? beacon[site] : tile[site];
    if (a + y <= 17) {
        if (a + y == 9 || a + y == 14) return beacon[site];
        return a + y >= 17 ? tile[site] : M_GRAPHITE;
    }
    if (y <= 6 && a <= 83) {
        if (y == 4 && a % 16 < 14) return beacon[site];
        return y == 6 ? tile[site] : M_STONE;
    }
    if (y <= 12 && a >= 84 && a <= 101 && a + y <= 104) {
        if (y > 3 && a + y < 102 && (a - y) % 6 == 0) return beacon[site];
        return M_GRAPHITE;
    }
    if (y < 38 && !rigid(id)) id = tile[site];
    if (y < 12) return id;
    static const Lens cuts[][2] = {
        {{-13, 49, 99, 23, -9}, {57, 77, 45, -12, 2}},   {{23, 56, 95, 21, 16}, {-61, 74, 52, -15, -8}},
        {{-19, 51, 84, 22, -22}, {66, 48, 46, -14, 13}}, {{34, 54, 97, 21, 25}, {-53, 70, 64, -16, -11}},
        {{-9, 57, 97, 26, -4}, {58, 84, 43, -14, 2}},    {{-25, 49, 91, 23, 12}, {66, 26, 53, -13, -2}},
        {{25, 53, 98, 24, 12}, {-62, 68, 52, -16, -14}}, {{-22, 58, 92, 20, -9}, {64, 63, 45, -15, 8}}};
    return veins(p, site, cuts[site], 2, id);
}

// A few grains already in free fall draw attention to unstable reservoirs.
// Wake just the small moving column. Enclosed pools can sleep until pierced.
static Id fall(Sample p, int site) {
    static const struct {
        int x, y, len;
        Id id;
    } stream[] = {{-231, 62, 53, M_RUST},       {-193, 128, 47, M_WATER}, {210, 95, 63, M_GLASS_DUST},
                  {345, 61, 56, M_ASH},         {259, 79, 63, M_DUSK},    {-216, 32, 36, M_NECTAR},
                  {-355, 201, 64, M_ANTIFLUID}, {254, 213, 21, M_FERRO}};
    int dx = abs(p.x - stream[site].x), dy = p.y - stream[site].y;
    if (dx > 2 || dy < 0 || dy > stream[site].len) return M_AIR;
    if ((dy > 28 && dy % 11 < 3) || (dx == 2 && p.grain > 0)) return M_AIR;
    return stream[site].id;
}

void belt_generate(World *w, Chunk *c) {
    static Id (*const body[])(Sample) = {ferrum,  lacuna,   borealis, vesper,
                                         pilgrim, solstice, penumbra, station};
    _Static_assert(BELT_STRIDE % CH == 0, "Belt zones must contain whole chunks");
    Pos zone = div_floor(c->x * CH, BELT_STRIDE) + BELT_COUNT / 2;
    int site = mod(zone, BELT_COUNT);
    Point q = belt_site(w->seed, site, div_floor(zone, BELT_COUNT));
    Pos left = c->x * CH - q.x, top = c->y * CH - q.y;
    if (left + CH <= -BELT_RX || left >= BELT_RX || top + CH <= -BELT_UP || top >= BELT_DOWN) return;
    uint32_t seed = hash2(q.x, q.y, w->seed);
    for (int j = 0; j < CH; j++) {
        int y = (int)top + j;
        if (y < -BELT_UP || y >= BELT_DOWN) continue;
        int dx[CH], dy[CH], fine[CH];
        int normal = ambient(q.y + y);
        noise_row((int)left, y, 39, seed, dx);
        noise_row((int)left, y, 53, seed + 1, dy);
        noise_row((int)left, y, 11, seed + 2, fine);
        for (int i = 0; i < CH; i++) {
            int x = (int)left + i;
            if (abs(x) >= BELT_RX) continue;
            int grain = fine[i] + (int)(hash2(x, y, seed) & 7) - 3;
            Sample p = {x, y, x + dx[i] * 2 / 3 + grain / 4, y + dy[i] * 2 / 3 - grain / 4, grain};
            Id id = body[site](p);
            if (abs(x) <= 104 && y <= 102) id = landing(p, site, id);
            if (!id) {
                id = fall(p, site);
                if (!id) continue;
                c->pending |= block_bit(i, j);
            }
            int temperature = (id == M_PERMAFROST || id == M_ICE) ? -22 : normal;
            if (id == M_LAVA || id == M_CRYO) temperature = mat[id].temp;
            c->c[j * CH + i] = heated(id, temperature);
        }
    }
}
