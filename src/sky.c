#include "draw.h"
#include "helios_art.h"

/* All distances in the sky are in pixels on a nominal 480x270 canvas.
 * Separate depth planes slide more slowly than the terrain. */
enum { MAX_SCALE = 3 };
typedef struct {
    Canvas *c;
    int sea, sun, dark, region;
    float scale;
    Pos center;
    uint32_t seed;
    double t;
} View;

static int size(const View *v, float n) { return (int)roundf(v->scale * n); }

static void stars(View *v) {
    Canvas *c = v->c;
    Pos par = div_floor(v->center, 60) - c->w / 2;
    int ybase = v->sea - size(v, 110);
    for (int row = div_floor(-ybase, 12); row * 12 < min_i(c->h, v->sea) - ybase; row++) {
        for (Pos col = div_floor(par, 13); col * 13 < par + c->w; col++) {
            uint32_t h = hash2(col, row, v->seed);
            int x = (int)(col * 13 - par) + h % 13, y = ybase + row * 12 + (h >> 4) % 12;
            int intensity = bound((v->sea - y) * 4 + v->dark - 85, 0, 245);
            if (!intensity)
                continue;
            Color light = (h & 128) ? 0xffe7c4 : 0xc8ecff;
            int a = (h >> 12) % 180 + (int)(30 * sin(v->t * (.85 + (h % 8) * .16) + h % 123));
            if ((h >> 24) < 14) {
                glow(c, x, y, 5, 0xa2baff, intensity / 4);
                shade(c, x - 1, y, 3, 1, light, intensity / 3);
                shade(c, x, y - 1, 1, 3, light, intensity / 3);
                a = 285;
            }
            dot(c, x, y, light, a * intensity / 255);
        }
    }
}

/* Two thin aurora curtains drift over the stars after sunset. */
static void aurora(View *v) {
    if (v->dark < 100)
        return;
    Canvas *c = v->c;
    float time = (float)fmod(v->t, 10000);
    float offset = (float)fmod((double)v->center / 30., 6283.185307);
    int h = size(v, 44);
    Color colors[44 * MAX_SCALE];
    for (int j = 0; j < h; j++)
        colors[j] = mix(0x52ffcd, 0x728fea, j * 245 / h);
    for (int x = 0; x < c->w; x++) {
        float u = offset + x / v->scale;
        float wave = sinf(.03f * u + time * .11f) + .44f * sinf(.074f * u - time * .15f);
        float crest = .5f + .44f * sinf(.036f * u + wave + time * .13f);
        int y = v->sea - size(v, 48 + wave * 11 + 8 * sinf(u * .016f));
        int a = (int)((v->dark - 100) * crest * (.47f + .1f * sinf(2.3f * u + wave)));
        for (int j = max_i(0, y - c->h + 1); j < h && y - j >= 0; j++) {
            int opacity = (h - j) * a / h;
            if (j < h / 5)
                opacity = opacity * j * 5 / h;
            Color *p = c->pixels + (y - j) * c->w + x;
            *p = mix(*p, colors[j], opacity);
        }
    }
}

/* Keep the radial falloff identical to glow(). On these large halos, make
 * each scanline a single branch-free blend so the compiler can vectorize it. */
static void halo(Canvas *c, int x, int y, int r, Color color, int opacity) {
    if (!opacity)
        return;
    float inv = 1.f / (r * r);
    for (int j = max_i(0, y - r); j < min_i(c->h, y + r); j++) {
        Color *p = c->pixels + j * c->w;
        int dy2 = (j - y) * (j - y);
        int half = (int)sqrt(r * r - dy2);
        int last = min_i(c->w, x + half + 1);
        for (int i = max_i(0, x - half); i < last; i++) {
            float t = 1 - ((i - x) * (i - x) + dy2) * inv;
            p[i] = mix(p[i], color, (int)(t * t * opacity));
        }
    }
}

/* The companion rises as the old sun sets. Keep its rays in the gap
 * between the inner moon and the rings, above the hub on the home view. */
static void companion(View *v, bool online) {
    Canvas *c = v->c;
    int x = c->w / 2 + size(v, 2) - (int)(32 * sin((double)v->center / 2000.));
    int y = v->sea - size(v, 69) - size(v, 11) * v->dark / 255;
    int reach = size(v, 98);
    if (y + reach < 0 || y - reach >= c->h)
        return;
    float pulse = sin(v->t * .86);
    halo(c, x, y, reach, mix(0x594bf9, 0x3548ce, v->dark), 101 + 10 * pulse);
    halo(c, x, y, size(v, 53), 0x218afb, 139);
    halo(c, x, y, size(v, 32), 0x39fffa, 170 + 16 * pulse);
    halo(c, x, y, size(v, 19), 0xdfffff, 208);
    if (online) {
        halo(c,x,y,size(v,44),0xff8238,147);
        helios_band(c,x,y,size(v,48),v->t,15,-1,true,true);
        disk(c,x,y,size(v,10),0xffefbf);
    }

    /* The long tips are a single luminous pixel at each scale. */
    int span = size(v, 76 + 5 * pulse), high = size(v, 48 + 4 * pulse);
    int diagonal = size(v, 18 - 2 * pulse);
    for (int i = -span; i <= span; i++) {
        int d = abs(i);
        float a = 1 - (float)d / span;
        int thick = size(v, 5 * a * a * a);
        shade(c, x + i, y - thick, 1, thick * 2 + 1, 0x71f9ff, 128 * a);
        dot(c, x + i, y, 0xffffff, 255 * a);
        if (d < high) {
            float b = 1 - (float)d / high;
            int r = size(v, 6 * b * b * b);
            shade(c, x - r, y + i, 2 * r + 1, 1, 0xd2ffff, 255 * b);
            dot(c, x, y + i, 0xffffff, 510 * b);
        }
        if (d < diagonal) {
            int alpha = 245 - 245 * d / diagonal;
            dot(c, x + i, y + i, 0xffffff, alpha);
            dot(c, x + i, y - i, 0xffffff, alpha);
        }
    }

    if (online) helios_band(c,x,y,size(v,48),v->t,15,-1,true,false);
    /* Four sparks keep circling the star, one from each restored world. */
    const Color light[] = {0x60fff5, 0xc1bbff, 0xbaffb5, 0xffdc9e};
    for (int k = 0; k < 4; k++) {
        double phase = fmod(v->t * .15, 6.283185) + k * 1.570796 + .27;
        int n = size(v, 32);
        for (int i = 0; i < n; i++) {
            float f = (float)i / n;
            float angle = phase - f * .92;
            float u = 27 * cosf(angle), w = 18 * sinf(angle);
            int xx = x + size(v, .83f * u - .56f * w);
            int yy = y + size(v, .56f * u + .83f * w);
            if (i) {
                dot(c, xx, yy, light[k], 155 * (1 - f));
            } else {
                glow(c, xx, yy, size(v, 6), light[k], 170);
                shade(c, xx - 1, yy, 3, 1, light[k], 232);
                shade(c, xx, yy - 1, 1, 3, light[k], 232);
                px(c, xx, yy, 0xffffff);
            }
        }
    }
    for (int i = 0; i < 44; i++) {
        uint32_t h = scramble(i + 987);
        float a = (h % 8192) * (6.283185f / 8192);
        float r = 12 + (h >> 16) % 30;
        dot(c, x + size(v, cosf(a) * r), y + size(v, sinf(a) * r), 0xacffff,
            (int)(123 + 106 * sin(v->t * 1.35 + i)));
    }
    disk(c, x, y, size(v, 9), 0xb9ffff);
    disk(c, x, y, size(v, 8), 0xf9ffff);
}

static void atmosphere(View *v) {
    Canvas *c = v->c;
    const Color sunset[] = {0xffbf85, 0xffb43f, 0x91e8ff, 0x97ebbe,
                            0xff633c, 0x40e7ff, 0xb9a4ff, 0xefd0a3};
    Color haze = sunset[v->region];
    Color stops[] = {mix(0x191658, 0x080e29, v->dark), mix(0x493497, 0x151a48, v->dark),
                     mix(mix(0xbd4f9a, haze, 35), 0x323070, v->dark),
                     mix(mix(0xff7767, haze, 100), 0x574983, v->dark),
                     mix(mix(0xffdfab, haze, 105), 0x927095, v->dark)};
    int high = size(v, 118);
    for (int y = 0; y < c->h && y <= v->sea + size(v, 35); y++) {
        int f = bound(1024 + (y - v->sea) * 1024 / high, 0, 1023);
        Color a = mix(stops[f / 256], stops[f / 256 + 1], f % 256);
        box(c, 0, y, c->w, 1, a);
    }
    aurora(v);
    stars(v);
    int x = v->sun, y = v->sea - size(v, 19) + size(v, 39) * v->dark / 255;
    int day = 255 - v->dark;
    halo(c, x, y, size(v, 135), 0xff9380, day / 3);
    halo(c, x, y, size(v, 73), 0xffcc77, day * 4 / 5);
    halo(c, x, y, size(v, 37), 0xffde91, day * 2 / 3);
    halo(c, x, y, size(v, 20), 0xfff5c0, day);
    disk(c, x, y, size(v, 11), mix(0xffffe5, 0xff8766, v->dark));
}

/* Cache the geometry and the integer weights consumed by mix(). When
 * daylight changes, recolor the sprite without recomputing the jets. */
typedef struct {
    bool sphere, shade;
    uint8_t shadow, hot, light, rim, edge, frost;
    uint8_t ring, alpha;
} PlanetPixel;

/* Orthographic sphere, with latitude measured about the ring normal.
 * The small differential rotation disturbances give the jets curled edges. */
static void gas(PlanetPixel *p, float u, float w, float r2) {
    float z = sqrtf(1 - r2);
    float lat = w * .975f - z * .222f;
    float a = (u + .31f) * 4.9f, b = (lat + .34f) * 14;
    float storm = a * a + b * b;
    lat += .014f * sinf(17 * u + lat * 7) + .008f * sinf(36 * u - lat * 10) +
           .095f * a / (.32f + storm);
    float strip = lat * 37;
    float wind = .38f * sinf(strip) + .22f * sinf(3.1f * strip) + .19f * sinf(5.7f * strip) +
                 .53f * sinf(.27f * strip);
    if (storm < 1.6f)
        wind += .5f * cosf(storm * 5);
    float light = -.89f * u - .27f * w - .37f * z;
    p->sphere = true;
    p->shadow = bound(105 + wind * 94 - z * 85 + w * 24, 0, 255);
    p->hot = bound(68 + wind * 90 + light * 100, 0, 255);
    p->light = bound(90 + light * 330 + wind * 27, 0, 255);
    p->rim = bound(120 + light * 184, 0, 255);
    p->edge = bound((.36f - z) * 450, 0, 255);
    if (z < .21f)
        p->frost = bound(105 + light * 172, 0, 255);
}

static void model_planet(PlanetPixel *pixels, int r, int half, int tall) {
    for (int j = -tall; j <= tall; j++) {
        for (int i = -half; i <= half; i++) {
            float u = (i * .91192f - j * .41037f) / r, w = (i * .41037f + j * .91192f) / r;
            float r2 = u * u + w * w;
            PlanetPixel *p = pixels + (j + tall) * (half * 2 + 1) + i + half;
            *p = (PlanetPixel){0};
            if (r2 <= 1) {
                gas(p, u, w, r2);
                if (w < 0)
                    continue;
            }
            float d2 = u * u + 20.3f * w * w;
            if (d2 > 6.5f || d2 < 1.33f)
                continue;
            float d = sqrtf(d2);
            if (r2 < 1 && d < 1.6f)
                p->shade = true;
            float stripe = 0.52f * sinf(d * 68) + .35f * sinf(d * 124);
            p->ring = (int)(130 + stripe * 130);
            int alpha = 0;
            if (d < 1.38f)
                alpha = 67;
            else if (d < 1.53f)
                alpha = 166;
            else if (d < 1.59f)
                alpha = 68;
            else if (d < 1.95f)
                alpha = 235;
            else if (d < 2.04f)
                alpha = 40;
            else if (d < 2.32f)
                alpha = 168;
            else if (d < 2.40f)
                alpha = 41;
            else if (d < 2.47f)
                alpha = 165;
            if (fabsf(d - 1.88f) < .06f || fabsf(d - 2.27f) < .045f)
                p->ring = 255; /* bright bands, above the maximum stripe value */
            if (w < 0 && u > 0)
                alpha = alpha * (int)bound(35 + (u - 1.17f) * 280, 30, 220) / 255;
            p->alpha = alpha;
        }
    }
}

/* The high byte stores ring opacity, or 255 for solid pixels. */
static void paint_planet(const PlanetPixel *model, Color *pixels, int count, int dark) {
    Color base = mix(0x4b358b, 0x171945, dark);
    Color cloud = mix(0xd968ad, 0x6051ae, dark);
    Color sunset = mix(0xff8d78, 0xd177bf, dark);
    Color ice = mix(0xffeca9, 0x9dfeff, dark);
    Color gold = mix(0xffdeb6, 0xafecff, dark);
    Color pink = mix(0xff98ac, 0xb0a2fa, dark);
    for (int i = 0; i < count; i++) {
        const PlanetPixel *p = &model[i];
        Color color = 0;
        if (p->sphere) {
            color = mix(mix(base, cloud, p->shadow), mix(sunset, ice, p->hot), p->light);
            if (p->edge)
                color = mix(color, mix(0xe987df, ice, p->rim), p->edge);
            if (p->frost)
                color = mix(color, ice, p->frost);
            if (p->shade)
                color = mix(color, 0x341656, 78);
        }
        if (p->alpha) {
            Color ring = p->ring == 255 ? mix(gold, 0xffffff, 130) : mix(pink, gold, p->ring);
            color = p->sphere ? mix(color, ring, p->alpha) : ring;
        }
        pixels[i] = color | ((Color)(p->sphere ? 255 : p->alpha) << 24);
    }
}

static void planet(View *v) {
    Canvas *c = v->c;
    int cx = c->w / 2 + size(v, 86) - (int)(32 * sin((double)v->center / 2000.));
    int cy = v->sea - size(v, 57);
    int r = size(v, 42), half = size(v, 106), tall = size(v, 55);
    if (cy + 2 * r < 0 || cy - size(v, 106) >= c->h)
        return;
    halo(c, cx, cy, r * 2, 0xf9a5fc, 48);
    halo(c, cx, cy, r + r / 3, 0xffaedf, 83);
    halo(c, cx, cy, r + 6, 0xffefcc, 100);
    enum { MAX_PIXELS = (212 * MAX_SCALE + 1) * (110 * MAX_SCALE + 1) };
    static PlanetPixel model[MAX_PIXELS];
    static Color pixels[MAX_PIXELS];
    static int old_r, old_half, old_tall, old_dark;
    if (r != old_r || half != old_half || tall != old_tall) {
        model_planet(model, r, half, tall);
        old_r = r;
        old_half = half;
        old_tall = tall;
        old_dark = -1;
    }
    if (v->dark != old_dark) {
        paint_planet(model, pixels, (2 * half + 1) * (2 * tall + 1), v->dark);
        old_dark = v->dark;
    }
    int x0 = max_i(0, cx - half), x1 = min_i(c->w, cx + half + 1);
    for (int y = max_i(0, cy - tall); y <= min_i(c->h - 1, cy + tall); y++) {
        Color *row = c->pixels + y * c->w;
        const Color *src = pixels + (y - cy + tall) * (2 * half + 1);
        for (int x = x0; x < x1; x++) {
            Color p = src[x - cx + half];
            int a = p >> 24;
            if (a)
                row[x] = a == 255 ? p & 0xffffff : mix(row[x], p, a);
        }
    }
    Color gold = mix(0xffdeb6, 0xafecff, v->dark);
    for (int k = 0; k < 2; k++) {
        int x = cx + size(v, k ? 102 : -122), y = cy + size(v, k ? 6 : -30),
            radius = size(v, k ? 5 : 8);
        glow(c, x, y, radius * 2, 0xffbbeb, 56);
        for (int j = -radius; j <= radius; j++)
            for (int i = -radius; i <= radius; i++) {
                int d = radius * radius - j * j - i * i;
                if (d < 0)
                    continue;
                Color m = mix(0x784894, 0x2f2864, v->dark);
                m = mix(m, 0xf09baf, 70 - 14 * j);
                px(c, x + i, y + j,
                   mix(m, gold, 62 + (-i * 2 - j - sqrtf(d) * 1.75f) * 128 / radius));
            }
    }
}

static float ridge(Pos p, int step, uint32_t seed) {
    Pos i = div_floor(p, step);
    float f = (float)(p - i * step) / step;
    return (float)(unit(hash2(i, 0, seed)) * (1 - f) + unit(hash2(i + 1, 0, seed)) * f);
}

/* Cloud banks break into wisps at the trailing edge. */
static void clouds(View *v) {
    Canvas *c = v->c;
    for (int k = 0; k < 3; k++) {
        int gap = size(v, 148 + 30 * k);
        Pos par = div_floor(v->center, 18 - 4 * k) - (Pos)floor(v->t * (.7 + k * .34)) - c->w / 2;
        for (Pos col = div_floor(par, gap) - 1; col * gap < par + c->w + gap; col++) {
            uint32_t h = hash2(col, k, v->seed + 116);
            int x = (int)(col * gap - par) + (int)(h % gap) / 2;
            int y = v->sea - size(v, 14 + 21 * k + (h >> 14) % 17);
            Color top = mix(0x934598, 0x362e72, v->dark);
            Color bottom = mix(0xff8a79, 0x6b568d, v->dark);
            Color edge = mix(0xffe79d, 0x86759c, v->dark);
            int opacity = k == 2 ? 87 : 164;
            int w = size(v, 30 + (h >> 10) % 45);
            int height = size(v, 8 + (h >> 9) % 15);
            for (int i = -w; i <= w; i++) {
                int xx = x + i;
                if (xx < 0 || xx >= c->w)
                    continue;
                float t = i / (float)w;
                float f = ridge(i, 18, h) + .5f * ridge(i, 7, h + 1) + .22f * ridge(i, 3, h + 2);
                int high = (int)(height * (f - .32f) * (1 - t * t));
                int low = (int)(height * .25f * ridge(i, 11, h + 3));
                int yy = y - (int)(i * .065f);
                if (high > 0) {
                    for (int j = -high; j <= low; j++) {
                        Color b = mix(top, bottom, 182 + 200 * j / height);
                        if (j == low)
                            b = edge;
                        else if (j == -high)
                            b = mix(b, edge, 72);
                        dot(c, xx, yy + j, b, opacity);
                    }
                }
            }
            for (int i = 0; i < 26; i++) {
                h = scramble(h + 1);
                int dx = (int)(h % (3 * w)) - w * 3 / 2;
                int dy = (int)((h >> 10) % height) - height / 4;
                shade(c, x + dx, y + dy - (int)(dx * .065f), size(v, 3 + (h >> 22) % 24), 1,
                      (h & 256) ? bottom : edge, opacity / 2);
            }
        }
    }
}

static void schooners(View *v) {
    Canvas *c = v->c;
    for (int k = 0; k < 2; k++) {
        int dir = k ? -1 : 1;
        int gap = c->w + 90;
        int x = mod((Pos)(v->t * (k ? -3.6 : 5.3)) - div_floor(v->center, 8) +
                        size(v, k ? 480 : 128) + 45,
                    gap) -
                45;
        int y = v->sea - size(v, (k ? 42 : 68) + 2 * sin(v->t * .47 + k));
        Color hull = mix(0x633865, 0x181b44, v->dark);
        int w = k ? 6 : 10;
        for (int i = -w; i <= w; i++) {
            int height = (i < -w / 2 || i > w / 2) ? 1 : 2;
            if (i == -w / 2 || i == 0)
                height += k ? 1 : 3;
            if (i > 0 && i < w / 2)
                height += 1;
            box(c, x + i * dir, y - height, 1, height, hull);
            if (i > -w * .6 && i < w * .4)
                px(c, x + i * dir, y, mix(hull, 0xe69192, 116));
        }
        if (!k) {
            line(c, x - 6, y + 1, x + 1, y + 1, hull);
            line(c, x - 5, y - 5, x - 3, y - 3, hull);
        }
        px(c, x + dir, y - 3, 0xffedc8);
        for (int i = 0; i < 21; i++)
            dot(c, x - dir * (w + 1 + i), y - 1, 0x7ffaff, 256 / (i + 1));
        glow(c, x - dir * w, y - 1, 5, 0x85f7ff, (int)(130 + 50 * sin(v->t * 8)));
        px(c, x - dir * w, y - 1, 0xedffff);
    }
}

typedef struct {
    int x, y;
} Knot;
static int profile(const Knot *p, int x) {
    while (p[1].x < x)
        p++;
    return p->y + (x - p->x) * (p[1].y - p->y) / (p[1].x - p->x);
}

/* Profiles are elevations above the haze line. Vary their proportions
 * independently and erode each face using the world seed. */
static const Knot bridge[] = {{-60, -20}, {-52, -5}, {-45, -2}, {-43, 17}, {-37, 24}, {-35, 42},
                              {-30, 46},  {-27, 32}, {-25, 34}, {-20, 24}, {-14, 22}, {5, 24},
                              {11, 31},   {16, 29},  {21, 35},  {25, 30},  {27, 10},  {31, 7},
                              {33, 16},   {38, 16},  {40, 2},   {52, -12}, {59, -18}};
static const Knot aperture[] = {{-20, -15}, {-18, 4}, {-12, 13}, {-2, 17},
                                {8, 16},    {14, 11}, {18, 0},   {19, -15}};
static const Knot needles[] = {{-43, -14}, {-36, -9}, {-24, 3}, {-23, 13}, {-19, 10}, {-16, 19},
                               {-14, 39},  {-10, 41}, {-8, 22}, {-6, 18},  {-4, 37},  {1, 59},
                               {5, 63},    {9, 53},   {11, 26}, {15, 28},  {18, 4},   {22, 1},
                               {26, 17},   {27, 13},  {31, -4}, {44, -14}};
static const Knot mesa[] = {{-43, -14}, {-32, -6}, {-23, 13}, {-19, 11}, {-15, 19}, {-13, 27},
                            {-5, 29},   {6, 25},   {9, 27},   {13, 19},  {15, 5},   {21, 3},
                            {25, -5},   {27, 3},   {32, 4},   {38, -13}};
static void mast(View *v, int x, int y, int h, Color a) {
    Canvas *c = v->c;
    box(c, x - 3, y - 4, 7, 9, a);
    line(c, x, y, x, y - h, a);
    line(c, x - 2, y - 4, x, y - h * 2 / 3, a);
    line(c, x + 2, y - 4, x, y - h * 2 / 3, a);
    line(c, x - 2, y - h * 2 / 3, x + 2, y - h * 2 / 3, a);
    line(c, x + 3, y, x + 3, y - h / 2, a);
    px(c, x - 2, y - 2, 0xffc56f);
    px(c, x, y - 2, 0xffc56f);
    int b = (int)(135 + 110 * sin(v->t * 2.5));
    glow(c, x, y - h, 5, 0xff555e, b / 2);
    dot(c, x, y - h, 0xff625c, b);
    px(c, x + 3, y - h / 2, 0xffd591);
}
static void crag(View *v, int x, int base, int shape, int layer, uint32_t h, Color rock,
                 Color lit, Color haze) {
    Canvas *c = v->c;
    const Knot *p = shape == 0 ? bridge : shape == 1 ? needles : mesa;
    int end = shape == 0 ? 59 : shape == 1 ? 44 : 38;
    float sx = v->scale * (.7f + (h % 61) * .009f),
          sy = v->scale * (.59f + ((h >> 8) % 39) * .011f);
    if (shape == 0) {
        sy += .46f * v->scale;
        sx += .13f * v->scale;
        base -= size(v, 11);
    }
    if (shape == 2 && layer == 1)
        sy *= .67f;
    if (v->region == SPIRES)
        sy *= 1.38f;
    if (v->region == DUNES) {
        sx *= 1.18f;
        sy *= .72f;
    }
    int facing = (h & 8) ? 1 : -1;
    if ((shape == 2 && layer == 2) || (shape == 0 && (h & 2))) {
        int dx = shape == 0 ? -31 : -4;
        int y = base - (int)(sy * profile(p, dx));
        mast(v, x + facing * (int)(dx * sx), y, size(v, 11 + h % 18), rock);
    }
    Color face[107];
    for (int i = 0; i < COUNT(face); i++)
        face[i] = mix(rock, lit, i);
    int fog = base - size(v, 10);
    for (int i = (int)(p[0].x * sx); i <= (int)(end * sx); i++) {
        int xx = x + i * facing;
        if (xx < 0 || xx >= c->w)
            continue;
        int u = (int)(i / sx);
        int y = base - (int)(profile(p, u) * sy) + (int)(ridge(i, 2, h) * 4) - 2;
        int bottom = base + size(v, 23);
        bool hole = shape == 0 && u >= -20 && u <= 19;
        if (hole)
            bottom = base - (int)(profile(aperture, u) * sy) + (int)(ridge(i, 3, h + 7) * 4) - 2;
        /* Reuse the rock texture between stripe and seam boundaries. */
        int end_y = min_i(bottom, c->h);
        for (int j = max_i(0, y); j < end_y;) {
            int stripe = (j - base) / 5;
            int seam = (int)div_floor(j - base, 14);
            int next = min_i(end_y, base + min_i((seam + 1) * 14, stripe * 5 + (stripe < 0 ? 1 : 5)));
            uint32_t line = hash2(div_floor(i + stripe, 4), seam, h);
            int bright = (line % 5 == 0 ? 36 : 0) + (hash2(i + stripe, 0, h) % 17);
            for (; j < next; j++) {
                int d = j - y;
                int light = d < 2 + (int)(line % 4) ? bright + 54 : bright;
                Color col = face[hole && j > bottom - 4 ? 0 : light];
                if (j > fog)
                    col = mix(col, haze, (j - base) * 5 + 55);
                if (shape == 2 && d > 3 && mod(j - base, 4) == 0 && hash2(i, j - base, h) % 8 == 0)
                    col = mix(col, 0xffdea0, 129 + v->dark / 3);
                c->pixels[j * c->w + xx] = col;
            }
        }
    }
}
static void mountains(View *v, int ground) {
    Canvas *c = v->c;
    const Color day[] = {0xf18780, 0xc8688c, 0x75407d, 0x46306d, 0x312558};
    const Color night[] = {0x60457b, 0x453567, 0x29295b, 0x1d1b41, 0x131333};
    const int dist[] = {13, 9, 6, 4, 2};
    for (int k = 0; k < COUNT(day); k++) {
        Pos par = div_floor(v->center, dist[k]) - c->w / 2;
        uint32_t key = v->seed + k * 563;
        Color rock = mix(day[k], night[k], v->dark);
        Color lit = mix(0xffb483, 0xb59af5, v->dark);
        Color mist = mix(rock, lit, 70);
        int base = v->sea + size(v, k * 8);
        if (k == 1 || k == 2) {
            int gap = size(v, k == 1 ? 173 : 220);
            for (Pos col = div_floor(par, gap) - 1; col * gap < par + c->w + gap; col++) {
                uint32_t h = hash2(col, k, key);
                int x = (int)(col * gap - par) + size(v, k == 1 ? 38 : 21);
                int shape = h % 3;
                if (k == 2 && col >= -1 && col <= 1)
                    shape = (int)col + 1;
                if (k == 1 && col == 0) {
                    x += size(v, 64);
                    shape = 2;
                }
                if (k == 1 && col == -1) {
                    x += size(v, 3);
                    shape = 1;
                }
                if (k == 1 && col == 1)
                    continue;
                if (k == 2 && col == 0)
                    x -= size(v, 57);
                if (k == 2 && col == 1)
                    x -= size(v, 35);
                crag(v, x, base, shape, k, h, rock, lit, mist);
            }
        }
        int prev = 0;
        int bot = min_i(c->h, base + size(v, 25));
        /* Outside the narrow band of sunlight each row has one color,
         * plus a brighter version along the edge. */
        /* n <= 1.31, so the highest ridge is at most 35 scaled
         * pixels above base, plus three pixels of noise. */
        enum { ABOVE = 35 * MAX_SCALE + 3, BELOW = 25 * MAX_SCALE };
        Color slope[ABOVE + BELOW], rim[ABOVE + BELOW];
        int shade[ABOVE + BELOW];
        for (int d = -ABOVE; d < BELOW; d++) {
            int f = k == 4 ? bound(-d * 2, 0, 33) : bound(d * 3 + 36, 0, 82);
            shade[d + ABOVE] = f;
            slope[d + ABOVE] = mix(rock, lit, f);
            rim[d + ABOVE] = mix(rock, lit, f + (k >= 3 ? 10 : 25));
        }
        for (int x = 0; x < c->w; x++) {
            Pos p = par + x;
            float n = ridge(p, 47, key) * .61f + ridge(p, 14, key + 59) * .35f +
                      ridge(p, 6, key + 179) * .22f + ridge(p, 2, key + 17) * .13f;
            int y = base - size(v, n * (27 + k * 2) - 11);
            if (k >= 3)
                y -= (int)(hash2(p, 0, key) % 4);
            int warm = bound(200 - abs(x - v->sun) * 2, 0, 160) * (255 - v->dark) / 255;
            Color a = mix(rock, 0xffca8b, warm / (k + 1));
            int edge = bound((y - prev) * (x < v->sun ? 1 : -1), 0, 4);
            prev = y;
            if (k == 4 && bot < c->h)
                box(c, x, bot, 1, ground + 20 - bot, a);
            if (a == rock) {
                int j = max_i(0, y);
                for (; j < min_i(y + edge, bot); j++)
                    c->pixels[j * c->w + x] = rim[j - base + ABOVE];
                for (; j < bot; j++)
                    c->pixels[j * c->w + x] = slope[j - base + ABOVE];
            } else {
                for (int j = max_i(0, y); j < bot; j++) {
                    int f = shade[j - base + ABOVE];
                    if (j < y + edge)
                        f += k >= 3 ? 10 : 25;
                    c->pixels[j * c->w + x] = mix(a, lit, f);
                }
            }
        }
    }
}

/* A wall tile depends only on the seed and its location on the parallax
 * plane. Store brightness, so biome changes need only a different palette.
 * Modulo indexing bounds the cache and permits arbitrary camera jumps. */
enum { WALL = 128 };
typedef struct {
    Pos x, y;
    uint32_t seed;
    bool valid;
    uint8_t shade[WALL][WALL];
} WallTile;

static const WallTile *wall_tile(Pos tx, Pos ty, uint32_t seed) {
    /* Allow a full 3840x2160 view plus partially visible edge tiles. */
    static WallTile cache[18][32];
    WallTile *tile = &cache[mod(ty, COUNT(cache))][mod(tx, COUNT(cache[0]))];
    if (tile->valid && tile->x == tx && tile->y == ty && tile->seed == seed)
        return tile;
    tile->x = tx;
    tile->y = ty;
    tile->seed = seed;
    tile->valid = true;
    for (int x = 0; x < WALL; x++) {
        Pos wx = tx * WALL + x;
        int rise = (int)(ridge(wx, 39, seed) * 27 + ridge(wx, 6, seed + 39) * 12);
        Pos top = ty * WALL + rise;
        for (Pos row = div_floor(top, 74); row * 74 < top + WALL; row++) {
            int y = (int)(row * 74 - top);
            int stone = (int)(ridge(wx, 31, seed + (uint32_t)row) * 32 +
                              ridge(wx, 7, seed + 27) * 12);
            int seam = stone / 2 + 9 + (hash2(wx, row, seed) % 6);
            for (int j = max_i(y, 0); j < min_i(y + 74, WALL); j++) {
                int f = j - y;
                tile->shade[j][x] = f < seam ? f * 4 : bound(204 + stone - f * 3, 0, 255);
            }
        }
    }
    return tile;
}

/* A dimmer, slower-moving wall is visible through the air cells underground.
 * Start it below the last ridge, even while the open sky is still visible. */
static void caverns(View *v, Pos top, int ground) {
    Canvas *c = v->c;
    if (ground >= c->h)
        return;
    const Color glow_color[] = {0x58f0d6, 0xe69974, 0x67daf5, 0x87eeb8,
                                0xff583a, 0x3baefb, 0xc67ded, 0xed8863};
    Color lamp = glow_color[v->region];
    Color dark = mix(0x0b0d20, lamp, 8);
    Color pale = mix(0x191735, lamp, 35);
    Color wall[256];
    for (int i = 0; i < COUNT(wall); i++)
        wall[i] = mix(dark, pale, i);
    int start = max_i(0, ground);
    Pos left = div_floor(v->center, 2) - c->w / 2;
    Pos scroll = div_floor(top, 2);
    for (int y = start; y < c->h;) {
        int dy = mod(scroll + y, WALL);
        int rows = min_i(c->h - y, WALL - dy);
        for (int x = 0; x < c->w;) {
            int dx = mod(left + x, WALL);
            int cols = min_i(c->w - x, WALL - dx);
            const WallTile *tile = wall_tile(div_floor(left + x, WALL),
                                             div_floor(scroll + y, WALL), v->seed);
            for (int j = 0; j < rows; j++) {
                const uint8_t *shade = tile->shade[dy + j] + dx;
                Color *p = c->pixels + (y + j) * c->w + x;
                if (y + j < ground + 19) {
                    int alpha = 10 + (y + j - ground) * 14;
                    for (int i = 0; i < cols; i++)
                        p[i] = mix(p[i], wall[shade[i]], alpha);
                } else {
                    for (int i = 0; i < cols; i++)
                        p[i] = wall[shade[i]];
                }
            }
            x += cols;
        }
        y += rows;
    }
    for (Pos col = div_floor(left, 80) - 1; col * 80 < left + c->w + 50; col++) {
        for (Pos row = div_floor(scroll + start, 62) - 1; row * 62 < scroll + c->h + 50; row++) {
            uint32_t h = hash2(col, row, v->seed);
            int x = (int)(col * 80 - left) + h % 80;
            int y = (int)(row * 62 - scroll) + (h >> 12) % 62;
            if (y < ground + 35)
                continue;
            if ((h & 7) == 0)
                halo(c, x, y, 34, lamp, 23);
            for (int i = 0; i < 4; i++) {
                h = scramble(h + 1);
                dot(c, x + (int)(h % 29) - 14, y + (int)(h >> 16) % 13 - 6, lamp, 25 + h % 39);
            }
        }
    }
}

void sky(Canvas *c, Pos left, Pos top, uint32_t seed, double seconds, float night, int region, bool twin, bool online) {
    if (!c || !c->pixels || c->w <= 0 || c->h <= 0)
        return;
    Rect previous = c->clip;
    clear_clip(c);
    int ground = (int)clamp(-(double)top, -100000, 100000);
    View v = {.c = c,
              .scale = (float)clamp(c->h / 270., .4, MAX_SCALE),
              .center = left + c->w / 2,
              .seed = seed,
              .dark = (int)(clamp(night, 0, 1) * 255),
              .region = bound(region, 0, BIOMES - 1),
              .t = seconds};
    v.sea = min_i(ground - size(&v, 10), size(&v, 112) + (ground - size(&v, 148)) * 2 / 3);
    v.sun = c->w / 2 - size(&v, 91) - (int)(size(&v, 23) * sin((double)v.center / 3000.));
    if (ground > -20) {
        atmosphere(&v);
        planet(&v);
        clouds(&v);
        if (twin)
            companion(&v, online);
        schooners(&v);
        mountains(&v, ground);
    }
    caverns(&v, top, ground);
    c->clip = previous;
}
