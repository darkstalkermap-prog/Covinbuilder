// Arcane Realms: The Worldweaver
#include "Textiles/WWDresser.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Game/WWAssets.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	const TCHAR* GHumanDir = TEXT("/Game/ArcaneRealms/Characters/Human");
	const TCHAR* GGarmentDir = TEXT("/Game/ArcaneRealms/Characters/Garments");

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
	USkeletalMesh* Mesh = LoadAsset<USkeletalMesh>(FString::Printf(TEXT("%s/SKM_Garment_%s"), GGarmentDir, ANSI_TO_TCHAR(WWTextiles::GPatterns[Pattern].Mesh)));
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
	Body->SetSkeletalMeshAsset(Mesh);
	Body->EmptyOverrideMaterials();
	BindMaterials();
	return true;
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
			if (Comp) { Comp->SetSkeletalMeshAsset(nullptr); Comp->SetVisibility(false); }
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
	bWantsHair = FWWLook::HairNames().IsValidIndex(Look.Hair);
	Piece(Hair, HairMaterial, HairName, bWantsHair ? TEXT("Hair_") + FWWLook::HairNames()[Look.Hair] : FString(), HairCol, TEXT("Hair"));
	Piece(Beard, BeardMaterial, BeardName, FWWLook::BeardNames().IsValidIndex(Look.Beard) ? TEXT("Beard_") + FWWLook::BeardNames()[Look.Beard] : FString(), BeardCol, TEXT("Beard"));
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
		Comp->SetLeaderPoseComponent(Body);
	}
	Comp->SetVisibility(true);
	Comp->ClearMorphTargets();
	if (Slot == WWTextiles::SlotHead)
	{
		FitHeadwear();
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
}
