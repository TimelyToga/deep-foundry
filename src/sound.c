#include "sound.h"

#include <SDL.h>
#include <math.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SR 48000
#define TAU 6.2831853071795864769
#define VOICES 32
#define QSIZE 128
#define MASTER_MAX .65f

typedef struct {
  double phase, phase2, age, length;
  double f, f2, gain, pan;
  double noise;
  int event, waveform;
} Voice;

typedef struct {
  double master, music, effects, depth, night, factory;
  double jet, digging, water;
  double phase, slow_phase;
  double lp_l, lp_r;
  double lfo;
} Mix;

typedef struct {
  uint16_t event;
  float pan;
} Event;

static SDL_AudioDeviceID device;
static int owns_audio_subsystem;
static Voice voices[VOICES];
static Mix mix;
static Event pending[QSIZE];
static uint32_t qhead, qtail;
static uint32_t random_state = 0xcafef00dU;
static double now;
static double twopi = TAU;
static const double scale[] = {0, 2, 3, 5, 7, 9, 10};
static const double base_note[] = {55, 65.406, 73.416, 82.407, 98, 110, 123.47};

static double rng(void) {
  random_state ^= random_state << 13;
  random_state ^= random_state >> 17;
  random_state ^= random_state << 5;
  return (double)random_state / 4294967296.0;
}
static double clampd(double x, double a, double b) {
  return x < a ? a : x > b ? b : x;
}
static double midi(double n) { return 440.0 * exp2((n - 69.0) / 12.0); }
static double softclip(double x) { return x / (1.0 + 0.35 * fabs(x)); }
static void play(int event, float pan) {
  if (event < 0 || event >= SND_EVENT_COUNT)
    return;
  int slot = -1;
  double oldest = -1;
  for (int i = 0; i < VOICES; i++) {
    if (voices[i].age >= voices[i].length) {
      slot = i;
      break;
    }
    if (voices[i].age > oldest) {
      oldest = voices[i].age;
      slot = i;
    }
  }
  Voice *v = &voices[slot];
  memset(v, 0, sizeof(*v));
  v->event = event;
  v->pan = clampd(pan, -1, 1);
  v->waveform = event;
  double a = 0, b = 0, g = .10, length = .35;
  switch (event) {
  case SND_CLICK:
    a = 1300 + rng() * 160;
    b = a * 1.51;
    g = .08;
    length = .052;
    break;
  case SND_BUILD:
    a = 220;
    b = 330;
    g = .14;
    length = .31;
    break;
  case SND_REMOVE:
    a = 260;
    b = 105;
    g = .10;
    length = .29;
    break;
  case SND_CRAFT:
    a = 392;
    b = 587.33;
    g = .10;
    length = .23;
    break;
  case SND_UNLOCK:
    a = 523.25;
    b = 783.99;
    g = .20;
    length = .9;
    break;
  case SND_SCAN:
    a = 245;
    b = 933;
    g = .12;
    length = .8;
    break;
  case SND_ALERT:
    a = 440;
    b = 587;
    g = .16;
    length = .46;
    break;
  case SND_LAND:
    a = 98;
    b = 73.4;
    g = .18;
    length = .38;
    break;
  case SND_BURST:
    a = 64;
    b = 148;
    g = .27;
    length = .72;
    break;
  case SND_WARP:
    a = 110;
    b = 440;
    g = .17;
    length = 1.25;
    break;
  case SND_WIN:
    a = 392;
    b = 587.33;
    g = .22;
    length = 2.2;
    break;
  case SND_SPLASH:
    a = 280;
    b = 1600;
    g = .12;
    length = .36;
    break;
  case SND_HIT:
    a = 180;
    b = 78;
    g = .20;
    length = .44;
    break;
  case SND_SAVE:
    a = 660;
    b = 990;
    g = .09;
    length = .22;
    break;
  default:
    a = 330;
    b = 495;
    g = .1;
    length = .3;
    break;
  }
  v->f = a;
  v->f2 = b;
  v->gain = g;
  v->length = length;
  v->noise = rng();
}
static void callback(void *unused, Uint8 *bytes, int len) {
  (void)unused;
  float *out = (float *)bytes;
  size_t frames = (size_t)len / (sizeof(float) * 2);
  uint32_t h = qhead;
  while (h != qtail) {
    Event e = pending[h % QSIZE];
    play(e.event, e.pan);
    h++;
  }
  qhead = h;
  for (size_t i = 0; i < frames; i++) {
    double l = 0, r = 0, t = now;
    now += 1.0 / SR;
    Mix *m = &mix;
    double bar = fmod(t, 24.0), beat = fmod(t, 2.0);
    int chord = (int)(bar / 6.) % 4;
    double root = base_note[(int)floor(m->depth * 5. + .5)];
    double chord_offset = scale[chord] + 12 * floor(m->depth * 2.9);
    double bass = midi(root - 24 + chord_offset);
    // Warm, slow chord tones with a soft fourth harmonic and a long swell.
    for (int n = 0; n < 3; n++) {
      int degree = chord == 1 && n == 2 ? 3 : n * 2;
      double f = midi(root + chord_offset + scale[degree]);
      double swell = .52 + .48 * sin(twopi * (.075 + t * .00005) * t + n * 1.6);
      double value = (sin(twopi * m->slow_phase * f * (1 + .0012 * n)) +
                      .15 * sin(twopi * m->slow_phase * f * 2)) *
                     .012 * swell * m->music;
      l += value * (n == 1 ? .67 : 1.);
      r += value * (n == 1 ? 1. : .71);
    }
    // Quiet, pulsing bass gives a sense of scale without masking world effects.
    double phase = fmod(t * bass, 1.0);
    double bassenv = .44 + .56 * (.5 - .5 * cos(TAU * beat / 2.));
    double pulse = sin(TAU * phase) + .16 * sin(TAU * 2 * phase);
    l += pulse * bassenv * (.013 + .012 * m->factory) * m->music;
    r += pulse * bassenv * (.013 + .012 * m->factory) * m->music;
    // A very low wind bed becomes deeper as the robot descends.
    double windnoise = rng() * 2 - 1;
    double cutoff = .0004 + .0010 * m->depth;
    m->lp_l += cutoff * (windnoise - m->lp_l);
    m->lp_r += cutoff * ((rng() * 2 - 1) - m->lp_r);
    l += m->lp_l * .15 * m->music * (.11 + .22 * m->night + .18 * m->depth);
    r += m->lp_r * .15 * m->music * (.11 + .22 * m->night + .18 * m->depth);
    // The factory adds a restrained mechanical rhythm, not a metronome.
    double gear_phase = fmod(t * 1.35, 1.0), gear_env = exp(-gear_phase * 13.0);
    double gear = sin(TAU * t * gear_phase * 42) * gear_env * .013 *
                  m->factory * m->music;
    l += gear * .85;
    r += gear;
    // Continuous world sounds fade smoothly with player activity.
    double jet = m->jet * (sin(TAU * t * 37) + .55 * sin(TAU * t * 53)) * .010;
    double scrape =
        m->digging * (sin(TAU * t * 190) + .32 * (rng() * 2 - 1)) * .008;
    double water =
        m->water * (sin(TAU * t * 187) + .45 * sin(TAU * t * 211)) * .006;
    l += jet + scrape + water;
    r += jet - scrape * .8 + water * .86;
    for (int j = 0; j < VOICES; j++) {
      Voice *v = &voices[j];
      if (v->age >= v->length)
        continue;
      double age = v->age, remain = v->length - age, u = age / v->length;
      v->age += 1. / SR;
      double env;
      if (v->event == SND_SCAN || v->event == SND_WARP || v->event == SND_WIN ||
          v->event == SND_UNLOCK)
        env =
            (1 - exp(-age * 24)) * exp(-age * (v->event == SND_WIN ? .9 : 2.5));
      else
        env = exp(-age * (3.5 + 7 * u)) * clampd(remain * 26, 0, 1);
      if (v->event == SND_BURST || v->event == SND_HIT ||
          v->event == SND_SPLASH)
        env *= .34 + .66 * exp(-age * (v->event == SND_SPLASH ? 18 : 9));
      double f = v->f, f2 = v->f2;
      if (v->event == SND_SCAN) {
        f *= 1 + 2.3 * u;
        f2 *= 1 + .7 * u;
      }
      if (v->event == SND_WARP) {
        f *= .55 + 5 * u;
        f2 *= 2.5 - 1.9 * u;
      }
      if (v->event == SND_WIN) {
        int section = (int)(age / .30);
        double notes[] = {0, 4, 7, 12, 16, 19};
        f = v->f * exp2(notes[section % 6] / 12.);
        f2 = f * 1.5;
      }
      double s = (sin(TAU * v->phase) + .24 * sin(TAU * v->phase2));
      v->phase += f / SR;
      v->phase2 += f2 / SR;
      double noisew =
          (rng() * 2 - 1) * exp(-age * (v->event == SND_SPLASH ? 8 : 24));
      if (v->event == SND_BURST || v->event == SND_HIT ||
          v->event == SND_SPLASH || v->event == SND_ALERT)
        s = s * .45 + noisew * .7;
      if (v->event == SND_BUILD)
        s *= u;
      double sample = s * env * v->gain * m->effects;
      double pan = clampd(v->pan, -1, 1);
      l += sample * sqrt((1 - pan) * .5);
      r += sample * sqrt((1 + pan) * .5);
    }
    double master = clampd(m->master, 0, 1) * MASTER_MAX;
    out[i * 2] = (float)softclip((l)*master);
    out[i * 2 + 1] = (float)softclip((r)*master);
  }
  mix.slow_phase += frames / (double)SR;
}

bool sound_open(void) {
  if (device)
    return true;
  SDL_AudioSpec want = {0}, have = {0};
  want.freq = SR;
  want.format = AUDIO_F32SYS;
  want.channels = 2;
  want.samples = 512;
  want.callback = callback;
  if (!(SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO)) {
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0)
      return false;
    owns_audio_subsystem = 1;
  }
  device = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
  if (!device && owns_audio_subsystem) {
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    owns_audio_subsystem = 0;
  }
  if (!device)
    return false;
  SDL_PauseAudioDevice(device, 0);
  return true;
}
void sound_close(void) {
  if (device) {
    SDL_CloseAudioDevice(device);
    device = 0;
  }
  if (owns_audio_subsystem) {
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    owns_audio_subsystem = 0;
  }
}
void sound_mix(float master, float music, float effects, float depth,
               float night, float factory, float jet, float digging,
               float water) {
  Mix n = {.master = clampd(master, 0, 1),
           .music = clampd(music, 0, 1),
           .effects = clampd(effects, 0, 1),
           .depth = clampd(depth, 0, 1),
           .night = clampd(night, 0, 1),
           .factory = clampd(factory, 0, 1),
           .jet = clampd(jet, 0, 1),
           .digging = clampd(digging, 0, 1),
           .water = clampd(water, 0, 1)};
  if (device)
    SDL_LockAudioDevice(device);
  mix = n;
  if (device)
    SDL_UnlockAudioDevice(device);
}
void sound_play(int event, float pan) {
  if (device) {
    SDL_LockAudioDevice(device);
    play(event, pan);
    SDL_UnlockAudioDevice(device);
    return;
  }
  Event e = {(uint16_t)event, (float)clampd(pan, -1, 1)};
  if (qtail - qhead < QSIZE) {
    pending[qtail % QSIZE] = e;
    qtail++;
  }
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
  memset(&mix, 0, sizeof(mix));
  memset(voices, 0, sizeof(voices));
  now = 0;
  random_state = 0xcafef00dU;
  twopi = TAU;
  mix.master = .8;
  mix.music = .76;
  mix.effects = .8;
  mix.depth = .55;
  mix.night = .3;
  mix.factory = .4;
  FILE *f = fopen(path, "wb");
  if (!f)
    return -1;
  const uint32_t frames = SR * 2;
  uint32_t data = frames * 4;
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
  float samples[2048 * 2];
  uint32_t left = frames;
  float peak = 0;
  int event = 0;
  while (left) {
    uint32_t batch = left > 2048 ? 2048 : left;
    while (event < SND_EVENT_COUNT && now >= event * .135) {
      play(event, (event % 3 - 1) * .72f);
      event++;
    }
    callback(NULL, (Uint8 *)samples, (int)(batch * 8));
    for (uint32_t i = 0; i < batch * 2; i++) {
      float x = samples[i];
      if (!isfinite(x)) {
        fclose(f);
        return -3;
      }
      if (fabsf(x) > peak)
        peak = fabsf(x);
      fwrite(&x, 4, 1, f);
    }
    left -= batch;
  }
  fclose(f);
  return peak > 0 && peak < 1 ? 0 : -2;
}
