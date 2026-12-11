// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "WWHUD.generated.h"

/**
 * Canvas-drawn prototype HUD: crosshair, spell bar, mana, clock, notices and
 * the sound mixer. Deliberately asset-free; to be replaced by UMG widgets.
 */
UCLASS()
class ARCANEREALMS_API AWWHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawLabel(const FString& Text, float X, float Y, const FLinearColor& TextColor, float Scale = 1.f);
	void DrawCentered(const FString& Text, float CenterX, float Y, const FLinearColor& TextColor, float Scale = 1.f);
	void DrawMixer(float Right, float Top);
	void DrawGrimoire(const class UWWKnowledgeComponent* Knowledge, float UI);
	void DrawRiddle(const class AWWPuzzle* SpeakingStone, float UI);
	/** Spinning, dyeing, weaving, sewing, shop, wardrobe and mirror panels. */
	void DrawCraftPanel(class UWWWardrobeComponent* Wardrobe, float UI);
	/** A small square of woven cloth: warp and weft colours interlaced as the weave lays them, figure on top. */
	void DrawWovenSwatch(const struct FWWSwatchSpec& Spec, float X, float Y, float Size);
	/** Draws text wrapped to a width; returns the Y below it. */
	float DrawWrapped(const FString& Text, float X, float Y, float MaxWidth, const FLinearColor& TextColor, float Scale);
};
