"""Finds a place for a cash machine in the middle of each town: on the pavement, with its back to a wall and nothing in front of it.

Run after street.py. Prints the lines for AIslandMap::PutPlots in IslandMap.cpp."""
import pickle

import numpy as np

from regions import DATA, PLACES
from street import Surface

TOWNS = ("Zürich HB", "Paradeplatz", "Langstrasse", "Hardbrücke", "Seefeld", "Oerlikon", "Altstetten", "Winterthur HB",
         "Winterthur Altstadt", "Luzern", "Kriens", "Schlieren")
DEEP = 1.02          # from the wall to its front
SIDE = (-.65, 0, .65)
PAVEMENT = 1


def is_inside(q, house, more):
    c, s = np.cos(house[3]), np.sin(house[3])
    d = q - house[:2]
    return abs(d @ (c, s)) < house[4] / 2 + more and abs(d @ (-s, c)) < house[5] / 2 + more


def find(place, surface, houses, trees, things):
    middle, reach = np.array(place[1:3]), min(place[3], 260)
    near = houses[np.hypot(*(houses[:, :2] - middle).T) < reach]
    best = None
    for i, house in enumerate(near):
        u = np.array([np.cos(house[3]), np.sin(house[3])])
        v = np.array([-u[1], u[0]])
        for out, along, deep, wide in ((u, v, house[4], house[5]), (-u, v, house[4], house[5]), (v, u, house[5], house[4]), (-v, u, house[5], house[4])):
            if wide < 6:
                continue
            for share in (-.75, -.45, .45, .75):   # not in front of the door in the middle
                front = house[:2] + out * (deep / 2 + DEEP) + along * wide / 2 * share
                kind, z = surface.ask(np.array([front + along * a + out * o for o in (-.95, 0, .7) for a in SIDE]), np.full(9, house[2]))
                level = np.ptp(z[3:])
                if not np.all(kind[3:] == PAVEMENT) or not np.isin(kind[:3], (PAVEMENT, -1)).all() or level > .07 or abs(z[4] - house[2]) > 1.2:
                    continue
                if np.hypot(*(things[:, :2] - front).T).min() < 1.9 or np.hypot(*(trees[:, :2] - front).T).min() < 1.6:
                    continue
                if any(is_inside(front + out * .7, other, .9) for k, other in enumerate(near) if k != i):
                    continue
                score = np.hypot(*(front - middle)) + level * 300
                if best is None or score < best[0]:
                    best = (score, *front, z[4], *out)
    return best


if __name__ == "__main__":
    with open(f"{DATA}/surfaces.pkl", "rb") as f:
        surface_ = Surface(pickle.load(f)["tiles"])
    built = np.load(f"{DATA}/buildings.npz", allow_pickle=True)
    street_ = np.load(f"{DATA}/street.npz")["things"]
    for place_ in PLACES:
        if place_[0] in TOWNS:
            found = find(place_, surface_, built["buildings"], built["trees"], street_)
            if found:
                name = place_[0].replace("ü", "ue")
                print("\t\t{ %.2f, %.2f, %.2f, %.3f, %.3f },   // %s" % (*found[1:], name))
