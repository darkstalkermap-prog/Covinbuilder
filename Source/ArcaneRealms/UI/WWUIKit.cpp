// Arcane Realms: The Worldweaver
#include "UI/WWUIKit.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/MultiLineEditableTextBox.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/CoreStyle.h"

#include "Blueprint/UserWidget.h"

void UWWUIRelay::EndTyping()
{
	if (UUserWidget* Screen = GetTypedOuter<UUserWidget>())
	{
		if (!Screen->HasKeyboardFocus())
		{
			Screen->SetFocus();
		}
	}
}

namespace WWUI
{
	const FLinearColor Leather(0.105f, 0.045f, 0.022f, 1.f);
	const FLinearColor LeatherDark(0.055f, 0.024f, 0.013f, 1.f);
	const FLinearColor Gold(0.86f, 0.62f, 0.24f, 1.f);
	const FLinearColor Parchment(0.80f, 0.69f, 0.47f, 1.f);
	const FLinearColor ParchmentDark(0.66f, 0.54f, 0.34f, 1.f);
	const FLinearColor Ink(0.035f, 0.022f, 0.014f, 1.f);
	const FLinearColor InkFaint(0.16f, 0.11f, 0.07f, 1.f);
	const FLinearColor Rubric(0.36f, 0.06f, 0.025f, 1.f);
	const FLinearColor Inks[3] = { FLinearColor(0.03f, 0.02f, 0.015f, 1.f), FLinearColor(0.50f, 0.10f, 0.035f, 1.f), FLinearColor(0.04f, 0.10f, 0.32f, 1.f) };

	FSlateFontInfo Font(int32 Size, const TCHAR* Style)
	{
		return FCoreStyle::GetDefaultFontStyle(Style, Size);
	}

	UTextBlock* Text(UWidgetTree* Tree, const FString& Content, int32 Size, const FLinearColor& Color, bool bWrap, const TCHAR* Style)
	{
		UTextBlock* T = Tree->ConstructWidget<UTextBlock>();
		T->SetText(FText::FromString(Content));
		T->SetFont(Font(Size, Style));
		T->SetColorAndOpacity(FSlateColor(Color));
		T->SetAutoWrapText(bWrap);
		return T;
	}

	UBorder* Panel(UWidgetTree* Tree, const FLinearColor& Color, float Radius, const FMargin& Padding)
	{
		UBorder* B = Tree->ConstructWidget<UBorder>();
		if (Radius > 0.f)
		{
			B->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, Radius));
		}
		else
		{
			B->SetBrush(FSlateColorBrush(FLinearColor::White));
		}
		B->SetBrushColor(Color);
		B->SetPadding(Padding);
		return B;
	}

	void StyleButton(UButton* Button, bool bOnLeather, bool bSelected, bool bPrimary)
	{
		FButtonStyle Style;
		FLinearColor Normal, Hovered, Pressed;
		if (bOnLeather)
		{
			Normal = bSelected ? FLinearColor(0.32f, 0.17f, 0.07f, 1.f) : FLinearColor(0.f, 0.f, 0.f, 0.f);
			Hovered = bSelected ? FLinearColor(0.38f, 0.21f, 0.09f, 1.f) : FLinearColor(0.20f, 0.10f, 0.05f, 1.f);
			Pressed = FLinearColor(0.42f, 0.24f, 0.10f, 1.f);
		}
		else if (bPrimary)
		{
			Normal = FLinearColor(0.30f, 0.07f, 0.03f, 1.f);
			Hovered = FLinearColor(0.40f, 0.10f, 0.04f, 1.f);
			Pressed = FLinearColor(0.22f, 0.05f, 0.02f, 1.f);
		}
		else
		{
			Normal = bSelected ? FLinearColor(0.52f, 0.40f, 0.22f, 1.f) : FLinearColor(0.70f, 0.58f, 0.37f, 1.f);
			Hovered = FLinearColor(0.60f, 0.48f, 0.28f, 1.f);
			Pressed = FLinearColor(0.48f, 0.36f, 0.20f, 1.f);
		}
		const FLinearColor Edge = bOnLeather ? FLinearColor(0.f, 0.f, 0.f, 0.f) : FLinearColor(0.25f, 0.16f, 0.08f, 1.f);
		Style.SetNormal(FSlateRoundedBoxBrush(Normal, 5.f, Edge, bOnLeather ? 0.f : 1.f));
		Style.SetHovered(FSlateRoundedBoxBrush(Hovered, 5.f, Edge, bOnLeather ? 0.f : 1.f));
		Style.SetPressed(FSlateRoundedBoxBrush(Pressed, 5.f, Edge, bOnLeather ? 0.f : 1.f));
		Style.SetDisabled(FSlateRoundedBoxBrush(Normal * FLinearColor(1.f, 1.f, 1.f, 0.4f), 5.f));
		Style.SetNormalPadding(FMargin(10.f, 5.f));
		Style.SetPressedPadding(FMargin(10.f, 6.f, 10.f, 4.f));
		Button->SetStyle(Style);
	}

	UButton* Button(UWidgetTree* Tree, const FString& Label, int32 Size, bool bOnLeather, bool bPrimary, UTextBlock** OutLabel)
	{
		UButton* B = Tree->ConstructWidget<UWWButton>();
		StyleButton(B, bOnLeather, false, bPrimary);
		const FLinearColor Color = bOnLeather ? Parchment : (bPrimary ? FLinearColor(0.93f, 0.84f, 0.62f, 1.f) : Ink);
		UTextBlock* T = Text(Tree, Label, Size, Color, false, bPrimary ? TEXT("Bold") : TEXT("Regular"));
		B->AddChild(T);
		if (OutLabel) { *OutLabel = T; }
		return B;
	}

	static FEditableTextBoxStyle BoxStyle(int32 Size)
	{
		FEditableTextBoxStyle Style;
		const FLinearColor Edge(0.33f, 0.22f, 0.11f, 1.f);
		Style.SetBackgroundImageNormal(FSlateRoundedBoxBrush(FLinearColor(0.88f, 0.79f, 0.58f, 1.f), 4.f, Edge, 1.f));
		Style.SetBackgroundImageHovered(FSlateRoundedBoxBrush(FLinearColor(0.91f, 0.83f, 0.63f, 1.f), 4.f, Edge, 1.f));
		Style.SetBackgroundImageFocused(FSlateRoundedBoxBrush(FLinearColor(0.95f, 0.88f, 0.69f, 1.f), 4.f, Rubric, 1.5f));
		Style.SetBackgroundImageReadOnly(FSlateRoundedBoxBrush(FLinearColor(0.80f, 0.70f, 0.50f, 1.f), 4.f, Edge, 1.f));
		Style.SetPadding(FMargin(8.f, 6.f));
		FTextBlockStyle TextStyle;
		TextStyle.SetFont(Font(Size)).SetColorAndOpacity(FSlateColor(Ink));
		TextStyle.SetSelectedBackgroundColor(FSlateColor(FLinearColor(0.55f, 0.35f, 0.15f, 0.6f)));
		TextStyle.SetHighlightColor(FLinearColor(0.6f, 0.4f, 0.1f, 1.f));
		Style.SetTextStyle(TextStyle);
		Style.SetForegroundColor(FSlateColor(Ink));
		Style.SetFocusedForegroundColor(FSlateColor(Ink));
		return Style;
	}

	UEditableTextBox* LineBox(UWidgetTree* Tree, const FString& Content, const FString& Hint, int32 Size)
	{
		UEditableTextBox* Box = Tree->ConstructWidget<UEditableTextBox>();
		Box->WidgetStyle = BoxStyle(Size);
		Box->SetText(FText::FromString(Content));
		Box->SetHintText(FText::FromString(Hint));
		return Box;
	}

	UMultiLineEditableTextBox* PageBox(UWidgetTree* Tree, const FString& Content, const FString& Hint, int32 Size)
	{
		UMultiLineEditableTextBox* Box = Tree->ConstructWidget<UMultiLineEditableTextBox>();
		Box->WidgetStyle = BoxStyle(Size);
		Box->SetText(FText::FromString(Content));
		Box->SetHintText(FText::FromString(Hint));
		Box->SetAutoWrapText(true);
		return Box;
	}

	UCheckBox* TickBox(UWidgetTree* Tree)
	{
		UCheckBox* Box = Tree->ConstructWidget<UWWCheckBox>();
		FCheckBoxStyle Style = Box->GetWidgetStyle();
		const FLinearColor Edge(0.30f, 0.20f, 0.10f, 1.f);
		const FVector2f Size(20.f, 20.f);
		Style.SetUncheckedImage(FSlateRoundedBoxBrush(FLinearColor(0.90f, 0.82f, 0.62f, 1.f), 3.f, Edge, 1.5f, Size));
		Style.SetUncheckedHoveredImage(FSlateRoundedBoxBrush(FLinearColor(0.95f, 0.88f, 0.70f, 1.f), 3.f, Edge, 1.5f, Size));
		Style.SetUncheckedPressedImage(FSlateRoundedBoxBrush(FLinearColor(0.80f, 0.70f, 0.50f, 1.f), 3.f, Edge, 1.5f, Size));
		Style.SetCheckedImage(FSlateRoundedBoxBrush(Rubric, 3.f, Edge, 1.5f, Size));
		Style.SetCheckedHoveredImage(FSlateRoundedBoxBrush(FLinearColor(0.46f, 0.09f, 0.04f, 1.f), 3.f, Edge, 1.5f, Size));
		Style.SetCheckedPressedImage(FSlateRoundedBoxBrush(FLinearColor(0.28f, 0.05f, 0.02f, 1.f), 3.f, Edge, 1.5f, Size));
		Box->SetWidgetStyle(Style);
		return Box;
	}

	UWidget* Rule(UWidgetTree* Tree, const FLinearColor& Color, float Height)
	{
		USizeBox* Size = Tree->ConstructWidget<USizeBox>();
		Size->SetHeightOverride(Height);
		Size->AddChild(Panel(Tree, Color, 0.f, FMargin(0.f)));
		return Size;
	}

	UWidget* Gap(UWidgetTree* Tree, float Height)
	{
		USpacer* S = Tree->ConstructWidget<USpacer>();
		S->SetSize(FVector2D(1.f, Height));
		return S;
	}

	UPanelWidget* ScreenFrame(UWidgetTree* Tree, float Width, float Height, float Dim)
	{
		UOverlay* Root = Tree->ConstructWidget<UOverlay>();
		Tree->RootWidget = Root;
		UBorder* Backdrop = Panel(Tree, FLinearColor(0.f, 0.f, 0.f, Dim), 0.f, FMargin(0.f));
		if (UOverlaySlot* S = Root->AddChildToOverlay(Backdrop)) { S->SetHorizontalAlignment(HAlign_Fill); S->SetVerticalAlignment(VAlign_Fill); }
		UScaleBox* Fit = Tree->ConstructWidget<UScaleBox>();
		Fit->SetStretch(EStretch::ScaleToFit);
		Fit->SetStretchDirection(EStretchDirection::DownOnly);
		if (UOverlaySlot* S = Root->AddChildToOverlay(Fit))
		{
			S->SetHorizontalAlignment(HAlign_Fill);
			S->SetVerticalAlignment(VAlign_Fill);
			S->SetPadding(FMargin(16.f));
		}
		USizeBox* Frame = Tree->ConstructWidget<USizeBox>();
		Frame->SetWidthOverride(Width);
		Frame->SetHeightOverride(Height);
		Fit->AddChild(Frame);
		return Frame;
	}

	UWidget* AddTo(UPanelWidget* Box, UWidget* Child, const FMargin& Padding, bool bFill)
	{
		UPanelSlot* Slot = Box->AddChild(Child);
		if (UVerticalBoxSlot* V = Cast<UVerticalBoxSlot>(Slot))
		{
			V->SetPadding(Padding);
			if (bFill) { V->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); }
		}
		else if (UHorizontalBoxSlot* H = Cast<UHorizontalBoxSlot>(Slot))
		{
			H->SetPadding(Padding);
			H->SetVerticalAlignment(VAlign_Center);
			if (bFill) { H->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); }
		}
		return Child;
	}
}
