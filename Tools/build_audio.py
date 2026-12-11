"""Builds the game's sound files from free recordings (CC0, plus one CC BY 4.0 owl recording).

    python Tools/build_audio.py            # download what is missing, then build every event
    python Tools/build_audio.py --only Wildlife.Owl Music.Explore.Day

Downloads go to SourceAssets/AudioDownloads/<source>/ (archives are unpacked next to themselves),
the finished 48 kHz 16-bit WAV files to SourceAssets/Audio/<event folder>/, which
Content/Python/ww_import_assets.py imports into /Game/ArcaneRealms/Audio/. SourceAssets/ is not
committed: run this script to recreate it. Credits for every source are written to
docs/AUDIO_CREDITS.md.

Needs numpy, scipy and PyAV (`pip install numpy scipy av`). Archives are unpacked with the
`tar` that ships with Windows 10 and later (it reads .zip and .7z).

The recipes trim, level, filter, layer and loop real recordings. Nothing is synthesised from
oscillators: the magic sounds are layers of real recordings (stone, air, leaves, chimes).
"""

import argparse
import json
import os
import subprocess
import sys
import urllib.parse
import urllib.request

import av
import numpy as np
from scipy import signal

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOWNLOADS = os.path.join(ROOT, "SourceAssets", "AudioDownloads")
OUT = os.path.join(ROOT, "SourceAssets", "Audio")
BUNDLED = os.path.join(ROOT, "BundledAssets", "Audio")
CREDITS = os.path.join(ROOT, "docs", "AUDIO_CREDITS.md")
GAME_CREDITS = os.path.join(ROOT, "Content", "Credits", "AUDIO_CREDITS.txt")
SR = 48000
UA = {"User-Agent": "ArcaneRealmsAudioBuild/1.0"}

OGA = "https://opengameart.org/content/"
OGA_FILES = "https://opengameart.org/sites/default/files/"

# source id -> page, author, licence, files (URLs). Every OpenGameArt page was checked to list CC0 only.
SOURCES = {
    "park-ambiences": (OGA + "park-ambiences", "Thimras", "CC0", [OGA_FILES + "park_ambience_birds.wav"]),
    "ambient-bird-sounds": (OGA + "ambient-bird-sounds", "isaiah658", "CC0", [OGA_FILES + "birds-isaiah658_0.ogg"]),
    "crickets-ambient-noise-loopable": (OGA + "crickets-ambient-noise-loopable", "Wolfgang_", "CC0", [OGA_FILES + "crickets_1.mp3"]),
    "sea-and-river-wave-sounds": (OGA + "sea-and-river-wave-sounds", "RandomMind", "CC0", [OGA_FILES + "VistulaShort_0.mp3"]),
    "30-cc0-sfx-loops": (OGA + "30-cc0-sfx-loops", "rubberduck", "CC0", [OGA_FILES + "sfx_loops.zip"]),
    "boiling-water-loops": (OGA + "boiling-water-loops", "TinyWorlds", "CC0", [OGA_FILES + "cooking_without_cover_01_0.ogg"]),
    "fireplace-sound-loop": (OGA + "fireplace-sound-loop", "PagDev", "CC0", [OGA_FILES + "fire.wav"]),
    "mild-wind-background-noise": (OGA + "mild-wind-background-noise", "Bashar3A", "CC0", [OGA_FILES + "wind%20background%20noise%202.wav"]),
    "wind1": (OGA + "wind1", "Luke.RUSTLTD", "CC0", [OGA_FILES + "wind1.wav", OGA_FILES + "wind2.wav", OGA_FILES + "wind3.wav", OGA_FILES + "wind4.wav"]),
    "tree-creaking": (OGA + "tree-creaking", "AntumDeluge", "CC0", [OGA_FILES + "tree_creak.flac"]),
    "20-rustles-dry-leaves": (OGA + "20-rustles-dry-leaves", "qubodup", "CC0", [OGA_FILES + "qubodup-rustle.7z"]),
    "different-steps-on-wood-stone-leaves-gravel-and-mud": (OGA + "different-steps-on-wood-stone-leaves-gravel-and-mud", "TinyWorlds", "CC0", [OGA_FILES + "%5Bkdd%5DDifferentSteps_0.zip"]),
    "42-snow-and-gravel-footsteps": (OGA + "42-snow-and-gravel-footsteps", "qubodup (recorded by Corsica_S)", "CC0", [OGA_FILES + "corsica_s-walking_in_snow.7z"]),
    "80-cc0-rpg-sfx": (OGA + "80-cc0-rpg-sfx", "rubberduck", "CC0", [OGA_FILES + "80-CC0-RPG-SFX_0.zip"]),
    "magic-spell-sfx": (OGA + "magic-spell-sfx", "JaggedStone", "CC0", [OGA_FILES + n for n in ("magical_1_0.ogg", "magical_2.ogg", "magical_3.ogg", "magical_4.ogg", "magical_5.ogg", "magical_6_0.ogg", "magical_7_0.ogg")]),
    "teleport-spell": (OGA + "teleport-spell", "Ogrebane", "CC0", [OGA_FILES + "teleport.wav"]),
    "earth-element-magic-spell": (OGA + "earth-element-magic-spell", "qubodup", "CC0", [OGA_FILES + "Earth%20Element%20Magic%20Spell_0.flac"]),
    "swishes-sound-pack": (OGA + "swishes-sound-pack", "artisticdude", "CC0", [OGA_FILES + "swishes.zip"]),
    "air-whoosh": (OGA + "air-whoosh", "pyranostudios", "CC0", [OGA_FILES + "whoosh2_0.wav"]),
    "75-cc0-breaking-falling-hit-sfx": (OGA + "75-cc0-breaking-falling-hit-sfx", "rubberduck", "CC0", [OGA_FILES + "sfx_breaking_and_falling.zip"]),
    "moving-boulder": (OGA + "moving-boulder", "themightyglider", "CC0", [OGA_FILES + "boulder_drop_0.ogg", OGA_FILES + "move_boulder_0.ogg"]),
    "stone-rock-or-wood-moved-sound": (OGA + "stone-rock-or-wood-moved-sound", "pauliuw", "CC0", [OGA_FILES + "stone_rock_or_wood_moved.mp3"]),
    "cave-in": (OGA + "cave-in", "StarNinjas", "CC0", [OGA_FILES + "cave_in_-_starninjas_0.ogg"]),
    "earthquake-and-open-sesame": (OGA + "earthquake-and-open-sesame", "mieki256", "CC0", [OGA_FILES + "shake.flac"]),
    "rumble-fx": (OGA + "rumble-fx", "cinameng", "CC0", [OGA_FILES + "rumble.wav"]),
    "40-cc0-water-splash-slime-sfx": (OGA + "40-cc0-water-splash-slime-sfx", "rubberduck", "CC0", [OGA_FILES + "water-splash-slime-sfx.zip"]),
    "100-cc0-sfx-2": (OGA + "100-cc0-sfx-2", "rubberduck", "CC0", [OGA_FILES + "sfx_100_v2.zip"]),
    "stone-door": (OGA + "stone-door", "bonebrah", "CC0", [OGA_FILES + "stone_door.ogg"]),
    "bubble-sound-effects": (OGA + "bubble-sound-effects", "BMacZero", "CC0", [OGA_FILES + "bubbles-loop2-amp.wav"]),
    "swamp-environment-audio": (OGA + "swamp-environment-audio", "LokiF", "CC0", [OGA_FILES + "swamp_sounds.zip"]),
    "6-short-water-splashes": (OGA + "6-short-water-splashes", "qubodup", "CC0", [OGA_FILES + "ezwa-water_splash.7z"]),
    "wind-whoosh-loop": (OGA + "wind-whoosh-loop", "SketchMan3", "CC0", [OGA_FILES + "wind%20woosh%20loop.ogg"]),
    "medieval-exploration": (OGA + "medieval-exploration", "RandomMind", "CC0", [OGA_FILES + "Exploration_0.mp3"]),
    "fantasy-rising-moon": (OGA + "fantasy-rising-moon", "RandomMind", "CC0", [OGA_FILES + "Rising_Moon_0.mp3"]),
    "commons-tawny-owl": ("https://commons.wikimedia.org/wiki/File:Tawny_owl_calling_at_night_in_Tuntorp,_Brastad,_Sweden.ogg",
                          "W.carter (Wikimedia Commons)", "CC BY 4.0",
                          ["https://upload.wikimedia.org/wikipedia/commons/e/ef/Tawny_owl_calling_at_night_in_Tuntorp%2C_Brastad%2C_Sweden.ogg"]),
}
LOCAL_NAMES = {"commons-tawny-owl": "tawny_owl_tuntorp.ogg"}

# ------------------------------------------------------------------ download

def download_sources(needed):
    for sid in sorted(needed):
        page, _author, _licence, urls = SOURCES[sid]
        folder = os.path.join(DOWNLOADS, sid)
        os.makedirs(folder, exist_ok=True)
        for url in urls:
            name = LOCAL_NAMES.get(sid) or urllib.parse.unquote(url.rsplit("/", 1)[-1])
            path = os.path.join(folder, name)
            if not os.path.exists(path):
                print("  downloading", sid, name)
                data = urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=300).read()
                with open(path, "wb") as handle:
                    handle.write(data)
            stem, ext = os.path.splitext(path)
            if ext.lower() in (".zip", ".7z") and not os.path.isdir(stem + "_x"):
                os.makedirs(stem + "_x")
                subprocess.check_call(["tar", "-xf", path, "-C", stem + "_x"])


def find(sid, name):
    """Path of a file called `name` anywhere under the source's download folder."""
    for folder, _dirs, files in os.walk(os.path.join(DOWNLOADS, sid)):
        for f in files:
            if f == name:
                return os.path.join(folder, f)
    raise FileNotFoundError("{}: {}".format(sid, name))

# ------------------------------------------------------------------ signal helpers (arrays are [channels, samples])

_cache = {}


def load(sid, name):
    key = (sid, name)
    if key not in _cache:
        container = av.open(find(sid, name))
        stream = container.streams.audio[0]
        resampler = av.AudioResampler(format="fltp", layout="stereo", rate=SR)
        chunks = []
        for frame in container.decode(stream):
            for out in resampler.resample(frame):
                chunks.append(out.to_ndarray())
        for out in resampler.resample(None):
            chunks.append(out.to_ndarray())
        container.close()
        _cache[key] = np.concatenate(chunks, axis=1).astype(np.float64)
    return _cache[key].copy()


def mono(x):
    return x.mean(axis=0, keepdims=True)


def stereo(x):
    return np.repeat(x, 2, axis=0) if x.shape[0] == 1 else x


def sec(x, start, length=None):
    a = int(start * SR)
    b = x.shape[1] if length is None else a + int(length * SR)
    return x[:, a:b]


def db(v):
    return 10.0 ** (v / 20.0)


def peak(x, target_db=-3.0):
    p = np.abs(x).max()
    return x * (db(target_db) / p) if p > 0 else x


def rms(x, target_db, ceiling_db=-1.0):
    r = np.sqrt((x ** 2).mean())
    if r <= 0:
        return x
    y = x * (db(target_db) / r)
    return soft_limit(y, ceiling_db)


def soft_limit(x, ceiling_db=-1.0):
    c = db(ceiling_db)
    return np.tanh(x / c) * c if np.abs(x).max() > c else x


def gain(x, g_db):
    return x * db(g_db)


def _sos(kind, hz, order=4):
    return signal.butter(order, hz, btype=kind, fs=SR, output="sos")


def lp(x, hz, order=4):
    return signal.sosfiltfilt(_sos("lowpass", hz, order), x, axis=1)


def hp(x, hz, order=4):
    return signal.sosfiltfilt(_sos("highpass", hz, order), x, axis=1)


def bp(x, lo, hi, order=4):
    return signal.sosfiltfilt(signal.butter(order, [lo, hi], btype="bandpass", fs=SR, output="sos"), x, axis=1)


def pitch(x, ratio):
    """Plays the sound `ratio` times faster (higher and shorter), like tape."""
    up, down = int(round(1000 / ratio)), 1000
    g = np.gcd(up, down)
    return signal.resample_poly(x, up // g, down // g, axis=1)


def reverse(x):
    return x[:, ::-1].copy()


def fade(x, fin=0.005, fout=0.02):
    y = x.copy()
    n = y.shape[1]
    a, b = min(int(fin * SR), n), min(int(fout * SR), n)
    if a:
        y[:, :a] *= np.sin(np.linspace(0, np.pi / 2, a)) ** 2
    if b:
        y[:, n - b:] *= np.cos(np.linspace(0, np.pi / 2, b)) ** 2
    return y


def trim(x, threshold_db=-45.0, pad=0.01):
    env = np.abs(x).max(axis=0)
    on = np.where(env > np.abs(x).max() * db(threshold_db))[0]
    if on.size == 0:
        return x
    a = max(on[0] - int(pad * SR), 0)
    b = min(on[-1] + int(pad * SR), x.shape[1])
    return x[:, a:b]


def mix(*layers):
    """mix((sound, gain_db, offset_s), ...). Channel counts are matched to the widest layer."""
    ch = max(l[0].shape[0] for l in layers)
    n = max(int(l[2] * SR) + l[0].shape[1] if len(l) > 2 else l[0].shape[1] for l in layers)
    out = np.zeros((ch, n))
    for layer in layers:
        s, g = layer[0], layer[1]
        o = int(layer[2] * SR) if len(layer) > 2 else 0
        s = stereo(s) if ch == 2 else s
        out[:, o:o + s.shape[1]] += s * db(g)
    return out


def fit(x, length):
    """Tiles or cuts a sound to `length` seconds, crossfading the joins (100 ms)."""
    n = int(length * SR)
    xf = int(0.1 * SR)
    out = x.copy()
    while out.shape[1] < n:
        w = np.linspace(0, 1, xf)
        joined = np.concatenate([out[:, :-xf], out[:, -xf:] * np.cos(w * np.pi / 2) ** 2 + x[:, :xf] * np.sin(w * np.pi / 2) ** 2, x[:, xf:]], axis=1)
        out = joined
    return out[:, :n]


def seamless(x, xfade=2.0):
    """Makes a loop: the last `xfade` seconds are blended (equal power) into the start."""
    L = int(xfade * SR)
    body = x[:, :x.shape[1] - L].copy()
    w = np.linspace(0, 1, L)
    body[:, :L] = x[:, -L:] * np.cos(w * np.pi / 2) + body[:, :L] * np.sin(w * np.pi / 2)
    return body


def envelope_db(x, window=0.05):
    m = mono(x)[0] ** 2
    k = int(window * SR)
    e = np.convolve(m, np.ones(k) / k, mode="same")
    return 10 * np.log10(e + 1e-12)


def events(x, count, length, min_gap=None, band=None, skip=0.0):
    """Cuts the `count` loudest separate moments of a long recording, `length` s each (onset 0.15 s in)."""
    probe = bp(x, band[0], band[1]) if band else x
    env = envelope_db(probe)
    gap = int((min_gap or length) * SR)
    taken = []
    order = np.argsort(env)[::-1]
    for i in order:
        if i < skip * SR or i + length * SR > x.shape[1]:
            continue
        if all(abs(i - t) > gap for t in taken):
            taken.append(i)
            if len(taken) == count:
                break
    cuts = []
    for i in sorted(taken):
        # start a little before the attack: walk back to where the envelope is 15 dB under the peak
        j = i
        while j > 0 and env[j] > env[i] - 15 and i - j < int(0.6 * SR):
            j -= int(0.005 * SR)
        a = max(j - int(0.02 * SR), 0)
        cuts.append(x[:, a:a + int(length * SR)])
    return cuts


def echo(x, taps, decay_lp=1500.0):
    """A few delayed, darker and quieter copies: (delay_s, gain_db)."""
    out = mix(*[(x, 0.0, 0.0)] + [(lp(x, decay_lp / (k + 1)), g, d) for k, (d, g) in enumerate(taps)])
    return out


def write(folder, name, x, ch):
    x = mono(x) if ch == 1 else stereo(x)
    x = np.clip(x, -1.0, 1.0)
    path = os.path.join(OUT, *folder.split("/"), name + ".wav")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    pcm = (x.T * 32767.0).round().astype("<i2")
    import wave
    with wave.open(path, "wb") as w:
        w.setnchannels(ch)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())
    return path

# ------------------------------------------------------------------ recipes

R = {}  # event -> (folder, channels, sources, builder returning a list of arrays)


def recipe(event, folder, ch, sources):
    def wrap(fn):
        R[event] = (folder, ch, sources, fn)
        return fn
    return wrap


def shot(x, target=-3.0, fin=0.003, fout=0.04, thr=-45.0):
    return fade(peak(trim(x, thr), target), fin, fout)


@recipe("Footstep.Mud", "Footsteps/Mud", 1, ["different-steps-on-wood-stone-leaves-gravel-and-mud", "100-cc0-sfx-2", "40-cc0-water-splash-slime-sfx"])
def _mud():
    mud = load("different-steps-on-wood-stone-leaves-gravel-and-mud", "mud02.ogg")
    wet = [load("100-cc0-sfx-2", "sfx100v2_footstep_wet_0%d.ogg" % i) for i in (1, 2, 3)]
    squelch = lp(load("40-cc0-water-splash-slime-sfx", "slime_03.ogg"), 1800)
    out = [shot(lp(pitch(mud, r), 6000)) for r in (1.0, 0.92, 1.07)]
    out += [shot(lp(w, 5000)) for w in wet]
    out += [shot(mix((mud, 0), (squelch, -14, 0.03))), shot(mix((wet[1], 0), (squelch, -12, 0.02)))]
    return out


@recipe("Footstep.Gravel", "Footsteps/Gravel", 1, ["42-snow-and-gravel-footsteps", "different-steps-on-wood-stone-leaves-gravel-and-mud"])
def _gravel():
    steps = [load("42-snow-and-gravel-footsteps", "Corsica_S-Walking_on_snow_covered_gravel_%02d.flac" % i) for i in range(1, 19)]
    steps.sort(key=lambda x: -np.sqrt((x ** 2).mean()))  # the firmest steps: the quiet ones are mostly snow
    out = [shot(hp(x, 120)) for x in steps[:7]]
    out.append(shot(load("different-steps-on-wood-stone-leaves-gravel-and-mud", "gravel.ogg")))
    return out


@recipe("Footstep.Rock", "Footsteps/Rock", 1, ["different-steps-on-wood-stone-leaves-gravel-and-mud", "100-cc0-sfx-2", "42-snow-and-gravel-footsteps"])
def _rock():
    stone = load("different-steps-on-wood-stone-leaves-gravel-and-mud", "stone01.ogg")
    hard = [load("100-cc0-sfx-2", "sfx100v2_footstep_0%d.ogg" % i) for i in (1, 2)]
    grit = hp(load("42-snow-and-gravel-footsteps", "Corsica_S-Walking_on_snow_covered_gravel_04.flac"), 2500)
    out = [shot(pitch(stone, r)) for r in (1.0, 0.9, 1.1)]
    out += [shot(h) for h in hard]
    out += [shot(mix((pitch(stone, r), 0), (grit, -16, 0.01))) for r in (0.95, 1.05)]
    out.append(shot(mix((hard[0], 0), (grit, -18, 0.0))))
    return out


@recipe("Footstep.Water", "Footsteps/Water", 1, ["40-cc0-water-splash-slime-sfx", "6-short-water-splashes"])
def _water_steps():
    names = ["splash_%02d.ogg" % i for i in (2, 6, 9, 10, 14, 15)]
    out = [shot(lp(load("40-cc0-water-splash-slime-sfx", n), 7000), fout=0.12) for n in names]
    out += [shot(lp(load("6-short-water-splashes", "water_splash-0%d.flac" % i), 7000), fout=0.12) for i in (2, 5)]
    return out


@recipe("Movement.Jump", "Movement/Jump", 1, ["swishes-sound-pack", "20-rustles-dry-leaves"])
def _jump():
    out = []
    for i, (s, r) in enumerate(((3, 9), (7, 10), (9, 17), (4, 2), (8, 12))):
        cloth = lp(pitch(load("swishes-sound-pack", "swish-%d.wav" % s), 0.55), 2500)
        rustle = lp(sec(load("20-rustles-dry-leaves", "rustle%02d.flac" % r), 0, 0.35), 3500)
        out.append(shot(mix((cloth, 0), (rustle, -10, 0.02)), target=-6, fout=0.08))
    return out


@recipe("Ambience.Forest.Day", "Ambience/ForestDay", 2, ["park-ambiences"])
def _forest_day():
    birds = sec(load("park-ambiences", "park_ambience_birds.wav"), 120, 93)
    return [seamless(rms(hp(birds, 60), -24), 3.0)]


@recipe("Ambience.Forest.Night", "Ambience/ForestNight", 2, ["crickets-ambient-noise-loopable", "swamp-environment-audio", "mild-wind-background-noise"])
def _forest_night():
    crickets = fit(load("crickets-ambient-noise-loopable", "crickets_1.mp3"), 64)
    far = fit(lp(load("swamp-environment-audio", "cricket_1.ogg"), 5000), 64)
    air = fit(lp(load("mild-wind-background-noise", "wind background noise 2.wav"), 400), 64)
    return [seamless(rms(mix((crickets, -2), (far, -6), (air, -14)), -27), 3.0)]


@recipe("Ambience.Meadow.Day", "Ambience/MeadowDay", 2, ["ambient-bird-sounds", "mild-wind-background-noise", "swamp-environment-audio"])
def _meadow_day():
    birds = fit(load("ambient-bird-sounds", "birds-isaiah658_0.ogg"), 64)
    breeze = fit(lp(hp(load("mild-wind-background-noise", "wind background noise 2.wav"), 120), 1600), 64)
    insects = fit(load("swamp-environment-audio", "cicada_2.ogg"), 64)
    return [seamless(rms(mix((birds, 0), (breeze, -7), (insects, -16)), -25), 3.0)]


@recipe("Ambience.Meadow.Night", "Ambience/MeadowNight", 2, ["crickets-ambient-noise-loopable", "swamp-environment-audio", "mild-wind-background-noise"])
def _meadow_night():
    crickets = fit(load("swamp-environment-audio", "cricket_2.ogg"), 64)
    near = fit(load("crickets-ambient-noise-loopable", "crickets_1.mp3"), 64)
    breeze = fit(lp(hp(load("mild-wind-background-noise", "wind background noise 2.wav"), 100), 1200), 64)
    return [seamless(rms(mix((crickets, 0), (near, -8), (breeze, -3)), -27), 3.0)]


@recipe("Ambience.Interior", "Ambience/Interior", 2, ["mild-wind-background-noise", "tree-creaking"])
def _interior():
    outside = fit(lp(load("mild-wind-background-noise", "wind background noise 2.wav"), 350), 48)
    creak = lp(load("tree-creaking", "tree_creak.flac"), 2500)
    bits = events(creak, 3, 1.2, band=(200, 2000))
    bed = mix((outside, 0), *[(fade(b, 0.05, 0.3), -10 - 3 * k, 6 + 14 * k) for k, b in enumerate(bits)])
    return [seamless(rms(bed, -36), 2.0)]


@recipe("Water.River.Loop", "Water/River", 1, ["sea-and-river-wave-sounds"])
def _river():
    river = mono(sec(load("sea-and-river-wave-sounds", "VistulaShort_0.mp3"), 30, 42))
    return [seamless(rms(hp(river, 50), -20), 2.0)]


@recipe("Water.Shore.Loop", "Water/Shore", 1, ["sea-and-river-wave-sounds", "40-cc0-water-splash-slime-sfx"])
def _shore():
    waves = mono(lp(sec(load("sea-and-river-wave-sounds", "VistulaShort_0.mp3"), 180, 34), 2200))
    lap = fit(mono(load("40-cc0-water-splash-slime-sfx", "loop_water_02.ogg")), 34)
    return [seamless(rms(mix((waves, 0), (lap, -8)), -24), 2.0)]


@recipe("Water.Falls.Loop", "Water/Falls", 1, ["30-cc0-sfx-loops", "sea-and-river-wave-sounds"])
def _falls():
    # A waterfall into a pool: a dense hiss of falling water (the rain and flowing-water loops), the river's
    # churn, and a low rumble (the river slowed and filtered) for the weight of the water striking.
    flowing = fit(mono(load("30-cc0-sfx-loops", "water_flowing.ogg")), 32)
    hiss = fit(bp(mono(load("30-cc0-sfx-loops", "rain.ogg")), 300, 7000), 32)
    churn = mono(sec(load("sea-and-river-wave-sounds", "VistulaShort_0.mp3"), 60, 32))
    rumble = fit(lp(pitch(mono(sec(load("sea-and-river-wave-sounds", "VistulaShort_0.mp3"), 100, 40)), 0.6), 350), 32)
    return [seamless(rms(hp(mix((flowing, 0), (hiss, -3), (churn, -5), (rumble, -1)), 35), -18), 2.0)]


@recipe("Fire.Hearth.Loop", "Fire/Hearth", 1, ["fireplace-sound-loop"])
def _hearth():
    fire = mono(load("fireplace-sound-loop", "fire.wav"))
    return [seamless(rms(hp(fire, 40), -22), 1.5)]


@recipe("Alchemy.Cauldron.Loop", "Alchemy/Cauldron", 1, ["boiling-water-loops", "bubble-sound-effects", "swamp-environment-audio"])
def _cauldron():
    boil = fit(mono(load("boiling-water-loops", "cooking_without_cover_01_0.ogg")), 26)
    thick = fit(lp(pitch(mono(load("bubble-sound-effects", "bubbles-loop2-amp.wav")), 0.75), 2500), 26)
    deep = fit(lp(pitch(mono(load("swamp-environment-audio", "bubbling_2.ogg")), 0.8), 1800), 26)
    return [seamless(rms(mix((boil, 0), (thick, -6), (deep, -3)), -22), 1.5)]


@recipe("Wildlife.Birdsong", "Wildlife/Birdsong", 1, ["park-ambiences"])
def _birdsong():
    park = load("park-ambiences", "park_ambience_birds.wav")
    calls = events(hp(park, 1500), 14, 2.2, min_gap=4.0, band=(2000, 9000))

    def flatness(c):
        # Birdsong is tonal (whistles, chirps); broadband rattles and handling noise are flat.
        _f, _t, S = signal.spectrogram(mono(c)[0], SR, nperseg=1024)
        S = S[(_f > 1500) & (_f < 10000)] + 1e-15
        return float(np.mean(np.exp(np.log(S).mean(axis=0)) / S.mean(axis=0)))

    calls = sorted(calls, key=flatness)[:10]
    return [shot(hp(c, 1200), target=-4, fin=0.02, fout=0.4, thr=-60) for c in calls]


@recipe("Wildlife.Owl", "Wildlife/Owl", 1, ["commons-tawny-owl"])
def _owl():
    owl = load("commons-tawny-owl", "tawny_owl_tuntorp.ogg")
    calls = events(bp(owl, 250, 2500), 5, 3.0, min_gap=6.0, band=(350, 1200))
    return [shot(hp(c, 200), target=-4, fin=0.03, fout=0.5, thr=-60) for c in calls]


@recipe("Foliage.Rustle", "Foliage/Rustle", 1, ["20-rustles-dry-leaves"])
def _rustle():
    return [shot(load("20-rustles-dry-leaves", "rustle%02d.flac" % i), target=-4, fout=0.15) for i in (2, 5, 9, 11, 16, 18)]


@recipe("Build.Settle.Stone", "Build/SettleStone", 1, ["moving-boulder", "stone-rock-or-wood-moved-sound", "75-cc0-breaking-falling-hit-sfx", "80-cc0-rpg-sfx"])
def _settle_stone():
    thud = load("moving-boulder", "boulder_drop_0.ogg")
    scrape = load("moving-boulder", "move_boulder_0.ogg")
    moved = load("stone-rock-or-wood-moved-sound", "stone_rock_or_wood_moved.mp3")
    out = []
    for k, (r, extra) in enumerate(((0.62, "bfh1_rock_falling_01.ogg"), (0.7, "bfh1_rock_falling_03.ogg"), (0.55, "bfh1_rock_hit_01.ogg"),
                                     (0.66, "bfh1_rock_falling_05.ogg"), (0.58, "bfh1_rock_breaking_02.ogg"), (0.74, "bfh1_rock_falling_02.ogg"))):
        try:
            debris = load("75-cc0-breaking-falling-hit-sfx", extra)
        except FileNotFoundError:
            debris = load("80-cc0-rpg-sfx", "stones_0%d.ogg" % (k % 4 + 1))
        grind = scrape if k % 2 == 0 else moved
        out.append(shot(mix((lp(pitch(grind, 0.8), 3000), -4, 0.0), (pitch(thud, r), 0, 0.18), (debris, -12, 0.22)), fout=0.2))
    return out


@recipe("Weather.Wind.Light", "Weather/WindLight", 2, ["mild-wind-background-noise"])
def _wind_light():
    wind = load("mild-wind-background-noise", "wind background noise 2.wav")
    return [seamless(rms(lp(hp(wind, 80), 3000), -28), 4.0)]


@recipe("Weather.Wind.Strong", "Weather/WindStrong", 2, ["wind1"])
def _wind_strong():
    left = mono(load("wind1", "wind1.wav"))
    right = mono(load("wind1", "wind3.wav"))
    both = np.concatenate([left, right], axis=0)
    return [seamless(rms(hp(both, 40), -18), 4.0)]


# --- Magic -----------------------------------------------------------------------------------

def _rumble_bed():
    return load("rumble-fx", "rumble.wav")


@recipe("Spell.Terraform.Cast", "Magic/Terraform/Cast", 1, ["earth-element-magic-spell", "earthquake-and-open-sesame", "air-whoosh", "rumble-fx"])
def _terra_cast():
    earth = load("earth-element-magic-spell", "Earth Element Magic Spell_0.flac")
    shake = load("earthquake-and-open-sesame", "shake.flac")
    air = lp(sec(load("air-whoosh", "whoosh2_0.wav"), 0.5, 1.6), 3000)
    out = []
    for k, r in enumerate((0.85, 0.75, 0.95, 0.8, 0.7)):
        groan = lp(pitch(sec(shake, 0.3 * k, 1.8), r), 900)
        out.append(shot(mix((pitch(earth, r + 0.1), 0), (fade(groan, 0.3, 0.6), -4), (fade(air, 0.4, 0.5), -10, 0.1)), fout=0.4))
    return out


@recipe("Spell.Terraform.Loop", "Magic/Terraform/Loop", 1, ["earthquake-and-open-sesame", "rumble-fx", "moving-boulder"])
def _terra_loop():
    shake = fit(lp(load("earthquake-and-open-sesame", "shake.flac"), 2500), 14)
    rumble = fit(bp(_rumble_bed(), 60, 600), 14)
    scrape = load("moving-boulder", "move_boulder_0.ogg")
    grind = mix(*[(lp(pitch(scrape, 0.6 + 0.08 * (k % 3)), 2000), -6, 0.9 * k) for k in range(15)])
    return [seamless(rms(mix((shake, 0), (rumble, -3), (fit(grind, 14), -5)), -18), 1.0)]


@recipe("Spell.Terraform.Rumble", "Magic/Terraform/Rumble", 1, ["rumble-fx"])
def _terra_rumble():
    deep = lp(pitch(_rumble_bed(), 0.7), 140, order=6)
    return [seamless(rms(hp(deep, 25), -16), 1.0)]


@recipe("Spell.Terraform.Release", "Magic/Terraform/Release", 1, ["75-cc0-breaking-falling-hit-sfx", "cave-in"])
def _terra_release():
    cave = load("cave-in", "cave_in_-_starninjas_0.ogg")
    out = []
    for k, n in enumerate(("bfh1_rock_falling_01.ogg", "bfh1_rock_falling_02.ogg", "bfh1_rock_falling_04.ogg", "bfh1_rock_falling_06.ogg", "bfh1_rock_falling_08.ogg")):
        try:
            pebbles = load("75-cc0-breaking-falling-hit-sfx", n)
        except FileNotFoundError:
            pebbles = load("75-cc0-breaking-falling-hit-sfx", "bfh1_falling_0%d.ogg" % (k + 1))
        dust = lp(sec(cave, 1.5 + 0.4 * k, 1.6), 2500)
        out.append(shot(mix((pebbles, 0), (fade(dust, 0.05, 0.8), -8)), target=-5, fout=0.4))
    return out


@recipe("Spell.Growth.Cast", "Magic/Growth/Cast", 1, ["magic-spell-sfx", "20-rustles-dry-leaves", "air-whoosh"])
def _growth_cast():
    air = lp(sec(load("air-whoosh", "whoosh2_0.wav"), 0.3, 1.5), 4000)
    out = []
    for k, (m, r) in enumerate(((1, 3), (2, 7), (5, 8), (7, 13), (1, 14))):
        magic = lp(load("magic-spell-sfx", "magical_%d%s.ogg" % (m, "_0" if m in (1, 6, 7) else "")), 6000)
        rustle = sec(load("20-rustles-dry-leaves", "rustle%02d.flac" % r), 0, 1.2)
        out.append(shot(mix((fade(air, 0.3, 0.6), -4), (pitch(magic, 0.9 + 0.05 * k), -2, 0.1), (rustle, -8, 0.2)), fout=0.4))
    return out


@recipe("Spell.Growth.Loop", "Magic/Growth/Loop", 1, ["tree-creaking", "20-rustles-dry-leaves"])
def _growth_loop():
    creak = load("tree-creaking", "tree_creak.flac")
    rustles = [load("20-rustles-dry-leaves", "rustle%02d.flac" % i) for i in (1, 4, 6, 13, 3, 8)]
    bed = mix((fit(creak, 12), 0), *[(r, -9, 1.9 * k) for k, r in enumerate(rustles)])
    return [seamless(rms(fit(bed, 13), -22), 1.0)]


@recipe("Spell.Growth.Release", "Magic/Growth/Release", 1, ["20-rustles-dry-leaves", "air-whoosh"])
def _growth_release():
    exhale = lp(sec(load("air-whoosh", "whoosh2_0.wav"), 2.5, 1.4), 2500)
    return [shot(mix((load("20-rustles-dry-leaves", "rustle%02d.flac" % i), 0), (fade(exhale, 0.05, 0.9), -8)), target=-6, fout=0.5)
            for i in (7, 10, 12, 15, 19)]


@recipe("Spell.Growth.Clear", "Magic/Growth/Clear", 1, ["20-rustles-dry-leaves", "80-cc0-rpg-sfx", "air-whoosh"])
def _growth_clear():
    rush = lp(reverse(sec(load("air-whoosh", "whoosh2_0.wav"), 0.5, 1.5)), 5000)
    out = []
    for k, (r, f) in enumerate(((3, 3), (7, 4), (13, 5), (8, 6), (14, 3))):
        crackle = hp(load("80-cc0-rpg-sfx", "spell_fire_0%d.ogg" % f), 1500)
        out.append(shot(mix((load("20-rustles-dry-leaves", "rustle%02d.flac" % r), 0), (peak(crackle, -6), -4, 0.05), (rush, -8)), fout=0.4))
    return out


def _magic(m):
    return load("magic-spell-sfx", "magical_%d%s.ogg" % (m, "_0" if m in (1, 6, 7) else ""))


@recipe("Spell.Conjure.Place", "Magic/Conjure/Place", 1, ["magic-spell-sfx", "100-cc0-sfx-2", "teleport-spell"])
def _conjure_place():
    pop = load("100-cc0-sfx-2", "sfx100v2_air_03.ogg")
    tele = load("teleport-spell", "teleport.wav")
    out = []
    for k, (m, r) in enumerate(((3, 1.1), (1, 1.2), (5, 1.0), (2, 1.15), (3, 0.95), (7, 1.25))):
        implode = reverse(fade(sec(pitch(tele, 1.4), 0, 0.35), 0.002, 0.2))
        out.append(shot(mix((implode, -6), (pop, 0, 0.3), (sec(pitch(_magic(m), r), 0, 0.9), -6, 0.3)), fout=0.3))
    return out


@recipe("Spell.Conjure.Dismiss", "Magic/Conjure/Dismiss", 1, ["magic-spell-sfx"])
def _conjure_dismiss():
    return [shot(fade(reverse(pitch(_magic(m), r)), 0.05, 0.05), target=-5, fout=0.15) for m, r in ((1, 1.0), (3, 1.1), (4, 0.95), (5, 1.05), (7, 1.0))]


def _whoosh_parts():
    w = load("air-whoosh", "whoosh2_0.wav")
    return events(w, 4, 1.0, min_gap=1.1)


@recipe("Spell.Levitate.Grab", "Magic/Levitate/Grab", 1, ["air-whoosh", "swishes-sound-pack"])
def _lev_grab():
    parts = _whoosh_parts()
    out = []
    for k in range(5):
        rise = reverse(fade(parts[k % len(parts)], 0.01, 0.5))
        swish = pitch(load("swishes-sound-pack", "swish-%d.wav" % (k + 3)), 0.6)
        out.append(shot(mix((rise, 0), (swish, -6, rise.shape[1] / SR - 0.08)), fout=0.15))
    return out


@recipe("Spell.Levitate.Loop", "Magic/Levitate/Loop", 1, ["wind-whoosh-loop", "mild-wind-background-noise"])
def _lev_loop():
    swirl = fit(load("wind-whoosh-loop", "wind woosh loop.ogg"), 12)
    hum = fit(bp(load("mild-wind-background-noise", "wind background noise 2.wav"), 150, 900), 12)
    return [seamless(rms(mix((swirl, 0), (hum, -6)), -22), 1.0)]


@recipe("Spell.Levitate.Release", "Magic/Levitate/Release", 1, ["air-whoosh"])
def _lev_release():
    parts = _whoosh_parts()
    return [shot(lp(pitch(parts[k % len(parts)], 0.85 - 0.05 * k), 5000 - 500 * k), fout=0.4) for k in range(5)]


@recipe("Spell.Summon.Cast", "Magic/Summon/Cast", 1, ["magic-spell-sfx", "rumble-fx", "air-whoosh"])
def _summon_cast():
    out = []
    for k, (m, r) in enumerate(((4, 0.6), (1, 0.55), (4, 0.7))):
        swell = fade(lp(sec(_rumble_bed(), 2 + 3 * k, 2.0), 300), 1.2, 0.3)
        air = fade(lp(sec(load("air-whoosh", "whoosh2_0.wav"), 0.2, 2.0), 2500), 1.0, 0.3)
        out.append(shot(mix((swell, 0), (air, -6), (pitch(_magic(m), r), -4, 0.2)), fout=0.3))
    return out


@recipe("Spell.Summon.Impact", "Magic/Summon/Impact", 1, ["moving-boulder", "75-cc0-breaking-falling-hit-sfx", "earthquake-and-open-sesame", "100-cc0-sfx-2"])
def _summon_impact():
    thud = load("moving-boulder", "boulder_drop_0.ogg")
    shake = load("earthquake-and-open-sesame", "shake.flac")
    out = []
    for k, (r, wood) in enumerate(((0.45, "sfx100v2_wood_hit_01.ogg"), (0.4, "sfx100v2_wood_hit_02.ogg"), (0.5, "sfx100v2_wood_hit_03.ogg"))):
        boom = pitch(thud, r)
        timber = pitch(load("100-cc0-sfx-2", wood), 0.7)
        tail = fade(lp(sec(shake, 0.5 * k, 2.2), 600), 0.01, 1.2)
        out.append(shot(mix((boom, 0), (timber, -6, 0.01), (tail, -5, 0.05)), target=-1.5, fout=0.6))
    return out


@recipe("Spell.Summon.Echo", "Magic/Summon/Echo", 1, ["moving-boulder", "earthquake-and-open-sesame"])
def _summon_echo():
    thud = load("moving-boulder", "boulder_drop_0.ogg")
    shake = load("earthquake-and-open-sesame", "shake.flac")
    out = []
    for k, r in enumerate((0.45, 0.4, 0.5)):
        far = lp(mix((pitch(thud, r), 0), (fade(sec(shake, 0.3 * k, 1.5), 0.01, 1.0), -6)), 700)
        out.append(shot(echo(far, [(0.45 + 0.05 * k, -6), (1.1, -11), (1.9, -16), (2.8, -21)], 900), target=-6, fin=0.05, fout=1.0))
    return out


@recipe("Spell.Blink.Depart", "Magic/Blink/Depart", 1, ["teleport-spell", "air-whoosh"])
def _blink_depart():
    tele = load("teleport-spell", "teleport.wav")
    parts = _whoosh_parts()
    out = []
    for k in range(5):
        rush = reverse(fade(sec(pitch(parts[k % len(parts)], 1.4), 0, 0.5), 0.005, 0.3))
        out.append(shot(mix((rush, 0), (sec(pitch(tele, 1.1 + 0.05 * k), 0, 0.5), -6, rush.shape[1] / SR - 0.1)), fout=0.15))
    return out


@recipe("Spell.Blink.Arrive", "Magic/Blink/Arrive", 1, ["teleport-spell", "air-whoosh", "100-cc0-sfx-2"])
def _blink_arrive():
    tele = load("teleport-spell", "teleport.wav")
    pop = load("100-cc0-sfx-2", "sfx100v2_air_02.ogg")
    parts = _whoosh_parts()
    out = []
    for k in range(5):
        burst = fade(sec(pitch(parts[(k + 2) % len(parts)], 1.3), 0, 0.6), 0.002, 0.35)
        out.append(shot(mix((pop, -4), (burst, 0, 0.02), (sec(pitch(tele, 1.0 + 0.06 * k), 0.4, 0.6), -8, 0.05)), fout=0.25))
    return out


@recipe("Spell.Fizzle", "Magic/Fizzle", 1, ["80-cc0-rpg-sfx", "magic-spell-sfx"])
def _fizzle():
    out = []
    for k, (f, m) in enumerate(((1, 6), (2, 7), (3, 6), (4, 2), (5, 7))):
        sputter = peak(load("80-cc0-rpg-sfx", "spell_fire_0%d.ogg" % f), -6)
        falling = fade(reverse(pitch(_magic(m), 0.7)), 0.05, 0.5)
        out.append(shot(mix((sputter, 0), (lp(falling, 3000), -10, 0.1)), target=-6, fout=0.5))
    return out


@recipe("Puzzle.Mechanism", "Puzzle/Mechanism", 1, ["stone-door", "moving-boulder", "100-cc0-sfx-2", "80-cc0-rpg-sfx"])
def _mechanism():
    door = load("stone-door", "stone_door.ogg")
    scrape = load("moving-boulder", "move_boulder_0.ogg")
    out = []
    for k in range(5):
        grind = sec(pitch(door, 0.85 + 0.06 * k), 0.1 * k, 1.0)
        click = load("80-cc0-rpg-sfx", "lock_0%d.ogg" % (k % 3 + 1))
        out.append(shot(mix((fade(grind, 0.02, 0.2), 0), (lp(pitch(scrape, 0.7), 2500), -8, 0.1), (lp(click, 5000), -6, 0.95)), fout=0.2))
    return out


@recipe("Puzzle.Activate", "Puzzle/Activate", 1, ["magic-spell-sfx", "air-whoosh"])
def _activate():
    breath = lp(sec(load("air-whoosh", "whoosh2_0.wav"), 0.6, 1.4), 3000)
    return [shot(mix((pitch(_magic(m), r), 0), (fade(breath, 0.2, 0.6), -12)), target=-4, fout=0.5) for m, r in ((1, 0.8), (2, 0.85), (5, 0.75), (7, 0.9))]


@recipe("Puzzle.Fail", "Puzzle/Fail", 1, ["magic-spell-sfx", "80-cc0-rpg-sfx"])
def _fail():
    out = []
    for k, (m, r) in enumerate(((4, 0.6), (3, 0.55), (1, 0.65))):
        fall = lp(pitch(_magic(m), r), 2500)
        gutter = peak(load("80-cc0-rpg-sfx", "spell_fire_0%d.ogg" % (k + 5)), -8)
        out.append(shot(mix((fall, 0), (gutter, -8, 0.4)), target=-5, fout=0.8))
    return out


@recipe("Puzzle.Solve", "Puzzle/Solve", 1, ["stone-door", "magic-spell-sfx", "rumble-fx"])
def _solve():
    door = load("stone-door", "stone_door.ogg")
    out = []
    for k, (m, r) in enumerate(((4, 0.8), (1, 0.7), (4, 0.9))):
        release = mix((pitch(door, 0.7 + 0.05 * k), 0), (fade(lp(sec(_rumble_bed(), 4 * k, 2.0), 250), 0.05, 1.0), -4))
        swell = fade(pitch(_magic(m), r), 0.6, 0.6)
        out.append(shot(mix((release, 0), (swell, -3, 0.6)), target=-2, fout=0.8))
    return out


@recipe("Music.Explore.Day", "Music/ExploreDay", 2, ["medieval-exploration"])
def _music_day():
    return [seamless(rms(load("medieval-exploration", "Exploration_0.mp3"), -20), 6.0)]


@recipe("Music.Explore.Night", "Music/ExploreNight", 2, ["fantasy-rising-moon"])
def _music_night():
    return [seamless(rms(load("fantasy-rising-moon", "Rising_Moon_0.mp3"), -21), 6.0)]

# ------------------------------------------------------------------ main

def write_credits(built):
    used = {}
    for event in built:
        for sid in R[event][2]:
            used.setdefault(sid, []).append(event)
    lines = ["# Audio credits", "",
             "Sounds in `SourceAssets/Audio/` are built by `Tools/build_audio.py` from these recordings. "
             "All are CC0 (public domain, no attribution required) except the tawny owl, which is CC BY 4.0 and "
             "must be credited in the game's credits as written below. The recordings were trimmed, levelled, filtered, "
             "layered and looped; nothing was synthesised.", "",
             "| Source | Author | Licence | Used for |", "|---|---|---|---|"]
    for sid in sorted(used):
        page, author, licence, _urls = SOURCES[sid]
        lines.append("| [{}]({}) | {} | {} | {} |".format(sid, page, author, licence, ", ".join("`%s`" % e for e in sorted(used[sid]))))
    lines += ["", "Credit line for the owl (CC BY 4.0): \"Tawny owl calling at night in Tuntorp, Brastad, Sweden\" by W.carter, "
              "Wikimedia Commons, https://creativecommons.org/licenses/by/4.0/ - cut into single calls and filtered.", ""]
    with open(CREDITS, "w", encoding="utf-8", newline="\r\n") as handle:
        handle.write("\n".join(lines))
    # A plain copy staged next to the packaged game (DirectoriesToAlwaysStageAsNonUFS in DefaultGame.ini).
    os.makedirs(os.path.dirname(GAME_CREDITS), exist_ok=True)
    with open(GAME_CREDITS, "w", encoding="utf-8", newline="\r\n") as handle:
        handle.write("Arcane Realms: The Worldweaver - audio credits\n\n")
        for sid in sorted(used):
            page, author, licence, _urls = SOURCES[sid]
            handle.write("{} by {} ({}): {}\n".format(sid, author, licence, page))
        handle.write("\n" + lines[-2] + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--only", nargs="*", help="build only these events")
    parser.add_argument("--report", help="write a JSON summary (files, lengths, levels) here")
    args = parser.parse_args()
    events_wanted = args.only or sorted(R)
    needed = {sid for e in events_wanted for sid in R[e][2]}
    download_sources(needed)
    summary = {}
    for event in events_wanted:
        folder, ch, _sources, build = R[event]
        target = os.path.join(OUT, *folder.split("/"))
        if os.path.isdir(target):
            for old in os.listdir(target):
                if old.startswith("cc_") and old.endswith(".wav"):
                    os.remove(os.path.join(target, old))
        sounds = build()
        files = []
        for i, x in enumerate(sounds):
            path = write(folder, "cc_%s_%02d" % (event.replace(".", "_").lower(), i + 1), x, ch)
            m = mono(x)
            files.append({"file": os.path.relpath(path, ROOT).replace(os.sep, "/"), "seconds": round(x.shape[1] / SR, 2),
                          "peak_db": round(20 * np.log10(np.abs(m).max() + 1e-9), 1), "rms_db": round(10 * np.log10((m ** 2).mean() + 1e-12), 1)})
        summary[event] = files
        print("{:<26} {:>2} file(s) {}".format(event, len(files), ", ".join("%.1fs" % f["seconds"] for f in files)))
    write_credits(sorted(R))
    if args.report:
        with open(args.report, "w") as handle:
            json.dump(summary, handle, indent=1)


if __name__ == "__main__":
    sys.exit(main())
