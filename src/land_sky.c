#include "land_sky.h"

// Positions are in nominal 360x204 pixels relative to the horizon.
// The camera tracks the horizon slowly. A second, nearer plane scrolls
// independently. Both are cached on arrival, before moving effects.
enum { WIDTH = 768, HEIGHT = 320, MID = WIDTH / 2, SEA = 240 };
typedef struct {
    Color zenith, air, dawn, mist, fleck;
} Weather;
static const Weather skies[] = {{0x101649, 0x116ab0, 0x2dd6dc, 0xffedb4, 0xb0ffff},
                                {0x0a0e35, 0x352078, 0xa058c3, 0xffb7eb, 0xb7faff},
                                {0x15334e, 0x208783, 0xb4d36a, 0xffde86, 0xe8ff77},
                                {0x100d27, 0x531630, 0xcd3729, 0xff981d, 0xff8838}};

// Warped stream of stardust high above the atmosphere. Sample a small
// noise lattice so cold starts also fit in a frame.
static int8_t field[64][64];
static float noise(float x, float y) {
    int i = (int)floorf(x), j = (int)floorf(y);
    float u = x - i, v = y - j;
    u *= u * (3 - 2 * u);
    v *= v * (3 - 2 * v);
    int k = (i + 1) & 63;
    i &= 63;
    int8_t *a = field[j & 63], *b = field[(j + 1) & 63];
    float p = a[i] + u * (a[k] - a[i]), q = b[i] + u * (b[k] - b[i]);
    return (p + v * (q - p)) / 128;
}

static void dust(Canvas *p, Weather a, uint32_t seed) {
    for (int j = 0; j < 64; j++)
        for (int i = 0; i < 64; i++)
            field[j][i] = (int)(hash2(i, j, seed) >> 24) - 128;
    for (int i = 0; i < WIDTH; i++) {
        int axis = SEA - 135 + 62 * sinf(i * .014f);
        for (int j = max_i(0, axis - 73); j < min_i(SEA - 41, axis + 73); j++) {
            float x = i / 38.f, y = j / 21.f;
            float f = noise(x, y), g = noise(x * 2, y * 2);
            float z = noise(5 * x + f, 4 * y + g) + .6f * noise(11 * x + g, 12 * y + f);
            float lane = j - axis + 17 * f + 11 * g + 5 * z;
            float light = 1400 / (13 + fabsf(lane)) - 600 / (5 + fabsf(lane - 8));
            int b = (int)((light + z * 21 + g * 24) * (1 - abs(j - axis) / 73.f));
            dot(p, i, j, b < 0 ? 0x02031c : mix(a.fleck, a.air, 130), abs(b));
        }
    }
}

static void flare(Canvas *p, int x, int y, Color color, int span) {
    glow(p, x, y, span, color, 80);
    for (int i = 1 - span; i < span; i++) {
        int alpha = 620 / (3 + abs(i));
        dot(p, x + i, y, color, alpha);
        dot(p, x, y + i, color, alpha);
    }
    px(p, x, y, 0xfffff7);
}

static void sunrise(Canvas *p, int x, int y) {
    glow(p, x, y, 126, 0xff9057, 114);
    glow(p, x, y, 64, 0xffcf5e, 185);
    glow(p, x, y, 37, 0xfff9b9, 235);
    for (int j = -43; j <= 43; j++)
        for (int i = -99; i <= 99; i++) {
            float d = sqrtf(i * i + j * j);
            int a = 188 - d * (abs(j) > abs(i) ? 4.5f : 2.f) - min_i(abs(i), abs(j) * 3) * 14;
            if (fabsf(d - 25) < .48f) a = 115;
            if (abs(i) == abs(j)) a = 230 - 7 * d;
            if (a > 0) dot(p, x + i, y + j, 0xffffce, a);
        }
    disk(p, x, y, 14, 0xffffe7);
    flare(p, x - 24, y - 7, 0xffef91, 7);
    flare(p, x + 15, y + 20, 0xffef91, 5);
}

// Wind lanes wrap around a storm eye on a coral giant. Project its thin
// rings in the same tilted coordinates as the bands.
static void giant(Canvas *p, int x, int y) {
    glow(p, x, y, 94, 0x84dcff, 158);
    glow(p, x, y, 63, 0xffb4b0, 148);
    for (int j = -55; j <= 55; j++) {
        for (int i = -107; i <= 107; i++) {
            float u = (.9397f * i - .342f * j) / 41;
            float v = (.342f * i + .9397f * j) / 41;
            float d = u * u + v * v;
            if (d <= 1) {
                float z = sqrtf(1 - d);
                float lat = v - z * .167f;
                float a = 4 * (u - .33f), b = 9 * (lat + .25f);
                float storm = a * a + b * b;
                float strip = lat + a * .073f / (.26f + storm);
                strip += .03f * noise(6 * u, 11 * lat) + .012f * noise(13 * u, 35 * lat);
                float bands = sinf(strip * 15) + .36f * sinf(strip * 57) + .5f * sinf(strip * 28);
                if (storm < 1) bands = 1.1f * cosf(storm * 11) - .1f;
                Color albedo = bands < 0 ? mix(0xfa8080, 0x693780, -bands * 138)
                                         : mix(0xfa8080, 0xffe3aa, bands * 217);
                float light = .85f * u - .48f * v + .32f * z;
                Color col = mix(0x382862, albedo, (light + .22f) * 247);
                col = mix(col, 0xfff4c7, (1 - 3 * z) * (183 + light * 226));
                col = mix(col, 0x53cbe2, (j + 26) * 2);
                px(p, x + i, y + j, col);
                if (v < 0) continue;
            }
            float r = sqrtf(u * u + v * v * 36);
            if (r < 1.25f || r > 2.56f) continue;
            int l = (int)(r * 41);
            int alpha = l < 57                ? 62
                        : l < 70              ? 185
                        : l < 73              ? 36
                        : l < 86              ? 216
                        : l < 93              ? 132
                        : l == 97 || l == 101 ? 110
                                              : 0;
            if (u < 0 && v < .07f) alpha /= 2;
            Color ink = mix(0xc888ac, 0xfff4d5, 143 + 70 * sinf(r * 33));
            dot(p, x + i, y + j, ink, alpha);
        }
    }
}

static void moon(Canvas *p, int x, int y, int r, Color tint) {
    glow(p, x, y, 2 * r, tint, 78);
    for (int j = -r; j <= r; j++)
        for (int i = -r; i <= r; i++) {
            int d = r * r - i * i - j * j;
            if (d < 0) continue;
            float z = sqrtf(d), light = (.79f * i - .65f * j - .55f * z) / r;
            float pits = noise(i * .22f, j * .19f) + .45f * noise(i * .55f, j * .6f);
            Color col = mix(0x26164e, tint, 61 + pits * 28 + max_i(0, light * 335));
            if (z < r * .24f) col = mix(col, 0xfffff3, 98 + light * 168);
            px(p, x + i, y + j, col);
        }
}

static void eclipse(Canvas *p, int x, int y) {
    glow(p, x, y, 104, 0xff1d04, 134);
    for (int j = -53; j <= 53; j++)
        for (int i = -125; i <= 125; i++) {
            float u = .977f * i + .213f * j, v = .977f * j - .213f * i;
            float r = sqrtf(u * u + v * v);
            Color col = 0x1d0718;
            int a = 0;
            if (r < 31) {
                a = 255;
                col = mix(0x080319, 0x66111c, (r - 21) * 17);
            } else if (r < 51) {
                a = 255 - 13 * (r - 31);
                float hot = (v < 0 ? 42 : 35) - r + noise(u * .19f, v * .25f) * 3;
                col = mix(0xa80928, 0xff8929, 80 + 23 * hot + 2 * u);
                col = mix(col, 0xffffbc, hot * 33);
            }
            if (fabsf(r - 31) <= 1) col = 0xffff9e;
            if (a > 0) dot(p, x + i, y + j, col, a);
            // Lensed far limb lifts out of the disk above the dark core.
            float line = v - 4 - 10.f / (1 + u * u * .002f);
            float h = fabsf(line + noise(u * .08f, v * .47f) * 1.3f);
            float width = 1 - fabsf(u) / 124;
            if (width <= 0 || h > 19 * width) continue;
            float heat = 6 - h / width + u * .026f;
            col = mix(0xcb1235, 0xff7f14, heat * 57);
            col = mix(col, 0xffffc2, (heat - 3) * 98);
            dot(p, x + i, y + j, col, (19 * width - h) * 31);
        }
    flare(p, x + 32, y + 15, 0xffd639, 12);
}

static void daylight(Canvas *p, int x, int y) {
    glow(p, x, y, 128, 0xff649f, 200);
    glow(p, x, y, 78, 0xff82a4, 203);
    glow(p, x, y, 64, 0xffb591, 181);
    int r = 49;
    for (int j = -r; j <= r; j++) {
        int w = (int)sqrtf(r * r - j * j);
        if (j > 11 && j % 5 <= (j - 11) / 10) continue;
        box(p, x - w, y + j, 2 * w + 1, 1, mix(0xfffbc8, 0xff457c, (j + 19) * 4));
    }
    moon(p, x - 39, y - 19, 17, 0xffce9e);
    moon(p, x - 65, y - 5, 4, 0xffd3b0);
}

// A billowing cloud bank with sunlit rims and shaded folds. A second,
// thinner row crosses it in front of the low sun.
static void vapor(Canvas *p, int k, Weather a) {
    for (int i = 0; i < WIDTH; i++) {
        float x = i - MID;
        float bank = noise(x / 46, 22) * 11 + noise(x / 19, 4) * 8 + noise(x / 9, 11) * 3;
        bank += 18 * sinf((x - 43) * .029f) - 10;
        for (int j = 0; j <= 64; j++) {
            float curl =
                7 * noise(x / 12, j / 9.f) + 4 * noise(x / 6, j / 5.f) + 2 * noise(x / 3, j / 2.f);
            float edge = j - bank + curl;
            float tip = j + 8 * noise(x / 20, j / 2.4f) + 3 * noise(x / 4, j) + .09f * x;
            if (tip > 23 && tip < 26) dot(p, i, SEA - j, a.mist, 60);
            if (edge > 1) continue;
            Color color = mix(a.dawn, a.air, 75 + 85 * noise(x / 32, j / 9.f));
            if (edge > -1 || (edge > -3 && curl > 0))
                color = a.mist;
            else if (edge > -4)
                color = mix(a.dawn, a.mist, 130);
            dot(p, i, SEA - j, color, k == NIX ? 100 : 173);
        }
    }
}

enum { STRIP = 1024, RIDGE = 78, DEPTH = 116 };

// At low tide, limestone arches and narrow spires dwarf the branching
// corals. Leave water between the feet of each arch.
static void stacks(Canvas *p, int x, int y, int w, int h, uint32_t seed, Color stone) {
    for (int i = -w; i <= w; i++) {
        float f = i / (float)w;
        float t = sqrtf(1 - f * f);
        int tip = t * h + noise((x + i) * .084f, 13) * 5 + noise((x + i) * .33f, 3) * 2;
        int gap = h * (.62f - 1.85f * f * f) + noise((x + i) * .145f, 7) * 3;
        Color col = mix(stone, 0x57ebdf, (int)(hash2((x + i) / 3, 3, seed) % 34));
        for (int j = max_i(0, gap); j < tip; j++) {
            Color ink = j > tip - 3 ? mix(col, 0x67e0de, 90) : col;
            if (j < gap + 3) ink = mix(ink, 0x253263, 75);
            px(p, x + i, y - j, ink);
        }
        if (tip < h / 2 || hash2(i, x, seed) % 8) continue;
        int stem = 4 + hash2(x, i, seed) % 8, top = y - tip - stem;
        line(p, x + i, y - tip, x + i - 1, top, stone);
        for (int s = -1; s <= 1; s += 2) {
            int yy = top + (i & 3);
            line(p, x + i - 1, yy + 3, x + i - 1 + 3 * s, yy + 1, stone);
            line(p, x + i - 1 + 3 * s, yy, x + i - 1 + 3 * s, yy - 2, stone);
            px(p, x + i - 1 + 3 * s, yy - 2, 0xe6a29b);
        }
    }
}

// Overlapping crystalline faces with windblown snow collecting along
// the upper edges. Each peak has its own lean and fracture lines.
static void ice(Canvas *p, int x, int y, int w, int h, bool near) {
    Color shadow = near ? 0x30235d : 0x8650ab;
    Color face = near ? 0x6159b8 : 0xa08cea;
    for (int j = 0; j < h; j++) {
        int axis = x - j * (x % 7 - 3) / 9 + 3 * noise(j * .129f, x);
        int half = j * w / h;
        int right = x + half + noise(j * .15f, x + 3) * 2;
        for (int i = x - half; i <= right; i++) {
            float f = noise((i + j * .2f) * .24f, x);
            int d = right - i;
            int snow = j + f * 9 - abs(i - x) * h / w;
            Color col = i < axis ? shadow : face;
            if (snow < h / 5) col = i < axis ? face : near ? 0x6ec6ed : 0xf2d4ff;
            if (f > .43f) col = mix(col, 0xdba7ff, 55);
            if (d == 0) col = near ? 0xa3fafa : 0xffcbff;
            px(p, i, y - h + j, col);
        }
    }
}

// Layered umbrella trees with vertical root curtains and flowering crowns.
static void tree(Canvas *p, int x, int y, int h, int w, uint32_t seed, bool near) {
    Color trunk = near ? 0x153346 : 0x35746b;
    Color leaf = near ? 0x245d55 : 0x5b9654;
    Color rim = near ? 0x67a04e : 0xbdd65d;
    int peak = y - h;
    for (int j = 0; j < h; j++) {
        int r = 1 + w * (h - j) / (h * 7) + max_i(0, h / 6 - j) / 2;
        int a = x + (int)(sinf(j * 5.f / h) * 3);
        box(p, a - r, y - j, 2 * r + 1, 1, trunk);
        px(p, a + r, y - j, leaf);
    }
    for (int i = -w; i <= w; i++) {
        uint32_t s = hash2(i, x, seed);
        float u = i / (float)w;
        int thick = (int)((1 - u * u) * w * .52f + noise(i * .29f, x) * 3);
        int top = peak - thick, low = peak + noise(i * .15f, x) * 3;
        if (i % 9 == 0) line(p, x - 1, peak + h / 4, x + i, low, trunk);
        if (thick < 1) continue;
        if (s % 7 == 1) {
            int end = low + 3 + (s >> 8) % max_i(1, h / 3);
            line(p, x + i, low, x + i, end, trunk);
            px(p, x + i, end, 0xf477a6);
        }
        box(p, x + i, top, 1, low - top + 1, leaf);
        box(p, x + i, top, 1, 1 + (int)(s % 3), rim);
        if (s % 17 == 0) {
            disk(p, x + i, top - 1, 2, 0xc65182);
            box(p, x + i, top - 3, 2, 2, 0xff95b5);
        }
    }
}

static void caldera(Canvas *p, int x, int y, int w, int h, uint32_t seed) {
    for (int i = -w; i <= w; i++) {
        float t = (abs(i) - w / 7) / (w * .86f);
        int tip = t < 0 ? h : h * (1 - t) * (1 - t * .53f) + noise((x + i) * .21f, 9) * 3;
        for (int j = 0; j < tip; j++) {
            float fold = noise((i * h / (float)(h - j + 5)) * .26f, x);
            Color col = mix(0x31122d, 0x79102c, 150 + (int)(fold * 90));
            if (tip - j <= 2 && abs(i) < w / 4) col = j + 1 == tip ? 0xffb44a : 0xfd3824;
            if (fold > .68f && j > h / 4) col = 0xbc2730;
            px(p, x + i, y - j, col);
        }
    }
    for (int a = 0; a < 9; a++) {
        int dx = (int)(hash2(x, a, seed) % 21) - 10;
        for (int j = 0; j < h / 3; j++) {
            int i = dx * j * 3 / h;
            int height = (h / 3 - j) * j * 6 / h;
            dot(p, x + i, y - h - height, 0xffcb4b, 192 - j * 5);
        }
    }
}

static void scenery(Canvas *p, int k, uint32_t seed) {
    int c = STRIP / 2;
    for (int i = 0; i < STRIP; i++) {
        int h = 4 + noise(i * .038f, 3) * 6 + noise(i * .13f, 6) * 4;
        Color far[] = {0x57afb7, 0xbe7acc, 0x84af60, 0xb1352f};
        box(p, i, RIDGE - h, 1, h + 1, far[k]);
    }
    switch (k) {
        case PELAGOS:
            for (int x = c - 480; x < STRIP; x += 107)
                stacks(p, x, RIDGE + 1, 12 + hash2(x, 5, seed) % 11, 8 + hash2(x, 1, seed) % 9, seed,
                       0x298aa4);
            stacks(p, c - 143, RIDGE + 5, 35, 35, seed, 0x1c5776);
            stacks(p, c + 99, RIDGE + 5, 24, 29, seed, 0x155978);
            break;
        case NIX:
            for (int x = 0; x < STRIP + 32; x += 25) {
                uint32_t s = hash2(x, 9, seed);
                ice(p, x, RIDGE + 1, 19 + (s >> 9) % 23, 10 + s % 32, false);
            }
            for (int x = c - 500; x < STRIP + 35; x += 39) {
                uint32_t s = hash2(x, 8, seed);
                int h = 6 + s % 17 + (abs(x - c) > 100 ? 15 : 0);
                ice(p, x, RIDGE + 4, 20 + (s >> 9) % 20, h, true);
            }
            break;
        case VIRIDIA:
            for (int z = 0; z < 2; z++)
                for (int x = c - 480; x < STRIP + 30; x += z ? 43 : 16) {
                    uint32_t s = hash2(x, z, seed);
                    int h = 10 + s % 18;
                    if (z && abs(x - c) > 100) h += 23;
                    tree(p, x, RIDGE + 4, h, z ? 23 + (s >> 9) % 10 : 13, seed, z);
                }
            break;
        case PYRA:
            for (int x = c - 463; x < STRIP + 36; x += 165)
                caldera(p, x, RIDGE + 2, 72, 20 + hash2(x, 7, seed) % 11, seed);
            for (int i = 0; i < STRIP; i++) {
                int h = 5 + noise(i * .037f, 2) * 8 + noise(i * .135f, 1) * 6 + noise(i * .33f, 8) * 3;
                box(p, i, RIDGE - h, 1, h + 6, 0x3b0f27);
                if (h > 5) px(p, i, RIDGE - h, 0x90232d);
            }
            break;
    }
    Color dark[] = {0x0e284d, 0x291e55, 0x11293a, 0x260f28};
    Color mist[] = {0x238fae, 0x816bc3, 0x25534f, 0x8f1c24};
    for (int j = 0; j < DEPTH - RIDGE; j++) {
        Color base = mix(mist[k], dark[k], j * 16);
        Color col = mix(base, 0x0d0d22, (j - 13) * 11);
        for (int i = 0; i < STRIP; i++) {
            Color *pixel = p->pixels + (RIDGE + j) * STRIP + i;
            if (!*pixel || j > 5) *pixel = col;
        }
    }
}

static void panorama(Canvas *p, int k, uint32_t seed, bool restored) {
    Weather a = skies[k];
    if (restored) {
        a.air = mix(a.air, 0x529ff4, 96);
        a.dawn = mix(a.dawn, 0xffb36e, 140);
        a.mist = 0xfff5bd;
    }
    for (int y = 0; y < HEIGHT; y++) {
        int d = SEA - y;
        Color col = d > 66   ? mix(a.air, a.zenith, (d - 66) * 6)
                    : d > 22 ? mix(a.dawn, a.air, (d - 22) * 256 / 44)
                    : d > 0  ? mix(a.mist, a.dawn, d * 256 / 22)
                             : mix(a.air, 0x0d0d22, -d * 6);
        box(p, 0, y, WIDTH, 1, col);
    }
    dust(p, a, seed);
    for (int j = 0; j < SEA - 28; j += 7)
        for (int i = 0; i < WIDTH; i += 8) {
            uint32_t h = hash2(i, j, seed);
            int x = i + (h & 7), y = j + (h >> 4) % 7;
            int alpha = min_i((SEA - 28 - j) * 2, (int)(h >> 25) + 22);
            if ((h & 3968) == 128) {
                glow(p, x, y, 6, a.fleck, alpha / 3);
                shade(p, x - 1, y, 3, 1, a.fleck, alpha / 2);
                shade(p, x, y - 2, 1, 5, a.fleck, alpha / 3);
                alpha *= 2;
            }
            dot(p, x, y, h & 16 ? 0xffeddb : a.fleck, alpha);
        }
    switch (k) {
        case PELAGOS:
            giant(p, MID - 69, SEA - 52);
            moon(p, MID + 100, SEA - 79, 8, 0xffddb9);
            break;
        case NIX:
            moon(p, MID - 72, SEA - 48, 36, 0xc6eaff);
            moon(p, MID - 28, SEA - 77, 7, 0xffd8fc);
            break;
        case VIRIDIA:
            daylight(p, MID - 77, SEA - 49);
            break;
        case PYRA:
            eclipse(p, MID - 62, SEA - 60);
            break;
    }
    if (restored) sunrise(p, MID + 2, SEA - (k == PELAGOS ? 47 : 60));
    vapor(p, k, a);
}

// Bend two luminous curtains in front of the moon. Compute the bands
// once per visible column at panorama resolution, before magnification.
enum { BAND = 132 };
static Color curtains[BAND][WIDTH];
static void aurora(Color pixels[HEIGHT][WIDTH], int center, int half, int x, float t, bool restored) {
    Canvas c = {&curtains[0][0], WIDTH, BAND, {0, 0, WIDTH, BAND}};
    int first = max_i(0, center - half), last = min_i(WIDTH, center + half + 1);
    for (int j = 0; j < BAND; j++)
        memcpy(curtains[j] + first, pixels[SEA - BAND + j] + first, (last - first) * sizeof(Color));
    for (int i = first; i < last; i++) {
        float u = i - center + x * .07f;
        float d = i - MID + 72;
        float visibility = 1 - 1050 / (1360 + d * d);
        if (restored) {
            float sun = i - MID - 2;
            visibility *= 1 - 647 / (683 + sun * sun);
        }
        for (int band = 0; band < 2; band++) {
            float phase = u * .024f + t * .12f + band * 1.3f;
            float f = sinf(phase) * 13 + 5 * sinf(u * .074f - t * .23f);
            float wave = sinf(phase * 2 + f * .12f);
            float a = (.65f + .31f * wave + .14f * sinf(u * 1.64f + f * .3f)) * visibility;
            int start = BAND - (int)(52 + band * 23 + f + 4 * wave);
            int n = band ? 29 : 44;
            for (int j = 0; j < n; j++) {
                float h = j / (float)n;
                int alpha = (int)((band ? 134 : 215) * a * (1 - h) * (1 - h));
                if (h < .12f) alpha = (int)(alpha * (h * 7 + .16f));
                Color ink = band ? mix(0xe678ff, 0x6556e8, 330 * h) : mix(0x3fffe0, 0x697cff, 355 * h);
                dot(&c, i, start - j, ink, alpha);
            }
        }
    }
}

static void tide(Canvas *c, int horizon, int span, int x, float t, uint32_t seed) {
    float s = span / 204.f;
    for (int j = 0; j < 86; j++) {
        uint32_t h = hash2(j, 991, seed);
        int depth = 6 + h % 11;
        int width = 1 + (h >> 8) % 12;
        int offset = (int)(s * (x * .135f + 3 * sinf(t * .42f + j)));
        int u = mod((Pos)(h >> 12) - offset, c->w + 30) - 15;
        int v = horizon + (int)(depth * s);
        int alpha = (int)((73 + 51 * sinf(t * 1.52f + j)) * (18 - depth) / 12);
        shade(c, u, v, 1 + (int)(width * s), 1, 0xb4ffff, alpha);
    }
}

// Thin snow, pollen and ash move in different directions. Wrap each
// particle with the camera, keeping a margin for glows off the edges.
static void drift(Canvas *c, int k, int horizon, int span, int x, float t, uint32_t seed) {
    float s = span / 204.f;
    int height = min_i(horizon, c->h);
    if (height < 2) return;
    for (int i = 0; i < 103; i++) {
        uint32_t h = hash2(i, 621, seed);
        float flow = k == PYRA ? -9 : k == NIX ? 5 : -2;
        int u =
            mod((Pos)(h >> 13) - (int)(s * (x * .22f + t * 3 + 4 * sinf(t * .55f + i))), c->w + 14) - 7;
        int v = mod((Pos)(h & 8191) + (int)(s * (flow * t * (.6f + (h % 7) * .15f))), c->h);
        if (v >= height) continue;
        int alpha = (int)(89 + 55 * sinf(i + t * 1.85f));
        alpha = min_i(alpha, (height - v) * 8);
        Color color = skies[k].fleck;
        if (k != NIX && (i & 3) == 0) glow(c, u, v, 1 + (int)(4 * s), color, alpha / 3);
        dot(c, u, v, color, alpha);
        if (k == PYRA && i % 3 == 0) dot(c, u, v + 1, color, alpha / 2);
    }
}

// A small flock glides out over the canopy. Offset the wingbeats to
// keep neighboring silhouettes distinct.
static void flock(Canvas *c, int horizon, int span, int x, float t) {
    float s = span / 204.f;
    int width = c->w + (int)(125 * s);
    int leader = mod((int)(s * (t * 9 - x * .13f)) + c->w / 2, width) - (int)(12 * s);
    for (int i = 0; i < 6; i++) {
        int z = i & 1 ? -i : i;
        int u = leader - (int)(s * (i * 9 + 3 * sinf(i + t * .34f)));
        int v = horizon - (int)(s * (55 + 2 * z + 4 * sinf(.61f * t + i)));
        float lift = sinf(4 * t + z * 1.3f);
        int w = max_i(2, (int)(s * (i == 0 ? 5 : 3)));
        for (int j = -w; j <= w; j++) {
            int y = v - (int)(abs(j) * (.53f * lift + .24f));
            dot(c, u + j, y, 0x173046, 173);
            if (abs(j) <= w / 2) dot(c, u + j, y + 1, 0x173046, 138);
        }
    }
}

void land_sky(Canvas *c, Pos left, Pos top, uint32_t seed, int k, Point site, double time,
              bool restored) {
    if (!c || !c->pixels || c->w < 1 || c->h < 1 || (unsigned)k >= LAND_COUNT) return;
    seed = hash2(site.x, site.y, seed);
    static Color pixels[HEIGHT][WIDTH];
    static Color front[DEPTH][STRIP];
    static uint32_t previous;
    static int kind = -1;
    static bool lit;
    if (k != kind || seed != previous || lit != restored) {
        Canvas p = {&pixels[0][0], WIDTH, HEIGHT, {0, 0, WIDTH, HEIGHT}};
        panorama(&p, k, seed, restored);
        Canvas f = {&front[0][0], STRIP, DEPTH, {0, 0, STRIP, DEPTH}};
        memset(front, 0, sizeof(front));
        scenery(&f, k, seed);
        previous = seed;
        kind = k;
        lit = restored;
    }
    int x = (int)(left - site.x) + c->w / 2;
    int y = (int)(top - site.y) + c->h / 2;
    int span = max_i(1, min_i(c->h, c->w * 2 / 3));
    int step = (204 << 12) / span;
    int horizon = c->h / 2 - max_i(y, (int)div_floor(y, 8));
    Rect clip = c->clip;
    clear_clip(c);
    int u = MID + (int)div_floor(x, 30), t = STRIP / 2 + (int)div_floor(x, 8);
    float phase = (float)fmod(time, 10000.);
    int half = (int)(((Pos)c->w * step) >> 13) + 2;
    // Extreme aspect ratios can see the mirrored extension.
    if (u < half || u + half >= WIDTH) half = WIDTH;
    bool bands = k == NIX && horizon > 0;
    if (bands) aurora(pixels, u, half, x, phase, restored);
    int last = INT_MIN;
    for (int j = 0; j < c->h; j++) {
        int v = (int)div_floor((j - horizon) * (Pos)step, 4096);
        Color *dst = c->pixels + j * c->w;
        if (v >= DEPTH - RIDGE) {
            box(c, 0, j, c->w, c->h - j, 0x0d0d22);
            break;
        }
        if (v == last) {
            memcpy(dst, dst - c->w, c->w * sizeof(Color));
            continue;
        }
        last = v;
        int row = SEA + v;
        if (row < 0) row = mod(row, 96);
        Color *back = bands && v >= -BAND && v < 0 ? curtains[BAND + v] : pixels[row];
        if (v < 0 && (u < half || u + half >= WIDTH)) {
            for (int i = 0; i < c->w; i++) {
                int m = mod(u + div_floor((Pos)(i - c->w / 2) * step, 4096), 2 * WIDTH);
                dst[i] = back[min_i(m, 2 * WIDTH - 1 - m)];
            }
        } else if (v < 0) {
            for (int i = 0; i < c->w; i++)
                dst[i] = back[u + ((i - c->w / 2) * step >> 12)];
        }
        if (v < -RIDGE) continue;
        Color *fg = front[RIDGE + v];
        for (int i = 0; i < c->w; i++) {
            Color layer = fg[(t + ((Pos)(i - c->w / 2) * step >> 12)) & (STRIP - 1)];
            if (layer) dst[i] = layer;
        }
    }
    if (k == PELAGOS)
        tide(c, horizon, span, x, phase, seed);
    else
        drift(c, k, horizon, span, x, phase, seed);
    if (k == VIRIDIA) flock(c, horizon, span, x, phase);
    c->clip = clip;
}
