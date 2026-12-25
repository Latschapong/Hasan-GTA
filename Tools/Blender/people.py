"""The people on the street. Sculpted like Hasan (sdf.py) and painted into one texture (bake.py), but simpler:
about 4,500 triangles each, and the same 13 bones, so they can use his way of walking.

Every BODIES entry is one sculpture, every entry of its "looks" is another painting of it. All of them are adults.
"""
from types import SimpleNamespace

import numpy as np

import hasan
from hasan import B, EAR, EYE, EYE_R, HEAD_PIVOT, lay, lids, rgb, ridges, spot, strands
from sdf import V, carve, chain, cone, ellipsoid, join, mirror, noise, ramp

ANKLE_Z = 9.0


def look(**colours):
    return colours


# ---------------------------------------------------------------- who they are
# build: chest, waist and hips as (half depth, half width), belly = how far it sticks out, arm and leg = thickness
BODIES = {
    # Office: slim, suit
    "Office": dict(
        female=False, chest=(11.0, 16.6), waist=(10.2, 14.6), hips=(11.0, 15.2), belly=0, bust=0, shoulder=18.6, arm=5.6, leg=6.9,
        jaw=1.0, cheeks=0.4, nose=1.05, lips=0.9, age=0.35, hair="side", top="suit", bottom="suit", shoe="leather",
        looks=[
            look(skin="#d3a88b", hair="#3a2a20", cloth="#2b3342", under="#dfe3e6", accent="#7a2430", legs="#2a3140", shoes="#2a1c14", eyes="#5b6f63"),
            look(skin="#8d5f42", hair="#17120f", cloth="#4b4d50", under="#c9d6e4", accent="#22365e", legs="#46484b", shoes="#1b1512", eyes="#2f2119"),
            look(skin="#dcb79c", hair="#8b6a43", cloth="#5a4a3a", under="#efe9df", accent="#2f4a37", legs="#54463a", shoes="#38241a", eyes="#5d7688"),
        ]),
    # Worker: broad, work jacket with reflective stripes
    "Worker": dict(
        female=False, chest=(13.4, 18.6), waist=(13.6, 17.4), hips=(13.0, 16.8), belly=4.5, bust=0, shoulder=20.0, arm=7.0, leg=8.0,
        jaw=1.12, cheeks=0.8, nose=1.15, lips=0.9, age=0.55, hair="beanie", top="work", bottom="work", shoe="boot",
        looks=[
            look(skin="#cf9c7e", hair="#5a3d28", cloth="#e0641c", under="#d9d6c8", accent="#c9ccc6", legs="#2d3138", shoes="#5c4327", eyes="#5b7285", hat="#2f3b34", stubble=0.8),
            look(skin="#a9764f", hair="#1d1612", cloth="#c9c22a", under="#3b4148", accent="#c9ccc6", legs="#3a4a63", shoes="#3b2f26", eyes="#3a281c", hat="#7b2d26", stubble=1.0),
            look(skin="#d8ad92", hair="#8f8a83", cloth="#3f5f8c", under="#b9b2a2", accent="#c9ccc6", legs="#4a4438", shoes="#4a3524", eyes="#657d86", hat="#22242a", stubble=0.9),
        ]),
    # Rentner: thin, a bit bent, knitted cardigan
    "Senior": dict(
        female=False, chest=(10.6, 15.6), waist=(11.4, 14.8), hips=(11.0, 14.6), belly=2.0, bust=0, shoulder=17.6, arm=5.4, leg=6.7,
        jaw=0.95, cheeks=0.0, nose=1.3, lips=0.6, age=1.0, hair="ring", top="cardigan", bottom="cloth", shoe="leather", glasses=True,
        looks=[
            look(skin="#d9b09a", hair="#c9c5bd", cloth="#7a6a4a", under="#cfd6d2", accent="#4c3f2a", legs="#6b675d", shoes="#4b3426", eyes="#6b8494"),
            look(skin="#d2a48a", hair="#e4e2dc", cloth="#4d6350", under="#e8e2cf", accent="#2f3d31", legs="#4b4a4d", shoes="#2f241d", eyes="#77705c"),
            look(skin="#a87853", hair="#b5b1aa", cloth="#6d3037", under="#d8cfc0", accent="#401b20", legs="#38404a", shoes="#231b17", eyes="#3b2a1d"),
        ]),
    # Gym: wide shoulders, T-shirt, joggers
    "Gym": dict(
        female=False, chest=(13.8, 19.4), waist=(10.8, 14.8), hips=(11.4, 15.0), belly=0, bust=1.6, shoulder=21.0, arm=7.6, leg=7.8,
        jaw=1.12, cheeks=0.2, nose=1.0, lips=1.05, age=0.1, hair="fade", top="tee", bottom="jogger", shoe="sneaker",
        looks=[
            look(skin="#c99470", hair="#1f1712", cloth="#1d1e22", under="#1d1e22", accent="#c8323a", legs="#55585f", shoes="#e4e2dc", eyes="#3f2d20", stubble=0.9),
            look(skin="#6f4731", hair="#120e0c", cloth="#e8e6df", under="#e8e6df", accent="#2a4a86", legs="#1f2126", shoes="#c8323a", eyes="#2a1c14", stubble=0.6),
            look(skin="#dcb096", hair="#a07a4c", cloth="#3d6a4a", under="#3d6a4a", accent="#e8c63a", legs="#2b2f3a", shoes="#2f3136", eyes="#5f7f92", stubble=0.7),
        ]),
    # Young woman, denim jacket, ponytail
    "Casual": dict(
        female=True, chest=(9.8, 13.8), waist=(8.6, 11.8), hips=(11.2, 15.6), belly=0, bust=3.4, shoulder=15.8, arm=4.7, leg=6.6,
        jaw=0.84, cheeks=0.5, nose=0.8, lips=1.25, age=0.0, hair="ponytail", top="denim", bottom="skinny", shoe="sneaker",
        looks=[
            look(skin="#dcb199", hair="#6a4226", cloth="#5b7696", under="#efece4", accent="#b98645", legs="#23262d", shoes="#e9e6df", eyes="#5f7c62"),
            look(skin="#9a6a4b", hair="#1b1411", cloth="#2c3036", under="#c25a4a", accent="#8d9096", legs="#4a617f", shoes="#24262a", eyes="#35241a"),
            look(skin="#e2bfa8", hair="#c79a5c", cloth="#b9756a", under="#2a2c31", accent="#e6d2b0", legs="#5f7593", shoes="#d9d5ca", eyes="#5f85a0"),
        ]),
    # Business woman: blazer, bob
    "Manager": dict(
        female=True, chest=(9.9, 14.2), waist=(9.0, 12.6), hips=(11.4, 15.8), belly=0, bust=3.2, shoulder=16.2, arm=4.9, leg=6.7,
        jaw=0.88, cheeks=0.3, nose=0.9, lips=1.15, age=0.35, hair="bob", top="suit", bottom="suit", shoe="leather",
        looks=[
            look(skin="#d9ab91", hair="#2a1d17", cloth="#7b2636", under="#efe9e2", accent=None, legs="#26282d", shoes="#1c1a1b", eyes="#4c3a28"),
            look(skin="#e0bca4", hair="#b48a52", cloth="#39465e", under="#d9e0e8", accent=None, legs="#39465e", shoes="#5a3f30", eyes="#5d7d93"),
            look(skin="#7a5038", hair="#16110f", cloth="#c8b48c", under="#2b2a2e", accent=None, legs="#3c3430", shoes="#3a2820", eyes="#2b1c13"),
        ]),
    # Rentnerin: small and round, coat, short curls
    "Grandma": dict(
        female=True, chest=(12.6, 16.4), waist=(13.4, 16.4), hips=(14.0, 18.4), belly=2.5, bust=4.0, shoulder=17.0, arm=5.9, leg=7.6,
        jaw=0.92, cheeks=0.9, nose=1.05, lips=0.75, age=1.0, hair="curls", top="coat", bottom="cloth", shoe="leather", glasses=True,
        looks=[
            look(skin="#dbb39d", hair="#d5d2cc", cloth="#6b4a66", under="#d8c9c0", accent="#40293d", legs="#3b3b42", shoes="#3a2a25", eyes="#6d8794"),
            look(skin="#d4a78e", hair="#a9a39a", cloth="#3f6470", under="#e6dccb", accent="#254049", legs="#5a5147", shoes="#241d1a", eyes="#5d6a52"),
            look(skin="#b98662", hair="#8a4a34", cloth="#a8893f", under="#3e2f2a", accent="#6a5424", legs="#2e2a2c", shoes="#4a2f22", eyes="#46321f"),
        ]),
    # Heavy: puffer jacket, cap
    "Heavy": dict(
        female=False, chest=(16.0, 20.4), waist=(18.0, 21.0), hips=(16.4, 19.6), belly=8.0, bust=2.5, shoulder=21.4, arm=8.0, leg=9.4,
        jaw=1.18, cheeks=1.5, nose=1.1, lips=1.0, age=0.3, hair="cap", top="puffer", bottom="jeans", shoe="sneaker",
        looks=[
            look(skin="#d6a68c", hair="#4a3222", cloth="#23304a", under="#a9b0b5", accent="#d08a2a", legs="#4c607b", shoes="#6f7276", eyes="#5d6f58", hat="#a3241d", stubble=0.9),
            look(skin="#b58058", hair="#1c1512", cloth="#2d4a35", under="#c8c2b2", accent="#d9d5ca", legs="#2b2f38", shoes="#ddd9ce", eyes="#3c2a1c", hat="#23252b", stubble=1.0),
            look(skin="#deb59d", hair="#a5532c", cloth="#8a2f2a", under="#3a3d42", accent="#e8e2d0", legs="#6a7f99", shoes="#33363b", eyes="#6a8a78", hat="#2f5a8c", stubble=1.0),
        ]),
    # Police: navy jacket with a bright band, belt with pouches
    "Police": dict(
        female=False, chest=(12.8, 17.8), waist=(12.0, 16.2), hips=(12.0, 16.0), belly=1.0, bust=0.4, shoulder=19.6, arm=6.5, leg=7.6,
        jaw=1.08, cheeks=0.3, nose=1.05, lips=0.9, age=0.3, hair="cap", top="police", bottom="work", shoe="boot",
        looks=[
            look(skin="#d2a184", hair="#4a3222", cloth="#1b2740", under="#9fb8d4", accent="#cdd2d2", legs="#1c2436", shoes="#17171a", eyes="#5b7285", hat="#18223a", stubble=0.5),
            look(skin="#8a5c40", hair="#17120f", cloth="#1b2740", under="#9fb8d4", accent="#cdd2d2", legs="#1c2436", shoes="#17171a", eyes="#33231a", hat="#18223a", stubble=0.7),
            look(skin="#deb59b", hair="#a58a62", cloth="#1b2740", under="#9fb8d4", accent="#cdd2d2", legs="#1c2436", shoes="#17171a", eyes="#5f8296", hat="#18223a", stubble=0.0),
        ]),
    "Policewoman": dict(
        female=True, chest=(10.6, 14.8), waist=(9.8, 13.4), hips=(11.6, 15.8), belly=0, bust=2.8, shoulder=16.8, arm=5.3, leg=7.0,
        jaw=0.88, cheeks=0.4, nose=0.9, lips=1.1, age=0.2, hair="cap", top="police", bottom="work", shoe="boot",
        looks=[
            look(skin="#dcb199", hair="#6a4226", cloth="#1b2740", under="#9fb8d4", accent="#cdd2d2", legs="#1c2436", shoes="#17171a", eyes="#5f7c62", hat="#18223a"),
            look(skin="#b98662", hair="#1b1411", cloth="#1b2740", under="#9fb8d4", accent="#cdd2d2", legs="#1c2436", shoes="#17171a", eyes="#35241a", hat="#18223a"),
        ]),
    # Special unit: helmet, black, plates in the vest
    "Special": dict(
        female=False, chest=(15.0, 19.4), waist=(13.6, 17.6), hips=(12.8, 16.8), belly=0.5, bust=2.0, shoulder=20.6, arm=7.3, leg=8.2,
        jaw=1.12, cheeks=0.2, nose=1.0, lips=0.9, age=0.2, hair="helmet", top="police", bottom="work", shoe="boot",
        looks=[
            look(skin="#cf9c7e", hair="#2a2019", cloth="#23262a", under="#15171a", accent="#3a3f45", legs="#24272b", shoes="#121214", eyes="#5b7285", hat="#1d2023", stubble=1.0),
            look(skin="#a9764f", hair="#1d1612", cloth="#23262a", under="#15171a", accent="#3a3f45", legs="#24272b", shoes="#121214", eyes="#3a281c", hat="#1d2023", stubble=1.0),
        ]),
    # The army, for six stars: everything in spots, and a vest with pouches
    "Soldier": dict(
        female=False, chest=(14.6, 19.0), waist=(13.4, 17.4), hips=(12.8, 16.6), belly=0.5, bust=1.8, shoulder=20.4, arm=7.0, leg=8.2,
        jaw=1.08, cheeks=0.5, nose=1.05, lips=1.0, age=0.05, hair="helmet", top="army", bottom="camo", shoe="boot",
        looks=[
            look(skin="#dbaf95", hair="#7a5a36", cloth="#6f6c48", under="#4d5236", accent="#4b4f36", legs="#6f6c48", shoes="#1b1a19", eyes="#5f8296", hat="#6f6c48", stubble=0.25),
            look(skin="#c08e6a", hair="#1d1612", cloth="#6f6c48", under="#4d5236", accent="#4b4f36", legs="#6f6c48", shoes="#1b1a19", eyes="#3a281c", hat="#6f6c48", stubble=0.8),
            look(skin="#8a5c40", hair="#17120f", cloth="#6f6c48", under="#4d5236", accent="#4b4f36", legs="#6f6c48", shoes="#1b1a19", eyes="#33231a", hat="#6f6c48", stubble=0.5),
        ]),
    # ---- People with a name, for the missions ----
    # Kevin: wiry, a tank top in every weather, army trousers, a bald patch from the fireworks
    "Kevin": dict(
        female=False, chest=(11.6, 17.0), waist=(9.6, 13.4), hips=(10.6, 14.4), belly=0, bust=0.7, shoulder=18.8, arm=5.9, leg=7.0,
        jaw=1.05, cheeks=0.0, nose=1.15, lips=0.9, age=0.45, hair="buzz", top="tank", bottom="camo", shoe="boot",
        looks=[look(skin="#d6a488", hair="#7a5a38", cloth="#b0201c", under="#b0201c", accent="#efece4", legs="#5d6243", shoes="#2a2119", eyes="#6f93a6", stubble=0.75)]),
    # Herr Bünzli: 58, fleece vest over a checked shirt, moustache
    "Buenzli": dict(
        female=False, chest=(13.0, 17.6), waist=(14.6, 17.6), hips=(13.2, 16.6), belly=5.5, bust=1.0, shoulder=19.2, arm=6.3, leg=7.6,
        jaw=1.08, cheeks=0.9, nose=1.35, lips=0.7, age=0.85, hair="ring", top="vest", bottom="cloth", shoe="leather", glasses=True,
        looks=[look(skin="#d9a78e", hair="#a8a29a", cloth="#a32a26", under="#dfe1da", accent="#31507c", legs="#6d6655", shoes="#3b2a20", eyes="#64808f", tache=1.0)]),
    # Cousin Edi: tracksuit, chain, everything slicked back
    "Edi": dict(
        female=False, chest=(12.0, 17.0), waist=(11.6, 15.2), hips=(11.6, 15.4), belly=1.5, bust=0.6, shoulder=18.9, arm=6.0, leg=7.2,
        jaw=1.04, cheeks=0.4, nose=1.25, lips=1.0, age=0.3, hair="side", top="track", bottom="jogger", shoe="sneaker",
        looks=[look(skin="#cf9f7c", hair="#15110f", cloth="#1f4a3c", under="#efece4", accent="#d8d5cb", legs="#1f4a3c", shoes="#e4e2dc", eyes="#3f2c1d", stubble=1.0, chain="#d6a637")]),
    # Frau Hufschmid at night: dressing gown and curlers
    "Hufschmid": dict(
        female=True, chest=(11.4, 15.2), waist=(12.0, 15.0), hips=(12.8, 17.0), belly=1.5, bust=3.4, shoulder=16.4, arm=5.6, leg=7.0,
        jaw=0.9, cheeks=0.5, nose=1.2, lips=0.6, age=1.0, hair="curlers", top="coat", bottom="cloth", shoe="leather", glasses=True,
        looks=[look(skin="#dcb5a0", hair="#cfc9c0", cloth="#a56f86", under="#e9e2d6", accent="#e9e2d6", legs="#d8cfc4", shoes="#8f5a70", eyes="#6d8794")]),
    # Up in the mountains in autumn: orange vest over loden green, boots, a rifle that Citizen.cpp gives him
    "Hunter": dict(
        female=False, chest=(13.0, 17.8), waist=(14.0, 17.2), hips=(13.0, 16.4), belly=4.0, bust=0.8, shoulder=19.4, arm=6.6, leg=7.8,
        jaw=1.1, cheeks=0.7, nose=1.25, lips=0.8, age=0.75, hair="cap", top="vest", bottom="work", shoe="boot",
        looks=[
            look(skin="#cf9a80", hair="#8f877c", cloth="#d85a17", under="#4a5236", accent="#39402b", legs="#4d4a34", shoes="#4a3322", eyes="#64808f", hat="#3f4a30", stubble=1.0, tache=1.0),
            look(skin="#d8a78c", hair="#5c4128", cloth="#4f5a38", under="#8a6f4a", accent="#6d5636", legs="#3e4232", shoes="#3a291c", eyes="#5b6f4f", hat="#c9551a", stubble=0.9),
        ]),
}

# Strokes on a field of 2 x 4, from the lower left corner
LETTERS = {
    "P": [((0, 0), (0, 4)), ((0, 4), (2, 4)), ((2, 4), (2, 2)), ((2, 2), (0, 2))],
    "O": [((0, 0), (0, 4)), ((0, 4), (2, 4)), ((2, 4), (2, 0)), ((2, 0), (0, 0))],
    "L": [((0, 4), (0, 0)), ((0, 0), (2, 0))],
    "I": [((1, 0), (1, 4))],
    "Z": [((0, 4), (2, 4)), ((2, 4), (0, 0)), ((0, 0), (2, 0))],
    "E": [((2, 4), (0, 4)), ((0, 4), (0, 0)), ((0, 0), (2, 0)), ((0, 2), (1.6, 2))],
}


def writing(text, across, up, size):
    """Distance to the letters. across: from the middle of the text to the right, as one reads it."""
    step = 2.9
    out = np.full(np.shape(across), 99.0)
    start = -0.5 * (len(text) * step - 0.9)
    for i, letter in enumerate(text):
        for a, b in LETTERS[letter]:
            place = lambda q: ((start + i * step + q[0]) * size, (q[1] - 2) * size)
            out = np.minimum(out, hasan.segment(across, up, place(a), place(b)))
    return out


class Person:
    """One sculpture. Has what bake.sculpture() needs: PARTS, MESHES and PAINTERS."""

    def __init__(self, name, paint_as=0):
        c = SimpleNamespace(**{**dict(glasses=False), **BODIES[name]})
        self.c, self.name = c, name
        self.colours = {**dict(stubble=0.0, hat="#333333"), **c.looks[paint_as]}
        s = c.shoulder
        self.shoulder, self.elbow, self.wrist = V(-0.5, s, 137.4), V(-1.5, s + 2.2 + c.arm * 0.65, 111.0), V(1.5, s + 4.0 + c.arm * 1.05, 87.5)
        hip = c.hips[1] * 0.56
        self.hip, self.knee, self.ankle = V(0, hip, 88), V(0.8, hip * 0.6 + 4.2, 49), V(-1, hip * 0.5 + 5.0, ANKLE_Z)
        self.head_scale = 0.855 if c.female else 0.89
        self.hand_scale = 0.86 if c.female else 0.98 if c.arm < 6.5 else 1.05
        self.bare_arms = c.top in ("tee", "tank")
        self.low_hem = {"coat": 62.0, "cardigan": 83.0, "suit": 81.0, "work": 82.0, "puffer": 84.0, "denim": 90.0, "tee": 85.0, "police": 85.0, "army": 85.0, "tank": 86.0, "vest": 84.0, "track": 86.0}[c.top]
        self.loose = {"coat": 1.7, "puffer": 2.6, "work": 1.6, "suit": 1.0, "cardigan": 1.1, "denim": 0.8, "tee": 0.3, "police": 1.5, "army": 1.5, "tank": 0.1, "vest": 1.3, "track": 1.4}[c.top]
        hat = c.hair in ("beanie", "cap", "helmet")
        h = self.head_space
        width = max(c.shoulder + 23, c.hips[1] + 8, 36)
        self.PARTS = [
            ("head", self.scaled(self.head), (-12, -10, 138), (12, 10, 179), 0.36, 1500, self.skin_head, 2.3),
            ("hair", self.scaled(self.hair), (-17, -13, 135 if c.hair in ("ponytail", "bob") else 150), (11, 13, 182), 0.5, 750, self.skin_head, 1.3),
            ("top", self.top, (-24, -width, self.low_hem - 4), (32, width, 153), 0.9, 1250, self.skin_top, 1.0),
            ("legs", self.legs, (-21, -27, 2), (22, 27, 99), 0.9, 760, self.skin_legs, 0.8),
            ("shoe", self.shoe, (-14, -24, -0.5), (21, 24, 14.5), 0.6, 420, hasan.skin_to("Foot"), 0.8),
            ("hand", self.hand, (-10, -width - 8, 64), (14, width + 8, 118 if self.bare_arms else 92), 0.55, 560, self.skin_hand, 1.0),
        ]
        if hat:
            self.PARTS.append(("hat", self.scaled(self.hat), (-15, -13, 160), (22, 13, 187), 0.5, 340, self.skin_head, 1.2))
        self.MESHES = []
        if c.glasses:
            self.MESHES.append(("glasses", self.glasses, lambda p: hasan.pair("Head", "Head", np.zeros(len(p))), 0.6))
        self.PAINTERS = {"head": self.paint_head, "hair": self.paint_hair, "hat": self.paint_hat, "top": self.paint_top, "legs": self.paint_legs,
                         "shoe": self.paint_shoe, "hand": self.paint_hand, "glasses": self.paint_glasses}

    def joints(self):
        left = {"UpperArm": self.shoulder, "Forearm": self.elbow, "Thigh": self.hip, "Shin": self.knee, "Foot": self.ankle}
        out = {"Pelvis": V(0, 0, 94), "Chest": V(0, 0, 104), "Head": V(-1, 0, 150)}
        for k, v in left.items():
            out[k + "L"], out[k + "R"] = v, v * V(1, -1, 1)
        return [out[b] for b in hasan.BONES] + [self.wrist, self.wrist * V(1, -1, 1)]

    # ------------------------------------------------------------ shapes
    def scaled(self, fn):
        return lambda p: fn(self.head_space(p)) * self.head_scale

    def head_space(self, p):
        return HEAD_PIVOT + (p - HEAD_PIVOT) / self.head_scale

    def head(self, p):
        c = self.c
        m = mirror(p)
        f = c.female
        d = hasan.skull(m)
        w = c.jaw
        d = join(d, chain(m, [(-1.2, 6.5 * w, 163.5), (0.2, 6.2 * w, 158.8), (4.2, 4.0 * w, 155.8), (7.3, 1.3 * w, 155.0)], [1.6, 1.8 * w, 1.8 * w, 1.7], 1), 3.2)
        d = join(d, ellipsoid(m, (4.1, 4.6, 161.2), (3.4 + 0.7 * c.cheeks, 2.9 + 0.9 * c.cheeks, 4.2)), 2.8)
        d = join(d, ellipsoid(m, (5.1, 4.9, 165.2), (3.0, 2.2, 1.5)), 2.2)                             # cheekbone
        d = join(d, ellipsoid(m, (8.4, 0, 155.9), (1.8, 2.3 * w, 1.9)), 2.2)                           # chin
        d = join(d, ellipsoid(m, (5.3, 0, 160.4), (4.0, 3.8, 3.9)), 2.0)
        if c.cheeks > 0.7:
            d = join(d, ellipsoid(m, (2.4, 0, 153.2), (5.4 + c.cheeks, 5.6 + c.cheeks, 2.6 + 0.6 * c.cheeks)), 3)
        neck = 5.4 if f else 6.6 + 0.9 * max(0, c.jaw - 1) * 5
        d = join(d, cone(m, (-3.0, 0, 130), (-1.6, 0, 158), neck + 0.6, neck), 3)
        brow = 0.55 if f else 0.95
        d = join(d, chain(m, [(8.4, 0.6, 170.9), (8.2, 2.8, 171.3), (6.4, 5.6, 170.6)], [0.8 * brow, brow, 0.8 * brow], .5), 1.8)
        d = carve(d, ellipsoid(m, (10.2, 3.2, 168.4), (2.2, 2.2, 1.35)), 1.8)
        n = c.nose
        d = join(d, chain(m, [(8.6, 0, 170.0), (9.3 + 0.5 * n, 0, 167.2), (9.8 + 1.2 * n, 0, 164.9)], [0.58, 0.62, 0.62 + 0.28 * n], 0.4), 1.3)
        d = join(d, ellipsoid(m, (9.4, 0.7 + 0.55 * n, 164.1), (1.15, 0.66, 0.74)), 0.6)
        d = carve(d, chain(m, [(9.9, 2.0, 164.0), (9.4, 3.2, 161.8), (8.4, 3.9, 159.8)], [0.12 + 0.2 * c.age, 0.16 + 0.24 * c.age, 0.1]), 1.1)
        q = m - EYE
        e = np.linalg.norm(q, axis=-1)
        d = join(d, np.maximum(e - EYE_R - 0.20, -lids(q)), 0.5)
        d = np.where(lids(q) < 0.10, np.maximum(d, -np.maximum(np.maximum(lids(q), 1.0 - q[..., 0] * 1.2), e - 2.2)), d)
        d = join(d, e - EYE_R)
        k = c.lips
        d = join(d, chain(m, [(9.25, 0, 160.50), (9.1, 0.8, 160.60), (8.0, 2.7, 160.12)], [0.34 * k, 0.36 * k, 0.10]), 0.6)
        d = join(d, chain(m, [(9.05, 0, 159.30), (8.8, 1.1, 159.38), (7.9, 2.5, 159.85)], [0.50 * k, 0.44 * k, 0.10]), 0.6)
        d = carve(d, np.maximum(np.abs(m[..., 2] - hasan.mouth_line(m)) - 0.05, np.maximum(7.6 - m[..., 0], m[..., 1] - 3.0)), 0.25)
        q = m - EAR
        q = np.stack([q[..., 0] + 0.22 * q[..., 2], q[..., 1] + 0.38 * q[..., 0], q[..., 2]], -1)
        ear = join(ellipsoid(q, (-0.2, 0, 0.9), (2.0, 0.62, 2.3)), ellipsoid(q, (0.3, 0, -1.9), (1.15, 0.6, 1.4)), 0.8)
        ear = carve(ear, ellipsoid(q, (0.2, 0.75, 0.6), (1.3, 0.7, 1.7)), 0.4)
        return join(d, ear, 0.5)

    def hair_line(self, m):
        y, z = m[..., 1], m[..., 2]
        high = 2.2 * self.c.age * (0 if self.c.female else 1)
        top = 7.6 - 0.05 * y ** 2 - high
        side = 1.7 - 5.4 * ramp(z, 170.2, 168.2)
        start = 174.8 + 0.4 * high - 0.05 * y ** 2
        return side + (top - side) * ramp(z, start - 1.6, start + 1.6)

    def hair(self, p):
        style = self.c.hair
        m = mirror(p)
        x, y, z = m[..., 0], m[..., 1], m[..., 2]
        behind = self.hair_line(m) - x
        grow = ramp(behind, -0.2, 4.5)
        lock = strands(p, 2.2, 9)
        if style in ("fade", "beanie", "cap", "helmet", "buzz"):
            volume = -0.1 + 0.42 * grow * ramp(z, 164, 172 if style == "fade" else 168)
            low = 163.0
        elif style == "ring":
            volume = 0.1 + 1.0 * grow * ramp(z, 174.0, 169.5) - 1.3 * ramp(z, 170.5, 174.5)
            low = 160.0
        elif style == "side":
            volume = 0.02 + 0.75 * grow + 0.8 * grow * ramp(z, 170, 176) + 0.9 * ramp(x, -3, 4) * ramp(z, 173, 177) * ramp(p[..., 1], 5, -4) * grow + 0.4 * lock * grow
            low = 161.0
        elif style in ("curls", "curlers"):
            volume = 0.2 + 2.3 * grow + 1.1 * noise(p, 2.4, 17, 2) * grow
            low = 158.5
        elif style == "ponytail":
            volume = 0.02 + 0.7 * grow + 0.3 * lock * grow
            low = 160.0
        else:                                                    # bob
            volume = 0.05 + 1.7 * grow + 0.35 * lock * grow
            low = 158.0
        d = hasan.skull(m) - volume
        if style == "bob":
            d = join(d, chain(m, [(-1.5, 8.3, 169.0), (-0.6, 8.9, 163.0), (0.0, 8.4, 156.0)], [1.9, 2.1, 1.3], .5), 2.2)
            front = chain(m, [(4.5, 0.6, 178.6), (6.6, 4.4, 175.6), (5.2, 7.5, 170.0), (3.4, 8.5, 163.0), (3.0, 8.0, 155.5)], [0.7, 1.0, 1.1, 1.3, 0.8], .5)
            behind = np.maximum(behind, 1.2 - np.maximum(front, 0) * 3)
            d = join(d, front - 0.3 * lock, 0.9)
            d = join(d, ellipsoid(m, (-6.3, 0, 162.5), (6.2, 8.8, 9.0)), 2.5)
            low = 153.5
        if style == "curls":
            d = join(d, ellipsoid(m, (-5.0, 0, 165.5), (7.0, 8.4, 8.0)) - 0.9 * noise(p, 2.4, 17, 2), 2.5)
        if style == "curlers":                                   # rolls across the head, one behind the other
            d = join(d, ellipsoid(m, (-5.0, 0, 166.5), (6.4, 8.0, 7.0)), 2.0)
            for cx, cz in ((5.2, 178.6), (1.4, 181.4), (-3.2, 182.2), (-7.6, 180.0), (-11.0, 176.0), (-12.6, 171.0)):
                d = join(d, chain(m, [(cx, 0.0, cz), (cx, 3.6, cz - 0.7)], [1.75, 1.6], 0.2), 0.5)
            for cx, cz in ((1.6, 176.2), (-3.0, 176.6), (-7.4, 174.4)):
                d = join(d, chain(m, [(cx, 7.0, cz), (cx - 0.3, 8.6, cz - 5.0)], [1.5, 1.4], 0.2), 0.5)
        d = np.maximum(d, -behind * 0.8)
        if style != "bob":
            d = carve(d, ellipsoid(m, tuple(EAR + V(0.4, 0.6, 0.0)), (2.7, 2.4, 3.7)), 0.5)
        d = np.maximum(d, (low + 0.8 * noise(p * V(1, 1, 0), 1.6, 72, 2) - z) * 0.9)
        if style == "ponytail":
            tail = chain(m, [(-10.0, 0, 172.0), (-13.0, 0, 169.5), (-13.6, 0, 161.0), (-12.4, 0, 150.0), (-13.0, 0, 142.5)], [1.4, 2.2, 2.9, 2.4, 0.5], .6)
            d = join(d, tail - 0.35 * strands(p, 1.6, 5), 0.8)
        return d

    def hat(self, p):
        m = mirror(p)
        x, z = m[..., 0], m[..., 2]
        if self.c.hair == "beanie":
            d = ellipsoid(m, (-1.4, 0, 172.6), (11.3, 9.2, 10.4)) - 0.25 * noise(p, 4, 3, 2)
            d = np.maximum(d, 171.0 - 0.10 * x - z)
            brim = np.maximum(np.abs(ellipsoid(m, (-1.4, 0, 172.0), (11.5, 9.4, 12.0))) - 0.7, np.abs(z - (172.4 - 0.10 * x)) - 1.7)
            return join(d, brim, 0.6)
        if self.c.hair == "helmet":
            d = ellipsoid(m, (-1.6, 0, 172.4), (12.6, 10.8, 12.0))
            low = 173.5 - 9.5 * ramp(x, 5.5, 2.0)                # open in front, over the ears at the side
            return np.maximum(d, low - z)
        d = ellipsoid(m, (-1.4, 0, 173.0), (11.0, 8.9, 8.6))
        d = np.maximum(d, 171.8 - z)
        shade = np.maximum(ellipsoid(m, (8.2, 0, 172.6), (9.6, 7.2, 3.6)), np.abs(z - (173.0 - 0.012 * (x - 6) ** 2 - 0.028 * m[..., 1] ** 2)) - 0.45)
        return join(d, np.maximum(shade, 5.0 - x), 0.8)

    def glasses(self):
        v, f = hasan.glasses()
        return HEAD_PIVOT + (v - HEAD_PIVOT) * self.head_scale / hasan.HEAD_SCALE, f

    def cloth_folds(self, p, arm):
        m = mirror(p)
        x, y, z = m[..., 0], m[..., 1], m[..., 2]
        side = np.sign(p[..., 1])
        if self.c.top == "puffer":                               # sewn into thick rings
            along = np.where(arm < 2.0, z * 1.05, z)
            return 1.15 * np.abs(np.sin(along * np.pi / 7.6)) ** 0.7 - 0.7 + 0.25 * noise(p, 5, 8, 2)
        sleeve = ramp(arm, 3.0, 0.5)
        q = np.stack([x * 0.30, y * 0.30 + side * 3, z + 0.45 * x], -1)
        elbow = np.exp(-((z - self.elbow[2]) / 8) ** 2) + 0.6 * ramp(z, 97, 90)
        out = sleeve * ridges(q, 5.0, 5) * (0.2 + 0.8 * elbow) * 0.8
        q = np.stack([x * 0.25, (y * 0.75 - z * 0.55) * 0.35 + side * 5, z * 0.8 + y * 0.6], -1)
        tight = 0.6 if self.c.top in ("suit", "tee", "denim") else 1.0
        out = out + (1 - sleeve) * ridges(q, 8.0, 8) * (0.3 + 0.35 * np.exp(-((z - 104) / 9) ** 2)) * tight
        out = out - 0.2 + noise(p, 9, 8, 2) * 0.25
        if self.c.top == "tank":                                 # skin has no folds
            return out * ramp(m[..., 1], self.tank_strap(z) + 1.5, self.tank_strap(z) - 1.5) * ramp(z, 139, 134)
        return out

    def tank_strap(self, z):
        """How wide the tank top is at this height"""
        return 5.6 + 5.4 * ramp(z, 134, 124) + 6.0 * ramp(z, 124, 116)

    def sleeve(self, m):
        a = self.c.arm + self.loose
        end = self.elbow + V(0.0, -0.4, 7.0) if self.bare_arms else self.wrist
        if self.c.top == "tank":                                 # bare: the shoulder muscle, then it disappears below the skin of the arm
            muscle = ellipsoid(m, self.shoulder + V(0.2, 0.9, -4.5), (a * 0.98, a * 0.86, a * 1.35))
            return join(chain(m, [self.shoulder, self.elbow + V(0, -0.4, 14), self.elbow + V(0, -0.4, 8)], [a + 0.2, a - 0.45, a - 2.2], 1.0), muscle, 2.0)
        if self.bare_arms:
            return chain(m, [self.shoulder, end], [a + 1.0, a + 0.5], 1.5)
        return chain(m, [self.shoulder, self.elbow, end], [a + 1.1, a * 0.93, a * 0.72 + (1.0 if self.c.top == "puffer" else 0.6)], 1.5)

    def trunk(self, m, grow):
        """Chest, waist and hips. Used for the clothes and, a little thinner, for what is below them."""
        c = self.c
        b = c.belly
        d = ellipsoid(m, (-1.0, 0, 127), (c.chest[0] + grow, c.chest[1] + grow, 19))
        d = join(d, ellipsoid(m, (0.2 + b * 0.35, 0, 107), (c.waist[0] + b * 0.55 + grow, c.waist[1] + grow, 18)), 7)
        d = join(d, ellipsoid(m, (-0.4, 0, 92), (c.hips[0] + grow, c.hips[1] + grow, 14)), 6)
        if c.bust:
            r = 4.2 + c.bust
            d = join(d, ellipsoid(m, (c.chest[0] * 0.55, c.chest[1] * 0.43, 126.5), (r, r + 0.8, r + 0.4)), 4)
        return join(d, cone(m, (-2.5, 3, 145), (-1.4, self.shoulder[1] - 3.0, 140.0), 4.2 + grow * 0.6, 4.6 + c.arm * 0.32 + grow), 6)

    def shell(self, m):
        """The outside of jacket or shirt without sleeves. From the hips on it hangs straight down."""
        c = self.c
        z = m[..., 2]
        deep, wide = c.hips[0] + self.loose + 0.9 + 0.35 * c.belly, c.hips[1] + self.loose + 0.7
        if self.low_hem < 80:
            deep, wide = deep + 0.07 * (92 - z), wide + 0.05 * (92 - z)
        hang = (np.hypot((m[..., 0] + 0.3 - 0.15 * c.belly) / deep, m[..., 1] / wide) - 1) * (c.hips[0] + 2)
        return join(self.trunk(m, self.loose), np.maximum(hang, z - 94), 5)

    def top(self, p):
        c = self.c
        m = mirror(p)
        x, y, z = m[..., 0], m[..., 1], m[..., 2]
        d = self.shell(m)
        arm, free = self.sleeve(m), ramp(z, 131, 124)
        d = np.where(free > 0, np.maximum(d, 2.6 * free - arm - 6 * (1 - free)), d)
        fold = self.cloth_folds(p, arm)
        d = np.where(free >= 1, np.minimum(d, arm), join(d, arm, 4.0)) - fold
        if c.top == "tank":                                      # from the neck to the shoulder
            d = join(d, cone(m, (-3.6, 3.0, 150.0), (-2.0, self.shoulder[1] - 6.0, 141.5), 3.0, 4.4), 4.0)
        # hem and cuffs are cut straight
        on_arm = (arm < 2.4) & (z < 130)
        low = (self.wrist - self.elbow) / np.linalg.norm(self.wrist - self.elbow)
        tip = (m - (self.elbow + V(0, -0.4, 7.0 if c.top == "tank" else 6.0) if self.bare_arms else self.wrist)) @ (V(0.02, 0.15, -1) if self.bare_arms else low)
        d = np.where(on_arm, np.maximum(d, tip), np.maximum(d, self.low_hem - z))
        if c.top == "tank":                                      # the skin goes on into the neck
            return d
        # neck: a collar, with a hole for the neck
        width = 6.0 if c.female else 7.2 + max(0, c.jaw - 1) * 6
        high = {"coat": 1.9, "puffer": 2.4, "work": 1.7, "suit": 1.0, "denim": 1.2, "cardigan": 0.8, "tee": 0.3, "police": 1.6, "army": 1.6, "tank": 0.05, "vest": 1.7, "track": 1.9}[c.top]
        collar = chain(m, [(6.6, 1.6, 142.6 + high), (3.8, width, 145.2 + high), (-4.0, width + 0.9, 147.6 + high), (-9.0, 0, 148.6 + high)], [high * 0.8 + 0.4] * 4, .8)
        d = join(d, collar, 1.4)
        if c.top in ("police", "army"):                                    # what hangs on the belt, and the radio on the chest
            deep, wide = c.hips[0] + self.loose + 1.2, c.hips[1] + self.loose + 1.0
            for px, py, pz, size in ((0.0, wide, 88.0, (3.4, 1.9, 5.6)), (deep * 0.80, wide * 0.55, 90.5, (1.8, 2.6, 2.8)), (-deep * 0.85, wide * 0.5, 90.5, (1.8, 3.0, 2.6))):
                q = np.abs(m - V(px, py, pz)) - V(*size)
                d = join(d, np.linalg.norm(np.maximum(q, 0), axis=-1) + np.minimum(q.max(-1), 0) - 0.5, 0.6)
            q = np.abs(p - V(c.chest[0] + self.loose - 0.6, -c.chest[1] * 0.5, 127.0)) - V(1.6, 1.7, 3.6)
            d = join(d, np.linalg.norm(np.maximum(q, 0), axis=-1) + np.minimum(q.max(-1), 0) - 0.3, 0.5)
        return carve(d, cone(m, (0.2, 0, 141.0), (0.6, 0, 170), width - 1.2, width + 0.5), 0.8)

    def legs(self, p):
        c = self.c
        m = mirror(p)
        x, z = m[..., 0], m[..., 2]
        d = self.trunk(m, 0.2)
        d = np.maximum(d, z - 97)
        d = join(d, ellipsoid(m, (-c.hips[0] * 0.42, self.hip[1] * 0.72, 86.5), (c.hips[0] * 0.66, c.hips[1] * 0.56, 9)), 4)
        a = c.leg
        end = {"skinny": 4.3, "jogger": 5.6, "jeans": 7.6, "suit": 7.0, "work": 8.2, "cloth": 7.4, "camo": 8.2}[c.bottom]
        knee = max(a * 0.82, 5.0 if c.bottom == "skinny" else 6.6)
        d = np.where(z < 84, join(np.maximum(d, 76 - z), 99.0 + 0 * z), d)
        d = join(d, chain(m, [self.hip + V(0, .6, 0), self.knee, self.ankle + V(.4, 0, 0)], [a + 2.6, knee, end], 3), 4)
        side = np.sign(p[..., 1])
        q = np.stack([x * 0.28 + side * 4, m[..., 1] * 0.28, z + 0.35 * x], -1)
        amount = {"skinny": 0.45, "suit": 0.45, "jogger": 0.8}.get(c.bottom, 0.9)
        d = d - amount * (ridges(q, 5.5, 21) * (0.1 + 0.5 * np.exp(-((z - 48) / 8) ** 2) + 0.9 * ramp(z, 26, 10)) - 0.2)
        # stays below whatever is worn over it
        d = np.maximum(d, self.shell(m) + 1.4 - 7 * ramp(z, self.low_hem + 4, self.low_hem - 8))
        cut = np.maximum(3.4 + 0.18 * (x + 6) - z, z - 96)
        if c.bottom in ("skinny", "jogger"):
            cut = np.maximum(8.0 - z, z - 96)
        return np.maximum(d, cut)

    def shoe(self, p):
        k = 0.88 if self.c.female else 1.0
        m = mirror(p) - V(0, self.ankle[1], 0)
        q = m / k + V(0, 11.4, 0)
        if self.c.shoe in ("leather", "boot"):
            q = m / k
            z = q[..., 2]
            fat = 1.0 if self.c.shoe == "boot" else 0.86
            d = join(ellipsoid(q, (9.6, 0.2, 3.6), (8.8, 5.0 * fat, 4.6 * fat)), ellipsoid(q, (0, 0, 3.8), (10.2, 4.3, 5.4)), 4)
            d = join(d, cone(q, (-2.4, 0, 6), (-1.8, 0, 13), 4.6 * fat + 0.4, 5.0), 3.5)
            sole = np.maximum(join(ellipsoid(q, (9.4, .2, 1.2), (9.6, 5.5 * fat + .3, 9)), ellipsoid(q, (-1, 0, 1.2), (10.6, 4.8, 9)), 6), np.abs(z - 1.0) - 1.0)
            return np.maximum(join(np.maximum(d, 0.9 - z), sole, 0.3), z - 13.5) * k
        return hasan.shoe(q) * k

    def hand(self, p):
        k = self.hand_scale
        m = mirror(p)
        d = hasan.hand((m - self.wrist) / k + hasan.WRIST) * k
        if self.bare_arms:
            a = self.c.arm
            arm = chain(m, [self.elbow + V(0, -0.4, 10), self.elbow, self.elbow * 0.6 + self.wrist * 0.4 + V(0.6, 0.4, 0), self.wrist], [a - 0.6, a - 1.6, a - 1.7, 3.1 * k], 2)
            return join(d, arm, 1.2)
        low = (self.wrist - self.elbow) / np.linalg.norm(self.wrist - self.elbow)
        return np.maximum(d, -((m - self.wrist) @ low) - 3.2)

    # ------------------------------------------------------------ which bone moves which point
    def skin_head(self, p):
        return hasan.pair("Chest", "Head", ramp(p[:, 2], 143, 153) if self.c.hair not in ("ponytail", "bob") else np.maximum(ramp(p[:, 2], 143, 153), ramp(p[:, 0], -8, -10)))

    def skin_top(self, p):
        m = mirror(p)
        up, low = self.elbow - self.shoulder, self.wrist - self.elbow
        body = hasan.pair("Pelvis", "Chest", ramp(p[:, 2], 92, 113))
        if self.low_hem < 80:                                    # the coat gives way to the legs
            leg = 0.75 * ramp(p[:, 2], 90, 68) * ramp(m[:, 1], 0, 7)
            skirt = hasan.sided(p, lambda c: hasan.pair("Pelvis", "Thigh" + c, leg))
            body = np.where((p[:, 2] < 91)[:, None], skirt, body)
        s = (m - self.shoulder) @ (up / np.linalg.norm(up))
        e = (m - self.elbow) @ (low / np.linalg.norm(low))
        blend = ramp(s + (m[:, 1] - self.shoulder[1]), -8, 8)
        on_arm, free = self.sleeve(m), ramp(m[:, 2], 131, 124)
        blend = blend * (1 - free) * ramp(on_arm, 4.5, 1.5) + free * (on_arm < 1.9)
        arm = hasan.sided(p, lambda c: hasan.pair("Chest", "UpperArm" + c, blend))
        fore = hasan.sided(p, lambda c: hasan.pair("UpperArm" + c, "Forearm" + c, ramp(e, -7.5, 7.5)))
        out = np.where((blend > 0.001)[:, None], arm, body)
        return np.where(((e > -7.5) & (blend > 0.98))[:, None], fore, out)

    def skin_legs(self, p):
        z = p[:, 2]
        w = ramp(z, 96, 78) * ramp(np.abs(p[:, 1]), -1.0, 5.0)
        hip = hasan.sided(p, lambda c: hasan.pair("Pelvis", "Thigh" + c, w))
        knee = hasan.sided(p, lambda c: hasan.pair("Thigh" + c, "Shin" + c, ramp(z, 56, 42)))
        return np.where((z < 62)[:, None], knee, hip)

    def skin_hand(self, p):
        m = mirror(p)
        low = (self.wrist - self.elbow) / np.linalg.norm(self.wrist - self.elbow)
        e = (m - self.elbow) @ low
        return hasan.sided(p, lambda c: hasan.pair("UpperArm" + c, "Forearm" + c, np.where(e > 7, 1.0, ramp(e, -7.5, 7.5))))

    # ------------------------------------------------------------ paint
    def colour(self, key):
        colour = rgb(self.colours[key])
        # In the bright sun of the game skin as light as on a photo turns chalky
        return colour * V(0.86, 0.79, 0.745) if key == "skin" else colour * 0.8 if key == "eyes" else colour

    def paint_head(self, p, n):
        c = self.c
        p = self.head_space(p)
        m = mirror(p)
        x, y, z = m[..., 0], m[..., 1], m[..., 2]
        skin = self.colour("skin")
        dark = float(ramp(skin.mean(), 0.62, 0.35))
        col = np.broadcast_to(skin, p.shape) * (1 + 0.05 * noise(p, 2.6, 1)[..., None] + 0.035 * noise(p, 0.35, 2, 2)[..., None])
        red = skin * V(0.95, 0.66, 0.62)
        shade = skin * V(0.70, 0.60, 0.56)
        col = lay(col, red, (0.55 - 0.3 * dark) * spot(m, (7.6, 5.0, 163.6), (3.0, 2.6, 2.2)) + 0.3 * spot(m, (11.5, 0, 164.6), (2.2, 1.7, 1.5)) + 0.3 * ramp(y, 7.6, 8.9) * ramp(z, 162, 165))
        col = lay(col, shade, 0.40 * spot(m, (9.2, 1.9, 168.9), (1.6, 1.1, 1.3)) + (0.25 + 0.35 * c.age) * spot(m, (9, 3.3, 166.5), (2.5, 1.9, .55)) + 0.35 * spot(m, (9, 3.4, 169.6), (3, 2.2, .55)))
        crease = np.abs(y - (2.1 + 0.42 * (164 - z)))
        col = lay(col, shade, (0.15 + 0.45 * c.age) * ramp(crease, 0.55, 0.05) * ramp(z, 164.4, 163.4) * ramp(z, 159.6, 161) * (x > 6))
        for h in (173.4, 174.8, 176.2):
            col = lay(col, shade, 0.35 * c.age * ramp(np.abs(z - h - 0.3 * noise(p * V(0, 1, 0), 2, 7)), 0.28, 0.05) * ramp(y, 5.0, 2.5) * (x > 5))
        for a in (-0.35, 0.0, 0.35):                             # crow's feet
            w = np.abs((z - 168.2) - a * (y - 5.2) * 1.6)
            col = lay(col, shade, 0.4 * c.age * ramp(w, 0.2, 0.05) * ramp(y, 5.0, 5.5) * ramp(y, 7.6, 6.6) * (x > 4))
        col = lay(col, shade, 0.40 * ramp(z, 154.5, 150.5))
        dz = z - hasan.mouth_line(m)
        k = c.lips
        up, low = (0.92 - 0.070 * y ** 2) * k, (0.92 - 0.095 * y ** 2) * k
        lip = np.where(dz > 0, ramp(dz, up, up - 0.35), ramp(-dz, low, low - 0.45)) * ramp(x, 6.9, 7.5) * ramp(y, 2.9, 2.4)
        lips = skin * V(0.80, 0.50, 0.48) if not c.female else skin * V(0.88, 0.42, 0.42)
        col = lay(col, lips, (0.85 if c.female else 0.6) * lip * (0.9 + 0.2 * noise(p * V(1, 3, .5), 0.6, 4)))
        col = lay(col, shade * 0.4, 0.9 * ramp(np.abs(dz), 0.20, 0.03) * ramp(y, 3.2, 2.7) * ramp(x, 6.9, 7.5))
        # eyes
        q = m - EYE
        e = np.linalg.norm(q, axis=-1)
        unit = q / np.maximum(e, 1e-6)[..., None]
        open_ = lids(q)
        ball = ramp(e, EYE_R + 0.13, EYE_R + 0.05) * (q[..., 0] > 0.3) * ramp(open_, 0.05, -0.03)
        away = np.degrees(np.arccos(np.clip(unit @ V(0.998, -0.03, 0.0), -1, 1)))
        eye = np.broadcast_to(rgb("#b3aaa0"), p.shape)
        eye = lay(eye, rgb("#b07f74"), 0.45 * ramp(np.abs(q[..., 1]), 0.75, 1.25))
        eye = lay(eye, self.colour("eyes") * 0.45, ramp(away, 26, 23.5))
        eye = lay(eye, self.colour("eyes"), ramp(away, 23, 16) * (0.8 + 0.2 * np.sin(np.arctan2(unit[..., 2], unit[..., 1]) * 14)))
        eye = lay(eye, rgb("#0b0b0c"), ramp(away, 11, 9))
        eye = eye * (1 - 0.5 * ramp(open_ + 0.35 * (q[..., 2] < 0), -0.40, 0.02))[..., None]
        lash = 0.95 if c.female else 0.8
        front = (q[..., 0] > 0) * ramp(e, 2.3, 1.8)
        col = lay(col, rgb("#1d120d"), lash * (q[..., 2] > 0) * ramp(np.abs(open_ - 0.06), 0.24 if c.female else 0.15, 0.03) * front)
        col = lay(col, shade * 0.8, 0.5 * (q[..., 2] < 0) * ramp(np.abs(open_ - 0.06), 0.16, 0.02) * front)
        col = lay(col, shade * 0.8, 0.55 * (q[..., 2] > 0) * ramp(np.abs(open_ - 0.48), 0.16, 0.02) * front)
        col = lay(col, eye, ball)
        g = V(0.95, 0.10, 0.17)
        col = lay(col, V(1, 1, 1), 0.8 * ball * ramp(np.degrees(np.arccos(np.clip(unit @ (g / np.linalg.norm(g)), -1, 1))), 4.5, 2.5))
        # brows, stubble, and the shadow of the hair at its roots
        hair = self.colour("hair")
        brows = hair * (0.62 if hair.mean() > 0.3 else 0.9)
        hairs = noise(np.stack([x * .5, y - z * 0.7, z + y * .5], -1) * V(1, .5, 1.6), 0.22, 5, 2)
        arch = (170.95 if c.female else 170.75) + 0.36 * (y - 1.2) - 0.080 * (y - 1.2) ** 2
        thick = 0.42 if c.female else 0.66
        brow = ramp(np.abs(z - arch), thick - 0.04 * y, 0.05) * ramp(y, 0.9, 1.9) * ramp(y, 6.3, 4.6) * (x > 4)
        col = lay(col, brows, np.clip(brow * (0.80 + 0.55 * hairs), 0, 0.92))
        s = self.colours["stubble"]
        if s:
            fine = noise(np.stack([x, y + 0.25 * z * np.sign(y), z * 0.22], -1), 0.20, 9, 2)
            edge = 0.5 * noise(p, 0.8, 11, 2)
            beard = ramp(z + edge, 162.4 - 0.25 * np.maximum(4 - y, 0), 159.5) * ramp(y, 8.8, 7.0) * ramp(x, -1.5, 1.0) * ramp(z, 150, 153.5) * (1 - lip)
            tache = ramp(np.abs(z - (161.9 - 0.115 * y ** 2) + 0.4 * edge), 1.0, 0.2) * ramp(y, 3.7, 2.7) * ramp(x, 7, 8)
            col = lay(col, brows * 0.9 + skin * 0.12, np.clip(np.maximum(beard, tache) * s * (0.58 + 0.45 * fine), 0, .9))
        if self.colours.get("tache"):                            # a real one
            fine = noise(np.stack([x, y * 0.3, z], -1), 0.22, 23, 2)
            bush = ramp(np.abs(z - (162.0 - 0.10 * y ** 2)), 1.35, 0.7) * ramp(y, 4.0, 3.2) * ramp(x, 6.6, 7.6)
            col = lay(col, hair * (0.75 + 0.35 * fine)[..., None], np.clip(bush, 0, 0.97))
        behind = self.hair_line(m) - x + 0.35 * noise(p * V(0.2, 1, 1), 0.8, 71, 2)
        cover = ramp(z, 160, 164) * ramp(ellipsoid(m, tuple(EAR), (2.6, 1.6, 3.3)), 0.0, 0.5)
        if c.hair == "ring":
            cover = cover * ramp(z, 174, 170)
        col = lay(col, brows * 0.8, 0.85 * ramp(behind + 0.4 * noise(p * V(.4, 1.6, .4), 0.35, 14, 2), -0.6, 0.35) * cover)
        return lay(col, shade * 0.35, ramp(np.linalg.norm((m - V(10.1, 0.72, 163.5)) / V(1.0, .40, .40), axis=-1), 1.25, 0.7))

    def paint_hair(self, p, n):
        p = self.head_space(p)
        c = self.colour("hair")
        thin = strands(p, 0.45, 3) if self.c.hair not in ("curls", "curlers") else noise(p, 0.9, 3, 2)
        t = 0.95 + 0.30 * strands(p, 1.5) + 0.26 * thin + 0.12 * noise(p, 0.3, 13, 1)
        col = np.broadcast_to(c, p.shape) * t[..., None]
        col = col * (1 + 0.30 * np.exp(-((n[..., 2] - 0.72) / 0.18) ** 2))[..., None]
        if self.c.hair in ("fade", "beanie", "cap", "helmet", "buzz"):     # cut so short that the skin shines through
            col = lay(col, self.colour("skin") * 0.8, 0.55 * ramp(p[..., 2], 172, 164))
        if self.c.hair == "buzz":                                          # and where the rocket hit, nothing grows any more
            col = lay(col, self.colour("skin") * 0.86, 0.42)
            patch = np.linalg.norm((p - V(1.0, -4.6, 179.5)) / V(4.2, 3.0, 4.0), axis=-1) + 0.25 * noise(p, 1.4, 19, 2)
            col = lay(col, self.colour("skin") * V(1.02, 0.86, 0.82), 0.95 * ramp(patch, 1.1, 0.8))
        if self.c.hair == "curlers":
            net = np.minimum(np.abs(np.sin((p[..., 0] + p[..., 1]) * 2.2)), np.abs(np.sin((p[..., 0] - p[..., 1] + p[..., 2]) * 2.2)))
            roll = ramp(p[..., 2] + 0.35 * np.abs(p[..., 1]), 175.0, 177.0)
            col = lay(col, rgb("#c98fa6") * (0.85 + 0.25 * np.sin(p[..., 1] * 5))[..., None], 0.75 * roll)
            col = lay(col, rgb("#5b4a55"), 0.5 * ramp(net, 0.2, 0.06))
        if self.c.hair == "ponytail":
            col = lay(col, rgb("#1b1b1f"), ramp(np.abs(p[..., 2] - 171.3), 1.3, 0.9) * (p[..., 0] < -9.5))
        return col

    def paint_hat(self, p, n):
        p = self.head_space(p)
        m = mirror(p)
        col = np.broadcast_to(self.colour("hat"), p.shape) * (1 + 0.08 * noise(p, 1.2, 5, 2))[..., None]
        if self.c.hair == "beanie":
            a = np.arctan2(p[..., 1], p[..., 0] + 1.4) * 9
            return col * (0.82 + 0.22 * np.sin(a * 5))[..., None]
        if self.c.hair == "helmet":
            rail = ramp(np.abs(m[..., 2] - 175.5), 0.9, 0.6) * (np.abs(p[..., 0] + 1.6) < 6.5)
            if self.c.top == "army":
                return self.spots(col, p * 1.4)
            return lay(col, self.colour("hat") * 1.7 + 0.02, 0.8 * rail)
        seam = np.abs(np.sin(np.arctan2(p[..., 1], p[..., 0] + 1.4) * 3)) * np.hypot(p[..., 0] + 1.4, p[..., 1])
        col = lay(col, self.colour("hat") * 0.5, 0.6 * ramp(seam, 0.6, 0.1) * ramp(p[..., 2], 173, 174))
        badge = np.hypot(p[..., 1] / 2.6, (p[..., 2] - 177.0) / 1.7)
        return lay(col, rgb("#e8e4d8"), (p[..., 0] > 4) * ramp(badge, 1.0, 0.85) * (0.6 + 0.4 * np.sign(np.sin(m[..., 1] * 3.2))))

    def spots(self, col, p):
        """What the army wears: green, reddish brown and black on olive"""
        for k, (hue, seed, size) in enumerate((("#37472b", 91, 6.5), ("#6b4330", 92, 6.0), ("#1d1f1a", 93, 4.6))):
            col = lay(col, rgb(hue) * (1 + 0.06 * noise(p, 0.8, seed + 9, 2))[..., None], 0.94 * ramp(noise(p * V(1, 1, 0.75), size, seed, 2), 0.10 + 0.09 * k, 0.15 + 0.09 * k))
        return col

    def paint_glasses(self, p, n):
        return np.broadcast_to(rgb("#4a3a2c"), p.shape) * (0.75 + 0.5 * ramp(n[..., 2], -0.2, 0.8))[..., None]

    def paint_top(self, p, n):
        c = self.c
        m = mirror(p)
        x, y, z = p[..., 0], m[..., 1], p[..., 2]
        arm = self.sleeve(m)
        base, under = self.colour("cloth"), self.colour("under")
        fold = self.cloth_folds(p, arm)
        col = np.broadcast_to(base, p.shape) * (1 + 0.07 * noise(p, 7, 31) + 0.06 * noise(p, 0.6, 32, 2))[..., None]
        col = lay(col, base * 1.25 + 0.03, 0.35 * ramp(fold, 0.35, 1.0))
        col = lay(col, base * 0.45, 0.5 * ramp(fold, -0.15, -0.9))
        front = (n[..., 0] > 0.1) & (arm > 1.0)
        line = base * 0.42
        style = c.top
        # what is worn below shows in the opening
        if style in ("suit", "denim", "cardigan", "coat", "work", "puffer", "police", "army", "vest", "track"):
            depth = {"suit": 112.0, "denim": 98.0, "cardigan": 120.0, "coat": 135.0, "work": 137.0, "puffer": 137.0, "police": 134.0, "army": 134.0, "vest": 124.0, "track": 126.0}[style]
            wide = {"suit": 5.6, "denim": 6.4, "cardigan": 5.4, "coat": 3.6, "work": 3.2, "puffer": 3.0, "police": 3.4, "army": 3.4, "vest": 4.6, "track": 4.0}[style]
            half = wide * np.clip((z - depth) / (147 - depth), 0, 1) ** (0.8 if style != "denim" else 0.35)
            opening = front * ramp(y - half, 0.25, -0.25) * (z > depth)
            inner = np.broadcast_to(under, p.shape) * (1 + 0.05 * noise(p, 4, 40, 2))[..., None]
            col = lay(col, inner, opening)
            col = lay(col, line, front * 0.8 * ramp(np.abs(y - half), 0.55, 0.15) * (z > depth))
            if style == "vest":                                  # a checked shirt below, and its sleeves
                grid = 0.5 * (np.sign(np.sin(p[..., 1] * 1.9)) + np.sign(np.sin(z * 1.9)))
                check = lay(inner, rgb(self.colours["accent"]), 0.32 + 0.30 * grid)
                cut = np.where(z < 129, ramp(arm, 1.5, 1.1), ramp(y, c.shoulder - 5.2, c.shoulder - 4.8))
                col = lay(col, check, np.maximum(opening, cut))
                col = lay(col, line, 0.8 * ramp(np.abs(cut - 0.5), 0.5, 0.2))
            if style in ("suit", "coat"):                        # lapels
                lapel = np.abs(y - half - (3.6 * ramp(z, depth, depth + 16) * ramp(z, 146, 136)))
                col = lay(col, line, front * 0.75 * ramp(lapel, 0.45, 0.12) * (z > depth) * (z < 146))
            col = lay(col, line, front * 0.7 * ramp(np.abs(y), 0.4, 0.12) * (z < depth))
            tie = self.colours.get("accent")
            if style == "suit" and tie:
                w = 1.0 + 1.0 * ramp(z, 143, 116)
                stripes = 0.85 + 0.25 * np.sign(np.sin((z + p[..., 1]) * 1.6))
                col = lay(col, rgb(tie) * stripes[..., None], opening * ramp(y - w, 0.2, -0.1) * ramp(z, 145.5, 144.5))
            else:
                button = np.hypot(p[..., 1] - 0.2 - (0.8 if style != "work" else 0), ((z - 88) % 9.0) - 4.5)
                if style in ("cardigan", "coat", "denim"):
                    col = lay(col, rgb(self.colours["accent"]) if self.colours.get("accent") else line, front * (z < depth) * ramp(button, 0.95, 0.7))
        if style in ("suit", "coat", "work", "denim"):           # pockets
            for a, b in (((8.0, 98.0), (14.5, 100.0)),) + ((((5.5, 124.0), (12.0, 124.0)),) if style in ("work", "denim") else ()):
                col = lay(col, line, front * 0.8 * ramp(hasan.segment(y, z, a, b), 0.55, 0.2))
        if style == "work":                                      # reflective bands
            band = np.minimum(np.abs(z - 101.5), np.abs(z - 113.5))
            sleeve_band = np.minimum(np.abs(z - 100.0), np.abs(z - 117.0))
            near = np.where(arm < 1.5, sleeve_band, band)
            col = lay(col, np.broadcast_to(self.colour("accent"), p.shape) * (0.9 + 0.12 * np.sin((p[..., 1] + p[..., 0]) * 7))[..., None], ramp(near, 2.4, 2.2))
            col = lay(col, line, 0.6 * ramp(np.abs(near - 2.5), 0.3, 0.1))
        if style == "army":
            col = self.spots(col, p)
            col = lay(col, line, 0.5 * ramp(fold, -0.15, -0.9))
            vest = (arm > 1.5) & (z > 93) & (z < 139 - 0.25 * y) & (y < self.c.shoulder - 5.0)
            strong = self.colour("accent") * (1 + 0.07 * noise(p, 0.5, 33, 2) + 0.05 * noise(p, 5, 34))[..., None]
            col = lay(col, strong, 1.0 * vest)
            straps = np.abs(((z - 95.0) % 4.6) - 2.3)
            col = lay(col, strong * 0.62, 0.8 * vest * ramp(straps, 1.9, 2.2))
            pouch = np.maximum(np.abs(np.abs(y - 6.4) - 3.1) / 2.7, np.abs(z - 104.0) / 6.2)
            col = lay(col, strong * 1.22, vest * front * ramp(pouch, 1.02, 0.96))
            col = lay(col, strong * 0.35, vest * front * ramp(np.abs(pouch - 1.04), 0.07, 0.02))
            col = lay(col, strong * 0.5, vest * front * ramp(pouch, 1.0, 0.95) * ramp(np.abs(z - 107.6), 0.45, 0.15))
            name = np.maximum(np.abs(p[..., 1] + self.c.chest[1] * 0.45) / 4.4, np.abs(z - 126.0) / 1.2)
            col = lay(col, rgb("#c9c3a2"), front * ramp(name, 1.03, 0.97))
            flag = np.maximum(np.abs(x + 0.5), np.abs(z - 126.5)) / 2.6
            plus = np.minimum(np.maximum(np.abs(x + 0.5) / 0.5, np.abs(z - 126.5) / 1.6), np.maximum(np.abs(x + 0.5) / 1.6, np.abs(z - 126.5) / 0.5))
            patch_ = (arm < 1.5) * (n[..., 1] * np.sign(p[..., 1]) > 0.35)
            col = lay(col, rgb("#a3231d"), patch_ * ramp(flag, 1.02, 0.95))
            col = lay(col, rgb("#e6e2d8"), patch_ * ramp(plus, 1.05, 0.95))
            belt = rgb("#3a3c2b")
            col = lay(col, belt, ramp(np.abs(z - 90.0), 2.3, 2.0) * (arm > 1.5))
            col = lay(col, belt, 1.0 * ((arm > 1.5) & (z < 94.5) & (z > 82) & (m[..., 1] > self.c.hips[1] + self.loose + 1.3)))
            radio = (np.abs(p[..., 1] - self.c.chest[1] * 0.5) < 2.4) & (np.abs(z - 127.0) < 4.4) & (x > self.c.chest[0] + self.loose - 0.9)
            col = lay(col, rgb("#17181a"), 1.0 * radio)
        if style == "police":
            loud = self.colour("accent")
            band = np.where(arm < 1.5, np.abs(z - 117.0), np.abs(z - 113.0))
            col = lay(col, np.broadcast_to(loud, p.shape) * (0.9 + 0.12 * np.sin((p[..., 1] + p[..., 0]) * 7))[..., None], ramp(band, 2.0, 1.8))
            belt = rgb("#101114")
            col = lay(col, belt, ramp(np.abs(z - 90.0), 2.3, 2.0) * (arm > 1.5))
            stuff = (arm > 1.5) & (z < 94.5) & (z > 82) & (m[..., 1] > self.c.hips[1] + self.loose + 1.3)
            col = lay(col, belt, 1.0 * stuff)
            radio = (np.abs(p[..., 1] + self.c.chest[1] * 0.5) < 2.4) & (np.abs(z - 127.0) < 4.4) & (x > self.c.chest[0] + self.loose - 0.9)
            col = lay(col, belt * 1.6, 1.0 * radio)
            back = writing("POLIZEI", -p[..., 1], z - 125.0, 1.18)
            col = lay(col, rgb("#d9dcdc"), (n[..., 0] < -0.15) * (arm > 1.0) * ramp(back, 0.62, 0.42))
            chest = writing("POLIZEI", p[..., 1] - self.c.chest[1] * 0.52, z - 124.5, 0.42)
            col = lay(col, rgb("#d9dcdc"), front * ramp(chest, 0.34, 0.2))
        if style == "track":                                     # three stripes would be a brand, so these are two and a half
            outer = (arm < 1.5) & (m[..., 1] > self.shoulder[1] + 0.35 * (137 - z) * 0.2)
            stripe = np.minimum(np.abs(x + 1.0), np.abs(x - 1.9))
            col = lay(col, self.colour("accent"), outer * ramp(stripe, 0.75, 0.5) * (n[..., 1] * np.sign(p[..., 1]) > 0.25))
            col = lay(col, self.colour("accent"), front * 0.9 * ramp(np.abs(p[..., 1]), 0.5, 0.25) * (z < depth))
            col = lay(col, self.colour("accent"), front * 0.8 * ramp(np.abs(z - 131.5 + 0.25 * y), 0.9, 0.6) * (y > half + 0.6))
            link = np.abs(np.hypot(p[..., 1] / 3.4, (z - 143.0) / 8.2) - 1)
            gold = rgb(self.colours.get("chain", "#d6a637"))
            col = lay(col, gold * (0.75 + 0.45 * np.sign(np.sin(np.arctan2(z - 143.0, p[..., 1]) * 26)))[..., None], opening * (z < 143) * ramp(link, 0.16, 0.09))
        if style == "tank":
            skin = self.colour("skin") * V(1.02, 0.98, 0.96)
            strap = self.tank_strap(z)
            neck = np.where(n[..., 0] > 0, 131.0 + 0.16 * y ** 2, 139.0 + 0.16 * y ** 2)
            bare = np.maximum(ramp(y, strap - 0.25, strap + 0.25), ramp(z, neck - 0.3, neck + 0.3)) * (z > 104)
            bare = np.maximum(bare, ramp(arm, 1.0, 0.6) * (y > strap - 1))
            body = np.broadcast_to(skin, p.shape) * (1 + 0.05 * noise(p, 2, 71) + 0.03 * noise(p, .5, 72))[..., None]
            body = lay(body, skin * V(0.72, 0.60, 0.55), 0.45 * front * ramp(np.abs(z - 140.5 + 0.12 * y), 0.8, 0.2) * (y < 13))       # collar bones
            cross = np.minimum(np.maximum(np.abs(p[..., 1]) / 1.45, np.abs(z - 121.0) / 4.9), np.maximum(np.abs(p[..., 1]) / 4.9, np.abs(z - 121.0) / 1.45))
            col = lay(col, self.colour("accent"), front * ramp(cross, 1.03, 0.97))
            col = lay(col, body, bare)
            col = lay(col, line, 0.7 * ramp(np.abs(bare - 0.5), 0.45, 0.2) * (z > 104))
            cord = np.minimum(hasan.segment(p[..., 1], z, (-5.4, 143.0), (0.6, 113.0)), hasan.segment(p[..., 1], z, (5.4, 143.0), (0.6, 113.0)))
            col = lay(col, rgb("#17181b"), front * ramp(cord, 0.36, 0.2) * (z < 143))
            for k, hue in enumerate(("#2fae9e", "#d84f9a", "#e0b52c")):          # three vapes
                one = np.maximum(np.abs(p[..., 1] - 0.6 - (k - 1) * 1.9) / 0.75, np.abs(z - 109.5 + 0.5 * k) / 3.3)
                col = lay(col, rgb(hue), front * ramp(one, 1.05, 0.95))
        if style == "tee":
            ridge = [(-7.5, 121.0), (-1.8, 129.5), (1.2, 125.2), (3.0, 127.2), (7.5, 121.0), (-7.5, 121.0)]     # a mountain
            line_ = np.minimum.reduce([hasan.segment(p[..., 1], z, a, b) for a, b in zip(ridge, ridge[1:])])
            col = lay(col, self.colour("accent"), front * 0.9 * ramp(line_, 0.9, 0.7))
            ring = np.abs(np.hypot((p[..., 0] - 0.4) / 0.95, y) - 8.6)
            col = lay(col, line, 0.5 * ramp(ring, 0.5, 0.15) * (z > 141))
        if style == "cardigan":                                  # knitted ribs
            col = col * (0.90 + 0.16 * np.abs(np.sin(np.arctan2(p[..., 1], p[..., 0]) * 34)))[..., None]
        if style == "denim":
            col = lay(col, self.colour("accent"), 0.6 * front * ramp(np.abs(np.abs(y - 9.5 - (z - 120) * 0.05) - 0.5), 0.25, 0.08) * (np.sin(z * 6) > -0.2))
        if style == "puffer":
            zip_ = np.abs(p[..., 1])
            col = lay(col, self.colour("accent"), front * ramp(zip_, 0.55, 0.35) * (z < 146))
        # hem and cuffs
        hem = np.abs(z - self.low_hem - 1.6)
        col = lay(col, line, 0.7 * ramp(hem, 0.4, 0.12) * (arm > 1.5))
        return col

    def paint_legs(self, p, n):
        m = mirror(p)
        x, y, z = m[..., 0], m[..., 1], m[..., 2]
        base = self.colour("legs")
        kind = self.c.bottom
        denim = kind in ("jeans", "skinny")
        col = np.broadcast_to(base, p.shape) * (1 + 0.05 * noise(p * V(1, 1, .3), 0.5, 51, 2) + 0.09 * noise(p, 9, 52))[..., None]
        if denim:
            fade = ramp(n[..., 0], 0.25, 0.95) * (0.75 * np.exp(-((z - 70) / 13) ** 2) + 0.6 * np.exp(-((z - 47) / 8) ** 2))
            col = lay(col, base * 1.5 + 0.08, 0.5 * fade)
        side = np.sign(p[..., 1])
        f = ridges(np.stack([x * 0.28 + side * 4, y * 0.28, z + 0.35 * x], -1), 5.5, 21)
        col = lay(col, base * 0.5, 0.45 * ramp(f, 0.35, 0.0) * (np.exp(-((z - 48) / 8) ** 2) + ramp(z, 26, 10)))
        centre = self.hip[1] * 0.6 + 4.5
        seam = np.abs(np.arctan2(x - 0.2, y - centre)) * 8
        col = lay(col, base * 0.5, 0.65 * ramp(seam, 0.5, 0.15) * (y > centre))
        if kind == "suit":                                       # pressed crease
            col = lay(col, base * 1.35 + 0.02, 0.6 * (x > 0) * ramp(np.abs(y - centre), 0.6, 0.15) * (z < 80))
        if kind == "jogger":
            col = lay(col, rgb("#dcdad3"), (y > centre) * ramp(np.abs(seam - 1.3), 0.55, 0.4))
        if kind == "camo":
            if self.c.top == "army":
                col = self.spots(col, p)
            else:
                for k, (hue, seed, size) in enumerate((("#3b4a2c", 91, 5.5), ("#7a6a45", 92, 4.6), ("#1f211c", 93, 3.8))):
                    col = lay(col, rgb(hue), 0.92 * ramp(noise(p * V(1, 1, 0.75), size, seed, 2), 0.12 + 0.10 * k, 0.20 + 0.10 * k))
        if kind in ("work", "camo"):                             # knee pads and thigh pocket
            pad = np.maximum(np.abs(y - centre) / 5.4, np.abs(z - 49) / 7.5)
            col = lay(col, base * 0.55, (x > 0) * 0.8 * ramp(pad, 1.02, 0.95))
        col = lay(col, base * 0.45, (n[..., 0] > 0.3) * (z > 74) * 0.7 * ramp(np.abs(p[..., 1]), 0.45, 0.12))
        return lay(col, rgb("#6d6553"), 0.35 * ramp(z, 11, 4) * (0.5 + 0.5 * noise(p, 2.5, 54)))

    def paint_shoe(self, p, n):
        m = mirror(p) - V(0, self.ankle[1], 0)
        x, y, z = m[..., 0], m[..., 1], m[..., 2]
        base = self.colour("shoes")
        col = np.broadcast_to(base, p.shape) * (1 + 0.06 * noise(p, 2, 61))[..., None]
        k = 0.88 if self.c.female else 1.0
        if self.c.shoe == "sneaker":
            col = lay(col, base * 0.4 + 0.3 * (base.mean() < 0.4), (np.abs(y) > 2.2) * ramp(np.abs(z - 5.0 - 0.32 * (x - 2)), 1.05, 0.8) * ramp(np.abs(x - 1.5), 6.5, 5.8))
            sole = rgb("#cfcabd")
        else:
            col = col * (1 + 0.35 * ramp(n[..., 2], 0.6, 1.0) * (self.c.shoe == "leather"))[..., None]
            sole = rgb("#1b1815") if self.c.shoe == "leather" else rgb("#3a332a")
        lace = (np.abs(y) < 2.3) & (x > 1.5) & (x < 9.0) & (z > 6 * k)
        bar = np.abs((x % 1.9) - 0.95)
        col = lay(col, base * 0.45 if base.mean() > 0.4 else base * 1.8 + 0.12, lace * ramp(bar, 0.5, 0.3))
        col = np.where((z < (2.85 if self.c.shoe == "sneaker" else 2.0) * k)[..., None], sole, col)
        return lay(col, rgb("#6d6553"), 0.45 * ramp(z, 5, 0) * (0.55 + 0.6 * noise(p, 2, 63)))

    def paint_hand(self, p, n):
        m = mirror(p)
        skin = self.colour("skin")
        col = np.broadcast_to(skin * 1.02, p.shape) * (1 + 0.05 * noise(p, 2, 71) + 0.03 * noise(p, .5, 72))[..., None]
        low = (self.wrist - self.elbow) / np.linalg.norm(self.wrist - self.elbow)
        t = ((m - self.wrist) @ low) / self.hand_scale
        return lay(col, skin * V(0.88, 0.62, 0.56), 0.30 * np.exp(-((t - 10.4) / 1.0) ** 2) + 0.3 * ramp(t, 15, 18))


def names():
    return list(BODIES)
