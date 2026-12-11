# Audio assets required

The audio system is fully implemented in code (`Source/ArcaneRealms/Audio/`). Every event below now has sound:
six from the Kenney recordings committed in `BundledAssets/Audio/`, and the other 45 built by
`python Tools/build_audio.py`, which downloads free recordings (CC0 from OpenGameArt.org, plus one CC BY 4.0 owl
recording from Wikimedia Commons) and cuts, levels, filters, layers and loops them into `SourceAssets/Audio/`.
Nothing is synthesised from tones. The editor imports the files the next time it starts (or run
`Content/Python/ww_import_assets.py`). Sources and the required owl credit are in
[`AUDIO_CREDITS.md`](AUDIO_CREDITS.md); a copy ships with the packaged game in `Content/Credits/`.
The in-game mixer (press **O**) shows how many events have audio.

The built sounds were checked by measurement (levels, clipping, loop seams) and spectrogram, not by ear. To
replace any of them with better recordings, put WAV files in the event's folder as described below and delete
the `cc_*.wav` files there.

## How to install

1. Obtain recordings you are licensed to ship (see sources below).
2. Put the `.wav` files in the folder listed for each event, under `Content/ArcaneRealms/Audio/`.
   The editor imports them automatically. File names are free; **every sound in a folder is a variation of that
   event** and they are rotated without immediate repeats, with slight random pitch and volume changes.
3. Press Play. No code, Blueprint or asset wiring is needed. Loops are flagged as looping automatically.

Format: 48 kHz, 16- or 24-bit WAV.
- **Positional** events must be **mono** (stereo files are not spatialised by the engine), recorded dry and close,
  with no baked-in reverb - distance filtering, occlusion and reverb are applied by the game.
- **2D** events (ambient beds, wind, music) should be **stereo**, seamless loops.
- For long loops (ambience, music) set *Loading Behavior: Retain on Load / Stream* in the asset to keep memory low.

Suggested licensed sources: Sonniss GDC Game Audio bundles (royalty-free), Boom Library, Soundly, A Sound Effect,
Epic's Fab marketplace, or freesound.org filtered to CC0. Check each licence permits commercial redistribution
in a game before a Steam release.

## Events

### Environment channel

| Event | Folder under `Content/ArcaneRealms/Audio/` | Files | Type | Recording |
|---|---|---|---|---|
| `Footstep.Grass` | `Footsteps/Grass/` | 8 | one-shot, mono, positional | Single leather-boot footstep on grass / soft earth |
| `Footstep.Mud` | `Footsteps/Mud/` | 8 | one-shot, mono, positional | Single footstep in wet mud, slight suction |
| `Footstep.Gravel` | `Footsteps/Gravel/` | 8 | one-shot, mono, positional | Single footstep on gravel / shingle |
| `Footstep.Rock` | `Footsteps/Rock/` | 8 | one-shot, mono, positional | Single footstep on bare rock |
| `Footstep.Snow` | `Footsteps/Snow/` | 8 | one-shot, mono, positional | Single footstep in compacting snow |
| `Footstep.Wood` | `Footsteps/Wood/` | 8 | one-shot, mono, positional | Single footstep on wooden floorboards |
| `Footstep.Stone` | `Footsteps/Stone/` | 8 | one-shot, mono, positional | Single footstep on cobblestone / flagstone |
| `Footstep.Water` | `Footsteps/Water/` | 8 | one-shot, mono, positional | Single wading step in shallow water |
| `Movement.Land` | `Movement/Land/` | 5 | one-shot, mono, positional | Body landing from a jump: boots, cloth and gear |
| `Movement.Jump` | `Movement/Jump/` | 5 | one-shot, mono, positional | Push-off: cloth movement and a short effort breath |
| `Ambience.Forest.Day` | `Ambience/ForestDay/` | 1 | loop, stereo, 2D | Temperate forest by day: leaves, distant birds, air |
| `Ambience.Forest.Night` | `Ambience/ForestNight/` | 1 | loop, stereo, 2D | Temperate forest at night: crickets, stillness |
| `Ambience.Meadow.Day` | `Ambience/MeadowDay/` | 1 | loop, stereo, 2D | Open meadow by day: grass in breeze, insects, larks |
| `Ambience.Meadow.Night` | `Ambience/MeadowNight/` | 1 | loop, stereo, 2D | Open meadow at night: crickets, soft wind |
| `Ambience.Interior` | `Ambience/Interior/` | 1 | loop, stereo, 2D | Quiet timber-house room tone: creaks, muffled outdoors |
| `Water.River.Loop` | `Water/River/` | 1 | loop, mono, positional | Mono loop: steady flowing river, medium distance |
| `Water.Shore.Loop` | `Water/Shore/` | 1 | loop, mono, positional | Mono loop: gentle lake water lapping at a bank |
| `Water.Falls.Loop` | `Water/River/` | 1 | loop, mono, positional | Mono loop: a waterfall pounding into a pool (shares the river recording) |
| `Fire.Hearth.Loop` | `Fire/Hearth/` | 1 | loop, mono, positional | Mono loop: log fire crackling in a stone hearth |
| `Alchemy.Cauldron.Loop` | `Alchemy/Cauldron/` | 1 | loop, mono, positional | Mono loop: thick liquid simmering and bubbling in iron |
| `Wildlife.Birdsong` | `Wildlife/Birdsong/` | 10 | one-shot, mono, positional | One bird call or short phrase per file, European woodland species |
| `Wildlife.Owl` | `Wildlife/Owl/` | 5 | one-shot, mono, positional | One owl call per file |
| `Foliage.Rustle` | `Foliage/Rustle/` | 6 | one-shot, mono, positional | Short gust through leaves / small animal in undergrowth |
| `Build.Settle.Wood` | `Build/SettleWood/` | 6 | one-shot, mono, positional | Heavy timber set down: creak and thud |
| `Build.Settle.Stone` | `Build/SettleStone/` | 6 | one-shot, mono, positional | Stone block set down: grinding scrape and deep thud |

### Weather channel

| Event | Folder under `Content/ArcaneRealms/Audio/` | Files | Type | Recording |
|---|---|---|---|---|
| `Weather.Wind.Light` | `Weather/WindLight/` | 1 | loop, stereo, 2D | Stereo loop: light steady breeze, no gusts |
| `Weather.Wind.Strong` | `Weather/WindStrong/` | 1 | loop, stereo, 2D | Stereo loop: strong exposed mountain wind |

### Magic channel

| Event | Folder under `Content/ArcaneRealms/Audio/` | Files | Type | Recording |
|---|---|---|---|---|
| `Spell.Terraform.Cast` | `Magic/Terraform/Cast/` | 5 | one-shot, mono, positional | Earth magic ignites: low stone groan with an airy swell |
| `Spell.Terraform.Loop` | `Magic/Terraform/Loop/` | 1 | loop, mono, positional | Mono loop: earth grinding and shifting, rock on rock |
| `Spell.Terraform.Rumble` | `Magic/Terraform/Rumble/` | 1 | loop, mono, positional | Mono loop: sub-bass tectonic rumble (30-80 Hz weighted) |
| `Spell.Terraform.Release` | `Magic/Terraform/Release/` | 5 | one-shot, mono, positional | Residual: ground settling, pebbles and dust falling |
| `Spell.Growth.Cast` | `Magic/Growth/Cast/` | 5 | one-shot, mono, positional | Nature magic ignites: breathy organic swell |
| `Spell.Growth.Loop` | `Magic/Growth/Loop/` | 1 | loop, mono, positional | Mono loop: wood creaking as it grows, leaves unfurling |
| `Spell.Growth.Release` | `Magic/Growth/Release/` | 5 | one-shot, mono, positional | Residual: leaves settling, soft exhale |
| `Spell.Growth.Clear` | `Magic/Growth/Clear/` | 5 | one-shot, mono, positional | Vegetation withering away: dry crackle and rush |
| `Spell.Conjure.Place` | `Magic/Conjure/Place/` | 6 | one-shot, mono, positional | Matter snapping into existence: short airy implosion |
| `Spell.Conjure.Dismiss` | `Magic/Conjure/Dismiss/` | 5 | one-shot, mono, positional | Matter dissolving: reversed shimmer into silence |
| `Spell.Levitate.Grab` | `Magic/Levitate/Grab/` | 5 | one-shot, mono, positional | Air magic taking hold: quick rising whoosh |
| `Spell.Levitate.Loop` | `Magic/Levitate/Loop/` | 1 | loop, mono, positional | Mono loop: suspended object, soft turbulent air hum |
| `Spell.Levitate.Release` | `Magic/Levitate/Release/` | 5 | one-shot, mono, positional | Air magic letting go: falling whoosh |
| `Spell.Summon.Cast` | `Magic/Summon/Cast/` | 3 | one-shot, mono, positional | Great working begins: deep building swell, 1-2 s |
| `Spell.Summon.Impact` | `Magic/Summon/Impact/` | 3 | one-shot, mono, positional | A building arriving: heavy bass impact, timber and stone |
| `Spell.Summon.Echo` | `Magic/Summon/Echo/` | 3 | one-shot, mono, positional | Distant echo of the impact rolling off far hills |
| `Spell.Blink.Depart` | `Magic/Blink/Depart/` | 5 | one-shot, mono, positional | Teleport out: sharp inward rush of air |
| `Spell.Blink.Arrive` | `Magic/Blink/Arrive/` | 5 | one-shot, mono, positional | Teleport in: outward burst of displaced air |
| `Spell.Fizzle` | `Magic/Fizzle/` | 5 | one-shot, mono, positional | Spell failing for lack of mana: sputter and fading breath |
| `Puzzle.Activate` | `Puzzle/Activate/` | 4 | one-shot, mono, positional | An old enchantment waking: soft resonant chime with a breath of air |
| `Puzzle.Fail` | `Puzzle/Fail/` | 3 | one-shot, mono, positional | An enchantment collapsing: falling tone guttering out into silence |
| `Puzzle.Solve` | `Puzzle/Solve/` | 3 | one-shot, mono, positional | A sealed place opening: deep stone release under a rising, warm harmonic swell |
| `Puzzle.Mechanism` (Environment channel) | `Puzzle/Mechanism/` | 5 | one-shot, mono, positional | Heavy stone turning on stone: short grinding rotation and a click |

### Music channel

| Event | Folder under `Content/ArcaneRealms/Audio/` | Files | Type | Recording |
|---|---|---|---|---|
| `Music.Explore.Day` | `Music/ExploreDay/` | 1 | loop, stereo, 2D | Sparse medieval-fantasy exploration score, daytime |
| `Music.Explore.Night` | `Music/ExploreNight/` | 1 | loop, stereo, 2D | Sparse medieval-fantasy exploration score, night |

Total: 51 events, 209 files recommended. Six events already have files in the repository; the rest are listed with
their sources in [`ASSET_REGISTRY.md`](ASSET_REGISTRY.md). WAV files can also be dropped into `SourceAssets/Audio/<Folder>/`
or `BundledAssets/Audio/<Folder>/` and are imported the next time the editor starts.

## Not yet in the game

The **Dialogue** and **Combat** channels exist in the mixer and are ready to use, but nothing plays on them yet,
because the game has no NPCs, towns, dialogue or combat so far (roadmap phases 6 and 7). Town ambience, NPC
activity sounds, weapon and armour impacts, and crowd reactions will be added as events in the same table when
those systems are built; their asset lists will be added here at that point. Rain, storm and seasonal layers
likewise arrive with the weather and season systems.
