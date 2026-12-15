#include "sound.h"

#include <SDL.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define SR 48000
#define STEP (SR * 2 / 5) // Half a beat at 75 BPM
#define COUNT(a) (sizeof(a) / sizeof(*(a)))
#define TAU 6.2831853071795864769

typedef struct {
  double master, music, effects, depth, night, factory, jet, digging, water;
} Mix;

typedef struct {
  double l, r;
} Stereo;
enum Part { BASS, STRINGS, AIR, KEYS, STARS, GEARS, CHIPS, DROPS, FX };

typedef struct {
  enum Part part;
  int age, duration, release;
  double attack, decay, level, pan;
  double phase, pitch, bend, harmonic;
  double noise, cutoff, filter;
} Note;

typedef struct {
  Note notes[64];
  int count;
  uint32_t seed;
} Group;

static SDL_AudioDeviceID device;
static bool owns_audio;
static Mix target;

// Optional recorded music replaces only the score bus. Loading, checking
// and freeing files all happen on the main thread, outside the device lock.
typedef struct {
  Sint16 *samples;
  int id, frames, cursor;
} Song;
enum { FADE = SR / 8 };
static struct {
  Song current, next;
  int gain;
  bool pending;
} music = {.gain = FADE};

static bool song_path(char *path, size_t size, const char *assets, int id) {
  if (!assets || id < 1 || id > THEME_COUNT) return false;
  int n = snprintf(path, size, "%s/music/%02d.wav", assets, id);
  return n > 0 && (size_t)n < size;
}

bool sound_has_themes(const char *assets) {
  char path[4096];
  for (int i = 1; i <= THEME_COUNT; i++) {
    if (!song_path(path, sizeof path, assets, i)) return false;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fclose(f);
  }
  return true;
}

bool sound_select(const char *assets, int id, int seconds) {
  if (seconds < 0 || seconds > 600 || (id == 0 && seconds)) return false;
  Song song = {.id = id};
  if (id) {
    char path[4096];
    if (!song_path(path, sizeof path, assets, id)) return false;
    SDL_AudioSpec spec;
    Uint8 *data = NULL;
    Uint32 bytes = 0;
    if (!SDL_LoadWAV(path, &spec, &data, &bytes)) return false;
    if (spec.freq != SR || spec.channels != 2 || spec.format != AUDIO_S16LSB ||
        bytes % 4 || bytes / 4 <= (unsigned)seconds * SR || bytes / 4 > 600 * SR) {
      SDL_FreeWAV(data);
      return false;
    }
    song.samples = (Sint16 *)data;
    song.frames = (int)(bytes / 4);
    song.cursor = seconds * SR;
  }
  if (device) SDL_LockAudioDevice(device);
  Song discard = music.next;
  music.next = song;
  music.pending = true;
  if (device) SDL_UnlockAudioDevice(device);
  SDL_FreeWAV((Uint8 *)discard.samples);
  return true;
}

Playing sound_playing(void) {
  if (device) SDL_LockAudioDevice(device);
  Song song = music.pending ? music.next : music.current;
  if (device) SDL_UnlockAudioDevice(device);
  return (Playing){song.id, song.cursor / SR, (song.frames + SR / 2) / SR};
}

static Stereo soundtrack(Stereo adaptive) {
  if (music.pending && !music.gain) {
    Song retired = music.current;
    music.current = music.next;
    music.next = retired;
    music.pending = false;
  }
  if (music.pending) --music.gain;
  else if (music.gain < FADE) ++music.gain;
  double gain = (double)music.gain / FADE;
  Song *s = &music.current;
  if (!s->samples) return (Stereo){adaptive.l * gain, adaptive.r * gain};
  // Each recording has its own ending. A small guard at both edges also
  // keeps repetition click-free if a master ends on a nonzero sample.
  int edge = s->cursor < s->frames / 2 ? s->cursor : s->frames - 1 - s->cursor;
  if (edge < SR / 50) gain *= (double)edge / (SR / 50);
  const Sint16 *pair = s->samples + 2 * s->cursor;
  if (++s->cursor >= s->frames) s->cursor = 0;
  // Match the adaptive mix at the five listening points (within 1 LU).
  gain *= .68 / 32768.;
  return (Stereo){(Sint16)SDL_SwapLE16((Uint16)pair[0]) * gain,
                  (Sint16)SDL_SwapLE16((Uint16)pair[1]) * gain};
}

static struct {
  Mix mix;
  Group score, effects;
  uint64_t frame, next_event[SND_EVENT_COUNT];
  double wind[2], thrust, jet_phase, drill, bubbles, rumble, current;
  int next_chip, next_drop;
  double delay[4][6200], damp[4];
  int cursor[4];
  Stereo dc;
} synth;

static double clamp(double x, double min, double max) {
  return x < min ? min : x > max ? max : x;
}

static double noise(Group *group) {
  uint32_t x = group->seed;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  group->seed = x;
  return x / 2147483648.0 - 1.;
}

static double variation(void) { return noise(&synth.effects); }

// Linear interpolation keeps the oscillator smooth between samples. Add a
// cycle to handle small negative phase offsets from the modulated strings.
#define TABLE 2048
static float sine[TABLE + 1];
static double wave(double radians) {
  double position = radians * (TABLE / TAU) + TABLE;
  unsigned index = (unsigned)position;
  double fraction = position - index;
  index &= TABLE - 1;
  return sine[index] + fraction * (sine[index + 1] - sine[index]);
}

static double lowpass(double *state, double input, double rate) {
  *state += (input - *state) * rate;
  // Reach digital silence instead of spending minutes on subnormal values.
  if (input == 0. && fabs(*state) < 1e-10)
    *state = 0.;
  return *state;
}

static double hz(int midi) { return 440. * exp2((midi - 69) / 12.); }

// Durations and offsets in seconds. Bend is the initial offset in Hz,
// decaying smoothly to the note pitch. Low-pass noise adds impact and air.
static void note(enum Part part, double delay, double pitch, double gain,
                 double pan, double attack, double duration, double harmonic,
                 double bend, double hiss) {
  Group *g = part >= CHIPS ? &synth.effects : &synth.score;
  if (g->count == COUNT(g->notes))
    return;
  bool pad = part <= AIR;
  g->notes[g->count++] = (Note){
      .part = part,
      .age = -(int)(delay * SR),
      .duration = (int)(duration * SR),
      .attack = 1. / (attack * SR),
      .release = (int)(SR * (pad ? 2.8 : .045)),
      .decay = exp(-(pad ? .38 : 5.) / (duration * SR)),
      .level = gain,
      .pan = pan,
      .pitch = TAU * pitch / SR,
      .bend = TAU * bend / SR,
      .harmonic = harmonic,
      .noise = hiss,
      .cutoff = clamp(pitch / 2800., .055, .39),
  };
}

static Stereo render(Group *g, const double levels[]) {
  Stereo out = {0};
  for (int i = 0; i < g->count;) {
    Note *n = &g->notes[i];
    int age = n->age++;
    if (age >= n->duration) {
      *n = g->notes[--g->count];
      continue;
    }
    i++;
    if (age < 0)
      continue;
    double amp = fmin(age * n->attack, 1.);
    int left = n->duration - age;
    if (left < n->release)
      amp *= (double)left / n->release;
    double phase = n->phase;
    if (n->part <= AIR) {
      double swell = wave(age * .000025 + n->pitch * 672 + n->pan * 3.);
      amp *= .86 + .22 * swell;
      phase += .65 * swell;
    }
    double s = wave(phase) + n->harmonic * wave(2 * phase);
    n->phase += n->pitch + n->bend;
    if (n->phase >= TAU)
      n->phase -= TAU;
    n->bend *= .99962;
    if (n->noise)
      s += n->noise * lowpass(&n->filter, noise(g), n->cutoff);
    double sample = s * amp * n->level * levels[n->part];
    n->level *= n->decay;
    out.l += sample * (1. - n->pan);
    out.r += sample * (1. + n->pan);
  }
  return out;
}

// Two bars per chord. Keep common tones between chords and let the previous
// voicing ring through the next attack. The bass is always centred.
static const int chords[][5] = {
    {38, 50, 57, 64, 66}, {35, 50, 57, 62, 66}, {31, 50, 57, 59, 66},
    {33, 52, 57, 62, 64}, {42, 49, 57, 61, 64}, {31, 50, 54, 59, 62},
    {38, 50, 57, 61, 64}, {33, 52, 54, 59, 64}, {35, 50, 54, 61, 64},
    {33, 52, 57, 59, 64}, {31, 50, 57, 59, 66}, {38, 50, 54, 62, 69},
    {40, 50, 55, 59, 66}, {35, 50, 57, 62, 66}, {31, 50, 57, 59, 62},
    {33, 52, 54, 59, 64}};

static void sequence(uint64_t tick) {
  unsigned step = tick % 16;
  uint64_t bar = tick / 16;
  const int *c = chords[bar % COUNT(chords)];
  if (!step) {
    note(BASS, 0, hz(c[0]), .085, 0, 1.55, 9.2, .4, 0, 0);
    for (int j = 1; j <= 4; j++) {
      double pan = (j % 2 ? -.46 : .46);
      double f = hz(c[j]), gain = j < 3 ? .039 : .029;
      enum Part part = j < 3 ? STRINGS : AIR;
      note(part, 0, f, gain, pan, .68 + j * .19, 9.2, .25, 0, 0);
      note(part, .12, f * (1. + .0027 * noise(&synth.score)), gain * .79, -pan,
           1.7, 9.1, .09, 0, 0);
    }
  }
  // Seven phrases drift across the sixteen chords. Each pair is a time
  // and a chord tone. A resting phrase leaves room for the environment.
  static const int melody[][6] = {{1, 2, 4, 4, 7, 3},  {5, 2, 11, 1, -1, 0},
                                  {3, 3, 6, 2, 12, 1}, {-1, 0, -1, 0, -1, 0},
                                  {2, 1, 7, 3, 9, 4},  {3, 3, 12, 2, -1, 0},
                                  {1, 2, 4, 1, -1, 0}};
  const int *phrase = melody[bar % COUNT(melody)];
  for (int i = 0; i < 6; i += 2) {
    if ((int)step != phrase[i])
      continue;
    double pan = .28 * noise(&synth.score), f = hz(c[phrase[i + 1]]);
    note(KEYS, 0, f * 2, .071 - i * .004, pan, .011, 3.7, .19, 0, 0);
    note(KEYS, .002, f * 4.014, .024, pan, .004, .62, .16, 0, .15);
    note(KEYS, .02, f, .055, -pan * .4, .038, 3.1, .16, 0, 0);
    note(KEYS, .57, f * 2.001, .029, -pan, .09, 3.2, .08, 0, 0);
    note(STARS, .79, f * 3, .024, -pan, .29, 4.1, .08, 0, 0);
  }
  if (step == 0 || step == 7 || step == 10 || (step == 13 && bar % 2))
    note(GEARS, 0, hz(c[0]), step ? .044 : .075, 0, .005, .52, .41, 47, 1.3);
  if (step == 4 || step == 12 || (step == 9 && bar % 3)) {
    note(GEARS, 0, hz(c[step == 9 ? 3 : 1]), .034, .25, .003, .43, .32, 0, .8);
    note(GEARS, .026, 406, .012, -.42, .002, .17, .4, -55, 2.8);
  }
}

// Four unequal delays mix their echoes through an energy-preserving reflection.
// Feedback is low-passed so only the soft lower notes linger.
static Stereo space(Stereo in) {
  static const int length[4] = {2357, 3251, 4787, 6047};
  double *d = synth.damp, sum = 0;
  for (int i = 0; i < 4; i++)
    sum += lowpass(&d[i], synth.delay[i][synth.cursor[i]], .24);
  for (int i = 0; i < 4; i++) {
    double send = i % 2 ? in.r : in.l;
    synth.delay[i][synth.cursor[i]] =
        (i < 2 ? send : -send) + .765 * (d[i] - sum * .5);
    if (++synth.cursor[i] == length[i])
      synth.cursor[i] = 0;
  }
  return (Stereo){in.l + .23 * (d[1] - d[2]), in.r + .23 * (d[0] - d[3])};
}

static void play(int event, float pan) {
  if (event < 0 || event >= SND_EVENT_COUNT ||
      synth.frame < synth.next_event[event])
    return;
  // A drag can build many cells in a frame. Sound the group once.
  synth.next_event[event] = synth.frame + SR / 14;
  double p = clamp(pan, -1, 1), v = 1. + .062 * variation();
  switch (event) {
  case SND_CLICK:
    note(FX, 0, 531 * v, .09, p, .0015, .083, .18, 86, 1.1);
    break;
  case SND_BUILD:
    note(FX, 0, 118 * v, .184, p, .002, .27, .28, 87, 1.3);
    note(FX, .037, 440 * v, .081, p, .0014, .18, .31, 0, 2.1);
    note(FX, .047, 673 * v, .034, p, .002, .25, .14, 0, 0);
    break;
  case SND_REMOVE:
    note(FX, 0, 326 * v, .082, p, .002, .14, .24, 0, 2.7);
    note(FX, .054, 83 * v, .145, p, .004, .29, .47, 81, 1.9);
    break;
  case SND_CRAFT:
    note(FX, 0, 147, .129, p, .002, .19, .58, 24, 1.7);
    note(FX, .058, 330, .112, p, .003, .38, .28, 0, .36);
    note(FX, .119, 440, .082, p, .006, .51, .18, 0, 0);
    break;
  case SND_UNLOCK:
  case SND_WIN: {
    static const int notes[] = {62, 69, 76, 78, 73, 81};
    int count = event == SND_WIN ? 6 : 3;
    note(FX, 0, 146.83, .112, p, .06, count * .52, .32, 0, 0);
    for (int i = 0; i < count; i++) {
      double t = i * (count == 6 ? .26 : .13), f = hz(notes[i]);
      note(FX, t, f, .116, p, .016, 1.67, .18, 0, 0);
      note(FX, t + .088, f * 1.002, .069, p * .5 + .26 * (i % 2 ? 1 : -1), .056,
           1.89, .13, 0, 0);
    }
    break;
  }
  case SND_SCAN:
    note(FX, 0, 440, .092, p, .033, .6, .12, -212, .3);
    note(FX, .152, 659, .065, p, .039, .7, .08, -81, 0);
    break;
  case SND_ALERT:
    note(FX, 0, 392, .137, p, .006, .37, .32, 0, .4);
    note(FX, .16, 294, .154, p, .006, .51, .31, 0, .4);
    break;
  case SND_LAND:
  case SND_HIT:
  case SND_BURST: {
    bool blast = event == SND_BURST;
    note(FX, 0, blast ? 53 : 83 * v, blast ? .26 : .19, p, .003,
         blast ? 1.03 : .37, .51, 81, 2.1);
    note(FX, .011, event == SND_HIT ? 249 : 137, .095, p, .002,
         blast ? .76 : .26, .23, 67, 4.3);
    break;
  }
  case SND_WARP:
    note(FX, 0, 73.42, .157, p, .016, 1.57, .45, 162, 2.2);
    note(FX, .042, 293.66, .111, p, .15, 1.97, .17, -234, 0);
    note(FX, .16, 440, .102, p, .18, 1.91, .11, -185, 0);
    break;
  case SND_SPLASH:
    note(FX, 0, 287 * v, .056, p, .011, .38, .1, -171, 6.1);
    note(FX, .095, 492 * v, .047, p, .017, .38, .1, -151, 3.2);
    break;
  case SND_SAVE:
    note(FX, 0, 440, .098, p, .004, .31, .18, 0, .2);
    note(FX, .071, 587.33, .083, p, .006, .45, .15, 0, 0);
    break;
  default:
    note(FX, 0, 330, .102, p, .008, .4, .21, 0, 0);
    break;
  }
}

// Smooth control changes at the sample rate, independent of the game's FPS.
static Mix *update_mix(void) {
  Mix *m = &synth.mix;
  lowpass(&m->master, target.master, .002);
  lowpass(&m->music, target.music, .002);
  lowpass(&m->effects, target.effects, .002);
  lowpass(&m->depth, target.depth, .000027);
  lowpass(&m->night, target.night, .000027);
  lowpass(&m->factory, target.factory, .000049);
  lowpass(&m->jet, target.jet, .00068);
  lowpass(&m->digging, target.digging, .0013);
  lowpass(&m->water, target.water, .00031);
  return m;
}

static double activity(const Mix *m) {
  // Stagger chips and rising bubbles so held tools never play a short loop.
  if (m->digging > .01 && --synth.next_chip <= 0) {
    synth.next_chip = 3610 + (int)(1470 * variation());
    double f = 113 + 37 * variation();
    double gain = .038 + .016 * variation();
    note(CHIPS, 0, f, gain, .29 * variation(), .002, .123, .5, 57, 2.4);
  }
  if (m->water > .01 && --synth.next_drop <= 0) {
    synth.next_drop = 6740 + (int)(4550 * variation());
    double f = 320 + 175 * variation();
    double gain = .023 + .012 * variation();
    note(DROPS, 0, f, gain, .41 * variation(), .012, .17, .1, -.32 * f, .22);
  }
  synth.jet_phase += TAU * (44 + 17 * m->jet) / SR;
  if (synth.jet_phase >= TAU)
    synth.jet_phase -= TAU;
  double thrust = lowpass(&synth.thrust, variation(), .017);
  double rumble = lowpass(&synth.rumble, thrust, .009);
  double drill = lowpass(&synth.drill, variation(), .081);
  double water = lowpass(&synth.bubbles, variation(), .069);
  double current = lowpass(&synth.current, water, .018);
  return m->jet * (.12 * thrust + .44 * rumble + .022 * wave(synth.jet_phase)) +
         m->digging * (.047 * drill + .12 * thrust) +
         m->water * (.023 * water + .13 * current);
}

static float output(double sample, double *dc, double master) {
  double x = (sample - lowpass(dc, sample, .0024)) * master;
  // Linear through the normal range, with a soft ceiling for simultaneous cues.
  double excess = fabs(x) - .62;
  if (excess > 0)
    x = copysign(.62 + excess / (1. + 4. * excess), x);
  return (float)x;
}

static void callback(void *unused, Uint8 *bytes, int len) {
  (void)unused;
  float *out = (float *)bytes;
  for (int i = 0; i < len / (int)(2 * sizeof(float)); i++) {
    const Mix *m = update_mix();
    if (synth.frame % STEP == 0)
      sequence(synth.frame / STEP);
    double levels[] = {[BASS] = .95 + .35 * m->depth,
                       [STRINGS] = 1. + .24 * m->night,
                       [AIR] = 1. - .72 * m->depth,
                       [KEYS] = 1. - .46 * m->depth,
                       [STARS] = m->night,
                       [GEARS] = m->factory,
                       [CHIPS] = m->digging,
                       [DROPS] = m->water,
                       [FX] = 1.};
    Stereo score = space(render(&synth.score, levels));
    double wind = .09 + .09 * m->night + .18 * m->depth;
    score.l += wind * lowpass(&synth.wind[0], noise(&synth.score), .005);
    score.r += wind * lowpass(&synth.wind[1], noise(&synth.score), .005);
    score = soundtrack(score);
    double world = activity(m);
    Stereo fx = render(&synth.effects, levels);
    *out++ = output(score.l * m->music + (fx.l + world) * m->effects,
                    &synth.dc.l, m->master);
    *out++ = output(score.r * m->music + (fx.r + world) * m->effects,
                    &synth.dc.r, m->master);
    synth.frame++;
  }
}

static void reset_synth(void) {
  memset(&synth, 0, sizeof(synth));
  synth.score.seed = 0xcafef00dU;
  synth.effects.seed = 0x04ac1337U;
  for (int i = 0; i <= TABLE; i++)
    sine[i] = (float)sin(TAU * i / TABLE);
}

bool sound_open(void) {
  if (device)
    return true;
  if (!(SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO)) {
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0)
      return false;
    owns_audio = true;
  }
  SDL_AudioSpec want = {.freq = SR,
                        .format = AUDIO_F32SYS,
                        .channels = 2,
                        .samples = 512,
                        .callback = callback};
  device = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
  if (!device) {
    sound_close();
    return false;
  }
  reset_synth();
  SDL_PauseAudioDevice(device, 0);
  return true;
}

void sound_close(void) {
  if (device) {
    SDL_CloseAudioDevice(device);
    device = 0;
  }
  SDL_FreeWAV((Uint8 *)music.current.samples);
  SDL_FreeWAV((Uint8 *)music.next.samples);
  memset(&music, 0, sizeof music);
  music.gain = FADE;
  if (owns_audio) {
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    owns_audio = false;
  }
}

void sound_mix(float master, float volume, float effects, float depth,
               float night, float factory, float jet, float digging,
               float water) {
  Mix next = {clamp(master, 0, 1), clamp(volume, 0, 1),   clamp(effects, 0, 1),
              clamp(depth, 0, 1),  clamp(night, 0, 1),   clamp(factory, 0, 1),
              clamp(jet, 0, 1),    clamp(digging, 0, 1), clamp(water, 0, 1)};
  if (device)
    SDL_LockAudioDevice(device);
  target = next;
  // The callback only swaps buffers. Reclaim a finished track on the main
  // thread even if the player closed Settings before the fade ended.
  Song retired = {0};
  if (!music.pending && music.next.samples) {
    retired = music.next;
    music.next = (Song){0};
  }
  if (device)
    SDL_UnlockAudioDevice(device);
  if (retired.samples) SDL_FreeWAV((Uint8 *)retired.samples);
}

void sound_play(int event, float pan) {
  if (!device)
    return;
  SDL_LockAudioDevice(device);
  play(event, pan);
  SDL_UnlockAudioDevice(device);
}

static void put16(FILE *f, uint16_t v) {
  fputc(v & 255, f);
  fputc(v >> 8, f);
}
static void put32(FILE *f, uint32_t v) {
  put16(f, (uint16_t)v);
  put16(f, (uint16_t)(v >> 16));
}

int sound_preview(const char *path) {
  if (!path || device)
    return -1;
  FILE *f = fopen(path, "wb");
  if (!f)
    return -1;
  Mix previous = target;
  reset_synth();
  sound_mix(.8f, .76f, .8f, .55f, .3f, .4f, 0, 0, 0);
  const uint32_t frames = SR * 2;
  uint32_t data = frames * 8;
  fwrite("RIFF", 1, 4, f);
  put32(f, 36 + data);
  fwrite("WAVEfmt ", 1, 8, f);
  put32(f, 16);
  put16(f, 3);
  put16(f, 2);
  put32(f, SR);
  put32(f, SR * 8);
  put16(f, 8);
  put16(f, 32);
  fwrite("data", 1, 4, f);
  put32(f, data);
  float samples[480 * 2];
  float peak = 0;
  int event = 0, result = 0;
  while (synth.frame < frames) {
    if (event < SND_EVENT_COUNT && synth.frame >= event * (SR * 135u / 1000u)) {
      play(event, (event % 3 - 1) * .72f);
      event++;
    }
    uint32_t left = frames - (uint32_t)synth.frame;
    callback(NULL, (Uint8 *)samples, sizeof(samples));
    for (size_t i = 0; i < COUNT(samples); i++) {
      if (left <= SR / 20)
        samples[i] *= (float)(left - 1 - i / 2) / (SR / 20);
      if (!isfinite(samples[i]))
        result = -3;
      if (fabsf(samples[i]) > peak)
        peak = fabsf(samples[i]);
    }
    if (fwrite(samples, sizeof(samples), 1, f) != 1) {
      result = -1;
      break;
    }
  }
  target = previous;
  if (fclose(f))
    return -1;
  if (result)
    return result;
  return peak > 0 && peak < 1 ? 0 : -2;
}
