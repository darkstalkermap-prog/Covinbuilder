# Playtest: checklist and how to run it

Goal (roadmap "Order of work", step 2): play phases 1 to 2b through (movement, spells, building, mysteries,
grimoire, saving, audio) in a real build and fix what misbehaves; walk from the forest into the cottage; make
one terrain edit and place one piece, quit, start again and find both. Editable terrain stays.

## Scripted playtests (real input)

`Game/WWPlaytest.*` plays the game through `APlayerController::InputKey`, the same entry the viewport uses for a
real keyboard and mouse: keys are pressed and released, mouse buttons held, and turning is mouse movement. The
wizard's movement, camera, spells, saving and quitting code run exactly as for a player.

```
<game> -windowed -ResX=1280 -ResY=720 -WWPlaytest=<folder> -WWPlaytestSet=<set> [-WWPlaytestHour=<h>] [-WWPlaytestFrames=0]
```
`<game>` is the packaged `ArcaneRealms.exe`, or `UnrealEditor.exe <uproject> -game`.

| Set | What it does | Pass when |
|---|---|---|
| `walk` | Finds the nearest woods (10+ trees within 15 m) and starts there, then holds W (and Shift on open ground) and steers with the mouse to the cottage door and inside; looks round the room | the wizard ends in the room |
| `edit` | Shape the Land (1) aimed at the meadow, left button held 3 s; Conjure (3), one click; then Esc, Enter (save and quit) | the ground rose, one new piece |
| `reload` | Starts again from that save (run it after `edit`, same folder) | the ground height and the piece (kind, place) are as they were |
| `tour` | Space, F + Space, F, X, spells 2 (grow, clear), 3 (conjure, dismiss), 4 (carry), 5 (summon), B at the hearth, 6 (cast fire), J, V, R at a speaking stone and the right number key | every action has its effect |
| `craft` | U, reads the starting book (Enter); R on three wildflowers, a tree and the water's edge; B at the water (learns water by looking); U, Right, makes kindling by hand; R at the cauldron, steeps herbs (an experiment: learns simple remedies); K to creative knowledge (clay is learned by experiment); R at the hearth, fires clay cups and brews tea; drinks the tea from the satchel; K back; Esc, Enter (save and quit). The wizard is placed beside each thing | the book teaches, every gathering adds to the satchel, a picked flower says "Picked over", looking teaches water, the experiment teaches remedies and uses one herb, each recipe makes its thing, the tea gives back magic |
| `craftload` | Starts again from that save (run it after `craft`, same folder) | the satchel is exactly as it was left and the picked flower is still picked |
| `grimoire` | J; clicks "Things I can make"; opens a discipline, clicks the note box under an idea and types a note; Esc (leaves the box), Down (next chapter); "A chapter of my own", Ctrl+A in the title and types a name, types its pages; picks woad blue and draws a river, ink and draws a mill, red ochre and draws a cross, Undo line, draws the last line again; Move up; Esc; J, then J on the screen; Esc, Enter (save and quit). Mouse and typing go in as Slate events, as the game window passes a player's on | J opens a screen with the mouse; every click, note, name, page and line is in the grimoire with the right inks; Esc first leaves the box; the chapter moves up; Esc closes and gives the mouse back; J reopens it at the same chapter with its drawing |
| `grimoireload` | Starts again from that save (run it after `grimoire`, same folder); J, opens the chapter and the discipline | title, pages, the drawing point for point, the note and the chapter's place all came back and show on screen |
| `newworld` | F7, "Stay in this world"; F7, "A new wizard", "Nothing at all"; ticks the idea resting on the most others, unticks one it rests on, ticks it again; Ctrl+A in the seed box and types 4242; "Weave the world"; J, Esc; Esc, Enter (save and quit) | the menu opens with the mouse; staying changes nothing; ticking ticks what an idea rests on and unticking takes away what rests on it; the world comes from seed 4242; the new wizard knows exactly the ticked ideas, has a blank grimoire and a new satchel |
| `newworldload` | Starts again from that save (run it after `newworld`, same folder) | the seed and exactly the chosen ideas came back (the usual starting ideas stayed away), still no chapters of their own |
| `mechanisms` | Levels a plot away from the cottage and sets out the puzzle pieces. Conjure (3), Tab: the build menu; clicks "Doors and mechanisms", clicks the Find box and types "lev", clicks the lever's card; one click places the lever where the wizard looks. Tab, types "plank" at once, Enter; a click aimed at a doorway wall. Enchant (7): clicks the lever then the sinking wall, the plate then the rising stair, one circle then the other. R with Enchant on the lectern (types its word in the screen), the dial (clicks 7), the chest (puts a branch in), the stair (stays open), the bowl (wants resin), each closed with Done. Levitate (4) in hand: R on the lever; R on the door; R at the lectern with a wrong word, then the right one with capitals and spaces; stands on the plate and steps off; R on the dial seven times; R on the chest; R on the trapdoor twice, then (tied to the bowl) again, and R on the bowl; walks (W) through the illusory wall and into a circle; a look over the yard with Enchant; Esc, Enter (save and quit) | the menu opens with the mouse and every picture is drawn; the category, Find and Enter pick the right piece; the lever lands where aimed and the door in the doorway's opening; each click ties a thread; every setting is kept; the wall sinks, the bound door stays shut, the wrong word opens nothing and the right one opens the door; the stair rises and stays; the chest unlocks at 7 and its branch comes back; the trapdoor works by hand, then only by offering; the wizard passes through the illusory wall and steps out of the other circle |
| `mechanismsload` | Starts again from that save (run it after `mechanisms`, same folder); R pushes the lever back; walks into the far circle | every piece is where it stood with its id and threads; words, numbers, the bowl's item, the stair's rule, the pairing and every state (lever pulled, wall sunk, stair up, door open, chest open and empty, trapdoor open) and the satchel came back; the wall rises again; the circles still carry the wizard |
| `manual` | No script; only the playtest save slot, for checking by hand | - |

Playtests save to the slot `ArcaneRealmsPlaytest`, never over the player's world. Results: `<folder>/result_<set>.txt`;
footage: `<folder>/frames_<set>/` (JPEG, with game times in `frames_<set>.csv`), made into a video by
`G:\GameDev\tools\covin_video.py <folder> <set> <out.mp4> "<caption>"`. Frame times in `result_walk.txt` are clean only with `-WWPlaytestFrames=0`.

Debug switches for the `walk` set (they act while it stands still for its first 6 s):
`-WWCmds=4=ww.Tune~WandGlow~3;10=ww.Tune~clear` runs console commands at playtest-clock seconds (`~` stands for a space), and `-WWPlaytestSettle=<s>` holds the wizard still that long first. `ww.Tune <name> <value>` overrides a lighting value live (SkyNight, MoonFull, NightEVMin, NightEVMax, TwilightEV, WandGlow); `ww.Tune clear` forgets them. Give each change 4-6 s: the eye adapts and clouds re-light slowly.

`-WWProbeFlags=VolumetricCloud,SkyLighting,Fog` turns each listed engine show flag off for 0.6 s in turn and logs when, so the
footage shows which feature draws something odd; `-WWProbe [-WWProbeX=170 -WWProbeY=190]` lists what lies under that screen
pixel (meshes, fog volumes).

## Checklist (2026-12-11)

| # | Item | State |
|---|---|---|
| 1 | Packaged Windows build (Development) cooks and runs | done: no cook warnings; 16-view tour 10-18 ms a frame |
| 2 | Walk from the forest into the cottage, real input | done (`walk`): 115 m from a wood, through the door, no snags |
| 3 | Terrain edit + placed piece survive quitting and restarting | done (`edit` then `reload`) |
| 4 | A way to quit from inside the game | fixed: there was none (only Alt+F4, unsaved work lost silently). Esc asks; Enter saves and quits, N quits without saving, Esc again stays |
| 5 | Core actions through real input | done (`tour`, 16 of 16) |
| 6 | Mysteries placed inside the village | fixed: the five starter mysteries avoided only the cottage, so the village (added later) stood on them; a riddle stone was behind a house and their 13 m levelling could cut house plots. Now 16 m clear of anything built, further out when the near ring is full. Worlds saved before keep their old spots (F7 makes a new world) |
| 7 | 9 m aim ring always on, sweeping across the view while walking | fixed: hidden while moving unless a cast button is held |
| 8 | Key list over bright sky hard to read | fixed: faint dark backing, lighter text |
| 9 | Benchmark views `02_cottage`, `08_misty_morning` and `09_night` look from inside a village tower | fixed: these three shots now step the camera round the cottage (0, +20, -20, +40 ... degrees) until a ray finds nothing in the way, traced both ways so a camera inside a building counts as blocked, and with SIMPLE collision (build pieces have no per-triangle collision: a complex trace passes through them). The log says how far each shot turned |
| 17 | Aim rings, the levitate box and the summon direction line used debug drawing, which a Shipping build compiles out | fixed: `UWWSpell::DrawAimLine` / `DrawAimBox` send them to the world's line batcher, which Shipping keeps. Checked in a Shipping package (`exports/covinbuilder_shipping`): ring shown, same colour; walk, edit, reload and tour all pass, night walk 14.3 ms average |
| 18 | No stars in the packaged night sky | fixed: the star dome uses the engine's `SM_SkySphere`, loaded by path, so the cooker left it out (log: "SkipPackage ... SM_SkySphere") and the packaged sky was plain dark blue. `/Engine/EngineSky` is now on the cook list (it holds the cloud material too). Night walk 15.2 ms average, as before |
| 10 | Engine notice "skydome does not cover that part of the screen" for the first frame after a long teleport | open, non-shipping builds only, one frame |
| 11 | The aim rings are debug lines: a Shipping build would show none | fixed, see 17 |
| 12 | Grass cleared by the growth spell grows back after loading | fixed: the cleared circles are saved (`GroundCleared`, empty in older saves); checked by `edit` / `reload` |
| 13 | Packaged build had no working cloud material (the engine's cloud material is only named by a path, so it was not cooked): no clouds by day, a fallback blob | fixed: `/Engine/EngineSky/VolumetricClouds` added to the cook list in `DefaultGame.ini`. Costs about 2.5 ms a frame (packaged walk 16.7 ms average, 24 ms 99th percentile, was 14.2 / 21) |
| 14 | At night one pale blue "cloud" glows low over the hills, the brightest thing on screen | fixed: it was not a cloud but a glow-grove mist bank (26 m of glowing local fog) seen from far off; it vanished with `ShowFlag.Fog 0`, not with the cloud flag. Each bank now fades out between 60 and 160 m from the eye (`AWWGlowGrove::Tick`), so it is still there when you walk into the grove. Night measurement at the spot: brightness 94 -> 11. Lesson: measure frames, labels on a contact sheet once covered the blob and made several unrelated changes look like fixes |
| 16 | Woods near black at dusk (sun down, moon not up) and hard to read at night under trees | fixed: twilight opens the eye up to 2.2 stops (was 0.6), and the wizard carries a soft pale wand glow (5 cd, 18 m, no shadows) that fades in as daylight goes (`WandGlow` in `AWWWizardCharacter`). Moonlit night keeps its darker look. Packaged night walk 15.2 ms average, 20.8 ms 99th percentile |
| 15 | Test steering grazed the 110 cm door frame when coming from the side | not a game fault: a player lined up with the door passes; the scripted walk enters cleanly when it starts in front |

Last full run (packaged build, 2026-12-11): `walk` day and night, `edit`, `reload`, `tour` 16 of 16 all pass; no errors in the
game log; footage in `G:\GameDev\exports\covin\final\video`.
