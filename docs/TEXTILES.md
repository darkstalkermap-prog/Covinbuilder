# Textiles, tailoring and the human character

## The character
- **Base:** MakeHuman / MPFB (CC0), rebuilt onto the Unreal mannequin skeleton (`SK_Mannequin`) by `Tools/Character/build_human.py`, so the game's existing animation blueprint drives it.
  The FBX files are written in centimetres (`Tools/Character/fbx_cm.py`). In metres the skeleton arrived with a scale of 100 on its root bone; the animation reset that scale and the whole body shrank to a point, which made the wizard invisible.
- **Why not MetaHuman:** MetaHumans are built in the MetaHuman Creator / editor, and a face cannot be reshaped freely while the game runs. They are also heavy for many NPCs. A MakeHuman body with morph targets can be changed at runtime and is free to ship.
- **What can be changed at runtime:** body form, age, weight, muscle, limb length, chest, a set of face shapes (head, nose, chin, jaw, cheekbones, cheeks, eyes, brows, lips, mouth, ears, pointed ears), skin tone, eye colour, eight hairstyles, five beards, and hair and beard colour (the Looks panel, opened with P).
- **Garments** (`Tools/Character/build_garments.py`): eleven skinned meshes that follow the body's pose (leader pose) and carry the same body morphs, plus their own cut morphs (length, fullness, sleeves, hood up or down, brim, crumple). The cloth material takes the fabric's colours, weave, motif and sheen at runtime.
- **Limits, stated plainly:** there is no real cloth simulation. Robes and cloaks bend with the bones and do not swing. Chaos Cloth could be added per garment later, but it costs frame time on every NPC. Garments are sized to the body by morphs, not refitted.

## Named wizards (test scene only; awaiting approval before they enter the game)
- **Ashroad**, the first of ten designs (references in `G:/GameDev/assets/inbox/wizards`). Body, skeleton, skin, eyes, boots, belt, under-robe (Dress)
  and robe (CeremonialRobe) are the game's own, set by `UWWDresserComponent` with his body sliders. Made for him, each a separate swappable
  skinned mesh on the same skeleton: hair, beard (braid, wooden bead, tassel), crooked felt hat, sleeveless over-gown (`Cloak` slot), cowl, belt gear.
- Pieces: `blender -b SourceAssets/Character/human_build.blend -P Tools/Character/build_ashroad.py -- --out <SourceAssets/Character/Wizards/Ashroad> [--only Hair,Beard,...]`
  (about 30 s). Shared pictures (hair cards, braid, torn edge, patches): `python Tools/Character/wizard_textures.py SourceAssets/Character/Wizards/Textures`
  (each picture has its own random stream: changing the hair cards must not move the patches). Import: `UnrealEditor-Cmd <uproject> -run=pythonscript -script=ww_wizards.py`
  (materials `M_WW_HairCard` and `M_WW_ClothWorn`, his material instances, meshes under `/Game/ArcaneRealms/Characters/Wizards`).
- The cloth is cut for the IDLE pose: the body (and the robe beneath) are posed with the arms hanging before anything is pushed off them. Pushed off the
  bind pose, where the arms stand out about 35 degrees, the cowl became a box down to the elbows. The over-gown fits the trunk only; the arms hang outside it, as on the sheet.
- Below the knee and behind the legs the over-gown carries a share of each calf, so the trailing leg lifts it in the walk instead of passing through.
- Test scene: `UnrealEditor <uproject> "/Engine/Maps/Entry?game=/Script/ArcaneRealms.WWLookdevGameMode" -game -windowed -ResX=1600 -ResY=900 -WWLookdev=<out dir> -WWLookdevSet=stills|motion|outdoor|face|all`
  (studio stills, idle / walk clips, the gameplay camera outdoors; `Tools/Character/lookdev_crop.py` crops the stills and makes the clips).
- **His outfit from the sheet** (second pass, replaces the game's patterns for him; `-WWOldOutfit` brings them back): Hunyuan3D-2mv made one
  outfit from the four panels of `ashroad_turnaround.png` (MACHINE-GENERATED, painted from the user's sheet; licence notes in `G:/GameDev/CLAUDE.md`),
  in `G:/GameDev/assets/generated/characters/ashroad_outfit_v01` with `albedo_from_reference.png` (the sheet's paint laid back onto it).
  `blender -b SourceAssets/Character/human_build.blend -P Tools/Character/fit_outfit.py -- --outfit <glb> --albedo <albedo png> --out <dir> --pose-out <dir> --albedo-out <dir>/T_Ashroad_Outfit_D.png`
  (about 5 minutes) cuts it into SKM_Ashroad_OHat (rigid on the head), SKM_Ashroad_Robes, SKM_Ashroad_OBoots and writes his standing pose
  `A_WW_AshroadPose.fbx`; copy them to `SourceAssets/Character/Wizards/Ashroad` (pose to `SourceAssets/Character/Poses`), the picture to its `Textures`,
  then `python Tools/Character/detail_normal.py <D.png> <N.png>`. Every choice is logged with `FIT` and counted in `ashroad_outfit_fit.json`.
- His sliders move the SKIN, not the joints: the hand skin sat 4-8 cm off the hand bones and the fingers tore in the pose. The pose moves the joints to
  where his skin is (`--young-joints` turns that off; `--curl-scale` 0.5 = finger curl). Manny's idle and walk are NOT compensated.
- The hat: its bottom edge and the mantle's top edge behind the neck were long slivers (dark spikes under the brim): slivers are clipped and the edge evened
  (`hat_rim_slivers_clipped`). `--albedo-out` writes a copy of the picture with the hat's paint levelled round it (the sheet's back panel is darker), its
  light-and-dark drawn towards the middle (`--hat-contrast 0.6`; the photo light painted in read as crumpled foil) and the brim's underside raised to 0.8 of the
  felt (`--hat-inside-level`; it was 1 % albedo, black in any light).
- Hair and beard are strand grooms (`Tools/Character/groom_export.py <Ashroad>/ashroad_strands.npz <Ashroad>` after `build_ashroad.py --only Hair,Beard --sheet-outfit`,
  which reads the outfit's hat and robes from its out folder). Beard: a thick moustache (`--moustache`), the chin covered from just under the lower lip
  (`--beard-chin`, `--lip-low`), the edge on the cheeks thinned (`--beard-feather`), every strand 8 mm off the skin (`--beard-lift`: at 3 mm the chin
  strands vanished into his chin in Unreal). Hair: wavy (`--hair-straight` for the old), one mass down his back (`--hair-gather`).
- Lookdev light: the key turns with the camera (`-WWLookdevTune=keyfixed=1` for the old fixed key), and a weak shadowless floor bounce lights undersides
  (`bounce=10`). Before, back views got only the fill and the hat read black from behind.
- Known: the robe's sleeves are fused to his flanks by the generator (the figure's arms hung against its sides), so a swinging arm stretches a web of cloth in the
  walk; the real fix is an outfit generated from the sheet with the arms held off the body. The hair still spreads over the mantle's shoulders.

## The profession (no XP, no levels: you learn by knowing)
- **Knowledge:** 80 textile topics, with fibres, weaves, dyes, mordants and cuts among them. A topic is learned by study, lessons bought in the shop, or doing the work. A recipe that works is written into the grimoire.
- **Chain:** raw fibre → spin (spinning wheel) → dye with a mordant (dye vats) → weave (loom: plain weave, twill, satin and more) → cut and sew (sewing table: pattern, measurements or a simple mode, lining, trim, embroidery, your own 16×16 motif, an enchantment) → wear, sell or stock your boutique.
- **Shop:** Tamsin Weft's clothier, summoned near the start of a new world. Browse and try on (the item shows on you before you buy), buy, sell, buy lessons, and commission a piece to be collected later. NPC figures wear saved designs.
- **Boutique:** once the player knows Textile.Boutique, they can run their own counter, stock and lines.
- **Saving:** inventory, wardrobe, worn look, designs, the shop's stock and commissions are all in the save.
- **Controls:** I opens the wardrobe, P the mirror, and R uses a loom, wheel, vat, table or counter. Q and E turn the view around you; Backspace or R closes.
- **Code:** `Core/WWTextiles.h` (rules, unit-tested in `Tests/Core/test_textiles.cpp`), `Textiles/` (dresser, figures, wardrobe panels, shop world), `UI/WWHUD.cpp` (panels and swatches).
