#!/usr/bin/env python3
#
# Composes the sound sets of the other desktop looks and writes them to
# sounds-own/raye-10, sounds-own/raye-7 and sounds-own/raye-retro. The default look keeps
# sounds-own/raye (art/sounds.py); a name these sets leave out is inherited
# from it. A look names its set in looks/<look>/look.json ("sounds").
#
#   python3 art/looksounds.py [--wav DIR]
#
# Every note, rhythm and timbre here is Raye's own, made from sine waves
# and seeded noise. No recording, no sample, and no melody of any other
# system: only the mood of a period. Licence: as the rest of this
# repository (see LICENSE).

import argparse
import os
import shutil
import sys
import tempfile

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sounds as s  # noqa: E402

SOUNDS_DIR = os.path.join(s.ROOT, "sounds-own")


def hz(midi: float) -> float:
    return 440.0 * 2 ** ((midi - 69) / 12)


# MIDI note numbers: 60 is middle C (C4)
def _midi(name: str) -> int:
    steps = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
    sharp = {"#": 1, "b": -1}.get(name[1:-1], 0)
    return 12 * (int(name[-1]) + 1) + steps[name[0]] + sharp


def _n(name: str) -> float:
    return hz(_midi(name))


def _noise(length: float, low: float, high: float, seed: int) -> np.ndarray:
    return s._band_noise(length, low, high, seed)


def _swish(length: float, low: float, high: float, seed: int,
           grains: int) -> np.ndarray:
    """Rubbish leaving a bin: a rise and fall of noise with small taps."""
    t = s._t(length)
    out = _noise(length, low, high, seed) * np.sin(np.pi * t / length) ** 2
    rng = np.random.default_rng(seed + 1)
    for start in sorted(rng.uniform(0.04, length * 0.75, grains)):
        g = s._t(0.02)
        i = int(start * s.RATE)
        f = rng.uniform(low, high)
        tap = np.sin(2 * np.pi * f * g) * np.exp(-g / 0.004) * s._attack(g, 0.001)
        end = min(len(out), i + len(g))
        out[i:end] += 0.3 * tap[:end - i]
    return out


# ---------------------------------------------------------------- voices

def air(freq: float, length: float, decay: float, attack: float = 0.018) -> np.ndarray:
    """10 style: a plain, round tone with a slow start and a faint breath."""
    t = s._t(length)
    tone = (np.sin(2 * np.pi * freq * t)
            + 0.18 * np.sin(2 * np.pi * 2.003 * freq * t) * np.exp(-t / (decay * 0.5)))
    breath = _noise(length, freq * 2, freq * 4, seed=int(freq)) * np.exp(-t / 0.05)
    return (tone + 0.05 * breath) * s._attack(t, attack) * np.exp(-t / decay)


def crystal(freq: float, length: float, decay: float) -> np.ndarray:
    """7 style: a struck glass, two slightly detuned fundamentals and two
    inharmonic partials."""
    t = s._t(length)
    tone = (0.5 * np.sin(2 * np.pi * freq * 0.9985 * t)
            + 0.5 * np.sin(2 * np.pi * freq * 1.0015 * t)
            + 0.22 * np.sin(2 * np.pi * 2.76 * freq * t) * np.exp(-t / (decay * 0.35))
            + 0.07 * np.sin(2 * np.pi * 5.40 * freq * t) * np.exp(-t / (decay * 0.12)))
    return tone * s._attack(t, 0.003) * np.exp(-t / decay)


def keys(freq: float, length: float, decay: float) -> np.ndarray:
    """retro style: a bright FM electric piano with a small metal tine."""
    t = s._t(length)
    body = np.sin(2 * np.pi * freq * t
                  + (1.6 * np.exp(-t / 0.09) + 0.25) * np.sin(2 * np.pi * freq * t))
    tine = 0.12 * np.sin(2 * np.pi * 7 * freq * t) * np.exp(-t / 0.025)
    return (body + tine) * s._attack(t, 0.003) * np.exp(-t / decay)


def strings(freqs: tuple, length: float, attack: float, release: float) -> np.ndarray:
    """retro style: a soft synthetic string section (four partials, vibrato)."""
    t = s._t(length)
    wobble = 0.0025 * np.sin(2 * np.pi * 5.1 * t)
    tone = np.zeros_like(t)
    for f in freqs:
        phase = 2 * np.pi * f * (t + np.cumsum(wobble) / s.RATE)
        for k in range(1, 5):
            tone += np.sin(k * phase) / k ** 1.8
    tail = np.clip((length - t) / release, 0.0, 1.0)
    return tone / len(freqs) * s._attack(t, attack) * tail ** 2


def _play(voice, length: float, notes: list, wet: float, extra: tuple = ()) -> np.ndarray:
    """notes: (start, gain, note name, decay)."""
    parts = [(at, g, voice(_n(name), length - at, decay)) for at, g, name, decay in notes]
    return s.mix(length, parts + list(extra), wet=wet)


# ---------------------------------------------------------------- 10 style
# Flat and calm, around D: wide open intervals, few notes, little echo.

TEN = {
    # sign-in: D4 A4 E5, stacked fifths, then F#5 held over a quiet D
    "desktop-login": (1.7, lambda: _play(air, 1.7, [
        (0.00, 0.8, "D4", 0.7), (0.18, 0.8, "A4", 0.6),
        (0.36, 0.9, "E5", 0.6), (0.66, 1.0, "F#5", 0.55)], 0.16,
        ((0.0, 0.35, s.pad((_n("D3"), _n("A3")), 1.7, 0.4, 0.9)),))),
    # sign-out: E5 A4 D4, down and slower
    "desktop-logout": (1.2, lambda: _play(air, 1.2, [
        (0.00, 0.9, "E5", 0.3), (0.22, 0.9, "A4", 0.35),
        (0.44, 1.0, "D4", 0.45)], 0.16)),
    # notification: a single A5 with its lower fourth under it
    "notification": (0.5, lambda: _play(air, 0.5, [
        (0.00, 1.0, "A5", 0.16), (0.00, 0.5, "E5", 0.2)], 0.12)),
    # message: F#5 then C#6, quick
    "message-new-instant": (0.4, lambda: _play(air, 0.4, [
        (0.00, 0.9, "F#5", 0.08), (0.09, 1.0, "C#6", 0.11)], 0.1)),
    # error: two low D4 a tone apart, D4 then C4
    "dialog-error": (0.5, lambda: _play(air, 0.5, [
        (0.00, 1.0, "D4", 0.11), (0.15, 1.0, "C4", 0.16)], 0.08)),
    # warning: G#4 twice
    "dialog-warning": (0.45, lambda: _play(air, 0.45, [
        (0.00, 0.8, "G#4", 0.09), (0.16, 1.0, "G#4", 0.14)], 0.1)),
    # question: A4 then B4, a small step up
    "dialog-question": (0.45, lambda: _play(air, 0.45, [
        (0.00, 0.8, "A4", 0.1), (0.14, 1.0, "B4", 0.16)], 0.1)),
    # device in: D5 to A5
    "device-added": (0.35, lambda: _play(air, 0.35, [
        (0.00, 0.9, "D5", 0.07), (0.09, 1.0, "A5", 0.09)], 0.08)),
    # device out: A5 to D5
    "device-removed": (0.35, lambda: _play(air, 0.35, [
        (0.00, 1.0, "A5", 0.07), (0.09, 0.9, "D5", 0.09)], 0.08)),
    # empty trash: a high, dry swish with five taps
    "trash-empty": (0.55, lambda: s.mix(0.55, [(0.0, 1.0, _swish(0.55, 1500, 6000, 21, 5))],
                                        wet=0.1)),
    # volume step: a very short D6
    "audio-volume-change": (0.07, lambda: _play(
        lambda f, ln, d: air(f, ln, d, attack=0.004), 0.07,
        [(0.0, 1.0, "D6", 0.015)], 0.0)),
    # battery low: E5 D5 A4, falling, with gaps
    "battery-low": (0.85, lambda: _play(air, 0.85, [
        (0.00, 1.0, "E5", 0.09), (0.22, 1.0, "D5", 0.09),
        (0.44, 1.0, "A4", 0.16)], 0.1)),
}

# ---------------------------------------------------------------- 7 style
# Glass and warmth, in F: rolled chords and a longer, softer room.

SEVEN = {
    # sign-in: F4 C5 A4 G5 E5 rolled like a harp over an F chord
    "desktop-login": (2.3, lambda: _play(crystal, 2.3, [
        (0.00, 0.9, "F4", 0.9), (0.16, 0.7, "C5", 0.8), (0.29, 0.7, "A4", 0.8),
        (0.55, 0.9, "G5", 0.7), (0.90, 0.8, "E5", 0.75)], 0.24,
        ((0.1, 0.5, s.pad((_n("F3"), _n("C4"), _n("A4")), 2.2, 0.6, 1.2)),))),
    # sign-out: G5 C5 A4 F4, unwinding
    "desktop-logout": (1.6, lambda: _play(crystal, 1.6, [
        (0.00, 0.8, "G5", 0.35), (0.20, 0.8, "C5", 0.4),
        (0.40, 0.8, "A4", 0.45), (0.60, 1.0, "F4", 0.55)], 0.24,
        ((0.3, 0.35, s.pad((_n("F3"), _n("A3")), 1.3, 0.3, 0.8)),))),
    # notification: C6 then A5 ringing on
    "notification": (0.7, lambda: _play(crystal, 0.7, [
        (0.00, 0.6, "C6", 0.2), (0.11, 0.9, "A5", 0.42)], 0.24)),
    # message: three small drops E6 C6 F6
    "message-new-instant": (0.55, lambda: _play(crystal, 0.55, [
        (0.00, 0.7, "E6", 0.08), (0.08, 0.7, "C6", 0.09),
        (0.16, 1.0, "F6", 0.13)], 0.18)),
    # error: a low F4 and B4 struck together, then E4
    "dialog-error": (0.65, lambda: _play(crystal, 0.65, [
        (0.00, 0.8, "F4", 0.14), (0.00, 0.6, "B4", 0.12),
        (0.17, 1.0, "E4", 0.22)], 0.14)),
    # warning: D5 with Bb4, once, long
    "dialog-warning": (0.6, lambda: _play(crystal, 0.6, [
        (0.00, 1.0, "D5", 0.2), (0.02, 0.8, "Bb4", 0.2)], 0.16)),
    # question: G4 C5 D5, left open
    "dialog-question": (0.65, lambda: _play(crystal, 0.65, [
        (0.00, 0.8, "G4", 0.14), (0.11, 0.8, "C5", 0.15),
        (0.22, 1.0, "D5", 0.22)], 0.18)),
    # device in: C5 F5 A5
    "device-added": (0.45, lambda: _play(crystal, 0.45, [
        (0.00, 0.8, "C5", 0.08), (0.07, 0.8, "F5", 0.09),
        (0.14, 1.0, "A5", 0.12)], 0.14)),
    # device out: A5 E5 C5
    "device-removed": (0.45, lambda: _play(crystal, 0.45, [
        (0.00, 1.0, "A5", 0.08), (0.07, 0.8, "E5", 0.09),
        (0.14, 0.8, "C5", 0.12)], 0.14)),
    # empty trash: a warmer, longer crumple with eight taps
    "trash-empty": (0.7, lambda: s.mix(0.7, [(0.0, 1.0, _swish(0.7, 700, 3500, 31, 8))],
                                       wet=0.18)),
    # volume step: a tiny glass F6
    "audio-volume-change": (0.07, lambda: _play(crystal, 0.07, [(0.0, 1.0, "F6", 0.014)], 0.0)),
    # battery low: A5 F5, then the same again
    "battery-low": (1.0, lambda: _play(crystal, 1.0, [
        (0.00, 0.9, "A5", 0.1), (0.14, 1.0, "F5", 0.14),
        (0.46, 0.9, "A5", 0.1), (0.60, 1.0, "F5", 0.16)], 0.16)),
}

# ---------------------------------------------------------------- retro style
# Bright and cheerful, in G: electric piano, strings, a skipping rhythm.

RETRO = {
    # sign-in: G4 B4 . A4 D5 B5, a skip and a climb over G then C strings
    "desktop-login": (2.4, lambda: _play(keys, 2.4, [
        (0.00, 0.8, "G4", 0.45), (0.12, 0.7, "B4", 0.45), (0.42, 0.8, "A4", 0.4),
        (0.58, 0.9, "D5", 0.6), (0.92, 1.0, "B5", 0.7)], 0.2,
        ((0.0, 0.35, strings((_n("G3"), _n("D4")), 1.1, 0.3, 0.4)),
         (0.8, 0.4, strings((_n("C4"), _n("E4"), _n("G4")), 1.6, 0.3, 1.0))))),
    # sign-out: D5 B4 C5 G4
    "desktop-logout": (1.6, lambda: _play(keys, 1.6, [
        (0.00, 0.8, "D5", 0.25), (0.18, 0.8, "B4", 0.25),
        (0.42, 0.8, "C5", 0.3), (0.60, 1.0, "G4", 0.55)], 0.2,
        ((0.4, 0.3, strings((_n("G3"), _n("B3")), 1.2, 0.3, 0.8)),))),
    # notification: B4 and G5 together, then D5
    "notification": (0.55, lambda: _play(keys, 0.55, [
        (0.00, 0.6, "B4", 0.12), (0.00, 0.9, "G5", 0.14),
        (0.13, 0.8, "D5", 0.18)], 0.14)),
    # message: D5 G5 E5, skipping
    "message-new-instant": (0.5, lambda: _play(keys, 0.5, [
        (0.00, 0.8, "D5", 0.07), (0.07, 0.9, "G5", 0.08),
        (0.19, 1.0, "E5", 0.14)], 0.12)),
    # error: a short low chord, G3 C#4 E4
    "dialog-error": (0.55, lambda: _play(keys, 0.55, [
        (0.00, 0.9, "G3", 0.18), (0.00, 0.7, "C#4", 0.18),
        (0.00, 0.6, "E4", 0.18)], 0.12)),
    # warning: E5 then B4, heavy
    "dialog-warning": (0.55, lambda: _play(keys, 0.55, [
        (0.00, 1.0, "E5", 0.11), (0.15, 1.0, "B4", 0.2)], 0.12)),
    # question: C5 E5 A5
    "dialog-question": (0.6, lambda: _play(keys, 0.6, [
        (0.00, 0.8, "C5", 0.1), (0.12, 0.8, "E5", 0.1),
        (0.27, 1.0, "A5", 0.18)], 0.14)),
    # device in: G4 then D5 and G5 together
    "device-added": (0.4, lambda: _play(keys, 0.4, [
        (0.00, 0.8, "G4", 0.07), (0.10, 0.8, "D5", 0.1),
        (0.10, 0.7, "G5", 0.1)], 0.1)),
    # device out: D5 then G4
    "device-removed": (0.4, lambda: _play(keys, 0.4, [
        (0.00, 0.9, "D5", 0.07), (0.11, 1.0, "G4", 0.12)], 0.1)),
    # empty trash: a crisp crumple with many taps
    "trash-empty": (0.6, lambda: s.mix(0.6, [(0.0, 1.0, _swish(0.6, 1000, 5000, 41, 14))],
                                       wet=0.08)),
    # volume step: a short G5 key
    "audio-volume-change": (0.07, lambda: _play(keys, 0.07, [(0.0, 1.0, "G5", 0.016)], 0.0)),
    # battery low: B4 B4 F#4
    "battery-low": (0.8, lambda: _play(keys, 0.8, [
        (0.00, 0.9, "B4", 0.07), (0.16, 0.9, "B4", 0.07),
        (0.36, 1.0, "F#4", 0.18)], 0.1)),
}

# the loudness of each sound is the one the default set gives it, so
# changing the look does not change how loud the desktop is
LUFS = {name: s.SOUNDS[name][1] for name in s.SOUNDS}
LUFS.update({"notification": LUFS["message-new-instant"],
             "dialog-question": LUFS["dialog-information"]})

# other names that must not fall back to the default set's sound
ALIASES = {
    "message": "message-new-instant",
    "message-attention": "message-new-instant",
    "message-highlight": "message-new-instant",
    "dialog-information": "notification",
    "service-login": "desktop-login",
    "service-logout": "desktop-logout",
    "theme-demo": "desktop-login",
    "dialog-error-serious": "dialog-error",
    "dialog-error-critical": "dialog-error",
    "dialog-warning-auth": "dialog-warning",
    "battery-caution": "battery-low",
}

# id: (sounds, name, comment by language)
SETS = {
    "raye-10": (TEN, "Raye Air", {
        "": "Calm, airy sounds", "fr": "Des sons calmes et aérés",
        "de": "Ruhige, luftige Klänge", "es": "Sonidos tranquilos y ligeros",
        "hu": "Nyugodt, légies hangok", "it": "Suoni calmi e ariosi",
        "pt_BR": "Sons calmos e leves", "ru": "Спокойные, воздушные звуки",
        "uk": "Спокійні, повітряні звуки"}),
    "raye-7": (SEVEN, "Raye Glass", {
        "": "Warm sounds of glass", "fr": "Des sons de verre, chaleureux",
        "de": "Warme Glasklänge", "es": "Cálidos sonidos de cristal",
        "hu": "Meleg üveghangok", "it": "Caldi suoni di vetro",
        "pt_BR": "Sons de vidro aconchegantes", "ru": "Тёплые стеклянные звуки",
        "uk": "Теплі скляні звуки"}),
    "raye-retro": (RETRO, "Raye Bright", {
        "": "Bright, cheerful sounds", "fr": "Des sons vifs et joyeux",
        "de": "Helle, fröhliche Klänge", "es": "Sonidos vivos y alegres",
        "hu": "Élénk, vidám hangok", "it": "Suoni vivaci e allegri",
        "pt_BR": "Sons vivos e alegres", "ru": "Яркие, весёлые звуки",
        "uk": "Яскраві, веселі звуки"}),
}


def render(theme: str, name: str) -> np.ndarray:
    length, build = SETS[theme][0][name]
    x = build()
    assert len(x) == round(length * s.RATE)
    return s.level(x, LUFS[name])


def index(theme: str) -> str:
    _, name, comments = SETS[theme]
    lines = ["[Sound Theme]", f"Name={name}"]
    lines += [f"Comment[{lang}]={text}" if lang else f"Comment={text}"
              for lang, text in comments.items()]
    lines += ["Inherits=raye", "Directories=stereo", "Example=theme-demo", "",
              "[stereo]", "OutputProfile=stereo", ""]
    return "\n".join(lines)


def main() -> int:
    ap = argparse.ArgumentParser(description="Compose the sound sets of the looks.")
    ap.add_argument("--wav", help="also keep the WAV files under this folder")
    args = ap.parse_args()
    if not shutil.which("oggenc"):
        print("oggenc not found (vorbis-tools)", file=sys.stderr)
        return 1
    for theme, (table, _, _) in SETS.items():
        out = os.path.join(SOUNDS_DIR, theme)
        shutil.rmtree(out, ignore_errors=True)
        stereo = os.path.join(out, "stereo")
        os.makedirs(stereo)
        with open(os.path.join(out, "index.theme"), "w", encoding="utf-8") as f:
            f.write(index(theme))
        with tempfile.TemporaryDirectory() as tmp:
            folder = os.path.join(args.wav, theme) if args.wav else tmp
            os.makedirs(folder, exist_ok=True)
            for name in table:
                x = render(theme, name)
                wav = os.path.join(folder, name + ".wav")
                s.write_wav(wav, x)
                s.encode(wav, os.path.join(stereo, name + ".oga"))
                print(f"{theme:8s} {name:22s} {len(x) / s.RATE:5.2f} s "
                      f"{s.loudness(x):6.1f} LUFS  peak {s.peak_dbfs(x):5.1f} dBFS")
        for alias, target in sorted(ALIASES.items()):
            os.symlink(target + ".oga", os.path.join(stereo, alias + ".oga"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
