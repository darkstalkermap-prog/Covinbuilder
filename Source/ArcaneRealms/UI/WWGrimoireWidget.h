// Arcane Realms: The Worldweaver
// The grimoire as a screen (J): chapters on the left, the open chapter's pages on the right. The wizard can write a
// note under anything understood, add chapters of their own with free text and a drawing, and reorder chapters.
// Everything written goes straight into UWWKnowledgeComponent, which saves it with the world.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WWGrimoireWidget.generated.h"

class UButton;
class UEditableTextBox;
class UMultiLineEditableTextBox;
class UScrollBox;
class UTextBlock;
class UVerticalBox;
class UWWKnowledgeComponent;
class UWWSketchPad;
class UWWUIRelay;

UCLASS()
class ARCANEREALMS_API UWWGrimoireWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UWWKnowledgeComponent* InKnowledge);
	/** Re-reads the grimoire: the chapter list and the open page. Call when the screen opens. */
	void Refresh();
	void SelectChapter(const FString& Key);
	const FString& GetSelectedKey() const { return Selected; }

	// For the playtests, which press these with Slate mouse and key events.
	UButton* GetChapterButton(const FString& Key) const;
	UButton* GetNewChapterButton() const { return NewChapterButton; }
	UButton* GetMoveButton(int32 Direction) const { return Direction < 0 ? MoveUpButton : MoveDownButton; }
	UEditableTextBox* GetTitleBox() const { return TitleBox; }
	UMultiLineEditableTextBox* GetTextBox() const { return TextBox; }
	UWWSketchPad* GetSketchPad() const { return Sketch; }
	UButton* GetInkButton(int32 Ink) const { return InkButtons.IsValidIndex(Ink) ? InkButtons[Ink] : nullptr; }
	UButton* GetUndoButton() const { return UndoButton; }
	/** The note box under an idea on the open page. */
	UMultiLineEditableTextBox* GetNoteBox(FName Topic) const;
	UScrollBox* GetPageScroll() const { return PageScroll; }
	/** A short line under the chapter list ("no blank pages left"). */
	void SetNotice(const FString& Notice);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	void BuildFrame();
	void BuildList();
	void BuildPage();
	void BuildDisciplinePage(const FString& Discipline);
	void BuildQuestionsPage();
	void BuildLinesPage(const TArray<FString>& Lines, const FString& Empty);
	void BuildRecipesPage();
	void BuildOwnPage(int32 Id);
	void Close();
	/** True while the wizard is typing in one of the page's boxes (then letters and arrows belong to the box). */
	static bool IsTyping();
	UWWUIRelay* Relay(bool bPage);

	TWeakObjectPtr<UWWKnowledgeComponent> Knowledge;
	FString Selected;
	/** Own chapter whose "clear drawing" / "tear out" was pressed once and waits for a second press. */
	int32 ClearArmed = 0;
	int32 TearArmed = 0;

	UPROPERTY() TArray<TObjectPtr<UWWUIRelay>> ListRelays;
	UPROPERTY() TArray<TObjectPtr<UWWUIRelay>> PageRelays;
	UPROPERTY() TObjectPtr<UVerticalBox> ChapterList;
	UPROPERTY() TObjectPtr<UVerticalBox> Page;
	UPROPERTY() TObjectPtr<UScrollBox> PageScroll;
	UPROPERTY() TObjectPtr<UTextBlock> PageTitle;
	UPROPERTY() TObjectPtr<UTextBlock> ModeLine;
	UPROPERTY() TObjectPtr<UTextBlock> NoticeLine;
	UPROPERTY() TObjectPtr<UButton> NewChapterButton;
	UPROPERTY() TObjectPtr<UButton> MoveUpButton;
	UPROPERTY() TObjectPtr<UButton> MoveDownButton;
	UPROPERTY() TMap<FString, TObjectPtr<UButton>> ChapterButtons;
	UPROPERTY() TMap<FString, TObjectPtr<UTextBlock>> ChapterLabels;
	UPROPERTY() TObjectPtr<UEditableTextBox> TitleBox;
	UPROPERTY() TObjectPtr<UMultiLineEditableTextBox> TextBox;
	UPROPERTY() TObjectPtr<UWWSketchPad> Sketch;
	UPROPERTY() TArray<TObjectPtr<UButton>> InkButtons;
	UPROPERTY() TObjectPtr<UButton> UndoButton;
	UPROPERTY() TMap<FName, TObjectPtr<UMultiLineEditableTextBox>> NoteBoxes;
};
