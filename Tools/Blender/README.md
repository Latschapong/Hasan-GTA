# Art made with code

Hasan, his car and the demo street are Python scripts that build low-poly models with Blender's Python module.

| File | What |
|---|---|
| `hasan.py` | Hasan (about 3,000 triangles, 13 bones) |
| `car.py` | The Göppel GTI and its wheel |
| `world.py` | Garage Bünzli and the streets around it |
| `lowpoly.py` | Modelling helpers |
| `preview.py` | Renders a model to a picture |
| `export_cpp.py` | Writes `Source/Automechatroniker/ModelData/*.inl` |

After changing a model: `pip install bpy` (Python 3.13), then `python export_cpp.py`, then build the game.
You only need this to change the art. Building the game does not need Blender.
