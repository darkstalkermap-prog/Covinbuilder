// Arcane Realms: The Worldweaver
// R with the Enchant spell in hand: the settings of one puzzle piece. For something that opens: which threads open
// it and in what order, whether it stays open or closes again after a while, the other way round, a chest's
// contents and a circle's partner. For a trigger: the lectern's word, the bowl's wanted offering, the dial's
// right number, and what it opens. The rules themselves are in Core/WWMechanisms.h.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WWEnchantWidget.generated.h"

class AWWBuildPiece;
class UButton;
class UCheckBox;
class UEditableTextBox;
class UTextBlock;
class UVerticalBox;
class UWWSatchelComponent;
class UWWUIRelay;

UCLASS()
class ARCANEREALMS_API UWWEnchantWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	TFunction<void()> OnDone;
	/** "Puzzle map": the map of the puzzle round this piece. */
	TFunction<void()> OnMap;

	void Open(AWWBuildPiece* Piece, UWWSatchelComponent* Satchel);
	AWWBuildPiece* GetPiece() const { return Piece.Get(); }

	// For the playtests: the controls of the screen as it stands.
	UButton* GetWhenButton(int32 When) const { return WhenButtons.IsValidIndex(When) ? WhenButtons[When] : nullptr; }
	UButton* GetStaysButton(bool bStays) const { return bStays ? StaysButton : ClosesButton; }
	UEditableTextBox* GetSecondsBox() const { return SecondsBox; }
	UCheckBox* GetReversedBox() const { return ReversedBox; }
	UEditableTextBox* GetWordBox() const { return WordBox; }
	UButton* GetNumberButton(int32 N) const { return NumberButtons.IsValidIndex(N) ? NumberButtons[N] : nullptr; }
	UButton* GetWantButton(const FString& ItemId) const;
	UButton* GetPutInButton(const FString& ItemId) const;
	UButton* GetTakeButton(int32 Row) const { return TakeButtons.IsValidIndex(Row) ? TakeButtons[Row] : nullptr; }
	UButton* GetUntieButton(int32 Row) const { return UntieButtons.IsValidIndex(Row) ? UntieButtons[Row] : nullptr; }
	UButton* GetDoneButton() const { return DoneButton; }
	UButton* GetMapButton() const { return MapButton; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	void Build();
	/** Lays the page out afresh for the piece (after anything that changes what is listed). */
	void Refill();
	void ShowState();
	UWWUIRelay* Relay();
	UButton* AddButton(class UPanelWidget* Row, const FString& Label, TFunction<void()> Click, bool bSelected = false, bool bPrimary = false);
	void Heading(const FString& Label, const FString& Note = FString());

	TWeakObjectPtr<AWWBuildPiece> Piece;
	TWeakObjectPtr<UWWSatchelComponent> Satchel;
	float StateClock = 0.f;
	/** Relays made by Build (kept); those after them belong to the page as last laid out. */
	int32 FixedRelays = 0;

	UPROPERTY() TArray<TObjectPtr<UWWUIRelay>> Relays;
	UPROPERTY() TObjectPtr<UTextBlock> Title;
	UPROPERTY() TObjectPtr<UTextBlock> StateLine;
	UPROPERTY() TObjectPtr<UVerticalBox> Content;
	UPROPERTY() TObjectPtr<UButton> DoneButton;
	UPROPERTY() TObjectPtr<UButton> MapButton;
	UPROPERTY() TArray<TObjectPtr<UButton>> WhenButtons;
	UPROPERTY() TObjectPtr<UButton> StaysButton;
	UPROPERTY() TObjectPtr<UButton> ClosesButton;
	UPROPERTY() TObjectPtr<UEditableTextBox> SecondsBox;
	UPROPERTY() TObjectPtr<UCheckBox> ReversedBox;
	UPROPERTY() TObjectPtr<UEditableTextBox> WordBox;
	UPROPERTY() TArray<TObjectPtr<UButton>> NumberButtons;
	UPROPERTY() TMap<FString, TObjectPtr<UButton>> WantButtons;
	UPROPERTY() TMap<FString, TObjectPtr<UButton>> PutInButtons;
	UPROPERTY() TArray<TObjectPtr<UButton>> TakeButtons;
	UPROPERTY() TArray<TObjectPtr<UButton>> UntieButtons;
};

/** R at a password lectern: a line to type the word into. */
UCLASS()
class ARCANEREALMS_API UWWWordWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The word spoken, or unset when the wizard walks away without speaking. */
	TFunction<void(const TOptional<FString>&)> OnDone;

	void Open();

	// For the playtests.
	UEditableTextBox* GetWordBox() const { return WordBox; }
	UButton* GetSpeakButton() const { return SpeakButton; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	void Build();
	void Speak();

	UPROPERTY() TArray<TObjectPtr<UWWUIRelay>> Relays;
	UPROPERTY() TObjectPtr<UEditableTextBox> WordBox;
	UPROPERTY() TObjectPtr<UButton> SpeakButton;
};
