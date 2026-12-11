// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/WWTextiles.h"
#include "Textiles/WWDresser.h"
#include "WWFigure.generated.h"

class USkeletalMeshComponent;
class UWWDresserComponent;

/**
 * A dressed human figure that is not the player: the clothier behind the counter, or a tailor's form on a
 * mannequin stand showing a shop's garments. Same body, look and garments as the wizard.
 */
UCLASS()
class ARCANEREALMS_API AWWFigure : public AActor
{
	GENERATED_BODY()

public:
	AWWFigure();

	/** Dress form (no face, no hair, no animation) or a living person (idle animation). */
	void Setup(bool bDressForm, const FWWLook& Look);
	void Dress(const TArray<WWTextiles::FGarment>& Outfit);
	bool HasHuman() const;
	UWWDresserComponent* GetDresser() const { return Dresser; }

	/** Which garments it shows, so the shop can tell when to change them. */
	uint32 OutfitKey = 0;

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UWWDresserComponent> Dresser;
};
