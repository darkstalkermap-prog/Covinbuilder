// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Building/WWBuildTypes.h"
#include "Core/WWMechanisms.h"
#include "WWBuildPiece.generated.h"

class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class UPointLightComponent;

/** A piece's part in a player-made puzzle (see Core/WWMechanisms.h and UWWMechanismSubsystem). */
struct FWWMechanismData
{
	/** Stable id the threads refer to (0: none yet). Saved with the world. */
	int32 Uid = 0;
	/** Opening things: the triggers they listen to, in the order "in this order" follows. Circles: the circle they lead to. */
	TArray<int32> Ties;
	/** Teleport circle: the circle it sends you to (0: none). */
	int32 Partner = 0;
	WWMechanisms::FRule Rule;
	WWMechanisms::FState State;
	/** Lectern: its word. Offering bowl: the id of the item it wants. */
	FString Word;
	/** Rune dial: the right number. */
	int32 Number = 0;
	/** Lever: pulled (1). Dial: the face it shows. Lectern: holds the right word (1). Bowl: holds its offering (1).
	 *  Plate: pressed (1). */
	int32 Value = 0;
	/** Chest: what is in it, in the order it was put in. */
	TArray<TPair<FString, int32>> Items;
};

/**
 * A placed building piece or piece of furniture. Geometry and collision are
 * generated from its FWWPieceDef, so it needs no mesh assets. Pieces can be
 * freely moved, rotated, scaled and recoloured after placement. Doors, lids,
 * levers and sinking walls have a second, moving mesh that swings or slides open.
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
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// ----------------------------------------------------------- puzzles
	/** WWMechanisms::ETrigger, or -1. */
	int32 GetTrigger() const { return TriggerKind; }
	/** WWMechanisms::EOpens, or -1. */
	int32 GetOpens() const { return OpensKind; }
	bool HasMechanism() const { return TriggerKind >= 0 || OpensKind >= 0; }
	bool HasMovingPart() const { return MovingMesh != nullptr; }

	FWWMechanismData& Mechanism() { return Mech; }
	const FWWMechanismData& Mechanism() const { return Mech; }

	/** Swings or slides the moving part open (or shut) over the piece's own time; bInstant jumps there. */
	void SetOpen(bool bOpen, bool bInstant = false);
	bool IsOpen() const { return bOpenTarget; }
	/** 0 shut .. 1 fully open, as drawn now. */
	float GetOpenAmount() const { return OpenAmount; }

	/** How awake its glow is (0 dim .. 1 bright): a lit bowl, a waking circle, a dial on the right number. */
	void SetLit(float Amount);
	float GetLit() const { return Lit; }

	/** Rune dial: shows Value in the builders' numerals on its face. */
	void SetFace(int32 Value);

	/** The point a thread is drawn to (a little above its middle). */
	FVector GetThreadPoint() const;

private:
	void ApplyMaterials();
	void ApplyOpenAmount();
	void ApplyLit();

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> Mesh;

	/** The part that swings or slides (door leaf, lid, handle, wall); null for pieces with nothing moving. */
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> MovingMesh;

	/** Rune dial: the glowing numerals. */
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> FaceMesh;

	/** Glowing materials whose brightness follows SetLit. */
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> LitMaterials;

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

	int32 TriggerKind = -1;
	int32 OpensKind = -1;
	FWWMechanismData Mech;
	bool bOpenTarget = false;
	float OpenAmount = 0.f;
	float Lit = 0.f;
	int32 FaceShown = -1;
};
