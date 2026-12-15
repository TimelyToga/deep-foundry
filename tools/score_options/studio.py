"""Offline instrument rack and stereo mix for the five Starfall pieces."""

import re
import subprocess

import numpy as np
import soundfile as sf
from numpy import exp, sin, pi
from scipy import ndimage, signal

SR = 48000
TAU = 2 * pi
ALBUM = "TimTech Starfall – Score Options"


def tone(name):
    if not isinstance(name, str):
        return name
    return (int(name[-1]) + 1) * 12 + "C D EF G A B".index(name[0]) + name.count("#") - name.count("b")


def hz(note):
    return 440 * 2 ** ((tone(note) - 69) / 12)


def seconds(n):
    return np.arange(n) / SR


def band(y, edges, order=2, kind="bandpass"):
    sos = signal.butter(order, edges, btype=kind, fs=SR, output="sos")
    return signal.sosfilt(sos, y, axis=0)


def ramp(x):
    return np.clip(x, 0, 1)


def env(t, a, length, release):
    return np.sin(0.5 * pi * ramp(t / a)) ** 2 * np.cos(0.5 * pi * ramp((t - length) / release)) ** 2


# Partial ratios, relative strike weights and exponential decay times for each body.
BODIES = {
    "felt": [
        (1, 1, 2.65),
        (2, 0.58, 1.04),
        (3, 0.37, 0.54),
        (4, 0.23, 0.32),
        (5, 0.081, 0.37),
        (6, 0.056, 0.25),
        (7, 0.03, 0.2),
        (8, 0.016, 0.16),
        (10, 0.024, 0.09),
        (12, 0.017, 0.06),
    ],
    "wire": [
        (1, 1, 1.1),
        (2, 0.51, 0.91),
        (3, 0.28, 0.57),
        (4, 0.08, 0.35),
        (5, 0.19, 0.31),
        (6, 0.13, 0.22),
        (7, 0.072, 0.27),
        (8, 0.051, 0.19),
        (9, 0.053, 0.16),
        (11, 0.04, 0.12),
    ],
    "wood": [(1, 1, 0.41), (3.99, 0.29, 0.115), (9.22, 0.095, 0.046), (12.63, 0.027, 0.038)],
    "glass": [
        (1, 1, 2.18),
        (2.011, 0.18, 0.99),
        (2.719, 0.077, 0.8),
        (4.082, 0.06, 0.4),
        (5.38, 0.033, 0.47),
        (6.844, 0.038, 0.27),
    ],
    "tine": [(1, 1, 1.48), (2, 0.22, 0.59), (3, 0.105, 0.48), (5.98, 0.13, 0.26), (8.014, 0.06, 0.14)],
    "pan": [
        (1, 1, 0.66),
        (2.002, 0.33, 0.53),
        (3.017, 0.22, 0.23),
        (4.95, 0.075, 0.18),
        (5.2, 0.054, 0.082),
        (7.1, 0.028, 0.045),
    ],
    "pizz": [
        (1, 1, 0.38),
        (2, 0.75, 0.26),
        (3, 0.49, 0.19),
        (4, 0.25, 0.145),
        (5, 0.12, 0.15),
        (6, 0.084, 0.16),
        (7, 0.061, 0.08),
        (8, 0.081, 0.04),
        (10, 0.046, 0.067),
    ],
}
RELEASE = dict(
    felt=0.64,
    wire=0.22,
    wood=0.28,
    glass=1.5,
    tine=0.47,
    pan=0.33,
    pizz=0.16,
    flute=0.48,
    cello=0.51,
    brass=0.88,
    cloud=2.35,
    strings=1.72,
    pulse=0.13,
    sub=0.47,
    lead=0.36,
    spark=0.21,
    organ=0.29,
    sweep=0.55,
    horizon=0.67,
    rotor=0.109,
)


class Studio:
    def __init__(self, idx, name, bpm, beats, bars, hall, echo, rubato=(), tail=7):
        self.idx, self.name, self.beats = idx, name, beats
        self.rng = np.random.default_rng(117701 + idx)
        self.unit = 60 / bpm
        self.hall, self.echo = hall, echo * self.unit
        # Tempo marks give local beat length relative to the base tempo.
        self.grid = np.arange(0, bars * beats + beats * 4 + 0.01, 0.0625)
        speed = np.interp(self.grid / beats, *zip(*rubato)) if rubato else 1
        self.times = 0.29 + np.cumsum(np.ones_like(self.grid) * speed) * self.unit / 16
        self.n = round((self.at(bars * beats) + tail) * SR)
        self.dry, self.room, self.tape = [np.zeros((self.n, 2), np.float32) for _ in range(3)]
        self.count = 0

    def at(self, beat):
        return float(np.interp(beat, self.grid, self.times))

    def mix(self, when, y, vol, pan, room, delay=0):
        start = max(0, round(when * SR))
        n = min(len(y), self.n - start)
        if n < 1:
            return
        for ch, side in enumerate((-1, 1)):
            s = y[:n].astype(np.float32) * (vol * np.sqrt(1 + side * np.clip(pan, -0.98, 0.98)))
            region = slice(start, start + n), ch
            self.dry[region] += s
            if room:
                self.room[region] += room * s
            if delay:
                self.tape[region] += delay * s

    def noise(self, n, low, high):
        y = band(self.rng.standard_normal(n), [low, high])
        return y / (np.std(y) + 1e-9)

    def note(
        self,
        voice,
        beat,
        pitch,
        dur,
        vol,
        pan=0,
        room=0.3,
        delay=0,
        *,
        offset=0,
        jitter=0.011,
        bend=0,
        attack=None,
    ):
        """bend is the pitch offset in semitones at the start of a slur."""
        rng = self.rng
        when = self.at(beat) + offset + rng.normal(0, jitter)
        length = self.at(beat + dur) - self.at(beat)
        if when >= self.n / SR or length <= 0 or vol <= 0:
            return
        self.count += 1
        rel = RELEASE[voice]
        t = seconds(round((length + rel) * SR))
        f = hz(pitch) * 2 ** (rng.normal(0, 0.65) / 1200)
        q = TAU * f * t
        if bend:
            q += TAU * f * (2 ** (bend / 12) - 1) * 0.064 * (1 - exp(-t / 0.064))
        vol *= rng.uniform(0.949, 1.05)
        if voice in BODIES:
            stiff = dict(felt=0.000083, wire=0.000021, pizz=0.00012).get(voice, 0)
            a = 0.006 if voice == "felt" else 0.002
            speed = np.clip((f / 330) ** 0.37, 0.61, 1.84)
            bright = np.clip(0.58 + vol * 1.8, 0.63, 1.25)
            y = np.zeros_like(t)
            q += 0.0019 * TAU * f * 0.05 * (1 - exp(-t / 0.05))
            for h, amp, sustain in BODIES[voice]:
                if h * f > 15500:
                    continue
                phase = q * h * np.sqrt(1 + stiff * (h * h - 1)) + rng.uniform(-0.19, 0.19)
                partial = sin(phase)
                if voice in ("felt", "wire") and h < 5:
                    partial = 0.65 * partial + 0.35 * sin(phase * (1.00098 if voice == "felt" else 0.99916))
                y += amp * (bright if h > 1 else 1) * partial * exp(-t * speed / sustain)
            # Hammer, fingertip or mallet sound. Two resonances in the wooden body.
            n = min(len(t), int(SR * 0.145))
            y[:n] += self.noise(n, 520, 3800) * (0.047 if voice != "glass" else 0.008) * exp(-t[:n] / 0.017)
            if voice in ("felt", "wire", "pizz"):
                y[:n] += 0.115 * (sin(721 * t[:n]) + 0.48 * sin(1257 * t[:n])) * exp(-t[:n] / 0.042)
            y *= env(t, attack or a, length, rel)
        elif voice in ("cloud", "strings", "brass", "cello", "flute", "lead", "organ"):
            # Slow independent drift, delayed vibrato and a gentle breath contour.
            a, vib, shimmer, parts = {
                "cloud": (0.89, 0.013, 0.66, (1, 0.29, 0.14, 0.08, 0.034)),
                "strings": (
                    0.51,
                    0.059,
                    0.86,
                    (0.91, 0.49, 0.37, 0.26, 0.15, 0.105, 0.077, 0.054, 0.047, 0.034),
                ),
                "brass": (0.38, 0.04, 0.73, (0.93, 0.71, 0.43, 0.24, 0.163, 0.071, 0.042)),
                "cello": (
                    0.229,
                    0.154,
                    0.26,
                    (0.88, 0.6, 0.45, 0.33, 0.24, 0.18, 0.12, 0.092, 0.078, 0.06, 0.045, 0.04),
                ),
                "flute": (0.119, 0.109, 0.06, (1, 0.239, 0.157, 0.047, 0.014)),
                "lead": (0.073, 0.082, 0.47, (1, 0.44, 0.32, 0.147, 0.098, 0.068, 0.051, 0.029)),
                "organ": (0.046, 0.056, 0.21, (1, 0.22, 0.425, 0.073, 0.111, 0.026, 0.064)),
            }[voice]
            drift = sin(TAU * rng.uniform(0.22, 0.46) * t + rng.uniform(0, 6))
            q += 0.22 * drift + vib * min(f / 390, 1.65) * ramp((t - 0.14) / 0.46) * sin(
                TAU * rng.uniform(4.56, 5.27) * t + 0.53 * drift
            )
            y = np.zeros_like(t)
            a = attack or min(length * 0.49, a * rng.uniform(0.86, 1.13))
            grow = ramp(t / (a * 1.75 + 0.19))
            for i, amp in enumerate(parts, 1):
                phase = q * i + rng.uniform(0, TAU)
                chord = sin(phase)
                if shimmer > 0.3 or i < 4:
                    chord += shimmer * 0.74 * (sin(phase * 1.0027 + 1.2) + sin(phase * 0.9977 - 1.31))
                if i >= 3:
                    chord *= 0.35 + 0.59 * grow + 0.14 * drift
                y += amp * chord
            if voice in ("flute", "cello"):
                y += self.noise(len(t), 770, 3900) * (0.027 + 0.087 * exp(-t / 0.09))
            y *= env(t, a, length, rel) * (0.86 + 0.118 * drift + 0.06 * sin(t * 5)) / (1 + 0.23 * shimmer)
        elif voice in ("pulse", "sub", "spark"):
            if voice == "spark":
                y = sin(q + (0.17 + 1.38 * exp(-t / 0.122)) * sin(2.002 * q)) + 0.23 * sin(q * 2.01)
                y *= exp(-2.62 * t)
            else:
                y = sin(q) + 0.32 * sin(q * 2) + 0.116 * sin(q * 3)
                if voice == "pulse":
                    y = np.tanh(
                        y + exp(-t / 0.115) * (0.72 * sin(3 * q) + 0.38 * sin(4 * q) + 0.21 * sin(7 * q))
                    )
                    y *= 0.66 + 0.34 * exp(-t / 0.17)
            y *= env(t, attack or (0.132 if voice == "sub" else 0.005), length, rel)
        elif voice in ("horizon", "rotor"):
            # Soft resonant filter sweep rendered in the partial domain.
            long = voice == "horizon"
            q += 0.092 * sin(31.1 * t) * ramp((t - 0.3) / 0.44) if long else 0
            cutoff = (
                3.5 + 5.1 * ramp(t / 0.73) + 1.67 * sin(t * 4.1) if long else 1.96 + 6.7 * exp(-t / 0.054)
            )
            y = np.zeros_like(t)
            for h in range(1, min(18, int(16000 / f))):
                osc = sin(h * q)
                if long:
                    osc += 0.39 * (sin(h * q * 1.0038 + 0.76 * h) + sin(h * q * 0.9962 - 0.87 * h))
                y += osc * (1 if h % 2 else 0.77) / (h * (1 + (h / cutoff) ** 4))
            y *= env(t, attack or (0.158 if long else 0.004), length, rel)
            if not long:
                y *= exp(-t * 5.8)
        elif voice == "sweep":
            y = self.noise(len(t), f, min(14500, f * 3.6)) * env(t, attack or length, length, rel)
        else:
            raise ValueError(voice)
        self.mix(when, y, vol, pan, room, delay)

    def line(self, voice, bar, score, gain, pan=0, room=0.34, delay=0, **kwargs):
        """Each note is beat:pitch:duration[:weight[:slur]]. A vertical bar advances a bar."""
        for i, part in enumerate(score.split("|")):
            for token in part.split():
                b, p, d, *expression = token.split(":")
                w = float(expression[0]) if expression else 1
                slur = float(expression[1]) if len(expression) > 1 else 0
                self.note(
                    voice,
                    (bar + i) * self.beats + float(b),
                    p,
                    float(d),
                    gain * w,
                    pan,
                    room,
                    delay,
                    bend=slur,
                    **kwargs,
                )

    def bed(self, voice, b, notes, dur, gain, room=0.5, width=0.69, attack=None):
        for i, p in enumerate(notes):
            self.note(
                voice,
                b,
                p,
                dur,
                gain * (1 - 0.07 * i),
                width * (-1) ** i * (0.61 + 0.12 * i),
                room,
                jitter=0.035,
                attack=attack,
            )

    def drum(self, kind, b, vol, pan=0, room=0.15, offset=0):
        rng = self.rng
        start = self.at(b) + rng.normal(0, 0.004) + offset
        t = seconds(
            int(
                SR
                * dict(
                    kick=0.78,
                    thump=1.63,
                    rim=0.18,
                    clap=0.52,
                    dust=0.21,
                    open=0.5,
                    chain=0.38,
                    tom=0.69,
                    sand=0.34,
                )[kind]
            )
        )
        if kind in ("kick", "thump"):
            f = 48 if kind == "kick" else 42
            q = TAU * (f * t + 104 * 0.023 * (1 - exp(-t / 0.023)) + 13 * 0.11 * (1 - exp(-t / 0.11)))
            y = np.tanh(1.48 * sin(q) + 0.197 * sin(2 * q)) * exp(-t / (0.146 if kind == "kick" else 0.305))
            y += 0.15 * self.noise(len(t), 440, 2980) * exp(-t / 0.011)
        elif kind in ("rim", "chain", "tom"):
            f = dict(rim=467, chain=834, tom=134)[kind] * rng.uniform(0.956, 1.035)
            q = TAU * f * (t + 0.0024 * (1 - exp(-t / 0.017)))
            y = sin(q) + 0.56 * sin(1.525 * q) + 0.3 * sin(2.191 * q) + 0.23 * sin(3.38 * q)
            y = (y + self.noise(len(t), 880, 5800) * 0.43 * exp(-t / 0.017)) * exp(-t / (len(t) / SR * 0.18))
        elif kind == "clap":
            y = self.noise(len(t), 870, 6890) * (
                0.53 * exp(-t / 0.088)
                + sum(0.56 * exp(-(((t - peak) / 0.0038) ** 2)) for peak in (0.005, 0.014, 0.028))
            )
            y += 0.68 * sin(TAU * (174 * t + 0.166 * (1 - exp(-t / 0.009)))) * exp(-t / 0.078)
        else:
            y = self.noise(len(t), 3300 if kind == "sand" else 5670, 11400)
            y *= (1 - exp(-t / (0.036 if kind == "sand" else 0.002))) * exp(-t / (len(t) / SR * 0.18))
        y *= ramp(t / 0.0012) * ramp((t[-1] - t) / 0.028)
        self.mix(start, y, vol * rng.uniform(0.88, 1.1), pan, room)

    def air(self, low, high, gain, rate):
        for i in (-1, 1):
            t = seconds(self.n)
            gust = (
                0.51
                + 0.23 * sin(t * rate + i * 0.75)
                + 0.19 * sin(t * rate * 0.407)
                + 0.08 * sin(t * rate * 3.09)
            )
            self.mix(0, self.noise(self.n, low, high) * gust, gain, i * 0.84, 0)

    def bounce(self):
        # Damped cross-channel echoes feed the same acoustic space as direct notes.
        d = round(SR * self.echo)
        delayed = band(self.tape, [187, 3880]).astype(np.float32)
        for i in range(1, 6):
            x = delayed[: -i * d, :: -1 if i % 2 else 1] * 0.48 ** (i - 1)
            self.dry[i * d :] += x
            self.room[i * d :] += x * 0.57
        # Diffuse stereo IR. Late high frequencies decay faster than the low midrange.
        t = seconds(round(self.hall * SR))
        mid = self.room.mean(axis=1)
        for i in range(2):
            r = self.rng.standard_normal(len(t))
            ir = (
                band(r, [147, 3250]) * exp(-6.91 * t / self.hall)
                + band(r, [3200, 9800]) * 0.48 * exp(-14 * t / self.hall)
            ) * ramp((t - 0.022) / 0.105)
            ir *= 0.52 / np.linalg.norm(ir)
            for ms, level in [(24, 0.16), (36, -0.12), (57, 0.128), (83, -0.089), (133, 0.064)]:
                ir[round(SR * ms * (1 + i * 0.1) / 1000)] += level
            send = 0.68 * mid + 0.32 * self.room[:, i]
            self.dry[:, i] += signal.oaconvolve(send, ir.astype(np.float32))[: self.n]
        # A little width from the room, even for centre instruments.
        mix = band(self.dry, [29, 16600])
        mix[:9600] *= ramp(seconds(9600) / 0.2)[:, None]
        mix[-SR * 4 :] *= (0.5 + 0.5 * np.cos(pi * seconds(SR * 4) / 4))[:, None]
        # Peak-weighted parallel saturation and gentle lookahead gain control.
        mix /= np.percentile(abs(mix), 99.95)
        mix = 0.56 * mix + 0.44 * np.tanh(1.27 * mix)
        peak = np.max(abs(mix), axis=1)
        control = ndimage.maximum_filter1d(peak, size=4801)[::48]
        gain = ndimage.gaussian_filter1d(np.minimum(1, 0.91 / np.maximum(0.01, control)) ** 0.86, 17)
        mix *= np.interp(np.arange(self.n) / 48, np.arange(len(gain)), gain)[:, None]
        return mix / np.max(abs(mix))


def measure(path):
    log = subprocess.run(
        [
            "ffmpeg",
            "-nostdin",
            "-hide_banner",
            "-i",
            str(path),
            "-af",
            "ebur128=peak=true:framelog=verbose",
            "-f",
            "null",
            "-",
        ],
        capture_output=True,
        text=True,
        check=True,
    ).stderr.split("Summary:")[-1]
    return tuple(float(re.search(tag + r":\s+([-\d.]+)", log)[1]) for tag in ("I", "LRA", "Peak"))


def export(studio, out):
    stem = f"{studio.idx:02d} - {studio.name}"
    master = out / "Masters" / (stem + ".flac")
    master.parent.mkdir(parents=True, exist_ok=True)
    listening = out / (stem + ".m4a")
    print(f"{stem} • {studio.n/SR:.2f}s • {studio.count} notes", flush=True)
    mix = studio.bounce()
    sf.write(master, mix * 0.89, SR, subtype="PCM_24")
    lufs, _, peak = measure(master)
    mix *= 0.89 * 10 ** (min(-17.5 - lufs, -1.65 - peak) / 20)
    assert np.isfinite(mix).all() and abs(mix).max() < 1
    mix += (studio.rng.random(mix.shape) - studio.rng.random(mix.shape)) / 2**23
    sf.write(master, mix, SR, subtype="PCM_24")
    subprocess.run(
        [
            "ffmpeg",
            "-nostdin",
            "-v",
            "error",
            "-y",
            "-i",
            str(master),
            "-c:a",
            "aac",
            "-b:a",
            "256k",
            "-movflags",
            "+faststart",
            "-metadata",
            "title=" + studio.name,
            "-metadata",
            "album=" + ALBUM,
            "-metadata",
            f"track={studio.idx}/5",
            str(listening),
        ],
        check=True,
    )
    print(stem, "LUFS / LRA / dBTP", measure(master), measure(listening), flush=True)


def sampler(out, cues):
    """Keep the full mixes' relative levels, with a short fade at each cut."""
    chunks = []
    for idx, start in enumerate(cues, 1):
        (master,) = (out / "Masters").glob(f"{idx:02d} - *.flac")
        x, rate = sf.read(master, start=start * SR, frames=20 * SR, dtype="float32")
        if rate != SR or x.shape != (20 * SR, 2):
            raise ValueError(f"Unexpected audio format or cue out of range in {master}")
        x *= env(seconds(len(x)), 0.27, 19.08, 0.74)[:, None]
        chunks.append(x)
    target = out / "Sampler" / "Five themes.m4a"
    target.parent.mkdir(exist_ok=True)
    subprocess.run(
        [
            "ffmpeg",
            "-v",
            "error",
            "-y",
            "-f",
            "f32le",
            "-ar",
            str(SR),
            "-ac",
            "2",
            "-i",
            "-",
            "-c:a",
            "aac",
            "-b:a",
            "256k",
            "-movflags",
            "+faststart",
            "-metadata",
            "title=Five themes",
            "-metadata",
            "album=" + ALBUM,
            str(target),
        ],
        input=np.concatenate(chunks).tobytes(),
        check=True,
    )
    print(target, measure(target))
