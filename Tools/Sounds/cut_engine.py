"""Cuts recordings of real engines into the loops that the car plays (Art/Sounds/Engine*.wav). See Art/Sounds/README.md for where they come from.

The main recording is a four-cylinder engine on a test bench that goes from low revs up to the limit under full load. Each loop is a short part of
it, stretched so that the revs stay exactly the same, and as long as a whole number of engine cycles (one cycle = two turns = four ignitions). So the
game can fade from one loop to the next while they run in step.

Usage: python cut_engine.py <folder with the recordings as 44.1 kHz mono WAV> <folder for the result>
Needs numpy and scipy. Prints the table for EngineSound.cpp.
"""

import sys

import numpy as np
from scipy.ndimage import gaussian_filter1d
from scipy.signal import butter, sosfiltfilt

from cut_tyres import RATE, cut, even, read, soft, write

FIRINGS = 4


def band(sound, below, above):
    return sosfiltfilt(butter(2, [below, above], "bandpass", fs=RATE, output="sos"), sound)


def follow(sound, guide, harmonics, width):
    """How many ignitions there were up to each sample. guide: [(seconds, ignitions per second)], roughly."""
    time = np.arange(len(sound)) / RATE
    rate = np.interp(time, *zip(*guide))
    # First roughly: which rate explains the most of the sound, in every short piece
    size, step = 16384, 2048
    window = np.hanning(size)
    centres, found = [], []
    for start in range(0, len(sound) - size, step):
        spectrum = np.log(np.abs(np.fft.rfft(sound[start : start + size] * window, 4 * size)) + 1e-6)
        middle = rate[start + size // 2]
        tries = middle * np.linspace(1.0 - width, 1.0 + width, 161)
        score = sum(np.interp(tries * number, np.arange(len(spectrum)) * RATE / (4 * size), spectrum) for number in harmonics)
        centres.append(start + size // 2)
        found.append(tries[np.argmax(score)])
    found = np.array(found)
    line = np.array([np.median(found[max(0, i - 4) : i + 5]) for i in range(len(found))])
    rate = np.interp(np.arange(len(sound)), centres, gaussian_filter1d(line, 2.0))
    # Then exactly: the phase of the strong harmonics that is still left. In blocks of 64 samples, that is fine enough
    block = 64
    blocks = len(sound) // block
    middles = (np.arange(blocks) + 0.5) * block
    for smooth in (0.06, 0.03):
        width = smooth * RATE / block
        count = np.cumsum(rate) / RATE
        steps = np.zeros(blocks, complex)
        for number in harmonics:
            turned = (sound * np.exp(-2j * np.pi * number * count))[: blocks * block].reshape(blocks, block).mean(1)
            turned = gaussian_filter1d(turned.real, width) + 1j * gaussian_filter1d(turned.imag, width)
            turned /= np.abs(turned).mean()
            # Each harmonic says how far off the rate is
            steps[1:] += np.abs(turned[1:]) * np.exp(1j * np.angle(turned[1:] * np.conj(turned[:-1])) / number)
        left = np.angle(steps) * RATE / block / (2.0 * np.pi)
        rate = rate + np.interp(np.arange(len(sound)), middles, gaussian_filter1d(left, width))
    return np.cumsum(rate) / RATE


def loop(sound, count, start, end, rate, fade, clean):
    """From the ignition number start to end (both count from the beginning of a cycle), at always the same rate."""
    cycle = RATE * FIRINGS / rate
    first = int(np.ceil(np.interp(start * RATE, np.arange(len(count)), count) / FIRINGS))
    last = int(np.floor(np.interp(end * RATE, np.arange(len(count)), count) / FIRINGS))
    fading = max(1, round(fade * RATE / cycle))
    cycles = last - first - fading
    per = 1024  # samples in a cycle while working on it
    where = np.interp((first + np.arange((last - first) * per) / per) * FIRINGS, count, np.arange(len(count)))
    # 4 points on the curve are exact enough, the highest tones are weak
    base = np.floor(where).astype(int)
    part = where - base
    a, b, c, d = (sound[base + i] for i in (-1, 0, 1, 2))
    flat = b + 0.5 * part * (c - a + part * (2 * a - 5 * b + 4 * c - d + part * (3 * (b - c) + d - a)))
    grid = flat.reshape(last - first, per)
    # What repeats in every cycle is the engine, the rest is the hall and the wind: a bit more of the engine
    kernel = np.exp(-0.5 * (np.arange(-4, 5) / 1.8) ** 2)
    kernel /= kernel.sum()
    padded = np.pad(grid, ((4, 4), (0, 0)), mode="reflect")
    engine = sum(weight * padded[i : i + len(grid)] for i, weight in enumerate(kernel))
    grid = (1.0 - clean) * grid + clean * engine
    flat = grid.ravel()
    body, over = flat[fading * per :].copy(), fading * per
    ramp = np.linspace(0.0, np.pi / 2.0, over)
    body[-over:] = body[-over:] * np.cos(ramp) + flat[:over] * np.sin(ramp)
    length = round(cycles * cycle)
    return np.interp(np.arange(length) * len(body) / length, np.arange(len(body) + 1), np.append(body, body[0])), cycles


def main(source, target):
    table = []

    def keep(name, sound, cycles, peak=0.8):
        write(f"{target}/{name}.wav", soft(even(sound, 0.25)), peak)
        table.append(f'{{ TEXT("{name}"), {cycles * FIRINGS * RATE / len(sound):.2f}f, {cycles} }},')

    # ---- Idling: the deep part from one engine, the ticking and hissing from another, both at the same revs ----
    idle = 26.0
    deep = band(read(f"{source}/273334.wav"), 18.0, 900.0)
    deep, cycles = loop(deep, follow(deep, [(0, 24.6), (36, 24.6)], (1, 2, 3), 0.06), 0.6, 6.4, idle, 0.5, 0.3)
    high = band(read(f"{source}/154758.wav"), 220.0, 9000.0)
    pace = idle / 35.3
    high = np.interp(np.arange(int(8.0 * RATE)) * pace + 12.0 * RATE, np.arange(len(high)), high)
    over = int(0.8 * RATE)
    ramp = np.linspace(0.0, np.pi / 2.0, over)
    piece = high[over : over + len(deep)].copy()
    piece[-over:] = piece[-over:] * np.cos(ramp) + high[:over] * np.sin(ramp)
    keep("EngineIdle", deep / deep.std() + 0.55 * piece / piece.std(), cycles)

    # ---- A little gas ----
    low = band(read(f"{source}/558844.wav"), 35.0, 9000.0)
    low, cycles = loop(low, follow(low, [(0, 48), (7.2, 48)], (1, 2, 3, 4), 0.05), 0.06, 1.05, 48.0, 0.2, 0.2)
    keep("EngineLow", low, cycles)

    # ---- Full gas on the test bench, from 2200 to 7400 turns a minute ----
    bench = band(read(f"{source}/183654.wav"), 45.0, 12000.0)
    count = follow(bench, [(0, 70), (4, 70), (10, 125), (16, 187), (23.2, 252), (36, 252)], (1, 2, 3), 0.12)
    rate = np.gradient(count) * RATE
    for index, (middle, wide) in enumerate(((76.0, 0.13), (100.0, 0.10), (130.0, 0.085), (165.0, 0.075), (205.0, 0.065), (240.0, 0.045))):
        inside = [np.argmax(rate[4 * RATE :] > middle * side) / RATE + 4.0 for side in (1.0 - wide, 1.0 + wide)]
        sound, cycles = loop(bench, count, *inside, middle, 0.3, 0.65)
        print(f"{middle:.0f} ignitions a second: {inside[0]:.2f} to {inside[1]:.2f} s")
        keep(f"EngineFull{index + 1}", sound, cycles)

    # ---- The starter, and the engine that catches ----
    start = band(cut(read(f"{source}/487553.wav"), 1.02, 2.9), 45.0, 9000.0)
    start[:200] *= np.linspace(0.0, 1.0, 200)
    start[-26000:] *= np.cos(np.linspace(0.0, np.pi / 2.0, 26000)) ** 2
    write(f"{target}/EngineStart.wav", start, 0.8)

    print("\n".join(table))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
