# Five original scores

In **Settings → Soundtrack**, play a song from the beginning or jump to its highlight. The selection applies to the menu and the game. A recording plays through its ending before it repeats. Select **Adaptive score** to return to the original live music, which responds to depth, daylight and the factory. The Music slider is independent of sound effects.

![Soundtrack settings in the native game](../../docs/starfall/soundtrack.png)

| Track | Listen for | Highlight |
|---|---|---|
| A Roof on Nacre | Quiet piano and bowed strings near the landing site | 0:28 |
| Copper Twins | Two repeating synth phrases over a soft mechanical beat | 1:15 |
| Below the Blue Seam | Low flute, glass tones and distant drops | 1:18 |
| Rain Harp | Plucked strings and small, bright replies | 0:20 |
| Helios, First Light | Rising arpeggios and brass in orbit | 1:25 |

## Rebuild the recordings

Use [uv](https://docs.astral.sh/uv/) and FFmpeg. Run from the repository root.

```sh
make music
make check-music
make app
```

`render.py` contains the five scores and the cue times. `studio.py` synthesizes the instruments and room responses locally. The scripts use no external recordings, services or keys. The Python dependencies are pinned in the script header.

The default build folder is `build/score-options`. It contains individual AAC files, stereo 48 kHz FLAC masters, and `Sampler/Five themes.m4a` with 20 seconds per track. Run `make music SCORE_DIR="/path/to/score-options"` to reuse an existing set of masters. The game reads the five converted PCM files from `assets/music`. The recordings are optional and stay outside version control. An ordinary source build works with the adaptive score alone.

To audition an edit to a single piece, run `uv run --no-project tools/score_options/render.py 2 --out build/score-options`. After changing masters, run the same command with `--sampler-only` in place of `2`, then repeat the three Make commands above.

`make check-music` tests the game mixer offline and with SDL's dummy audio driver. It checks cue start times, ends, repeats, interruptions, muting, error handling and shutdown. The [short film](../walkthrough/README.md) uses the AAC sampler directly.
