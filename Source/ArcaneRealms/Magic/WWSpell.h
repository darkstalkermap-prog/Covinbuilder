// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Engine/HitResult.h"
#include "Game/WWTypes.h"
#include "WWSpell.generated.h"

class AWWWizardCharacter;
class AWWTerrain;
class AWWVegetationManager;
class AWWGameMode;
class AWWAudioDirector;
class UWWSpellbookComponent;

/** Spell-relevant player input for one frame. */
struct FWWSpellInput
{
	bool bPrimaryDown = false;
	bool bPrimaryPressed = false;
	bool bPrimaryReleased = false;
	bool bSecondaryDown = false;
	bool bSecondaryPressed = false;
	bool bTertiaryPressed = false;
	bool bNextMode = false;
	bool bPrevMode = false;
	bool bToggleSnap = false;
	float Wheel = 0.f;    // +1 / -1 per notch
	float Rotate = 0.f;   // -1..1 while held
	float Scale = 0.f;    // -1..1 while held
};

/** Everything a spell needs to know about the caster and the world this frame. */
struct FWWSpellContext
{
	AWWWizardCharacter* Caster = nullptr;
	AWWGameMode* GameMode = nullptr;
	AWWTerrain* Terrain = nullptr;
	AWWVegetationManager* Vegetation = nullptr;
	AWWAudioDirector* Audio = nullptr;
	UWorld* World = nullptr;

	FVector ViewLocation = FVector::ZeroVector;
	FVector ViewDirection = FVector::ForwardVector;
	bool bHasAim = false;
	FHitResult Aim;

	FWWSpellInput Input;
};

/**
 * Base class of every spell. A spell is ticked each frame while it is the
 * selected spell and decides for itself what the cast buttons do, so new spells
 * are added by subclassing and registering them in the spellbook.
 */
UCLASS(Abstract)
class ARCANEREALMS_API UWWSpell : public UObject
{
	GENERATED_BODY()

public:
	FString DisplayName = TEXT("Spell");
	EWWMagicSchool School = EWWMagicSchool::Creation;
	FLinearColor Color = FLinearColor::White;

	virtual void OnSelected() {}
	virtual void OnDeselected() {}
	virtual void TickSpell(float DeltaSeconds, const FWWSpellContext& Context) {}

	/** Current mode / target, shown on the HUD. */
	virtual FString GetStatusText() const { return FString(); }
	/** Control hints, shown on the HUD. */
	virtual FString GetHelpText() const { return FString(); }

protected:
	UWWSpellbookComponent* GetSpellbook() const;

	/** Spends mana; false if the caster cannot afford it. Always succeeds in God Mode. */
	bool Spend(float Mana) const;

	/** Draws a ring that follows the ground - the brush indicator. */
	static void DrawGroundRing(const FWWSpellContext& Context, const FVector& Center, float Radius, const FLinearColor& RingColor);
	/** An aim line or box for one frame. Unlike DrawDebugLine, these still draw in a Shipping build. */
	static void DrawAimLine(const UWorld* World, const FVector& Start, const FVector& End, const FLinearColor& LineColor, float Thickness);
	static void DrawAimBox(const UWorld* World, const FVector& Center, const FVector& Extent, const FLinearColor& LineColor, float Thickness);
};
