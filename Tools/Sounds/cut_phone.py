"""Cuts the phone in Hasan's pocket into the file that the game plays (Art/Sounds). See Art/Sounds/README.md.

Usage: python cut_phone.py <folder with the recordings as 44.1 kHz mono WAV, named by their number on freesound.org> <folder for the result>
Needs numpy and scipy.
"""

import os
import sys

from cut_people import ends, take
from cut_tyres import without, write

# Two short ones: a message
write(os.path.join(sys.argv[2], "Buzz.wav"), ends(without(take(515295, 0.12, 1.06), 90.0), 0.02), 0.6)
