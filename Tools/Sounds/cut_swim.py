"""Cuts splashes, swimming, breath and the world under water into the files that the game plays (Art/Sounds). See Art/Sounds/README.md.

Usage: python cut_swim.py <folder with the recordings as 44.1 kHz mono WAV, named by their number on freesound.org> <folder for the result>
Needs numpy and scipy.
"""

import os
import sys

from cut_people import loud, mix, save, take, tuned
from cut_tyres import even, loop, soft, without, write

splash = take(260131, 0.95, 3.6)
save("Splash", [tuned(splash, factor) for factor in (0.86, 1.0, 1.12)], 0.95, 40.0)

strokes = [take(260131, *part) for part in ((4.3, 5.3), (7.8, 8.8), (12.75, 13.75))]
paddle = take(316585, 0.1, 1.2)
save("Stroke", [mix(loud(stroke), loud(tuned(paddle, factor), 0.35)) for stroke, factor in zip(strokes, (0.85, 1.0, 1.1))], 0.6, 90.0)

save("Gasp", [take(677888, 0.08), take(344407, 0.12), tuned(take(677888, 0.08), 0.9)], 0.7, 120.0)

deep = without(take(366159, 5.0, 17.0), 40.0, 1500.0)
write(os.path.join(sys.argv[2], "Underwater.wav"), soft(loop(even(deep, 0.7), 1.0)), 0.6)
