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
| Sprint (hold) | Left Shift | Left stick click |
| Jump | Space | A / Cross |
| Get into car | F | Y / Triangle |

## Controls (driving)

| Action | Keyboard | Gamepad |
|---|---|---|
| Get in / out | F | Y / Triangle |
| Gas | W or Up | Right trigger |
| Brake / reverse | S or Down | Left trigger |
| Steer | A D or Left Right | Left stick |
| Handbrake | Space | B / Circle |

The car body comes from Epic's Vehicle feature pack (`/Game/Vehicles/SportsCar/`).
