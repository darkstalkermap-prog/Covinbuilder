# Items, gathering, crafting and books (phase 3)

Phase 3 gives the wizard things to carry: what they gather from the land, what they make, the books they read
and the keepsakes the old places give up. It follows the same rules as the rest of the game: nothing levels up,
knowledge is the only progression, and every rule lives in plain C++ with tests (`Core/WWItems.h`,
`Tests/Core/test_items.cpp`).

## The satchel

- One satchel holds every item. `U` opens it. Up/Down choose a line, Enter uses it (read a book, drink a tea,
  make a recipe), Left/Right switch between what is carried and what can be made, U, Backspace or Esc closes
  (R too, at a work place), as in the textile panels.
- It also lists the textile stores (money, dyes, raw fibre) so there is one place to see what the wizard owns;
  cloth and garments stay in the wardrobe (`I`).
- No weight limit for now. Carrying limits belong to the optional survival rules (planned with the game modes).

## Gathering (R on a plant, a rock or the ground)

| Source | Gives | Recovers |
|---|---|---|
| Oak | fallen branches; sometimes oak galls (a dye) | 1 day |
| Pine | fallen branches, pine resin | 1 day |
| Bush | elderberries (food and a dye) | 2 days |
| Wildflower | meadow herbs, sometimes marigold heads (a dye); on high ground at night, moonbloom instead | 2 days |
| Fern | fern fronds | 2 days |
| Fallen deadwood | an armful of branches | 3 days |
| Boulder | fieldstone; sometimes flint; orchil lichen (a dye) | 3 days |
| Riverbank (ground at the water's edge) | clay | never runs out |
| Bare high ground | red ochre, once earth is understood (iron-red earth is told apart from plain soil) | never runs out |

Trees, boulders and deadwood are reached at their trunk or side; flowers, ferns and bushes by looking at the ground
beside them. High ground for moonbloom is more than 60 m above the lake; red ochre lies on rock and scree more than
30 m above it. A seedling gives nothing yet. A gathered plant is not destroyed: it stays, remembers when it was
picked (saved with the world), and gives again once it has recovered. Dyes go straight into the
dye stores the vats use. A dye met for the first time is learned by observation where the catalogue allows it.

## Crafting

A recipe needs its materials, sometimes a tool (kept, not used up), a place to work, and an idea the wizard
understands. Places: by hand (anywhere), the workbench, the hearth (a fireplace) and the cauldron, all existing
build pieces (the workbench is the cottage's "Alchemy Bench"). Standing at one and pressing R opens the satchel
on that place's recipes; recipes for the hand can be made at any of them too. Each recipe takes game
time. The same inputs always give the same thing.

| Makes | From | Where | Needs understanding of |
|---|---|---|---|
| Kindling | 2 branches | hand | nothing |
| Stone mortar and pestle (tool) | 2 fieldstone | workbench | stonework |
| Flint knife (tool) | 1 flint, 1 branch | workbench | stonework |
| Carved wooden cup | 2 branches, flint knife | workbench | woodwork |
| Fired clay cup | 2 clay, 1 kindling | hearth | clay |
| Herbal tea (gives back some mana) | 2 meadow herbs, a cup | hearth | meadow herbs |
| Restorative draught (gives back all mana) | 3 meadow herbs, 1 fern fronds, 1 resin, mortar | cauldron | simple remedies |
| Ground ochre (2 measures of dye) | 1 red ochre, mortar | workbench | earth |
| Elderberry preserve (food) | 4 elderberries, a clay cup | hearth | hearth cooking |

### Trying something new

A work place can also be used to experiment, as the Elements spell weaves two elements. The satchel shows a
"Try something new" row when the wizard understands both ideas of a trial and not yet its outcome (not in Creative
mode, which knows everything). Trying uses up an item, takes half an hour and records the observation in the
grimoire. The trials are listed in `Core/WWItems.h` (`GTrials`); their outcomes are reactions in the knowledge
catalogue. The first one: at the cauldron, meadow herbs steeped in water (meadow herbs + water, uses 1 meadow herbs)
teaches simple remedies. Water is understood by studying (B) a river or lake from close by.

## Books

A book is an item. Reading it (Enter in the satchel) takes an hour per idea and teaches through the Book route.
An idea whose groundwork is missing becomes an open question in the grimoire, as with every other route. Books
are kept after reading. Where they come from: "Hedgerow and Hearth" in the starting satchel; the clothier's shelf
(Lessons tab: "A Dyer's Almanac", "The Woodwright's Notebook", "Hedgerow and Hearth"); and the old places, which
give a book the wizard does not have yet along with their keepsake (vaults: "Notes on the Old Places", circles:
"On the Four Elements", rune blocks: "The Woodwright's Notebook", speaking stones: "Simple Remedies of the Valley",
mirror halls: "What the Moon Shows"; each has a second book, often "Counting Like the Builders", for when the
first is already carried).

## Learning the crafts by looking

Study (B) teaches the new crafts by observation where the catalogue allows it: a boulder teaches stonework, a tree
or fallen wood woodwork, a wildflower, fern or bush meadow herbs, the workbench woodwork, and the hearth cooking
once fire is understood. Simple remedies are learned by experiment (steeping herbs at the cauldron), from a book
or from a teacher, not by looking.

## Keepsakes

What the mysteries give up is now a real item in the satchel; the grimoire's Keepsakes chapter still records
what was found. Keepsakes from older saves are moved into the satchel when the save loads.

## Checks

- Rules: `Tests/Core/test_items.cpp` (catalogue, reachability from the land, books teach only book-learnable ideas
  in a readable order, the satchel, crafting is all-or-nothing and keeps tools, gathering is repeatable and keeps to
  its chances, keepsakes match the mystery rewards by name, every trial has an outcome, and every idea a recipe rests
  on that is learned by experiment has an experiment that gives it). `Tests/Core/test_knowledge.cpp` checks that every
  idea marked as learnable by experiment has one.
- In the packaged game: the `craft` and `craftload` playtests (`docs/PLAYTEST.md`). The tour checks that solving a
  riddle puts a keepsake and a book in the satchel.

## Not in this part of phase 3

Selling items for coin (waits for traders, phase 7); seeds that can be planted; carrying limits. The grimoire
screen and the starting-knowledge menu came in the second part: `docs/GRIMOIRE.md`.
