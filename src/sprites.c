#include "catalog.h"
#include "draw.h"

// Fixed paint on the hull and fittings. The five numbers in the stencils
// are shaded using the actual material color, from deepest to lightest.
enum {
  ink = 0x0d1426,
  navy = 0x1a2841,
  blue = 0x344967,
  steel = 0x587896,
  ice = 0x90b8c4,
  pearl = 0xd7e1d5,
  bone = 0xfff6d9,
  sun = 0xffdc78,
  ochre = 0xffac3a,
  orange = 0xe5622d,
  rust = 0x994133,
  plum = 0x582839,
  teal = 0x0c5165,
  sea = 0x118b9b,
  cyan = 0x34f5fa,
  flash = 0xd3ffff,
  mint = 0x70ffb3,
  violet = 0xbd83ff,
  red = 0xff5757
};
static const Color paint[128] = {
    ['#'] = ink,   ['.'] = navy, [':'] = blue,   ['s'] = steel, ['i'] = ice,
    ['p'] = pearl, ['w'] = bone, ['y'] = sun,    ['g'] = ochre, ['o'] = orange,
    ['r'] = rust,  ['u'] = plum, ['t'] = teal,   ['b'] = sea,   ['c'] = cyan,
    ['*'] = flash, ['m'] = mint, ['v'] = violet, ['!'] = red};

static void stencil(Canvas *c, int x, int y, const char *art, Color hue,
                    int facing) {
  Color shades[] = {mix(ink, hue, 64), mix(ink, hue, 155), hue,
                    mix(hue, bone, 97), mix(hue, flash, 180)};
  int start = x;
  for (; *art; art++) {
    unsigned char k = *art;
    if (k == '\n') {
      x = start;
      y++;
      continue;
    }
    if (k != ' ')
      px(c, x, y, k >= '1' && k <= '5' ? shades[k - '1'] : paint[k]);
    x += facing;
  }
}
static void stamp(Canvas *c, int x, int y, const char *art) {
  stencil(c, x, y, art, 0, 1);
}

static void star(Canvas *c, int x, int y, int r, Color hue) {
  line(c, x - r, y, x + r, y, hue);
  line(c, x, y - r - 1, x, y + r + 1, hue);
  if (r >= 3)
    disk(c, x, y, 2, hue);
  disk(c, x, y, r >= 3 ? 1 : 0, 0xffffff);
}

// The two folding landing struts and the boost engines share a silhouette.
// Keep the port wing open to show the cables and the exposed hydraulic ram.
static void booster(Canvas *c, int x, int y, int side, int tier, double t) {
  int e = x + side * 21;
  if (tier >= 2) {
    int length = tier >= 5 ? 23 : 14;
    for (int i = 0; i < length; i++) {
      int u = x + side * (19 + i), v = y - 36 - i / 2;
      box(c, u, v, 1, 12, ink);
      box(c, u, v + 1, 1, 9, steel);
      if (i % 5 != 0 && i != length - 1) {
        for (int j = 2; j <= 9; j++)
          if (j != 6)
            px(c, u, v + j,
               j == 2 ? 0x7ab9ee : ((j + i) % 9 < 2 ? 0x477edb : 0x2f4794));
      }
      px(c, u, v + 1, (i % 5) ? ice : pearl);
      px(c, u, v + 10, (i % 5) ? blue : ochre);
    }
    int u = (int)(t * 8) % (length + 25);
    if (u < length)
      star(c, x + side * (19 + u), y - 35 - u / 2, 1, cyan);
  }
  for (int d = -2; d <= 2; d++) {
    line(c, x + side * 12 + d, y - 13, x + side * 25 + d, y - 3,
         abs(d) == 2 ? ink
         : d == -1   ? pearl
                     : steel);
    line(c, x + side * 20 + d, y - 22, x + side * 26 + d, y - 3,
         abs(d) == 2 ? ink
         : d == -1   ? ice
                     : blue);
  }
  stencil(c, x + side * 19, y - 6,
          "     ###\n"
          "    #is:#\n"
          "  ##.::..##\n"
          " #pyg##gg##g#\n"
          "#ig##gg##ggor#\n"
          "##############",
          0, side);
  stencil(c, x + side * 12, y - 40,
          "      ###\n"
          "     #yg#\n"
          "    #ygor#\n"
          "   #yygor#\n"
          "  #wyggoor#\n"
          " #prrrruuu#\n"
          " #ppiiss::#\n"
          " #s......:#\n"
          " #ygooooru#\n"
          " #o#:::::#r#\n"
          " #r#iiss::##\n"
          " #u#::::::##\n"
          " ##wpppppis#\n"
          " #wppiiiiss:#\n"
          " #wppii:sss:#\n"
          " #ypiiss::s:#\n"
          " #ggorrrruu:#\n"
          " #ggorru.##:#\n"
          " #orru.#iss##\n"
          " #rru.#i:..s#\n"
          " #:..#is.#.:#\n"
          " #s:.#s:...:#\n"
          "  ###.#::::#\n"
          "   #...####\n"
          "   #sis:::#\n"
          "  #s:#s:#::#\n"
          "  #::::::::#\n"
          "  #.tttttt.#\n"
          "   ########",
          0, side);
  if (tier >= 1) {
    int b = x + side * 19;
    glow(c, b, y - 12, 8, cyan, 54 + (int)(22 * sin(4 * t)));
    box(c, b - 2, y - 13, 5, 1, cyan);
    box(c, b - 1, y - 13, 3, 1, flash);
  }
  if (tier >= 4) {
    stencil(c, x + side * 19, y - 43,
            "   p\n"
            "   s\n"
            "  :ss\n"
            "  :c: \n"
            "  :s: \n"
            "  :c: \n"
            "  :::",
            0, side);
    glow(c, e, y - 40, 5, cyan, 65 + (int)(27 * sin(t * 3)));
    for (int j = 0; j < 3; j++)
      box(c, e - 2, y - 26 + j * 2, 4, 1, j == (int)(t * 6) % 3 ? flash : teal);
  }
  if (side < 0) {
    // Umbilicals droop under their own weight.
    for (int i = 0; i < 17; i++) {
      int v = y - 14 + i * (16 - i) / 7;
      box(c, x - 20 + i, v, 1, 3, ink);
      px(c, x - 20 + i, v + 1, i % 3 ? rust : ochre);
    }
  }
}

static void transmitter(Canvas *c, int x, int y, int tier, double t,
                        bool complete) {
  if (tier < 1)
    return;
  int mast = y - 49 - (tier >= 3 ? 6 : 0) - (tier >= 4 ? 5 : 0);
  box(c, x - 4, mast, 9, y - mast - 40, ink);
  for (int k = mast; k < y - 42; k += 4)
    stamp(c, x - 3, k,
          "pi:#:is\n"
          "s:.#.:s\n"
          "##gcg##\n"
          "#::#::#");
  stamp(c, x - 7, mast - 2,
        "###############\n"
        "#pyggg#####ggo#\n"
        " #i:.#ccc#.:s#\n"
        "  ##:::::::##");
  if (tier < 3)
    return;
  int v = mast - 8;
  for (int side = -1; side <= 1; side += 2) {
    stencil(c, x + side * 4, mast - 11,
            "     ##\n"
            "    #w#\n"
            "    #y#\n"
            "   #pg#\n"
            "   #io#\n"
            "  #gt#\n"
            " #ygt#\n"
            "#ygc#\n"
            "#rs#\n"
            "###",
            0, side);
  }
  Color light = complete ? sun : tier >= 6 ? violet : cyan;
  if (tier >= 5) {
    v -= 7;
    if (complete) {
      for (int i = 0; i < 20; i++) {
        int h = (int)(t * 14 + i * 17) % 56;
        dot(c, x + (i * 71 % 33 - 16) * (h + 20) / 70, v - h, bone,
            220 - 3 * h);
      }
      int top = c->clip.y;
      shade(c, x - 5, top, 11, v - top, light, 36);
      shade(c, x - 2, top, 5, v - top, light, 114);
      box(c, x, top, 1, v - top, flash);
    }
    int r = tier >= 6 ? 12 : 9;
    ring(c, x, v, r + 1, ink);
    ring(c, x, v, r, ochre);
    ring(c, x, v, r - 1, blue);
    for (int i = 0; i < 8; i++) {
      double a = i * .78539816 + t * .33;
      int u = x + (int)round(r * cos(a)), w = v + (int)round(r * sin(a));
      disk(c, u, w, 2, ink);
      disk(c, u, w, 1, i % 2 ? orange : light);
      px(c, u, w, bone);
    }
    if (tier >= 6) {
      for (int i = 0; i < 90; i++) {
        double a = i * .06981317 + t * .95;
        int u = (int)round(19 * cos(a)), w = (int)round(6 * sin(a) - u * .32);
        px(c, x + u, v + w, i % 9 ? light : flash);
        if (i % 30 == 0)
          star(c, x + u, v + w, 2, light);
      }
    }
    if (tier >= 7) {
      for (int i = 0; i < 5; i++) {
        double a = i * 1.256637 + t;
        int u = x + (int)round(cos(a) * 18), w = v + (int)round(sin(a) * 18);
        disk(c, u, w, 3, ink);
        disk(c, u, w, 2, ochre);
        star(c, u, w, 1, flash);
      }
    }
  }
  int bob = (int)round(1.1 * sin(t * 2.5));
  glow(c, x, v + bob, 17, light, 130 + (int)(30 * sin(t * 4)));
  star(c, x, v + bob, tier >= 5 ? 6 : 3, light);
}

void draw_hub(Canvas *c, int x, int y, int tier, double seconds,
              bool complete) {
  if (!c || !c->pixels)
    return;
  tier = complete ? 7 : bound(tier, 0, 7);
  double t = fmod(seconds, 3600.);
  shade(c, x - 30, y, 60, 2, ink, 118);
  glow(c, x, y - 4, 23, cyan, 51);
  // Tattered wind streamer and telescoping mast.
  box(c, x - 13, y - 57, 2, 25, ink);
  box(c, x - 13, y - 57, 1, 13, ice);
  for (int j = 0; j < 16; j++) {
    int v = y - 55 + (int)round(sin(t * 3 - j * .48) * (j * .08 + .55));
    int h = j < 10 ? 6 : 2 + (15 - j) / 2;
    box(c, x - 14 - j, v, 1, h, j < 2 ? sun : j % 8 > 5 ? rust : orange);
    px(c, x - 14 - j, v, j < 10 ? ochre : orange);
  }
  disk(c, x - 13, y - 58, 1, ink);
  px(c, x - 13, y - 59, red);
  if (fmod(t, 2) < .36) {
    glow(c, x - 13, y - 59, 6, red, 155);
    px(c, x - 13, y - 59, bone);
  }
  // Starboard dish.
  line(c, x + 7, y - 39, x + 14, y - 48, ink);
  line(c, x + 8, y - 39, x + 15, y - 48, blue);
  stamp(c, x + 10, y - 54,
        " ##       #\n"
        " #w#     #g#\n"
        " #wp#   #s#\n"
        " #wpp# #s#\n"
        " #ippi#s#\n"
        " #sippi#\n"
        "  #sipip#\n"
        "   #siiip#\n"
        "   #.sssiw#\n"
        "  #s:#######\n"
        " #::#");
  transmitter(c, x, y, tier, t, complete);
  booster(c, x, y, -1, tier, t);
  booster(c, x, y, 1, tier, t);
  // Curved command module. White ablative tiles meet an amber heat shield.
  stamp(c, x - 16, y - 45,
        "          #############\n"
        "        ##wwpppppiiiiss##\n"
        "       #piss::.....:::sss#\n"
        "      #iggggggggggggoooorr#\n"
        "     #wyyggggooooorrrooorru#\n"
        "    #wpppppiisssssssssss::::#\n"
        "   #wppppp#############iiss::#\n"
        "   #wppi##.............##is::#\n"
        "  #wppi#.tbbbbbbbbbbtttt.#ss::#\n"
        "  #wpi#.b**ccccccbbbbbttt.#s::#\n"
        " #wpp#.b*cbbccbbbtbbbbbttt.#:::#\n"
        " #wpi#.ccbbcbbttttttttbbbtt#s::#\n"
        " #ypi#bcbbcbttttttttttttbbt#s::#\n"
        " #ygi#bbbbbttttttttttttttbt#s::#\n"
        " #ygi#bbbbttt..........tttt#s::#\n"
        " #ggs#bbbttt.............tt#:rr#\n"
        " #ogs#.btt................#s:rr#\n"
        " #oos#..t.................#:rru#\n"
        " #oru:#..btt............t#:rruu#\n"
        " #rru:s##.bbccccccccbbt.##:uuuu#\n"
        " #uuu:iss###############is:...:#\n"
        " #ssiipppppppppppppppiiiiss::::#\n"
        "#wpipppppppppppppppiiiiisss:::::#\n"
        "#piisiiiiisss:::::ssiiiiisss::s:#\n"
        "#is:#::::#.............#::::#:::#\n"
        "#is.#cyyc#::#########::#cyyc#.:.#\n"
        "#ss.######.#siiiiiiis#.######.:.#\n"
        "#:ss#::::#.i#:::::::#s.#::::#s::#\n"
        " #yg#....#.i#.......#s.#....#go#\n"
        " #yo#::::#.i#.ttttt.#s.#::::#or#\n"
        " #or#....#.i#.tbbbt.#s.#....#ru#\n"
        "  #u#::::#.i#.tbbbt.#s.#::::#u#\n"
        "  #:#....#.i#.ttttt.#s.#....#:#\n"
        "  #s######.i#.......#s.######:#\n"
        "   #gg##gg#i#.......#s#gg##go#\n"
        "   #g##gg##i#.......#s#g##gor#\n"
        "    #######s#########s#######\n"
        "     #:.:.#iicccccccis#.:.:#\n"
        "     #:s:.#############.:s:#\n"
        "     #####:iisssssssii:#####\n"
        "    #s:::#:::::::::::::#::.:#\n"
        "    #....#iiisssssssiis#....#\n"
        "   #ssiis#:::::::::::::#siiss#\n"
        "  #i:..:i#pppiiiiiiiipp#i:..:s#\n"
        "  #############################");
  // A living guidance light, with the aperture opening after repair.
  int pulse = (int)(sin(t * 2.8) * 24);
  int eye = x + (int)round(sin(t * .85) * 2);
  glow(c, eye, y - 31, 12, cyan, 66 + pulse);
  star(c, eye, y - 31, 3, cyan);
  if (tier == 0) {
    stamp(c, x + 4, y - 36, "    s\n   :\n  :\n  .::s\n :.\n.\n:");
    for (int j = 0; j < 6; j++) {
      int drift = ((int)(t * 9) + j * 4) % 24;
      int u = x - 18 - (drift * drift) / 44 + (int)(1.4 * sin(drift * .7 + t));
      glow(c, u, y - 37 - drift, 3 + drift / 4, navy, 98 - drift * 4);
    }
  } else {
    box(c, x - 2, y - 16, 5, 1, cyan);
    box(c, x - 2, y - 15, 5, 2, sea);
    px(c, x - 1, y - 15, flash);
    glow(c, x, y - 15, 9, cyan, 78 + pulse);
  }
  for (int s = -1; s <= 1; s += 2) {
    int u = x + s * 10;
    glow(c, u, y - 20, 6, tier ? cyan : sun, 90 + pulse);
    box(c, u - 1, y - 20, 3, 1, tier ? flash : bone);
  }
  glow(c, x, y - 8, 9, cyan, 80 + pulse);
  box(c, x - 2, y - 8, 5, 1, flash);
}

// Draw one native tile. Outline after compositing so touching components
// do not have a second black seam. Rotate flow fittings around the center.
static void transfer(Canvas *dst, int x, int y, int size, const Canvas *tile,
                     int turn) {
  const Color *buf = tile->pixels;
  for (int j = 0; j < size; j++)
    for (int i = 0; i < size; i++) {
      int a = (2 * i + 1) * 8 / size, b = (2 * j + 1) * 8 / size;
      int u = (turn & 1) ? b : a, v = (turn & 1) ? a : b;
      if (turn >= 2)
        u = 15 - u;
      if (turn == 1 || turn == 2)
        v = 15 - v;
      int k = u + 16 * v;
      Color color = buf[k];
      if (!color) {
        if ((u && buf[k - 1]) || (u < 15 && buf[k + 1]) || (v && buf[k - 16]) ||
            (v < 15 && buf[k + 16]))
          color = ink;
        else
          continue;
      }
      px(dst, x + i, y + j, color);
    }
}

static void drum(Canvas *c, int x, int y, int r, Color color) {
  disk(c, x, y, r, ink);
  disk(c, x, y - 1, r - 1, mix(color, bone, 54));
  disk(c, x, y, r - 1, mix(color, navy, 87));
  disk(c, x, y, r - 2, color);
  px(c, x - 1, y - 1, bone);
}
static void rotor(Canvas *c, int x, int y, int r, int n, double t,
                  Color color) {
  disk(c, x, y, r, navy);
  for (int j = 0; j < n; j++) {
    double a = 6.2831853 * j / n + t;
    int u = x + (int)round((r - 1) * cos(a)),
        v = y + (int)round((r - 1) * sin(a));
    disk(c, u, v, 1, mix(color, navy, 85));
    line(c, x, y, u, v, color);
    px(c, u, v, mix(color, bone, 98));
  }
  drum(c, x, y, 2, ochre);
}

static void floor_plate(Canvas *c, Color light) {
  stamp(c, 1, 12,
        "is::::::::ssis\n"
        "s:..#####...::\n"
        ".:#.s.s.s.#.:.");
  box(c, 11, 13, 2, 1, light);
}
static void pipework(Canvas *c, int kind, int frame, Color liquid) {
  box(c, 0, 5, 16, 6, steel);
  box(c, 0, 6, 16, 3, liquid);
  box(c, 0, 9, 16, 1, teal);
  box(c, 0, 10, 16, 1, blue);
  if (frame >= 0)
    box(c, frame % 14, 6, 3, 1, flash);
  for (int i = 0; i < 2; i++)
    stamp(c, i * 12, 4,
          ".wi.\n"
          ".pi.\n"
          ".is.\n"
          ".is.\n"
          ".ss.\n"
          ".s:.\n"
          ".::.\n"
          ".:..");
  if (kind == B_OUTLET) {
    stamp(c, 6, 2, "gyygg\n  i\n  :");
    drum(c, 8, 8, 4, ochre);
    disk(c, 8, 8, 2, ink);
    stamp(c, 12, 4, "gg.\nrg.\n.r.\n.r.\n.r.\n.r.\n.r.\n.r.");
    box(c, 15, 7, 1, 2, liquid);
  } else
    stamp(c, 6, 5, ".#. \n#y#.\n.#y#\n.#y#\n#y#.\n.#.");
}
static void conveyor(Canvas *c, int kind, int frame, Id cargo) {
  bool lift = kind == B_LIFT;
  int h = lift ? 4 : 8;
  box(c, 0, h, 16, 6, navy);
  box(c, 0, h, 16, 1, steel);
  box(c, 0, h + 5, 16, 1, blue);
  for (int j = 0; j < 4; j++) {
    int u = mod(frame, 4) + 4 * j;
    px(c, u, h, pearl);
    px(c, 15 - u, h + 5, ice);
  }
  for (int j = 2; j <= 14; j += 4) {
    disk(c, j, h + 3, 1, rust);
    px(c, j, h + 2, ochre);
  }
  int u = 2 + mod(frame, 12);
  if (lift) {
    for (int j = 0; j < 2; j++)
      stamp(c, mod(u + j * 8, 16) - 2, 7, ".ss\nwi..\npi..\nis..\n.sss\n .::");
  }
  if (cargo > 0 && cargo < ITEM_COUNT) {
    disk(c, u, h + (lift ? 4 : -3), 2, ink);
    drum(c, u, h + (lift ? 4 : -3), 2, tint_of(cargo));
  }
  stamp(c, 6, h, "#y#.\n.#y#\n..#y#\n..#y#\n.#y#\n#y#.");
}
static void servo(Canvas *c, double t) {
  int u = 10 + (int)round(2 * cos(t)), v = 5 + (int)round(2 * sin(t));
  for (int j = -2; j <= 2; j++) {
    Color k = abs(j) == 2 ? ink : j < 0 ? sun : j == 0 ? ochre : orange;
    line(c, 4 + j, 11, 7 + j, 3, k);
    line(c, 7, 3 + j, u, v + j, k);
  }
  drum(c, 4, 11, 3, steel);
  drum(c, 7, 3, 3, ochre);
  px(c, 7, 3, ink);
  stamp(c, u - 2, v, ".si:.\n i:s\n s :\ns   :\n p i");
}
static void press(Canvas *c, int kind, int wave, Color light) {
  floor_plate(c, light);
  for (int u = 1; u < 14; u += 11)
    stamp(c, u, 3, "pis\nis:\nis:\nis:\nis:\nis:\nis:\nis:\ns::");
  stamp(c, 1, 1,
        "wyyggggggggggo\ny##gg##gg##gor\n##oo##oo##ooru\n.:::::::::::..");
  if (kind == B_ASSEMBLER || kind == B_CHIP) {
    stamp(c, 4 + wave, 4, "pis:\nggo.\n ci\n t");
    stamp(c, 5, 10, " :ssis\n.gggr.");
    if (light == cyan) {
      line(c, 5 + wave, 7, 5 + wave, 10, kind == B_CHIP ? violet : cyan);
      star(c, 5 + wave, 9, 1, flash);
    }
    if (kind == B_CHIP)
      box(c, 2, 2, 12, 1, violet);
  } else {
    int u = kind == B_CRUSHER ? 2 : 4;
    box(c, 6, 5, 4, wave + 1, blue);
    box(c, 7, 5, 1, wave + 1, ice);
    box(c, u, 5 + wave, 16 - u * 2, 3, navy);
    box(c, u, 5 + wave, 16 - u * 2, 1, pearl);
    if (kind == B_CRUSHER) {
      for (int j = 4; j < 13; j += 2)
        px(c, j, 8 + wave, steel);
      drum(c, 3, 4, 3, rust);
    }
    box(c, 5, 11, 6, 1, orange);
  }
}
static void furnace(Canvas *c, int kind, int frame, Color light) {
  bool room = kind >= B_KILN_ROOM;
  bool hot = kind == B_PLASMA_ROOM || kind == B_ARC;
  Color brick = hot                    ? ice
                : kind == B_SMELTER    ? pearl
                : kind == B_BLAST_ROOM ? steel
                                       : 0xc45b36;
  stencil(c, 1, 1,
          "     4444\n"
          "     3322\n"
          "    233321\n"
          "   44432221\n"
          "  3332333121\n"
          "  2344554211\n"
          "  3441111421\n"
          "  24.####.21\n"
          " 332.####.211\n"
          " 432.####.322\n"
          " 231.####.211\n"
          " 442......321\n"
          "43332232222211\n"
          "22211121112111",
          brick, 1);
  if (room || kind == B_SMELTER) {
    for (int j = 1; j < 14; j += 11) {
      box(c, j, room ? 2 : 6, 3, room ? 11 : 7, blue);
      box(c, j, room ? 2 : 6, 1, room ? 10 : 6, steel);
      for (int h = room ? 2 : 6; h < 13; h += 4)
        box(c, j, h, 3, 1, hot ? cyan : ochre);
    }
    if (room)
      stamp(c, 1, 2, "wpississsssss:\ns::..####..:::");
  }
  if (kind == B_ARC) {
    stamp(c, 1, 1,
          "gp#        #pg\nos#        #so\n is#      #si\n  isc    csi");
    line(c, 4, 4, 6, 5 + (frame & 1), cyan);
    line(c, 6, 5 + (frame & 1), 11, 4, flash);
  }
  for (int j = 0; j < 4; j++) {
    int h = frame < 0 ? 1 : 2 + (int)(hash2(j, frame, 8) % 4);
    box(c, j + 6, 12 - h, 1, h, hot ? violet : frame < 0 ? rust : orange);
    if (h > 1)
      box(c, j + 6, 13 - h, 1, h - 1, hot ? cyan : sun);
  }
  px(c, 3, 12, light);
}

static void tower(Canvas *c, int u, int v, Color hue, int frame) {
  stencil(c, u, v,
          " ppsi\n"
          "siiss:\n"
          ".2221.\n"
          "s4332:\n"
          "i5332:\n"
          "i4332:\n"
          "s4332:\n"
          ".2221.\n"
          "iiss::\n"
          ".:::..",
          hue, 1);
  if (frame >= 0)
    px(c, u + 3, v + 6 - frame % 4, flash);
}
static void laboratory(Canvas *c, int kind, int frame, Color light) {
  floor_plate(c, light);
  if (kind == B_LAB) {
    stamp(c, 1, 1,
          "  ppi      gc\n  i s      :s\n  i s    ###s\n  i s    ps s\n i::ss  "
          " ci i\n pccci   :s i\nipcmmbs  ss i\nismmmbs  c: i\nistbbc:  s: "
          "s\n.ppiis. :ss:s\nwwppppppppiiss");
    if (frame >= 0)
      px(c, 4, 8 - frame % 5, flash);
    return;
  }
  int h = kind == B_REFINERY ? 1 : kind == B_CHEM ? 3 : 2;
  stamp(c, 3, 1, " .siiiiis.\n s:.....:s\n s:     :s");
  Color a = kind == B_REFINERY ? 0x874639
            : kind == B_CRYO   ? 0x559aff
            : kind == B_CHEM   ? mint
                               : sea;
  tower(c, 1, h, a, frame);
  tower(c, 9, kind == B_REFINERY ? 4 : 3,
        kind == B_CRYO           ? cyan
        : kind == B_CHEM         ? violet
        : kind == B_ELECTROLYZER ? sun
                                 : orange,
        frame);
  if (kind == B_CRYO || kind == B_REFINERY) {
    for (int j = 0; j < 4; j++)
      box(c, 1, h + j * 2, 6, 1, kind == B_CRYO ? pearl : steel);
  } else if (kind == B_CHEM)
    drum(c, 8, 9, 3, orange);
  else
    stamp(c, 6, 6, "  y\n y\nyyy\n y\ny");
}
// Twin server racks flank the glass light pipe of the roof projector.
static void mainframe(Canvas *c, int frame) {
  stamp(c, 1, 1,
        "    pccccs    \n"
        " wppsi**isppi \n"
        "piiis#tt#iiiss\n"
        "g...:#bb#:...o\n"
        "i###.#cc#.###s\n"
        "s:::.:**:.::::\n"
        "i###.c**c.###s\n"
        "s:::.:cc:.::::\n"
        "i###.#bb#.###s\n"
        "s:::.#tt#.::::\n"
        "i###.#bb#.###s\n"
        "gsss:piis:ssso\n"
        "s.##########.:\n"
        ":ss::::::::ss.");
  const Color leds[] = {sea, violet, sea, cyan};
  for (int row = 0; row < 4; row++) {
    int y = 5 + row * 2;
    for (int side = 0; side < 2; side++) {
      int x = 2 + 8 * side;
      bool read = frame >= 0 && (frame / 3 + row + 2 * side) % 4 == 0;
      box(c, x, y, 2, 1, read ? flash : leds[row]);
      px(c, x + 2, y, read ? sun : row == side * 3 ? ochre : teal);
    }
  }
  if (frame >= 0) {
    box(c, 6, 1, 4, 1, flash);
    box(c, 7, 11 - frame / 2 % 8, 2, 1, flash);
  }
}

static void machine(Canvas *c, int kind, int frame, double t, Color light,
                    Id cargo) {
  int wave = (int)round(1.5 + 1.5 * sin(t));
  Color liquid = cargo && cargo < ITEM_COUNT ? tint_of(cargo) : sea;
  switch (kind) {
  case B_NONE:
    stamp(c, 1, 4,
          " yggg    iss:\n :ss:    "
          "s:::\nwwpppppppppiis\nygggggooooooor\nruuuuuuuuuuuuu\n gr        "
          "gr\n grgggggggggr\n gr        gr\n ru        ru");
    break;
  case B_BELT:
  case B_LIFT:
    conveyor(c, kind, max_i(0, frame), cargo);
    break;
  case B_OUTLET:
  case B_PIPE:
    pipework(c, kind, frame, liquid);
    break;
  case B_ARM:
    floor_plate(c, light);
    servo(c, t);
    break;
  case B_CRATE:
  case B_DEPOT:
    stencil(c, 1, kind == B_DEPOT ? 4 : 3,
            " s4444444444s\n"
            "pi3333333333is\n"
            "is2222112222s:\n"
            "s343332233343:\n"
            "s324322223423:\n"
            "s222431134222:\n"
            "s332244442233:\n"
            "s222342243222:\n"
            "s324322223423:\n"
            "s343332233343:\n"
            "is2222222222s:\n"
            " ss::::::::ss",
            kind == B_DEPOT ? steel : 0xb66e3d, 1);
    if (kind == B_DEPOT) {
      stamp(c, 1, 1, "piis      siis\n:s:gggggggg:s:\n :.:.c**c:..:");
      box(c, 6, 8, 4, 2, light);
    }
    break;
  case B_COMPUTER:
    mainframe(c, frame);
    break;
  case B_ELEVATOR: {
    // The cable exits between the two halves of the magnetic launch gate.
    // Its upward chevron stays visible even on the unpowered build icon.
    bool on = frame >= 0;
    stencil(c, 1, 0,
            "      43\n"
            "  wp  43  pi\n"
            " pi:  43  is:\n"
            " go.#.11.#.go\n"
            " is:#.55.#.is\n"
            " ps:#5445#.is\n"
            " is:54##45:si\n"
            " is54#43#45si\n"
            "pii.#.43.#.iss\n"
            "igs:#.32.#.sgi\n"
            "yoris:22:siorg\n"
            "ru:ssppppss:ur\n"
            "ppiiissssiiiss\n"
            "s:.########.::\n"
            ":..s.s.s.s...:",
            on ? cyan : ice, 1);
    for (int i = 0; i < 2; i++) {
      int u = i ? 12 : 2;
      box(c, u, 3, 2, 1, on ? sun : orange);
      u += i;
      box(c, u, 5, 1, 3, on ? sea : steel);
      if (on)
        px(c, u, 7 - frame / 2 % 3, flash);
    }
    box(c, 5, 13, 6, 1, on ? cyan : teal);
    break;
  }
  case B_HOPPER:
    stamp(c, 1, 2,
          "wpppiiiiiiiiss\n"
          "s::::::::::::.\n"
          " yggggoggggoo\n"
          "  yggoogoorr\n"
          "   gooorrru\n"
          "    isss::\n"
          "    .:::..\n"
          "     .is.\n"
          "    ssss::\n"
          "     .::.");
    if (frame >= 0)
      px(c, 8, 12 + frame % 3, liquid);
    break;
  case B_PUMP:
    stamp(c, 1, 1,
          "     pps\n   .isis::::or\n .si.ii\n :  pssi\n    is::\n    is::\n   "
          " is::\n    is::\n    is::iippp\n    is::::sss\n    is::");
    drum(c, 7, 8, 4, ochre);
    rotor(c, 7, 8, 2, 3, t, cyan);
    floor_plate(c, light);
    break;
  case B_SPLITTER:
  case B_SORTER:
    box(c, 6, 6, 5, 10, steel);
    box(c, 7, 6, 3, 10, navy);
    box(c, 0, 5, 16, 6, steel);
    box(c, 0, 6, 16, 4, navy);
    stamp(c, 12, 6, "y\n y\n y\ny");
    stamp(c, 7, 12, "g g\n g");
    drum(c, 8, 8, 4, kind == B_SPLITTER ? ochre : mint);
    line(c, 6, 8, 9, frame % 12 < 6 ? 10 : 7, ink);
    if (kind == B_SORTER)
      stamp(c, 4, 1, "iisssss\nsc*m.m:\n.:::::.");
    break;
  case B_DRILL:
  case B_TAP:
    for (int j = 0; j < 6; j++) {
      int w = (7 - j) / 2;
      box(c, 8 - w, 9 + j, 2 * w + 1, 1, steel);
      px(c, 8 + mod(j + frame, 3) - 1, 9 + j, bone);
    }
    stamp(
        c, 1, 1,
        "    wpppis\n    siiss:\n  ss::::::ss\n wyyggggggggo\n pi.::::::.i:\n "
        "is#yg#gg##s:\n s:#g#gg##os:\n s:#ssssss#s:\n s:  ygor  s:\n i:        "
        "i:\n i:        i:\n s:        s:\nssi:      ssi:");
    if (kind == B_TAP) {
      box(c, 5, 6, 6, 2, violet);
      box(c, 7, 10, 2, 5, cyan);
    }
    break;
  case B_KILN:
  case B_SMELTER:
  case B_KILN_ROOM:
  case B_BLAST_ROOM:
  case B_PLASMA_ROOM:
  case B_ARC:
    furnace(c, kind, frame, light);
    break;
  case B_CRUSHER:
  case B_PRESS:
  case B_ASSEMBLER:
  case B_CHIP:
    press(c, kind, wave, light);
    break;
  case B_WASHER:
    stamp(c, 1, 3,
          "siis\ns::s\nbccbss\nspbbccss\n ysbbbbbcss\n yoissbbbcbbcs\n go  "
          "isssbbbbs\n or    :siiss:\n ru     or\n ru     ru");
    for (int j = 0; j < 3; j++) {
      int u = mod(frame + 4 * j, 12);
      px(c, u + 2, 5 + u * 4 / 11, flash);
    }
    floor_plate(c, light);
    break;
  case B_WIREMILL:
    floor_plate(c, light);
    drum(c, 5, 7, 5, orange);
    rotor(c, 5, 7, 3, 4, t, sun);
    drum(c, 12, 9, 3, steel);
    drum(c, 12, 4, 3, ice);
    box(c, 6, 6, 10, 1, ochre);
    px(c, 6 + mod(frame, 9), 6, bone);
    break;
  case B_LAB:
  case B_CRYO:
  case B_REFINERY:
  case B_CHEM:
  case B_ELECTROLYZER:
    laboratory(c, kind, frame, light);
    break;
  case B_BOILER:
  case B_GENERATOR:
  case B_GEO:
    stamp(c, 1, 1,
          " wps      ss:\n is:      s:.\n is:      s:.\n is:   ss:ss:\n "
          "s::sss:::::.\npissiisssss:s:\ni:::...:::::::\ns.::::::::::.:\ns:::::"
          "::::::::\n:......#::#:::\n:ggggo.####...");
    if (kind == B_GEO)
      tower(c, 8, 2, orange, frame);
    if (kind == B_BOILER) {
      drum(c, 7, 8, 6, orange);
      drum(c, 7, 7, 4, pearl);
      line(c, 7, 7, 6 + wave, 5, ink);
      box(c, 5, 11, 5, 1, ochre);
    } else
      rotor(c, 5, 8, 4, 5, t, kind == B_GEO ? sun : ice);
    floor_plate(c, light);
    break;
  case B_TURBINE:
  case B_FAN:
  case B_CENTRIFUGE:
    if (kind == B_TURBINE)
      pipework(c, B_PIPE, frame, ice);
    floor_plate(c, light);
    drum(c, 8, 7, 7, kind == B_TURBINE ? ochre : steel);
    rotor(c, 8, 7, 5,
          kind == B_TURBINE ? 7
          : kind == B_FAN   ? 3
                            : 4,
          t, kind == B_CENTRIFUGE ? cyan : pearl);
    if (kind == B_CENTRIFUGE)
      for (int j = 0; j < 4; j++)
        drum(c, 8 + (int)round(4 * cos(t + 1.57 * j)),
             7 + (int)round(4 * sin(t + 1.57 * j)), 2, sea);
    break;
  case B_SOLAR:
    box(c, 7, 8, 3, 6, steel);
    for (int j = 0; j < 8; j++) {
      int u = 3 - j / 3;
      box(c, u, 2 + j, 12, 1, ice);
      if (j % 4 != 0)
        for (int i = 0; i < 3; i++) {
          box(c, u + 4 * i, 2 + j, 3, 1, 0x3551a5);
          px(c, u + 4 * i + (j % 3), 2 + j, 0x6586de);
        }
    }
    box(c, 1, 10, 12, 1, steel);
    if (frame >= 0)
      star(c, 3 + wave * 3, 4, 1, flash);
    stamp(c, 4, 13, " ississ\ns::::::s");
    break;
  case B_POLE:
    stamp(c, 1, 1,
          "      gg\n y    ss    y\n o    is    o\nwpippipppipiss\n "
          "s::::is:::::\n      is\n   o  is  o\n  gggggggggo\n      is\n      "
          "is\n      is\n     isss\n     s:::\n    s:::::");
    px(c, 7, 1, light);
    break;
  case B_BATTERY:
  case B_REACTOR:
    for (int j = 0; j < 3; j++) {
      int u = 2 + j * 4;
      stamp(c, u, 2,
            " is\npiis\n:..:\ns..:\ns..:\ns..:\ns..:\ns..:\ns..:\ns:::");
      box(c, u + 1, 6 + j, 2, 5 - j, kind == B_REACTOR ? mint : ochre);
      if (frame >= 0)
        px(c, u + 1, 10 - mod(frame + j, 5 - j), flash);
    }
    if (kind == B_REACTOR) {
      box(c, 1, 3, 14, 2, blue);
      drum(c, 7, 9, 4, steel);
      disk(c, 7, 9, 2, mint);
    }
    floor_plate(c, light);
    break;
  case B_FUSION:
  case B_ACCEL:
  case B_WARP:
  case B_SYNTH: {
    Color hue = kind == B_FUSION  ? orange
                : kind == B_ACCEL ? cyan
                : kind == B_WARP  ? violet
                                  : mint;
    floor_plate(c, light);
    drum(c, 8, 7, 7, steel);
    disk(c, 8, 7, 5, ink);
    ring(c, 8, 7, 4, hue);
    if (kind == B_WARP)
      disk(c, 8, 7, 3, 0x45235b);
    if (kind == B_SYNTH)
      stamp(c, 6, 5, "  m\n mmm\nmm*mm\n tbt\n  t");
    if (kind == B_FUSION)
      star(c, 8, 7, 2, sun);
    for (int i = 0; i < 4; i++) {
      double a = 1.5707963 * i + t * .3;
      drum(c, 8 + (int)round(5 * cos(a)), 7 + (int)round(5 * sin(a)), 2, hue);
    }
    break;
  }
  case B_SUPPLY:
  case B_SENSOR:
  case B_LAMP:
  case B_SWITCH:
    floor_plate(c, light);
    stamp(c, 5, 5, " ppii\n .ss:\n  is\n  is\n  is\n iss:\ns:::::");
    if (kind == B_LAMP) {
      stamp(c, 4, 1,
            "  .ss.\n "
            "is::s:\niippissi\ns.m**m.:\ns.*mmc.:\ns.mmmc.:\ns.mccm.:\nis::::s:"
            "\n .::::.");
    } else if (kind == B_SWITCH) {
      line(c, 7, 9, frame < 0 ? 3 : 12, 3, pearl);
      drum(c, frame < 0 ? 3 : 12, 3, 3, frame < 0 ? red : mint);
      drum(c, 7, 10, 3, steel);
    } else if (kind == B_SENSOR) {
      drum(c, 7, 6, 5, pearl);
      disk(c, 8, 6, 3, navy);
      disk(c, 9, 6, 1, red);
      px(c, 9, 5, flash);
    } else {
      for (int j = 0; j < 3; j++)
        ring(c, 8, 5, 2 + j * 2, j == mod(frame / 4, 3) ? flash : sea);
      drum(c, 8, 5, 2, sun);
    }
    break;
  case B_HEATER:
  case B_CHILLER:
    floor_plate(c, light);
    for (int i = 0; i < 4; i++) {
      int u = 2 + 3 * i;
      stamp(c, u, 3, "pi:\nis:\nis:\nis:\nis:\nis:\nis:\nis:\ns::");
      box(c, u + 1, 5, 2, 6, kind == B_HEATER ? orange : sea);
      box(c, u + 1, 6 + mod(frame + i, 4), 2, 1, kind == B_HEATER ? sun : cyan);
    }
    break;
  case B_MAGNET:
    stamp(c, 2, 2,
          "wppi    wppi\npiss    piss\n!!!!    bccc\nrrro    bccs\nrrro    "
          "bccs\nrrro    bccs\nrrro    bccs\n:rrro  bccb:\n srrrbbccb:\n  "
          "srrbbcb:\n   ::::::");
    if (frame >= 0)
      star(c, 7, 3 + wave, 1, flash);
    floor_plate(c, light);
    break;
  case B_EMITTER:
    stamp(
        c, 1, 3,
        " piissi\n .:::::i  ps\n .gogog:sibs\npigogogiiibcc*\npigogogiiibcc*\n "
        ".gogog:sibs\n .:::::i  ps\n piissi");
    break;
  }
}

void machine_art(Canvas *c, int kind, int x, int y, int size, int dir,
                 int level, double seconds, bool running, Id cargo) {
  if (!c || !c->pixels || size <= 0 || kind < 0 || kind >= B_COUNT)
    return;
  if (x >= c->clip.x + c->clip.w || y >= c->clip.y + c->clip.h ||
      x + size <= c->clip.x || y + size <= c->clip.y)
    return;
  double t = running ? fmod(seconds, 3600.) : 0.;
  int frame = running ? (int)(t * 15) : -1;
  Color tile[256] = {0};
  Canvas local = {tile, 16, 16, {0, 0, 16, 16}};
  machine(&local, kind, frame, t * 5, running ? cyan : rust, cargo);
  int turn = 0;
  switch (kind) {
  case B_BELT:
  case B_LIFT:
  case B_PIPE:
  case B_OUTLET:
  case B_SPLITTER:
  case B_SORTER:
  case B_EMITTER:
  case B_ARM:
    turn = dir & 3;
    break;
  default:
    break;
  }
  // Fit upgrade rivets on the lowest uninterrupted strip of metal.
  if (level > 0) {
    int n = bound(level, 1, 3);
    for (int row = 14; row > 0; row--) {
      int i = 0;
      while (i < 2 * n && tile[row * 16 + 3 + i])
        ++i;
      if (i < 2 * n)
        continue;
      for (int k = 0; k < n; k++)
        px(&local, 3 + k * 2, row, sun);
      break;
    }
  }
  transfer(c, x, y, size, &local, turn);
  if (running) {
    Color glow_color = kind == B_LAMP ? mint
                       : kind == B_KILN || kind == B_SMELTER ||
                               kind == B_BLAST_ROOM || kind == B_KILN_ROOM
                           ? orange
                       : kind == B_FUSION || kind == B_WARP ? violet
                                                            : cyan;
    glow(c, x + size / 2, y + size / 2, size / 2, glow_color,
         (kind == B_LAMP ? 85 : 25) + (int)(sin(t * 4) * 13));
  }
}

// A swatch represents the inventory form of a material, independent of
// how its cells settle in the simulation.
static void mineral(Canvas *c, Color tint) {
  stencil(c, 1, 3,
          "     44444\n"
          "   44544333\n"
          "  4433333322\n"
          " 43333233222\n"
          " 433223322222\n"
          " 332223222211\n"
          "32222221221111\n"
          "22221111111111\n"
          " 211111111111",
          tint, 1);
}
static void prism(Canvas *c, int x, int y, Color tint) {
  stencil(c, x, y,
          "   5\n"
          "  453\n"
          " 44532\n"
          "5445322\n"
          "5434322\n"
          "4334322\n"
          "4333322\n"
          " 32221\n"
          "  321\n"
          "   1",
          tint, 1);
}
static void granules(Canvas *c, int id, Color tint, int size) {
  for (int j = 0; j < 5; j++)
    for (int i = -j; i <= j; i += size) {
      unsigned h = hash2(i, j, id);
      int x = 7 + i + ((h & 1) ? 1 : 0);
      int y = 6 + j * 3 / 2 + (int)(h % 3) - 1;
      Color k = mix(tint, h & 8 ? ink : bone, (h >> 8) % 104);
      disk(c, x, y, size - 1, k);
      if (size > 1)
        px(c, x, y - 1, mix(k, bone, 87));
    }
}
static void material_icon(Canvas *c, int id, Color tint) {
  int base = mat[id].base;
  if (id == M_CELL || id == M_DIODE || id == M_THERMAL || id == M_WIRE) {
    box(c, 1, 7, 14, 2, steel);
    box(c, 1, 7, 14, 1, pearl);
    stencil(c, 4, 5,
            "44444444\n43333332\n33333332\n33333332\n22222222\n11111111", tint,
            1);
    if (id == M_DIODE)
      stamp(c, 6, 5, ".   .\n..  .\n... .\n... .\n..  .\n.   .");
    if (id == M_CELL)
      stamp(c, 5, 6, " .\n... ..\n .");
    if (id == M_WIRE)
      for (int j = 0; j < 3; j++)
        line(c, 6 + 2 * j, 5, 4 + 2 * j, 10, rust);
    if (id == M_THERMAL)
      drum(c, 8, 7, 3, red);
  } else if (id == M_HEATER || id == M_COOLER || id == M_PUMP || id == M_LAMP ||
             id == M_SOLAR) {
    int kind = id == M_HEATER   ? B_HEATER
               : id == M_COOLER ? B_CHILLER
               : id == M_PUMP   ? B_PUMP
               : id == M_LAMP   ? B_LAMP
                                : B_SOLAR;
    machine(c, kind, 2, 0, cyan, 0);
  } else if (id == M_FRAME || id == M_PLATING || id == M_MIRROR ||
             id == M_SIEVE || id == M_VENT || id == M_MEMBRANE ||
             id == M_SPONGE || id == M_FULL_SPONGE) {
    stencil(c, 2, 2,
            " 5444444444\n543333333332\n433333333332\n433333333332\n43333333333"
            "2\n433333333332\n433333333332\n433333333332\n433333333332\n4333333"
            "33332\n333333333332\n 2222222222",
            tint, 1);
    if (id == M_MIRROR) {
      line(c, 3, 9, 9, 3, ice);
      line(c, 4, 10, 10, 4, ice);
      line(c, 6, 11, 11, 6, ice);
    } else if (id == M_FRAME || id == M_PLATING) {
      box(c, 5, 5, 6, 6, blue);
      for (int j = 0; j < 4; j++)
        px(c, 3 + (j % 2) * 9, 3 + (j / 2) * 9, ice);
    } else if (id == M_VENT) {
      for (int j = 4; j < 12; j += 2)
        box(c, 4, j, 8, 1, navy);
    } else {
      for (int j = 4; j < 12; j += 3)
        for (int i = 4; i < 12; i += 3)
          box(c, i + (j & 1), j, 2, 2, mix(tint, navy, 180));
    }
  } else if (id == M_WOOD || id == M_BARK || id == M_RESIN_WOOD) {
    stencil(c, 1, 2,
            "       433333\n"
            "     443232332\n"
            "   44333222332\n"
            " 4432332233222\n"
            " 3322333322221\n"
            "4444323222211\n"
            "43334222211\n"
            "432342211\n"
            "4333421\n"
            " 3333",
            tint, 1);
    drum(c, 4, 10, 4, 0xd9965d);
    ring(c, 4, 10, 2, rust);
    px(c, 4, 10, rust);
  } else if (id == M_GRASS || id == M_SOIL) {
    mineral(c, mat[M_SOIL].color);
    if (id == M_GRASS)
      stamp(c, 2, 2,
            "   m     m\n m bc   m\n  bmbbmc\n "
            "mmcmcmmcbbm\nbbmmcbbbctt\ntbbtbtt  t\n t");
  } else if (id == M_QUARTZ || id == M_PRISM || id == M_SHARD ||
             id == M_OBSIDIAN || (id >= M_DIAMOND && id <= M_OPAL) ||
             id == M_ICE || id == M_GLASS || id == M_ECHO || id == M_SUNSTONE) {
    prism(c, 7, 3, mix(tint, steel, 45));
    prism(c, 2, 2, tint);
    star(c, 6, 5, 1, flash);
  } else if (id == M_FIREBRICK) {
    // Mortise and pale heat-resistant face distinguish this lining from
    // the plain red brick used in the starter kiln.
    stencil(c, 1, 2,
            "     555555555\n"
            "    5544444443\n"
            "   54411114433\n"
            "  544122214333\n"
            " 5444444443322\n"
            "55555555532211\n"
            "4444444442211\n"
            "333333333211\n"
            "22222222211\n"
            "111111111",
            mix(tint, 0xffefcc, 115), 1);
  } else if (id == M_BRICK || id == M_CERAMIC ||
             (base && base == id)) {
    stencil(c, 1, 4,
            "    4444444444\n"
            "   44554444443\n"
            "  44554444433\n"
            " 44554444433\n"
            "555444444332\n"
            "33333333322\n"
            "3332333322\n"
            "222222221\n"
            "11111111",
            tint, 1);
  } else if (has(id, VEIN)) {
    mineral(c, 0x63627a);
    stencil(c, 2, 4,
            "       43\n"
            "   44 322\n"
            "   432   43\n"
            "  432   332\n"
            " 44   44 2\n"
            "32    32\n"
            "       2",
            tint, 1);
  } else if (has(id, PLANT) || id == M_PETAL || id == M_LEAF || id == M_PINE ||
             id == M_VINE || id == M_MOSS || id == M_KELP) {
    stencil(c, 2, 2,
            "        444\n       4333\n  43  43222\n  432 3322\n   33222\n     "
            "2 4444\n 444 23332\n  433222\n   322\n    2\n   2",
            tint, 1);
  } else if (mat[id].state == LIQUID) {
    stencil(c, 3, 1,
            "    4\n"
            "    3\n"
            "   433\n"
            "   432\n"
            "  43332\n"
            " 4433322\n"
            " 5433322\n"
            "453333322\n"
            "453333322\n"
            "433333222\n"
            " 3322221\n"
            "  22211\n"
            "   111",
            tint, 1);
    px(c, 5, 8, flash);
  } else if (mat[id].state == ENERGY) {
    stencil(c, 2, 1,
            "     3\n     43\n    433\n    433\n   4333  4\n 4 33432 43\n "
            "4344433233\n 3334553332\n43345554332\n33455554332\n 345554332\n  "
            "3444332\n   33322",
            tint, 1);
  } else if (mat[id].state == GAS) {
    for (int i = 0; i < 3; i++) {
      int u = 4 + i * 4, v = 10 - i * 2;
      disk(c, u, v, 3, mix(tint, navy, 80));
      disk(c, u, v - 1, 2, tint);
      px(c, u - 1, v - 2, mix(tint, bone, 100));
    }
    disk(c, 4, 4, 1, tint);
  } else if (mat[id].state == POWDER) {
    if (base && base - id >= 2) {
      granules(c, id, tint, 3);
      if (base - id == 2)
        star(c, 8, 5, 1, flash);
    } else {
      mineral(c, tint);
      granules(c, id, tint, 1);
      px(c, 1, 12, tint);
      px(c, 14, 12, tint);
    }
  } else
    mineral(c, tint);
}

static void part_icon(Canvas *c, int id, Color tint) {
  switch (id) {
  case P_BRICK_MOLD:
  case P_FRAME:
  case P_SHIELD:
  case P_COMPOSITE:
    stencil(c, 1, 3,
            "    5554444444\n   44       32\n  44       32\n 44       32\n44   "
            "    32\n5444444442\n333333333\n222222222",
            tint, 1);
    if (id != P_FRAME)
      box(c, 4, 5, 7, 3, id == P_BRICK_MOLD ? plum : steel);
    if (id == P_SHIELD || id == P_COMPOSITE)
      stamp(c, 4, 5, "isss:pi\n isspp\nssspp");
    if (id == P_SHIELD)
      drum(c, 7, 8, 3, mint);
    break;
  case P_WIRE:
  case P_CABLE:
  case P_FIBER:
    for (int i = 0; i < 3; i++) {
      int x = 6 + i * 2;
      ring(c, x, 8, 5, ink);
      ring(c, x, 7, 4, tint);
      ring(c, x, 8, 4, mix(tint, navy, 64));
      px(c, x - 1, 3, bone);
    }
    line(c, 5, 12, 1, 14, tint);
    px(c, 1, 14, ochre);
    break;
  case P_BRONZE_GEAR:
    for (int j = 0; j < 8; j++) {
      int x = 7 + (int)round(cos(.78539816 * j) * 5),
          y = 7 + (int)round(sin(.78539816 * j) * 5);
      box(c, x - 1, y - 1, 3, 3, orange);
      box(c, x - 1, y - 1, 3, 2, tint);
    }
    drum(c, 7, 7, 5, tint);
    disk(c, 7, 7, 2, ink);
    break;
  case P_TUBE:
  case P_PUMP:
  case P_VALVE:
  case P_LASER:
    box(c, 2, 7, 12, 5, steel);
    box(c, 2, 7, 12, 3, tint);
    box(c, 2, 7, 12, 1, bone);
    for (int k = 2; k < 14; k += 10)
      stamp(c, k, 6, "pi\nis\nis\ns:\ns:\n::\n..");
    if (id == P_VALVE)
      stamp(c, 4, 2, "!ooooo!\norrrrro\n  isi\n  is:\n  is:");
    if (id == P_PUMP || id == P_VALVE)
      drum(c, 7, 9, 4, tint);
    if (id == P_LASER) {
      box(c, 5, 6, 4, 7, blue);
      box(c, 8, 8, 7, 2, violet);
      px(c, 14, 8, flash);
    }
    break;
  case P_PLATE:
  case P_RUBBER:
  case P_SAIL:
    stencil(c, 1, 2,
            "      54\n    554444\n  5544444433\n "
            "544444333333\n43333333333332\n23333333333322\n  2233333322\n    "
            "223322\n      22",
            tint, 1);
    if (id == P_SAIL)
      stamp(c, 1, 5,
            "  wp      wp\n   p      p\n    p    p\n     p  p\n      pp\n      "
            "si\n      si\n      go");
    break;
  case P_GLASS:
  case P_PLASMA:
  case P_COOLANT:
  case P_ANTIMATTER:
  case P_CONDENSATE:
    stencil(c, 3, 1,
            "  iiii\n   ss\n   pi\n  piis\n pi  is\npi  "
            "33is\np543333s\np543332s\np533332s\ni333322s\ni322222s\n i2222s\n "
            " isss",
            tint, 1);
    if (id == P_COOLANT) {
      box(c, 3, 6, 2, 6, steel);
      box(c, 10, 6, 2, 6, steel);
      box(c, 4, 3, 7, 2, ice);
      box(c, 4, 12, 7, 2, steel);
    }
    if (id == P_ANTIMATTER)
      disk(c, 7, 9, 2, ink);
    break;
  case P_COIL:
  case P_SPOOL:
  case P_SUPERCONDUCTOR:
  case P_FILTER:
  case P_RADIATOR:
    stamp(c, 3, 2,
          "piiiiiiis\nss:::::::\n i     s\n i     s\n i     s\n i     s\n i    "
          " s\n i     s\n i     s\n:iiiiiii:\n.:::::::.");
    for (int i = 0; i < 4; i++) {
      int x = id == P_RADIATOR ? 2 : 4;
      box(c, x, 4 + i * 2, 15 - x * 2, 1, tint);
      px(c, 5, 4 + i * 2, bone);
    }
    break;
  case P_PISTON:
  case P_GUIDE:
    stencil(c, 3, 1,
            " wpppiii\n iss::ss\n   pi:\n   is:\n   is:\n 4444333\n 3333322\n "
            "3232322\n 3232322\n 3232322\n 2222222\n ppiiiis\n s::::::",
            tint, 1);
    break;
  case P_MOTOR:
  case P_BATTERY:
  case P_CAPACITOR:
  case P_RELAY:
    stencil(c, 2, 3,
            "  is    is\n  s:    s:\n pppiiiiiss\n iss::::::s\n i44333332s\n "
            "i43333322s\n i33333222s\n i33332222s\n s::::::::s\n .::::::::.",
            tint, 1);
    if (id == P_MOTOR)
      drum(c, 5, 8, 4, steel);
    if (id == P_RELAY) {
      line(c, 7, 8, 11, 3, pearl);
      drum(c, 11, 3, 2, red);
    }
    if (id == P_BATTERY)
      stamp(c, 6, 7, " .\n...\n .");
    if (id == P_CAPACITOR)
      stamp(c, 6, 7, "* *\nccc\n c\n c");
    break;
  case P_CIRCUIT:
  case P_BOARD:
  case P_CHIP:
  case P_PROCESSOR:
  case P_MATRIX:
    for (int j = 3; j < 14; j += 2) {
      box(c, 1, j, 14, 1, sun);
      box(c, j, 1, 1, 14, sun);
    }
    box(c, 3, 3, 10, 10, mix(tint, ink, 110));
    border(c, 3, 3, 10, 10, tint);
    stamp(c, 4, 4,
          ".gg .p .\n y  s  .\ng .::::.\n  .#ss.g\n .:#ss. \ng :... g\n  g   g "
          "\n.y  g. .");
    if (id == P_PROCESSOR)
      star(c, 8, 8, 3, tint);
    if (id == P_CHIP)
      box(c, 6, 6, 4, 4, violet);
    if (id == P_BOARD)
      stamp(c, 4, 5, "ii  iiss\n..  ....\n        \niiii  pi\n....  si");
    if (id == P_MATRIX)
      for (int j = 5; j <= 11; j += 3)
        box(c, 5, j, 6, 2, sun);
    break;
  case P_SENSOR:
  case P_LENS:
  case P_CORE:
  case P_FUSION:
  case P_CAVITY:
  case P_WAFER:
  case P_SINGULARITY:
    drum(c, 7, 7, 6, id == P_CORE ? ochre : steel);
    disk(c, 7, 7, 4, tint);
    if (id == P_SINGULARITY || id == P_CAVITY) {
      disk(c, 7, 7, 3, ink);
      ring(c, 7, 7, 4, violet);
    }
    if (id == P_SINGULARITY)
      line(c, 1, 10, 14, 4, sun);
    if (id == P_CORE || id == P_FUSION)
      star(c, 7, 7, 3, bone);
    if (id == P_SENSOR)
      disk(c, 7, 7, 2, ink);
    if (id == P_WAFER)
      for (int j = 4; j <= 10; j += 3) {
        line(c, j, 4, j, 10, ice);
        line(c, 4, j, 10, j, navy);
      }
    line(c, 4, 6, 6, 4, flash);
    break;
  case P_ROTOR:
  case P_TURBINE:
  case P_GYRO:
    rotor(c, 7, 7, 6, id == P_ROTOR ? 4 : 7, .41, tint);
    if (id == P_GYRO) {
      ring(c, 7, 7, 6, tint);
      line(c, 3, 12, 12, 3, sun);
    }
    break;
  case P_POLY:
    granules(c, id, tint, 3);
    break;
  case P_ARM:
    servo(c, 1.2);
    break;
  case P_ARRAY:
  case P_DRONE:
    stamp(c, 1, 3,
          "pppps    pppps\n ss        ss\n iss  pp  iss\n  sppiwwipp: \n    "
          "stcct: \n    s:tt::\n   i      i\n  i        i");
    if (id == P_ARRAY)
      ring(c, 8, 8, 6, cyan);
    break;
  case P_MAGNET:
    machine(c, B_MAGNET, 1, 0, cyan, 0);
    break;
  case P_LATTICE:
  case P_CUBE:
  case P_ANCHOR:
    stencil(c, 2, 1,
            "     54\n   554444\n "
            "5544444433\n543444433332\n433343333222\n433334322222\n433334322222"
            "\n433334322222\n433334322222\n 3333432222\n   334322\n     43",
            tint, 1);
    if (id == P_LATTICE)
      star(c, 7, 7, 2, flash);
    if (id == P_ANCHOR)
      ring(c, 7, 7, 6, ochre);
    break;
  case P_KEY:
    line(c, 3, 12, 10, 5, sun);
    line(c, 4, 13, 11, 6, ochre);
    stamp(c, 3, 11, " y  g\n yg g\n  ygg");
    drum(c, 10, 5, 4, sun);
    disk(c, 10, 5, 1, ink);
    break;
  case P_SIGNAL:
  case P_BEACON:
    if (id == P_BEACON)
      stamp(c, 3, 5,
            "i       i\nsi     is\n pi   ip\n  pp pp\n   ppp\n    i\n    i\n   "
            "isi\n  isiis\n ss:::ss");
    star(c, 7, id == P_SIGNAL ? 7 : 5, id == P_SIGNAL ? 5 : 3, sun);
    break;
  default:
    // Research notebooks carry their age on the spine.
    stencil(c, 3, 1,
            " 444444444\n54444444442\n31333333332\n31311111332\n31333333332\n31"
            "311113332\n31333333332\n31333333332\n31333333332\n31333333332\n222"
            "22222221\nippwwppppi\n22222222221",
            tint, 1);
    for (int i = 0; i <= id - P_KIT0; i++)
      px(c, 5 + i, 10, ink);
    break;
  }
}
void icon(Canvas *c, int id, int x, int y, int size) {
  if (!c || !c->pixels || id < 0 || id >= ITEM_COUNT || size <= 0)
    return;
  Color tile[256] = {0};
  Canvas local = {tile, 16, 16, {0, 0, 16, 16}};
  Color tint = tint_of((Id)id);
  if (id < MAT_COUNT)
    material_icon(&local, id, tint);
  else
    part_icon(&local, id, tint);
  if ((id < MAT_COUNT && has(id, LIT)) || id == P_SIGNAL || id == P_BEACON)
    glow(c, x + size / 2, y + size / 2, size / 2, tint, 77);
  transfer(c, x, y, size, &local, 0);
}
