"""Cuts what one hears at the kebab stand into the files that the game plays (Art/Sounds). See Art/Sounds/README.md.

Usage: python cut_kebab.py <folder with the recordings as 44.1 kHz mono WAV, named by their number on freesound.org> <folder for the result>
Needs numpy and scipy.
"""

from cut_people import save, take

# A mouth full of something crispy: three bites
save("Bite", [take(527780, start, end) for start, end in ((0.45, 1.15), (1.2, 1.75), (2.0, 2.75))], 0.55, 80.0)
# Meat that is too close to the fire, about as long as the cook needs
save("Sizzle", [take(353124, start, start + 4.2) for start in (1.0, 8.0, 15.0)], 0.35, 120.0)
