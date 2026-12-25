"""Cuts the jet of a broken hydrant into the file that the game plays (Art/Sounds). See Art/Sounds/README.md.

Usage: python cut_water.py <folder with the recordings as 44.1 kHz mono WAV, named by their number on freesound.org> <folder for the result>
Needs numpy and scipy.
"""

import os
import sys

from cut_people import take, tuned
from cut_tyres import loop, soft, without, write

TO = sys.argv[2]

# The hissing spray, and under it the same hose in a bucket at half speed: that sounds like much more water
spray = without(take(452663, 8.0, 14.5), 90.0)
deep = without(tuned(take(452663, 54.6, 57.9), 0.5), 45.0)
long = min(len(spray), len(deep))
write(os.path.join(TO, "WaterJet.wav"), soft(loop(0.45 * spray[:long] + deep[:long], 0.7)), 0.8)
