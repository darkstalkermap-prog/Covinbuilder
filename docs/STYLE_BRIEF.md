# Arcane Realms: style brief (clothing, towns, landscape)

Taken from the owner's moodboard (December 2026). This sets the direction for future art passes. Each section ends with what is in the game already and what is still to come.

## Overall feel
A lived-in, handmade fairy-tale world. Nothing is square: roofs sag, walls lean, doors are rounded, chimneys are crooked. It should feel warm and lantern-lit by night, and green, mossy and misty by day. Magic shows as soft blue-green light (glowing plants, runes, water), never as neon.

## Clothing
- **Silhouettes:** long and flowing. Robes and gowns reach the floor, sleeves are bell-shaped or trail, cloaks are hooded and fall past the knee. Travelling wear is layered: a tunic, a waistcoat or jerkin, a belt with pouches, boots, and a cloak over all of it.
- **Elven line:** fitted bodices, long trailing sleeves, a high or crossed collar, hems with a fine border. Forest greens, moss, sage, deep teal, with silver or pale gold trim.
- **Wizard line:** deep blues and night purples with star or moon figures, wide-brimmed or pointed hats that crumple and droop (never a stiff cone), and capelets.
- **Workday line:** undyed linen and wool (cream, oat, walnut brown, grey) with madder red, woad blue and onion yellow as accent colours. These are the colours the dye vats actually make.
- **Materials:** wool and felt that read as matte, linen with a visible weave, satin and silk only for the finest pieces. Borders and embroidery carry the detail, not plastic shine.
- **Gender-free:** every garment fits every body (morph targets follow the body sliders). Names describe the cut, not the wearer.

## Towns
- **Crooked alley:** two- and three-storey timber-frame shops that lean over a narrow cobbled lane. Jettied upper floors, small-paned bow windows, hanging painted signs on iron brackets, lanterns at every door, and stalls and goods spilling out (bolts of cloth, hats on pegs, baskets).
- **Cottages:** thatched or mossy shingle roofs coming low over round doors. Some are mushroom cottages with a spotted cap roof. Stone chimneys and climbing ivy.
- **Wizard tower:** tall, thin and slightly twisted, with a conical slate roof, many small windows and a light at the top. One per settlement, seen from far away.
- **Tree homes:** treehouses on platforms linked by rope bridges, and a witch's cottage grown into a hollow trunk with roots as walls.
- **Water villages:** houses stepped down beside a waterfall, with wheels, wooden walkways and mist.
- **Night:** warm amber windows and lanterns against a blue night, with fireflies.

## Landscape
- **Glowing forest:** dark trunks, a blue-green glow in the undergrowth (mushrooms, ferns, flowers) and light shafts through mist.
- **Karst pillars:** tall limestone spires with trees on top, mist pooling between them, and waterfalls falling from the heights.
- **Meadows and valleys:** soft rolling grass with wildflowers, winding paths and old stone walls.
- **Water:** clear streams, pools under falls, and mossy rocks.

## In the game now
- A clothier's shop (Tamsin Weft's) built from the game's own building pieces: a timber frame, a shingle roof, a hanging sign, a lantern by the door, a cloth line outside, dress forms, a bolt shelf, a loom, a spinning wheel, a sewing table and dye vats.
- A realistic human (MakeHuman CC0 base) with face, body, age, skin, eye, hair and beard choices. Eleven garments: robe, hooded travelling robe, dress, tunic, trousers, boots, belt, waistcoat, cloak, pointed hat and wide-brimmed hat. Each takes any cloth, colour, weave or motif, and fits the body sliders.
- **Village kit** (building pieces, all also placeable by hand): straight and leaning timber-frame walls with braces, small-paned and bow windows, doors and shop fronts, jettied upper floors, steep gables and roofs in slate or thatch, crooked chimneys, wall lanterns, cobbled lane slabs, market stalls, barrels and drying lines. New worlds grow a small village on open ground near the clothier: a **crooked lane** of ten leaning, jettied houses in plaster colours (cream, ochre, rose, sage, sky, chalk) with signs, lanterns and two stalls; a **crooked wizard tower** (five storeys, each turned and leaning a little further, conical roof, a glowing star on top); a **mushroom cottage** with a spotted cap; a **witch's hollow tree** with a leafy crown; and a **thatched cottage**. Older saves get the village too, clear of anything already built.
- **Elven gown** (pattern "Elven gown", taught at the clothier's): fitted bodice with a scooped neck, a seam under the bust, a skirt that falls straight from it to the floor, and sleeves that open below the elbow into long hanging points. Measurements: length, sleeve length, trailing sleeves, sleeve width, fullness. The cloth material has a new **seam channel**: trim runs along the gown's under-bust seam as well as its edges, and embroidery placed as a "band" goes on that seam.
- **Glowing undergrowth:** clusters of blue mushrooms and green glow-bulbs at the feet of trees, ferns and fallen wood, only where the forest is thick. Faint by day, lit at night, with a low blue mist gathering between the trees where they grow thickest.
- **Karst pillars:** a cluster of up to fourteen fluted limestone stacks standing in the wettest low ground or lake of each world, with pines and bushes on their flat tops. They are solid, kept in the save, and the lake mist already gathers round them.

## Weak points and next steps
Done since the last list: the mushroom cap and the tree crowns are smooth, shaded domes (`FWWPieceDef::Ellipsoid`, smooth
normals per part); a Treetop Hamlet (two hollow trees, ring decks, an 11.6 m sagging rope bridge) joins the village, and a
village saved before it gains the hamlet on load; the three tallest karst pillars carry waterfalls (strands, a veil, foam and
spray); the glowing groves have glowing moss, soft blue lights and fireflies at night, and thicker mist. Save and reload keep
the pillars, falls and village (checked by the capture run's last shot).
Done in the pass after that: the waterfalls flow (`M_WW_Falls`, made by `Content/Python/init_unreal.py`: two layers of
noise stretched down the fall and running at about 4 m a second, soft edges, a swirling foam ring); fireflies are bigger and
brighter and the forest mist is a thick, low, blue bank; crowns carry lighter tufts of leaves; the mushroom cap has a cream
underside with 72 gills; a Stilt Village (three plank huts on stilts, boardwalks, a pier lengthened to the shore) stands in
the karst lake, and a world saved before it gains it on load.
Then: the stilt village has three kinds of hut (square with a pyramid roof, a longhouse with a ridged roof and gable ends,
a roundhouse with a conical roof), rowboats tied along the pier, a net drying on a rack and washing on a line; the waterfalls
are heard (`Water.Falls.Loop`, the river recording) and send rings of ripples out from a soft boil of foam; the tree crowns
are covered in small leaf blades.
Still weak:
1. Leaves are flat blades on a smooth core: fine at a distance, simple close up.
The waterfalls now have their own sound (`Water.Falls.Loop`, built by `Tools/build_audio.py` from CC0 recordings already used:
flowing water, falling rain, the river's churn and a slowed, filtered rumble).
