#pragma once

#include <stdbool.h>

enum SoundEvent {
  SND_CLICK,
  SND_BUILD,
  SND_REMOVE,
  SND_CRAFT,
  SND_UNLOCK,
  SND_SCAN,
  SND_ALERT,
  SND_LAND,
  SND_BURST,
  SND_WARP,
  SND_WIN,
  SND_SPLASH,
  SND_HIT,
  SND_SAVE,
  SND_OTHER,
  SND_EVENT_COUNT
};

enum { THEME_COUNT = 5 };
typedef struct { int id, elapsed, duration; } Playing;
// Zero is the adaptive synthesizer. The optional WAV pack can be missing.
bool sound_has_themes(const char *assets);
bool sound_select(const char *assets, int id, int start_seconds);
Playing sound_playing(void);

bool sound_open(void);
void sound_close(void);
// All mix controls range from zero to one.
void sound_mix(float master, float music, float effects, float depth,
               float night, float factory, float jet, float digging,
               float water);
// Pan ranges from -1 (left) to +1 (right).
void sound_play(int event, float pan);
// Write a two-second deterministic preview WAV without opening an audio device.
int sound_preview(const char *path);
