# The grimoire screen and a new world (phase 3, second part)

Done 2026-12-11. Both are screens with the mouse, built in C++ with UMG (there are no widget Blueprints):
`UI/WWGrimoireWidget`, `UI/WWNewWorldWidget`, shared pieces in `UI/WWUIKit`, the drawing in `UI/WWSketchPad`.
The rules they follow (chapter order, drawing limits, what ticking an idea ticks) are plain C++ in
`Core/WWGrimoire.h`, tested by `Tests/Core/test_grimoire.cpp`.

## The grimoire (J)

Chapters down the left, the open chapter's pages on the right. While it is open the world is dimmed behind it, the
wizard stands still and the mouse works the page. **J** or **Esc** closes it (Esc first leaves a box you are
typing in); **Up / Down** choose a chapter when you are not typing.

| Chapter | What is on its pages |
|---|---|
| One per discipline the wizard knows something of | every understood idea: its text, how it was learned, how practised it is, and a **note box** under it for the wizard's own words |
| Open questions | ideas met but not yet understood, what each rests on and (in Guided learning) where that might be met |
| Experiments | every experiment and what came of it |
| Keepsakes | what the mysteries gave |
| Things I can make | every recipe the wizard knows: what it makes, where (by hand, workbench, hearth, cauldron) and from what |
| Chapters of one's own | a title, free text, and a drawing |

- **A chapter of my own** adds one (up to 40), named "My notes 1" and so on until renamed.
- The drawing: drag with the left button. Three inks: ink, red ochre, woad blue. **Undo line**; **Clear drawing**
  and **Tear out this chapter** need a second press.
- **Move up / Move down** move the open chapter, own or not. The order is kept; an idea from a new discipline takes
  its natural place next to the chapter it follows.
- Limits: title 60 letters, note 2,000, pages 8,000; 400 lines and 12,000 points to a drawing, 1,500 to a line.
  Points are kept as shares of the pad, so a drawing looks the same at any screen size.
- Everything is saved with the world (`FWWGrimoireSave` in the save file: notes on each idea's record, own chapters
  with their lines, the chapter order). Older saves load with empty notes and no own chapters.

## A new world (F7)

F7 opens a menu instead of weaving a new world at once:

- **Seed**: a number, filled in at random; **Another seed** draws a new one. The same seed always weaves the same land.
- **Who walks into it?**
  - **The same wizard** (as before): keeps what they know, their grimoire, clothes and satchel.
  - **A new wizard**: a blank grimoire, a new satchel (one book), plain clothes, and knows only the ideas ticked
    below. This is the custom starting knowledge from the design.
- The list holds every idea, by discipline, with what it rests on. **Ticking an idea also ticks what it rests on;
  unticking one unticks what rests on it**, so a new wizard never knows an idea without its groundwork.
  Presets: **The usual start**, **Nothing at all**, **Everything**. The menu remembers the last choice while the game runs.
- **Weave the world** or **Stay in this world** (Esc). As before, nothing is saved until F5.

A new wizard's choice survives saving: the usual starting ideas a new wizard did not tick do not come back on
loading (the save records which starting ideas were offered).

Not done: a title screen at launch. The game still opens straight into the last saved world (or a fresh one), and
a new world with a new wizard is chosen from inside the game with F7.

## Checked

- Rules: `test_grimoire.cpp` (order, moving, drawing limits and rounding, ticking and unticking).
- In the packaged game, with Slate mouse and key events as the game window passes a player's on
  (`docs/PLAYTEST.md`): `grimoire` (11 checks), `grimoireload` (6), `newworld` (13), `newworldload` (3).
