"""Cuts bicycle bell, freewheel, crash and the motor of the electric scooter into the files that the game plays (Art/Sounds). See Art/Sounds/README.md.

Usage: python cut_velo.py <folder with the recordings as 44.1 kHz mono WAV, named by their number on freesound.org> <folder for the result>
Needs numpy and scipy.
"""

import os
import sys

import numpy as np

from cut_people import loud, save, take, tuned
from cut_tyres import RATE, even, loop, soft, without, write

bell = take(701038, 0.0, 1.9)
save("Bell", [bell, tuned(bell, 1.03), tuned(bell, 0.97)], 0.75, 300.0)

crash = take(534159)
save("VeloCrash", [crash, tuned(crash, 0.88), tuned(crash, 1.12)], 0.9, 90.0)

# The recorded wheel turns slowly: its clicks, one by one, set closer together. Sixteen in a second
wheel = without(take(218300), 500.0)
size, step = int(0.05 * RATE), RATE // 16
clicks, at = [], 0
while at < len(wheel) - size and len(clicks) < 16:
    if abs(wheel[at]) > 0.03:
        clicks.append(loud(wheel[max(0, at - 60) : at - 60 + size]))
        at += int(0.12 * RATE)
    at += 1
print(len(clicks), "clicks")
ring = np.zeros(step * len(clicks))
for index, click in enumerate(clicks):
    for offset, value in enumerate(click * np.linspace(1.0, 0.0, len(click))):
        ring[(index * step + offset) % len(ring)] += value * (1.0 if index % 2 else 0.85)
write(os.path.join(sys.argv[2], "Freewheel.wav"), ring, 0.8)

motor = without(take(414060, 20.0, 30.0), 160.0, 7000.0)
write(os.path.join(sys.argv[2], "ScooterMotor.wav"), soft(loop(even(motor, 0.6), 0.8)), 0.6)
