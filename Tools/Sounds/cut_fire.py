"""Cuts burning petrol, and the moment it catches fire, into the files that the game plays (Art/Sounds). See Art/Sounds/README.md.

Usage: python cut_fire.py <folder with the recordings as 44.1 kHz mono WAV, named by their number on freesound.org> <folder for the result>
Needs numpy and scipy.
"""

import os
import sys

from cut_people import ends, take
from cut_tyres import loop, soft, without, write

TO = sys.argv[2]

write(os.path.join(TO, "Fire.wav"), soft(loop(without(take(249418, 0.5, 8.5), 60.0), 0.6)), 0.8)
write(os.path.join(TO, "Ignite.wav"), ends(without(take(244926), 45.0), 0.01, 0.6), 0.9)
