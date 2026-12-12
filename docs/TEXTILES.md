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
- Sleeves: the generated outfit is ONE shell round body and arms (cross-sections: below the elbow the "sleeve" is the shell's side, painted as dark as the
  mantle), so the old rule (a point goes with the arm when it is nearer the arm than the trunk) moved only about 1000 points and the arm swung out bare
  in the walk. Now each point's arm share comes from its distance to the posed arm's line (`--sleeve-near 0.08`, `--sleeve-far 0.16`, faded over
  `--sleeve-fade` rings; `--old-sleeves` for the old rule), about 2800 points. The hand cut starts at the figure's wrist (`--cuff-keep`), not mid-forearm.
- **His own body** (third pass): `blender -b SourceAssets/Character/human_build.blend -P Tools/Character/build_ashroad_body.py -- --out SourceAssets/Character/Wizards/Ashroad`
  writes `ashroad_body.blend` (run fit_outfit.py, build_ashroad.py and face_dump.py on THIS file: they add `AshroadFace` = 1 to his sliders) and
  `SKM_Ashroad_Body.fbx` (no card brows). The lookdev swaps it in with `UWWDresserComponent::UseBody` (`-WWGameBody` for the game's body).
  It mends a bug of the GAME's body: the macro morphs Older, Feminine and Younger (less so LongLimbed, Heavy, Muscular) stretch hand edges up to 13-18 times
  at the knuckles, so every character using them has torn finger roots, at rest and in any pose. Here each such morph is replaced over each hand by one
  affine map fitted to the hand (largest stretch 13.5 -> 1.5 for Older), fading back to the morph up the forearm. Maps per bone left a step at every knuckle.
  The game's own body is NOT changed (that needs a yes: it changes every character).
  `AshroadFace` = finer MakeHuman targets (CC0, from MPFB's data folder; mapped exactly: target units x 0.1029, axes x, -z, y) measured against the portrait
  at the same eye spacing: brow ridge forward, hollow temples, eyes as open as the portrait's (0.15 of their spacing) under hooded lids, a shorter nose with
  a broad tip, the mouth higher with its corners down, deep laugh lines; it takes back NoseLong and EyesSmall.
- His face skin is painted from the portrait: `blender -b <ashroad_body.blend> -P Tools/Character/face_dump.py -- <face.npz>` (skin triangles, UVs, his shape,
  landmarks), then `python Tools/Character/face_paint.py <face.npz> <portrait> SourceAssets/Character/Textures/T_Skin_OldCaucasianMale.png <Textures/T_Ashroad_Skin_D.png>
  --normal-in SourceAssets/Character/Textures/T_Skin_N.png --normal-out <Textures/T_Ashroad_Skin_N.png>`: a thin-plate spline through eyes, brows, nose tip,
  nostril wings and mouth bends his front view onto the portrait; only the portrait's skin is taken (beard, hair, hat, eyes left out by colour, holes filled
  from round them), its broad light (the hat's shadow) divided out; the rest of the stock skin is re-toned to the face, so neck, ears and hands match.
  The relief map adds the portrait's wrinkles to the pore map (mostly the middle band; the fine band smeared onto a head read as cracked clay).
  Where the portrait shows no skin (its shaded side, a hair across it) the mirrored place on his other side is used; above the brows the
  hat-shadowed forehead is taken with looser colour rules; the painted part fades in over 18 texels; everything is made less saturated
  (`--sat 0.78`: through the subsurface the portrait's tone read orange). Used with SkinTint 1 (`-WWSkinGain=` scales it). Eyes: `python Tools/Character/eye_tint.py
  SourceAssets/Character/Textures/T_Eye_Grey.png <Textures/T_Ashroad_Eye_D.png>` (pale grey-blue, a dark ring, duller whites; the stock grey read teal).
- Eyebrows are strands in the beard's groom (`build_brows` in build_ashroad.py, `--brows` per side, `--brow-wiry`), rooted where the body's card brows lie,
  as two arches with a gap over the nose that end over the eyes' outer corners (`--brow-gap`, `--brow-span`, `--brow-arch`; `--old-brows`: one bar to the temples).
  The moustache's mouth is found from the profile (the deepest notch between the lips; `--old-mouth` for the old third-of-the-way guess, 6 mm too low on his face);
  its middle hairs hang straight down over the lip, the outer ones sweep to the corners (`--mous-corners`: all to the corners, which left a parting).
- Lookdev colours measured off the portrait: hair (0.15, 0.12, 0.10), beard (0.36, 0.29, 0.245) linear (`-WWGroomOld` for the old silver), lashes pale grey-brown.
- Fit clean-ups round the head and hands: the figure's long side hair under the brim is dark and was taken for mantle (two flaps beside his face): cut when
  upright beside the head with the hat above (`--keep-hair-flaps`); round each cut hand, cloth teeth and strips thinner than about four faces are dropped
  (`--hand-fringe`, `--fringe-open`); the hat's small holes are filled (`--keep-hat-holes`; his forehead showed through one as a peach spot), skin-coloured hat
  texels take the felt's colour, and the felt's painted light is drawn in further (`--hat-contrast 0.4`).
- Hands: fingers gently bent and together (`--curl-scale 0.8`, `--close-index 14`, `--close-ring 12`, `--close-pinky 22`), the thumb aimed to lie along the
  index finger beside its middle joint (`--thumb-aim`, `--thumb-reach`, `--thumb-side`; turned in about the palm it closed an "OK" ring with the index).
- Known: the hair still spreads over the mantle's shoulders; Manny's walk swings the arms wider than an old man would.

## The profession (no XP, no levels: you learn by knowing)
- **Knowledge:** 80 textile topics, with fibres, weaves, dyes, mordants and cuts among them. A topic is learned by study, lessons bought in the shop, or doing the work. A recipe that works is written into the grimoire.
- **Chain:** raw fibre → spin (spinning wheel) → dye with a mordant (dye vats) → weave (loom: plain weave, twill, satin and more) → cut and sew (sewing table: pattern, measurements or a simple mode, lining, trim, embroidery, your own 16×16 motif, an enchantment) → wear, sell or stock your boutique.
- **Shop:** Tamsin Weft's clothier, summoned near the start of a new world. Browse and try on (the item shows on you before you buy), buy, sell, buy lessons, and commission a piece to be collected later. NPC figures wear saved designs.
- **Boutique:** once the player knows Textile.Boutique, they can run their own counter, stock and lines.
- **Saving:** inventory, wardrobe, worn look, designs, the shop's stock and commissions are all in the save.
- **Controls:** I opens the wardrobe, P the mirror, and R uses a loom, wheel, vat, table or counter. Q and E turn the view around you; Backspace or R closes.
- **Code:** `Core/WWTextiles.h` (rules, unit-tested in `Tests/Core/test_textiles.cpp`), `Textiles/` (dresser, figures, wardrobe panels, shop world), `UI/WWHUD.cpp` (panels and swatches).
