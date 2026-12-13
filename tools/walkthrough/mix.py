"""Mix the two stereo stems from score.c with the recorded voice takes."""
from pathlib import Path
import sys
import numpy as np
import soundfile as sf
import pyloudnorm as loud
from scipy.signal import resample_poly

rate = 48000
stem = sys.argv[1]
work = Path('work')
meter = loud.Meter(rate)
def load_stem(name):
    return np.fromfile(work / f'{stem}-{name}.f32', '<f4').reshape(-1, 2)
def db(level):
    return 10.0 ** (level / 20)
def save(name, samples):
    sf.write(work / f'{stem}-{name}.wav', samples, rate, subtype='PCM_24')

music = load_stem('music')
sfx = load_stem('world')
n = len(music)
assert n == len(sfx)
voice = np.zeros(n, 'f4')
duck = np.ones(n, 'f4')
at = 0
for line in (work/'tour.tsv').read_text().splitlines():
    if at == n:
        break
    frames, name, *_ = line.split('\t')
    span = int(frames) * (rate//60)
    take, sr = sf.read(Path('audio') / f'{name}.wav')
    if sr != rate:
        take = resample_poly(take, rate, sr)
    take *= db(-19.2 - meter.integrated_loudness(take))
    start = at + min(round(rate*.39), (span-len(take))//3)
    end = start + len(take)
    assert at <= start < end < at+span <= n, name
    voice[start:end] = take
    # Ramp down a little before each line and leave space for the last word.
    a = max(0, start-rate//4)
    b = min(n, end+rate//2)
    duck[a:start] = np.minimum(duck[a:start], np.linspace(1, .71, start-a))
    duck[start:end] = .71
    duck[end:b] = np.minimum(duck[end:b], np.linspace(.71, 1, b-end))
    at += span
assert at == n
music *= db(-25.8 - meter.integrated_loudness(music)) * duck[:, None]
sfx *= db(-31.8 - meter.integrated_loudness(sfx))
for x in (sfx, music):
    x[:rate//5] *= np.linspace(0, 1, rate//5)[:, None]
    x[-rate*2:] *= np.linspace(1, 0, rate*2)[:, None]
save('narration', voice)
save('score', music)
save('fx', sfx)
combined = music + sfx + voice[:,None]
# Limit only brief peaks. Normal dialogue is well below the knee.
loudest = abs(combined).max(axis=1)
hot = loudest > .70
v = loudest[hot]
combined[hot] *= ((.70+.163*np.tanh((v-.70)/.163))/v)[:, None]
save('mix', combined)
print(f'{n/rate:.3f} seconds, {meter.integrated_loudness(combined):.2f} LUFS, peak {abs(combined).max():.3f}')
