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
   the two seconds before each picture). It quits by itself after about two minutes. Same cameras every run, so
   pictures compare one to one. `-WWCaptureSet=ev` runs the exposure ladder instead.
3. Core tests: `Tests\Core\run_tests_msvc.bat` (Windows) or `Tests/Core/run_tests.sh`.
4. After changing materials or plant lists: `UnrealEditor-Cmd ArcaneRealms.uproject -run=pythonscript
   -script=ww_rebuild.py -unattended` (`ww_reimport_plants.py` re-imports plant slots, `WW_REIMPORT_SLOTS=Grass,Fern`).

## Measured (RX 6800, 1600 x 900, Lumen, Nanite, 2026-12-10)

| View | Frame ms | GPU ms |
|---|---|---|
| Cottage on the meadow, wizard | 18.6 | 16.9 |
| Valley from above | 16.2 | 14.7 |
| River bank | 15.7 | 14.4 |
| Forest | 16.9 | 15.3 |
| Golden hour | 15.5 | 13.6 |
| Night | 15.8 | 14.4 |
| Meadow close-up (densest grass) | 17.9 | 16.4 |

All views 55 to 70 frames a second. Game thread about 2.5 ms everywhere: the frame is GPU bound.

## Items

| # | Area | State | What was done / what is left |
|---|---|---|---|
| 1 | Terrain shape | verified | Ranges with sharpened ridges and a far horizon ring (`Core/WWTerrainGen.h`, `World/WWTerrain.cpp`). Left: thermal / hydraulic erosion detail on the mountain faces (they still read as smooth facets), river-cut valleys |
| 2 | Ground materials | verified | `M_WW_TerrainPBR` built by `ww_import_assets.py`: 9 scanned CC0 layers (forest floor, meadow + dry meadow, needles, moss, mud, shore, scree, rock + second rock, snow) blended from the terrain's own ecology (vertex data), triplanar rock, far-distance resampling against tiling, noise patch variation, wetness darkening and gloss near water and in rain (`MPC_WW_World.Wetness`) |
| 3 | Vegetation | verified | 9 species (pine, oak, bush, wildflower, boulder, grass, fern, deadwood, litter) placed by one ecology model (`Core/WWEcology.h`): forest density, conifer share by altitude, clearings, forest edges with smaller trees, ferns on damp ground, deadwood and roots in old forest. 33,000 saved plants. All plant meshes Nanite; small plants cast no shadows and fade out by distance |
| 3a | Dense meadow grass | verified | `World/WWGroundCover.*`: grass clumps grown in 16 m tiles around the camera (7 x 7 tiles, one candidate every 24 cm), density from the ground's meadow layer and drifts, fading out at 36 to 48 m where the ground texture carries on. Never saved. Follows the world: sculpting refills tiles, cleared ground and building footprints stay bare, the growth spell brings grass back |
| 3b | Wind | planned | `MPC_WW_World` already has `WindStrength` / `WindDirX/Y`; plant materials need world-position-offset sway |
| 4 | Water | planned | Water is the generated surface that follows terrain edits. Unreal's Water plugin needs Landscape actors, so runtime-edited lakes stay custom: next is a better water material (depth colour, shore foam, flow along the river, refraction) |
| 5 | Lighting and atmosphere | verified (part) | Lumen GI and reflections, sky atmosphere, volumetric clouds, height fog. Exposure calibrated with a fixed-EV ladder: day EV -0.3 to 1.6, night -1.6 to -0.6 (night reads as night, not grey day), golden hour warm. Left: stars and moon in the night sky, morning mist (the misty view is still hazy-dark), god rays tuning |
| 5a | Interior, fire and spell lights with flicker | planned | Candles, lanterns, hearths: warm point lights with gentle flicker; spell light per school |
| 5b | Quality presets Low to Cinematic, FSR, GPU detection | planned | |
| 6 | Wizard character | planned (manual step) | Still the Unreal mannequin with a cone hat. Needs a MetaHuman and robes from Fab: see `ASSET_REGISTRY.md`, "Needs manual installation" |
| 7 | Architecture | planned | Building pieces use scanned plaster, timber, stone and slate. A modular medieval kit from Fab would replace the generated shapes (manual) |
| 8 | Storytelling props | planned | |
| 9 | Niagara magic that casts light | planned (manual step) | Niagara systems are made in the editor or come from a Fab pack |
| 10 | Camera | planned | |
| 11 | Medieval UI, spell wheel, grimoire | planned | |
| 12 | Asset registry | verified | `docs/ASSET_REGISTRY.md`, generated from `Tools/asset_manifest.json` (Poly Haven and ambientCG, all CC0) |
| 14 | Runtime world-building kept | compiled | No editing tool was removed or replaced. Terrain edits still rebuild mesh, ground layers and grass. Not yet replayed by hand after this pass |

## Pictures

`G:\GameDev\exports\comparisons\covinbuilder\visual_overhaul\` (outside the repository): `before\`, `pass2\`,
`before_after_pass2.png`.

## Order of the next work

1. Wind sway on grass, ferns and trees.
2. Water material.
3. Night sky (stars, moon) and morning mist.
4. Fire and candle lights with flicker; spell lights per school.
5. Quality presets and GPU detection.
6. Mountain face detail (erosion).
7. Manual-asset items (MetaHuman, Fab kits, Niagara) once the owner has added them.
