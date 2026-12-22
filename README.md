# Grand Theft Automechatroniker

GTA San Andreas style, low-poly satire open world set in Switzerland, made in Unreal Engine 5.9 (C++).
Hasan, an Automechatroniker apprentice at Garage Bünzli in Schlieren, turns to crime.

## Who owns what

- **Code** (`Source/`, `Config/`, `Automechatroniker.uproject`): written by Claude, one small step per pull request.
- **Assets** (`Content/**/*.uasset`, `*.umap`): made by Tob in the editor. Stored with Git LFS.
- Your own content lives under `Content/Automechatroniker/`.

## Build (Windows)

1. Right-click `Automechatroniker.uproject` > **Generate Visual Studio project files**.
2. Open `Automechatroniker.sln`, pick **Development Editor** and **Win64**, press **Ctrl+Shift+B**.
3. Double-click `Automechatroniker.uproject` to open the editor, press **Play**.

Needs: Unreal Engine 5.9, Visual Studio 2026 with "Game development with C++" (MSVC 14.50), Git LFS.

## Controls (on foot)

| Action | Keyboard / mouse | Gamepad |
|---|---|---|
| Walk | W A S D | Left stick |
| Look | Mouse | Right stick |
| Sprint (hold) | Left Shift | A / Cross |
| Jump | Space | X / Square |
| Get into car | F | Y / Triangle |
| Camera distance | V | View / Share |

### Weapons

Hasan carries a pistol, an SMG, a shotgun, an assault rifle, grenades, flashbangs, sticky bombs and an RPG. Spare ammunition never runs out for now.

| Action | Keyboard / mouse | Xbox |
|---|---|---|
| Aim | Right mouse button | LT |
| Shoot / throw | Left mouse button | RT |
| Reload | R | B |
| Next / previous weapon | Mouse wheel | D-pad right / left |
| Empty hands, pistol, SMG, shotgun, rifle | 1, 2, 3, 4, 5 | |
| Grenade, flashbang, sticky bomb, RPG | 6, 7, 8, 9 | |
| Set off the sticky bombs (on foot or in the car) | G | D-pad down |

Sticky bombs stay where they land, also on a car that drives away. Explosions throw cars and Hasan around; a car that takes
too much blows up and burns out, and so does one that is shot too often (`AExplosive`, `AHasanCar::TakeBlast`).

## Controls (driving)

| Action | Keyboard | Gamepad |
|---|---|---|
| Get in / out | F | Y / Triangle |
| Gas | W or Up | Right trigger |
| Brake / reverse | S or Down | Left trigger |
| Steer | A D or Left Right | Left stick |
| Handbrake | Space | RB / R1 |
| Look around | Mouse | Right stick |
| Camera distance | V | View / Share |

The camera has four distances (near, normal, far, very far), separate for walking and driving. The game remembers them.

Above 20 km/h Hasan does not wait for the car to stop: he jumps out and rolls.
Hasan gets in through the nearer door. From the passenger side he slides across to the wheel.

The car uses its own arcade physics (`AHasanCar`), no assets or plugins needed. Crashes fold the metal where it was hit,
scratch the paint, break lamps and windows, bend the bonnet open, tear bumpers off (`ALoosePart`) and make a badly hurt engine smoke
(`UCarDamageComponent`, `ACrashEffects`). After a crash the car always stays drivable; only explosions and guns wreck it.

## The demo

Press **Play** in the template map (it opens by default). The game builds a small piece of Schlieren around you:
Garage Bünzli, apartment blocks, a ring road, a parking lot with a stunt ramp and the old gasworks tower.
Your own maps are not touched. To switch it off, untick `Build Demo Street` in the game mode.

## Art

Hasan, his car (the "Göppel GTI") and the street are models made by scripts in `Tools/Blender`
and stored as C++ data in `Source/Automechatroniker/ModelData`. Painted textures are pictures in `Art/Textures`.
The island around the street is made from real map data by the scripts in [`Tools/Map`](Tools/Map/README.md), which also lists the credits the game must show.
Nothing has to be imported in the editor: `AutoMaterials` loads the pictures and builds the materials when the game starts.
That only works in the editor, so before we make a standalone game the materials must be saved as real assets.
