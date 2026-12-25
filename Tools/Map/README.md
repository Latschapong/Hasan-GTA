# The island

The game map is built from real data: real heights, streets, rivers, lakes, forests and building footprints,
shrunk and fitted together into one island of about 6 x 6 km. `Art/Map/Island.bin` is the result, and the game reads only that file.

| File | What |
|---|---|
| `regions.py` | Where every real place sits on the island, place names, the coast, invented connecting roads |
| `fetch.py` | Downloads the real data into `data` (not in git) |
| `terrain.py` | Heights, water, forests and fields |
| `roads.py` | Streets and rails: picks and connects them, then finds smooth heights for all roads at once |
| `tidy.py` | Used by `roads.py`: removes doubled roads, sharp corners and dead ends, builds the real roundabouts |
| `motorway.py` | Used by `tidy.py`: the motorway ring past all towns, its exits with slip roads, and where other roads cross it |
| `surfaces.py` | Turns the lines into one clean surface: asphalt, pavements, bridges, and ground that meets the road |
| `bridges.py` | Columns, cross beams and end walls below the bridges |
| `airport.py` | Flughafen Züri: runway, aprons, painted lines, buildings |
| `start.py` | Ground plan of the demo street around Garage Bünzli, shared with `Tools/Blender/world.py` |
| `buildings.py` | Houses along the streets, landmarks, trees |
| `street.py` | Lamps, signs, bus stops, benches, bins, hydrants, posts, parked cars and barriers at the tracks |
| `boards.py` | Signs with names: exits of the motorway, where a town begins. Paints their picture too |
| `export.py` | Writes `Art/Map/Island.bin` |
| `overview.py` | Paints `Art/Textures/T_MapOverview.jpg`, the picture of the minimap and the map screen |
| `textures.py` | Paints asphalt, pavement, paving stones, rock, roof tiles and the soft patches (`Art/Textures/T_Map*.jpg`). Leaves, meadow and house walls come from `Tools/Blender` |

After a change: `pip install numpy scipy shapely pyproj pyarrow pillow scikit-image requests`, then in this folder

    python fetch.py && python terrain.py && python roads.py && python surfaces.py && python bridges.py && python buildings.py && python street.py && python boards.py && python export.py && python overview.py

Only the steps from the changed file onwards are needed. Building the game does not need any of this.

In the game, `Source/Automechatroniker/Map` turns the file into 3D around the player. Two helpers:

- Console command `auto.Travel Winterthur` puts you on the nearest street of a place (any name from `regions.py`).
- `bBuildIsland=False` under `[/Script/Automechatroniker.AutoGameMode]` in `Config/DefaultGame.ini` brings back only the demo street.

## Credits the game must show

- Map data © OpenStreetMap contributors, Overture Maps Foundation (ODbL, https://www.openstreetmap.org/copyright)
- Heights: Terrain Tiles by Mapzen on AWS, produced using Copernicus data and information funded by the European Union (EU-DEM),
  and SRTM courtesy of the U.S. Geological Survey

Check after `surfaces.py`: `python ledges.py` follows both lanes of every road and lists every ledge, hole or railing a car would hit. It fails if one is higher than 20 cm over one metre of road.
