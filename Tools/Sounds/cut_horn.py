"""Cuts the horn, the engine that does not want to start and the sparks into the files that the game plays (Art/Sounds). See Art/Sounds/README.md.

Usage: python cut_horn.py <folder with the recordings as 44.1 kHz mono WAV, named by their number on freesound.org> <folder for the result>
Needs numpy and scipy.
"""

import os
import sys

import numpy as np

from cut_people import ends, take, tuned
from cut_tyres import RATE, loop, without, write

TO = sys.argv[2]


def save(name, sound, peak, low=60.0):
    write(os.path.join(TO, f"{name}.wav"), without(sound, low), peak)


save("Horn", loop(take(349922, 2.56, 2.86), 0.08), 0.8, 150.0)
for index, part in enumerate(((0.28, 2.0), (15.08, 16.6), (20.28, 21.8)), 1):
    save(f"EngineCough{index}", ends(take(478593, *part), 0.01, 0.25), 0.8)
    save(f"Zap{index}", ends(tuned(take(512471), 0.8 + 0.2 * index), 0.002, 0.05), 0.6, 200.0)
