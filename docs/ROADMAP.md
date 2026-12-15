# Roadmap

State words used below: **written** means the code is in the repository and compiles in Unreal Engine 5.8, but
has not been checked in play; **tested** means it is covered by the automated tests in `Tests/Core` and they
pass; **verified in engine** is reserved for things someone has actually seen working in Unreal. That covers the
build, the game starting and drawing the world, and every feature the scripted playtests drive (`docs/PLAYTEST.md`).

Every phase follows the design rules in [`GAME_DESIGN.md`](GAME_DESIGN.md): no levels or experience, knowledge
as the only progression, several routes to everything, nothing mandatory.

| Phase | Scope | State |
|---|---|---|
| 0 | **First build.** Compile, fix what the compiler and first play session turn up | Done for the build: Unreal Engine 5.8 with Visual Studio 2022, no errors or warnings; the game starts and draws the world. One compile error and one start-up crash were fixed. Each feature has since been played through (`docs/PLAYTEST.md`) |
| 1 | Realistic world, wizard character and movement | Movement, terrain, sky written. Asset pipeline for scanned ground, trees, rocks written; download script run and checked. Mannequin auto-detect written. MetaHuman and robes are manual |
| 2 | Magic, spellcasting and environmental interaction | Six spells written (earth, nature, creation, air, summoning, elements) plus blink. Element availability follows knowledge |
| 2a | **Knowledge framework** | Rules and catalogue tested. Component, grimoire screen, study, experiments and saving written |
| 2b | **Mysteries, first five types** | Generators and solvers tested. Actors, manager, hints, riddles and saving written |
| 3 | Resource gathering, inventory and crafting | First part done 2026-12-11 (`docs/ITEMS.md`): the satchel (U), gathering from trees, plants, stones, the water's edge and high ground, crafting by hand and at the workbench, hearth and cauldron, books as items (the Book route), keepsakes as real items (older saves moved over), books on the clothier's shelf and in the old places. Second part done the same day (`docs/GRIMOIRE.md`): the grimoire as a mouse screen (a note under every idea, chapters of one's own with text and a drawing, reordering, "Things I can make") and the starting-knowledge menu (F7: the seed, the same wizard or a new one who knows only the ticked ideas). Phase 3 done. A title screen with settings, sound controls and quit followed on 2026-12-12 (`README.md`) |
| 4 | Building, decorating and terrain manipulation | First part done 2026-12-11 (`docs/PUZZLES.md`): the build menu (Tab) with a picture of every piece and structure, doors that open, decor pieces, and **player-made puzzles**: levers, pressure plates, password lecterns, offering bowls and rune dials tied by the Enchant spell to doors, secret bookshelf doors, trapdoors, sinking walls, rising stairs, treasure chests and teleport circles, with rules set on an Enchantment screen; illusory walls. Second part done 2026-12-11 (`docs/PUZZLES.md`, `docs/BUILDING.md`): harmless **traps** (portcullis, gust vent, snare rune); four **ready-made puzzle buildings** (Rune Vault, Secret Library, Teleport Shrine, Trap Corridor); the **puzzle map**, a plan of every puzzle round the wizard where threads are tied by dragging and cut by a right click; **interiors** (nine furnishing and lighting pieces, a furnished Wizard's Study); **underground rooms** delved with Shape the Land (a stair down to a torchlit chamber cut into the land, three sizes, saved); **sculpted stone** (blocks raised, carved, added to and smoothed, saved sample for sample). Phase 4 is done. |
| 5 | Gardening, alchemy and magical creatures | Not started (plant growth exists). Ingredient experiments on the same rule table as the elements; plant and creature observation as knowledge; original potions as named, teachable entries |
| 5a | **Languages and deeper mysteries** | Not started. The ancient language beyond numerals and the Translation route; hidden inscriptions; enchanted books; treasure maps; passwords; puzzle types: symbol pillars, braziers, prisms, repair, constellations, music, board games, gravity, portals |
| 6 | NPCs, relationships and family life | Not started. Teachers and apprentices (the Instruction route in both directions); sphinxes and guardians; diplomacy as an alternative to every conflict |
| 7 | Villages, economies and civilisations | Not started in the engine; built on 7a. Settlements that grow as people move in; land to buy or claim; optional laws and taxes; **player businesses** (shop, farm, workshop, inn, school, trading company) with hired staff; ships and trade routes; droughts, wars, discoveries, festivals as events; a simplified background step for distant settlements; trade as a route to knowledge; academies the player can found; creative-resources and living-expenses settings |
| 7a | **Economy simulation** | Core tested: currency, conserving trade and barter, production, households, wages, prices, seasons, events, business closure and founding, caravans, price settings, service value. Not connected to the game yet. Connects through phase 3 (items and coin as inventory), phase 6 (NPCs as the households and workers) and phase 7 (settlements). Known weakness: bakeries in very poor towns are unsteady |
| 8 | Procedural world expansion | Seeded generation exists. To do: World Partition and streaming; **hidden places**: temples, towers, academies, labyrinths, libraries, underwater ruins, waterfall chambers, tombs, moon-phase caves, seasonal doorways, larger-inside rooms, pocket dimensions; environmental mysteries tied to shadows, animals, weather and sky; seasons and moon phases |
| 9 | Advanced graphics, sound and optimisation | Audio: all 51 events have sounds. Visual overhaul under way, item by item in [`VISUAL_OVERHAUL.md`](VISUAL_OVERHAUL.md) (terrain, scanned ground, ecological plants, dense grass, exposure done; benchmark at 55-70 fps on an RX 6800). To do: Niagara effects, Water plugin, Landscape migration, LOD and streaming budgets |
| 10 | Playtesting and distribution | Not started. Includes a pass that every lifestyle (hermit, scholar, builder, explorer, ruler) is fully playable without the others, and without combat |

## Order of work

1. Done: the project builds in Unreal Engine 5.8 and starts.
2. Done 2026-12-11: play through phases 1 to 2b (movement, spells, building, puzzles, grimoire, saving, audio) and fix
   what misbehaves. All checks pass in both the packaged Development and Shipping builds, by day and night, with scripted playtests that use the real input path, run in the packaged
   build: walking from the woods into the cottage, every spell, study, grimoire, a speaking stone, and a terrain
   edit, a conjured piece and cleared grass surviving quit and restart. Checklist and commands: [`PLAYTEST.md`](PLAYTEST.md).
3. Phase 3 (satchel, gathering, crafting, books, keepsakes; the grimoire screen and the starting-knowledge menu):
   done 2026-12-11.
4. Phase 4, first part (the build menu, doors, decor, player-made puzzles and the Enchant spell): done 2026-12-11.
5. Phase 4, second part (traps, ready-made puzzle buildings, the puzzle map, interiors, underground rooms, sculpted
   stone): done 2026-12-11. Phase 4 is complete.
6. Next: to be agreed (phase 5, gardening, alchemy and magical creatures, is next in the table).

Running `python Tools/fetch_assets.py` and adding the Third Person content pack can happen at any point and
does not block the build.
