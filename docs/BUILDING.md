# Rooms, underground rooms and sculpted stone

Phase 4 (2026-12-11). What the builder can make besides pieces and puzzles (`docs/PUZZLES.md`): furnished rooms,
rooms delved under the ground, and blocks of stone carved into any shape.

## Interiors

Nine interior pieces join the build menu (Conjure, 3, then Tab):

| Piece | Category | Notes |
|---|---|---|
| Writing Desk | Furniture | A pigeonhole rack, an inkwell and a quill |
| Armchair | Furniture | Padded, winged back |
| Wardrobe | Furniture | Two doors |
| Fireside Settle | Furniture | A high-backed bench for the hearth |
| Washstand | Furniture | A basin and a jug |
| Wall Sconce | Decor | A candle on an iron bracket, 1.8 m up; its firelight casts shadows |
| Hanging Lantern | Decor | Hangs from 2.8 m; its firelight wavers |
| Window Curtains | Decor | Red curtains on a rod, for a window wall |
| Candle Chandelier | Decor | A ring of candles hung from the ceiling |

Every piece that burns lights the room around it (a warm, wavering 1900 K firelight).

**Wizard's Study** (Summon Structure, 5): a ready furnished room to start from. A timber house with a chimney, a
fireplace, curtained windows, a writing corner under two sconces, a bookshelf, a rug, the settle and an armchair by
the hearth, a wardrobe and washstand, a chandelier, a hanging lantern and a fern. Everything in it can be moved,
recoloured or dismissed afterwards. Its windows glow at night.

## Doorways

Every doorway the world builds is at least 110 cm clear; the wizard is 68 cm across.

| Doorway | Clear width |
|---|---|
| Doorway wall (cottage, clothier, study) | 110 cm (a plank door or shelf door fits it) |
| Lane house door | 132 cm, two leaves standing open into the house |
| Shop front | 119 cm, a door beside the counter (shops had no way in before) |
| Round walls (wizard tower, mushroom house, hollow tree, stilt roundhouse) | 130 cm at the inside face (they were 60-64 cm: nobody could pass) |

- Walking at a doorway a little off its middle eases the wizard sideways into it (`-WWNoDoorAssist` turns this off).
- Walking into a closed plain door for a quarter of a second pushes it open. A door bound by an enchantment stays
  shut and says nothing (R says why), so a hidden door does not give itself away.
- When a world is made or loaded, and after any summons, the ground just outside each doorway is levelled if the
  step up is over 32 cm or the ground has come up over the sill. Props standing there move with the ground. This
  also mends worlds saved before it.
- A village plot is never levelled over another plot's own ground (their soft outer rims may still meet), and the
  clothier's shop is built before the cottage, so its levelling no longer reaches the cottage's doorstep.
- Hanging washing is drawn but not solid. The drying line's posts are. In new worlds the stilt roundhouse has a crate
  and a barrel on its porch instead of a washing line, which hung across its doorway.

## Underground rooms (Shape the Land, 1: the Delve mode)

Tab steps Shape the Land through its modes: Raise, Lower, Flatten, Smooth, **Delve**, Sculpt.

- Aim at the ground and the room's outline is drawn on it: the stair and the chamber beyond. Blue (the spell's
  colour) where it can be delved, red where not, with the reason in the status line.
- **LMB** delves the room (40 magic). The stair leads away from the wizard, along the nearest quarter turn: the
  wizard stands at its head.
- **The wheel** chooses the room's size: small (6 m across), middling (9 m), large (12 m, with four pillars).
- **RMB** on a room (its opening, or anywhere inside it) fills it in. Step out of it first.

What is made: the ground round the opening is levelled and paved; a straight stone stair, 2.4 m wide, goes down in
20 cm steps between walls that stand as a low kerb round the opening; past the opening the stair runs on in a
tunnel with a stepped ceiling into a chamber 3.6 m high with a cobbled floor and rough rock walls and ceiling,
lit by torches (three to five in the chamber, one on the stair near its foot; warm 2600 K firelight that wavers). The chamber lies deep enough to keep
at least 1.2 m of earth over its ceiling everywhere, so it is 5.4 m down under flat ground and deeper under a slope.

Refused, with the reason: within 40 cm of the water table (low ground near water: the room would flood; delve into
higher ground or raise the land first), more than 16 m down (land falling away steeply), too close to another
room (a metre of rock is kept between rooms, and the levelling round a new opening must not reach another room), or
too near the edge of the world.

The land over a room (its stair and chamber, walls included) is held by the room's stone: Shape the Land's ring
turns red there and the brush refuses, so the room is never opened from above or its stair buried. Fill the room
in first to reshape that ground.

The ground over the opening is cut out of the land: there the land is neither drawn nor solid, grass and plants
keep off it. Nothing lifts the wizard out of a room (the guard that puts a wizard who falls through the world
back on top leaves the inside of a room alone). Anything can be built inside a room with Conjure.

Rooms are saved (their entrance, direction, height, depth and size); their openings are cut again on load.

Not yet: rooms below the water line (the lake's surface is one sheet across the whole world and would show inside
the room); tunnels joining one room to another.

## Sculpted stone (Shape the Land, 1: the Sculpt mode)

- Aimed at level ground, **LMB** raises a block of stone, 1.5 x 1.5 m and 1.8 m tall, rough-hewn (15 magic).
- Aimed at a block, a ring shows the chisel on its surface:
  - **LMB** (held) carves stone away; **RMB** (held) adds stone;
  - **MMB** turns smoothing on (the ring turns pale blue): LMB then rounds and evens the stone; MMB again goes back
    to carving;
  - **the wheel** sizes the chisel, 10 to 80 cm.
- Carve a block away completely and it is gone.

The stone is a lattice of 33 x 33 x 33 samples over a 2.4 m cube (a sample every 7.5 cm), so a block can grow
beyond its first size in any direction except below the ground. Its surface is meshed with surface nets
(`Core/WWSculpt.h`): always closed, smooth-shaded, solid to walk on and to aim at. Each block is saved sample for
sample.

## Code

| Part | Where |
|---|---|
| Interior pieces, Wizard's Study | `Building/WWBuildCatalog.cpp` (`AddInteriorPieces`, the "Study" structure) |
| Room rules: depth, steps, opening's cells, overlaps | `Core/WWDelve.h`, tested by `Tests/Core/test_delve.cpp` |
| Holes in the land | `Core/WWHeightField.h` (`SetHole`), `AWWTerrain::SetHoles`, ground cover and plants |
| Rooms as built, saved, filled in | `World/WWUnderground.*` (`AWWUnderground`, `AWWChamberActor`) |
| Sculpting: the lattice, brushes, surface nets | `Core/WWSculpt.h`, tested by `Tests/Core/test_sculpt.cpp` |
| Sculpted blocks in the world | `World/WWSculpture.*` |
| The Delve and Sculpt modes | `UWWSpell_Terraform` in `Magic/WWSpells.*` |
| Playtests | `Game/WWPlaytestInteriors.cpp` (`interiors`), `Game/WWPlaytestUnderground.cpp` (`underground`, `undergroundload`), `Game/WWPlaytestSculpt.cpp` (`sculpt`, `sculptload`) |
