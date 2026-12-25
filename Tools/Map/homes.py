"""Finds houses with a flat to buy: a front door in the picture of the ground floor (Tools/Blender/facades.py), flat ground
before it, and beside the road an empty parking space for Hasan's car.

Run after street.py. Prints the lines for AIslandMap::PutPlots in IslandMap.cpp."""
import pickle

import numpy as np

from cashmachines import is_inside
from regions import DATA, PLACES, in_pad, in_plots, sample
from street import CAR, PARKING, Surface

TOWNS = ("Dietikon", "Schlieren", "Altstetten", "Oerlikon", "Langstrasse", "Seefeld", "Niederdorf", "Zürichberg", "Luzern", "Winterthur Altstadt",
         "Goldküste: Zollikon", "Goldküste: Küsnacht", "Goldküste: Erlenbach")
FLOOR, WINDOW = 3.1, 3.2    # as in IslandMesher.cpp
OUT = (.1, .7, 1.4, 2.2)    # flat this far out of the door ...
SIDE = (-.8, 0, .8)         # ... and so far beside it


def mix(v):
    v = (v ^ v >> 16) * 0x7feb352d & 0xFFFFFFFF
    v = (v ^ v >> 15) * 0x846ca68b & 0xFFFFFFFF
    return v ^ v >> 16


def shift_of(house):
    """By how many windows the picture of the house with this number is shifted, as in AddBuilding of IslandMesher.cpp."""
    return int((mix((house * 73856093 ^ 4 * 19349663) & 0xFFFFFFFF) & 0xFFFF) / 65535 * 4)


def doors(house, number):
    """The painted front doors: place on the wall, and the way out."""
    if house[9] > 2 or round(house[6] / FLOOR) < 3:
        return
    u = np.array([np.cos(house[3]), np.sin(house[3])])
    v = np.array([-u[1], u[0]])
    corners = [house[:2] + u * house[4] / 2 * a + v * house[5] / 2 * b for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    for k, out in enumerate((-v, u, v, -u)):
        a, b = corners[k], corners[(k + 1) % 4]
        count = max(1, int(np.floor(np.hypot(*(b - a)) / WINDOW + .5)))
        for j in range(count):
            if (shift_of(number) + j) % 4 == 3:
                yield a + (b - a) * (j + .5) / count, out


def find(place, surface, ground, houses, trees, things, count=3):
    middle, reach = np.array(place[1:3]), place[3]
    numbers = np.flatnonzero(np.hypot(*(houses[:, :2] - middle).T) < reach + 40)
    near = houses[numbers]
    spaces, cars = things[things[:, 5] == PARKING], things[things[:, 5] == CAR]
    spaces = spaces[np.hypot(*(spaces[:, :2] - middle).T) < reach]
    spaces = [s for s in spaces if np.hypot(*(cars[:, :2] - s[:2]).T).min() > 2.5]
    found = []
    for i, house in enumerate(near):
        if in_pad(*house[:2], 20) or in_plots(*house[:2], 20):
            continue
        for door, out in doors(house, int(numbers[i])):
            along = np.array([-out[1], out[0]])
            space = min(spaces, key=lambda s: np.hypot(*(s[:2] - door)), default=None)
            if space is None or not 3 < (space[:2] - door) @ out < 22 or np.hypot(*(space[:2] - door)) > 26:
                continue
            q = np.array([door + out * o + along * a for o in OUT for a in SIDE])
            bare = sample(ground, q[:, 0], q[:, 1])
            kind, z = surface.ask(q, np.full(len(q), house[2]))
            z = np.where(kind < 0, bare, z)
            if np.isin(kind, (0, 2, 3)).any() or np.ptp(z) > .2 or abs(z[1] - space[2]) > 1.5 or abs(z[1] - house[2]) > .25:
                continue
            step = door + out * 1.1
            if np.hypot(*(things[:, :2] - step).T).min() < 1.7 or np.hypot(*(trees[:, :2] - step).T).min() < 1.7:
                continue
            if any(is_inside(step + out, other, 1.0) for k, other in enumerate(near) if k != i):
                continue
            score = np.hypot(*(space[:2] - door)) + np.ptp(z) * 40
            found.append((score, *door, z[1], *out, *space[:4], np.ptp(z), house[9]))
    found.sort()
    best = []
    for one in found:
        if all(np.hypot(one[1] - o[1], one[2] - o[2]) > 40 for o in best):
            best.append(one)
    return best[:count]


if __name__ == "__main__":
    with open(f"{DATA}/surfaces.pkl", "rb") as f:
        surface_ = Surface(pickle.load(f)["tiles"])
    built = np.load(f"{DATA}/buildings.npz", allow_pickle=True)
    street_ = np.load(f"{DATA}/street.npz")["things"]
    ground_ = np.load(f"{DATA}/ground2.npy")
    for place_ in PLACES:
        for one_ in (find(place_, surface_, ground_, built["buildings"], built["trees"], street_) if place_[0] in TOWNS else ()):
            # door, the way out of it, parking space (its yaw in map radians) | how uneven the ground is, kind of house
            print("\t\t{ %.2f, %.2f, %.2f, %.3f, %.3f, %.2f, %.2f, %.2f, %.3f },   // %s | %.2f %d" % (*one_[1:10], place_[0], *one_[10:]))
