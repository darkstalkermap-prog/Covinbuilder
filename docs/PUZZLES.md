# The build menu and player-made puzzles

Phase 4, first part (2026-12-11). A builder can now pick pieces from a menu with pictures, and build puzzles of
their own out of triggers, things that open and threads of enchantment, with no programming.

## The build menu (Tab)

With Conjure (3) or Summon Structure (5) in hand, Tab opens the build menu instead of stepping to the next piece.

- Categories down the left ("Everything" first, then Structure, Furniture, Garden, Textiles, Doors and mechanisms,
  Decor and the town's pieces); the menu opens on the category of the piece already in hand.
- A Find box at the top that has the keyboard as soon as the menu opens: type part of a name, Enter takes the first card.
- A card for every piece or structure, with a small picture drawn from the piece's own shapes on the computer's
  processor (`UI/WWPiecePictures`): every part's faces, flat-shaded in the piece's colours, seen from the front, a
  little to the left and above. Nothing is cooked or rendered off screen; the pictures are drawn a few each frame
  (within about 8 ms) so opening the menu never stalls the game. A stair that rises is drawn risen.
- Clicking a card takes it in hand. Tab or Esc closes the menu. Outside the menu the mouse wheel still steps through
  the pieces one by one.

## Doors that open

R opens and shuts any door, sinking wall, rising stair, trapdoor or chest that no enchantment holds.
A door conjured while aiming at a Doorway Wall snaps into its opening.

## The pieces (category "Doors and mechanisms")

| Piece | Kind | What it does |
|---|---|---|
| Lever | trigger | Set off while pulled. R pulls it and pushes it back |
| Pressure Plate | trigger | Set off while the wizard stands on it, or while any built piece rests on it (a crate, a rune block) |
| Password Lectern | trigger | Set off once someone speaks its word (R opens a line to type in; capitals and extra spaces do not matter) |
| Offering Bowl | trigger | Set off while it holds the item it wants (R sets one from the satchel in it, R again takes it back) |
| Rune Dial | trigger | Shows a numeral of the old script (bars of five and dots, a stroke for nought); R turns it on by one; set off while it shows its right number |
| Plank Door, Bookshelf Door | opens | Swing open (the bookshelf door is a secret door) |
| Trapdoor | opens | Its hatch falls open downward. Dig a pit under it (Shape the Land) and it is a trap: whoever stands on it drops when it opens |
| Sinking Stone Wall | opens | Sinks into the ground: a secret passage |
| Rising Stair | opens | Fourteen steps hidden under the ground rise into a stair 2.8 m high |
| Treasure Chest | opens | A reward: whatever the builder put in it. Whoever opens it takes all of it into the satchel. Locked while an enchantment holds it shut |
| Teleport Circle | opens | Paired with another circle: step into one and you step out of the other |
| Illusory Wall | - | Looks like stonework (spells and aim stop on it) but the wizard walks through |

Decor: Woven Rug, Tapestry, Candle Stand, Wall Shelf, Potted Fern.

## The Enchant spell (7)

School: Enchantment. It ties puzzles together with threads, drawn as glowing lines while it is in hand: gold from a
trigger that is set off, dim amber otherwise, pale violet between paired circles.

- **LMB** on a trigger starts a thread; LMB on a door, wall, stair, trapdoor, chest or circle ties it (3 magic).
  LMB on a circle and then another circle pairs them. LMB on another trigger moves the start there; LMB on nothing
  lets the thread fade.
- **RMB** on a piece cuts all its threads.
- **R** on a piece (from up to 25 m) opens its **Enchantment** screen:
  - for something that opens: which triggers open it (with Up / Down / Untie), **Opens when** any one is set off, all
    are, or all in this order (one out of turn starts the count again); **Then** it stays open for good or closes
    again a number of seconds after it is let go; **the other way round** (it stands open and shuts when its rule is
    met); a chest's contents (put in from the satchel, take back); a circle's partner (Unpair).
  - for a trigger: the lectern's word, the bowl's wanted item (chosen from what the wizard carries), the dial's
    right number, and what the trigger opens (Untie).

A thing that opens listens to at most 8 threads. An enchanted door says so when you try it by hand.

## Saving

Every puzzle piece keeps an id, its threads, its rule, word, number, item, its state (open, pulled, latched, how far
through an order) and a chest's contents in the world save (`FWWSavedPiece`, new fields empty in older saves).
On loading, everything takes its saved position at once and nothing counts as just set off.

## Code

| Part | Where |
|---|---|
| The rules (any / all / in order, stays or closes after N seconds, the other way round, words, the dial, threads) | `Core/WWMechanisms.h`, tested by `Tests/Core/test_mechanisms.cpp` |
| Piece kinds, moving parts, numeral faces | `Building/WWBuildTypes.h` (`Trigger`, `Opens`, `Moving()`), `Building/WWBuildCatalog.cpp` |
| The moving part, glow and numerals of a placed piece | `Building/WWBuildPiece.*` |
| Every frame: plates, rules, circles; R; threads; saving | `Building/WWMechanismSubsystem.*` |
| The spell | `UWWSpell_Enchant` in `Magic/WWSpells.*` |
| Screens | `UI/WWBuildMenuWidget.*`, `UI/WWEnchantWidget.*` (also the lectern's word line), `UI/WWPiecePictures.*` |
| Playtests | `Game/WWPlaytestMechanisms.cpp`: sets `mechanisms` and `mechanismsload` (`docs/PLAYTEST.md`) |

## Not yet

Underground rooms, interiors beyond the decor pieces, sculpted meshes, ready-made puzzle structures, traps that
harm (there is no harm in the game yet), and a visual editor that shows the whole puzzle as a diagram (the threads
in the world and the Enchantment screen do this job for now).
