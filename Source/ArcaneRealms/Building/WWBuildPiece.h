// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Building/WWBuildTypes.h"
#include "WWBuildPiece.generated.h"

class UProceduralMeshComponent;
class UPointLightComponent;

/**
 * A placed building piece or piece of furniture. Geometry and collision are
 * generated from its FWWPieceDef, so it needs no mesh assets. Pieces can be
 * freely moved, rotated, scaled and recoloured after placement.
 */
UCLASS()
class ARCANEREALMS_API AWWBuildPiece : public AActor
{
	GENERATED_BODY()

public:
	AWWBuildPiece();

	/** Builds the piece from the catalogue. bInGhost makes a non-colliding placement preview. */
	void InitPiece(FName InDefId, bool bInGhost = false);

	FName GetDefId() const { return DefId; }
	bool IsGhost() const { return bGhost; }
	FString GetDisplayName() const;

	const TArray<FLinearColor>& GetColors() const { return Colors; }
	void SetColors(const TArray<FLinearColor>& InColors);

	/** Steps the primary colour through the shared palette. */
	void CyclePrimaryColor();

	/** Tints a ghost to show whether it can be placed. */
	void SetGhostValid(bool bValid);

	virtual void Tick(float DeltaSeconds) override;

private:
	void ApplyMaterials();

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> Mesh;

	/** Firelight for pieces with a flame (fireplace, lantern); flickers. */
	UPROPERTY()
	TObjectPtr<UPointLightComponent> Glow;

	float GlowBase = 0.f;
	float GlowPhase = 0.f;
	FVector GlowHome = FVector::ZeroVector;
	bool bGlowIsFire = false;

	FName DefId;
	TArray<FLinearColor> Colors;
	int32 PaletteIndex = -1;
	bool bGhost = false;
	bool bGhostValid = true;
};
