// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Knowledge/WWKnowledgeComponent.h"
#include "Puzzle/WWPuzzleTypes.h"
#include "World/WWKarst.h"
#include "World/WWUnderground.h"
#include "World/WWSculpture.h"
#include "World/WWVegetationManager.h"
#include "WWSaveGame.generated.h"

USTRUCT()
struct FWWItemStack
{
	GENERATED_BODY()

	UPROPERTY() FString Id;
	UPROPERTY() int32 Count = 0;
};

USTRUCT()
struct FWWSavedPiece
{
	GENERATED_BODY()

	UPROPERTY() FName DefId;
	UPROPERTY() FTransform Transform;
	UPROPERTY() TArray<FLinearColor> Colors;

	// Player-made puzzles (Building/WWMechanismSubsystem): zero and empty for ordinary pieces and older saves.
	UPROPERTY() int32 Uid = 0;
	UPROPERTY() TArray<int32> Ties;
	UPROPERTY() int32 Partner = 0;
	UPROPERTY() uint8 When = 0;
	UPROPERTY() bool bStays = false;
	UPROPERTY() float Seconds = 0.f;
	UPROPERTY() bool bReversed = false;
	UPROPERTY() FString Word;
	UPROPERTY() int32 Number = 0;
	UPROPERTY() int32 Value = 0;
	UPROPERTY() bool bOpen = false;
	UPROPERTY() bool bActive = false;
	UPROPERTY() bool bLatched = false;
	UPROPERTY() int32 Progress = 0;
	UPROPERTY() TArray<FWWItemStack> Items;
};

/** Everything needed to restore a world exactly as the wizard left it. */
UCLASS()
class ARCANEREALMS_API UWWSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	// 2: 1 km eroded terrain (worlds from version 1 are ignored, not deleted).
	static const int32 CurrentVersion = 2;

	UPROPERTY() int32 Version = 0;

	// Terrain
	UPROPERTY() int32 Seed = 0;
	UPROPERTY() int32 Resolution = 0;
	UPROPERTY() float CellSize = 0.f;
	UPROPERTY() TArray<float> Heights;

	// Living world
	UPROPERTY() TArray<FWWPlant> Plants;
	/** Meadow grass cleared (x, y, radius, 1) or let grow again (0) with the growth spell; empty in older saves. */
	UPROPERTY() TArray<FVector4f> GroundCleared;
	UPROPERTY() TArray<FWWSavedPiece> Pieces;
	/** Limestone pillars (empty in a world saved before they existed: they are made then). */
	UPROPERTY() TArray<FWWKarstPillar> Karst;
	/** Rooms delved underground (empty in worlds saved before them). */
	UPROPERTY() TArray<FWWChamber> Chambers;
	/** Sculpted blocks, sample for sample (empty in worlds saved before them). */
	UPROPERTY() TArray<FWWSculptSave> Sculptures;
	UPROPERTY() float TimeOfDay = 9.5f;

	// Mysteries. bHasPuzzles is false in saves made before they existed.
	UPROPERTY() bool bHasPuzzles = false;
	UPROPERTY() TArray<FWWPuzzleSave> Puzzles;
	UPROPERTY() bool bHintsEnabled = true;

	// What the wizard understands
	UPROPERTY() FWWGrimoireSave Grimoire;

	// Wizard
	UPROPERTY() FVector PlayerLocation = FVector::ZeroVector;
	UPROPERTY() FRotator PlayerControlRotation = FRotator::ZeroRotator;
	UPROPERTY() bool bFlying = false;
	UPROPERTY() float Mana = 100.f;
	UPROPERTY() int32 SelectedSpell = 0;
	UPROPERTY() uint8 Ruleset = 0;

	// Textiles: the town clothier, the player's boutique and the wizard's wardrobe.
	// bHasTextiles is false in saves made before the craft existed; the shop is then built on load.
	UPROPERTY() bool bHasTextiles = false;
	UPROPERTY() FString TextileShop;
	UPROPERTY() FString TextileBoutique;
	UPROPERTY() double TextileHours = 0.0;
	UPROPERTY() TArray<FString> TextileCommissions;
	UPROPERTY() TArray<double> TextileCommissionReady;
	UPROPERTY() FString Inventory;
	UPROPERTY() FString Look;
	/** A named wizard's name ("Ashroad"): he comes back with his own body, hair and clothes. Empty: one of the player's own making. */
	UPROPERTY() FString Wizard;
	UPROPERTY() TArray<int32> Worn;
	UPROPERTY() TArray<FString> Designs;
	UPROPERTY() TArray<FString> Motifs;
	UPROPERTY() TArray<FString> Recipes;

	// The satchel. bHasSatchel is false in saves made before it existed: the grimoire's keepsakes move into a new one.
	UPROPERTY() bool bHasSatchel = false;
	UPROPERTY() TArray<FWWItemStack> Items;
};
