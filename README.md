# Arcane Realms: The Worldweaver

An open-world wizard life simulator and world-building sandbox for Windows PC, built in Unreal Engine 5 (C++).
You live in the world as a wizard, and you are also the one who shapes it.

This repository (Covinbuilder) holds the game project. It is at **prototype 0.1**: a small playable slice that
proves the core loop of walking the land, reshaping it, growing it and building on it.

> **Build status.** The Unreal C++ in this repository was written without access to an Unreal Engine install, so
> it **has not yet been compiled or run in the engine**. Expect to fix a small number of compile errors on first
> build. The engine-independent world-generation and terrain-sculpting core *is* tested (see [Tests](#tests)).

## What is in the prototype

| Area | What works in code today |
|---|---|
| Wizard | Walk, sprint, jump, fly, blink-teleport, first/third-person camera |
| World | 512 m × 512 m generated landscape: central meadow, forest, mountain rim, a river and a lake |
| Sky | Dynamic sun, moon, atmosphere, volumetric clouds and fog with a running day/night cycle (Lumen) |
| Shape the Land | Raise, lower, flatten, smooth. Dig below the waterline and it fills: that is how you make lakes and rivers |
| Verdant Growth | Seed forests, meadows and thickets that grow over time; accelerate or clear them |
| Conjure | Free-form building from 23 pieces (walls, floors, roofs, stairs, furniture, garden), no world grid, optional local snapping, rotate, resize, recolour, dismiss |
| Levitate | Pick up anything built, carry, rotate, resize, set down |
| Summon Structure | Summon a complete furnished cottage or herb garden; the ground levels itself; every piece stays editable |
| Save / load | Terrain edits, every plant, every piece, time of day and the wizard persist; the world auto-loads on start |
| Game modes | God Mode (unlimited mana), Wizard Life, Survival, Peaceful. Only mana rules differ so far |
| Audio | 3D positional playback, occlusion through walls, dynamic reverb, surface footsteps, layered ambience, per-spell sounds, 6-channel mixer. **Needs audio files, see below** |

## Setup

Requirements: Windows 10/11, **Unreal Engine 5.5** (5.4 to 5.7 should work: right-click the `.uproject` >
*Switch Unreal Engine version*), Visual Studio 2022 with the *Game development with C++* workload, and a GPU
that supports DirectX 12.

1. Clone the repository.
2. Right-click `ArcaneRealms.uproject` > **Generate Visual Studio project files**.
3. Double-click `ArcaneRealms.uproject` and accept the prompt to build the module (or build
   *Development Editor* from Visual Studio).
4. On first launch the editor runs `Content/Python/init_unreal.py`, which creates four small materials in
   `Content/ArcaneRealms/Materials/`. If the in-game HUD says materials are missing, run it by hand:
   **Tools > Execute Python Script**, pick that file.
5. Press **Play**. The editor viewport itself is empty by design: the world is generated when the game starts.
   Click the viewport once to capture the mouse.

Plugins used (all ship with the engine, already enabled in the `.uproject`): Procedural Mesh Component,
Python Editor Script Plugin, Editor Scripting Utilities.

## Controls

| Key | Action |
|---|---|
| W A S D, mouse | Move, look |
| Shift / Space | Sprint / jump |
| F | Toggle flight (Space up, Ctrl down, Shift fast) |
| X | Blink to where you are looking |
| V | First / third person |
| 1 to 5 | Select spell: Shape the Land, Verdant Growth, Conjure, Levitate, Summon Structure |
| LMB / RMB | Cast / secondary cast (reverse, clear, dismiss) |
| Mouse wheel | Brush radius, piece selection, or hold distance |
| Tab / Shift+Tab | Next / previous spell mode or piece |
| Q E / Z C | Rotate / resize |
| G | Toggle snapping (Conjure) |
| MMB | Recolour the aimed piece (Conjure) |
| T, `[` `]` | Advance one hour, slow / speed time |
| M | Cycle game mode |
| O, then arrows | Sound mixer |
| F5 / F6 / F7 | Save / load / new world |

## Audio

The audio system is implemented, but **the repository contains no recordings**, so the game is silent until
you add them. That is deliberate: realistic audio has to be recorded and licensed, and the game plays nothing
rather than falling back to synthetic tones.

[`docs/AUDIO_ASSETS.md`](docs/AUDIO_ASSETS.md) lists every sound event, the exact folder its files go in, how
many variations are wanted and what each recording should be (47 events, 194 files). Drop WAV files into those
folders and they are picked up automatically, with no wiring.

What the system does once files exist:

- **Positional 3D sound** with distance attenuation, air absorption (distant sounds lose their highs),
  listener-orientation focus, and distance-based voice priority.
- **Occlusion**: walls, roofs and hillsides between you and a source muffle it. A hearth inside the cottage is
  heard dulled from outside.
- **Dynamic reverb** chosen by probing the geometry around you: open air, room, hall or cave.
- **Footsteps by surface**: grass, mud, gravel, rock, snow, shallow water on terrain; wood and stone on built
  floors. Pace and loudness follow your speed; landings scale with the fall.
- **Layered ambience** crossfading on biome, time of day, altitude and shelter, plus positional sources:
  the nearest water (including lakes you dig), fires, cauldrons, and individual bird and owl calls placed in
  the trees so the world moves while you stand still.
- **Spell audio**: each spell has its own cast, sustained and residual sounds; large terraforming adds a
  sub-bass layer and summoning a building returns a delayed distant echo.
- **Variation**: events rotate through their files without immediate repeats, with random pitch and volume.
- **Mixer**: Master plus Environment, Dialogue, Combat, Magic, Weather and Music, saved between sessions.

Not built yet, because the systems they depend on do not exist: town ambience and NPC activity sounds
(needs NPCs and settlements), combat audio (the game has no combat), rain and storms (needs weather), and
animation-synchronised sound (the wizard has no animated body yet). The Dialogue and Combat channels are in
the mixer but nothing plays on them.

**HRTF**: positional sounds request binaural rendering, which only takes effect when a spatialisation plugin
is selected in *Project Settings > Platforms > Windows > Audio*. Which plugins are available depends on your
engine version; without one the engine uses standard panning.

## What needs external assets or manual work

The prototype runs with no imported assets, which means it is **not photorealistic yet**. Everything visual
below is a functional stand-in built from generated geometry and engine basic shapes.

| Stand-in today | Replace with |
|---|---|
| Wizard made of a cone, sphere and cylinders, no animation | MetaHuman or a rigged character, animation set, cloth |
| Trees as cylinders with cone or sphere canopies | Nanite foliage (for example Megascans trees), PCG scattering, wind |
| Terrain coloured per vertex, no textures | Layered landscape material with scanned surfaces and displacement |
| Flat translucent water plane | The engine Water plugin or a custom water shader with flow, foam and caustics |
| Building pieces as flat-shaded coloured prisms | Modular medieval kit meshes and materials |
| Brush rings and box outlines drawn with debug lines (hidden in Shipping builds) | Niagara spell effects and decals |
| Canvas text HUD | UMG widgets, spell wheel, inventory and build menus |
| No sound files | See `docs/AUDIO_ASSETS.md` |

Other known limits: one fixed-size world on the engine's empty map (no World Partition yet); the water is a
single level, so rivers do not flow downhill; the terrain is a procedural mesh rather than a Nanite landscape,
which limits Lumen quality; input is polled from fixed keys (no rebinding yet); character creation, familiars,
inventory, crafting, NPCs and weather are not started.

## Architecture

```
Source/ArcaneRealms/
  Core/       Engine-independent C++ (noise, heightfield, brushes). Unit tested without Unreal.
  Game/       Game mode (world bootstrap, save/load), shared types, asset access
  World/      Terrain (chunked, editable), vegetation (instanced, growing), sky and time
  Building/   Piece and structure catalogue, placed-piece actor with generated mesh and collision
  Magic/      Spell base class, spellbook (mana, selection), the five starting spells
  Audio/      Audio director (events, mix, ambience, reverb), footsteps
  Player/     Wizard character, camera, input
  UI/         HUD
  Save/       Save-game format
```

Design choices that matter for extending it:

- **Data-driven content.** Building pieces, structures, plant species and sound events are tables. Adding a
  piece or a sound is one table entry, not new code.
- **Spells are classes.** A new spell subclasses `UWWSpell` and is registered in the spellbook; it receives the
  aim, input and world systems each frame.
- **World state is plain data.** Terrain is a height array, plants and pieces are lists, so saving is complete
  and deterministic.
- **Gameplay never touches assets directly.** It names a sound event or a piece ID; swapping placeholder art
  and audio for real assets does not change gameplay code.

## Tests

The world-generation and sculpting core has no Unreal dependency and is tested with a plain compiler:

```bash
./Tests/Core/run_tests.sh
```

It covers determinism, the world layout (dry spawn and cottage site, submerged river and lake, mountain rim),
every brush, border safety and height clamping. These pass. Nothing that depends on the engine (rendering,
collision, input, audio, save files) has been run.

## Roadmap

| Phase | Scope | State |
|---|---|---|
| 1 | Realistic world, wizard character and movement | Movement, terrain, sky done. Realistic art and character not started |
| 2 | Magic, spellcasting and environmental interaction | Five spells across Earth, Nature, Creation, Air, plus blink. Seven schools to go |
| 3 | Resource gathering, inventory and crafting | Not started |
| 4 | Building, decorating and terrain manipulation | Core done. Needs real meshes, menus, doors, interiors, underground |
| 5 | Gardening, alchemy and magical creatures | Not started (vegetation growth simulation exists) |
| 6 | NPCs, relationships and family life | Not started |
| 7 | Villages, economies and civilizations | Not started |
| 8 | Procedural world expansion | Seeded generation exists. World Partition and streaming to do |
| 9 | Advanced graphics, sound and optimization | Audio system done, awaiting assets. Graphics pass to do |
| 10 | Playtesting and game distribution | Not started |

Recommended next step: compile and play the prototype, fix what the first build turns up, then bring in a
character, a foliage set and a landscape material so phase 1 looks the way it should before the systems grow.
