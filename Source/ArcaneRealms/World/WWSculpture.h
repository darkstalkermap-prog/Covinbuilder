// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "Core/WWSculpt.h"
#include "GameFramework/Actor.h"
#include "WWSculpture.generated.h"

class UProceduralMeshComponent;

/** A sculpted block as saved. */
USTRUCT()
struct FWWSculptSave
{
	GENERATED_BODY()

	/** The block's foot: the middle of its lattice's floor. */
	UPROPERTY() FVector At = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() float Size = 240.f;
	/** WWSculpt::Res^3 samples, 0..255. */
	UPROPERTY() TArray<uint8> Density;
};

/**
 * A sculpted block (docs/ROADMAP.md, phase 4): raised from the ground with Shape the Land's Sculpt mode, then
 * carved, added to and smoothed with the same mode (a statue, a font, a carved seat, a gargoyle...). The stone is
 * a density field meshed with surface nets (Core/WWSculpt.h, unit tested); it is solid to walk on and to aim at.
 * Every block is saved, sample for sample.
 */
UCLASS()
class ARCANEREALMS_API AWWSculpture : public AActor
{
	GENERATED_BODY()

public:
	AWWSculpture();

	/** A fresh rough-hewn block (1.5 x 1.5 x 1.8 m). */
	void InitBlock();
	bool Restore(const FWWSculptSave& In);
	FWWSculptSave ToSave() const;

	/** One stroke of the chisel at a world point: Radius cm, Strength 0..1. Rebuilds the stone; returns samples changed. */
	int32 Stroke(WWSculpt::EBrush Brush, const FVector& WorldPoint, float Radius, float Strength);

	/** How much stone is at a world point (0 none, 1 solid; above 0.5 counts as stone). */
	float StoneAt(const FVector& WorldPoint) const;
	float GetVolume() const { return Block.Volume(); }
	uint32 GetHash() const { return Block.Hash(); }
	int32 GetTriangleCount() const { return Triangles; }
	bool IsEmpty() const { return Block.SolidCount() == 0; }

	/** Raises a fresh block standing at Foot, turned to Yaw. */
	static AWWSculpture* Raise(UWorld* World, const FVector& Foot, float Yaw);
	static void SaveAll(UWorld* World, TArray<FWWSculptSave>& Out);
	static void RestoreAll(UWorld* World, const TArray<FWWSculptSave>& In);
	static void DestroyAll(UWorld* World);

private:
	void Rebuild();

	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Mesh;
	WWSculpt::FBlock Block;
	int32 Triangles = 0;
};
