// Arcane Realms: The Worldweaver
// Tab with Conjure or Summon Structure in hand: the build menu. Categories down the left, a Find box, and a card for
// every piece (or structure) with a small picture drawn from its own shapes (UI/WWPiecePictures). Clicking a card
// takes that piece in hand; the mouse wheel still steps through them one by one outside the menu.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WWBuildMenuWidget.generated.h"

class UButton;
class UEditableTextBox;
class UImage;
class UScrollBox;
class UTextBlock;
class UTexture2D;
class UUniformGridPanel;
class UVerticalBox;
class UWWUIRelay;

UCLASS()
class ARCANEREALMS_API UWWBuildMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The catalogue index picked, or -1 when the menu closes without a pick. */
	TFunction<void(int32)> OnPick;

	/** Opens on pieces or structures, showing the selected one's category. */
	void Open(bool bInStructures, int32 Selected);

	// For the playtests.
	bool IsStructures() const { return bStructures; }
	UButton* GetCard(int32 Index) const;
	UButton* GetCategoryButton(const FString& Name) const;
	UEditableTextBox* GetFindBox() const { return FindBox; }
	const TArray<int32>& GetShown() const { return Shown; }
	/** Pictures still to draw (they are drawn a few each frame). */
	int32 PicturesPending() const { return Pending.Num(); }
	FString GetCategory() const { return Category; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	void Build();
	void FillCategories();
	void Fill();
	UButton* Card(int32 Index);
	void Pick(int32 Index);
	void Close();

	bool bStructures = false;
	int32 Selected = -1;
	FString Category;
	FString Find;
	TArray<int32> Shown;
	TArray<int32> Pending;

	UPROPERTY() TArray<TObjectPtr<UWWUIRelay>> Relays;
	UPROPERTY() TObjectPtr<UTextBlock> Title;
	UPROPERTY() TObjectPtr<UTextBlock> CountLine;
	UPROPERTY() TObjectPtr<UEditableTextBox> FindBox;
	UPROPERTY() TObjectPtr<UVerticalBox> CategoryList;
	UPROPERTY() TObjectPtr<UScrollBox> CardScroll;
	UPROPERTY() TObjectPtr<UUniformGridPanel> Grid;
	UPROPERTY() TMap<FString, TObjectPtr<UButton>> CategoryButtons;
	/** Cards and their pictures, keyed by catalogue index; structures are stored at -1 - index. */
	UPROPERTY() TMap<int32, TObjectPtr<UButton>> Cards;
	UPROPERTY() TMap<int32, TObjectPtr<UImage>> Images;
	UPROPERTY() TMap<int32, TObjectPtr<UTexture2D>> Pictures;
};
