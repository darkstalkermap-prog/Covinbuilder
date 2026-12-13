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
#include "GroomAsset.h"
#include "GroomBindingAsset.h"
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

UGroomComponent* AWWLookdevFigure::WearGroom(const FString& Folder, const FString& Name, const FLinearColor& Colour, const FString& Note,
	float RootDark, float TipLight)
{
	UGroomAsset* Asset = LoadQuiet<UGroomAsset>(FString::Printf(TEXT("%s/%s/%s"), GWizardsDir, *Folder, *Name));
	if (!Asset || !Body->GetSkeletalMeshAsset())
	{
		return nullptr;
	}
	UGroomComponent* G = NewObject<UGroomComponent>(this, *Name);
	G->SetupAttachment(Body, TEXT("head"));
	// The strands were written where his head is in the bind pose (the body's own space): undo the head bone's place so
	// they sit there in the bind pose and turn with the head from it. -WWGroomFix=pitch,yaw,roll fixes the importer's axes.
	const FReferenceSkeleton& Ref = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	FTransform HeadCS = FTransform::Identity;
	for (int32 B = Ref.FindBoneIndex(TEXT("head")); B != INDEX_NONE; B = Ref.GetParentIndex(B))
	{
		HeadCS = HeadCS * Ref.GetRefBonePose()[B];
	}
	FString FixText;
	FRotator Fix = FRotator::ZeroRotator;
	if (FParse::Value(FCommandLine::Get(), TEXT("WWGroomFix="), FixText))
	{
		TArray<FString> V;
		FixText.ParseIntoArray(V, TEXT(","));
		if (V.Num() >= 3) { Fix = FRotator(FCString::Atof(*V[0]), FCString::Atof(*V[1]), FCString::Atof(*V[2])); }
	}
	G->SetRelativeTransform(FTransform(Fix) * HeadCS.Inverse());
	G->SetGroomAsset(Asset);
	if (UMaterialInterface* M = LoadQuiet<UMaterialInterface>(FString::Printf(TEXT("%s/M_WW_HairStrands"), GMatDir)))
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(M, G);
		MID->SetVectorParameterValue(TEXT("HairColor"), Colour);
		MID->SetScalarParameterValue(TEXT("RootDark"), RootDark);
		MID->SetScalarParameterValue(TEXT("TipLight"), TipLight);
		G->SetMaterial(0, MID);
	}
	G->RegisterComponent();
	AddInstanceComponent(G);
	Grooms.Add(G);
	G->UpdateBounds();
	UE_LOG(LogArcane, Log, TEXT("Lookdev groom %s: bounds centre %s extent %s; head at %s"), *Name, *G->Bounds.Origin.ToString(),
		*G->Bounds.BoxExtent.ToString(), *Body->GetSocketLocation(TEXT("head")).ToString());
	Parts.Add(FString::Printf(TEXT("new: %s (%s, strands)"), *Name, *Note));
	return G;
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

	// Body and face: the game's own sliders (MakeHuman morph targets) and painted skin.
	FWWLook L;
	L.Skin = 3;              // old_caucasian_male
	L.Tone = 0.f;
	L.Eyes = 2;              // grey
	L.Hair = 0;              // long (replaced below by his own wavy hair when it is installed)
	L.HairColour = 8;        // grey
	L.Beard = 1;             // full (replaced below by his own braided beard)
	L.BeardColour = 9;       // white
	L.Values[1] = 1.0f;      // age: old
	L.Values[2] = -0.45f;    // weight: lean
	L.Values[3] = -0.15f;    // muscle: a little soft
	L.Values[4] = 0.25f;     // long limbs
	L.Values[6] = 1.0f;      // weathered face
	L.Values[7] = 0.15f;     // head shape: squarer
	L.Values[8] = 0.5f;      // long face
	L.Values[9] = -0.1f;     // nose a little narrow
	L.Values[10] = 0.35f;    // nose long
	L.Values[11] = 0.3f;     // nose bridge: hooked
	L.Values[12] = 0.15f;    // chin
	L.Values[13] = -0.1f;    // jaw a little narrow
	L.Values[14] = 0.5f;     // cheekbones high
	L.Values[15] = -0.55f;   // cheeks hollow
	L.Values[16] = -0.1f;    // eyes
	L.Values[17] = -0.1f;    // brows low
	L.Values[18] = -0.45f;   // lips thin
	L.Values[20] = 0.15f;    // ears

	// Strand hair and beard when the grooms are installed (-WWNoGroom: the cards instead); the braid, bead and tassel stay meshes.
	const bool bGroom = !FParse::Param(FCommandLine::Get(), TEXT("WWNoGroom"));
	// Colours measured off the portrait against the v4b render (sRGB medians: hair beside the face 0.32 / 0.27 / 0.24 there,
	// 0.43 / 0.41 / 0.38 here; beard 0.63 / 0.57 / 0.52 there, 0.71 / 0.67 / 0.62 here): darker, browner grey.
	// The head hair darkens to its roots and lightens along its lengths: beside his face, near the roots and under the
	// brim, it is the portrait's dark brown-grey; behind, his lengths are the sheet's lit silver-grey (sRGB 0.45 / 0.42 /
	// 0.39 there, 0.35 / 0.31 / 0.27 in the v5a render with one brown tone for all of it).
	// (lengths lit 1.3 times the tone were cream from behind, sRGB median 0.37 against the sheet's 0.29: 1.1; roots at 0.6 left a
	// dark band under the brim where the sheet's hair is lit: 0.75)
	// -WWGroomOld for the old colours.
	const bool bOldGroom = FParse::Param(FCommandLine::Get(), TEXT("WWGroomOld"));
	const FLinearColor HairTone = bOldGroom ? FLinearColor(0.25f, 0.23f, 0.21f) : FLinearColor(0.175f, 0.155f, 0.138f);
	// (beard at 0.36 / 0.29 / 0.245 rendered sRGB 149 / 131 / 116 beside the portrait's 160 / 144 / 133: lighter, less yellow)
	const FLinearColor BeardTone = bOldGroom ? FLinearColor(0.46f, 0.40f, 0.355f) : FLinearColor(0.42f, 0.355f, 0.325f);
	UGroomComponent* HairStrands = bGroom ? WearGroom(TEXT("Ashroad"), TEXT("GR_Ashroad_Hair"), HairTone, TEXT("long wavy grey hair"),
		bOldGroom ? 0.8f : 0.75f, bOldGroom ? 1.f : 1.1f) : nullptr;
	UGroomComponent* BeardStrands = bGroom ? WearGroom(TEXT("Ashroad"), TEXT("GR_Ashroad_Beard"), BeardTone, TEXT("full grey beard")) : nullptr;
	// -WWBeardMix=darker,lighter: another mix of darker and lighter beard hairs than the material's 0.84..1.18 (0.70 made
	// the beard no less even, and darkened his brows, which are strands of the beard's groom: they faded into the skin)
	FString BeardMixText;
	if (BeardStrands && FParse::Value(FCommandLine::Get(), TEXT("WWBeardMix="), BeardMixText))
	{
		float Darker = 0.84f, Lighter = 1.18f;
		{
			TArray<FString> V;
			BeardMixText.ParseIntoArray(V, TEXT(","));
			if (V.Num() >= 2) { Darker = FCString::Atof(*V[0]); Lighter = FCString::Atof(*V[1]); }
		}
		if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(BeardStrands->GetMaterial(0)))
		{
			MID->SetScalarParameterValue(TEXT("Darker"), Darker);
			MID->SetScalarParameterValue(TEXT("Lighter"), Lighter);
		}
	}
	// His moustache, a groom of its own (Tools/Character/build_ashroad.py build_moustache): the portrait's is darker and warmer
	// than the beard (sRGB 136 / 113 / 101 against 155 / 134 / 122 under the lip; in the beard's tone it rendered 171 / 155 / 146).
	// -WWMoustacheTone=r,g,b,rootdark to try others.
	// (0.34, 0.28, 0.25 rendered as bright as the beard, a cream band: the portrait's is a fifth darker than its beard)
	// (0.27, 0.215, 0.19: once the beard was filled in, as light as the beard; the portrait's is a touch darker)
	// (0.25, 0.20, 0.177: still 0.95 of the beard's brightness, the portrait's is 0.79; 0.215, 0.172, 0.152 was 0.88 of it,
	// and with its own light, Ambient below, as bright as the beard)
	FLinearColor MoustacheTone(0.195f, 0.156f, 0.138f);
	float MoustacheRoot = 1.0f;       // (0.75: its roots under the nose read as a dark fringe on the skin; they lie in the nose's shadow)
	FString MousText;
	if (FParse::Value(FCommandLine::Get(), TEXT("WWMoustacheTone="), MousText))
	{
		TArray<FString> V;
		MousText.ParseIntoArray(V, TEXT(","));
		if (V.Num() >= 3) { MoustacheTone = FLinearColor(FCString::Atof(*V[0]), FCString::Atof(*V[1]), FCString::Atof(*V[2])); }
		if (V.Num() >= 4) { MoustacheRoot = FCString::Atof(*V[3]); }
	}
	UGroomComponent* MoustacheStrands = BeardStrands ? WearGroom(TEXT("Ashroad"), TEXT("GR_Ashroad_Moustache"), MoustacheTone,
		TEXT("grey moustache over the upper lip"), MoustacheRoot, 1.f) : nullptr;
	// salt and pepper: the portrait's moustache mixes dark grey and near-white hairs (one even tone read as felt);
	// -WWMoustacheMix=darker,lighter
	if (MoustacheStrands)
	{
		float Darker = 0.55f, Lighter = 1.40f;
		FString MixText;
		if (FParse::Value(FCommandLine::Get(), TEXT("WWMoustacheMix="), MixText))
		{
			TArray<FString> V;
			MixText.ParseIntoArray(V, TEXT(","));
			if (V.Num() >= 2) { Darker = FCString::Atof(*V[0]); Lighter = FCString::Atof(*V[1]); }
		}
		if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(MoustacheStrands->GetMaterial(0)))
		{
			MID->SetScalarParameterValue(TEXT("Darker"), Darker);
			MID->SetScalarParameterValue(TEXT("Lighter"), Lighter);
			// pale hair passes light on through itself: at the material's 0.65 the hairs under his left nostril, in the
			// nose's shadow, read as a sooty patch (30 % darker than their mirror). -WWMoustacheScatter=s
			float Scatter = 0.85f;
			FString ScText;
			if (FParse::Value(FCommandLine::Get(), TEXT("WWMoustacheScatter="), ScText)) { Scatter = FCString::Atof(*ScText); }
			MID->SetScalarParameterValue(TEXT("Scatter"), Scatter);
			// and a little light of its own (the material's Ambient): in the nose's shade its hairs went a charcoal-blue
			// smudge, lopsided under one nostril, where the portrait's are a warm grey. -WWMoustacheAmbient=a
			float Ambient = 0.35f;
			FParse::Value(FCommandLine::Get(), TEXT("WWMoustacheAmbient="), Ambient);
			MID->SetScalarParameterValue(TEXT("Ambient"), Ambient);
		}
	}
	USkeletalMeshComponent* OwnHair = HairStrands ? nullptr : WearNew(TEXT("Ashroad"), TEXT("SKM_Ashroad_Hair"), TEXT("long wavy grey hair"));
	USkeletalMeshComponent* OwnBeard = BeardStrands ? WearNew(TEXT("Ashroad"), TEXT("SKM_Ashroad_Braid"), TEXT("one braid, a wooden bead and the loose ends"))
		: WearNew(TEXT("Ashroad"), TEXT("SKM_Ashroad_Beard"), TEXT("silver beard with one braid and a wooden bead"));
	if (OwnHair || HairStrands) { L.Hair = -1; }
	if (OwnBeard || BeardStrands) { L.Beard = -1; }
	// -WWHideBeard: beard, moustache and brows hidden (to see the lips and chin under them; the braid too)
	if (FParse::Param(FCommandLine::Get(), TEXT("WWHideBeard")))
	{
		if (BeardStrands) { BeardStrands->SetVisibility(false); }
		if (MoustacheStrands) { MoustacheStrands->SetVisibility(false); }
		if (OwnBeard) { OwnBeard->SetVisibility(false); }
	}
	// -WWOnlyMoustache: the moustache alone on his skin (beard, brows, braid and head hair hidden)
	if (FParse::Param(FCommandLine::Get(), TEXT("WWOnlyMoustache")))
	{
		if (BeardStrands) { BeardStrands->SetVisibility(false); }
		if (OwnBeard) { OwnBeard->SetVisibility(false); }
		if (HairStrands) { HairStrands->SetVisibility(false); }
		if (OwnHair) { OwnHair->SetVisibility(false); }
	}
	// -WWHideHair: his head hair hidden (to see the face's profile from the side)
	if (FParse::Param(FCommandLine::Get(), TEXT("WWHideHair")))
	{
		if (HairStrands) { HairStrands->SetVisibility(false); }
		if (OwnHair) { OwnHair->SetVisibility(false); }
	}
	// His own copy of the human body (Tools/Character/build_ashroad_body.py): the game body's morphs with the hands mended
	// (its old-age morph tore the skin at the knuckles) and one more morph, AshroadFace, the portrait's face beyond the
	// sliders; no card brows (his are strands in the beard groom). -WWGameBody: the game's body instead.
	const bool bOwnBody = !FParse::Param(FCommandLine::Get(), TEXT("WWGameBody"))
		&& Dresser->UseBody(LoadQuiet<USkeletalMesh>(FString::Printf(TEXT("%s/Ashroad/SKM_Ashroad_Body"), GWizardsDir)));
	Dresser->ApplyLook(L);
	if (bOwnBody)
	{
		Body->SetMorphTarget(TEXT("AshroadFace"), 1.f);
	}
	// His long hair bound to his own body (GB_Ashroad_Hair, Content/Python/ww_wizards.py bind_groom): on the head bone alone
	// the lengths lying over his hood swung out behind it whenever his head turned against his shoulders (a level bar of hair
	// behind his neck in the walk). Bound, each strand point follows the skin near it. -WWGroomHead for the head bone.
	if (HairStrands && bOwnBody && !FParse::Param(FCommandLine::Get(), TEXT("WWGroomHead")))
	{
		UGroomBindingAsset* Binding = LoadQuiet<UGroomBindingAsset>(FString::Printf(TEXT("%s/Ashroad/GB_Ashroad_Hair"), GWizardsDir));
		if (Binding && Binding->GetTargetSkeletalMesh() == Body->GetSkeletalMeshAsset())
		{
			HairStrands->AttachToComponent(Body, FAttachmentTransformRules::KeepRelativeTransform, NAME_None);
			// the strands are in the body's own space: no head offset (the -WWGroomFix turn is kept)
			FRotator Fix = FRotator::ZeroRotator;
			FString FixText;
			if (FParse::Value(FCommandLine::Get(), TEXT("WWGroomFix="), FixText))
			{
				TArray<FString> V;
				FixText.ParseIntoArray(V, TEXT(","));
				if (V.Num() >= 3) { Fix = FRotator(FCString::Atof(*V[0]), FCString::Atof(*V[1]), FCString::Atof(*V[2])); }
			}
			HairStrands->SetRelativeTransform(FTransform(Fix));
			HairStrands->SetBindingAsset(Binding);
			UE_LOG(LogArcane, Log, TEXT("Lookdev groom GR_Ashroad_Hair bound to %s (%d RBF points)"), *Body->GetSkeletalMeshAsset()->GetName(),
				Binding->GetNumInterpolationPoints());
			Parts.Add(TEXT("new: his hair bound to his skin (roots follow the scalp, lengths his back and shoulders)"));
		}
		else
		{
			UE_LOG(LogArcane, Warning, TEXT("Lookdev: no binding for his hair (%s): it stays on the head bone"), Binding ? TEXT("other body") : TEXT("not imported"));
		}
	}
	// His skin: with his own body, his own skin picture (Tools/Character/face_paint.py: the face painted from the portrait,
	// wrinkles, spots and ruddiness; the rest of the stock skin re-toned to it) and eyes (Tools/Character/eye_tint.py: pale
	// grey-blue, duller whites). Else the stock old skin tinted paler and less ruddy.
	UTexture* OwnSkin = bOwnBody ? LoadQuiet<UTexture>(FString::Printf(TEXT("%s/Ashroad/T_Ashroad_Skin_D"), GWizardsDir)) : nullptr;
	UTexture* OwnEyes = bOwnBody ? LoadQuiet<UTexture>(FString::Printf(TEXT("%s/Ashroad/T_Ashroad_Eye_D"), GWizardsDir)) : nullptr;
	UTexture* OwnRelief = OwnSkin ? LoadQuiet<UTexture>(FString::Printf(TEXT("%s/Ashroad/T_Ashroad_Skin_N"), GWizardsDir)) : nullptr;
	for (int32 I = 0; I < Body->GetNumMaterials(); ++I)
	{
		UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Body->GetMaterial(I));
		if (MID && MID->GetMaterial() && MID->GetMaterial()->GetName().Contains(TEXT("Skin")))
		{
			if (OwnSkin)
			{
				// the tone is in the picture
				MID->SetTextureParameterValue(TEXT("SkinTexture"), OwnSkin);
				if (OwnRelief) { MID->SetTextureParameterValue(TEXT("SkinNormal"), OwnRelief); }
				// (at 1 his face rendered as bright as his beard in the face stills, where the portrait's lit cheek is 0.68 of
				// it in linear light: 0.8)
				float G = 0.8f;
				FParse::Value(FCommandLine::Get(), TEXT("WWSkinGain="), G);
				MID->SetVectorParameterValue(TEXT("SkinTint"), FLinearColor(G, G, G));
			}
			else
			{
				// weathered and a little ruddy (measured off the portrait: linear G/R 0.48, B/R 0.35, the face 0.36 of the
				// beard's brightness; at 0.80 / 0.88 / 1.10 it read orange, twice as bright against the beard)
				MID->SetVectorParameterValue(TEXT("SkinTint"), FLinearColor(0.42f, 0.56f, 0.84f));
			}
			MID->SetVectorParameterValue(TEXT("SubsurfaceTint"), FLinearColor(0.62f, 0.40f, 0.36f));
		}
		else if (OwnEyes && MID && MID->GetMaterial() && MID->GetMaterial()->GetName().Contains(TEXT("Eye")))
		{
			MID->SetTextureParameterValue(TEXT("EyeTexture"), OwnEyes);
		}
		else if (bOwnBody && Body->GetMaterialSlotNames().IsValidIndex(I) && Body->GetMaterialSlotNames()[I].ToString().Contains(TEXT("Lash")))
		{
			// an old man's lashes are pale and sparse: the stock near-black lashes read as mascara round his pale eyes
			// (at 0.16 / 0.14 / 0.12 they were still a row of black spikes in the shade of his brow: grey like his brows)
			UMaterialInstanceDynamic* LM = Body->CreateDynamicMaterialInstance(I);
			if (LM) { LM->SetVectorParameterValue(TEXT("HairColor"), FLinearColor(0.62f, 0.57f, 0.52f)); }
		}
	}
	if (OwnSkin) { Parts.Add(TEXT("added: his skin picture, the face painted from his portrait (wrinkles, spots, ruddy tone), the rest re-toned to match")); }
	if (OwnEyes) { Parts.Add(TEXT("added: his eyes, pale grey-blue with duller whites (from the game's grey eyes)")); }
	Parts.Insert(TEXT("reused: human body (old caucasian male skin, grey eyes; sliders age, lean, long face, hollow cheeks, hooked nose, thin lips, weathered)"), 0);
	if (bOwnBody)
	{
		Parts.Insert(TEXT("added: his own copy of the body (hands mended at the knuckles; face morph toward the portrait: heavy brow ridge, open eyes under heavy lids, shorter nose, hollow temples)"), 1);
	}
	if (!OwnHair && !HairStrands) { Parts.Add(TEXT("reused: hair Long, grey")); }
	if (!OwnBeard) { Parts.Add(TEXT("reused: beard Full, white")); }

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
		Parts.Add(FString::Printf(TEXT("reused: %s (%s)"), ANSI_TO_TCHAR(GPatterns[Pattern].Name), Note));
		return G;
	};
	const FLinearColor Ochre(0.22f, 0.145f, 0.075f);  // dull ochre, as sampled off the sheet's cuff patches
	// The outfit generated from his sheet (Tools/Character/fit_outfit.py): mantle, robe, hat, gear and boots painted with the
	// sheet itself. -WWOldOutfit: the game's patterns instead.
	const bool bSheetOutfit = !FParse::Param(FCommandLine::Get(), TEXT("WWOldOutfit"))
		&& LoadQuiet<USkeletalMesh>(FString::Printf(TEXT("%s/Ashroad/SKM_Ashroad_Robes"), GWizardsDir)) != nullptr;
	if (bSheetOutfit)
	{
		WearNew(TEXT("Ashroad"), TEXT("SKM_Ashroad_Robes"), TEXT("charcoal mantle with long front drapes and hood fold, light grey robe and sleeves, layered ragged skirts, "
			"ochre patches and stitching, belt, pouch and drawstring bag; generated from the sheet, painted with it"));
		WearNew(TEXT("Ashroad"), TEXT("SKM_Ashroad_OBoots"), TEXT("worn brown leather boots; from the sheet"));
		// Under the robe: dark wool trousers (a long stride shows legs, not bare skin); Width, Gathered.
		Put(Trousers, Wool(Col(0.075f, 0.070f, 0.062f)), { 0.45f, 1.f }, 0.7f, TEXT("dark wool trousers gathered into the boots"));
		if (USkeletalMeshComponent* Hat = WearNew(TEXT("Ashroad"), TEXT("SKM_Ashroad_OHat"), TEXT("crooked charcoal felt hat with braided cord; from the sheet")))
		{
			const float Top = 178.f;
			// The portrait and the sheet wear it low, the brim just over the brows (fitted where the generated figure wore
			// it, about twice as much forehead showed): lowered by Drop cm and grown by Grow about its band (-WWHatDrop=,
			// -WWHatGrow= to try others), so it sits round the wider brow instead of cutting into it.
			float Drop = 0.f, Grow = 1.f;
			FParse::Value(FCommandLine::Get(), TEXT("WWHatDrop="), Drop);
			FParse::Value(FCommandLine::Get(), TEXT("WWHatGrow="), Grow);
			const float Band = 168.f;
			const float S = Dresser->GetHeadScale() * Grow;
			Hat->SetRelativeScale3D(FVector(S));
			Hat->SetRelativeLocation(FVector(0.f, 0.f, (Top - Dresser->GetHeadDrop()) - Top * Dresser->GetHeadScale() + Band * (1.f - Grow) - Drop));
		}
		// Trying the painted pieces' look without importing again: -WWOutfitBright=, -WWOutfitSat=, -WWOutfitTint=r,g,b,
		// -WWOutfitFuzz= set those parameters on each worn sheet piece.
		{
			float Bright = -1.f, Sat = -1.f, Fuzz = -1.f;
			FString TintText;
			FParse::Value(FCommandLine::Get(), TEXT("WWOutfitBright="), Bright);
			FParse::Value(FCommandLine::Get(), TEXT("WWOutfitSat="), Sat);
			FParse::Value(FCommandLine::Get(), TEXT("WWOutfitFuzz="), Fuzz);
			FParse::Value(FCommandLine::Get(), TEXT("WWOutfitTint="), TintText);
			TArray<FString> TV;
			TintText.ParseIntoArray(TV, TEXT(","));
			if (Bright >= 0.f || Sat >= 0.f || Fuzz >= 0.f || TV.Num() >= 3)
			{
				for (USkeletalMeshComponent* C : Extras)
				{
					if (!C || !C->GetName().Contains(TEXT("SKM_Ashroad_O")) && !C->GetName().Contains(TEXT("SKM_Ashroad_Robes")))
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
	if (FParse::Value(FCommandLine::Get(), TEXT("WWLookdevTune="), TuneText))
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
