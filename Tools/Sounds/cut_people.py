"""Cuts the recordings of blows, falls and screams into the files that the game plays (Art/Sounds). See Art/Sounds/README.md for where they come from.

Usage: python cut_people.py <folder with the recordings as 44.1 kHz mono WAV, named by their number on freesound.org> <folder for the result>
Needs numpy and scipy.
"""

import glob
import os
import sys

import numpy as np

from cut_tyres import RATE, read, without, write

FROM, TO = sys.argv[1:3]


def take(number, start=0.0, end=None):
    sound = read(glob.glob(os.path.join(FROM, f"{number}*.wav"))[0])
    return sound[int(start * RATE) : None if end is None else int(end * RATE)].copy()


def tuned(sound, factor):
    """Played faster (higher) or slower (deeper)."""
    return np.interp(np.arange(0, len(sound) - 1, factor), np.arange(len(sound)), sound)


def ends(sound, begin=0.003, fade=0.08):
    """No click at the start, and it dies away at the end."""
    size, last = int(begin * RATE), min(len(sound) // 2, int(fade * RATE))
    sound[:size] *= np.linspace(0, 1, size)
    sound[-last:] *= np.linspace(1, 0, last) ** 1.5
    return sound


def mix(*sounds):
    """Together. Each one is as loud as it is given: see loud()."""
    result = np.zeros(max(len(sound) for sound in sounds))
    for sound in sounds:
        result[: len(sound)] += sound
    return result


def loud(sound, peak=1.0):
    return sound / np.abs(sound).max() * peak


def save(name, versions, peak, low=50.0):
    for index, sound in enumerate(versions, 1):
        write(os.path.join(TO, f"{name}{index}.wav"), ends(without(sound, low)), peak)


def main():
    punches = [take(503277, at, at + 0.42) for at in (0.42, 1.98, 3.52, 5.02)]
    save("Punch", punches[:3], 0.8)
    save("PunchHeavy", [mix(loud(tuned(p, 0.78)), loud(take(504626, 0.42, 0.8), 0.6)) for p in (punches[3], punches[0], punches[1])], 0.95)
    pipe = take(406555)
    save("ToolHit", [mix(loud(tuned(punch, 0.85)), loud(tuned(pipe, factor), 0.35)) for punch, factor in zip(punches, (0.9, 1.0, 1.12))], 0.95)
    save("Swing", [tuned(take(60013), f) for f in (0.85, 1.0, 1.15)], 0.5, 120.0)
    save("Splat", [take(641046), take(649971, 0.2), tuned(take(641046), 0.8)], 0.95)
    save("Flesh", [take(641046, 0.02, 0.24), take(649971, 0.3, 0.55), tuned(take(641046, 0.02, 0.24), 1.25)], 0.7)
    save("Thud", [tuned(take(504626, 0.42, 0.95), f) for f in (0.88, 1.0, 1.1)], 0.85, 35.0)
    save("Crack", [tuned(take(447922), f) for f in (0.92, 1.0, 1.1)], 0.9)
    save("ScreamMale", [take(556976, *part) for part in ((8.1, 8.75), (9.6, 10.4), (11.05, 11.8))], 0.8, 120.0)
    save("PainMale", [tuned(take(413183), f) for f in (0.92, 1.0, 1.06)], 0.7, 100.0)
    save("ScreamFemale", [take(319258, *part) for part in ((1.55, 2.4), (2.6, 3.5), (3.75, 4.5))], 0.8, 150.0)


if __name__ == "__main__":
    main()
