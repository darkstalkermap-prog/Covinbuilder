// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/WWItems.h"
#include "Textiles/WWWardrobeComponent.h"
#include "WWSatchelComponent.generated.h"

class AWWBuildPiece;
class UWWKnowledgeComponent;
class UWWSaveGame;
class UWWSpellbookComponent;

/** Something R would gather where the wizard is looking. */
struct FWWGatherTarget
{
	int32 Source = -1;          // WWItems::ESource
	int32 Species = INDEX_NONE; // plant, when the source is one
	int32 Plant = INDEX_NONE;
	FVector Location = FVector::ZeroVector;
	/** Picked recently: hours until it gives again (0 = ready). */
	float HoursLeft = 0.f;
	/** A seedling: nothing to take yet. */
	bool bTooYoung = false;
	bool bHigh = false;
};

/**
 * The satchel: everything the wizard carries that is not cloth or clothing (those live in the wardrobe),
 * gathering from the land, making things at the workbench, hearth and cauldron, reading books, and eating and
 * drinking. Rules are in Core/WWItems.h; this class is the thin Unreal side. Driven by the keyboard like the
 * textile panels: Up/Down choose a line, Left/Right change the view, Enter uses or makes, U, R or Backspace closes.
 */
UCLASS()
class ARCANEREALMS_API UWWSatchelComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWWSatchelComponent();

	void Setup(UWWKnowledgeComponent* InKnowledge, UWWSpellbookComponent* InSpellbook, UWWWardrobeComponent* InWardrobe);
	/** A new wizard's satchel: one book to start from. */
	void NewSatchel();
	void Capture(UWWSaveGame* Save) const;
	/** A save made before the satchel existed gets a new one, with the grimoire's keepsakes moved into it. */
	void Restore(const UWWSaveGame* Save);

	const WWItems::FBag& GetBag() const { return Bag; }
	int32 Count(const FString& Id) const { return Bag.Count(TCHAR_TO_ANSI(*Id)); }
	/** Adds an item by id; false for an unknown id. */
	bool AddItem(const FString& Id, int32 N = 1);
	/** Takes N of an item out; false (and nothing taken) if there are fewer. */
	bool RemoveItem(const FString& Id, int32 N = 1);
	/** Adds the item with this name (the old places name their rewards); false if no item has it. */
	bool AddItemNamed(const FString& Name);
	static FString ItemName(const FString& Id);
	/** What a recipe needs, in words ("2 clay, 1 kindling, with a flint knife"). */
	static FString InputsText(const WWItems::FRecipe& R);
	/** What a recipe makes, as a title ("Fired clay cup (2)", "Ground red ochre (2)"). */
	static FString RecipeTitle(const WWItems::FRecipe& R);
	/** Where a recipe is made ("By hand", "Workbench", "Hearth", "Cauldron"). */
	static FString PlaceName(int32 Station);

	// Panel
	void Open(int32 Station = WWItems::Hand, AWWBuildPiece* At = nullptr);
	void Close();
	bool IsOpen() const { return bOpen; }
	bool HandleInput(APlayerController* PC);
	void BuildRows(TArray<FWWPanelRow>& Out, FString& Title, FString& Help) const;
	int32 GetSelectedRow() const { return Row; }
	/** 0 = what is carried, 1 = what can be made here. */
	int32 GetView() const { return View; }

	// Stations
	/** The work place a build piece is (WWItems::EStation), or -1. */
	static int32 StationFor(FName PieceId);
	static FString StationPrompt(int32 Station);

	// Gathering
	/** What R would gather at this aim point; false when nothing there gives anything to this wizard. */
	bool FindGathering(const FHitResult& Aim, FWWGatherTarget& Out) const;
	FString GatherPrompt(const FWWGatherTarget& Target) const;
	void Gather(const FWWGatherTarget& Target);

	/** The trial can be offered here: both ideas understood, its outcome not yet. */
	bool CanOfferTrial(int32 TrialIndex) const;

private:
	enum ERowId : int32 { RView, RItem, RRecipe, RTrial, RNote };

	bool Knows(const char* Topic) const;
	std::function<bool(const char*)> KnowsFn() const;
	void Say(const FString& Text, float Seconds = 4.f) const;
	void PassTime(float Hours) const;
	double WorldHours() const;
	void Play(const TCHAR* Event, const FVector& At) const;
	void Use(int32 ItemIndex);
	void Read(int32 ItemIndex);
	void Make(int32 RecipeIndex);
	/** Tries something new at a work place (Core/WWItems.h, GTrials): an experiment, as the Elements spell weaves elements. */
	void Try(int32 TrialIndex);
	/** Recipes this wizard understands, for the list. */
	void KnownRecipes(TArray<int32>& Out) const;
	FVector Here() const;

	UPROPERTY() TObjectPtr<UWWKnowledgeComponent> Knowledge;
	UPROPERTY() TObjectPtr<UWWSpellbookComponent> Spellbook;
	UPROPERTY() TObjectPtr<UWWWardrobeComponent> Wardrobe;

	WWItems::FBag Bag;
	bool bOpen = false;
	int32 View = 0;
	int32 Row = 0;
	int32 AtStation = WWItems::Hand;
	TWeakObjectPtr<AWWBuildPiece> Station;
};
