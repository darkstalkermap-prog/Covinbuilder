// Arcane Realms: The Worldweaver
#include "Lookdev/WWLookdev.h"

#include "ArcaneRealms.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Game/WWAssets.h"
#include "GroomComponent.h"
#include "GameFramework/PlayerController.h"
#include "HighResScreenshot.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Textiles/WWDresser.h"
#include "UnrealClient.h"
#include "World/WWEnvironment.h"

namespace
{
	const TCHAR* GWizardsDir = TEXT("/Game/ArcaneRealms/Characters/Wizards");
	const TCHAR* GMatDir = TEXT("/Game/ArcaneRealms/Materials/Character");

	template <typename T>
	T* LoadQuiet(const FString& Path)
	{
		const FString Name = FPaths::GetBaseFilename(Path);
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("%s.%s"), *Path, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	WWTextiles::FColour Col(float R, float G, float B) { return WWTextiles::FColour{ R, G, B }; }
}

// ------------------------------------------------------------------ game mode

AWWLookdevGameMode::AWWLookdevGameMode()
{
	DefaultPawnClass = nullptr;
	bStartPlayersAsSpectators = true;
}

void AWWLookdevGameMode::StartPlay()
{
	Super::StartPlay();
	FString Folder, Who = TEXT("Ashroad"), Set = TEXT("all");
	FParse::Value(FCommandLine::Get(), TEXT("WWLookdev="), Folder);
	FParse::Value(FCommandLine::Get(), TEXT("WWLookdevFigure="), Who);
	FParse::Value(FCommandLine::Get(), TEXT("WWLookdevSet="), Set);
	if (AWWLookdevDirector* Director = GetWorld()->SpawnActor<AWWLookdevDirector>())
	{
		Director->Begin(Folder, Who, Set);
	}
}

// ------------------------------------------------------------------ figure

AWWLookdevFigure::AWWLookdevFigure()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	// The mannequin's meshes face +Y: turn the body so the figure faces the actor's +X.
	Body->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Dresser = CreateDefaultSubobject<UWWDresserComponent>(TEXT("Dresser"));
}

bool AWWLookdevFigure::Dress(const FString& Who)
{
	if (!Dresser->Init(Body))
	{
		UE_LOG(LogArcane, Error, TEXT("Lookdev: the human body assets are missing."));
		return false;
	}
	DressAshroad();   // the only character so far
	return true;
}

void AWWLookdevFigure::Hold(UAnimSequence* Anim, float Time)
{
	if (!Anim)
	{
		Body->Stop();
		Body->SetAnimation(nullptr);
		return;
	}
	if (Body->GetAnimationMode() != EAnimationMode::AnimationSingleNode || Body->AnimationData.AnimToPlay != Anim)
	{
		Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		Body->PlayAnimation(Anim, true);
		Body->AnimationData.AnimToPlay = Anim;
	}
	Body->SetPlayRate(0.f);
	Body->SetPosition(FMath::Fmod(Time, FMath::Max(Anim->GetPlayLength(), 0.01f)), false);
	Body->TickAnimation(0.f, false);
	Body->RefreshBoneTransforms();
	// once per held pose: where the hand's bones are (component space), to check the palm against the fitting tool
	static TSet<FString> Logged;
	if (!Logged.Contains(Anim->GetName()))
	{
		Logged.Add(Anim->GetName());
		FString Line;
		for (const TCHAR* B : { TEXT("upperarm_l"), TEXT("upperarm_r"), TEXT("lowerarm_l"), TEXT("hand_l"), TEXT("index_01_l"), TEXT("middle_01_l"), TEXT("pinky_01_l"), TEXT("middle_02_l") })
		{
			const FVector L = Body->GetBoneLocation(FName(B), EBoneSpaces::ComponentSpace);
			Line += FString::Printf(TEXT(" %s(%.1f,%.1f,%.1f)"), B, L.X, L.Y, L.Z);
		}
		UE_LOG(LogArcane, Log, TEXT("Lookdev bones %s:%s"), *Anim->GetName(), *Line);
		// where the SKIN puts a child's joint (the parent's skinning transform applied to the mesh's own rest joint) against
		// where the bone is: equal when the pose and the mesh agree on the bones' rest frames
		if (const USkinnedAsset* Asset = Body->GetSkinnedAsset())
		{
			const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
			auto RefCS = [&Ref](int32 I)
			{
				FTransform T = FTransform::Identity;
				for (int32 J = I; J != INDEX_NONE; J = Ref.GetParentIndex(J)) { T = T * Ref.GetRefBonePose()[J]; }
				return T;
			};
			FString Skin;
			for (const TPair<const TCHAR*, const TCHAR*>& PC : { TPair<const TCHAR*, const TCHAR*>(TEXT("lowerarm_l"), TEXT("hand_l")),
				TPair<const TCHAR*, const TCHAR*>(TEXT("hand_l"), TEXT("middle_01_l")), TPair<const TCHAR*, const TCHAR*>(TEXT("middle_01_l"), TEXT("middle_02_l")),
				TPair<const TCHAR*, const TCHAR*>(TEXT("hand_l"), TEXT("thumb_01_l")) })
			{
				const int32 P = Ref.FindBoneIndex(FName(PC.Key)), C = Ref.FindBoneIndex(FName(PC.Value));
				if (P == INDEX_NONE || C == INDEX_NONE) { continue; }
				const FTransform Deform = RefCS(P).Inverse() * Body->GetBoneTransform(P, FTransform::Identity);
				const FVector ViaSkin = Deform.TransformPosition(RefCS(C).GetLocation());
				const FVector Bone = Body->GetBoneLocation(FName(PC.Value), EBoneSpaces::ComponentSpace);
				const FVector X = Deform.TransformVector(FVector(0, 0, 1));
				Skin += FString::Printf(TEXT(" %s>%s skin(%.1f,%.1f,%.1f) bone(%.1f,%.1f,%.1f) up->(%.2f,%.2f,%.2f)"), PC.Key, PC.Value,
					ViaSkin.X, ViaSkin.Y, ViaSkin.Z, Bone.X, Bone.Y, Bone.Z, X.X, X.Y, X.Z);
			}
			UE_LOG(LogArcane, Log, TEXT("Lookdev skin %s:%s"), *Anim->GetName(), *Skin);
		}
	}
}

USkeletalMeshComponent* AWWLookdevFigure::WearNew(const FString& Folder, const FString& Mesh, const FString& Note)
{
	USkeletalMesh* Asset = LoadQuiet<USkeletalMesh>(FString::Printf(TEXT("%s/%s/%s"), GWizardsDir, *Folder, *Mesh));
	if (!Asset)
	{
		return nullptr;
	}
	USkeletalMeshComponent* Part = NewObject<USkeletalMeshComponent>(this, *Mesh);
	Part->SetupAttachment(Body);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCastShadow(true);
	Part->RegisterComponent();
	Part->SetSkeletalMeshAsset(Asset);
	Part->SetLeaderPoseComponent(Body);
	AddInstanceComponent(Part);
	Extras.Add(Part);
	Parts.Add(FString::Printf(TEXT("new: %s (%s)"), *Mesh, *Note));
	return Part;
}

void AWWLookdevFigure::Weather(int32 Slot, float Ragged, float Patches, const FLinearColor& PatchColour, float Dirt, float Seed)
{
	USkeletalMeshComponent* Comp = Dresser->GetGarment(Slot);
	UMaterialInterface* Worn = LoadQuiet<UMaterialInterface>(FString::Printf(TEXT("%s/M_WW_ClothWorn"), GMatDir));
	if (!Comp || !Worn)
	{
		return;
	}
	UMaterialInstanceDynamic* Old = Cast<UMaterialInstanceDynamic>(Comp->GetMaterial(0));
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Worn, Comp);
	if (Old)
	{
		MID->CopyParameterOverrides(Old);
	}
	MID->SetScalarParameterValue(TEXT("Ragged"), Ragged);
	MID->SetScalarParameterValue(TEXT("PatchAmount"), Patches);
	MID->SetVectorParameterValue(TEXT("PatchColor"), PatchColour);
	MID->SetScalarParameterValue(TEXT("Dirt"), Dirt);
	MID->SetScalarParameterValue(TEXT("Seed"), Seed);
	// His wool: felted and fine, the torn hems in long irregular tongues
	MID->SetScalarParameterValue(TEXT("RagTile"), 1.2f);
	float Scale = 3.f;
	if (Old) { Old->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("WeaveScale")), Scale); }
	MID->SetScalarParameterValue(TEXT("WeaveScale"), Scale * 2.2f);
	MID->SetScalarParameterValue(TEXT("NormalStrength"), 0.5f);
	Comp->SetMaterial(0, MID);
}

void AWWLookdevFigure::DressAshroad()
{
	using namespace WWTextiles;
	Parts.Reset();
	const TCHAR* Cmd = FCommandLine::Get();

	// His body, face, skin, eyes, hair, beard and moustache are put on by the game's own code (UWWDresserComponent::WearNamed and
	// NamedLook), exactly as the player wears him. -WWNoGroom: his hair and beard cards; -WWGroomHead: his hair on the head bone,
	// not bound to his skin; -WWGameBody: the body everyone shares; -WWGroomFix=pitch,yaw,roll turns the strands.
	FWWNamedOptions O;
	O.bStrands = !FParse::Param(Cmd, TEXT("WWNoGroom"));
	O.bBindHair = !FParse::Param(Cmd, TEXT("WWGroomHead"));
	O.bOwnBody = !FParse::Param(Cmd, TEXT("WWGameBody"));
	FString FixText;
	if (FParse::Value(Cmd, TEXT("WWGroomFix="), FixText, /*bShouldStopOnSeparator*/ false))
	{
		TArray<FString> V;
		FixText.ParseIntoArray(V, TEXT(","));
		if (V.Num() >= 3) { O.GroomFix = FRotator(FCString::Atof(*V[0]), FCString::Atof(*V[1]), FCString::Atof(*V[2])); }
	}
	FWWLook L;
	UWWDresserComponent::NamedLook(TEXT("Ashroad"), L);
	if (!Dresser->WearNamed(TEXT("Ashroad"), O))
	{
		UE_LOG(LogArcane, Warning, TEXT("Lookdev Ashroad: his files are not installed; the shared body without his hair."));
	}
	Dresser->ApplyLook(L);
	const bool bOwnBody = Body->GetSkeletalMeshAsset() && Body->GetSkeletalMeshAsset()->GetName() == TEXT("SKM_Ashroad_Body");
	UGroomComponent* HairStrands = Dresser->GetNamedGroom(0);
	UGroomComponent* BeardStrands = Dresser->GetNamedGroom(1);
	UGroomComponent* MoustacheStrands = Dresser->GetNamedGroom(2);
	USkeletalMeshComponent* OwnHair = nullptr;
	USkeletalMeshComponent* OwnBeard = nullptr;
	for (USkeletalMeshComponent* P : Dresser->GetNamedParts())
	{
		const FString Mesh = P && P->GetSkeletalMeshAsset() ? P->GetSkeletalMeshAsset()->GetName() : FString();
		if (Mesh == TEXT("SKM_Ashroad_Hair")) { OwnHair = P; }
		else if (!Mesh.IsEmpty()) { OwnBeard = P; }
	}

	// Look-development tries on top of the game's look.
	auto Strands = [](UGroomComponent* G) { return G ? Cast<UMaterialInstanceDynamic>(G->GetMaterial(0)) : nullptr; };
	// -WWGroomOld: the old silver hair and beard colours.
	if (FParse::Param(Cmd, TEXT("WWGroomOld")))
	{
		if (UMaterialInstanceDynamic* MID = Strands(HairStrands))
		{
			MID->SetVectorParameterValue(TEXT("HairColor"), FLinearColor(0.25f, 0.23f, 0.21f));
			MID->SetScalarParameterValue(TEXT("RootDark"), 0.8f);
			MID->SetScalarParameterValue(TEXT("TipLight"), 1.f);
		}
		if (UMaterialInstanceDynamic* MID = Strands(BeardStrands)) { MID->SetVectorParameterValue(TEXT("HairColor"), FLinearColor(0.46f, 0.40f, 0.355f)); }
	}
	// -WWBeardMix=darker,lighter: another mix of darker and lighter beard hairs than the material's 0.84..1.18.
	FString MixText;
	if (FParse::Value(Cmd, TEXT("WWBeardMix="), MixText, /*bShouldStopOnSeparator*/ false))
	{
		TArray<FString> V;
		MixText.ParseIntoArray(V, TEXT(","));
		UMaterialInstanceDynamic* MID = Strands(BeardStrands);
		if (MID && V.Num() >= 2)
		{
			MID->SetScalarParameterValue(TEXT("Darker"), FCString::Atof(*V[0]));
			MID->SetScalarParameterValue(TEXT("Lighter"), FCString::Atof(*V[1]));
		}
	}
	// -WWMoustacheTone=r,g,b[,rootdark], -WWMoustacheMix=darker,lighter, -WWMoustacheScatter=s, -WWMoustacheAmbient=a.
	if (UMaterialInstanceDynamic* MID = Strands(MoustacheStrands))
	{
		FString Text;
		if (FParse::Value(Cmd, TEXT("WWMoustacheTone="), Text, /*bShouldStopOnSeparator*/ false))
		{
			TArray<FString> V;
			Text.ParseIntoArray(V, TEXT(","));
			if (V.Num() >= 3) { MID->SetVectorParameterValue(TEXT("HairColor"), FLinearColor(FCString::Atof(*V[0]), FCString::Atof(*V[1]), FCString::Atof(*V[2]))); }
			if (V.Num() >= 4) { MID->SetScalarParameterValue(TEXT("RootDark"), FCString::Atof(*V[3])); }
		}
		if (FParse::Value(Cmd, TEXT("WWMoustacheMix="), Text, /*bShouldStopOnSeparator*/ false))
		{
			TArray<FString> V;
			Text.ParseIntoArray(V, TEXT(","));
			if (V.Num() >= 2)
			{
				MID->SetScalarParameterValue(TEXT("Darker"), FCString::Atof(*V[0]));
				MID->SetScalarParameterValue(TEXT("Lighter"), FCString::Atof(*V[1]));
			}
		}
		float Value = 0.f;
		if (FParse::Value(Cmd, TEXT("WWMoustacheScatter="), Value)) { MID->SetScalarParameterValue(TEXT("Scatter"), Value); }
		if (FParse::Value(Cmd, TEXT("WWMoustacheAmbient="), Value)) { MID->SetScalarParameterValue(TEXT("Ambient"), Value); }
	}
	// -WWSkinGain=g: his painted skin brighter or darker than the game's 0.8.
	float SkinGain = 0.f;
	if (bOwnBody && FParse::Value(Cmd, TEXT("WWSkinGain="), SkinGain))
	{
		for (int32 I = 0; I < Body->GetNumMaterials(); ++I)
		{
			UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Body->GetMaterial(I));
			if (MID && MID->GetMaterial() && MID->GetMaterial()->GetName().Contains(TEXT("Skin")))
			{
				MID->SetVectorParameterValue(TEXT("SkinTint"), FLinearColor(SkinGain, SkinGain, SkinGain));
			}
		}
	}
	// Hiding pieces of him, applied once he is dressed (every garment put on shows his own hair and beard again):
	// -WWHideBeard: beard, moustache, brows and braid hidden (to see the lips and chin under them);
	// -WWOnlyMoustache: the moustache alone on his skin (beard, brows, braid and head hair hidden);
	// -WWHideHair: his head hair hidden (to see the face's profile from the side).
	UGroomComponent* BrowStrands = Dresser->GetNamedGroom(3);
	auto HideAsked = [=]()
	{
		auto Hide = [](std::initializer_list<UPrimitiveComponent*> List) { for (UPrimitiveComponent* C : List) { if (C) { C->SetVisibility(false); } } };
		if (FParse::Param(Cmd, TEXT("WWHideBeard"))) { Hide({ BeardStrands, MoustacheStrands, BrowStrands, OwnBeard }); }
		if (FParse::Param(Cmd, TEXT("WWOnlyMoustache"))) { Hide({ BeardStrands, BrowStrands, OwnBeard, HairStrands, OwnHair }); }
		if (FParse::Param(Cmd, TEXT("WWHideHair"))) { Hide({ HairStrands, OwnHair }); }
	};
	Parts.Add(TEXT("reused: human body (old caucasian male skin, grey eyes; sliders age, lean, long face, hollow cheeks, hooked nose, thin lips, weathered)"));
	if (bOwnBody)
	{
		Parts.Add(TEXT("added: his own copy of the body (hands mended at the knuckles; face morph toward the portrait: heavy brow ridge, open eyes under heavy lids, shorter nose, hollow temples)"));
		Parts.Add(TEXT("added: his skin picture, the face painted from his portrait (wrinkles, spots, ruddy tone), the rest re-toned to match"));
		Parts.Add(TEXT("added: his eyes, pale grey-blue with duller whites (from the game's grey eyes)"));
	}
	if (HairStrands) { Parts.Add(TEXT("new: GR_Ashroad_Hair (long wavy grey hair, strands)")); }
	if (HairStrands && HairStrands->GetAttachSocketName().IsNone()) { Parts.Add(TEXT("new: his hair bound to his skin (roots follow the scalp, lengths his back and shoulders)")); }
	if (BeardStrands) { Parts.Add(TEXT("new: GR_Ashroad_Beard (full grey beard, strands)")); }
	if (BrowStrands) { Parts.Add(TEXT("new: GR_Ashroad_Brows (grey brows, strands)")); }
	if (MoustacheStrands) { Parts.Add(TEXT("new: GR_Ashroad_Moustache (grey moustache over the upper lip, strands)")); }
	if (OwnHair) { Parts.Add(TEXT("new: SKM_Ashroad_Hair (long wavy grey hair)")); }
	if (OwnBeard) { Parts.Add(BeardStrands ? TEXT("new: SKM_Ashroad_Braid (one braid, a wooden bead and the loose ends)") : TEXT("new: SKM_Ashroad_Beard (silver beard with one braid and a wooden bead)")); }

	// Clothes: the game's patterns, cut and coloured from the sheet.
	auto Wool = [](const FColour& C, int32 Weave = PlainWeave) { return PlainCloth(WWTextiles::Wool, Weave, C, 6.f); };
	auto Leather = [](const FColour& C) { FFabric F = PlainCloth(WWTextiles::Wool, PlainWeave, C, 1.f); F.Density = EDensity::Dense; return F; };
	auto Put = [this](int32 Pattern, const FFabric& Cloth, std::initializer_list<float> Params, float WearAmount, const TCHAR* Note)
	{
		FGarment G = ReadyMade(Pattern, Cloth, "Ashroad", "Ashroad");
		int32 I = 0;
		for (float P : Params) { if (I < MaxParams) { G.Params[I++] = P; } }
		G.Wear = WearAmount;
		Dresser->Wear(GPatterns[Pattern].Slot, &G);
		Parts.Add(FString::Printf(TEXT("%s: %s (%s)"), IsOwnPiece(Pattern) ? TEXT("new") : TEXT("reused"), ANSI_TO_TCHAR(GPatterns[Pattern].Name), Note));
		return G;
	};
	const FLinearColor Ochre(0.22f, 0.145f, 0.075f);  // dull ochre, as sampled off the sheet's cuff patches
	// The outfit generated from his sheet (Tools/Character/fit_outfit.py): mantle, robe, hat, gear and boots painted with the
	// sheet itself, worn as the game's own pieces of his (WWTextiles::AshroadRobes, AshroadHat, AshroadBoots). -WWOldOutfit: the
	// game's patterns instead.
	const bool bSheetOutfit = !FParse::Param(Cmd, TEXT("WWOldOutfit")) && UWWDresserComponent::GarmentMesh(AshroadRobes) != nullptr;
	if (bSheetOutfit)
	{
		Put(AshroadRobes, Wool(Col(0.050f, 0.048f, 0.045f), Twill), {}, 0.f, TEXT("charcoal mantle with long front drapes and hood fold, light grey robe and sleeves, layered ragged skirts, "
			"ochre patches and stitching, belt, pouch and drawstring bag; generated from the sheet, painted with it"));
		Put(AshroadBoots, Leather(Col(0.10f, 0.060f, 0.036f)), {}, 0.f, TEXT("worn brown leather boots; from the sheet"));
		// Under the robe: dark wool trousers (a long stride shows legs, not bare skin); Width, Gathered.
		Put(Trousers, Wool(Col(0.075f, 0.070f, 0.062f)), { 0.45f, 1.f }, 0.7f, TEXT("dark wool trousers gathered into the boots"));
		Put(AshroadHat, Wool(Col(0.050f, 0.048f, 0.045f)), {}, 0.f, TEXT("crooked charcoal felt hat with braided cord; from the sheet"));
		// The portrait and the sheet wear it low, the brim just over the brows: the game sets it as every hat (on the head as the
		// body's shape left it). -WWHatDrop=cm lowers it, -WWHatGrow=k grows it about its band, to try others.
		float Drop = 0.f, Grow = 1.f;
		const bool bHatTry = FParse::Value(Cmd, TEXT("WWHatDrop="), Drop) | FParse::Value(Cmd, TEXT("WWHatGrow="), Grow);
		if (USkeletalMeshComponent* Hat = bHatTry ? Dresser->GetGarment(SlotHead) : nullptr)
		{
			const float Top = 178.f, Band = 168.f;
			const float S = Dresser->GetHeadScale() * Grow;
			Hat->SetRelativeScale3D(FVector(S));
			Hat->SetRelativeLocation(FVector(0.f, 0.f, (Top - Dresser->GetHeadDrop()) - Top * Dresser->GetHeadScale() + Band * (1.f - Grow) - Drop));
		}
		// Trying the painted pieces' look without importing again: -WWOutfitBright=, -WWOutfitSat=, -WWOutfitTint=r,g,b,
		// -WWOutfitFuzz= set those parameters on each worn sheet piece.
		{
			float Bright = -1.f, Sat = -1.f, Fuzz = -1.f;
			FString TintText;
			FParse::Value(Cmd, TEXT("WWOutfitBright="), Bright);
			FParse::Value(Cmd, TEXT("WWOutfitSat="), Sat);
			FParse::Value(Cmd, TEXT("WWOutfitFuzz="), Fuzz);
			FParse::Value(Cmd, TEXT("WWOutfitTint="), TintText, /*bShouldStopOnSeparator*/ false);
			TArray<FString> TV;
			TintText.ParseIntoArray(TV, TEXT(","));
			if (Bright >= 0.f || Sat >= 0.f || Fuzz >= 0.f || TV.Num() >= 3)
			{
				for (int32 Slot : { int32(SlotOuter), int32(SlotHead), int32(SlotFeet) })
				{
					USkeletalMeshComponent* C = Dresser->GetGarment(Slot);
					if (!C || !C->GetSkeletalMeshAsset() || !C->GetSkeletalMeshAsset()->GetName().StartsWith(TEXT("SKM_Ashroad_")))
					{
						continue;
					}
					for (int32 I = 0; I < C->GetNumMaterials(); ++I)
					{
						UMaterialInstanceDynamic* MID = C->CreateDynamicMaterialInstance(I);
						if (!MID) { continue; }
						if (Bright >= 0.f) { MID->SetScalarParameterValue(TEXT("Brightness"), Bright); }
						if (Sat >= 0.f) { MID->SetScalarParameterValue(TEXT("Saturation"), Sat); }
						if (Fuzz >= 0.f) { MID->SetScalarParameterValue(TEXT("Fuzz"), Fuzz); }
						if (TV.Num() >= 3) { MID->SetVectorParameterValue(TEXT("Tint"), FLinearColor(FCString::Atof(*TV[0]), FCString::Atof(*TV[1]), FCString::Atof(*TV[2]))); }
					}
				}
				UE_LOG(LogArcane, Log, TEXT("Lookdev Ashroad: outfit look tried: bright %.2f sat %.2f fuzz %.2f tint %s"), Bright, Sat, Fuzz, *TintText);
			}
		}
		HideAsked();
		for (const FString& P : Parts)
		{
			UE_LOG(LogArcane, Log, TEXT("Lookdev Ashroad: %s"), *P);
		}
		return;
	}
	// Light grey under-robe showing below the robe; Length, SleeveLength, SleeveWidth, Waistline, Fullness, Neckline.
	Put(WWTextiles::Dress, Wool(Col(0.30f, 0.29f, 0.26f)), { 0.92f, 0.35f, 0.05f, 0.5f, 0.55f, 0.15f }, 0.5f, TEXT("light grey wool under-robe, ragged hem"));
	Weather(SlotBody, 0.05f, 0.f, Ochre, 0.6f, 3.f);
	// Grey robe to mid-calf; Length, SleeveWidth, SleeveLength, Fullness, OpenFront, Collar.
	Put(CeremonialRobe, Wool(Col(0.17f, 0.165f, 0.152f), Twill), { 0.62f, 0.12f, 0.62f, 0.6f, 0.f, 0.08f }, 0.6f, TEXT("grey wool robe, ragged hem, ochre patches"));
	Weather(SlotOuter, 0.06f, 0.30f, Ochre, 0.45f, 7.f);
	// His cloak: the one cut for him (it hangs from the shoulders with the arms down), else the game's cloak, hood down.
	if (!WearNew(TEXT("Ashroad"), TEXT("SKM_Ashroad_Cloak"), TEXT("patched charcoal wool cloak, open front, ragged hem")))
	{
		// Length, HoodSize, HoodUp, Fullness, Capelet.
		Put(Cloak, Wool(Col(0.050f, 0.048f, 0.045f)), { 0.55f, 0.9f, 0.f, 0.65f, 0.f }, 0.7f, TEXT("charcoal wool cloak, hood down, ragged hem, ochre patches"));
		Weather(SlotCloak, 0.15f, 0.40f, Ochre, 0.35f, 11.f);
	}
	// Under the robes: dark wool trousers gathered into the boots (a long stride shows them, not bare legs); Width, Gathered.
	Put(Trousers, Wool(Col(0.075f, 0.070f, 0.062f)), { 0.45f, 1.f }, 0.7f, TEXT("dark wool trousers gathered into the boots"));
	Put(Boots, Leather(Col(0.10f, 0.060f, 0.036f)), { 0.45f, 0.35f }, 0.8f, TEXT("worn brown leather boots"));
	Put(Belt, Leather(Col(0.12f, 0.055f, 0.024f)), { 0.65f, 0.5f }, 0.6f, TEXT("brown leather belt"));

	// His hat: the crooked felt hat made for him, or the game's pointed hat cut to look like it.
	if (USkeletalMeshComponent* Hat = WearNew(TEXT("Ashroad"), TEXT("SKM_Ashroad_Hat"), TEXT("crooked charcoal felt hat, ragged brim, braided cord band, patches")))
	{
		// Rigid on the head like the game's hats: follow the body's change of head size the same way.
		const float Top = 178.f;
		Hat->SetRelativeScale3D(FVector(Dresser->GetHeadScale()));
		Hat->SetRelativeLocation(FVector(0.f, 0.f, (Top - Dresser->GetHeadDrop()) - Top * Dresser->GetHeadScale()));
	}
	else
	{
		Put(PointedHat, Wool(Col(0.055f, 0.053f, 0.050f)), { 0.62f, 0.75f, 0.75f, 0.7f, 0.35f }, 0.6f, TEXT("charcoal felt, drooping and crumpled"));
		Weather(SlotHead, 0.03f, 0.30f, Ochre, 0.3f, 5.f);
	}
	WearNew(TEXT("Ashroad"), TEXT("SKM_Ashroad_Cowl"), TEXT("draped charcoal cowl round the shoulders"));
	WearNew(TEXT("Ashroad"), TEXT("SKM_Ashroad_Gear"), TEXT("leather pouch, drawstring bag, hanging scarf end"));
	HideAsked();
	for (const FString& P : Parts)
	{
		UE_LOG(LogArcane, Log, TEXT("Lookdev Ashroad: %s"), *P);
	}
}

// ------------------------------------------------------------------ director

AWWLookdevDirector::AWWLookdevDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
}

void AWWLookdevDirector::Begin(const FString& InFolder, const FString& InFigure, const FString& InSet)
{
	Folder = InFolder.IsEmpty() ? FString() : FPaths::ConvertRelativePathToFull(InFolder);
	Who = InFigure;
	Set = InSet;
	FString TuneText;
	if (FParse::Value(FCommandLine::Get(), TEXT("WWLookdevTune="), TuneText, /*bShouldStopOnSeparator*/ false))
	{
		TArray<FString> Pairs;
		TuneText.ParseIntoArray(Pairs, TEXT(","));
		for (const FString& P : Pairs)
		{
			FString K, V;
			if (P.Split(TEXT("="), &K, &V)) { Tune.Add(K, FCString::Atof(*V)); }
		}
	}
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->ConsoleCommand(TEXT("scalability 4"));
		PC->ConsoleCommand(TEXT("r.ScreenPercentage 100"));
		PC->ConsoleCommand(TEXT("r.MotionBlurQuality 0"));
		PC->ConsoleCommand(TEXT("r.HighResScreenshotDelay 12"));
		PC->ConsoleCommand(TEXT("r.Shadow.Virtual.AllowScreenOverflowMessages 0"));
		PC->ConsoleCommand(TEXT("r.SkinCache.Mode 1"));
	}
	BuildStudio();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Figure = GetWorld()->SpawnActor<AWWLookdevFigure>(AWWLookdevFigure::StaticClass(), FTransform::Identity, Params);
	if (Figure) { Figure->Dress(Who); }
	Camera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, Params);
	if (Camera)
	{
		UCameraComponent* Cam = Camera->GetCameraComponent();
		Cam->bConstrainAspectRatio = false;
		FPostProcessSettings& P = Cam->PostProcessSettings;
		P.bOverride_AutoExposureMethod = true;        P.AutoExposureMethod = AEM_Histogram;
		P.bOverride_AutoExposureMinBrightness = true; P.AutoExposureMinBrightness = T(TEXT("ev"), 4.f);
		P.bOverride_AutoExposureMaxBrightness = true; P.AutoExposureMaxBrightness = T(TEXT("ev"), 4.f);
		P.bOverride_AutoExposureBias = true;          P.AutoExposureBias = 0.f;
		P.bOverride_MotionBlurAmount = true;          P.MotionBlurAmount = 0.f;
		P.bOverride_VignetteIntensity = true;         P.VignetteIntensity = 0.15f;
		P.bOverride_BloomIntensity = true;            P.BloomIntensity = 0.2f;
		Cam->PostProcessBlendWeight = 1.f;
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
		{
			PC->SetViewTarget(Camera);
		}
	}
	Clip = nullptr;
	BuildShots();
	if (Folder.IsEmpty())
	{
		// No pictures asked for: show the figure from the front and wait.
		if (Shots.Num()) { PlaceCamera(Shots[0]); }
		return;
	}
	IFileManager::Get().MakeDirectory(*Folder, true);
	WriteReport();
	UE_LOG(LogArcane, Log, TEXT("Lookdev: %d views of %s into %s"), Shots.Num(), *Who, *Folder);
	Current = -1;
	Timer = 0.f;
	Frame = 0;
}

UStaticMeshComponent* AWWLookdevDirector::Panel(const FVector& At, const FRotator& Rot, const FVector& Scale, UMaterialInterface* Material)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(Rot, At, Scale), Params);
	if (!A)
	{
		return nullptr;
	}
	A->SetMobility(EComponentMobility::Movable);
	UStaticMeshComponent* M = A->GetStaticMeshComponent();
	M->SetStaticMesh(WWAssets::Plane());
	M->SetMaterial(0, Material);
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StudioActors.Add(A);
	return M;
}

void AWWLookdevDirector::BuildStudio()
{
	// A seamless grey studio like the reference sheets: a grey floor in a large room whose walls and ceiling glow
	// softly (an overcast light box), one soft key light from the front left, and the sky light capturing the room.
	const float Grey = T(TEXT("grey"), 0.16f);
	UMaterialInstanceDynamic* Floor = WWAssets::MakeTint(this, FLinearColor(Grey, Grey, Grey * 0.98f), 0.92f);
	UMaterialInstanceDynamic* Wall = WWAssets::MakeTint(this, FLinearColor(Grey, Grey, Grey), 1.f, T(TEXT("glow"), 12.f));
	const float R = 2000.f, H = 1600.f;
	Panel(FVector(0, 0, 0), FRotator::ZeroRotator, FVector(R * 2 / 100.f, R * 2 / 100.f, 1.f), Floor);
	Panel(FVector(0, 0, H), FRotationMatrix::MakeFromZ(FVector(0, 0, -1)).Rotator(), FVector(R * 2 / 100.f, R * 2 / 100.f, 1.f), Wall);
	for (int32 I = 0; I < 4; ++I)
	{
		const FVector N = FVector(FMath::Cos(I * UE_HALF_PI), FMath::Sin(I * UE_HALF_PI), 0.f);
		Panel(-N * R + FVector(0, 0, H / 2), FRotationMatrix::MakeFromZ(N).Rotator(), FVector(R * 2 / 100.f, H / 100.f + 0.5f, 1.f), Wall);
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ADirectionalLight* Key = GetWorld()->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(),
		FTransform(FRotator(-T(TEXT("keypitch"), 35.f), T(TEXT("keyyaw"), 215.f), 0.f)), Params))
	{
		UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(Key->GetLightComponent());
		L->SetMobility(EComponentMobility::Movable);
		L->SetIntensity(T(TEXT("key"), 45.f));
		L->SetLightSourceAngle(T(TEXT("keyangle"), 12.f));
		L->SetLightColor(FLinearColor(1.f, 0.985f, 0.965f));
		StudioActors.Add(Key);
		KeyLight = Key;
	}
	if (ADirectionalLight* F = GetWorld()->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(), FTransform::Identity, Params))
	{
		UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(F->GetLightComponent());
		L->SetMobility(EComponentMobility::Movable);
		L->SetIntensity(T(TEXT("fill"), 18.f));
		L->SetCastShadows(false);
		L->SetLightColor(FLinearColor(0.97f, 0.98f, 1.f));
		L->SetSpecularScale(0.3f);
		StudioActors.Add(F);
		Fill = F;
	}
	if (ADirectionalLight* B = GetWorld()->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(), FTransform::Identity, Params))
	{
		// The studio floor's bounce: a weak light from below, without shadows, so undersides (the hat's brim, the chin, the
		// sleeves) read as dark cloth rather than black, as in the sheet's photographs (the captured sky gave them nothing)
		UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(B->GetLightComponent());
		L->SetMobility(EComponentMobility::Movable);
		L->SetIntensity(T(TEXT("bounce"), 10.f));
		L->SetCastShadows(false);
		L->SetLightColor(FLinearColor(0.95f, 0.93f, 0.9f));
		L->SetSpecularScale(0.f);
		StudioActors.Add(B);
		Bounce = B;
	}
	if (ASkyLight* Sky = GetWorld()->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FTransform(FVector(0, 0, 200)), Params))
	{
		USkyLightComponent* S = Sky->GetLightComponent();
		S->SetMobility(EComponentMobility::Movable);
		S->SourceType = SLS_CapturedScene;
		S->bRealTimeCapture = true;
		S->SetIntensity(T(TEXT("sky"), 1.f));
		S->RecaptureSky();
		StudioActors.Add(Sky);
	}
}

void AWWLookdevDirector::BuildOutdoor()
{
	// The game's own sky, sun and exposure on open grass: how he reads in play.
	for (AActor* A : StudioActors)
	{
		if (A) { A->Destroy(); }
	}
	StudioActors.Reset();
	Fill = nullptr;
	KeyLight = nullptr;
	Bounce = nullptr;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Outdoors = GetWorld()->SpawnActor<AWWEnvironment>(AWWEnvironment::StaticClass(), FTransform::Identity, Params);
	if (Outdoors)
	{
		Outdoors->TimeScale = 0.f;
		Outdoors->SetTimeOfDay(T(TEXT("hour"), 10.5f));
	}
	UMaterialInstanceDynamic* Grass = WWAssets::MakeTint(this, FLinearColor(0.055f, 0.075f, 0.030f), 0.95f);
	Panel(FVector::ZeroVector, FRotator::ZeroRotator, FVector(4000.f, 4000.f, 1.f), Grass);
	if (Camera)
	{
		// The game's exposure, not the studio's fixed one.
		FPostProcessSettings& P = Camera->GetCameraComponent()->PostProcessSettings;
		P.bOverride_AutoExposureMethod = P.bOverride_AutoExposureMinBrightness = P.bOverride_AutoExposureMaxBrightness = P.bOverride_AutoExposureBias = false;
		P.bOverride_VignetteIntensity = P.bOverride_BloomIntensity = false;
	}
	bOutdoorBuilt = true;
}

void AWWLookdevDirector::BuildShots()
{
	Shots.Reset();
	const bool bAll = Set == TEXT("all");
	auto Still = [this](const TCHAR* Name, float Yaw, float LookAt, float CameraAt, float FOV, float FrameHeight, int32 W, int32 H)
	{
		FShot S;
		S.Name = Name; S.Yaw = Yaw; S.LookAt = LookAt; S.CameraAt = CameraAt; S.FOV = FOV; S.Width = W; S.Height = H;
		// The picture is taken at the window's own shape (16:9, two or three times its size) and the W x H frame cut
		// from its middle afterwards (Tools/Character/lookdev_crop.py): the distance at which FrameHeight (cm) fills its height.
		const float Aspect = 9.f / 16.f;
		const float HalfV = FMath::Atan(FMath::Tan(FMath::DegreesToRadians(FOV * 0.5f)) * Aspect);
		S.Distance = FrameHeight * 0.5f / FMath::Tan(HalfV);
		S.Settle = 2.0f;
		// Model-sheet stance: the pose his sheet outfit was fitted in (Tools/Character/fit_outfit.py) when there is one,
		// else the general one (Tools/Character/build_poses.py): straight, arms hanging relaxed, like the reference sheets.
		const FString Own = FString::Printf(TEXT("/Game/ArcaneRealms/Characters/Wizards/Poses/A_WW_%sPose"), *Who);
		S.Anim = LoadQuiet<UAnimSequence>(Own) ? Own : FString(TEXT("/Game/ArcaneRealms/Characters/Wizards/Poses/A_WW_SheetPose"));
		Shots.Add(S);
		return &Shots.Last();
	};
	auto Seq = [this](const TCHAR* Name, float Yaw, float LookAt, float CameraAt, float FOV, float Distance, const TCHAR* Anim, int32 Frames, bool bOutdoor = false)
	{
		FShot S;
		S.Name = Name; S.Yaw = Yaw; S.LookAt = LookAt; S.CameraAt = CameraAt; S.FOV = FOV; S.Distance = Distance;
		S.Anim = Anim; S.Frames = Frames; S.Settle = 1.0f; S.bOutdoor = bOutdoor;
		Shots.Add(S);
	};
	const TCHAR* Idle = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle");
	const TCHAR* Walk = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd");
	if (bAll || Set == TEXT("stills") || Set == TEXT("face"))
	{
		if (Set != TEXT("face"))
		{
			// The reference sheet's four views, then the two asked for: front and rear three-quarter.
			Still(TEXT("turn_front"), 0.f, 118.f, 125.f, 18.f, 252.f, 1200, 1600);
			Still(TEXT("turn_left"), 90.f, 118.f, 125.f, 18.f, 252.f, 1200, 1600);
			Still(TEXT("turn_back"), 180.f, 118.f, 125.f, 18.f, 252.f, 1200, 1600);
			Still(TEXT("turn_right"), 270.f, 118.f, 125.f, 18.f, 252.f, 1200, 1600);
			Still(TEXT("full_front"), 12.f, 118.f, 140.f, 24.f, 245.f, 1200, 1600);
			Still(TEXT("full_rear34"), 145.f, 118.f, 150.f, 24.f, 245.f, 1200, 1600);
			Still(TEXT("hands"), 25.f, 92.f, 110.f, 20.f, 70.f, 1600, 1200);
		}
		// At eye level, a little below like the portraits, so the brim does not hide the eyes.
		const float Eyes = T(TEXT("eyes"), 161.f);
		Still(TEXT("face_front"), 0.f, Eyes - 5.f, Eyes - 1.5f, 14.f, 48.f, 1440, 1800);
		Still(TEXT("face_34"), 32.f, Eyes - 5.f, Eyes - 1.5f, 14.f, 50.f, 1440, 1800);
		Still(TEXT("face_side"), 90.f, Eyes - 5.f, Eyes - 1.5f, 14.f, 50.f, 1440, 1800);
		// His hair from behind, close: hat brim to shoulder blades (from the full turn the hair is a few hundred pixels).
		Still(TEXT("head_back"), 180.f, Eyes - 14.f, Eyes - 4.f, 14.f, 62.f, 1440, 1800);
	}
	// -WWLookdevSet=mouth (and in face / stills): nose to chin, close, for the moustache and lips (his mouth is 7 cm under his eyes)
	if (bAll || Set == TEXT("stills") || Set == TEXT("face") || Set == TEXT("mouth"))
	{
		const float Mouth = T(TEXT("eyes"), 161.f) - 7.f;
		Still(TEXT("mouth_front"), 0.f, Mouth, Mouth + 5.f, 14.f, 14.f, 1600, 1200)->Forward = 12.f;
		Still(TEXT("mouth_34"), 32.f, Mouth, Mouth + 5.f, 14.f, 15.f, 1600, 1200)->Forward = 10.f;
		Still(TEXT("mouth_side"), 90.f, Mouth, Mouth + 1.f, 14.f, 15.f, 1600, 1200)->Forward = 8.f;
	}
	// -WWLookdevSet=hair: his hair from behind only (two stills), for trying the groom
	if (Set == TEXT("hair"))
	{
		Still(TEXT("turn_back"), 180.f, 118.f, 125.f, 18.f, 252.f, 1200, 1600);
		Still(TEXT("head_back"), 180.f, T(TEXT("eyes"), 161.f) - 14.f, T(TEXT("eyes"), 161.f) - 4.f, 14.f, 62.f, 1440, 1800);
		Still(TEXT("full_rear34"), 145.f, 118.f, 150.f, 24.f, 245.f, 1200, 1600);
		// and the hair beside his face and over his shoulders
		Still(TEXT("face_34"), 32.f, T(TEXT("eyes"), 161.f) - 5.f, T(TEXT("eyes"), 161.f) - 1.5f, 14.f, 50.f, 1440, 1800);
		Still(TEXT("face_side"), 90.f, T(TEXT("eyes"), 161.f) - 5.f, T(TEXT("eyes"), 161.f) - 1.5f, 14.f, 50.f, 1440, 1800);
		Still(TEXT("turn_left"), 90.f, 118.f, 125.f, 18.f, 252.f, 1200, 1600);
	}
	if (bAll || Set == TEXT("motion"))
	{
		Seq(TEXT("idle_front34"), 30.f, 115.f, 130.f, 30.f, 800.f, Idle, 90);
		Seq(TEXT("idle_back34"), 150.f, 115.f, 130.f, 30.f, 800.f, Idle, 60);
		Seq(TEXT("walk_side"), 90.f, 115.f, 125.f, 30.f, 820.f, Walk, 64);
		Seq(TEXT("walk_front34"), 25.f, 115.f, 130.f, 30.f, 820.f, Walk, 64);
		Seq(TEXT("walk_back"), 180.f, 115.f, 130.f, 30.f, 820.f, Walk, 64);
		Seq(TEXT("idle_shoulders"), 60.f, 150.f, 165.f, 22.f, 300.f, Idle, 45);
		Seq(TEXT("walk_shoulders"), 120.f, 145.f, 165.f, 26.f, 320.f, Walk, 48);
	}
	if (bAll || Set == TEXT("outdoor"))
	{
		// The game camera: an arm of 420 cm from a pivot 160 cm over his feet, looking a little down, field of view 80.
		Seq(TEXT("game_behind"), 165.f, 160.f, 160.f + 420.f * 0.17f, 80.f, 420.f, Idle, 1, true);
		Seq(TEXT("game_front"), 20.f, 120.f, 165.f, 80.f, 600.f, Idle, 1, true);
		Seq(TEXT("game_far"), 35.f, 110.f, 170.f, 80.f, 1500.f, Idle, 1, true);
		Seq(TEXT("game_walk"), 70.f, 110.f, 165.f, 60.f, 900.f, Walk, 48, true);
	}
}

void AWWLookdevDirector::PlaceCamera(const FShot& Shot)
{
	if (!Camera)
	{
		return;
	}
	const float A = FMath::DegreesToRadians(Shot.Yaw);
	// The figure faces +X; his left is -Y.
	const FVector Dir(FMath::Cos(A), -FMath::Sin(A), 0.f);
	const FVector Target(Shot.Forward, 0.f, Shot.LookAt);
	FVector Eye = Dir * Shot.Distance + FVector(Shot.Forward, 0.f, 0.f);
	Eye.Z = Shot.CameraAt;
	Camera->SetActorLocationAndRotation(Eye, (Target - Eye).Rotation());
	Camera->GetCameraComponent()->SetFieldOfView(Shot.FOV);
	if (KeyLight && T(TEXT("keyfixed"), 0.f) < 0.5f)
	{
		// The key turns with the camera, as in a studio where the figure turns in front of fixed lights (the way the
		// sheet's four panels were lit): fixed in the world, every back view was lit by the fill alone.
		KeyLight->SetActorRotation(FRotator(-T(TEXT("keypitch"), 35.f), T(TEXT("keyyaw"), 215.f) - Shot.Yaw, 0.f));
	}
	if (Bounce)
	{
		FRotator R = (Target - Eye).Rotation();
		R.Pitch = T(TEXT("bouncepitch"), 55.f);
		Bounce->SetActorRotation(R);
	}
	if (Fill)
	{
		// From just above the lens, the way the camera looks.
		FRotator R = (Target - Eye).Rotation();
		R.Pitch = -T(TEXT("fillpitch"), 14.f);
		R.Yaw += T(TEXT("fillyaw"), -12.f);
		Fill->SetActorRotation(R);
	}
}

void AWWLookdevDirector::StartShot()
{
	const FShot& Shot = Shots[Current];
	if (Shot.bOutdoor && !bOutdoorBuilt)
	{
		BuildOutdoor();
	}
	Clip = Shot.Anim.IsEmpty() ? nullptr : LoadQuiet<UAnimSequence>(Shot.Anim);
	if (!Shot.Anim.IsEmpty() && !Clip)
	{
		UE_LOG(LogArcane, Error, TEXT("Lookdev: animation %s not found; shot %s stands in the idle's first pose."), *Shot.Anim, *Shot.Name);
	}
	if (Figure)
	{
		// Without a clip: the idle's first pose (relaxed arms), not the bind pose.
		Figure->Hold(Clip ? Clip.Get() : LoadQuiet<UAnimSequence>(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle")), Shot.AnimStart);
	}
	PlaceCamera(Shot);
	Frame = 0;
	Timer = 0.f;
}

void AWWLookdevDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Folder.IsEmpty())
	{
		return;
	}
	if (QuitIn >= 0)
	{
		if (QuitIn-- == 0)
		{
			UE_LOG(LogArcane, Log, TEXT("Lookdev: done"));
			if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0)) { PC->ConsoleCommand(TEXT("quit")); }
		}
		return;
	}
	if (Current < 0 || GIsHighResScreenshot)
	{
		if (Current < 0)
		{
			Timer += DeltaSeconds;
			if (Timer < 3.f) { return; }   // the first frames compile shaders and fill the Lumen scene
			Current = 0;
			StartShot();
		}
		return;
	}
	Timer += DeltaSeconds;
	const FShot& Shot = Shots[Current];
	if (Timer < Shot.Settle)
	{
		return;
	}
	if (Shot.Frames > 0)
	{
		// One picture a tick, the animation stepped by 1/Fps each time (the pose does not depend on the frame rate).
		if (Frame > 0 || Timer >= Shot.Settle)
		{
			if (Frame < Shot.Frames)
			{
				if (Figure) { Figure->Hold(Clip, Shot.AnimStart + Frame / Shot.Fps); }
				const FString File = Shot.Frames == 1 ? FPaths::Combine(Folder, Shot.Name + TEXT(".png"))
					: FPaths::Combine(Folder, Shot.Name, FString::Printf(TEXT("f_%03d.png"), Frame));
				FScreenshotRequest::RequestScreenshot(File, false, false);
				++Frame;
				return;
			}
		}
	}
	else if (Frame == 0)
	{
		const FString File = FPaths::Combine(Folder, Shot.Name + TEXT(".png"));
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
		{
			PC->ConsoleCommand(FString::Printf(TEXT("HighResShot %d filename=%s"), int32(T(TEXT("shotscale"), 2.f)), *File.Replace(TEXT("\\"), TEXT("/"))));
		}
		Frame = 1;
		UE_LOG(LogArcane, Log, TEXT("Lookdev: %s"), *File);
		return;
	}
	++Current;
	if (!Shots.IsValidIndex(Current))
	{
		QuitIn = 30;   // let the last pictures reach the disk
		return;
	}
	StartShot();
}

void AWWLookdevDirector::WriteReport()
{
	FString Text = FString::Printf(TEXT("Lookdev of %s\n"), *Who);
	if (Figure)
	{
		for (const FString& P : Figure->GetParts()) { Text += P + TEXT("\n"); }
	}
	FFileHelper::SaveStringToFile(Text, *FPaths::Combine(Folder, TEXT("parts.txt")));
	// What Tools/Character/lookdev_crop.py cuts each still to, and which shots are frame sequences.
	FString Csv = TEXT("name,width,height,frames,fps\n");
	for (const FShot& S : Shots)
	{
		Csv += FString::Printf(TEXT("%s,%d,%d,%d,%.0f\n"), *S.Name, S.Width, S.Height, S.Frames, S.Fps);
	}
	FFileHelper::SaveStringToFile(Csv, *FPaths::Combine(Folder, TEXT("shots.csv")));
}
