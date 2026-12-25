"""Cuts one round of a police horn (low, high) into the file that the game plays (Art/Sounds). See Art/Sounds/README.md.

Usage: python cut_siren.py <folder with the recordings as 44.1 kHz mono WAV, named by their number on freesound.org> <folder for the result>
Needs numpy and scipy.
"""

import os
import sys

from cut_people import take
from cut_tyres import loop, soft, without, write

TO = sys.argv[2]

write(os.path.join(TO, "Siren.wav"), soft(loop(without(take(581381, 0.72, 2.22), 180.0), 0.04)), 0.8)
