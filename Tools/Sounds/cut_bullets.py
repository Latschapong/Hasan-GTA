"""Cuts the recordings of bullets that hit something into the files that the game plays (Art/Sounds). See Art/Sounds/README.md.

Usage: python cut_bullets.py <folder with the recordings as 44.1 kHz mono WAV, named by their number on freesound.org> <folder for the result>
Needs numpy and scipy.
"""

from cut_people import save, take, tuned

HIGHER = (0.88, 1.0, 1.16)

save("HitStone", [tuned(take(513693, 0.035, 0.4), f) for f in HIGHER], 0.8, 90.0)
save("HitWood", [tuned(take(319226, 0.15, 0.38), f) for f in HIGHER], 0.85, 90.0)
save("HitSoil", [tuned(take(319222, 0.27, 0.6), f) for f in HIGHER], 0.85, 60.0)
save("Ricochet", [take(30932, start, end) for start, end in ((0.015, 0.5), (0.95, 1.5), (1.59, 2.34))], 0.6, 200.0)
