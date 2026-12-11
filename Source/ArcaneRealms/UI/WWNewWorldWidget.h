// Arcane Realms: The Worldweaver
// F7: weave a new world. The same wizard walks into it (keeping what they know, their clothes and satchel), or a
// new wizard who knows only what is ticked here: the custom starting knowledge. Ticking an idea ticks what it rests
// on; unticking one unticks what rests on it (Core/WWGrimoire.h).
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/WWGrimoire.h"
#include "WWNewWorldWidget.generated.h"

class UButton;
class UCheckBox;
class UEditableTextBox;
class UScrollBox;
class UTextBlock;
class UVerticalBox;
class UWWUIRelay;

UCLASS()
class ARCANEREALMS_API UWWNewWorldWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Called when the menu should close; true if a world was woven. */
	TFunction<void(bool)> OnDone;

	/** Fills the menu afresh: a random seed, the same wizard, and the given ideas ticked for a new one. */
	void Open(const TArray<FName>& Ticked);

	// For the playtests.
	UButton* GetWizardButton(bool bNew) const { return bNew ? NewWizardButton : SameWizardButton; }
	UButton* GetPresetButton(int32 Preset) const { return PresetButtons.IsValidIndex(Preset) ? PresetButtons[Preset] : nullptr; }
	UCheckBox* GetTickBox(FName Topic) const;
	UEditableTextBox* GetSeedBox() const { return SeedBox; }
	UButton* GetWeaveButton() const { return WeaveButton; }
	UButton* GetStayButton() const { return StayButton; }
	UScrollBox* GetKnowledgeScroll() const { return KnowledgeScroll; }
	bool IsNewWizard() const { return bNewWizard; }
	TArray<FName> GetTicked() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	void Build();
	void ShowChoice();
	void SetTicked(const WWGrimoire::FChoice& Choice);
	void Weave();

	WWGrimoire::FChoice Choice;
	bool bNewWizard = false;

	UPROPERTY() TArray<TObjectPtr<UWWUIRelay>> Relays;
	UPROPERTY() TObjectPtr<UEditableTextBox> SeedBox;
	UPROPERTY() TObjectPtr<UButton> SameWizardButton;
	UPROPERTY() TObjectPtr<UButton> NewWizardButton;
	UPROPERTY() TObjectPtr<UButton> WeaveButton;
	UPROPERTY() TObjectPtr<UButton> StayButton;
	UPROPERTY() TObjectPtr<UScrollBox> KnowledgeScroll;
	UPROPERTY() TArray<TObjectPtr<UButton>> PresetButtons;
	UPROPERTY() TObjectPtr<UVerticalBox> KnowledgeList;
	UPROPERTY() TObjectPtr<UTextBlock> CountLine;
	UPROPERTY() TMap<FName, TObjectPtr<UCheckBox>> TickBoxes;
};
