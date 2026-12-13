#include "lands.h"

// Interpolate between neighboring fault lines. Coordinates are relative
// to the landing, so the same fold continues across any chunk boundary.
static int bend(uint32_t seed, int x, int period, int amplitude) {
    int k = (x + 4096) / period, u = (x + 4096) % period;
    int a = (int)(scramble(seed + k) & 255) - 128;
    int b = (int)(scramble(seed + k + 1) & 255) - 128;
    return (a * (period - u) + b * u) * amplitude / (128 * period);
}

static void mantle(LandPatch *p) {
    if (p->y + CH <= -56) return;
    uint32_t seed = p->seed;
    static const Id layer[] = {M_OBSIDIAN, M_OBSIDIAN,  M_CORESTONE, M_BASALT,  M_BASALT,    M_DEEPSTONE,
                               M_OBSIDIAN, M_CORESTONE, M_CORESTONE, M_GRANITE, M_CORESTONE, M_OBSIDIAN};
    int warp[CH];
    for (int j = 0; j < CH; j++) warp[j] = bend(seed + 852, p->y + j, 172, 37) + bend(seed + 329, p->y + j, 33, 6);
    for (int x = p->x; x < p->x + CH; x++) {
        int r = abs(x), slope = max_i(0, r - 455);
        if (r >= 1576) continue;
        int f = bend(seed, x, 114, 42) + bend(seed + 42, x, 24, 11) + bend(seed + 93, x, 5, 3);
        int reach = (int)sqrt(1576 * 1576 - r * r);
        int bottom = 435 + reach * 45 / 100 + f;
        int top = 435 - (int)sqrt(1121 * 1121 - slope * slope) * 435 / 1121 + f;
        int edge = x < 0 ? -224 - x : x - 159;
        if (edge < 80) top = f * max_i(0, edge) / 80;
        int tilt = bend(seed + 964, x, 320, 88) - x / 5;
        int fold = bend(seed + 362, x, 134, 63);
        int shear = bend(seed + 918, x, 414, 41);
        for (int y = max_i(top, p->y); y <= min_i(bottom, p->y + CH - 1); y++) {
            int d = y + tilt + f + 2048 + warp[y - p->y] * fold / 45 + y * shear / 160;
            Id m = layer[(d / 13) % COUNT(layer)];
            if (d % 233 < 12) m = M_OBSIDIAN;
            if (d % 233 < 5) m = M_CORESTONE;
            if (d % 233 < 2 && fold > 6) m = M_V_ORE;
            if (d % 233 == 0 && fold > 32) m = M_RUBY;
            if (y < top + 4) m = M_OBSIDIAN;
            land_set(p, x, y, m);
        }
    }
}

// Six folded Tantalite lenses. Each has at least 87 columns of 47 ore
// cells between the outer crust and the city (24,534 cells in total).
static void lodes(LandPatch *p) {
    for (int i = 0; i < 6; i++) {
        uint32_t s = hash2(i, 353, p->seed);
        int cx = 158 * i - 395 + (int)(s % 27) - 13;
        int cy = 226 + 104 * ((i + (p->seed & 1)) % 2) + (int)((s >> 8) % 66);
        if (!land_intersects(p, cx, cy, 90, 110)) continue;
        int shear = (int)((s >> 16) % 11) - 5;
        for (int x = max_i(cx - 86, p->x); x <= min_i(cx + 86, p->x + CH - 1); x++) {
            int u = x - cx, dy = cy + u * shear / 9 + bend(s, x, 19, 9);
            int h = 33 - u * u / 181 + bend(s + 384, x, 11, 7) + bend(s + 65, x, 5, 3);
            if (abs(u) <= 43) h = max_i(h, 23);
            if (h <= 0) continue;
            int shell = 9 + bend(s + 51, x, 12, 7);
            for (int y = max_i(p->y, dy - h - shell); y <= min_i(p->y + CH - 1, dy + h + shell); y++) {
                int v = abs(y - dy) - h;
                if (v > 0) land_set(p, x, y, v < shell / 2 ? M_W_ORE : v == shell - 1 ? M_RUBY : M_OBSIDIAN);
            }
            for (int y = max_i(dy - h, p->y); y <= min_i(dy + h, p->y + CH - 1); y++) land_set(p, x, y, M_TA_ORE);
        }
    }
}

static void vein(LandPatch *p, int x, int top, int end, Id m) {
    int first = max_i(p->y, top), last = min_i(end, p->y + CH - 1);
    if (first > last || (unsigned)(x - p->x) >= CH) return;
    Cell *v = land_cell(p, x, first);
    for (int i = 0; i <= last - first; i++) v[CH * i] = cell(m);
}

// Obsidian blades cool in long flutes. A thin, bright seam runs up
// their sunward edge. Some of the larger ones curve around the eye.
static void blade(LandPatch *p, int x, int y, int w, int h, int lean) {
    if (!land_intersects(p, x, y - h / 2, 3 * w / 2 + abs(lean) + 6, h / 2 + 1)) return;
    uint32_t s = hash2(x, y, p->seed);
    int knee = h / 4 + (int)(s % h) / 5;
    for (int j = max_i(y - h, p->y); j <= min_i(y, p->y + CH - 1); j++) {
        int t = j - y + h, r = t < knee ? w * t / knee : w + (t - knee) * w / (h - knee) / 3;
        int n = bend(s, j, 17, w / 10 + 1) + bend(s + 53, j, 4, 2);
        if (t > h * 3 / 4) r = r * (h - t) * 4 / h;
        int axis = x + lean * (h - t) / h + n;
        int a = axis - r * 2 / 3, b = axis + r / 2;
        for (int i = max_i(axis - r, p->x); i <= min_i(axis + r, p->x + CH - 1); i++) {
            Id m = i < a ? M_GRANITE : i < b ? M_CORESTONE : M_OBSIDIAN;
            if (i < axis - r + 2 || i == a) m = M_V_ORE;
            if (i == b || i > b + r / 3) m = M_DEEPSTONE;
            if (i > axis - r + 3 && i < a - 2) m = M_BRICK;
            if (i == axis + r - 1) m = M_CORESTONE;
            if (abs(i - a) <= (r > 25) && t < h * 3 / 4) m = t < knee / 2 ? M_OPAL : M_RUBY;
            if (i > axis + n && i < axis + n + r / 5 && t > knee) m = M_OBSIDIAN;
            land_set(p, i, j, m);
        }
    }
}

static void caldera(LandPatch *p) {
    int cx = 815 + (int)(p->seed % 127) - 63;
    int h = 390 + (int)(scramble(p->seed + 142) % 135);
    if (!land_intersects(p, cx, -h / 2, 542, h / 2 + 222)) return;
    for (int x = p->x; x < p->x + CH; x++) {
        int u = abs(x - cx), d = max_i(0, u - 92), rise = max_i(0, 420 - d);
        if (u > 512) continue;
        int n = bend(p->seed + 62, x, 53, 19) + bend(p->seed + 150, x, 11, 6) + bend(p->seed + 31, x, 3, 3);
        int rim = -rise * rise * h / (420 * 420) + n;
        int gorge = -h + 104 - u * u / 45 + n / 3;
        int top = u <= 65 ? gorge : rim;
        int slag = (x < cx ? 1 : -1) * bend(p->seed, x, 89, 54);
        int root = 124 + n - u / 5;
        for (int y = max_i(p->y, top); y <= min_i(p->y + CH - 1, root); y++) {
            int z = y - top;
            int k = (y + 1024 + (h * (435 - d) / 900) + slag + n) / 24 % 6;
            Id m = k < 2 ? M_OBSIDIAN : k < 4 ? M_CORESTONE : k < 5 ? M_BASALT : M_DEEPSTONE;
            if (z < 9) m = M_OBSIDIAN;
            if (z < 3) m = M_CORESTONE;
            if (u <= 65 && z < 8) m = M_CORESTONE;
            if (u < 366 && u > 65 && z >= 4 && z < 10 + n / 5) m = z == 5 ? M_RUBY : M_V_ORE;
            if (u < 206 && u > 65 && z == 4) m = M_OPAL;
            land_set(p, x, y, m);
        }
        if (u <= 65) {
            vein(p, x, -h + 40, top - 1, M_LAVA);
        }
        if (u > 6) {
            // Sinuous lateral cracks taper off on the cone's flanks.
            for (int i = 1; i <= 3; i++) {
                int offset = 73 * i + u / 3 + bend(p->seed + i, x, 27, 20) + n / 2;
                int dike = offset - h + 44 * i;
                int width = 6 + n / 6 - u / 41;
                if (dike - width > top + 11 && dike + width < root && width > 0) {
                    vein(p, x, dike - width, dike + width, M_V_ORE);
                    land_set(p, x, dike, M_RUBY);
                }
            }
        }
    }
    // A brief shower of live embers when the vent first wakes.
    if (land_intersects(p, cx, -h - 42, 119, 96)) {
        for (int i = 0; i < 83; i++) {
            uint32_t s = hash2(i, 497, p->seed);
            int dy = (int)(s % 156), dx = ((int)((s >> 10) % 125) - 62) * (110 + dy) / 163;
            int y = 36 - h - dy + dx * dx / 150;
            for (int j = 0; j <= i % 4; j++) {
                Cell *c = land_cell(p, cx + dx, y + j);
                if (c && !c->id) {
                    *c = cell(M_EMBER);
                    c->vx = dx / 30;
                    c->vy = -5;
                }
            }
        }
    }
    // The throat is visible through the cut face, under the lava lake.
    for (int y = max_i(-h + 90, p->y); y < min_i(123, p->y + CH); y++) {
        int mid = cx + (bend(p->seed + 44, y, 73, 42) + bend(p->seed + 59, y, 19, 7)) * min_i(70, y + h - 90) / 70;
        int width = 11 + bend(p->seed + 215, y, 61, 8);
        for (int x = max_i(mid - width - 8, p->x); x <= min_i(mid + width + 8, p->x + CH - 1); x++) {
            int u = abs(x - mid) - width;
            land_set(p, x, y, u < -4 ? M_V_ORE : u < 0 ? M_RUBY : u < 3 ? M_CORESTONE : M_OBSIDIAN);
        }
    }
}

// The eye hangs in the cleft between two opposed fans of volcanic glass.
static void eye(LandPatch *p, int cx, int cy) {
    if (!land_intersects(p, cx, cy, 174, 174)) return;
    for (int y = p->y; y < p->y + CH; y++)
        for (int x = p->x; x < p->x + CH; x++) {
            int a = abs(x - cx), b = abs(y - cy), d = a * a + b * b;
            int uv = a + b, edge = a + 2 * b;
            if (d > 147 * 147 && d < 153 * 153 && (a > 12 && b > 12))
                land_set(p, x, y, d < 149 * 149 ? M_OPAL : M_BRICK);
            if (d > 121 * 121 && d < 135 * 135)
                land_set(p, x, y, d > 130 * 130 ? M_OBSIDIAN : d < 124 * 124 ? M_RUBY : M_CORESTONE);
            if (min_i(a, b) * 4 + max_i(a, b) < 173 && d > 107 * 107)
                land_set(p, x, y, min_i(a, b) < 2 ? M_OPAL : M_V_ORE);
            if (uv + min_i(a, b) * 2 < 119 || d < 56 * 56) {
                Id m = uv + min_i(a, b) * 2 < 99 ? M_RUBY : M_V_ORE;
                if (d < 54 * 54) m = M_CORESTONE;
                if (d < 47 * 47) m = M_OBSIDIAN;
                if (edge < 64) m = M_RUBY;
                if (edge < 57) m = M_OPAL;
                if (a * 4 + b < 42) m = M_OBSIDIAN;
                land_set(p, x, y, m);
            }
        }
}

static void ridge(LandPatch *p) {
    if (p->y >= 306) return;
    int cx = -794 + (int)(scramble(p->seed + 1) % 109) - 54;
    int h = 484 + (int)(scramble(p->seed + 20) % 98);
    for (int sign = -1; sign <= 1; sign += 2) {
        blade(p, cx + sign * 307, 89, 76, h + 295, -sign * 154);
        blade(p, cx + sign * 334, 89, 45, h + 59, sign * 61);
        blade(p, cx + sign * 198, 89, 63, h - 50, -sign * 84);
        blade(p, cx + sign * 135, 89, 34, h - 115, sign * 8);
    }
    eye(p, cx, -h);
    caldera(p);
    for (int i = 0; i < 26; i++) {
        uint32_t s = hash2(i, 384, p->seed);
        int x = (i < 13 ? -1 : 1) * (335 + (i % 13) * 78 + (int)(s % 43));
        if (x > 478 && x < 1080) continue;
        int height = 116 + (int)((s >> 9) % 226);
        int depth = max_i(0, abs(x) - 1000) / 2;
        blade(p, x, 146 + depth, 15 + (int)(s % 36), height + 84 + depth, (int)((s >> 16) % 129) - 64);
    }
    for (int side = -1; side <= 1; side += 2) {
        int x = side < 0 ? -299 : 232;
        int height = 157 + (int)(hash2(side, 53, p->seed) % 95);
        blade(p, x, 48, 31, height, side * 49);
        blade(p, x + 24 * side, 37, 15, height * 3 / 4, -side * 4);
        blade(p, x - 23 * side, 28, 13, 98, -side * 13);
        blade(p, x - 41 * side, 17, 6, 57, side * 3);
    }
}

// The mines are marked by lamps made of two concentric brass hoops.
// The long stem and the open spaces are cut out of the surrounding rock.
static void lamp(LandPatch *p, int cx, int cy, int length, int scale) {
    if (!land_intersects(p, cx, cy, scale * 22, length)) return;
    for (int x = p->x; x < p->x + CH; x++) {
        int r = abs(x - cx);
        if (r <= scale) vein(p, x, cy - length, cy - 11 * scale, r ? M_BRICK : M_AU_ORE);
        if (r > scale * 21) continue;
        for (int y = max_i(cy - 20 * scale, p->y); y <= min_i(cy + 22 * scale, p->y + CH - 1); y++) {
            int d = abs(y - cy), q = r * r + d * d;
            Id m = M_AIR;
            if (q >= 169 * scale * scale && q < 256 * scale * scale) m = q < 196 * scale * scale ? M_OPAL : M_BRICK;
            if (r + 3 * d <= 21 * scale || d + 3 * r <= 22 * scale) m = M_BRICK;
            if (r + d <= 15 * scale) m = M_OBSIDIAN;
            if (r + d <= 12 * scale) m = M_AU_ORE;
            if (2 * r + d <= 15 * scale) m = M_RUBY;
            if (2 * r + d <= 10 * scale) m = M_OPAL;
            if (m) land_set(p, x, y, m);
        }
    }
}

// The landing sits on the crown of a natural basalt arch.
static void vault(LandPatch *p) {
    if (!land_intersects(p, -19, 85, 232, 81)) return;
    for (int x = p->x; x < p->x + CH; x++) {
        int u = abs(x + 19);
        if (u > 216) continue;
        int rough = bend(p->seed + 228, x, 23, 6) + bend(p->seed + 71, x, 5, 3);
        int arch = 28 + u * u / 570;
        int floor = 137 - u * u / 1155 + rough;
        int roof = arch + rough;
        if (floor < roof) continue;
        vein(p, x, roof - 7, roof, M_OBSIDIAN);
        vein(p, x, roof + 1, floor - 1, M_AIR);
        vein(p, x, floor, floor + 6, M_CORESTONE);
        vein(p, x, max_i(roof + 1, 108), floor - 1, M_LAVA);

        if (roof < 96) land_set(p, x, roof - 2, M_V_ORE);
        if (u < 186) {
            int depth = 19 + u * u / 570;
            vein(p, x, depth - 2, depth + 1, M_CORESTONE);
            land_set(p, x, depth, M_RUBY);
            if (u % 37 <= 1) vein(p, x, depth - 4, depth + 3, M_OPAL);
        }
    }
    for (int i = -4; i <= 4; i++) {
        int x = i * 37 - 19;
        int roof = 26 + i * i * 37 * 37 / 570;
        if (!i || abs(i) == 3)
            lamp(p, x, !i ? 67 : 78, !i ? 49 : 39, !i ? 2 : 1);
        else {
            for (int j = -6; j <= 6; j++) {
                int y = roof + 24 - 3 * abs(j);
                vein(p, x + j, roof - 5, y, abs(j) > 3 ? M_CORESTONE : j ? M_V_ORE : M_RUBY);
                if (abs(j) < 2) land_set(p, x + j, y, M_OPAL);
            }
        }
    }
    for (int i = -4; i <= 4; i++) {
        int x = i * 44 + 5;
        uint32_t s = hash2(i, 90, p->seed);
        int h = 25 + (int)(s % 8);
        blade(p, x, 132, 9, abs(i) < 2 ? 21 : h, (int)(s % 14) - 7);
        blade(p, x + 9, 126, 5, 21, 7);
    }
}

// Narrow seams of vanadinite and secondary ores in the folded mantle.
// Pick anchors on a coarse grid, then draw only the nearby clusters.
static void seams(LandPatch *p) {
    if (p->y + CH < 50) return;
    static const Id minerals[] = {M_W_ORE, M_V_ORE, M_AU_ORE, M_V_ORE, M_IR_ORE, M_NB_ORE, M_ZR_ORE, M_FE_ORE};
    for (int j = max_i(1, p->y / 94 - 1); j <= (p->y + CH + 109) / 94; j++)
        for (int i = (p->x - 228) / 127; i <= (p->x + CH + 228) / 127; i++) {
            uint32_t s = hash2(i, j, p->seed + 924);
            int cx = i * 127 + (int)(s % 107) - 53, cy = j * 94 + (int)((s >> 8) % 69) - 34;
            if (!land_intersects(p, cx, cy, 89, 73)) continue;
            Id ore = minerals[(s >> 16) % COUNT(minerals)];
            int tilt = (int)((s >> 20) % 12) - 6;
            int width = 29 + (int)((s >> 24) % 57);
            int thick = 4 + (int)((s >> 11) % 15);
            for (int x = max_i(cx - width, p->x); x <= min_i(cx + width, p->x + CH - 1); x++) {
                int u = x - cx, mid = cy + tilt * u / 10 + bend(s, x, 18, 10);
                int h = thick * (width - abs(u)) / width + bend(s + 793, x, 6, 5);
                for (int y = max_i(p->y, mid - h); y <= min_i(p->y + CH - 1, mid + h); y++) {
                    Cell *v = land_cell(p, x, y);
                    if (v->id == M_AIR || y < 52) continue;
                    Id m = ore;
                    if ((s & 4) && abs(y - mid) < h / 4) m = M_CORESTONE;
                    if ((s & 8) && y - mid == -h) m = M_RUBY;
                    if ((s & 3) == 1 && y > mid + h / 2) m = M_OBSIDIAN;
                    *v = cell(m);
                }
            }
        }
}

// Sealed side chambers with alternating shallow lava pans and druses.
static void grotto(LandPatch *p, int cx, int cy, int radius, int height, bool pool) {
    if (!land_intersects(p, cx, cy, radius, height + 35)) return;
    uint32_t s = hash2(cx, cy, p->seed);
    for (int x = p->x; x < p->x + CH; x++) {
        int u = x - cx;
        if (abs(u) > radius) continue;
        int reach = height * (radius * radius - u * u) / (radius * radius);
        int roof = cy - reach + bend(s, x, 32, 15) + bend(s + 41, x, 8, 6);
        int floor = cy + reach / 2 + bend(s + 72, x, 45, 9) + bend(s + 64, x, 9, 5);
        if (floor <= roof) continue;
        vein(p, x, roof - 6, roof, M_OBSIDIAN);
        vein(p, x, roof + 1, floor - 1, M_AIR);
        vein(p, x, floor, floor + 7, M_CORESTONE);
        if (pool) vein(p, x, max_i(roof + 1, cy + height / 3), floor - 1, M_LAVA);
        int spike = abs((x + 4096 + bend(s + 424, x, 75, 22)) % 37 - 18);
        int depth = (18 - spike) * max_i(0, bend(s + 75, x, 65, 16) + 12) / 11;
        if (depth > 4 && floor - roof > depth + 9) {
            vein(p, x, roof, roof + depth, M_V_ORE);
            vein(p, x, roof + depth - 2, roof + depth, pool ? M_RUBY : M_AMETHYST);
        }
        if (!pool && floor - roof > 20 && spike < 9) {
            int tip = floor - (9 - spike) * (11 + bend(s + 27, x, 37, 7)) / 6;
            vein(p, x, tip, floor, M_W_ORE);
            land_set(p, x, tip, M_OPAL);
        }
    }
    if (!pool) {
        int x = cx + (int)(s % 57) - 28;
        blade(p, x, cy + height / 2 + 9, 13, height + 13, 19);
        blade(p, x - 25, cy + height / 2 + 14, 9, height * 3 / 4, -9);
        blade(p, x + 16, cy + height / 2 + 16, 8, height * 2 / 3, 24);
    }
}

// A viaduct over the buried lake. Each span has a basalt vault, a gold
// intrados and an open gallery between the arch and the road.
enum { ROAD = 804, SPAN = 180, LAKE = 920 };
static void viaduct(LandPatch *p) {
    for (int x = p->x; x < p->x + CH; x++) {
        int u = abs(x);
        if (u > 859) continue;
        int d = abs(u % SPAN - SPAN / 2);
        int arch = ROAD + 97 - (int)sqrt(max_i(0, 79 * 79 - d * d));
        if (d > 76) {
            vein(p, x, ROAD, LAKE + 14, M_BASALT);
            vein(p, x, LAKE - 6, LAKE + 16, M_CORESTONE);
            if (d == 79) vein(p, x, ROAD + 11, LAKE - 8, M_BRICK);
            if (d >= 85) vein(p, x, ROAD + 12, LAKE - 14, d == 85 ? M_GRANITE : M_OBSIDIAN);
        } else {
            if (u % 14 < 3) vein(p, x, ROAD + 7, arch, M_DEEPSTONE);
            vein(p, x, arch - 3, arch + 6, M_BASALT);
            vein(p, x, arch + 6, arch + 7, M_AU_ORE);
            if (d < 6) vein(p, x, arch - 4, arch + 10, d < 2 ? M_RUBY : M_BRICK);
        }
        vein(p, x, ROAD, ROAD + 8, M_OBSIDIAN);
        vein(p, x, ROAD, ROAD + 1, M_GRANITE);
        land_set(p, x, ROAD + 6, M_V_ORE);
        if (u % 45 == 0) vein(p, x, ROAD - 6, ROAD - 1, M_BRICK);
    }
    for (int k = -4; k < 4; k++) lamp(p, k * SPAN + SPAN / 2, 871, 43, 1);
}

// Each kiln house has a domed roof, a finial and rows of firelit
// lancet windows. The wider central house has a tall open gate.
static void kiln(LandPatch *p, int cx, int w, int h) {
    int lintel = ROAD - h;
    if (!land_intersects(p, cx, ROAD, w + 7, h + w + 32)) return;
    for (int x = p->x; x < p->x + CH; x++) {
        int u = abs(x - cx);
        if (u > w + 6) continue;
        for (int y = max_i(lintel, p->y); y < min_i(ROAD, p->y + CH); y++) {
            int d = y - lintel, edge = w - u;
            if (d < 6 || d == h - 4 || d == h - 8 || d == h / 2) {
                land_set(p, x, y, d == 2 || d == h / 2 ? M_AU_ORE : M_BRICK);
            } else if (edge >= 0) {
                Id m = edge <= 2 ? M_GRANITE : edge <= 5 ? M_CORESTONE : M_OBSIDIAN;
                int col = u % 12, row = (d - 6) % 29;
                if (edge > 6 && col <= 3 && row >= 4 + col && row < 21) {
                    uint32_t window = hash2((x - cx) / 12, (d - 6) / 29, p->seed);
                    m = window % 5 == 0 ? M_BASALT : col == 3 ? M_BRICK : window % 3 ? M_OPAL : M_RUBY;
                }
                if (!cx && u < 15 && y > ROAD - 57 + u) m = u > 11 ? M_AU_ORE : M_AIR;
                land_set(p, x, y, m);
            }
        }
        if (u > w) continue;
        int roof = lintel - (int)sqrt(w * w - u * u);
        vein(p, x, roof, lintel - 1, u % 12 < 3 ? M_BRICK : M_CORESTONE);
        vein(p, x, roof, roof + 1, M_AU_ORE);
        if (u <= 2) vein(p, x, lintel - w - 23, lintel - w, u == 0 ? M_OPAL : M_BRICK);
        if (u <= 5) vein(p, x, lintel - w - 18 + u, lintel - w - 8 - u, M_RUBY);
    }
}

static void city(LandPatch *p) {
    if (!land_intersects(p, 0, 742, 974, 292)) return;
    for (int x = p->x; x < p->x + CH; x++) {
        int r = abs(x);
        if (r > 967) continue;
        int t = r * r / 1000;
        int roof =
            518 + t / 3 + bend(p->seed + 41, x, 94, 36) + bend(p->seed + 63, x, 22, 13) + bend(p->seed + 71, x, 5, 4);
        int floor = 949 - t / 5 + bend(p->seed + 634, x, 76, 17) + bend(p->seed + 631, x, 9, 5);
        if (floor <= roof) continue;
        vein(p, x, roof - 9, roof, M_OBSIDIAN);
        vein(p, x, roof + 1, floor - 1, M_AIR);
        vein(p, x, floor, floor + 9, M_CORESTONE);
        vein(p, x, LAKE, floor - 1, M_LAVA);
        if (r % 57 < 4) vein(p, x, roof, roof + 8, M_RUBY);
        int tooth = max_i(0, 19 - abs(r % 57 - 28));
        if (tooth > 0) vein(p, x, roof - 2, roof + tooth, M_CORESTONE);
    }
    viaduct(p);
    for (int k = -4; k <= 4; k++) {
        uint32_t s = hash2(k, 496, p->seed);
        int h = k ? 64 + (int)(s % 77) - abs(k) * 9 : 168;
        int w = k ? 22 + (int)((s >> 9) % 19) : 51;
        for (int j = -1; j <= 1; j += 2)
            if (!k || (s & (j < 0 ? 4 : 16))) kiln(p, k * SPAN + j * (w + 17), 15, k ? h * 2 / 3 : 116);
        kiln(p, k * SPAN, w, h);
    }
}

void pyra_generate(LandPatch *p) {
    if (p->y + CH <= -800 || p->y >= 1200) return;
    mantle(p);
    ridge(p);
    seams(p);
    vault(p);
    for (int sign = -1; sign <= 1; sign += 2) {
        uint32_t s = hash2(sign, 812, p->seed);
        grotto(p, sign * 720, 240 + (int)(s % 68), 154 + (int)((s >> 8) % 58), 74 + (int)((s >> 16) % 61), sign > 0);
        grotto(p, sign * 1030, 404 + (int)(s % 71), 168 + (int)((s >> 11) % 48), 98 + (int)((s >> 8) % 43), sign < 0);
        grotto(p, sign * 1260, 541 + (int)(s % 68), 118 + (int)((s >> 7) % 62), 73 + (int)((s >> 14) % 49), sign > 0);
    }
    city(p);
    lodes(p);

    // Start cold rock in equilibrium so digging does not wake the whole
    // mantle through heat conduction. Lava and airborne embers stay hot.
    int t = ambient(LAND_Y);
    for (int i = 0; i < AREA; i++)
        if (rigid(p->cells[i].id)) p->cells[i].t = t;
}
