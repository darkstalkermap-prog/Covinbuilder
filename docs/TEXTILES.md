# Textiles, tailoring and the human character

## The character
- **Base:** MakeHuman / MPFB (CC0), rebuilt onto the Unreal mannequin skeleton (`SK_Mannequin`) by `Tools/Character/build_human.py`, so the game's existing animation blueprint drives it.
  The FBX files are written in centimetres (`Tools/Character/fbx_cm.py`). In metres the skeleton arrived with a scale of 100 on its root bone; the animation reset that scale and the whole body shrank to a point, which made the wizard invisible.
- **Why not MetaHuman:** MetaHumans are built in the MetaHuman Creator / editor, and a face cannot be reshaped freely while the game runs. They are also heavy for many NPCs. A MakeHuman body with morph targets can be changed at runtime and is free to ship.
- **What can be changed at runtime:** body form, age, weight, muscle, limb length, chest, a set of face shapes (head, nose, chin, jaw, cheekbones, cheeks, eyes, brows, lips, mouth, ears, pointed ears), skin tone, eye colour, eight hairstyles, five beards, and hair and beard colour (the Looks panel, opened with P).
- **Garments** (`Tools/Character/build_garments.py`): eleven skinned meshes that follow the body's pose (leader pose) and carry the same body morphs, plus their own cut morphs (length, fullness, sleeves, hood up or down, brim, crumple). The cloth material takes the fabric's colours, weave, motif and sheen at runtime.
- **Limits, stated plainly:** there is no real cloth simulation. Robes and cloaks bend with the bones and do not swing. Chaos Cloth could be added per garment later, but it costs frame time on every NPC. Garments are sized to the body by morphs, not refitted.

## Named wizards
- **In the game (2026-12-14):** Ashroad is a third choice on the title's New world page ("A man", "A woman", "Ashroad"; shown only when his files
  are installed: `UWWDresserComponent::HasNamedFiles`). `UWWWardrobeComponent::NewWardrobe(EWWWho::Ashroad)` gives him his look (`UWWDresserComponent::NamedLook`:
  the values the test scene settled on) and wardrobe: his mantle and robes, crooked hat and boots (patterns `AshroadRobes`, `AshroadHat`, `AshroadBoots`,
  `FPatternDef::Wearer` = "Ashroad": own pieces, worn like any clothes, but never sewn, sold or offered in the shop) over dark wool trousers, a spare linen
  tunic and belt. `UWWDresserComponent::WearNamed` puts on his own body, skin, eyes, `AshroadFace` morph, strand hair (bound to his skin), beard,
  moustache, brows and braid; the game's other hair, beard and skin choices in the mirror (P) take the place of his and "his own" brings them back
  (his brows stay under any beard: they are their own groom, `GR_Ashroad_Brows`, split from the beard's cards by `groom_export.py`, roots above
  `--brows-above` 1.60 m; `--brows-in-beard` for the old single groom; the split keeps every hair as it was). First person hides all of him.
  His robes, hat and boots teach the travelling robe, pointed hat and boots at the sewing table (the same knowledge). Where his files are missing (a
  checkout without Git LFS holds pointers of a hundred-odd bytes: `HasNamedFiles` says no and the New world page does not offer him), a save made
  as him still loads: the shared body with long hair and a full beard in his colours, and his clothes' everyday patterns in their cloth, stand in;
  the save keeps him, and he comes back once his files are there. The save keeps who he is (`UWWSaveGame::Wizard`; old saves load as before). `-WWWizard=Ashroad` starts the game as him.
  The test scene (below) dresses him through the same `WearNamed`, so its pictures are what the game shows.
  Playtests: `ashroad` (New world as him, weave, walk, wardrobe swap, mirror, first person, save) and `ashroadload` (he comes back); `menus` clicks him too.
- **His files in the repository:** his imported `.uasset` files (`Content/ArcaneRealms/Characters/Wizards/Ashroad`, `Wizards/Poses`, `Wizards/Textures`,
  `Materials/Character/MI_Ashroad_*` and the four shared materials `M_WW_HairCard`, `M_WW_ClothWorn`, `M_WW_Painted`, `M_WW_HairStrands`) are committed
  through **Git LFS** (`.gitattributes`), the one exception to "imported Content is never committed", at the owner's word. A fresh clone still needs the
  game's other imported files before he shows: the Third Person pack's `SK_Mannequin` and animations, the human import (`SKM_Human_Body`, `MI_WW_Skin`,
  `MI_WW_Eye`, `MI_WW_Lashes`) and the garment import (`SKM_Garment_Trousers`, `Garments/Textures/T_Weave_*`). Without the shared human the Ashroad
  button is not offered; without the weave textures his cloth is plain.
  Machine-generated: his mantle, robes, hat and boots (see "His outfit from the sheet" below; the Credits screen says so).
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
- Test scene: `UnrealEditor <uproject> "/Engine/Maps/Entry?game=/Script/ArcaneRealms.WWLookdevGameMode" -game -windowed -ResX=1600 -ResY=900 -WWLookdev=<out dir> -WWLookdevSet=stills|motion|outdoor|face|mouth|all`
  (studio stills, idle / walk clips, the gameplay camera outdoors, nose-to-chin close-ups; `Tools/Character/lookdev_crop.py` crops the stills and makes the clips).
  `-WWHideBeard` hides beard, moustache, brows and braid (to see lips and chin), `-WWHideHair` his head hair (the face's profile);
  `-WWMoustacheTone=r,g,b[,rootdark]` and `-WWMoustacheMix=darker,lighter` try another moustache colour, `-WWOnlyMoustache` shows the moustache alone,
  `-WWBeardMix=darker,lighter` tries another mix of darker and lighter beard hairs (the material's 0.84..1.18 is used; 0.70 made the beard no less
  even and faded his brows, then strands of the beard's groom; they are their own groom now and the switch leaves them alone), `-WWMoustacheScatter=s` how much light passes through the moustache's hairs (0.85;
  the material's 0.65 left the hairs under the nose dark).
- **His outfit from the sheet** (second pass, replaces the game's patterns for him; `-WWOldOutfit` brings them back): Hunyuan3D-2mv made one
  outfit from the four panels of `ashroad_turnaround.png` (MACHINE-GENERATED, painted from the user's sheet; Tencent Hunyuan 3D 2.0 Community License: outputs shown in public must be
  marked as machine-generated, may not be used or distributed in the EU, the UK or South Korea, and may not train other AI models;
  the imported pieces are in this repository through Git LFS, and the Credits screen (`UI/WWMenuWidget.cpp`) names them as machine-generated.
  A package cooked on a PC that has imported him DOES carry his pieces: `/Game/ArcaneRealms` is always cooked, and the shared character
  materials (`M_WW_Painted`, `M_WW_ClothWorn`, `M_WW_HairCard`, `MI_Ashroad_*`) reference his textures, so a never-cook rule on
  `Characters/Wizards` alone fails the cook),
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
  His lower lashes are left out of the FBX (an old man's are sparse; the human's lower row read as a comb of spikes under each eye; `--keep-lower-lashes`), as the card brows are.
- His face skin is painted from the portrait: `blender -b <ashroad_body.blend> -P Tools/Character/face_dump.py -- <face.npz>` (skin triangles, UVs, his shape,
  landmarks), then `python Tools/Character/face_paint.py <face.npz> <portrait> SourceAssets/Character/Textures/T_Skin_OldCaucasianMale.png <Textures/T_Ashroad_Skin_D.png>
  --normal-in SourceAssets/Character/Textures/T_Skin_N.png --normal-out <Textures/T_Ashroad_Skin_N.png>`: a thin-plate spline through eyes, brows, nose tip,
  nostril wings and mouth bends his front view onto the portrait; only the portrait's skin is taken (beard, hair, hat, eyes left out by colour, holes filled
  from round them), its broad light (the hat's shadow) divided out; the rest of the stock skin is re-toned to the face, so neck, ears and hands match.
  The relief map adds the portrait's wrinkles to the pore map (mostly the middle band; the fine band smeared onto a head read as cracked clay).
  Where the portrait shows no skin (its shaded side, a hair across it) the mirrored place on his other side is used; above the brows the
  hat-shadowed forehead is taken with looser colour rules; the painted part fades in over 18 texels; everything is made less saturated
  (`--sat 0.78`: through the subsurface the portrait's tone read orange). Round the mouth: the skin under the lower lip is muted (`--chin-mute z0,z1,halfx,sat,dark`,
  default 1.514,1.552,0.036,0.55,0.66, and the lower lip's underside up to its red edge: painted with the lips' warmth it read as an orange-pink window in
  the beard once the moustache stopped covering it; at dark 0.84 and 0.74 a pale bleached smear), the lips' parting (`--slit-mute mouth_z,halfx,band,sat,dark`,
  default 1.5592,0.027,0.0035,0.45,0.55, faces not turned forward; darker, or with the lower lip's top, it was a grey smear along the lower lip) and the
  inside of the mouth (`--mouth-dark z0,z1,halfx,dark`, default 1.535,1.568,0.034,0.10: texels more than 8 mm behind the face's front at the same height
  and side. Its back wall, 11 cm behind the lips, glowed through the skin's subsurface term as a flat salmon-red sliver in the parting, a hard red line
  through the moustache that no paint on the lips changed; 2 cm up and 6.5 cm out it also darkened the nostrils' insides and the cheek behind the
  nose's wing). "0" turns any of them off. Used with SkinTint 0.8 (at 1 his face was as bright as his beard; `-WWSkinGain=` sets it). Eyes: `python Tools/Character/eye_tint.py
  SourceAssets/Character/Textures/T_Eye_Grey.png <Textures/T_Ashroad_Eye_D.png>` (pale grey-blue, a dark ring, duller whites; the stock grey read teal; the white darkens away from the iris (now `--corner 0.5` from
  `--corner-from 1.35,2.2` iris radii, see the fourth pass; 0.28 from 1.6,3.0 before): the eye's corners fall outside the picture's painted ball, on its flat fill, a grey wedge once the lower lashes were gone).
- Eyebrows are grown with the beard's cards (`build_brows` in build_ashroad.py, `--brows` per side, `--brow-wiry`) and written as their own groom,
  `GR_Ashroad_Brows`, by groom_export.py (`--brows-in-beard`: in the beard's groom, as before); rooted where the body's card brows lie,
  as two arches with a gap over the nose that end over the eyes' outer corners (`--brow-gap`, `--brow-span`, `--brow-arch`; `--old-brows`: one bar to the temples).
  The moustache's mouth is found from the profile (the deepest notch between the lips; `--old-mouth` for the old third-of-the-way guess, 6 mm too low on his face).
- The moustache (2026-12-13, at the user's word: "above his mouth ... thinner, look at the reference") is its own groom, `GR_Ashroad_Moustache`
  (`build_moustache` in build_ashroad.py; `--old-moustache` for the old one, a curtain from his mouth to under his chin). It grows on the upper lip only:
  from just under the nose, up to the nostrils as in the portrait (`--mous-side-drop` 1.2 mm, `--mous-side-ramp`; 3.2 mm left a bare strip under the nose),
  its top falling along the cheek folds beyond the nose's wings (`--mous-arch`, 3 mm per cm; level, it was a trimmed hedge), down to the lip's red edge,
  which stays bare. Its hairs fan out from a parting under the nose and sweep down and out (`--mous-sweep` 4.5 mm, less right by the parting,
  which otherwise opened as a pink V; straight down, the top hairs stood in a row like a fence), combed together (`--mous-jitter` 1 mm of
  random sideways lean per card; at 1.8 mm the locks crossed every way, a fuzzy bar) and waving (`--mous-wave` 1.4; 1.0 read as straight needles). 330 cards (`--mous-count`; 290 showed skin between locks). The middle hairs end unevenly on the mouth's line, the outer ones droop down beside the corners, 0.7 to
  2.3 cm below them, into the beard (swept out sideways they ended level, a trimmed bar). Plus 300 roots along its top edge (`--mous-top-count`)
  in the top 2.5 mm (`--mous-top-band`; 100 and 160 in 4 mm left the edge under the nose a sparse fringe of dark single hairs in the nose's shade, the
  portrait's is dense right up to the nostrils with dark roots; `--moustache-seed`). The hairs by the corners hang over them (`--mous-out` 1.08,0.18:
  at 1.14,0.30 they swept round the corners and the whole lower lip showed in a clean oval of hair), and each hair's tips come down onto the lip
  (`--mous-tip-lie` 0.6 of the stand-off taken off over the last 30 %: standing off to the tips, the shaded upper lip showed as a black slot). Each card's points are laid on the skin by rays from the front (bridging the mouth's notch), its root 0.4 mm off
  the skin and rising over the first half to 1.6 to 3.8 mm off the lip (`--mous-root-off`; `--mous-old-depth` for the old 1.2 mm root and up to 6.5 mm: rooted off
  the skin, the starts of its hairs floated under the nose as dark cut bristles, and in profile it stood out nearly to the nose's tip), the clearance kept off the skin growing
  likewise; the old note: 2 to 6.5 mm off the
  lip, the bed smoothed along the hair; points are pushed off the skin straight forward only and never rise again (pushed to the nearest skin, tips over
  the lips' slit hooked up or sideways: 59 hairs turned more than 70 degrees in 1.5 mm, now 1; `--mous-old-push`). Each card bows and waves its own way;
  narrow at the root only where it runs sideways. In groom_export its hairs gather into locks from a fifth of the way down (`--mous-clump` 1.3), full frizz,
  few strays (`--mous-frizz`, `--mous-stray`), and each starts up to 1.2 mm down its card (`--mous-root-trim`; all of a card's hairs began on one level line,
  a fence of roots along its top edge; 4 mm and 2.5 mm left a bare strip under the nose), and every hair hangs from its root, never rising
  (spread across a sideways card's width and frizzed, about one in 300 rose 1 to 2 mm toward the nostrils, bristles standing up; `--mous-rise` for the old).
  Colour (0.195, 0.156, 0.138; 0.27, 0.215, 0.19 and 0.25, 0.20, 0.177 were as light as the filled-in beard, the portrait's is 0.79 of it) with a
  little light of its own (the strand material's `Ambient`, emissive = colour x 0.35, `-WWMoustacheAmbient=`): strand hair gets no light bounced off
  the skin, so in the nose's shade under one nostril the moustache went a lopsided charcoal-blue smudge (0.67 of the other side's brightness; 0.76
  with it). It glows a little in the dark: set it per scene when he goes into the game (the lookdev sets tone and Ambient, nothing else does yet).
  Each hair starts thin out of the skin (`--mous-root-taper` 0.25: full width from the first point made a row of blunt upright bristle tips under
  the nose) and 14 % of the middle hairs hang on 2.5-5.5 mm over the lip line (`--mous-wisps`; ending all on it the lower edge was a trimmed felt
  roll with a dark line under its whole width). No root darkening (its roots lie in the nose's shadow), each hair 0.55..1.40: the
  portrait's moustache is a fifth darker than its beard with light and dark hairs mixed ((0.34, 0.28, 0.25) rendered as bright as the beard, a cream band).
- Beard roots inside his mouth: the skin's mouth is open a crack and its inside (lip lining, gums, the mouth's floor, 5 to 8 cm behind the lips) passed
  the beard's region; strands rooted there grew up behind the lips and out over the lower lip, or beside the nose as upright tufts. Most of the
  `--beard-chin` roots had landed there. Any root more than 2 mm behind the front skin (2 cm in the lowest centimetre, by the chin's underside) is now
  moved onto the chin straight in front of it, scattered over the 2.6 cm under the lower lip by their own random stream (`--chin-seed`; mapped by height
  they made one straight row of roots, a picket fence) (513 of them; `--skip-mouth-roots` drops them instead, which thinned the beard until the robe's
  collar showed through under his chin; `--keep-mouth-roots` for the old). Chin strands near the mouth may not rise above the point before them, and their
  first points are smoothed (the push threw a second point a centimetre sideways off the mouth's corner and the strand turned square down; `--beard-kinks`).
- The old moustache's 222 strands, which hung in front of the mouth into the beard's front lanes, are not dropped but rooted on the chin under the lower lip
  (same random numbers and lanes; `--drop-old-moustache` drops them) and stand out 2.2 to 3.4 cm in front of the chin before they hang (`--chin-front` 2.2 cm; at 1.6 the profile under the lip was thinner than before;
  `--chin-walk` lays them down the chin instead): left out, or down the chin's skin, the beard was a see-through veil in profile in front of the chin.
  Beard hairs rooted under the lower lip also start up to 6 mm down their cards (`--lip-root-trim`, `--lip-zone`: a comb of roots with a level top).
- The beard and the generated robe's collar: the collar stands 3 cm in front of his chin at the chin's foot (z 1.51), and the hanging beard went in through
  its top edge, which showed through the beard as a dark level line from cheek to cheek (gone with `-WWOldOutfit`). Each beard strand in front of the neck (`--collar-x` 4.5 to 7.5 cm, fading:
  pushed out at the jaw's sides too, the side strands stood out of the head hair as a bright straight clump in profile) is now pushed out in
  front of the collar, level from the neck's axis, by as much as each point needs (`--collar-clear` 5 mm), spread smoothly along the strand (0.7 a point down,
  0.45 up and not more than 2.5 cm above the first contact, peak rounded), after the corner smoothing, so the beard drapes over it (`--beard-through-collar` for
  none, `--collar-snap` for the first way, each point to the cloth's nearest face: it threw points sideways at the rim, a zig-zag band across the beard and a
  straight stray clump behind the jaw). Only the collar counts (cloth below the chin and in front of the neck's middle), and only points below its top edge:
  with the whole cowl, points by the lips found the hood beside the cheek and folded back 5 cm. Below the chin
  the beard's front lanes hang and do not tuck back under its widest ring (`--beard-tuck-max` 0.12 per unit of drop; `--beard-tuck` for the old).
  groom_export counts a beard card's hairs by its width averaged along its length (by point, the cards whose root turn was cut into 2 mm steps lost 8 %;
  `--beard-point-mean`). `--dump-cowl <npz>` writes the cloth the hair collides with, for checks.
- Lookdev colours measured off the portrait: hair (0.175, 0.155, 0.138) dark at the root (`RootDark` 0.75) and lighter along its lengths (`TipLight` 1.1; 1.3 was cream from behind),
  so it is the portrait's brown-grey beside his face and the sheet's silver-grey behind; beard (0.42, 0.355, 0.325) linear (`-WWGroomOld` for the old silver),
  lashes light grey (0.62, 0.57, 0.52: darker, the lower ones were a row of black spikes in the brow's shade; the lower row is now left out of the body). `M_WW_HairStrands` varies each hair 0.84..1.18 (a wider spread read as salt-and-pepper frizz).
- The back (fourth pass): the generated hat's back brim hung down like a wall; `fit_outfit.py` turns it up and draws it out per 10-degree slice behind
  (`--back-brim-from 85`, `--back-brim-droop 30`, `--back-brim-len 0.12`, `--back-brim-hinge`; `--keep-back-wall` for the old). Cloth behind his head
  between collar and brim (strips of the figure's hair, faces sharing points with the hat that the unfold drew into spikes, the collar's two corner flaps
  above `--collar-cap 0.02` below the chin) is cut (`--keep-head-strips`),
  and the figure's pale curls painted on the hood's back take the hood's colour (`--keep-hood-hair`); where they hung, down to about his hair's
  point (`--hood-curl-reach 0.24` below the chin, `--hood-curl-halfw 0.17`), thin painted strands too (`--hood-curl-open 1`; opened by 3 texels
  they were all left, pale curls round his hair's point; `--hood-curls-thick`), each texel filled from the darker mantle round it (a box blur,
  twice, `--hood-fill-r 9`; one flat colour, `--hood-pale-flat`, made square blotches on the speckled cloth). The hair behind ends in a V between the shoulder
  blades (`build_ashroad.py --hair-v-low 0.29 --hair-v-rise 0.09`; `--hair-old-back` for the old curtain), standing off the skull under the brim
  (`--hair-squeeze 0.68,0.86,1.0,0.7`, `--hair-puff 0.035`: about 29 cm wide there, as the sheet), in crisp S-waved locks: wavelength and depth
  per lock (`--hair-lam 0.062`, ends curling a little more `--hair-end-curl 0.3`, `--hair-amp 0.0042`, `--hair-wave-depth 0.15`, sampled at `--hair-wave-step 0.0045`; `--hair-old-waves`). The locks
  down his back hang nearly straight, the V made by their lengths (`--hair-v-narrow 0.7,0.9`: drawn in to 0.35 of the root's x they crossed into a
  tangle), in step with the locks rooted in the same 3 cm cell and out of step with the next (`--hair-back-phase-cell 0.03`; `--hair-back-own-phase`:
  each its own, the overlapping waves crossed into a net from behind; `--hair-back-coherent`: all in step, a corrugated sheet), their paths evened below the brim (`--hair-back-relax 40`;
  `--hair-back-crumple`) and laid off skin and cloth as a whole: moved straight out from the head's axis (mostly backwards behind his neck,
  `--hair-drape-side 0.3`) by a running maximum of what each point needs,
  evened over `--hair-drape-sig 0.025` m (`--hair-back-snap`: point by point with the median push `--hair-push-run 9`, which bunched the locks at the
  collar's edge; `--hair-back-jumps`: no median, single points thrown 4-10 cm). Their waves turn about a level direction round the head
  (`--hair-old-side`: tan x out, which flipped where a lock ran out over the collar and tied a loop in 328 of 440 back locks). While they grow
  below the eyes they are pushed off skin and cloth the same way, not onto the nearest point (`--hair-back-snap` for that: the locks slid along the
  collar's edge into one knot behind his neck and ran level across his back), turn at most about 30 degrees off the fall (`--hair-steer-cap 1.2`;
  `--hair-steer-free`), and most of those rooted behind his ears fall in front of his shoulders with the front locks (`--hair-side-front 125,0.7`:
  up to that angle from the front, that share; down his back they hung over his shoulders outside the collar). A lock that drifts out sideways ends
  on the V by where it IS, not only by its root (`--hair-v-by-root` for the old: locks from the temples, swept back round the head and pushed out over
  the collar's rim, hung over his shoulders, where the sheet's side views show hair only under the brim and inside the cowl). Seen from the side
  the back hair stood out behind his neck like a ponytail: the clearances, the drape's running maximum and the waves added up to 6-7 cm off the
  mantle, and past the collar's rim the locks reached 8 cm beyond its edge and the brim's. Now, last of all, between the brim and the rim no lock
  stands further back than the rim's outer edge at its x (`--hair-rim-cap-up 0.12` above the rim; `--hair-no-rim-cap`), and below the rim each
  point is moved level towards the head's axis until it is `--hair-lay 0.008` + `--hair-lay-layer 0.014` x its layer off the cloth (two passes
  `--hair-lay-passes`, evened over `--hair-lay-sig 0.012` m, full `--hair-lay-ramp 0.025` below the rim, from `--hair-lay-up 0.035` above it;
  `--hair-float` for none): 1.7 cm off the mantle (median) instead of 6.6. Moved along the cloth's normals instead, the locks slid into the
  centre-back groove and knotted at the V's point; pushed off the cloth again afterwards, points under the rim's slight overhang were thrown up
  over it (small up-going kinks in 14 of 361 locks): points the lay takes through the cloth come back out level (`--hair-lay-out-sig`).
  The build prints how many laid points end behind the cloth's nearest face (about 5 %, beside its ragged edges). `--hair-settle <reach>`
  (an earlier try, limited by a running minimum at the rim) did little.
  `HAIR_LOCKS_DEBUG=<file.npy>` writes (card, azimuth, falls in front, root) per lock and the outfit's collision meshes beside it. And
  `groom_export.py` draws the head hair's locks into ropes (`--hair-frizz 0.45`, `--hair-gather-from 0.04`, `--hair-gather-len 0.18`, `--hair-clump 0.68`;
  down his back only `--hair-back-keep 0.35` of the locks, each fuller and round in section, `--hair-back-density 1.25`, `--hair-back-clump 0.80`,
  hairs `--hair-back-radius 0.00006` m, calmer `--hair-back-frizz 0.2`, `--hair-back-stray 0.01`; `--hair-old`). `face_paint.py` paints the scalp under the
  hair its root colour down to a long-haired man's hairline (`--scalp-line`, `--scalp-tint`, `--no-scalp-tint`) and shades the skin the hair lies over
  (`--hair-ao <ashroad_strands.npz>`, `--hair-ao-r 0.035`, `--hair-ao-dark 0.8`, and the neck and shoulder tops between hair and collar `--hair-ao-back 0.75`);
  the face's relief and paint keep their contrast along wrinkle lines only, so the cheeks no longer read as cracked clay (`--relief-coherence 0.85`,
  `--relief-fine 0.25`, `--relief-rise 0.5`, `--albedo-net 0.5`; `--relief-coherence 0 --relief-rise 1 --albedo-net 0` for the old).
- Beside the hands: the generator fused the figure's hands to the skirt. What of that lies clear of his own hand (`--hole-hand-clear 0.01`, `--hole-reach 0.10`)
  is the figure's hand mesh, a closed surface: put back as a patch it crumpled (back and palm layers pressed together, half its faces facing his leg) and
  showed in Unreal as black shards beside both hands, whatever it was laid on. It is now cut, and a LINING fills the gap: his own hip and thigh skin within
  `--lining-reach 0.10` of it or `--lining-hand-reach 0.13` of his hand, standing where the skirt would (the robe's own stand-off along his skin's normal,
  `--lining-under 0.012` below it, carried over the gap, evened `--lining-even 12` rounds, at most `--lining-off 0.09`), with his body's own weights and
  morphs (so it moves with him exactly) and a swatch of the sheet's robe cloth of the colour round the gap (`--swatch-flat 0.6`). Round the gap, cloth
  painted near black (the shadow between the figure's hand and its skirt, `--dark-shard 0.075` within `--dark-shard-reach 0.09`), scraps hanging by a
  few faces (`--scrap-faces 40`, `--scrap-links 4`) and ragged tongues (`--gap-open 3`) are cut too (`--keep-dark-shards`), and the cut's outline is evened along itself (`--cut-even 8` rounds within `--cut-even-reach 0.12`; `--rough-cut`: the row of teeth the face-by-face cut leaves). `--hole-patch` puts the patches back
  (then `--hole-both-layers`, `--hole-lay-leg`, `--hole-sheet`, `--hole-flat`, `--hole-arm-weights`, `--keep-hole-winding` choose the older handling).
- Behind his neck: the patch kept where the figure's hair lay on its mantle was painted one flat colour (from behind, a dark brown board with the
  mantle's ragged edge round it, which read as shards between the hair's locks). It takes a swatch of the mantle's cloth now, like the patches by the
  hands, of the colour of the mantle round it (`--nape-tone-ring 0.04,0.12` m out; `--nape-tone-rim`: the darkest quarter of its rim, `--nape-tone-pct 25`,
  which still carries the figure's brown hair shadows: light brown beside his hair), flat (`--nape-swatch-flat 1.0`; 0.6 picked a brown blotch,
  1.5 a flat brown window), at most `--nape-swatch-px 110` wide with the weave stretched to
  fit (a 230 px window had a band of another island across it), over the patch and `--nape-paint-rings 2` rings of the edge round it (`--nape-flat`
  for the old). `--nape-lining` lines his upper back as beside the hands (tried; it lined only his nape, two flaps above the collar).
  To check a fit as Unreal poses it: Blender with the pose FBX's action on the piece's armature and his slider morphs set (`--dump-posed <dir>` writes the
  fit's own posed points to compare).
- Fit clean-ups round the head and hands: the figure's long side hair under the brim is dark and was taken for mantle (two flaps beside his face): cut when
  upright beside the head with the hat above (`--keep-hair-flaps`); round each cut hand, cloth teeth and strips thinner than about four faces are dropped
  (`--hand-fringe`, `--fringe-open`); the hat's small holes are filled (`--keep-hat-holes`; his forehead showed through one as a peach spot), skin-coloured hat
  texels take the felt's colour, and the felt's painted light is drawn in further (`--hat-contrast 0.4`).
- Hands: fingers gently bent and together (`--curl-scale 0.8`, `--close-index 14`, `--close-ring 12`, `--close-pinky 22`), the thumb aimed to lie along the
  index finger beside its middle joint (`--thumb-aim`, `--thumb-reach`, `--thumb-side`; turned in about the palm it closed an "OK" ring with the index).
- **The hood and the hair behind his neck** (fourth pass, continued). His fit command is now
  `fit_outfit.py ... --collar-cap 0.05 --hat-seat 1.0,-0.015,0.040`: the collar's corner flaps are cut from 5 cm below the chin, and the hat sits
  where it was found before the eye fix (the automatic seat search jumped to scale 1.075 when a body rebuild moved his eyes by 1 mm; the bigger, lower
  hat covered his temples and hid the hair beside his face, so the face read as a mask). `fit_outfit.py` adds a HOOD ROLL, a soft bunched collar behind
  his neck, from over the mantle's top up to under the brim, as the sheet's hood. Its settings:
  - Shape: `--roll-span 95` degrees each side, tapered over `--roll-taper 45` (at 105 / 28 its ends stood at the brim beside his ears, and the temple
    locks ran along their tops, out level beside his face). It stands `--roll-top-gap 0.06` off his skin under the brim. At 0.03 it hugged his neck
    and bulged out level below the brim, so the hair laid over it ran out level behind him before it fell.
  - Paint: a swatch of the mantle's cloth, toned to the 15-35 percentile band of the mantle's brightness round it (`--roll-tone-pct`). The median
    read pale grey in Unreal.
- Hair against the cloth (`build_ashroad.py`):
  - Each cloth face's outside is decided after the cloth is split into triangles. `orient_out` read only a quad's first three corners, and a twisted
    quad at the roll's hem kept one half facing his neck.
  - Faces standing side-on to the skin (a fold's wall, `--hair-cloth-wall 0.2` = |cos| between the normal and the way out from the skin) are left out
    of the hair's collision; they have no outside. One such wall at his left shoulder blade threw 40 back locks out into a loop 30 cm behind his neck
    at brim height (a tail from the side). Now none loop, and 44 laid points end behind cloth instead of 136.
  - Locks are left out when they come out from under the brim more than `--hair-emerge-max 0.21` m from the head's axis (0.175 also took the temple
    locks), or pass more than `--hair-front-max 0.035` m in front of the nose tip between chin and brim (two wisps flew in front of his face).
  - Locks behind the ears are held near the head under the brim (`--hair-brim-hold 0.03,0.04,1.0`), which cut the locks running out level beside his
    face from 64 to 2.
  - A lock that runs out sideways in the air above his chin, more than `--hair-air-max 0.235` m from the head's axis, is left
    out (one lock came out close under the brim's side and ran on level to 27 cm out beside his mouth). Its card's random draw is still
    made, so the locks after it are unchanged.
- **His hair is bound to his skin** in Unreal: the importer (`ww_wizards.py bind_groom`) makes `GB_Ashroad_Hair` with RBF interpolation on
  (`enable_global_interpolation`, 600 points). The lookdev attaches the groom to the body instead of the head bone. On the head bone the lengths
  lying over the hood swung out behind it whenever his head turned against his shoulders (a bar of hair behind his neck all through the walk).
  Bound, the roots follow the scalp and the lengths his back. UE samples only the scalp unless a binding transfers from another mesh, so a copy of
  the body (`SKM_Ashroad_BodyBind`) is its source; then the samples spread over the whole skin. `WW_GROOM_BIND=0` skips it on import;
  `-WWGroomHead` puts the hair back on the head bone. No GPU skin cache is needed: `r.HairStrands.ManualSkinCache` is on by default in 5.8.
  The beard stays on the head bone (it hangs from his chin).
- Skin shading (`face_paint.py`): the back of the neck below the hairline is in the hair's shadow (`--nape-shadow 0.9`, passed by the install). The
  sides and front of the neck between jaw and collar are in the shade of beard, brim and collar (`--neck-shadow 0.95`): a patch of pink neck showed
  between beard and collar from three-quarter and from the side.
- Eyes (`build_ashroad_body.py`): each eye is turned about its ball's centre to look out of the middle of its opening (`--gaze-up 0.0005`;
  `--keep-gaze` for none). Before, the iris sat towards the outer corner and the upper lid covered its top. `eye_tint.py` darkens the white towards
  the corners from `--corner-from 1.35,2.2` iris radii, at `--corner 0.5`.
- Known: Manny's walk swings the arms wider than an old man would.

## The profession (no XP, no levels: you learn by knowing)
- **Knowledge:** 80 textile topics, with fibres, weaves, dyes, mordants and cuts among them. A topic is learned by study, lessons bought in the shop, or doing the work. A recipe that works is written into the grimoire.
- **Chain:** raw fibre → spin (spinning wheel) → dye with a mordant (dye vats) → weave (loom: plain weave, twill, satin and more) → cut and sew (sewing table: pattern, measurements or a simple mode, lining, trim, embroidery, your own 16×16 motif, an enchantment) → wear, sell or stock your boutique.
- **Shop:** Tamsin Weft's clothier, summoned near the start of a new world. Browse and try on (the item shows on you before you buy), buy, sell, buy lessons, and commission a piece to be collected later. NPC figures wear saved designs.
- **Boutique:** once the player knows Textile.Boutique, they can run their own counter, stock and lines.
- **Saving:** inventory, wardrobe, worn look, designs, the shop's stock and commissions are all in the save.
- **Controls:** I opens the wardrobe, P the mirror, and R uses a loom, wheel, vat, table or counter. Q and E turn the view around you; Backspace or R closes.
- **Code:** `Core/WWTextiles.h` (rules, unit-tested in `Tests/Core/test_textiles.cpp`), `Textiles/` (dresser, figures, wardrobe panels, shop world), `UI/WWHUD.cpp` (panels and swatches).
