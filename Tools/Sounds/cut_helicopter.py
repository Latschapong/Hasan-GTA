"""Cuts one round of the police helicopter into the file that the game plays (Art/Sounds). See Art/Sounds/README.md.

Usage: python cut_helicopter.py <folder with the recordings as 44.1 kHz mono WAV, named by their number on freesound.org> <folder for the result>
Needs numpy and scipy.
"""

import os
import sys

from cut_people import take
from cut_tyres import even, loop, soft, without, write

# It circles over a town. This piece is the most even one, with the least of anything else in it
START, LENGTH, OVERLAP = 39.5, 7.0, 0.8

sound = without(take(123341, START, START + LENGTH + OVERLAP), 45.0, 9000.0)
write(os.path.join(sys.argv[2], "Helicopter.wav"), soft(loop(even(sound, 1.2), OVERLAP)), 0.8)
