# Textiles, tailoring and the human character

## The character
- **Base:** MakeHuman / MPFB (CC0), rebuilt onto the Unreal mannequin skeleton (`SK_Mannequin`) by `Tools/Character/build_human.py`, so the game's existing animation blueprint drives it.
  The FBX files are written in centimetres (`Tools/Character/fbx_cm.py`). In metres the skeleton arrived with a scale of 100 on its root bone; the animation reset that scale and the whole body shrank to a point, which made the wizard invisible.
- **Why not MetaHuman:** MetaHumans are built in the MetaHuman Creator / editor, and a face cannot be reshaped freely while the game runs. They are also heavy for many NPCs. A MakeHuman body with morph targets can be changed at runtime and is free to ship.
- **What can be changed at runtime:** body form, age, weight, muscle, limb length, chest, a set of face shapes (head, nose, chin, jaw, cheekbones, cheeks, eyes, brows, lips, mouth, ears, pointed ears), skin tone, eye colour, eight hairstyles, five beards, and hair and beard colour (the Looks panel, opened with P).
- **Garments** (`Tools/Character/build_garments.py`): eleven skinned meshes that follow the body's pose (leader pose) and carry the same body morphs, plus their own cut morphs (length, fullness, sleeves, hood up or down, brim, crumple). The cloth material takes the fabric's colours, weave, motif and sheen at runtime.
- **Limits, stated plainly:** there is no real cloth simulation. Robes and cloaks bend with the bones and do not swing. Chaos Cloth could be added per garment later, but it costs frame time on every NPC. Garments are sized to the body by morphs, not refitted.

## The profession (no XP, no levels: you learn by knowing)
- **Knowledge:** 80 textile topics, with fibres, weaves, dyes, mordants and cuts among them. A topic is learned by study, lessons bought in the shop, or doing the work. A recipe that works is written into the grimoire.
- **Chain:** raw fibre → spin (spinning wheel) → dye with a mordant (dye vats) → weave (loom: plain weave, twill, satin and more) → cut and sew (sewing table: pattern, measurements or a simple mode, lining, trim, embroidery, your own 16×16 motif, an enchantment) → wear, sell or stock your boutique.
- **Shop:** Tamsin Weft's clothier, summoned near the start of a new world. Browse and try on (the item shows on you before you buy), buy, sell, buy lessons, and commission a piece to be collected later. NPC figures wear saved designs.
- **Boutique:** once the player knows Textile.Boutique, they can run their own counter, stock and lines.
- **Saving:** inventory, wardrobe, worn look, designs, the shop's stock and commissions are all in the save.
- **Controls:** I opens the wardrobe, P the mirror, and R uses a loom, wheel, vat, table or counter. Q and E turn the view around you; Backspace or R closes.
- **Code:** `Core/WWTextiles.h` (rules, unit-tested in `Tests/Core/test_textiles.cpp`), `Textiles/` (dresser, figures, wardrobe panels, shop world), `UI/WWHUD.cpp` (panels and swatches).
