"""Cuts the wind of a real skydive and a parachute that opens into the files that the game plays (Art/Sounds). See Art/Sounds/README.md.

Usage: python cut_chute.py <folder with the recordings as 44.1 kHz mono WAV, named by their number on freesound.org> <folder for the result>
Needs numpy and scipy.
"""

import os
import sys

from cut_people import loud, mix, save, take, tuned
from cut_tyres import even, loop, soft, without, write

wind = mix(loud(even(without(take(811077, 40.0, 50.0), 70.0, 6000.0), 0.8), 0.7), loud(without(take(565491, 0.0, 4.7), 60.0, 9000.0), 0.12))
write(os.path.join(sys.argv[2], "Wind.wav"), soft(loop(wind, 1.2)), 0.7)

opening = take(596522, 1.15, 2.9)
flutter = take(596522, 3.2, 4.4)
save("ChuteOpen", [mix(loud(tuned(opening, factor)), loud(tuned(flutter, factor * 0.8), 0.4)) for factor in (0.8, 0.88, 0.96)], 0.95, 60.0)
