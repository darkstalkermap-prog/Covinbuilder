// Arcane Realms: The Worldweaver
// Building blocks for the game's UMG screens, made in C++ (there are no widget Blueprints): the grimoire's
// colours and fonts, buttons, text and text boxes, and a small object that turns a widget event into a call.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Fonts/SlateFontInfo.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "WWUIKit.generated.h"

class UBorder;
class UEditableTextBox;
class UMultiLineEditableTextBox;
class UPanelWidget;
class UTextBlock;
class UWidget;
class UWidgetTree;

/** Turns a widget's event (button click, text change, tick box) into a C++ call; kept alive by the screen that made it. */
UCLASS()
class ARCANEREALMS_API UWWUIRelay : public UObject
{
	GENERATED_BODY()

public:
	TFunction<void()> OnClick;
	TFunction<void(const FText&)> OnText;
	TFunction<void(bool)> OnCheck;
	TFunction<void(float)> OnValue;

	/** A click or a tick ends typing in a text box: the screen that made the relay takes the keyboard back. */
	void EndTyping();

	UFUNCTION() void Clicked() { EndTyping(); if (OnClick) { OnClick(); } }
	UFUNCTION() void TextChanged(const FText& Text) { if (OnText) { OnText(Text); } }
	UFUNCTION() void TextCommitted(const FText& Text, ETextCommit::Type Method) { if (OnText) { OnText(Text); } }
	UFUNCTION() void Checked(bool bChecked) { EndTyping(); if (OnCheck) { OnCheck(bChecked); } }
	UFUNCTION() void ValueChanged(float Value) { if (OnValue) { OnValue(Value); } }
};

/** A button that never takes the keyboard: the screen keeps it, so J, Esc and the arrows always reach the screen. */
UCLASS()
class ARCANEREALMS_API UWWButton : public UButton
{
	GENERATED_BODY()

public:
	UWWButton(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) { InitIsFocusable(false); }
};

UCLASS()
class ARCANEREALMS_API UWWCheckBox : public UCheckBox
{
	GENERATED_BODY()

public:
	UWWCheckBox(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) { InitIsFocusable(false); }
};

namespace WWUI
{
	// The grimoire's palette: leather covers, parchment pages, iron-gall ink.
	extern const FLinearColor Leather;
	extern const FLinearColor LeatherDark;
	extern const FLinearColor Gold;
	extern const FLinearColor Parchment;
	extern const FLinearColor ParchmentDark;
	extern const FLinearColor Ink;
	extern const FLinearColor InkFaint;
	extern const FLinearColor Rubric;
	/** The drawing inks: ink, red ochre, woad blue. */
	extern const FLinearColor Inks[3];

	/** Engine Slate fonts (always shipped with a game): "Regular", "Bold", "Italic", "Light". */
	FSlateFontInfo Font(int32 Size, const TCHAR* Style = TEXT("Regular"));

	UTextBlock* Text(UWidgetTree* Tree, const FString& Content, int32 Size, const FLinearColor& Color, bool bWrap = false, const TCHAR* Style = TEXT("Regular"));
	UBorder* Panel(UWidgetTree* Tree, const FLinearColor& Color, float Radius, const FMargin& Padding);
	/** A button with a text label. Primary buttons are filled; others are outlined on the page. */
	UButton* Button(UWidgetTree* Tree, const FString& Label, int32 Size, bool bOnLeather, bool bPrimary = false, UTextBlock** OutLabel = nullptr);
	void StyleButton(UButton* Button, bool bOnLeather, bool bSelected, bool bPrimary = false);
	UEditableTextBox* LineBox(UWidgetTree* Tree, const FString& Content, const FString& Hint, int32 Size);
	UMultiLineEditableTextBox* PageBox(UWidgetTree* Tree, const FString& Content, const FString& Hint, int32 Size);
	UCheckBox* TickBox(UWidgetTree* Tree);
	/** A thin rule across the page. */
	UWidget* Rule(UWidgetTree* Tree, const FLinearColor& Color, float Height = 2.f);
	UWidget* Gap(UWidgetTree* Tree, float Height);
	/** A screen's frame: a dim backdrop over the world and a box of the given design size (at 1080 lines), shrunk to fit smaller windows. */
	UPanelWidget* ScreenFrame(UWidgetTree* Tree, float Width, float Height, float Dim);

	/** Adds Child to a vertical or horizontal box with padding; returns the child. */
	UWidget* AddTo(UPanelWidget* Box, UWidget* Child, const FMargin& Padding = FMargin(0.f), bool bFill = false);
}
