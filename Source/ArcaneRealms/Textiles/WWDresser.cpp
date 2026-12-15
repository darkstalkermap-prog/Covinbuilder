// Arcane Realms: The Worldweaver
#include "Textiles/WWDresser.h"

#include "ArcaneRealms.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Game/WWAssets.h"
#include "GroomAsset.h"
#include "GroomBindingAsset.h"
#include "GroomComponent.h"
#include "HAL/FileManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"

namespace
{
	const TCHAR* GHumanDir = TEXT("/Game/ArcaneRealms/Characters/Human");
	const TCHAR* GGarmentDir = TEXT("/Game/ArcaneRealms/Characters/Garments");
	const TCHAR* GWizardsDir = TEXT("/Game/ArcaneRealms/Characters/Wizards");
	const TCHAR* GCharMatDir = TEXT("/Game/ArcaneRealms/Materials/Character");
	const FName GAshroad(TEXT("Ashroad"));
	// His look's skin and eyes (old caucasian male, grey): while the look keeps them, his own painted skin and eyes stand in.
	const int32 GAshroadSkin = 3;
	const int32 GAshroadEyes = 2;

	template <typename T>
	T* LoadAsset(const FString& Path)
	{
		const FString Name = FPaths::GetBaseFilename(Path);
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("%s.%s"), *Path, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	UTexture2D* HumanTexture(const FString& Name)
	{
		return LoadAsset<UTexture2D>(FString::Printf(TEXT("%s/Textures/%s"), GHumanDir, *Name));
	}

	FString CamelFromKey(const FString& Key)
	{
		// young_caucasian_male -> YoungCaucasianMale
		TArray<FString> Parts;
		Key.ParseIntoArray(Parts, TEXT("_"));
		FString Out;
		for (FString& P : Parts)
		{
			Out += P.Left(1).ToUpper() + P.Mid(1);
		}
		return Out;
	}

	bool NameHas(const UMaterialInterface* M, const TCHAR* Word)
	{
		return M && M->GetName().Contains(Word);
	}
}

// ------------------------------------------------------------------ look

const TArray<FWWLook::FSlider>& FWWLook::Sliders()
{
	static const TArray<FSlider> List = {
		{ TEXT("Body form"), TEXT("Feminine"), TEXT(""), TEXT("curved"), TEXT("straight") },
		{ TEXT("Age"), TEXT("Older"), TEXT("Younger"), TEXT("older"), TEXT("younger") },
		{ TEXT("Weight"), TEXT("Heavy"), TEXT("Slim"), TEXT("heavier"), TEXT("slimmer") },
		{ TEXT("Muscle"), TEXT("Muscular"), TEXT("Soft"), TEXT("muscular"), TEXT("soft") },
		{ TEXT("Long limbs"), TEXT("LongLimbed"), TEXT(""), TEXT("long"), TEXT("average") },
		{ TEXT("Chest"), TEXT("Bust"), TEXT(""), TEXT("fuller"), TEXT("flat") },
		{ TEXT("Weathered face"), TEXT("FaceAged"), TEXT(""), TEXT("lined"), TEXT("smooth") },
		{ TEXT("Head shape"), TEXT("HeadSquare"), TEXT("HeadRound"), TEXT("square"), TEXT("round") },
		{ TEXT("Long face"), TEXT("HeadOval"), TEXT(""), TEXT("long"), TEXT("average") },
		{ TEXT("Nose width"), TEXT("NoseWide"), TEXT("NoseNarrow"), TEXT("wide"), TEXT("narrow") },
		{ TEXT("Nose length"), TEXT("NoseLong"), TEXT("NoseShort"), TEXT("long"), TEXT("short") },
		{ TEXT("Nose bridge"), TEXT("NoseHump"), TEXT("NoseUp"), TEXT("hooked"), TEXT("upturned") },
		{ TEXT("Chin"), TEXT("ChinProminent"), TEXT("ChinReceding"), TEXT("strong"), TEXT("soft") },
		{ TEXT("Jaw"), TEXT("JawWide"), TEXT("JawNarrow"), TEXT("wide"), TEXT("narrow") },
		{ TEXT("Cheekbones"), TEXT("CheekBones"), TEXT(""), TEXT("high"), TEXT("average") },
		{ TEXT("Cheeks"), TEXT("CheeksFull"), TEXT("CheeksHollow"), TEXT("full"), TEXT("hollow") },
		{ TEXT("Eyes"), TEXT("EyesLarge"), TEXT("EyesSmall"), TEXT("large"), TEXT("small") },
		{ TEXT("Brows"), TEXT("BrowsHigh"), TEXT("BrowsLow"), TEXT("high"), TEXT("low") },
		{ TEXT("Lips"), TEXT("LipsFull"), TEXT("LipsThin"), TEXT("full"), TEXT("thin") },
		{ TEXT("Mouth"), TEXT("MouthWide"), TEXT("MouthNarrow"), TEXT("wide"), TEXT("narrow") },
		{ TEXT("Ears"), TEXT("EarsLarge"), TEXT("EarsSmall"), TEXT("large"), TEXT("small") },
		{ TEXT("Pointed ears"), TEXT("EarsPointed"), TEXT(""), TEXT("pointed"), TEXT("round") },
	};
	return List;
}

const TArray<FString>& FWWLook::SkinNames()
{
	// The texture each tone is painted from (MakeHuman skins, CC0); the names describe the skin only.
	static const TArray<FString> List = { TEXT("young_caucasian_female"), TEXT("young_caucasian_male"), TEXT("old_caucasian_female"),
		TEXT("old_caucasian_male"), TEXT("young_african_female"), TEXT("young_african_male"), TEXT("old_african_male") };
	return List;
}

const TArray<FString>& FWWLook::EyeNames()
{
	static const TArray<FString> List = { TEXT("Brown"), TEXT("Brownlight"), TEXT("Grey"), TEXT("Green"), TEXT("Bluegreen"),
		TEXT("Blue"), TEXT("Lightblue"), TEXT("Deepblue"), TEXT("Ice") };
	return List;
}

const TArray<FString>& FWWLook::HairNames()
{
	static const TArray<FString> List = { TEXT("Long"), TEXT("Short"), TEXT("Cropped"), TEXT("Ponytail"), TEXT("Braid"), TEXT("Curls"), TEXT("Bob"), TEXT("Mane") };
	return List;
}

const TArray<FString>& FWWLook::BeardNames()
{
	static const TArray<FString> List = { TEXT("Scruffy"), TEXT("Full"), TEXT("Viking"), TEXT("Faun"), TEXT("Moustache") };
	return List;
}

const TArray<FWWLook::FHairColour>& FWWLook::HairColours()
{
	static const TArray<FHairColour> List = {
		{ TEXT("black"), FLinearColor(0.012f, 0.010f, 0.009f) },
		{ TEXT("dark brown"), FLinearColor(0.035f, 0.020f, 0.012f) },
		{ TEXT("chestnut"), FLinearColor(0.10f, 0.045f, 0.020f) },
		{ TEXT("auburn"), FLinearColor(0.16f, 0.045f, 0.018f) },
		{ TEXT("copper"), FLinearColor(0.32f, 0.10f, 0.03f) },
		{ TEXT("golden"), FLinearColor(0.42f, 0.26f, 0.10f) },
		{ TEXT("flaxen"), FLinearColor(0.60f, 0.48f, 0.30f) },
		{ TEXT("ash"), FLinearColor(0.22f, 0.19f, 0.16f) },
		{ TEXT("grey"), FLinearColor(0.38f, 0.37f, 0.36f) },
		{ TEXT("white"), FLinearColor(0.75f, 0.74f, 0.72f) },
		{ TEXT("midnight blue"), FLinearColor(0.015f, 0.02f, 0.08f) },
		{ TEXT("moss green"), FLinearColor(0.05f, 0.10f, 0.03f) },
		{ TEXT("heather violet"), FLinearColor(0.14f, 0.06f, 0.20f) },
	};
	return List;
}

FWWLook::FWWLook()
{
	Values.Init(0.f, Sliders().Num());
}

bool FWWLook::IsSigned(int32 Slider) const
{
	return Sliders().IsValidIndex(Slider) && Sliders()[Slider].Minus[0] != 0;
}

FString FWWLook::ToText() const
{
	FString S = FString::Printf(TEXT("LOOK1 %d %.3f %d %d %d %d %d %d"), Skin, Tone, Eyes, Hair, HairColour, Beard, BeardColour, Values.Num());
	for (float V : Values)
	{
		S += FString::Printf(TEXT(" %.3f"), V);
	}
	return S;
}

bool FWWLook::FromText(const FString& Text)
{
	TArray<FString> T;
	Text.ParseIntoArrayWS(T);
	if (T.Num() < 9 || T[0] != TEXT("LOOK1"))
	{
		return false;
	}
	FWWLook L;
	L.Skin = FMath::Clamp(FCString::Atoi(*T[1]), 0, SkinNames().Num() - 1);
	L.Tone = FMath::Clamp(FCString::Atof(*T[2]), -1.f, 1.f);
	L.Eyes = FMath::Clamp(FCString::Atoi(*T[3]), 0, EyeNames().Num() - 1);
	L.Hair = FMath::Clamp(FCString::Atoi(*T[4]), -1, HairNames().Num() - 1);
	L.HairColour = FMath::Clamp(FCString::Atoi(*T[5]), 0, HairColours().Num() - 1);
	L.Beard = FMath::Clamp(FCString::Atoi(*T[6]), -1, BeardNames().Num() - 1);
	L.BeardColour = FMath::Clamp(FCString::Atoi(*T[7]), 0, HairColours().Num() - 1);
	const int32 N = FCString::Atoi(*T[8]);
	for (int32 I = 0; I < N && I < L.Values.Num() && 9 + I < T.Num(); ++I)
	{
		L.Values[I] = FMath::Clamp(FCString::Atof(*T[9 + I]), -1.f, 1.f);
	}
	*this = L;
	return true;
}

// ------------------------------------------------------------------ dresser

USkeletalMesh* UWWDresserComponent::GarmentMesh(int32 Pattern)
{
	if (Pattern < 0 || Pattern >= WWTextiles::PatternCount)
	{
		return nullptr;
	}
	static TMap<int32, TWeakObjectPtr<USkeletalMesh>> Cache;
	if (TWeakObjectPtr<USkeletalMesh>* Found = Cache.Find(Pattern))
	{
		if (Found->IsValid())
		{
			return Found->Get();
		}
	}
	const WWTextiles::FPatternDef& P = WWTextiles::GPatterns[Pattern];
	USkeletalMesh* Mesh = WWTextiles::IsOwnPiece(Pattern)
		? LoadAsset<USkeletalMesh>(FString::Printf(TEXT("%s/%s/SKM_%s"), GWizardsDir, ANSI_TO_TCHAR(P.Wearer), ANSI_TO_TCHAR(P.Mesh)))
		: LoadAsset<USkeletalMesh>(FString::Printf(TEXT("%s/SKM_Garment_%s"), GGarmentDir, ANSI_TO_TCHAR(P.Mesh)));
	Cache.Add(Pattern, Mesh);
	return Mesh;
}

USkeletalMeshComponent* UWWDresserComponent::MakePart(const TCHAR* Name)
{
	USkeletalMeshComponent* Part = NewObject<USkeletalMeshComponent>(GetOwner(), MakeUniqueObjectName(GetOwner(), USkeletalMeshComponent::StaticClass(), Name));
	Part->SetupAttachment(Body);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCastShadow(true);
	Part->bCastDynamicShadow = true;
	Part->RegisterComponent();
	Part->SetLeaderPoseComponent(Body);
	Part->SetOwnerNoSee(bNoSee);
	GetOwner()->AddInstanceComponent(Part);
	return Part;
}

bool UWWDresserComponent::Init(USkeletalMeshComponent* InBody, bool bDressForm)
{
	Body = InBody;
	bDressFormBody = bDressForm;
	USkeletalMesh* Human = LoadAsset<USkeletalMesh>(FString::Printf(TEXT("%s/SKM_Human_Body"), GHumanDir));
	if (!Body || !Human)
	{
		return false;
	}
	bHuman = true;
	HumanMesh = Human;
	Body->SetSkeletalMeshAsset(Human);
	BindMaterials();
	return true;
}

bool UWWDresserComponent::UseBody(USkeletalMesh* Mesh)
{
	if (!bHuman || !Body || !Mesh)
	{
		return false;
	}
	if (Body->GetSkeletalMeshAsset() != Mesh)
	{
		Body->SetSkeletalMeshAsset(Mesh);
		// Everything worn follows the new body's bones from now on.
		auto Follow = [this](USkeletalMeshComponent* C) { if (C) { C->SetLeaderPoseComponent(Body, true); } };
		Follow(Hair);
		Follow(Beard);
		for (USkeletalMeshComponent* G : Garments) { Follow(G); }
		for (USkeletalMeshComponent* P : NamedParts) { Follow(P); }
	}
	Body->EmptyOverrideMaterials();
	BindMaterials();
	return true;
}

// ------------------------------------------------------------------ named wizards

bool UWWDresserComponent::IsNamedWizard(FName Who)
{
	return Who == GAshroad;
}

bool UWWDresserComponent::HasNamedFiles(FName Who)
{
	FString File;
	if (!IsNamedWizard(Who) || !FPackageName::DoesPackageExist(FString::Printf(TEXT("%s/%s/SKM_%s_Body"), GWizardsDir, *Who.ToString(), *Who.ToString()), &File))
	{
		return false;
	}
	// His files come through Git LFS: a checkout without it holds a pointer of a hundred-odd bytes in place of each. (A cooked game
	// keeps its packages in its own store, where there is no file to measure: there, being there is enough.)
	if (!FPlatformProperties::RequiresCookedData() && IFileManager::Get().FileSize(*File) <= 4096)
	{
		return false;
	}
	// He is built on the game's shared human (its body, skeleton and animations are imported, not committed): without it no one
	// can be dressed, so he is not offered either.
	return FPackageName::DoesPackageExist(FString::Printf(TEXT("%s/SKM_Human_Body"), GHumanDir));
}

bool UWWDresserComponent::NamedLook(FName Who, FWWLook& L)
{
	if (Who != GAshroad)
	{
		return false;
	}
	// Ashroad, from his portrait and sheet: the game's own sliders and painted skin (his own picture stands in for it).
	L = FWWLook();
	L.Skin = GAshroadSkin;   // old_caucasian_male
	L.Tone = 0.f;
	L.Eyes = GAshroadEyes;   // grey
	L.Hair = -1;             // his own long wavy grey hair
	L.HairColour = 8;        // grey (for any hair chosen in the mirror)
	L.Beard = -1;            // his own braided beard and moustache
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
	return true;
}

UGroomComponent* UWWDresserComponent::MakeGroom(const FString& Dir, const TCHAR* Name, const FLinearColor& Colour, float RootDark, float TipLight, const FRotator& Fix)
{
	UGroomAsset* Asset = LoadAsset<UGroomAsset>(FString::Printf(TEXT("%s/%s"), *Dir, Name));
	if (!Asset || !HumanMesh)
	{
		return nullptr;
	}
	UGroomComponent* G = NewObject<UGroomComponent>(GetOwner(), MakeUniqueObjectName(GetOwner(), UGroomComponent::StaticClass(), Name));
	G->SetupAttachment(Body, TEXT("head"));
	// The strands were written where his head is in the bind pose (the body's own space): undo the head bone's place so they
	// sit there in the bind pose and turn with the head from it.
	const FReferenceSkeleton& Ref = HumanMesh->GetRefSkeleton();
	FTransform HeadCS = FTransform::Identity;
	for (int32 B = Ref.FindBoneIndex(TEXT("head")); B != INDEX_NONE; B = Ref.GetParentIndex(B))
	{
		HeadCS = HeadCS * Ref.GetRefBonePose()[B];
	}
	G->SetRelativeTransform(FTransform(Fix) * HeadCS.Inverse());
	G->SetGroomAsset(Asset);
	if (UMaterialInterface* M = LoadAsset<UMaterialInterface>(FString::Printf(TEXT("%s/M_WW_HairStrands"), GCharMatDir)))
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(M, G);
		MID->SetVectorParameterValue(TEXT("HairColor"), Colour);
		MID->SetScalarParameterValue(TEXT("RootDark"), RootDark);
		MID->SetScalarParameterValue(TEXT("TipLight"), TipLight);
		G->SetMaterial(0, MID);
	}
	G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	G->SetOwnerNoSee(bNoSee);
	G->RegisterComponent();
	GetOwner()->AddInstanceComponent(G);
	return G;
}

bool UWWDresserComponent::WearNamed(FName Who, const FWWNamedOptions& O)
{
	if (!bHuman || !Body)
	{
		return false;
	}
	NamedMissing = NAME_None;
	if (Who == Named)
	{
		return true;
	}
	TakeOffNamed();
	if (Who.IsNone())
	{
		return true;
	}
	if (Who != GAshroad)
	{
		return false;
	}
	const FString Dir = FString::Printf(TEXT("%s/Ashroad"), GWizardsDir);
	// His own copy of the human body (Tools/Character/build_ashroad_body.py): the body's morphs with the hands mended and one
	// more morph, AshroadFace (the portrait's face beyond the sliders); no card brows (his are strands, GR_Ashroad_Brows).
	if (O.bOwnBody)
	{
		USkeletalMesh* Own = LoadAsset<USkeletalMesh>(Dir + TEXT("/SKM_Ashroad_Body"));
		if (!Own)
		{
			// Dressed as near him as the game's own pieces go (ApplyLook and Wear stand in for his hair, beard and clothes).
			UE_LOG(LogArcane, Warning, TEXT("Ashroad's files are not installed (%s/SKM_Ashroad_Body): the shared body stands in for him."), *Dir);
			NamedMissing = Who;
			return false;
		}
		UseBody(Own);
		bNamedBody = true;
	}
	Named = Who;

	// Strand hair and beard (the braid, bead and tassel stay a mesh). Colours measured off the portrait and the sheet: the head
	// hair darkens to its roots and lightens along its lengths; the beard lighter and less yellow; the moustache darker and
	// warmer than the beard, a mix of dark and near-white hairs that passes light through and has a little light of its own
	// (in the nose's shade it was a charcoal smudge). docs/TEXTILES.md has how each value was found.
	UGroomComponent* HairStrands = O.bStrands ? MakeGroom(Dir, TEXT("GR_Ashroad_Hair"), FLinearColor(0.175f, 0.155f, 0.138f), 0.75f, 1.1f, O.GroomFix) : nullptr;
	UGroomComponent* BeardStrands = O.bStrands ? MakeGroom(Dir, TEXT("GR_Ashroad_Beard"), FLinearColor(0.42f, 0.355f, 0.325f), 0.8f, 1.f, O.GroomFix) : nullptr;
	UGroomComponent* MoustacheStrands = BeardStrands ? MakeGroom(Dir, TEXT("GR_Ashroad_Moustache"), FLinearColor(0.195f, 0.156f, 0.138f), 1.f, 1.f, O.GroomFix) : nullptr;
	if (MoustacheStrands)
	{
		if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(MoustacheStrands->GetMaterial(0)))
		{
			MID->SetScalarParameterValue(TEXT("Darker"), 0.55f);
			MID->SetScalarParameterValue(TEXT("Lighter"), 1.40f);
			MID->SetScalarParameterValue(TEXT("Scatter"), 0.85f);
			MID->SetScalarParameterValue(TEXT("Ambient"), 0.35f);
		}
	}
	// His brows: strands of their own (GR_Ashroad_Brows; once part of the beard's groom), the beard's colour. They stay when
	// the mirror gives him another beard (his body has no card brows to stand in for them).
	UGroomComponent* BrowStrands = BeardStrands ? MakeGroom(Dir, TEXT("GR_Ashroad_Brows"), FLinearColor(0.42f, 0.355f, 0.325f), 0.8f, 1.f, O.GroomFix) : nullptr;
	NamedGrooms = { HairStrands, BeardStrands, MoustacheStrands, BrowStrands };
	// His long hair bound to his own body (GB_Ashroad_Hair, Content/Python/ww_wizards.py bind_groom): on the head bone alone the
	// lengths over his hood swung out behind it whenever his head turned against his shoulders. Bound, each strand point
	// follows the skin near it.
	if (HairStrands && bNamedBody && O.bBindHair)
	{
		UGroomBindingAsset* Binding = LoadAsset<UGroomBindingAsset>(Dir + TEXT("/GB_Ashroad_Hair"));
		if (Binding && Binding->GetTargetSkeletalMesh() == Body->GetSkeletalMeshAsset())
		{
			HairStrands->AttachToComponent(Body, FAttachmentTransformRules::KeepRelativeTransform, NAME_None);
			// the strands are in the body's own space: no head offset
			HairStrands->SetRelativeTransform(FTransform(O.GroomFix));
			HairStrands->SetBindingAsset(Binding);
		}
		else
		{
			UE_LOG(LogArcane, Warning, TEXT("No binding for Ashroad's hair (%s): it stays on the head bone."), Binding ? TEXT("other body") : TEXT("not imported"));
		}
	}
	auto Wear = [this, &Dir](const TCHAR* Mesh)
	{
		USkeletalMesh* Asset = LoadAsset<USkeletalMesh>(FString::Printf(TEXT("%s/%s"), *Dir, Mesh));
		if (!Asset)
		{
			return;
		}
		USkeletalMeshComponent* Part = MakePart(Mesh);
		Part->SetSkeletalMeshAsset(Asset);
		Part->SetLeaderPoseComponent(Body);
		NamedParts.Add(Part);
	};
	if (!HairStrands)
	{
		Wear(TEXT("SKM_Ashroad_Hair"));
		NamedHairPart = NamedParts.Num() - 1;
	}
	Wear(BeardStrands ? TEXT("SKM_Ashroad_Braid") : TEXT("SKM_Ashroad_Beard"));
	UE_LOG(LogArcane, Log, TEXT("Ashroad put on: %s body, %d strand grooms, %d pieces."), bNamedBody ? TEXT("his own") : TEXT("the shared"),
		(HairStrands ? 1 : 0) + (BeardStrands ? 1 : 0) + (MoustacheStrands ? 1 : 0), NamedParts.Num());
	return true;
}

void UWWDresserComponent::TakeOffNamed()
{
	for (UGroomComponent* G : NamedGrooms)
	{
		if (G) { G->DestroyComponent(); }
	}
	for (USkeletalMeshComponent* P : NamedParts)
	{
		if (P) { P->DestroyComponent(); }
	}
	NamedGrooms.Reset();
	NamedParts.Reset();
	NamedHairPart = INDEX_NONE;
	Named = NAME_None;
	if (bNamedBody)
	{
		bNamedBody = false;
		UseBody(HumanMesh);
	}
}

void UWWDresserComponent::ApplyNamed(const FWWLook& Look, float ToneScale)
{
	if (Named.IsNone())
	{
		return;
	}
	const FString Dir = FString::Printf(TEXT("%s/%s"), GWizardsDir, *Named.ToString());
	if (bNamedBody)
	{
		Body->SetMorphTarget(TEXT("AshroadFace"), 1.f);
	}
	// His skin: his own picture (Tools/Character/face_paint.py: the face painted from the portrait, the rest re-toned to it) and
	// eyes (Tools/Character/eye_tint.py: pale grey-blue, duller whites), while the look keeps his skin and eyes; on the shared
	// body the old skin tinted paler and less ruddy.
	UTexture2D* OwnSkin = bNamedBody && Look.Skin == GAshroadSkin ? LoadAsset<UTexture2D>(Dir + TEXT("/T_Ashroad_Skin_D")) : nullptr;
	UTexture2D* OwnRelief = OwnSkin ? LoadAsset<UTexture2D>(Dir + TEXT("/T_Ashroad_Skin_N")) : nullptr;
	UTexture2D* OwnEyes = bNamedBody && Look.Eyes == GAshroadEyes ? LoadAsset<UTexture2D>(Dir + TEXT("/T_Ashroad_Eye_D")) : nullptr;
	for (UMaterialInstanceDynamic* MID : SkinMaterials)
	{
		if (!MID)
		{
			continue;
		}
		if (OwnSkin)
		{
			MID->SetTextureParameterValue(TEXT("SkinTexture"), OwnSkin);
			if (OwnRelief) { MID->SetTextureParameterValue(TEXT("SkinNormal"), OwnRelief); }
			// the tone is in the picture (at 1 his face rendered as bright as his beard; the portrait's lit cheek is 0.68 of it)
			MID->SetVectorParameterValue(TEXT("SkinTint"), FLinearColor(0.8f * ToneScale, 0.8f * ToneScale, 0.8f * ToneScale));
		}
		else if (!bNamedBody && Look.Skin == GAshroadSkin)
		{
			MID->SetVectorParameterValue(TEXT("SkinTint"), FLinearColor(0.42f * ToneScale, 0.56f * ToneScale, 0.84f * ToneScale));
		}
		if (OwnSkin || (!bNamedBody && Look.Skin == GAshroadSkin))
		{
			MID->SetVectorParameterValue(TEXT("SubsurfaceTint"), FLinearColor(0.62f, 0.40f, 0.36f));
		}
	}
	for (UMaterialInstanceDynamic* MID : EyeMaterials)
	{
		if (MID && OwnEyes) { MID->SetTextureParameterValue(TEXT("EyeTexture"), OwnEyes); }
	}
	if (bNamedBody)
	{
		// an old man's lashes are pale and sparse: the stock near-black lashes read as mascara round his pale eyes
		const TArray<FName> Slots = Body->GetMaterialSlotNames();
		for (int32 I = 0; I < Slots.Num(); ++I)
		{
			if (Slots[I].ToString().Contains(TEXT("Lash")))
			{
				if (UMaterialInstanceDynamic* LM = Body->CreateDynamicMaterialInstance(I))
				{
					LM->SetVectorParameterValue(TEXT("HairColor"), FLinearColor(0.62f, 0.57f, 0.52f));
				}
			}
		}
	}
}

void UWWDresserComponent::BindMaterials()
{
	const bool bDressForm = bDressFormBody;
	SkinMaterials.Reset();
	EyeMaterials.Reset();
	BrowMaterials.Reset();
	for (int32 I = 0; I < Body->GetNumMaterials(); ++I)
	{
		UMaterialInterface* M = Body->GetMaterial(I);
		if (bDressForm)
		{
			// A tailor's form: smooth pale linen over the body, no face.
			Body->SetMaterial(I, WWAssets::MakeTint(GetOwner(), FLinearColor(0.62f, 0.55f, 0.43f), 0.9f));
			continue;
		}
		if (NameHas(M, TEXT("Skin")))
		{
			SkinMaterials.Add(Body->CreateDynamicMaterialInstance(I));
		}
		else if (NameHas(M, TEXT("Eye")))
		{
			EyeMaterials.Add(Body->CreateDynamicMaterialInstance(I));
		}
		else if (NameHas(M, TEXT("Brow")))
		{
			// Brows follow the hair colour.
			BrowMaterials.Add(Body->CreateDynamicMaterialInstance(I));
		}
	}
}

void UWWDresserComponent::ApplyLook(const FWWLook& Look)
{
	if (!bHuman)
	{
		return;
	}
	// Body and face: the leader's morphs are taken by every garment and hair piece that has the same target.
	Body->ClearMorphTargets();
	const TArray<FWWLook::FSlider>& Sliders = FWWLook::Sliders();
	// How far each body morph moves the top of the head (cm down) and how much it sizes the head, measured on the
	// model in Blender (the scalp ring's mean: Feminine 14.0 cm and 0.913, Younger 15.0 and 0.964, Older 3.5 and
	// 0.997; the others leave the head alone).
	struct FHeadMove { const TCHAR* Morph; float Drop; float Scale; };
	static const FHeadMove HeadMoves[] = { { TEXT("Feminine"), 14.03f, 0.913f }, { TEXT("Younger"), 14.96f, 0.964f }, { TEXT("Older"), 3.46f, 0.997f } };
	HeadDrop = 0.f;
	HeadScale = 1.f;
	auto Morph = [&](const TCHAR* Name, float Weight)
	{
		Body->SetMorphTarget(Name, Weight);
		for (const FHeadMove& M : HeadMoves)
		{
			if (FCString::Strcmp(M.Morph, Name) == 0)
			{
				HeadDrop += M.Drop * Weight;
				HeadScale += (M.Scale - 1.f) * Weight;
			}
		}
	};
	for (int32 I = 0; I < Sliders.Num(); ++I)
	{
		const float V = Look.Get(I);
		Morph(Sliders[I].Plus, FMath::Max(V, 0.f));
		if (Sliders[I].Minus[0])
		{
			Morph(Sliders[I].Minus, FMath::Max(-V, 0.f));
		}
	}
	FitHeadwear();
	if (bDressFormBody)
	{
		return;
	}

	// Skin: the chosen painted skin, made lighter or deeper by the tone slider.
	const FString SkinKey = FWWLook::SkinNames().IsValidIndex(Look.Skin) ? FWWLook::SkinNames()[Look.Skin] : FWWLook::SkinNames()[0];
	UTexture2D* SkinTex = HumanTexture(TEXT("T_Skin_") + CamelFromKey(SkinKey));
	const float ToneScale = Look.Tone >= 0.f ? FMath::Lerp(1.f, 1.45f, Look.Tone) : FMath::Lerp(1.f, 0.45f, -Look.Tone);
	for (UMaterialInstanceDynamic* MID : SkinMaterials)
	{
		if (MID)
		{
			// (a named wizard's own skin picture, relief and subsurface tint come off with the rest: ApplyNamed puts back his)
			MID->ClearParameterValues();
			if (SkinTex) { MID->SetTextureParameterValue(TEXT("SkinTexture"), SkinTex); }
			MID->SetVectorParameterValue(TEXT("SkinTint"), FLinearColor(ToneScale, ToneScale, ToneScale));
		}
	}
	const FString EyeName = FWWLook::EyeNames().IsValidIndex(Look.Eyes) ? FWWLook::EyeNames()[Look.Eyes] : TEXT("Brown");
	if (UTexture2D* EyeTex = HumanTexture(TEXT("T_Eye_") + EyeName))
	{
		for (UMaterialInstanceDynamic* MID : EyeMaterials)
		{
			if (MID) { MID->SetTextureParameterValue(TEXT("EyeTexture"), EyeTex); }
		}
	}
	const TArray<FWWLook::FHairColour>& Colours = FWWLook::HairColours();
	const FLinearColor HairCol = Colours[FMath::Clamp(Look.HairColour, 0, Colours.Num() - 1)].Colour;
	const FLinearColor BeardCol = Colours[FMath::Clamp(Look.BeardColour, 0, Colours.Num() - 1)].Colour;
	for (UMaterialInstanceDynamic* MID : BrowMaterials)
	{
		if (MID)
		{
			MID->SetVectorParameterValue(TEXT("HairColor"), HairCol);
			MID->SetScalarParameterValue(TEXT("KeepTextureColour"), 0.f);
		}
	}

	// Hair and beard: separate meshes, swapped when the style changes.
	auto Piece = [this](TObjectPtr<USkeletalMeshComponent>& Comp, TObjectPtr<UMaterialInstanceDynamic>& MID, FString& Current,
		const FString& Wanted, const FLinearColor& Colour, const TCHAR* Kind)
	{
		if (Wanted.IsEmpty())
		{
			if (Comp) { Comp->SetSkeletalMeshAsset(nullptr); Comp->EmptyOverrideMaterials(); Comp->SetVisibility(false); }
			MID = nullptr;
			Current.Reset();
			return;
		}
		if (!Comp)
		{
			Comp = MakePart(Kind);
		}
		if (Current != Wanted)
		{
			USkeletalMesh* Mesh = LoadAsset<USkeletalMesh>(FString::Printf(TEXT("%s/SKM_%s"), GHumanDir, *Wanted));
			Comp->SetSkeletalMeshAsset(Mesh);
			// each style has its own material (its own cards' picture): the last style's dynamic one must not stay on
			Comp->EmptyOverrideMaterials();
			Comp->SetLeaderPoseComponent(Body);
			MID = Mesh ? Comp->CreateDynamicMaterialInstance(0) : nullptr;
			Current = Wanted;
		}
		Comp->SetVisibility(true);
		if (MID)
		{
			MID->SetVectorParameterValue(TEXT("HairColor"), Colour);
			MID->SetScalarParameterValue(TEXT("KeepTextureColour"), 0.f);
		}
	};
	// A named wizard whose files are missing: long hair and a full beard (in his look's colours) stand in for his own.
	const int32 HairStyle = Look.Hair < 0 && !NamedMissing.IsNone() ? 0 : Look.Hair;     // Long
	const int32 BeardStyle = Look.Beard < 0 && !NamedMissing.IsNone() ? 1 : Look.Beard;  // Full
	bWantsHair = FWWLook::HairNames().IsValidIndex(HairStyle);
	bWantsBeard = FWWLook::BeardNames().IsValidIndex(BeardStyle);
	Piece(Hair, HairMaterial, HairName, bWantsHair ? TEXT("Hair_") + FWWLook::HairNames()[HairStyle] : FString(), HairCol, TEXT("Hair"));
	Piece(Beard, BeardMaterial, BeardName, bWantsBeard ? TEXT("Beard_") + FWWLook::BeardNames()[BeardStyle] : FString(), BeardCol, TEXT("Beard"));
	ApplyNamed(Look, ToneScale);
	UpdateHairVisibility();
}

void UWWDresserComponent::UpdateHairVisibility()
{
	bHoodUp = false;
	for (int32 Slot = 0; Slot < Garments.Num(); ++Slot)
	{
		USkeletalMeshComponent* G = Garments[Slot];
		if (G && G->IsVisible() && G->GetMorphTarget(TEXT("HoodUp")) > 0.5f)
		{
			bHoodUp = true;
		}
	}
	if (Hair)
	{
		Hair->SetVisibility(bWantsHair && !bHoodUp && !HairName.IsEmpty());
	}
	// A named wizard's own hair while the look chooses none (and no hood is up), his own beard and moustache likewise; his
	// brows always.
	const bool bOwnHair = !Named.IsNone() && !bWantsHair && !bHoodUp;
	const bool bOwnBeard = !Named.IsNone() && !bWantsBeard;
	for (int32 I = 0; I < NamedGrooms.Num(); ++I)
	{
		if (NamedGrooms[I]) { NamedGrooms[I]->SetVisibility(I == 0 ? bOwnHair : I == 3 ? !Named.IsNone() : bOwnBeard); }
	}
	for (int32 I = 0; I < NamedParts.Num(); ++I)
	{
		if (NamedParts[I]) { NamedParts[I]->SetVisibility(I == NamedHairPart ? bOwnHair : bOwnBeard); }
	}
}

UTexture2D* UWWDresserComponent::MotifTexture(const WWTextiles::FMotif& Motif)
{
	FString Key;
	for (uint16 Row : Motif.Rows)
	{
		Key += FString::Printf(TEXT("%04x"), Row);
	}
	if (TObjectPtr<UTexture2D>* Found = Motifs.Find(Key))
	{
		return *Found;
	}
	UTexture2D* Tex = UTexture2D::CreateTransient(16, 16, PF_B8G8R8A8);
	if (!Tex)
	{
		return nullptr;
	}
	Tex->Filter = TF_Nearest;
	Tex->SRGB = false;
	Tex->CompressionSettings = TC_Masks;
	Tex->AddressX = TA_Wrap;
	Tex->AddressY = TA_Wrap;
	FTexture2DMipMap& Mip = Tex->GetPlatformData()->Mips[0];
	FColor* Pixels = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
	for (int32 Y = 0; Y < 16; ++Y)
	{
		for (int32 X = 0; X < 16; ++X)
		{
			// Row 0 is the top of the motif; texture V runs downward too.
			const uint8 V = Motif.Get(X, Y) ? 255 : 0;
			Pixels[Y * 16 + X] = FColor(V, V, V, 255);
		}
	}
	Mip.BulkData.Unlock();
	Tex->UpdateResource();
	Motifs.Add(Key, Tex);
	return Tex;
}

void UWWDresserComponent::ApplyCloth(UMaterialInstanceDynamic* MID, const WWTextiles::FGarment& G, const std::vector<WWTextiles::FMotif>* CustomMotifs)
{
	using namespace WWTextiles;
	const FPatternDef& P = GPatterns[G.Pattern];
	const FFabricProps F = FabricProps(G.Main);
	const float Fade = 1.f - 0.35f * FMath::Clamp(G.Wear, 0.f, 1.f);
	const FLinearColor Main = ToLinear(F.Colour) * Fade;
	MID->SetVectorParameterValue(TEXT("MainColor"), Main);
	MID->SetVectorParameterValue(TEXT("LiningColor"), G.bLined ? ToLinear(FabricProps(G.Lining).Colour) : Main * 0.7f);

	// Weave texture: the cloth's own structure, or leather.
	const TCHAR* WeaveTex = P.bLeather ? TEXT("Leather")
		: (G.Pattern == PointedHat || G.Pattern == WideBrimHat) ? TEXT("Felt")
		: G.Main.Weave == Satin ? TEXT("Satin")
		: (G.Main.Weave == Twill || G.Main.Weave == Damask) ? TEXT("Twill") : TEXT("Plain");
	if (UTexture2D* N = LoadAsset<UTexture2D>(FString::Printf(TEXT("%s/Textures/T_Weave_%s_N"), GGarmentDir, WeaveTex)))
	{
		MID->SetTextureParameterValue(TEXT("WeaveNormal"), N);
	}
	if (UTexture2D* H = LoadAsset<UTexture2D>(FString::Printf(TEXT("%s/Textures/T_Weave_%s_H"), GGarmentDir, WeaveTex)))
	{
		MID->SetTextureParameterValue(TEXT("WeaveHeight"), H);
	}
	const float Pack = G.Main.Density == EDensity::Dense ? 1.3f : G.Main.Density == EDensity::Loose ? 0.8f : 1.f;
	MID->SetScalarParameterValue(TEXT("WeaveScale"), (P.bLeather ? 1.5f : 3.f + 2.f * static_cast<float>(1 - G.Main.Warp.Weight)) * Pack);
	MID->SetScalarParameterValue(TEXT("Roughness"), P.bLeather ? 0.55f : FMath::Clamp(0.9f - 0.45f * F.Sheen, 0.35f, 0.95f));
	MID->SetScalarParameterValue(TEXT("Fuzz"), P.bLeather ? 0.05f : FMath::Clamp(0.2f + 0.6f * F.Softness - 0.3f * F.Sheen, 0.f, 1.f));
	MID->SetScalarParameterValue(TEXT("NormalStrength"), P.bLeather ? 0.5f : 0.75f);

	// Colour that turns with the light (ember-cap dye, shimmerwing) and soft glow (moonbloom, moonpetal, moonlit enchantment).
	const bool bShift = (F.Effects & (ColourShift | Iridescent)) != 0;
	MID->SetVectorParameterValue(TEXT("SecondColor"), ToLinear(G.Main.Weft.Colour2));
	MID->SetScalarParameterValue(TEXT("ColourShift"), bShift ? 0.85f : 0.f);
	const bool bGlow = (F.Effects & Luminous) || (G.Enchantments & MoonGlow);
	MID->SetVectorParameterValue(TEXT("GlowColor"), bGlow ? ToLinear(G.Main.Weft.Colour2) : FLinearColor::Black);
	MID->SetScalarParameterValue(TEXT("Glow"), bGlow ? 0.35f : 0.f);

	// Motif: the weave's figure all over, embroidery as a band along an edge.
	auto MotifOf = [CustomMotifs](int32 Index, FMotif& Out)
	{
		if (Index >= 0 && Index < BuiltinMotifCount) { Out = BuiltinMotif(Index); return true; }
		if (Index >= 100 && CustomMotifs && Index - 100 < static_cast<int32>(CustomMotifs->size())) { Out = (*CustomMotifs)[Index - 100]; return true; }
		return false;
	};
	FMotif M;
	const FEmbroidery* Em = G.Embroidery.empty() ? nullptr : &G.Embroidery[0];
	const bool bFabricMotif = MotifOf(G.Main.Motif, M);
	const bool bAllOverEm = Em && Em->Placement == AtAllOver;
	if (Em && MotifOf(Em->Motif, M))
	{
		MID->SetTextureParameterValue(TEXT("MotifTexture"), MotifTexture(M));
	}
	else if (bFabricMotif)
	{
		MID->SetTextureParameterValue(TEXT("MotifTexture"), MotifTexture(M));
	}
	const bool bAllOver = bAllOverEm || (bFabricMotif && !Em);
	MID->SetScalarParameterValue(TEXT("MotifAllOver"), bAllOver ? 1.f : 0.f);
	MID->SetScalarParameterValue(TEXT("MotifScale"), 0.12f * (Em ? Em->Scale : G.Main.MotifScale));
	MID->SetVectorParameterValue(TEXT("MotifColor"), bAllOverEm ? ToLinear(Em->Colour) : ToLinear(G.Main.Figure));

	const bool bBand = Em && !bAllOverEm;
	const bool bMetalThread = Em && (Em->Thread == GoldThread || Em->Thread == SilverThread);
	MID->SetScalarParameterValue(TEXT("BandWidth"), bBand ? 0.055f * Em->Scale : 0.f);
	MID->SetVectorParameterValue(TEXT("BandColor"), Em ? ToLinear(Em->Colour) : FLinearColor::White);
	MID->SetScalarParameterValue(TEXT("BandMetal"), bMetalThread ? 1.f : 0.f);
	MID->SetScalarParameterValue(TEXT("BandHem"), bBand && Em->Placement == AtHem ? 1.f : 0.f);
	MID->SetScalarParameterValue(TEXT("BandCuff"), bBand && Em->Placement == AtCuffs ? 1.f : 0.f);
	// A gown's "band" is the seam under the bust; on hats it is the hat band (the collar channel there).
	const bool bSeamed = G.Pattern == ElvenGown;
	MID->SetScalarParameterValue(TEXT("BandCollar"), bBand && (Em->Placement == AtCollar || (Em->Placement == AtBand && !bSeamed)) ? 1.f : 0.f);
	MID->SetScalarParameterValue(TEXT("BandSeam"), bBand && Em->Placement == AtBand && bSeamed ? 1.f : 0.f);
	MID->SetScalarParameterValue(TEXT("BandFront"), bBand && (Em->Placement == AtFront || Em->Placement == AtBack) ? 1.f : 0.f);

	// Trim along every edge.
	static const float TrimWidths[4] = { 0.f, 0.018f, 0.026f, 0.032f };
	const int32 Trim = FMath::Clamp(G.Trim, 0, 3);
	MID->SetScalarParameterValue(TEXT("TrimWidth"), TrimWidths[Trim]);
	MID->SetVectorParameterValue(TEXT("TrimColor"), ToLinear(G.TrimColour));
	MID->SetScalarParameterValue(TEXT("TrimMetal"), Trim == 3 ? 1.f : 0.f);
	MID->SetScalarParameterValue(TEXT("TrimHem"), 1.f);
	MID->SetScalarParameterValue(TEXT("TrimCuff"), 1.f);
	MID->SetScalarParameterValue(TEXT("TrimCollar"), 1.f);
	MID->SetScalarParameterValue(TEXT("TrimSeam"), bSeamed ? 1.f : 0.f);
	MID->SetScalarParameterValue(TEXT("TrimFront"), (G.Pattern == CeremonialRobe || G.Pattern == TravelRobe || G.Pattern == Cloak || G.Pattern == Waistcoat) ? 1.f : 0.f);
}

void UWWDresserComponent::Wear(int32 Slot, const WWTextiles::FGarment* Garment, const std::vector<WWTextiles::FMotif>* CustomMotifs)
{
	if (!bHuman || Slot < 0 || Slot >= WWTextiles::SlotCount)
	{
		return;
	}
	if (Garments.Num() < WWTextiles::SlotCount)
	{
		Garments.SetNum(WWTextiles::SlotCount);
	}
	TObjectPtr<USkeletalMeshComponent>& Comp = Garments[Slot];
	USkeletalMesh* Mesh = Garment ? GarmentMesh(Garment->Pattern) : nullptr;
	// A named wizard's own piece whose files are missing (a checkout without Git LFS): the everyday pattern it stands for
	// (the same knowledge and slot: his robes a travelling robe), made up in its cloth.
	WWTextiles::FGarment StandIn;
	if (!Mesh && Garment && WWTextiles::IsOwnPiece(Garment->Pattern))
	{
		const WWTextiles::FPatternDef& Own = WWTextiles::GPatterns[Garment->Pattern];
		for (int32 P = 0; P < WWTextiles::PatternCount; ++P)
		{
			const WWTextiles::FPatternDef& Def = WWTextiles::GPatterns[P];
			if (!WWTextiles::IsOwnPiece(P) && Def.Slot == Own.Slot && FCStringAnsi::Strcmp(Def.Knowledge, Own.Knowledge) == 0)
			{
				StandIn = WWTextiles::ReadyMade(P, Garment->Main, Garment->Name.c_str(), Garment->Maker.c_str());
				StandIn.Wear = Garment->Wear;
				Garment = &StandIn;
				Mesh = GarmentMesh(P);
				break;
			}
		}
	}
	if (!Mesh)
	{
		if (Comp) { Comp->SetVisibility(false); }
		UpdateHairVisibility();
		return;
	}
	if (!Comp)
	{
		Comp = MakePart(TEXT("Garment"));
	}
	if (Comp->GetSkeletalMeshAsset() != Mesh)
	{
		Comp->SetSkeletalMeshAsset(Mesh);
		// The last garment's cloth goes with it: a sewn garment gets its cloth anew below, a named wizard's piece keeps its paint.
		Comp->EmptyOverrideMaterials();
		Comp->SetLeaderPoseComponent(Body);
	}
	Comp->SetVisibility(true);
	Comp->ClearMorphTargets();
	if (Slot == WWTextiles::SlotHead)
	{
		FitHeadwear();
	}
	if (WWTextiles::IsOwnPiece(Garment->Pattern))
	{
		// Made for one wizard and painted from his sheet: no cut to change, no cloth to set.
		UpdateHairVisibility();
		return;
	}
	const WWTextiles::FPatternDef& P = WWTextiles::GPatterns[Garment->Pattern];
	for (int32 I = 0; I < WWTextiles::NumParams(Garment->Pattern); ++I)
	{
		if (P.Params[I].Morph && P.Params[I].Morph[0])
		{
			Comp->SetMorphTarget(ANSI_TO_TCHAR(P.Params[I].Morph), FMath::Clamp(Garment->Params[I], 0.f, 1.f));
		}
	}
	UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Comp->GetMaterial(0));
	if (!MID || MID->GetOuter() != Comp)
	{
		MID = Comp->CreateDynamicMaterialInstance(0);
	}
	if (MID)
	{
		ApplyCloth(MID, *Garment, CustomMotifs);
	}
	UpdateHairVisibility();
}

void UWWDresserComponent::FitHeadwear()
{
	if (!Garments.IsValidIndex(WWTextiles::SlotHead) || !Garments[WWTextiles::SlotHead])
	{
		return;
	}
	// The hat is sized about the model's feet (its component's origin), so it is set back up to the head's new top.
	const float Top = 178.f;   // the model's head top, cm above its feet
	USkeletalMeshComponent* Hat = Garments[WWTextiles::SlotHead];
	Hat->SetRelativeScale3D(FVector(HeadScale));
	Hat->SetRelativeLocation(FVector(0.f, 0.f, (Top - HeadDrop) - Top * HeadScale));
}

void UWWDresserComponent::TakeOffAll()
{
	for (USkeletalMeshComponent* G : Garments)
	{
		if (G) { G->SetVisibility(false); }
	}
	UpdateHairVisibility();
}

void UWWDresserComponent::SetOwnerNoSee(bool bInNoSee)
{
	bNoSee = bInNoSee;
	if (Body) { Body->SetOwnerNoSee(bNoSee); }
	if (Hair) { Hair->SetOwnerNoSee(bNoSee); }
	if (Beard) { Beard->SetOwnerNoSee(bNoSee); }
	for (USkeletalMeshComponent* G : Garments)
	{
		if (G) { G->SetOwnerNoSee(bNoSee); }
	}
	for (UGroomComponent* G : NamedGrooms)
	{
		if (G) { G->SetOwnerNoSee(bNoSee); }
	}
	for (USkeletalMeshComponent* P : NamedParts)
	{
		if (P) { P->SetOwnerNoSee(bNoSee); }
	}
}
