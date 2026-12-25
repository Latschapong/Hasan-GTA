"""Cuts the engine, the tracks and the gun of the tank into the files that the game plays (Art/Sounds). See Art/Sounds/README.md.

Usage: python cut_tank.py <folder with the recordings as 44.1 kHz mono WAV, named by their number on freesound.org> <folder for the result>
Needs numpy and scipy.
"""

import os
import sys

from cut_people import save, take, tuned
from cut_tyres import even, loop, soft, without, write

OVERLAP = 0.6

engine = without(take(187676, 0.1, 5.5), 32.0, 6500.0)
write(os.path.join(sys.argv[2], "TankEngine.wav"), soft(loop(even(engine, 0.9), OVERLAP)), 0.85)
tracks = without(take(121531, 0.2, 8.6), 180.0, 11000.0)
write(os.path.join(sys.argv[2], "TankTracks.wav"), soft(loop(even(tracks, 0.8), OVERLAP)), 0.7)

shot = take(187767, 0.08, 2.9)
save("Cannon", [tuned(shot, factor) for factor in (0.92, 1.0, 1.07)], 0.95, 28.0)
