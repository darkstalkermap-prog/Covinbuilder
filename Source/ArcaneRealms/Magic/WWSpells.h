// Arcane Realms: The Worldweaver
// The wizard's starting spells.
#pragma once

#include "CoreMinimal.h"
#include "Magic/WWSpell.h"
#include "WWSpells.generated.h"

class AWWBuildPiece;

/** Earth: raise, lower, flatten and smooth the land. Digging below the water level makes lakes and rivers. */
UCLASS()
class ARCANEREALMS_API UWWSpell_Terraform : public UWWSpell
{
	GENERATED_BODY()

public:
	UWWSpell_Terraform();
	virtual void TickSpell(float DeltaSeconds, const FWWSpellContext& Context) override;
	virtual FString GetStatusText() const override;
	virtual FString GetHelpText() const override;

private:
	EWWTerrainBrush Mode = EWWTerrainBrush::Raise;
	float Radius = 900.f;
	float FlattenTarget = 0.f;
	float Accumulator = 0.f;
	bool bCasting = false;
	FVector LastCenter = FVector::ZeroVector;
};

/** Nature: seed and accelerate forests, or clear vegetation. */
UCLASS()
class ARCANEREALMS_API UWWSpell_Growth : public UWWSpell
{
	GENERATED_BODY()

public:
	UWWSpell_Growth();
	virtual void TickSpell(float DeltaSeconds, const FWWSpellContext& Context) override;
	virtual FString GetStatusText() const override;
	virtual FString GetHelpText() const override;

private:
	/** -1 = mixed forest, otherwise a species index. */
	int32 Species = -1;
	float Radius = 1100.f;
	float Accumulator = 0.f;
	bool bCasting = false;
	FVector LastCenter = FVector::ZeroVector;
	FRandomStream Rng;
};

/** Creation: conjure building pieces and furniture one at a time, freely positioned. */
UCLASS()
class ARCANEREALMS_API UWWSpell_Conjure : public UWWSpell
{
	GENERATED_BODY()

public:
	UWWSpell_Conjure();
	virtual void OnDeselected() override;
	virtual void TickSpell(float DeltaSeconds, const FWWSpellContext& Context) override;
	virtual FString GetStatusText() const override;
	virtual FString GetHelpText() const override;

private:
	void DestroyGhost();

	TWeakObjectPtr<AWWBuildPiece> Ghost;
	int32 PieceIndex = 2;
	float Yaw = 0.f;
	float PieceScale = 1.f;
	bool bSnap = true;
};

/** Air: lift, carry, rotate and resize anything that was built. */
UCLASS()
class ARCANEREALMS_API UWWSpell_Levitate : public UWWSpell
{
	GENERATED_BODY()

public:
	UWWSpell_Levitate();
	virtual void OnDeselected() override;
	virtual void TickSpell(float DeltaSeconds, const FWWSpellContext& Context) override;
	virtual FString GetStatusText() const override;
	virtual FString GetHelpText() const override;

private:
	void Release(AWWAudioDirector* Audio = nullptr);

	TWeakObjectPtr<AWWBuildPiece> Held;
	float HoldDistance = 600.f;
};

/** Creation: summon a complete structure, levelling the ground beneath it. */
UCLASS()
class ARCANEREALMS_API UWWSpell_SummonStructure : public UWWSpell
{
	GENERATED_BODY()

public:
	UWWSpell_SummonStructure();
	virtual void TickSpell(float DeltaSeconds, const FWWSpellContext& Context) override;
	virtual FString GetStatusText() const override;
	virtual FString GetHelpText() const override;

private:
	int32 StructureIndex = 0;
	float Yaw = 0.f;
};

/**
 * Elemental: calls on whichever elements the wizard understands. Cast at the
 * old pedestals to wake them, or weave two elements together to see what they make.
 */
UCLASS()
class ARCANEREALMS_API UWWSpell_Elements : public UWWSpell
{
	GENERATED_BODY()

public:
	UWWSpell_Elements();
	virtual void TickSpell(float DeltaSeconds, const FWWSpellContext& Context) override;
	virtual FString GetStatusText() const override;
	virtual FString GetHelpText() const override;

private:
	/** Element indices (EWWElement) the wizard understood last frame. */
	TArray<int32> Understood;
	int32 Current = 0;
	int32 Previous = INDEX_NONE;
};
