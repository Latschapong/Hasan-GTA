"""Cows and goats for the meadows. Sculpted like the people: one skin over a few bones, several painted looks.

Centimetres, +X = where the animal looks, +Y = its left, z = 0 is the ground.
"""
import numpy as np

import hasan
from hasan import lay, rgb, spot
from sdf import V, carve, chain, cone, ellipsoid, join, mirror, noise, ramp

BONES = ["Body", "Neck", "Head", "Tail", "FrontL", "FrontLowL", "FrontR", "FrontLowR", "BackL", "BackLowL", "BackR", "BackLowR"]


def pair(a, b, w):
    w = np.asarray(w, float)
    return np.stack([np.full(w.shape, BONES.index(a), float), np.full(w.shape, BONES.index(b), float), 1 - w], -1)


class Animal:
    """Everything is sculpted at the size of a cow; a goat is a smaller, slimmer one with other horns."""
    MESHES = []

    def __init__(self, kind, look):
        self.goat = kind == "Goat"
        self.size = 0.50 if self.goat else 1.0
        self.look = look
        s = self.size
        lo, hi = (-128 * s, -46 * s, -2 * s), (172 * s, 46 * s, (190 if self.goat else 172) * s)
        self.PARTS = [("hide", self.hide, lo, hi, 1.5 * s, 3400 if not self.goat else 3000, self.skin, 1.0)]
        self.PAINTERS = {"hide": self.paint}

    def joints(self):
        rows = [(0, 0, 100), (66, 0, 112), (108, 0, 132), (-102, 0, 126)]
        for side in (1, -1):
            rows += [(48, 16 * side, 88), (50, 15 * side, 48)]
        for side in (1, -1):
            rows += [(-68, 19 * side, 98), (-81, 16 * side, 50)]
        return [tuple(c * self.size for c in r) for r in rows]

    def trunk(self, m):
        wide = 0.8 if self.goat else 1.0
        q = m * V(1, 1 / wide, 1)
        d = ellipsoid(q, (-12, 0, 101), (74, 34, 33))
        d = join(d, ellipsoid(q, (48, 0, 100), (36, 27, 36)), 22)
        d = join(d, ellipsoid(q, (-74, 0, 108), (32, 28, 29)), 20)
        d = join(d, ellipsoid(q, (-14, 0, 86), (54, 31, 26)), 16)
        d = join(d, cone(m, (-86, 0, 128), (48, 0, 130), 7, 8), 16)
        d = join(d, ellipsoid(q, (-62, 21, 128), (11, 6, 6)), 12)              # hip bones
        d = join(d, ellipsoid(q, (42, 20, 112), (13, 8, 24)), 14)              # shoulder blade
        ribs = ramp(m[..., 0], -50, -30) * ramp(m[..., 0], 34, 18) * ramp(m[..., 1], 14, 26)
        return d - 0.18 * ribs * np.sin(m[..., 0] * 0.62)

    def front(self, m):
        d = cone(m, (47, 16, 92), (50, 15, 52), 13, 7.2)
        d = join(d, ellipsoid(m, (50.5, 15, 48), (6.6, 6.4, 7.5)), 5)
        d = join(d, cone(m, (50, 15, 46), (49, 15, 15), 5.0, 4.4), 5)
        return join(d, self.hoof(m, 50, 15), 3)

    def back(self, m):
        d = cone(m, (-72, 17, 104), (-60, 18, 66), 21, 11)
        d = join(d, cone(m, (-60, 18, 66), (-81, 16, 51), 10, 6.2), 9)
        d = join(d, cone(m, (-82, 16, 52), (-78, 16, 15), 5.6, 4.6), 5)
        return join(d, self.hoof(m, -76, 16), 3)

    def hoof(self, m, x, y):
        d = cone(m, (x, y, 13), (x + 2.5, y, 4), 5.4, 7.4)
        split = np.hypot(m[..., 1] - y, (m[..., 2] - 2) * 0.35) - 0.8          # two toes
        return np.maximum(d, -np.where(m[..., 0] > x + 3, split, 9.0))

    def neck(self, m):
        d = cone(m, (58, 0, 112), (104, 0, 130), 24 if not self.goat else 19, 13.5)
        fold = ellipsoid(m, (76, 0, 90), (24, 4.5, 17)) if not self.goat else ellipsoid(m, (72, 0, 100), (14, 5, 12))
        return join(d, fold, 14)

    def head(self, m):
        long = 0.86 if self.goat else 1.0
        q = m.copy()
        q[..., 0] = 108 + (q[..., 0] - 108) / long
        d = cone(q, (111, 0, 133), (150, 0, 109), 13.5, 8.6)
        d = join(d, ellipsoid(q, (116, 0, 136), (11, 13, 10)), 6)              # forehead
        d = join(d, cone(q, (117, 4, 122), (143, 2, 103), 8.5, 6), 6)          # jaw
        d = join(d, ellipsoid(q, (152, 0, 107), (9, 9.6, 8.8)), 6)             # muzzle
        d = join(d, ellipsoid(q, (125, 11, 131), (5, 3.0, 4)), 3)              # above the eyes
        d = carve(d, ellipsoid(q, (159, 5.0, 111), (2.6, 1.5, 2.0)), 1)
        ear = ellipsoid(m, (108, 25, 136), (6.0, 13.5, 2.6))
        if self.goat:
            ear = ellipsoid(m, (108, 23, 132), (4.6, 13, 2.6))
            d = join(d, chain(m, [(128, 0, 104), (130, 0, 90), (128, 0, 78)], (5, 3.4, 0.6)), 4)
        d = join(d, ear, 4)
        return join(d, self.horn(m), 1.5)

    def horn(self, m):
        if self.goat:
            return chain(m, [(110, 6, 144), (104, 8, 162), (92, 11, 176), (78, 15, 182)], (4.4, 3.8, 2.8, 0.9), 2)
        return chain(m, [(108, 10, 142), (109, 19, 145), (114, 24.5, 151), (117, 24, 158)], (3.7, 3.1, 2.2, 0.8), 2)

    def tail(self, p):
        if self.goat:
            return chain(p, [(-98, 0, 124), (-110, 0, 136), (-116, 0, 140)], (6, 5.5, 1.5), 3)
        d = chain(p, [(-98, 0, 127), (-109, 0, 116), (-112, 0, 90), (-111, 0, 58)], (4.6, 3.4, 2.4, 2.0), 3)
        return join(d, ellipsoid(p, (-111, 0, 46), (5, 4.6, 15)), 6)

    def udder(self, m):
        d = ellipsoid(m, (-50, 0, 70), (17, 13, 13))
        return join(d, cone(m, (-46, 6, 60), (-46, 6.5, 53), 2.2, 1.6), 3)

    def bell(self, m):
        return cone(m, (90, 0, 99), (91, 0, 88), 5.0, 7.6)

    def hide(self, p):
        p = np.asarray(p, float) / self.size
        m = mirror(p)
        d = join(self.trunk(m), self.neck(m), 18)
        d = join(d, join(self.front(m), self.back(m)), 11)
        d = join(d, self.head(m), 7)
        d = join(d, self.tail(p), 4)
        d = join(d, self.udder(m), 6)
        d = d - 0.2 * noise(p, 7, 3, 2) * ramp(p[..., 2], 20, 60)
        d = np.maximum(join(d, self.bell(m), 0.5), -p[..., 2])
        return d * self.size

    # ------------------------------------------------------------ bones
    def skin(self, p):
        p = np.asarray(p, float) / self.size
        m = mirror(p)
        x, z = p[:, 0], p[:, 2]
        out = pair("Body", "Body", np.zeros(len(p)))
        left = p[:, 1] >= 0
        body = np.minimum(self.trunk(m), self.udder(m))
        for name, leg, knee, front in (("Front", self.front(m), (54, 42), True), ("Back", self.back(m), (60, 46), False)):
            here = (x > 18) & (x < 72) if front else x < -36
            share = ramp(body - leg, -7, 5) * ramp(z, 104, 78) * ramp(m[:, 1], 1, 7)
            for side, on in (("L", left), ("R", ~left)):
                upper = pair("Body", name + side, share)
                lower = pair(name + side, f"{name}Low{side}", ramp(z, *knee))
                k = here & on & (leg < 6) & (share > 0)
                out[k] = np.where((z < knee[0] + 6)[:, None], lower, upper)[k]
        along = (x - 58) * 0.93 + (z - 112) * 0.36
        k = (x > 58) & (z > 66)
        out[k] = pair("Body", "Neck", ramp(along, 2, 26))[k]
        on_head = self.head(m) < 3
        k = (x > 90) & on_head
        out[k] = pair("Neck", "Head", ramp(along, 40, 54))[k]
        if self.goat:                                              # the horns reach back over the neck
            k = (self.horn(m) < 2) & (z > 138)
            out[k] = pair("Neck", "Head", np.ones(len(p)))[k]
        tail = self.tail(p) < 2.5
        k = tail & (x < -97)
        out[k] = pair("Body", "Tail", ramp(x, -97, -106) if not self.goat else ramp(z, 124, 134))[k]
        k = self.bell(m) < 1.0
        out[k] = pair("Body", "Neck", np.ones(len(p)))[k]
        return out

    # ------------------------------------------------------------ paint
    def paint(self, p, n):
        p = np.asarray(p, float) / self.size
        m = mirror(p)
        x, y, z = m[..., 0], m[..., 1], m[..., 2]
        base, second, dark, patches = (rgb(self.look[k]) if k != "patches" else self.look[k] for k in ("coat", "second", "dark", "patches"))
        fur = 1 + 0.05 * noise(p * V(0.35, 1, 1), 1.6, 4, 2) + 0.07 * noise(p, 9, 5)
        col = np.broadcast_to(base, p.shape).copy()
        if patches:
            field = noise(p * V(1, 0.55, 1), 34, int(patches), 2) + 0.12 * noise(p, 5, 9)
            white = np.maximum(ramp(field, -0.02, 0.05), np.maximum(ramp(x, 104, 109), ramp(z, 52, 46)))
            col = lay(col, second, white)
        else:
            col = lay(col, dark, 0.75 * ramp(z, 66, 34) + 0.55 * ramp(x, 70, 118) * ramp(x, 146, 138))
            col = lay(col, second, 0.45 * ramp(z, 96, 70) * ramp(z, 58, 66) + 0.35 * ramp(z, 124, 136) * ramp(x, 60, 40))
        head = x > 100
        col = lay(col, second if not patches else rgb("#d9b8a4"), ramp(np.linalg.norm((m - V(149, 0, 107)) / V(11, 14, 12), axis=-1), 1.15, 0.95) * head)
        nose = np.linalg.norm((m - V(159, 0, 109)) / V(7, 9, 6.5), axis=-1)
        col = lay(col, rgb("#2b2523" if not patches else "#c79482"), ramp(nose, 1.05, 0.9))
        col = lay(col, rgb("#120d0c"), ramp(np.linalg.norm((m - V(158, 5.2, 111)) / V(4, 1.9, 2.2), axis=-1), 1.1, 0.8))
        col = lay(col, rgb("#120d0c"), 0.7 * ramp(np.abs(z - (103.5 + 0.10 * (x - 150))), 0.7, 0.2) * ramp(x, 138, 146) * (z < 107))   # mouth
        eye = np.linalg.norm((m - V(126.5, 13.0, 127.5)) / V(3.3, 5, 2.5), axis=-1)
        col = lay(col, dark * 0.5, 0.8 * ramp(eye, 1.7, 1.1) * head)
        col = lay(col, rgb("#17100d"), ramp(eye, 1.05, 0.9) * head)
        col = lay(col, V(0.95, 0.95, 0.95), ramp(np.linalg.norm((m - V(127.6, 13.0, 128.7)) / V(0.7, 5, 0.6), axis=-1), 1.1, 0.7) * head)
        col = lay(col, rgb("#c99c86"), 0.6 * ramp(n[..., 0], 0.1, 0.6) * (self.head(m) < 1) * ramp(y, 16, 20) * ramp(z, 142, 139) * head)     # inside the ears
        horn = self.horn(m) < 1.2
        if self.goat:
            col = np.where(horn[..., None], rgb("#6d6255") * (0.8 + 0.25 * np.sin(z * 1.4))[..., None], col)
        else:
            col = np.where((horn & (y > 12))[..., None], lay(np.broadcast_to(rgb("#d8cba8"), p.shape), rgb("#2e2822"), ramp(z, 150, 157)), col)
        col = lay(col, rgb("#2a2422"), ramp(z, 11.5, 10))                      # hooves
        col = lay(col, rgb("#d3a08c"), ramp(self.udder(m) - np.minimum(self.back(m), self.trunk(m)), 3, -1) * ramp(z, 78, 72))
        if not self.goat:
            col = lay(col, dark * 0.55, ramp(z, 62, 54) * (x < -104))          # tuft of the tail
        col = col * fur[..., None]
        axis = (x - 62) * 0.93 + (z - 112) * 0.36
        col = lay(col, rgb("#4a2c1a"), (np.abs(axis - 27) < 3.2) * (x > 72) * 1.0)
        bell = self.bell(m) < 0.6
        col = np.where(bell[..., None], rgb("#b08a3c") * (0.8 + 0.3 * ramp(n[..., 2], -0.4, 0.8) + 0.15 * noise(p, 1.2, 8))[..., None], col)
        return col


LOOKS = {
    "Cow": [dict(coat="#8a6a4f", second="#c9b498", dark="#4b382b", patches=0),        # Braunvieh
            dict(coat="#9a4f2a", second="#ece4d6", dark="#6b3720", patches=11),       # Simmentaler
            dict(coat="#a39382", second="#d8cdbd", dark="#5d5148", patches=0)],       # Rhaetisches Grauvieh
    "Goat": [dict(coat="#e6e0d4", second="#f2ede2", dark="#d2c8b8", patches=0),       # Saanenziege
             dict(coat="#8d5a35", second="#c7a884", dark="#241c18", patches=0)],      # Gemsfarbige Gebirgsziege
}


def looks(kind):
    return [Animal(kind, look) for look in LOOKS[kind]]
