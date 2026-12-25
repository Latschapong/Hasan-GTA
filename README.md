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
| Jump. In front of a wall, a fence or a car: over it or up on it (up to 2.3 m) | Space | X / Square |
| Roll where the stick points (while aiming) | Space | X / Square |
| Crouch and hide, up again | C | Left stick pressed |
| Lean against a wall, a car or something else that hides him; again: away from it | Q | RB / R1 |
| Get into car | F | Y / Triangle |
| Camera distance | V | View / Share |

### Weapons

Hasan carries a pistol, an SMG, a shotgun, an assault rifle, grenades, flashbangs, sticky bombs and an RPG. Spare ammunition never runs out for now.

| Action | Keyboard / mouse | Xbox |
|---|---|---|
| Aim | Right mouse button | LT |
| Shoot / throw | Left mouse button | RT |
| Reload | R | B |
| Weapon wheel (hold, point, let go; a short tap: empty hands or the last weapon) | Tab + mouse | LB + right stick |
| Next / previous weapon | Mouse wheel | |
| Empty hands, pistol, SMG, shotgun, rifle | 1, 2, 3, 4, 5 | |
| Grenade, flashbang, sticky bomb, RPG | 6, 7, 8, 9 | |
| Open / close the trunk (behind his own car) | E | D-pad right |
| In the trunk: choose, move it, close | W S, Space, E | Left stick, A, B |
| Set off the sticky bombs (on foot or in the car) | G | D-pad down |

Crouching he aims better, is a smaller target, and nobody notices him from behind or from far away.
Small weapons disappear under his hoodie. Of the long ones (shotgun, rifle, RPG) he carries at most two, and everybody can see them:
one on his back, one in his hand. The others stay in the trunk of his own car. There is also a vest in it (last row): it goes under the hoodie, has its own bar next to his health, keeps most of a bullet off his chest and belly, and wears out with every hit. Until there is a shop he owns everything from the start.

Behind something: the stick moves him along it, aiming makes him look out over it or around the corner, and shooting without aiming is blind, only the hands come out. Pull the stick away from it, or press the button again, to leave. Jump climbs over a low one. Wooden crates do not last: bullets break one board after the other, and a car or a bomb takes them apart at once.

### Fists, tools and people

There are people on the pavements. Everybody has a temper: some run, some stand and stare, some hit back, and a few carry a gun.

| Action | Keyboard / mouse | Xbox |
|---|---|---|
| Quick blow (three in a row), with empty hands, pipe wrench (0) or wheel brace (key next to it) | Left mouse button | RT |
| Heavy blow (hold): kick, or belly push when very close | Left mouse button, hold | RT, hold |
| Fists up, eyes on the nearest one | Right mouse button | LT |
| Dodge (fists up). At the right moment the next blow hits twice as hard | Space | X |
| Quiet takedown: from behind, before they notice | Left mouse button | RT |
| Grab somebody from behind or with the hands up; again: push away. Attack button: neck. A pistol works at the same time | F | Y |
| Shoulder a dead body, put it down. Behind his own car: into the trunk | F | Y |
| Pick up a bottle, brick or cone, then throw it | F, left mouse button | Y, RT |

The bar at the bottom left is his health. Explosions, crashes, deep falls and jumping out of a fast car hurt; up to the half it comes
back by itself. Below a quarter he limps and holds his side. When it is empty he wakes up at the garage, and so does his car.

His money shows at the top right after every change and beside the weapon wheel: the notes in his pocket, which are gone after a knockout or an arrest (less if he gives up by himself), and his wage account. Driving too fast brings no stars. The grey speed cameras flash, and one or two minutes later the fine arrives by post, with the picture. Real Swiss prices. In a stolen car the letter goes to somebody else.

If the police catch him near his car, it stands in their yard afterwards, with everything in the trunk. By day somebody is at the window: E / D-pad right pays CHF 380. At night the lock box beside the gate opens without a key (E / D-pad right, then stand still for five seconds). Climbing over the fence works too, and so does driving through the gate, but that sets off the alarm.

The game saves itself every few minutes when nobody is after him, and goes on there the next time. In the console: `auto.Save`, `auto.Load`, and `auto.NewGame` to forget everything (or start with `-NewGame`).

Shot tyres go flat: the car sags, pulls to that side and slides more. Tyres and engine are recordings of real cars (sources and licences: `Art/Sounds/README.md`).
The engine (`UEngineSoundComponent`) starts when he sits, and follows the gears, the gas pedal and spinning wheels.

A bullet or a hard blow into the back of a car makes its tank leak. It leaves a trail of petrol; a shot into it or an explosion lights it, and the fire
runs to the car (`AStreetFire`). Hasan and everybody else can burn too: a roll puts it out.

**The police** (`APolice`, `AOfficer`): nobody saw it, nothing happens. A witness walks away, takes out the phone and dials 117; a red bar
over the head shows how long you have to stop the call. Up to six stars: from one patrol to the special unit in black. Full stars: they see you.
Hollow and blinking: they search around the place where they saw you last. They only know the car from the description, so take another one
where nobody looks. One or two stars: they want to arrest you, with three or more they shoot. Arrested means: back at the garage, and the long guns are gone from your back.
From three stars on they block the road in front of you and lay a strip of nails across it (`ASpikes`). From four stars on a helicopter comes
(`AHelicopter`): its searchlight follows you, and it sees what is in the light. Roofs and tunnels hide you. Its engine, below the rotor, does not like bullets.
`auto.Stars 3` in the console sends them at once.

**Balance** (`UHasanBalanceComponent`): blows, cars, explosions and deep jumps push Hasan. His feet run after his weight, he waves his arms and holds on to walls and cars;
pull the stick against the fall to help him. If that is not enough he falls as a ragdoll and gets up from the way he lies. No finished animation in any of it.

**Bullets** throw sparks off metal, splinters off wood, shards off glass, dust off stone and clods out of the soil, each with its own sound; some whistle away.
What a map is made of it tells with `UHasanWeaponsComponent::SetSurfaceFinder`.

**The mechanic's instinct** (`UHasanInstinctComponent`): X (on foot also the right stick pressed, in the car A) slows the world down for seven seconds and marks what
breaks easily: heads, tanks, tyres of driving cars, the engine of the helicopter. The gold bar refills by itself, twice as fast above 90 km/h.

| Police | Keyboard | Controller |
| --- | --- | --- |
| Hands up (and down again) | H on foot | D-pad down (with stars and no bombs placed) |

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
| Aim out of the window (pistol or SMG) / shoot | Right / left mouse button | LB does both |
| Horn (people jump aside) | H | Left stick pressed |
| Lights: off, dipped, full | L | Right stick pressed |
| Seatbelt (his own car only) | B | B / Circle |
| Instinct: slow motion with marks on weak points | X | A / Cross |
| Radio: next / last station | E / Q | D-pad right / left |
| Radio: another song | R | D-pad up |

A car that is not Hasan's has to be started without a key: he ducks under the wheel, two wires spark and the engine coughs. With every car he gets faster (`EDoorAction::Hotwire`).
Many parked cars have an alarm (`UCarElectricsComponent`): shoot at them, bump into them or break in, and they honk and flash until the neighbours complain.
Whoever drives into a wall at more than about 70 km/h without a seatbelt flies through the windscreen (`WindscreenKmh`).

The radio (`UCarRadioComponent`) plays the songs from the folder `Music/Hasan GTA` of the PC. Every folder in it is a station
with that name, folders inside it included; MP3, WAV, M4A and WMA work. New songs are found every time he gets into a car.
The songs are not part of the project: never put them into Git.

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
