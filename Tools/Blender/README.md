# Art made with code

Hasan, his car and the demo street are Python scripts that build the models with Blender's Python module.

| File | What |
|---|---|
| `hasan.py` | Hasan: shapes, painting, which bone moves what (about 17,000 triangles, 13 bones). Eight looks: the game combines tops, trousers, shoes, beards and hair colours from their pictures |
| `people.py` | The people on the street: eight bodies with three outfits each, and three for the police (about 5,000 triangles) |
| `sdf.py` | Sculpting: smooth shapes that melt into each other |
| `bake.py` | Unfolds a sculpture and paints it into one texture |
| `car.py` | The Göppel GTI, its two doors and its wheel |
| `helicopter.py` | The police helicopter, its two rotors and its searchlight |
| `radar.py` | The speed camera and its foot |
| `gunparts.py` | Silencer, torch, sights and magazines for the guns, and the stand on Edi's table |
| `headwear.py` | Hats and glasses for Hasan |
| `tank.py` | The tank of the army: hull, turret, gun, one road wheel. The soldiers are in `people.py` |
| `station.py` | The petrol station: roof and price column, a pump, its wreck, the nozzle. Its shop is the second look in `laedeli.py` |
| `street.py` | A bin on wheels, its lid, a full bag, and the sign of a taxi |
| `bank.py` | The bank: hall and counter, the vault with its round door, and the notes in it |
| `laedeli.py` | The village shop, its door, the safe with its dial, and the bag for the loot |
| `gym.py` | The gym with a bench, a treadmill and a mirror over the whole wall, its bar and one plate |
| `stylists.py` | The clothes shop and the barber. The same walls, window and door as the village shop |
| `flats.py` | The rooms of the flats that Hasan can buy, and the door outside |
| `kebab.py` | The kebab stand with its drive-through, the meat on the roof, and what one eats there |
| `villa.py` | A house to break into, with everything one can carry out of it, and the lock of its door |
| `towing.py` | The crane of the tow car with its hook, the job board and a pizza box |
| `yard.py` | The yard where the police keep cars, and its gate |
| `cracks.py` | The picture of cracked glass (run it alone) |
| `blood.py` | Splashes, pools, drips and footprints of blood (run it alone) |
| `planks.py` | The picture of the boards of a crate (run it alone) |
| `scratches.py` | The picture of scratched paint: bright spots go first (run it alone) |
| `world.py` | Garage Bünzli and the streets around it, and the backdrop used when the island is switched off |
| `foliage.py` | The map's leaves, branches, grass tufts and whole trees as one see-through picture (run it alone) |
| `grass.py` | The meadow from above (run it alone) |
| `facades.py` | The map's house walls. Their see-through part says how matt a place is, so that windows shine (run it alone, about 15 minutes) |
| `lowpoly.py` | Modelling helpers |
| `preview.py` | Renders a model to a picture |
| `export_cpp.py` | Writes `Source/Automechatroniker/ModelData/*.inl` and `Art/Textures/*.jpg` |

After changing a model: `pip install bpy pillow scipy scikit-image` (Python 3.13), then `python export_cpp.py`
(or only a part: `python export_cpp.py car`), then build the game.
You only need this to change the art. Building the game does not need Blender.

Every car window has its own colour, because the game makes these colours see-through (`AutoModels::Build`) and breaks the windows one by one (see `CarDamage.cpp`).
