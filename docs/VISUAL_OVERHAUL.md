# Visual overhaul: roadmap and state

Target: a believable medieval high-fantasy world with natural light, scanned ground and real plants, while every
runtime world-building tool keeps working (terrain raise / lower, lakes and rivers, forests, building and
demolishing, magic).

State words: **verified** = compiled, run and seen in the benchmark pictures; **compiled** = builds, not yet seen
working; **planned** = not started.

## How to check a change

1. Build: `<UE>\Engine\Build\BatchFiles\Build.bat ArcaneRealmsEditor Win64 Development -Project=<path>\ArcaneRealms.uproject`.
2. Benchmark: run the game with `-game -windowed -ResX=1600 -ResY=900 -nosound -WWCapture="<folder>"`.
   `AWWCaptureDirector` (`Source/ArcaneRealms/Game/WWCaptureDirector.cpp`) flies a camera through 11 fixed views
   (cottage, valley from above, river, forest, mountains, golden hour, misty morning, night, meadow close-up,
   forest floor), saves a PNG of each and writes `timings.csv` (frame, GPU, game and render thread ms averaged over
   the two seconds before each picture). It quits by itself after about three minutes (sets: `-WWCaptureSet=perf|wind|ev`; `-WWPreset=<Low..Cinematic>` forces a preset). Same cameras every run, so
   pictures compare one to one. `-WWCaptureSet=ev` runs the exposure ladder instead.
3. Core tests: `Tests\Core\run_tests_msvc.bat` (Windows) or `Tests/Core/run_tests.sh`.
4. After changing materials or plant lists (wind, water and sky are rebuilt too; alone: `ww_wind.py`, `ww_water.py`, `ww_sky.py`): `UnrealEditor-Cmd ArcaneRealms.uproject -run=pythonscript
   -script=ww_rebuild.py -unattended` (`ww_reimport_plants.py` re-imports plant slots, `WW_REIMPORT_SLOTS=Grass,Fern`).

## Measured (RX 6800, 1600 x 900, 2026-12-10, preset picked by the game: Epic, 75 % render scale + TSR)

| View | Frame ms | GPU ms |
|---|---|---|
| Cottage on the meadow | 16.5 | 14.9 |
| Valley from above | 15.9 | 14.3 |
| River bank | 14.6 | 13.2 |
| Forest | 16.7 | 15.1 |
| Golden hour | 14.9 | 13.3 |
| Night | 15.0 | 13.4 |
| Meadow close-up (densest grass) | 16.6 | 15.1 |
| Interior at night (firelight) | 11.6 | 10.2 |
| Spell lighting the meadow at night | 16.9 | 15.4 |

All 16 views run between 11.6 and 17.1 ms (58 to 86 frames a second). Game thread about 2.5 ms: the frame is GPU bound.

Presets, five views each (`-WWCaptureSet=perf -WWPreset=<name>`), GPU ms: Low 2.2 to 6.5, Medium 5.6 to 10.1,
High 7.4 to 11.2, Epic 10.5 to 15.1, Cinematic 28 to 42 (full resolution, hardware ray-traced Lumen).
Timings are only comparable when nothing else uses the graphics card: a browser tab playing video added about 7 ms.

## Items

| # | Area | State | What was done / what is left |
|---|---|---|---|
| 1 | Terrain shape | verified | Ranges with sharpened ridges and a far horizon ring (`Core/WWTerrainGen.h`, `World/WWTerrain.cpp`). Left: erosion detail on mountain faces (they still read as smooth facets), river-cut valleys |
| 2 | Ground materials | verified | `M_WW_TerrainPBR`: 9 scanned CC0 layers blended from the terrain's ecology, triplanar rock, far-distance resampling against tiling, patch variation, wetness near water and in rain (`MPC_WW_World.Wetness`) |
| 3 | Vegetation | verified | 9 species placed by one ecology model (`Core/WWEcology.h`): forest density, conifers by altitude, clearings, edges, ferns on damp ground, deadwood and roots. 33,000 saved plants, all Nanite; small plants cast no shadows and fade by distance |
| 3a | Dense meadow grass | verified | `World/WWGroundCover.*`: clumps grown in 16 m tiles around the camera from the ground's meadow layer, density and reach set by the graphics preset. The clumps are never saved, the circles cleared with the growth spell are (`UWWSaveGame::GroundCleared`). Follows sculpting, cleared ground, buildings and the growth spell |
| 3b | Wind | verified | `MF_WW_Wind` (built by `ww_import_assets.add_plant_wind`) on every plant: bends downwind by height, two slow waves, leaf flutter on leaves only; gusts and a wandering direction from `AWWEnvironment::UpdateWind` through `MPC_WW_World`. Sway only near the camera; cached shadows ignore the few centimetres of sway (it cost 8 ms before that) |
| 4 | Water | verified | `M_WW_WaterSLW`: Single Layer Water (depth absorption, Lumen reflections), ripples that run with the wind, shore foam from a water-depth texture the terrain rewrites after every edit (`AWWTerrain::UpdateWaterDepth`; Single Layer Water cannot read scene depth). Lakes dug by the player get the same water. Left: flow along the river's course, waterfalls |
| 5 | Sky, light and atmosphere | verified | Lumen, sky atmosphere, volumetric clouds and fog. Sky dome with `M_WW_Sky` (Is Sky): physical atmosphere, sun and moon discs, procedural stars that twinkle, fade at the horizon and are hidden by clouds. Exposure calibrated (day EV -0.3 to 1.6, night -1.6 to -0.6), twilight opened up by up to 1.2 stops. Valley mist: `World/WWMist.*` places soft local fog banks over water and wet low ground (placed again after terrain edits), thickest at dawn. Left: the mist is subtle; denser, drifting morning fog needs tuning by eye |
| 5a | Fire, magic and spell light | verified | Fireplace and lantern: 1900 K firelight with smooth irregular flicker, the light sways a few cm so shadows move. Small magic glows (cauldron, runes, bench) light rooms through Lumen from their surfaces; the portal arch has its own soft breathing light. Spells: 380 cd, soft shadows, hue eased toward white (no neon), slight shimmer. Left: no candle piece yet; spell colours per school are set by each spell |
| 5b | Quality presets and GPU detection | verified | `Game/WWGraphics.*`: Low / Medium / High / Epic / Cinematic (scalability, TSR render scale, ground-cover density, hardware ray tracing at Cinematic). First start picks from the card (RX 6800 16 GB -> Epic); F8 cycles and saves. Motion blur, colour fringing, lens flares and sharpening off at every level. AMD FSR is a Fab plugin (manual); TSR is used meanwhile |
| 6 | Wizard character | planned (manual step) | Still the mannequin with a cone hat. Needs a MetaHuman and robes from Fab: see `ASSET_REGISTRY.md` |
| 7 | Architecture | planned | Scanned plaster, timber, stone and slate on generated shapes. Timber trims read teal in some light (paint tint): check. A Fab modular kit would replace the shapes (manual) |
| 8 | Storytelling props | planned | |
| 9 | Niagara magic | planned (manual step) | Niagara systems are made in the editor or come from a Fab pack |
| 10 | Camera | planned | |
| 11 | Medieval UI, spell wheel, grimoire | planned | |
| 12 | Asset registry | verified | `docs/ASSET_REGISTRY.md`, generated from `Tools/asset_manifest.json` (Poly Haven and ambientCG, all CC0) |
| 14 | Runtime world-building kept | verified | Played through by the game itself (`-WWCaptureSet=play`, 21 pictures): raise a hill, dig a lake (fills with the new water, grass stays out of it), grow and clear a grove, conjure three pieces and dismiss one, summon a cottage (clears its grass, firelit at night), save, dig a pit, load (pit gone, grass back), flatten from a hill's foot. Fixed on the way: grass was not regrown for a loaded world (`AWWGroundCover::ResetAll`). Test runs save to their own slot (`ArcaneRealmsCaptureTest`), never over the player's world. Levitate and Elements are now covered by the playtest `tour` (`PLAYTEST.md`), cleared grass by `edit` / `reload`. Raise and dig now move the ground 13 % of the brush radius a second (was a fixed 7.5 m/s: 4 s on the default brush made a 33 m needle; now a rounded 9 m hill, 7 s of digging a 3.4 m pond) |

## Pictures

`G:\GameDev\exports\comparisons\covinbuilder\visual_overhaul\` (outside the repository): `before\`, `pass2\`,
`before_after_pass2.png`, `pass3\`, `before_after_pass3.png`, `pass3_new_views.png`, `presets_meadow.png`.

## Order of the next work

1. Done 2026-12-11: Levitate and Elements played through, cleared ground saved (`PLAYTEST.md`).
2. Denser, drifting morning fog; mountain face detail (erosion).
3. Camera, UI (spell wheel, grimoire), storytelling props.
4. Manual-asset items (MetaHuman, Fab building kit, Niagara pack, AMD FSR plugin) once the owner has added them.
