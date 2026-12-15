# Arcane Realms: The Worldweaver — game design

> You are not rewarded for following a path. You are empowered to create your own.

This document states the rules the design holds itself to. Where it says a thing is **in the prototype**, the
code exists in this repository (written but not yet run in Unreal Engine unless stated). Everything else is
planned and is scheduled in [`ROADMAP.md`](ROADMAP.md).

## 1. What the game is

A realistic, open-world wizard life simulator and world-building sandbox for Windows PC. You live in the world
as a wizard and you also shape it: land, water, forests, buildings, settlements. The game is about becoming
whoever you want to be, not about becoming the most powerful character.

A player may spend an entire life in a woodland cottage growing herbs and brewing potions and never see a
fight. Another may found an academy, raise dragons, dig up ruins, build a kingdom or study the stars. Each of
these is a complete way to play, with its own depth, and none is the "real" game.

## 2. What the game does not have

These are design constraints, not omissions.

- No character levels and no experience points.
- No classes and no mandatory skill trees.
- No forced tutorials, quests, storyline or final boss.
- No level-gated equipment or locations.
- No mandatory combat. Where a danger exists there is a way past it that is not fighting.
- No artificial progression barriers, and no penalty for a peaceful or simple life.
- No completion percentages. The game never tells you how much you have not found.

**Audit of the existing code against this list:** there was no XP, level or skill-tree code to remove. Two
things did not fit and were changed: puzzle rewards were going to raise maximum mana (a statistic) and now give
knowledge and objects instead; and elements in the Elements spell are available only once understood, rather
than being unlocked by any counter. Mana remains as a short-term resource that limits how much can be done at
once in the non-creative game modes; nothing increases it.

## 3. Knowledge is the only progression

Every ability exists because the wizard understands something. Understanding is gained by one of seven routes:

| Route | Meaning | In the prototype |
|---|---|---|
| Observation | Studying something in the world | Yes: `B` studies a hearth, water, bare rock, the high air, old carvings |
| Experiment | Combining things and seeing what happens | Yes: weaving two elements |
| Puzzle | Solving one of the old mysteries | Yes |
| Instruction | Being taught by someone or something | Partly: an answered speaking stone teaches an element. NPC teachers come with phase 6 |
| Practice | Working with a thing until its nature is clear | Rules exist; not yet a source of new topics |
| Book | Reading | Phase 3 (books are items) |
| Translation | Working out an old text | Phase 5a |

Rules the catalogue must obey, enforced by automated tests on the real data:

1. **Several routes to everything.** Any topic that is not known from the start lists at least two routes. No
   knowledge is locked behind a single quest, teacher, puzzle or place.
2. **Prerequisites only where one idea rests on another.** You cannot follow why the vaults were locked with
   questions before you can read the numerals the questions are written in. There are no numeric requirements.
3. **No dead ends.** Prerequisites never form a loop, and no choice ever closes off a discipline.

An idea met before its prerequisite is understood is not lost: it is written into the grimoire as an open
question and resolves itself when the missing idea is learned.

### Disciplines

Twenty disciplines, none required, any combination allowed: elemental magic; ancient languages and runes;
archaeology and history; astronomy and celestial magic; alchemy and potion brewing; herbalism and botany;
architecture and magical construction; healing and medicine; enchanting and artifact creation; magical
zoology; necromancy and spirit magic; illusion and transformation; weather manipulation; dimensional and
portal magic; divination; farming and animal husbandry; cooking and baking; blacksmithing and jewelry making;
music and enchanted instruments; commerce and settlement management.

The prototype's catalogue has 17 topics across elemental magic, runes, archaeology, astronomy, alchemy and
weather. The grimoire shows a chapter for a discipline only once something has been written in it.

### Mastery

Mastery of a technique is a value from untried to effortless. It is described in words in the grimoire, never
as a number.

- It rises only from **meaningful use**: use that achieved something. Casting at nothing teaches nothing.
- It is **capped by understanding**. With no related theory, practice stalls at about a third of the way.
  Each related idea understood raises the ceiling. Casting a basic spell five thousand times does not teach
  advanced magic (this exact case is a test).
- It changes **efficiency, precision, control and reliability**, not raw power. In the prototype a mastered
  element costs half the effort to call.

### Experimental magic

Experiments follow fixed rules. The same combination always gives the same result, in either order, so results
can be reasoned about, written down and taught. In the prototype: fire with air gives lightning, fire with
water steam, fire with earth molten stone, water with earth clay, water with air mist, earth with air dust;
lightning does not bind with anything yet, and each failure says why in the world's own terms. Every attempt is
recorded in the grimoire's Experiments chapter.

Planned extensions use the same rule table: ingredients (alchemy), symbols and gestures (spell-making),
environmental conditions (time, weather, moon), and combining three or more aspects. Discovered spells and
recipes become entries that can be named, annotated and taught to apprentices.

### The grimoire

The grimoire replaces the skill tree. It is a screen worked with the mouse (`J`; details in `GRIMOIRE.md`). It shows,
by chapter: what is understood, how it was learned and how practised it is, with the wizard's own note under each
idea; the open questions; every experiment and its outcome; keepsakes; and the recipes the wizard knows ("Things I
can make"). The wizard can add chapters of their own with a title, free text and a drawing in three inks, tear them
out, and reorder every chapter. All of it is saved with the world. Planned: creature and plant observations,
language notes, maps.

### Sandbox settings

| Setting | In the prototype |
|---|---|
| Natural discovery (nothing is pointed out) | Yes (`K`) |
| Guided learning (the grimoire suggests where an idea might be met) | Yes, the default |
| Creative (everything understood) | Yes |
| Custom starting knowledge | Yes: F7 can bring a new wizard into the new world who knows only the ideas ticked in the menu (ticking an idea ticks what it rests on); presets: the usual start, nothing at all, everything |
| Optional experimental failures, survival needs, learning complexity | Planned with the settings menu |

## 4. Natural consequences, not restrictions

The world runs on consistent physical and magical rules. A forest is dangerous because of what lives in it and
what the weather does there, not because of a number on the player. Any challenge can be met by more than one
of: understanding, preparation, building, diplomacy, magic, stealth, going around, or coming back at another
time. Combat is never the only answer where a reasonable alternative exists.

## 5. Mysteries: puzzles, riddles and hidden places

Mysteries are always optional. Nothing else in the game waits on one being solved. They pay in understanding
and objects, never in power.

### In the prototype: five kinds

| Kind | What you do | Generated and checked how |
|---|---|---|
| Rune vault | Read a number sequence carved in the builders' numerals (bar = five, dot = one, upright stroke = nothing) and dial the next term on stone pillars. The door sinks into the ground | Six sequence rules; a sequence is used only if exactly one known rule fits it |
| Elemental circle | Wake pedestals in ascending order of their numbers, each with the element its gem shows | Order and elements from the seed; validated |
| Scattered runes | Carry each glowing rune block to the ring of its colour with the Levitate spell | Positions from the seed |
| Speaking stone | Answer a riddle. A wrong answer silences the stone for a while, nothing worse | 16 original riddles on nature, the sky, alchemy and myth, by difficulty |
| Hall of mirrors | Turn mirrors so a beam reaches the dark crystal. Some mirrors are decoys | A path is laid out first, then scrambled; solvability confirmed by exhaustive search |

Each new world places thirteen: one gentle example of each kind near the start and eight harder ones further
out. Four difficulties (beginner to legendary) change size and rule set. Some vault tablets can only be read at
night. Many puzzles have more than one solution (any mirror arrangement that delivers the beam counts).

**Hints** come from the enchanted journal (`H`): three steps from vague to explicit for the nearest mystery,
or a direction if none is near. `Shift+H` turns them off entirely.

**Framework.** A puzzle is a set of parts (dial, pedestal, socket, mirror, speaker), a solved condition, a
reward and saved state. Parts respond to three kinds of input: interaction, an element cast at them, and an
object brought to them. New kinds reuse the parts. Generation and validation live in engine-independent code
with tests.

### Planned puzzle types

Rotating symbol pillars; brazier sequences; crystal prisms that split and colour light; repairing broken
statues, bridges and mechanisms; puzzles needing each of the five elements in combination; constellation
alignment; musical puzzles with enchanted instruments; magical chess and board games; gravity and floating
platforms; linked portals.

### Planned riddles and old knowledge

Enchanted books with hidden messages; an ancient language learned word by word (the numerals are its first
piece); logic puzzles; cryptic treasure maps; inscriptions revealed by spells; passwords found by exploring;
sphinxes and guardians.

### Planned hidden places

Underground temples, abandoned towers, forgotten academies, forest labyrinths, hidden libraries, underwater
ruins, chambers behind waterfalls, tombs, caves that open at certain moon phases, doorways that appear in
particular seasons or weather, rooms larger inside than out, pocket dimensions reached through objects.

### Environmental mysteries

Clues in shadows, animal behaviour, plant growth, weather, the sky and magical disturbances; mysteries that
need several visits, different spells, particular ingredients or a time of day. The night-only tablets are the
first of these.

### Rewards

Forgotten spells, rare ingredients, artifacts, staffs and wands, building blueprints, enchanted furniture,
creature eggs, seeds, knowledge, hidden realms, new techniques. In the prototype a solved mystery gives lore,
sometimes the numerals or an element, and a named keepsake, a real item in the satchel (`docs/ITEMS.md`).

### Player-made puzzles

Players build their own secret rooms, enchanted locks, password doors, moving stairs, illusory walls, vaults and
teleport chambers with no programming. In the game since phase 4 (`docs/PUZZLES.md`):

- **Triggers**: lever, pressure plate (the wizard or anything built resting on it), password lectern, offering bowl,
  rune dial (the old numeral script).
- **Things that open**: plank and bookshelf doors, trapdoors, sinking walls, rising stairs, treasure chests (the
  reward: whatever the builder put in), paired teleport circles. And the illusory wall, which only looks solid.
- **The wiring**: the Enchant spell draws a glowing thread from a trigger to what it opens. On the Enchantment screen
  the builder says when it opens (any one, all, all in order), what then (stays open, or closes again after so many
  seconds) and whether it works the other way round.

Added in the second part of phase 4: harmless traps (portcullis, gust vent, snare rune), underground rooms, four
ready-made puzzle buildings and the puzzle map, a plan of every puzzle and its threads. Still planned: labyrinths.
Rune blocks are a buildable piece and press plates.

## 6. World building, life simulation and the rest

Unchanged from the original brief and scheduled in the roadmap: terrain, water and forest shaping; free-form
building and decoration; gardening, alchemy and creatures; NPCs, relationships and family; villages, economies
and civilisations; twelve schools of magic; four game modes (God Mode, Wizard Life, Survival, Peaceful);
realistic graphics with Nanite and Lumen; the dynamic audio system.

## 7. A living economy

The economy is part of the world, not a duty. A wizard can live as a hermit and never touch a coin, live by
barter and gifts, or run a trading house. Nothing in the game requires buying, selling, owning or paying.

### How it works

- **Goods are made, moved and used up.** Farms, bakeries, woodcutters, mines, smithies, herb gardens and potion
  shops turn labour and inputs into goods; households eat, wear out and want things. Nothing appears from
  nowhere and nothing vanishes except by being used.
- **Prices come from scarcity.** Each settlement has its own price for each good, moving a few percent a day
  toward what stock and demand justify, between a floor and a cap. When buyers turn goods down for being too
  dear, the price comes down. Harvest goods are stored through the year, so grain is cheap after harvest and
  dearer before it.
- **Money is copper, silver and gold** (12 copper to a silver, 20 silver to a gold). Barter and gifts work
  everywhere; knowledge and services can be traded like goods.
- **People behave like people.** Households buy necessities first, then what they like and can afford. Workers
  drift toward better pay and leave work that does not pay. Businesses that nobody works for close. A lasting
  shortage leads a household with savings to open a new business.
- **Regions differ and trade.** Settlements have different yields. Caravans buy what is cheap in one place and
  sell it where it is dear, when the difference covers the road. Ships are planned on the same rule.
- **Events** such as blight, bumper harvests, and later droughts, discoveries, wars and festivals change
  yields or demand for a time, and prices follow.
- **Knowledge has value, not rank.** What a healer, enchanter, teacher or builder can charge depends on how
  useful, how good, how rare and how trusted the service is. There is no level in the sum.

### The player's part, all optional

Selling goods and services; opening a shop, farm, workshop, inn, school or trading company and hiring for it;
buying or claiming land; founding a settlement that grows as people choose to move there; setting laws and
taxes, or none. Each of these is a later phase built on the model above (see the roadmap).

### Economy settings

Fully simulated, relaxed (prices move a third as far), or fixed prices; an abundance multiplier for scarcity;
sales tax on or off; and, planned with the game modes, unlimited creative resources and optional living
expenses and hardship.

### What exists today

The simulation itself, as engine-independent code with automated tests: currency, atomic trade, barter and
payment that conserve money and goods exactly; production, consumption, wages, prices, seasons, events, labour
movement, business closure and founding, and caravans between two settlements; the three price settings,
abundance and tax; the service-value rule. It is not yet connected to the game: there are no NPCs, shops, items
or settlements in the Unreal project to attach it to until phases 3, 6 and 7.

One known weakness, measured by the tests and not hidden: in a town with very poor farmland, the bakery is
unsteady in the hungry months, and a caravan narrows the price gap without yet reliably reducing hunger.

## 8. Technical shape

- **Rules as plain data and plain C++** in `Source/ArcaneRealms/Core/`, with no engine dependency, so they can
  be tested on any machine: terrain, puzzle generation and solving, the knowledge catalogue and its rules,
  the economy simulation.
- **Unreal classes are thin** over those rules: `UWWKnowledgeComponent` (what is known, grimoire, saving),
  `AWWPuzzle` (parts and presentation), `AWWPuzzleManager` (placement, rewards, hints, riddles).
- **Adding content is adding table rows**: a topic, a reaction, a riddle, a keepsake, a building piece, a
  sound event. The tests then check the new rows against the design rules.
