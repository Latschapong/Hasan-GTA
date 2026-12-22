# The island

The game map is built from real data: real heights, streets, rivers, lakes, forests and building footprints,
shrunk and fitted together into one island of about 6 x 6 km. `Art/Map/Island.bin` is the result, and the game reads only that file.

| File | What |
|---|---|
| `regions.py` | Where every real place sits on the island, place names, the coast, invented connecting roads |
| `fetch.py` | Downloads the real data into `data` (not in git) |
| `terrain.py` | Heights, water, forests and fields |
| `roads.py` | Streets and rails: picks, connects, makes junctions and bridges, limits how steep they get |
| `buildings.py` | Houses along the streets, landmarks, trees |
| `export.py` | Writes `Art/Map/Island.bin` |
| `textures.py` | Paints `Art/Textures/T_Map*.jpg` |

After a change: `pip install numpy scipy shapely pyproj pyarrow pillow scikit-image requests`, then in this folder

    python fetch.py && python terrain.py && python roads.py && python buildings.py && python export.py

Only the steps from the changed file onwards are needed. Building the game does not need any of this.

In the game, `Source/Automechatroniker/Map` turns the file into 3D around the player. Two helpers:

- Console command `auto.Travel Winterthur` puts you on the nearest street of a place (any name from `regions.py`).
- `bBuildIsland=False` under `[/Script/Automechatroniker.AutoGameMode]` in `Config/DefaultGame.ini` brings back only the demo street.

## Credits the game must show

- Map data © OpenStreetMap contributors, Overture Maps Foundation (ODbL, https://www.openstreetmap.org/copyright)
- Heights: Terrain Tiles by Mapzen on AWS, produced using Copernicus data and information funded by the European Union (EU-DEM),
  and SRTM courtesy of the U.S. Geological Survey
