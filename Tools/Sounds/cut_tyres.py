"""Cuts the recordings of real tyres into the files that the game plays (Art/Sounds). See Art/Sounds/README.md for where they come from.

Usage: python cut_tyres.py <folder with the recordings as 44.1 kHz mono WAV> <folder for the result>
Needs numpy and scipy.
"""

import sys
import wave

import numpy as np
from scipy.signal import butter, oaconvolve, sosfiltfilt

RATE = 44100


def read(path):
    with wave.open(path) as file:
        return np.frombuffer(file.readframes(-1), "<i2").astype(float) / 32768.0


def write(path, sound, peak):
    sound = sound / np.abs(sound).max() * peak
    with wave.open(path, "wb") as file:
        file.setnchannels(1)
        file.setsampwidth(2)
        file.setframerate(RATE)
        file.writeframes((sound * 32767.0).astype("<i2").tobytes())
    print(f"{path}: {len(sound) / RATE:.2f} s")


def without(sound, below, above=15000.0):
    """Takes out the engine, the wind and the hiss."""
    return sosfiltfilt(butter(3, [below, above], "bandpass", fs=RATE, output="sos"), sound)


def even(sound, seconds=0.35):
    """The car drives past the microphone, but the game has its own volume: the same loudness everywhere."""
    size = int(seconds * RATE)
    window = np.hanning(size) / np.hanning(size).sum()
    padded = np.pad(sound**2, size, mode="reflect")
    loudness = np.sqrt(np.maximum(oaconvolve(padded, window, "same")[size:-size], 0.0))
    return sound / np.maximum(loudness, 0.15 * loudness.max())


def soft(sound):
    """Little stones click against the car: no peaks far above the rest."""
    limit = 3.2 * sound.std()
    return np.tanh(sound / limit) * limit


def loop(sound, seconds):
    """The end fades over into the beginning, so that nobody hears where it starts again."""
    size = int(seconds * RATE)
    part = np.linspace(0.0, np.pi / 2.0, size)
    body = sound[size:].copy()
    body[-size:] = body[-size:] * np.cos(part) + sound[:size] * np.sin(part)
    return body


def cut(sound, start, end):
    return sound[int(start * RATE) : int(end * RATE)]


def main(source, target):
    # A big car in one long hard corner
    corner = read(f"{source}/71739_995351.wav")
    write(f"{target}/TyreSqueal.wav", soft(loop(even(without(cut(corner, 2.8, 13.6), 330.0)), 0.6)), 0.8)

    # Heavy skids from an old film library: rougher and lower
    skids = read(f"{source}/675284_2524442.wav")
    write(f"{target}/TyreSkid.wav", soft(loop(even(without(cut(skids, 33.3, 36.4), 260.0, 9000.0)), 0.5)), 0.8)

    # A tyre that blows out
    burst = cut(read(f"{source}/675292_2524442.wav"), 2.80, 4.40)
    first = np.argmax(np.abs(burst) > 0.05)
    burst = burst[max(0, first - 60) :]
    burst[-8000:] *= np.linspace(1.0, 0.0, 8000)
    write(f"{target}/TyreBurst.wav", burst, 0.95)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
