"""Turns the models into C++ data files, so the game needs no imported assets.

Run:  python export_cpp.py [bank|car|chute|flats|gunparts|gym|hasan|headwear|helicopter|kebab|laedeli|people|places|props|radar|roadside|station|street|tank|towing|velo|villa|weapons|world|yard ...]     (people: also single ones, like people:Office)     (needs Python 3.13 and `pip install bpy pillow scipy scikit-image`)
Writes Source/Automechatroniker/ModelData/*.inl and Art/Textures. Never edit those by hand.
"""
import os
import sys

import bpy  # noqa: F401  (must be loaded first: it brings mathutils)

import numpy as np
from PIL import Image

import bake
import bank
import car
import carwash
import cattle
import chute
import flats
import gym
import hall
import gunparts
import hasan
import headwear
import helicopter
import kebab
import laedeli
import people
import preview
import props
import radar
import roadside
import station
import street
import stylists
import tank
import towing
import velo
import villa
import weapons
import world
import yard

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Source", "Automechatroniker", "ModelData")
TEXTURES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Art", "Textures")
GROUND_IN_CAR = -61.4  # where the road is, seen from the middle of the physics box of a parked AHasanCar


def numbers(name, kind, values, per_line=24):
    out = [f"static const {kind} {name}[] = {{"]
    for i in range(0, len(values), per_line):
        out.append("\t" + ",".join(map(str, values[i:i + per_line])) + ",")
    return out + ["};"]


def export(model, scale, offset=(0, 0, 0), paint=None, extra=()):
    """scale: units per cm. Unreal is left-handed: Y changes sign and the triangle order stays,
    which gives exactly the clockwise front faces Unreal wants."""
    mesh, names = model.to_mesh()
    normals = mesh.corner_normals
    sections = {i: ({}, [], [], [], []) for i in range(len(names))}  # lookup, pos, nrm, skin, idx
    bones = {b: i for i, b in enumerate(model.bones)}
    for poly in mesh.polygons:
        look, pos, nrm, skin, idx = sections[poly.material_index]
        ids = []
        for li in poly.loop_indices:
            vi = mesh.loops[li].vertex_index
            n = normals[li].vector
            key = (vi, round(n.x * 127), round(-n.y * 127), round(n.z * 127))
            if key not in look:
                look[key] = len(look)
                v = mesh.vertices[vi].co
                pos += [round((v.x + offset[0]) * scale), round(-(v.y + offset[1]) * scale), round((v.z + offset[2]) * scale)]
                nrm += key[1:]
                a, b, w = model.skin[vi]
                # left in Blender is +Y; the bone names already say L/R, so they stay correct after the flip
                skin += [bones[a], bones[b], round(w * 255)]
            ids.append(look[key])
        for k in range(1, len(ids) - 1):
            idx += [ids[0], ids[k], ids[k + 1]]
    all_pos, all_nrm, all_skin, all_idx, table = [], [], [], [], []
    for i, (look, pos, nrm, skin, idx) in sections.items():
        table.append(f"\t{{ 0x{names[i][1:]}, {len(all_pos) // 3}, {len(pos) // 3}, {len(all_idx)}, {len(idx)} }},")
        all_pos += pos
        all_nrm += nrm
        all_skin += skin
        all_idx += idx
    n = model.name
    lines = [f"// Made by Tools/Blender/export_cpp.py. Do not edit by hand.", f"// {n}: {len(all_idx) // 3} triangles, {len(all_pos) // 3} vertices", "",
             f"namespace AutoData_{n}", "{"]
    lines += numbers("Positions", "int32", all_pos) + numbers("Normals", "int8", all_nrm)
    if len(model.bones) > 1:
        lines += numbers("Skin", "uint8", all_skin)
    lines += numbers("Indices", "int32", all_idx)
    lines += ["static const FAutoModelSection Sections[] = {"] + table + ["};"]
    skin_ref = "Skin" if len(model.bones) > 1 else "nullptr"
    lines += [f"static const FAutoModel Model = {{ Positions, Normals, {skin_ref}, Indices, Sections, {len(table)}, {1 / scale}f, {names.index(paint) if paint else -1}, nullptr, nullptr }};"]
    lines += list(extra) + ["}", ""]
    with open(os.path.join(OUT, n + ".inl"), "w", newline="\n") as f:
        f.write("\n".join(lines))
    print(f"{n}: {len(all_idx) // 3} triangles, {len(all_pos) // 3} vertices, {len(table)} colours")


def export_sculpture(module, name, size, scale, extra=(), others=None, regions=False):
    """A sculpted character: one section, one painted texture, UVs. others: more paintings of the same shape, None if it has only one anyway.
    regions: also a picture that says which part every pixel belongs to, where every part starts, and what is below the hair."""
    r = bake.sculpture(module, size, others or ())
    os.makedirs(TEXTURES, exist_ok=True)
    files = [f"T_{name}{i + 1 if others else ''}.jpg" for i in range(len(r["looks"]))]
    for file, img in zip(files, r["looks"]):
        Image.fromarray(img).save(os.path.join(TEXTURES, file), quality=93 if size > 1024 else 90, subsampling=0)
    file = files[0]
    if others is not None:
        extra = list(extra) + ["static const TCHAR* const Looks[] = { " + ", ".join(f'TEXT("{f}")' for f in files) + " };"]
    look, pos, nrm, skin, uvs, idx = {}, [], [], [], [], []
    for f, corner in zip(r["F"], r["uv"]):
        for v, (tu, tv) in zip(f, corner):
            key = (int(v), round(tu * 65535), round((1 - tv) * 65535))      # Unreal counts v from the top
            if key not in look:
                look[key] = len(look)
                x, y, z = r["V"][v]
                pos += [round(x * scale), round(-y * scale), round(z * scale)]
                n = r["N"][v]
                nrm += [round(n[0] * 127), round(-n[1] * 127), round(n[2] * 127)]
                a, b, w = r["S"][v]
                skin += [int(a), int(b), round(w * 255)]
                uvs += key[1:]
            idx.append(look[key])
    count = len(pos) // 3
    if regions:
        Image.fromarray(r["regions"] * 30).save(os.path.join(TEXTURES, f"T_{name}Parts.png"))
        owner = [int(np.searchsorted(r["counts"], key[0], side="right")) - 1 for key in look]
        assert owner == sorted(owner)
        starts = [owner.index(i) for i in range(len(r["parts"]))] + [count]
        extra = list(extra) + ["// " + ", ".join(r["parts"]), "static const int32 PartStarts[] = { " + ", ".join(map(str, starts)) + " };"]
        hair = r["parts"].index("hair")
        below = module.scalp(r["V"][[key[0] for key in list(look)[starts[hair]:starts[hair + 1]]]])
        extra += numbers("Scalp", "int32", [round(c * scale * s) for p in below for c, s in zip(p, (1, -1, 1))])
    lines = ["// Made by Tools/Blender/export_cpp.py. Do not edit by hand.", f"// {name}: {len(idx) // 3} triangles, {count} vertices", "",
             f"namespace AutoData_{name}", "{"]
    lines += numbers("Positions", "int32", pos) + numbers("Normals", "int8", nrm) + numbers("Skin", "uint8", skin)
    lines += numbers("UVs", "uint16", uvs) + numbers("Indices", "int32", idx)
    lines += [f"static const FAutoModelSection Sections[] = {{ {{ 0x55555a, 0, {count}, 0, {len(idx)} }} }};",
              f"static const FAutoModel Model = {{ Positions, Normals, Skin, Indices, Sections, 1, {1 / scale}f, -1, UVs, TEXT(\"{file}\") }};"]
    with open(os.path.join(OUT, name + ".inl"), "w", newline="\n") as f:
        f.write("\n".join(lines + list(extra) + ["}", ""]))
    print(f"{name}: {len(idx) // 3} triangles, {count} vertices, texture {size}")


def f3(v):
    return ", ".join(f"{x:.2f}f" for x in v)


def joint_list(joints):
    return f"static const FVector3f Joints[] = {{ " + ", ".join(f"FVector3f({f3((j[0], -j[1], j[2]))})" for j in joints) + " };"


def main():
    parts = set(sys.argv[1:]) or {"bank", "car", "cattle", "chute", "flats", "gunparts", "gym", "hasan", "headwear", "helicopter", "kebab", "laedeli", "people", "places", "props", "radar", "roadside", "station", "street", "stylists", "tank", "towing", "velo", "villa", "weapons", "world", "yard"}
    preview.reset()
    os.makedirs(OUT, exist_ok=True)
    if "hasan" in parts:
        export_sculpture(hasan, "Hasan", 2048, 100, [joint_list(hasan.joints())], hasan.LOOKS, regions=True)
    for name in people.names():
        if "people" in parts or f"people:{name}" in parts:
            looks = [people.Person(name, i) for i in range(len(people.BODIES[name]["looks"]))]
            export_sculpture(looks[0], f"Person{name}", 1024, 100, [joint_list(looks[0].joints())], looks[1:])
    if "cattle" in parts:
        for name, size in (("Cow", 1024), ("Goat", 512)):
            looks = cattle.looks(name)
            export_sculpture(looks[0], name, size, 100, [joint_list(looks[0].joints())], looks[1:])
    if "car" in parts:
        export(car.build(), 100, offset=(0, 0, GROUND_IN_CAR), paint=car.PAINT)
        export(car.build_door(1), 100, paint=car.PAINT)
        export(car.build_door(-1), 100, paint=car.PAINT)
        export(car.build_bonnet(), 100, offset=(0, 0, GROUND_IN_CAR), paint=car.PAINT)
        export(car.build_hatch(), 100, offset=(0, 0, GROUND_IN_CAR), paint=car.PAINT)
        export(car.build_bumper(1), 100, offset=(0, 0, GROUND_IN_CAR))
        export(car.build_bumper(-1), 100, offset=(0, 0, GROUND_IN_CAR))
        export(car.build_wheel(), 100)
    if "gunparts" in parts:
        for part in gunparts.build_all():
            export(part, 100)
    if "headwear" in parts:
        for part in headwear.build_all():
            export(part, 100)
    if "helicopter" in parts:
        for part in helicopter.build_all():
            export(part, 100)
    if "bank" in parts:
        for part in bank.build_all():
            export(part, 10 if part.name == "Bank" else 100)
    if "station" in parts:
        for part in station.build_all():
            export(part, 10 if part.name == "Forecourt" else 100)
    if "gym" in parts:
        house, bar, plate = gym.build_all()
        export(house, 10)
        export(bar, 100)
        export(plate, 100)
    if "street" in parts:
        for part in street.build_all():
            export(part, 100)
    if "chute" in parts:
        for part in chute.build_all():
            export(part, 40 if part.name == "ChuteCanopy" else 100)
    if "roadside" in parts:
        for part, scale in roadside.build_all():
            export(part, scale)
    if "velo" in parts:
        for part in velo.build_all():
            export(part, 100)
    if "tank" in parts:
        for part in tank.build_all():
            export(part, 100)
    if "laedeli" in parts:
        for part in laedeli.build_all():
            export(part, 10 if part.name in ("Laedeli", "StationShop") else 100)
    if "flats" in parts:
        for part in flats.build_all():
            export(part, 10)
    if "kebab" in parts:
        for part in kebab.build_all():
            export(part, 100 if part.name.startswith("Food") else 10)
    if "stylists" in parts:
        for part in stylists.build_all():
            export(part, 10)
    if "places" in parts:
        for part in hall.build_all() + carwash.build_all():
            export(part, 10)
    if "props" in parts:
        for part in props.build_all():
            export(part, 100)
    if "radar" in parts:
        for part in radar.build_all():
            export(part, 100)
    if "towing" in parts:
        for part in towing.build_all():
            export(part, 100)
    if "weapons" in parts:
        for gun in weapons.build():
            export(gun, 100)
    if "villa" in parts:
        export_villa()
    if "world" in parts:
        export_world()
    if "yard" in parts:
        for part in yard.build_all():
            export(part, 10)


def export_villa():
    house, *others = villa.build_all()
    extra = []
    for name, furniture, what in (("Walls", False, "Walls, windows and the roof"), ("Furniture", True, "What one can bump into")):
        extra += [f"// {what}: centre, size, yaw, pitch", f"static const FAutoBox {name}[] = {{"]
        for x0, x1, y0, y1, z0, z1, movable in house.solid:
            if movable == furniture:
                extra += [f"\t{{ {{{f3(((x0 + x1) / 2, -(y0 + y1) / 2, (z0 + z1) / 2))}}}, {{{f3((x1 - x0, y1 - y0, z1 - z0))}}}, 0.f, 0.f }},"]
        extra += ["};"]
    export(house, 10, extra=extra)
    for part in others:
        export(part, 100 if part.name.startswith("Lock") else 10)


def export_world():
    w, backdrop = world.build()
    def walls(solid):
        return (["// Invisible walls: centre, size, yaw, pitch", "static const FAutoBox Boxes[] = {"] +
                [f"\t{{ {{{f3((c[0], -c[1], c[2]))}}}, {{{f3(s)}}}, {-yaw:.1f}f, {pitch:.1f}f }}," for c, s, yaw, pitch in solid] + ["};"])
    boxes = walls(w.solid)
    boxes += ["// Parked cars: position on the ground, yaw, colour", "static const FAutoParkedCar ParkedCars[] = {"]
    boxes += [f"\t{{ {{{f3((x, -y, z))}}}, {-yaw:.1f}f, 0x{col[1:]} }}," for x, y, yaw, col, z in w.parked] + ["};"]
    export(w.m, 10, extra=boxes)
    export(backdrop, 10, extra=walls(w.closed))


if __name__ == "__main__":
    main()
