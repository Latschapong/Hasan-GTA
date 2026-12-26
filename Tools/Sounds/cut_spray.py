"""Cuts the spray can, and those who get it into the face, into the files that the game plays (Art/Sounds). See Art/Sounds/README.md.

Usage: python cut_spray.py <folder with the recordings as 44.1 kHz mono WAV, named by their number on freesound.org> <folder for the result>
Needs numpy and scipy.
"""

import os
import sys

from cut_people import save, take, tuned
from cut_tyres import loop, soft, without, write

# The nozzle, round and round
write(os.path.join(sys.argv[2], "Spray.wav"), soft(loop(without(take(842753, 24.95, 28.6), 200.0), 0.5)), 0.6)
# The little ball in the can
save("Shake", [take(842753, start, end) for start, end in ((21.05, 22.1), (30.15, 31.65), (0.4, 1.5))], 0.6, 120.0)
# Two at once, a long one, and one that comes from far below
save("Cough", [take(743360), take(369295, 0.45, 1.7), tuned(take(743360), 0.86)], 0.7, 90.0)
