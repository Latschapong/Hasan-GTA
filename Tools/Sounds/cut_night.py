"""Cuts what one hears in a house at night into the files that the game plays (Art/Sounds). See Art/Sounds/README.md.

Usage: python cut_night.py <folder with the recordings as 44.1 kHz mono WAV, named by their number on freesound.org> <folder for the result>
Needs numpy and scipy.
"""

from cut_people import save, take

# A rubber duck under a shoe
save("Squeak", [take(468443), take(201285, 1.57, 1.95), take(201285, 0.33, 0.66)], 0.7, 200.0)
# Breathing in, and out
save("Snore", [take(432994, start, end) for start, end in ((0.35, 2.1), (6.15, 8.15), (13.25, 15.55))], 0.6, 60.0)
