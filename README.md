# Arcane Realms: The Worldweaver

An open-world wizard life simulator and world-building sandbox for Windows PC, built in Unreal Engine 5 (C++).
You live in the world as a wizard, and you are also the one who shapes it.

This repository (Covinbuilder) holds the game project. It is at **prototype 0.2**: a small playable slice that
proves the core loop of walking the land, reshaping it, growing it, building on it, and uncovering what the
people before you left behind.

> You are not rewarded for following a path. You are empowered to create your own.

There are no levels, experience points, classes, skill trees or required quests. What your wizard can do
follows from what they understand. See [`docs/GAME_DESIGN.md`](docs/GAME_DESIGN.md) and
[`docs/ROADMAP.md`](docs/ROADMAP.md).

> **Build status.** The project targets **Unreal Engine 5.8** and builds with **Visual Studio 2022** (17.14,
> MSVC 19.44) with no errors or warnings. The features are played through by scripted playtests that drive the
> packaged game with real input: walking, the spells, building, player-made puzzles, interiors, underground rooms,
> sculpting, crafting, the grimoire, doors, the menus, saving and loading ([`docs/PLAYTEST.md`](docs/PLAYTEST.md)).
> The engine-independent core (world generation, terrain
> sculpting, puzzle generation and solving, the knowledge rules and the economy simulation) is covered by
> automated tests, which pass with both g++ and MSVC (see [Tests](#tests)).

## What is in the prototype

| Area | What works in code today |
|---|---|
| Wizard | Walk, sprint, jump, fly, blink-teleport, first/third-person camera; play as a man, a woman or Ashroad, an old wandering wizard (New world page; his files come through Git LFS: `git lfs pull`) |
| World | 512 m × 512 m generated landscape: central meadow, forest, mountain rim, a river and a lake |
| Sky | Dynamic sun, moon, atmosphere, volumetric clouds and fog with a running day/night cycle (Lumen) |
| Shape the Land | Raise, lower, flatten, smooth. Dig below the waterline and it fills: that is how you make lakes and rivers. Delve: a stair down to a torchlit room under the ground (three sizes). Sculpt: raise a block of stone and carve, add to and smooth it into any shape ([`docs/BUILDING.md`](docs/BUILDING.md)) |
| Verdant Growth | Seed forests, meadows and thickets that grow over time; accelerate or clear them |
| Conjure | Free-form building from over 80 pieces (walls, floors, roofs, stairs, furniture, garden, town, doors and mechanisms, decor), picked from a build menu with pictures (Tab), no world grid, optional local snapping, rotate, resize, recolour, dismiss |
| Levitate | Pick up anything built, carry, rotate, resize, set down |
| Player-made puzzles | Levers, pressure plates, password lecterns, offering bowls and rune dials tied by the Enchant spell's threads to doors, sinking walls, rising stairs, trapdoors, treasure chests and paired teleport circles; any / all / in-order rules, stay open or close after a time, the other way round; illusory walls; all saved (`docs/PUZZLES.md`); harmless traps (a portcullis that drops, a gust vent that throws, a snare rune that holds); the puzzle map, a plan of every puzzle round the wizard where threads are tied by dragging and cut with a right click |
| Summon Structure | Summon a complete furnished cottage, a herb garden, a furnished Wizard's Study or one of four ready-made puzzle buildings (Rune Vault, Secret Library, Teleport Shrine, Trap Corridor); the ground levels itself; every piece stays editable |
| Save / load | Terrain edits, every plant, every piece, time of day and the wizard persist; the world auto-loads on start |
| Mysteries | Thirteen optional puzzles per world, five kinds: rune vaults (number sequences in an old numeral script), elemental circles, scattered rune blocks moved by levitation, speaking stones with riddles, halls of mirrors. Generated from a seed and checked to be solvable; four difficulties; hints you can turn off; progress saved |
| Knowledge | No levels or XP. Elements and lore are learned by observing the world, experimenting, solving mysteries or being taught, and are recorded in a grimoire. Practice improves efficiency only up to what you understand |
| Game modes | God Mode (unlimited mana), Wizard Life, Survival, Peaceful. Only mana rules differ so far |
| Audio | 3D positional playback, occlusion through walls, dynamic reverb, surface footsteps, layered ambience, per-spell sounds, 6-channel mixer. **Needs audio files, see below** |

## Setup

Requirements: Windows 10/11, **Unreal Engine 5.8** (for another version, right-click the `.uproject` >
*Switch Unreal Engine version*; only 5.8 has been built), Visual Studio 2022 with the *Game development with C++* workload, and a GPU
that supports DirectX 12.

1. Clone the repository.
2. Right-click `ArcaneRealms.uproject` > **Generate Visual Studio project files**.
3. Double-click `ArcaneRealms.uproject` and accept the prompt to build the module (or build
   *Development Editor* from Visual Studio).
4. On first launch the editor runs `Content/Python/init_unreal.py`, which creates four small materials in
   `Content/ArcaneRealms/Materials/`. If the in-game HUD says materials are missing, run it by hand:
   **Tools > Execute Python Script**, pick that file.
5. For realistic ground, building surfaces, trees and rocks, follow [Realistic assets](#realistic-assets) below.
   The game runs without this step, using plain stand-in shapes.
6. Press **Play**. The editor viewport itself is empty by design: the world is generated when the game starts.
   Click the viewport once to capture the mouse.

Plugins used (all ship with the engine, already enabled in the `.uproject`): Procedural Mesh Component,
Python Editor Script Plugin, Editor Scripting Utilities, Hair Strands and Alembic Hair Importer (strand hair for
Ashroad, the named wizard, `docs/TEXTILES.md`).

## Controls

| Key | Action |
|---|---|
| W A S D, mouse | Move, look |
| Shift / Space | Sprint / jump |
| F | Toggle flight (Space up, Ctrl down, Shift fast) |
| X | Blink to where you are looking |
| V | First / third person |
| 1 to 7 | Select spell: Shape the Land, Verdant Growth, Conjure, Levitate, Summon Structure, Elements, Enchant |
| R | Interact: a mystery's part (turn a pillar or mirror, listen to a speaking stone); pull a lever, open a door or chest, speak at a lectern, turn a dial, make an offering; with Enchant in hand, the aimed puzzle piece's settings |
| B | Study what is in front of you (a hearth, water, bare rock, the high air, old carvings) |
| J | Grimoire, worked with the mouse: chapters, a note under every idea, chapters of your own with text and a drawing; Up / Down choose a chapter; J or Esc closes |
| K | Learning mode: Natural discovery, Guided, Creative |
| H / Shift+H | Ask the journal for a hint / turn hints on or off |
| LMB / RMB | Cast / secondary cast (reverse, clear, dismiss) |
| Mouse wheel | Brush radius, piece selection, or hold distance |
| Tab / Shift+Tab | The build menu (with Conjure or Summon Structure); next / previous mode for other spells |
| Q E / Z C | Rotate / resize |
| G | Toggle snapping (Conjure) |
| MMB | Recolour the aimed piece (Conjure); weave two elements together (Elements) |
| T, `[` `]` | Advance one hour, slow / speed time |
| M | Cycle game mode |
| O, then arrows | Sound mixer |
| F5 / F6 / F7 | Save / load / new world (F7 opens a menu: the seed, and the same wizard or a new one who knows only the ideas you tick) |
| I / P / U | Wardrobe / mirror (face, body, hair) / satchel |
| F8 | Next graphics quality level |
| Esc | Close a panel; otherwise the pause menu (the world stops): Resume, Save, Settings, save and go to the title, save and quit, quit without saving. On the pause menu Enter saves and quits |

The game opens on a **title screen** with the world already alive behind it: Continue (or Begin, in a fresh world),
New world (choose a man, a woman or Ashroad, and a seed), Settings, Credits and Quit. **Settings** (also on the pause menu)
take effect at once and are kept for next time: Display (graphics quality, full screen / borderless / window,
resolution, vertical sync, frame limit, field of view), Sound (master volume and the six mixer channels) and
Controls (mouse speed, inverted mouse, the key list). `-WWNoTitle` starts straight in the world.

Doors: every doorway in the world is at least 110 cm clear (the wizard is 68 cm wide), and walking into a doorway
slightly off its middle eases the wizard sideways into it. Walking into a closed plain door for a moment pushes it
open; a door bound by an enchantment stays shut (R says why).

## Realistic assets

The repository does not contain large art files (the one exception: Ashroad's imported files, about 215 MB through Git LFS,
`git lfs pull`). One script downloads them and the editor imports them.

1. Install Python 3 if you do not have it, then in the project folder run:

   ```bash
   python Tools/fetch_assets.py
   ```

   This downloads about 850 MB of scanned textures and 3D models from Poly Haven (all CC0, free for commercial
   use) into `SourceAssets/`. Add `--skip-large` to leave out the 0.5 GB fir tree, or `--resolution 4k` for
   sharper textures.
2. Open the project in the editor. On start it imports everything in `SourceAssets/` and `BundledAssets/`,
   builds the terrain and surface materials, and turns on Nanite for the meshes. The result is written to
   `Saved/ArcaneRealms/import_report.txt`.
3. For an animated human body: in the Content Browser choose **Add > Add Feature or Content Pack > Third
   Person > Add to Project**. The wizard uses the mannequin and its animations automatically.
4. Press **Play**. Terrain, cottage surfaces, trees, plants, rocks and the wizard switch to the imported
   assets with no further setup.

Optional: `python Tools/fetch_assets.py --freesound-key YOUR_KEY` also downloads CC0 sounds for the events that
have none (a free key comes from freesound.org > API). The results are the top search hits, not hand-picked.

[`docs/ASSET_REGISTRY.md`](docs/ASSET_REGISTRY.md) lists every asset: source, licence, where it installs and
its status, including the items that have to be added by hand (MetaHuman, robes, Niagara effects, a medieval
building kit) with links and steps.

The download script was run and checked. The import script and the code that uses the imported assets have
not been run in Unreal Engine.

## Audio

The audio system is implemented. The repository includes 30 short CC0 foley recordings (footsteps on grass,
snow, wood and stone, landings, timber impacts) that I converted but could not listen to; every other event is
silent until files are added. The game plays nothing rather than falling back to synthetic tones.

[`docs/AUDIO_ASSETS.md`](docs/AUDIO_ASSETS.md) lists every sound event, the exact folder its files go in, how
many variations are wanted and what each recording should be (51 events, 209 files). Drop WAV files into those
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

Without the steps in [Realistic assets](#realistic-assets) everything visual is a stand-in built from generated
geometry and engine basic shapes. With them, the rows marked *fetched* are replaced automatically.

| Stand-in today | Replace with |
|---|---|
| Wizard made of a cone, sphere and cylinders, no animation | Third Person mannequin (auto-detected once added); MetaHuman and robes by hand |
| Trees as cylinders with cone or sphere canopies | *Fetched*: scanned trees, shrubs, ferns, flowers and boulders with Nanite. Wind and PCG scattering to do |
| Terrain coloured per vertex, no textures | *Fetched*: five scanned ground layers blended by slope, height and shoreline |
| Flat translucent water plane | The engine Water plugin or a custom water shader with flow, foam and caustics |
| Building pieces as flat-shaded coloured prisms | *Fetched*: scanned plaster, timber, plank, stone, slate and iron surfaces on the generated geometry. Sculpted kit meshes by hand |
| Puzzle parts (pillars, pedestals, mirrors, standing stones) built from basic shapes | Scanned stone surface is *fetched*; sculpted meshes by hand |
| Brush rings and box outlines drawn with debug lines (hidden in Shipping builds) | Niagara spell effects and decals |
| Canvas text HUD and satchel (the title, settings, build menu, grimoire, enchantment and puzzle-map screens are already UMG) | UMG for the HUD and satchel, a spell wheel |
| Sound files for 6 of 51 events | See `docs/AUDIO_ASSETS.md` and `docs/ASSET_REGISTRY.md` |

Other known limits: one fixed-size world on the engine's empty map (no World Partition yet); the water is a
single level, so rivers do not flow downhill; the terrain is a procedural mesh rather than a Nanite landscape,
which limits Lumen quality; input is polled from fixed keys (no rebinding yet: the Controls page lists them and sets mouse speed and
inversion); familiars, NPCs and weather are not started.

## Architecture

```
Source/ArcaneRealms/
  Core/       Engine-independent C++ (noise, heightfield, brushes, puzzle generation, knowledge rules and
              catalogue, economy simulation). Unit tested without Unreal.
  Knowledge/  The wizard's understanding and grimoire: what is known, how it was learned, mastery
  Puzzle/     Puzzle actor (five kinds built from parts), puzzle manager (placement, rewards, riddles, hints)
  Game/       Game mode (world bootstrap, save/load), shared types, asset access
  World/      Terrain (chunked, editable), vegetation (instanced, growing), sky and time
  Building/   Piece and structure catalogue, placed-piece actor with generated mesh, collision and moving parts,
              the mechanism subsystem that runs player-made puzzles
  Magic/      Spell base class, spellbook (mana, selection), the seven starting spells
  Audio/      Audio director (events, mix, ambience, reverb), footsteps
  Player/     Wizard character, camera, input
  UI/         HUD and the mouse screens (grimoire, new world, build menu, enchantment), all made in C++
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

The rules of the game that do not depend on Unreal are kept in `Source/ArcaneRealms/Core/` and tested with a plain compiler:

```bash
./Tests/Core/run_tests.sh
```

- **World**: determinism, the layout (dry spawn and cottage site, submerged river and lake, mountain rim),
  every brush, border safety and height clamping.
- **Puzzles**: every rune sequence generated across 12,000 seeds has exactly one answer under the known rules
  and fits its dials; every light grid across 6,000 seeds starts unsolved and has a solution found by
  exhaustive search; beams always terminate; element orders are valid.
- **Knowledge**: the real catalogue has no duplicate ids, missing or circular prerequisites, and nothing that
  can be learned in only one way; practice cannot push mastery past what understanding allows; experiments
  give the same result in either order.
- **Economy** (a simulation only; not yet connected to anything in the game): trade, barter and payment
  conserve money and goods, checked every day of a four-year run; in ordinary years prices stay near their
  base and no household goes hungry; a blight raises the grain price and a bumper harvest does not; a
  business with customers pays its people and one without closes; a lasting shortage leads to a new business;
  households buy necessities first and refuse goods priced beyond their means; a caravan narrows the price
  gap between two towns; fixed-price and abundance settings behave as described.

- **Grimoire and starting knowledge**: chapter order and moving, drawing limits, and ticking an idea ticking what it
  rests on (and unticking what rests on it).
- **Player-made puzzles**: any / all / in-order rules (one out of turn starts again), staying open or closing a set time
  after being let go, the other way round, lectern words (capitals and spaces aside), the dial's numerals, and
  threads (no doubles, at most eight, moving and pruning).

These pass. The game itself is checked by scripted playtests in the packaged build (`docs/PLAYTEST.md`).

## Roadmap

The full plan, including the puzzle and knowledge systems, is in [`docs/ROADMAP.md`](docs/ROADMAP.md).

Done: the first build (Unreal Engine 5.8, Visual Studio 2022), the play-through of phases 1 to 2b, phase 3
(gathering, inventory, crafting, the grimoire screen) and phase 4 (the build menu, doors, decor, player-made puzzles,
traps, ready-made puzzle buildings, the puzzle map, interiors, underground rooms and sculpted stone).
