// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/WWTextiles.h"
#include <vector>
#include "WWDresser.generated.h"

class USkeletalMesh;
class USkeletalMeshComponent;
class UMaterialInstanceDynamic;
class UTexture2D;
class UGroomComponent;

/**
 * How a person looks: skin, eyes, hair and the shape of body and face. Every slider drives one or two
 * morph targets of the human body (MakeHuman targets, CC0). Nothing here is tied to sex: any body can
 * have any face, hair, beard or garment.
 */
struct FWWLook
{
	struct FSlider
	{
		const TCHAR* Label;
		/** Morph at +1. */
		const TCHAR* Plus;
		/** Morph at -1 (empty: the slider runs 0..1). */
		const TCHAR* Minus;
		const TCHAR* PlusWord;
		const TCHAR* MinusWord;
	};
	static const TArray<FSlider>& Sliders();

	static const TArray<FString>& SkinNames();
	static const TArray<FString>& EyeNames();
	static const TArray<FString>& HairNames();
	static const TArray<FString>& BeardNames();
	struct FHairColour { const TCHAR* Name; FLinearColor Colour; };
	static const TArray<FHairColour>& HairColours();

	TArray<float> Values;
	int32 Skin = 0;
	/** -1 darker .. +1 lighter. */
	float Tone = 0.f;
	int32 Eyes = 2;
	/** Index into HairNames; -1 bald. */
	int32 Hair = 0;
	int32 HairColour = 1;
	/** Index into BeardNames; -1 none. */
	int32 Beard = -1;
	int32 BeardColour = 1;

	FWWLook();
	float Get(int32 Slider) const { return Values.IsValidIndex(Slider) ? Values[Slider] : 0.f; }
	bool IsSigned(int32 Slider) const;
	FString ToText() const;
	bool FromText(const FString& Text);
};

/** How a named wizard's own body and hair go on. The game uses the defaults; the look-development scene tries the others. */
struct FWWNamedOptions
{
	/** Strand hair, beard and moustache; false: his hair and beard as cards. */
	bool bStrands = true;
	/** His long hair bound to his skin (its lengths follow his back and shoulders); false: rigid on the head bone. */
	bool bBindHair = true;
	/** His own copy of the human body (his face morph, mended hands, his painted face); false: the body everyone shares. */
	bool bOwnBody = true;
	/** A turn for the strands (the importer's axes, in look development). */
	FRotator GroomFix = FRotator::ZeroRotator;
};

/** One garment as worn: the cloth and cut, plus where its picture comes from (the wearer's own motifs). */
struct FWWWorn
{
	bool bWorn = false;
	WWTextiles::FGarment Garment;
};

/**
 * Dresses a skeletal body: puts the human mesh on it, applies a look (morphs, skin, eyes, hair), and
 * wears garments as separate skinned meshes that follow the body's pose and shape (leader pose: the
 * garments carry the same body morphs and take the leader's weights). Garment measurements drive the
 * garment's own morphs; cloth, colour, motifs, trim and embroidery set the cloth material.
 */
UCLASS()
class ARCANEREALMS_API UWWDresserComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Puts the human body on the given component. False if the human assets are not installed. */
	bool Init(USkeletalMeshComponent* InBody, bool bDressForm = false);
	/** Swaps in a character's own copy of the human body (same skeleton, morphs and material slots; for example a named
	 *  wizard's body with his own face morph). Call before ApplyLook. False if the mesh is null or Init failed. */
	bool UseBody(USkeletalMesh* Mesh);
	bool HasHuman() const { return bHuman; }
	USkeletalMeshComponent* GetBody() const { return Body; }

	// Named wizards (Ashroad, docs/TEXTILES.md): a character of his own, with his body, face, skin, eyes, hair and beard.
	static bool IsNamedWizard(FName Who);
	/** True if his files are installed (his body, not a Git LFS pointer) and the shared human he is built on; checked without loading. */
	static bool HasNamedFiles(FName Who);
	/** His own look: the body sliders, skin and eyes; Hair and Beard are -1, his own hair and beard stand for them. False if unknown. */
	static bool NamedLook(FName Who, FWWLook& Out);
	/**
	 * Puts on a named wizard's own body, hair, beard and moustache; NAME_None takes them off (back to the body everyone shares).
	 * Call before ApplyLook. From then on ApplyLook keeps his face morph, his painted skin and eyes (while the look's skin and
	 * eyes are his), and shows his own hair and beard while the look chooses none. False if his files are not installed.
	 */
	bool WearNamed(FName Who, const FWWNamedOptions& Options = FWWNamedOptions());
	FName GetNamed() const { return Named; }
	/** His strands: 0 hair, 1 beard, 2 moustache, 3 brows; null when not worn. */
	UGroomComponent* GetNamedGroom(int32 Index) const { return NamedGrooms.IsValidIndex(Index) ? NamedGrooms[Index].Get() : nullptr; }
	/** His meshes worn with the hair: the braid (and without strands, his hair and beard cards). */
	const TArray<TObjectPtr<USkeletalMeshComponent>>& GetNamedParts() const { return NamedParts; }

	void ApplyLook(const FWWLook& Look);
	/** Wears the garment in its pattern's slot (or takes off what is there when null). */
	void Wear(int32 Slot, const WWTextiles::FGarment* Garment, const std::vector<WWTextiles::FMotif>* CustomMotifs = nullptr);
	void TakeOffAll();
	void SetOwnerNoSee(bool bNoSee);

	static USkeletalMesh* GarmentMesh(int32 Pattern);
	/** The component wearing the garment in a slot (null when nothing was ever worn there). */
	USkeletalMeshComponent* GetGarment(int32 Slot) const { return Garments.IsValidIndex(Slot) ? Garments[Slot].Get() : nullptr; }
	/** Sets a cloth material instance from a garment design (also used for pieces made for one character). */
	void ApplyCloth(UMaterialInstanceDynamic* MID, const WWTextiles::FGarment& G, const std::vector<WWTextiles::FMotif>* CustomMotifs);
	static FLinearColor ToLinear(const WWTextiles::FColour& C) { return FLinearColor(C.R, C.G, C.B); }
	/** Black and white picture of a motif (16 x 16, nearest filtering), made once per motif. */
	UTexture2D* MotifTexture(const WWTextiles::FMotif& Motif);

private:
	USkeletalMeshComponent* MakePart(const TCHAR* Name);
	void UpdateHairVisibility();
	/** Takes a named wizard's own body, hair and beard off (back to the human body when his was on). */
	void TakeOffNamed();
	/** His face morph, painted skin, eyes and pale lashes, put back after the look's own (ApplyLook resets them). */
	void ApplyNamed(const FWWLook& Look, float ToneScale);
	UGroomComponent* MakeGroom(const FString& Dir, const TCHAR* Name, const FLinearColor& Colour, float RootDark, float TipLight, const FRotator& Fix);
	/** Sets a hat on the head as the body's shape left it (hats are rigid on the head bone and carry no body morphs). */
	void FitHeadwear();

	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Hair;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Beard;
	UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> Garments;
	void BindMaterials();
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> SkinMaterials;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> EyeMaterials;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> BrowMaterials;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HairMaterial;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BeardMaterial;
	UPROPERTY() TMap<FString, TObjectPtr<UTexture2D>> Motifs;
	/** The body everyone shares (Init), put back when a named wizard's own body comes off. */
	UPROPERTY() TObjectPtr<USkeletalMesh> HumanMesh;
	UPROPERTY() TArray<TObjectPtr<UGroomComponent>> NamedGrooms;
	/** A named wizard asked for whose files are missing: the game's own hair, beard and everyday clothes stand in for his. */
	FName NamedMissing;
	UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> NamedParts;
	FName Named;
	bool bNamedBody = false;
	/** Without strands: which of NamedParts are his hair and his beard cards (the braid goes with the beard). */
	int32 NamedHairPart = INDEX_NONE;

	bool bHuman = false;
	bool bDressFormBody = false;
	bool bNoSee = false;
	bool bHoodUp = false;
	bool bWantsHair = true;
	bool bWantsBeard = false;
	FString HairName, BeardName;
	/** How the body's shape moved and sized the top of the head (cm, ratio): a hat follows. */
	float HeadDrop = 0.f;
	float HeadScale = 1.f;

public:
	/** For the playtests: where a hat sits against the model's own head (cm lower) and how big (ratio). */
	float GetHeadDrop() const { return HeadDrop; }
	float GetHeadScale() const { return HeadScale; }
};
