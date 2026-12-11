// Arcane Realms: The Worldweaver
#include "UI/WWBuildMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Building/WWBuildCatalog.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Engine/Texture2D.h"
#include "UI/WWPiecePictures.h"
#include "UI/WWUIKit.h"

using namespace WWUI;

namespace
{
	const int32 GColumns = 7;
	const int32 GPicture = 112;
	const TCHAR* GAll = TEXT("Everything");

	int32 Key(bool bStructures, int32 Index) { return bStructures ? -1 - Index : Index; }
}

TSharedRef<SWidget> UWWBuildMenuWidget::RebuildWidget()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (!WidgetTree->RootWidget)
	{
		Build();
	}
	return Super::RebuildWidget();
}

void UWWBuildMenuWidget::Build()
{
	SetIsFocusable(true);
	UWidgetTree* T = WidgetTree;
	UPanelWidget* Frame = ScreenFrame(T, 1500.f, 930.f, 0.45f);
	UBorder* Cover = Panel(T, Leather, 14.f, FMargin(14.f));
	Frame->AddChild(Cover);
	UBorder* Paper = Panel(T, Parchment, 8.f, FMargin(30.f, 22.f));
	Cover->AddChild(Paper);
	UVerticalBox* Body = T->ConstructWidget<UVerticalBox>();
	Paper->AddChild(Body);

	auto Relay = [this]() { UWWUIRelay* R = NewObject<UWWUIRelay>(this); Relays.Add(R); return R; };

	UHorizontalBox* Top = T->ConstructWidget<UHorizontalBox>();
	AddTo(Body, Top, FMargin(0.f, 0.f, 0.f, 4.f));
	Title = Text(T, TEXT(""), 30, Rubric, false, TEXT("Bold"));
	AddTo(Top, Title, FMargin(0.f, 0.f, 16.f, 0.f), true);
	AddTo(Top, Text(T, TEXT("Find"), 17, Ink, false, TEXT("Bold")), FMargin(0.f, 6.f, 10.f, 0.f));
	FindBox = LineBox(T, TEXT(""), TEXT("part of a name"), 17);
	USizeBox* FindSize = T->ConstructWidget<USizeBox>();
	FindSize->SetWidthOverride(300.f);
	FindSize->AddChild(FindBox);
	AddTo(Top, FindSize, FMargin(0.f, 0.f, 12.f, 0.f));
	UWWUIRelay* FindRelay = Relay();
	FindRelay->OnText = [this](const FText& Typed)
	{
		const FString Now = Typed.ToString().TrimStartAndEnd();
		if (Now != Find) { Find = Now; Fill(); }
	};
	FindBox->OnTextChanged.AddDynamic(FindRelay, &UWWUIRelay::TextChanged);
	UButton* CloseButton = Button(T, TEXT("Close"), 16, false);
	AddTo(Top, CloseButton);
	UWWUIRelay* CloseRelay = Relay();
	CloseRelay->OnClick = [this]() { Close(); };
	CloseButton->OnClicked.AddDynamic(CloseRelay, &UWWUIRelay::Clicked);

	CountLine = Text(T, TEXT(""), 14, InkFaint, true, TEXT("Italic"));
	AddTo(Body, CountLine, FMargin(0.f, 0.f, 0.f, 8.f));

	UHorizontalBox* Middle = T->ConstructWidget<UHorizontalBox>();
	AddTo(Body, Middle, FMargin(0.f), true);
	USizeBox* Left = T->ConstructWidget<USizeBox>();
	Left->SetWidthOverride(300.f);
	Cast<UHorizontalBoxSlot>(AddTo(Middle, Left, FMargin(0.f, 0.f, 14.f, 0.f))->Slot)->SetVerticalAlignment(VAlign_Fill);
	UBorder* LeftPaper = Panel(T, ParchmentDark * FLinearColor(1.f, 1.f, 1.f, 0.5f), 6.f, FMargin(8.f));
	Left->AddChild(LeftPaper);
	UScrollBox* LeftScroll = T->ConstructWidget<UScrollBox>();
	LeftPaper->AddChild(LeftScroll);
	CategoryList = T->ConstructWidget<UVerticalBox>();
	LeftScroll->AddChild(CategoryList);

	UBorder* RightPaper = Panel(T, ParchmentDark * FLinearColor(1.f, 1.f, 1.f, 0.35f), 6.f, FMargin(8.f));
	Cast<UHorizontalBoxSlot>(AddTo(Middle, RightPaper, FMargin(0.f), true)->Slot)->SetVerticalAlignment(VAlign_Fill);
	CardScroll = T->ConstructWidget<UScrollBox>();
	RightPaper->AddChild(CardScroll);
	Grid = T->ConstructWidget<UUniformGridPanel>();
	Grid->SetSlotPadding(FMargin(4.f));
	CardScroll->AddChild(Grid);

	AddTo(Body, Text(T, TEXT("Click a card to take it in hand.   Type to find by name; Enter takes the first.   Outside the menu the wheel steps through them.   Tab or Esc closes."),
		13, InkFaint, true), FMargin(0.f, 8.f, 0.f, 0.f));
}

void UWWBuildMenuWidget::Open(bool bInStructures, int32 InSelected)
{
	if (!WidgetTree || !WidgetTree->RootWidget)
	{
		TakeWidget();
	}
	bStructures = bInStructures;
	Selected = InSelected;
	Find.Reset();
	FindBox->SetText(FText::GetEmpty());
	Category = GAll;
	if (!bStructures && FWWBuildCatalog::Pieces().IsValidIndex(Selected))
	{
		Category = FWWBuildCatalog::Pieces()[Selected].Category;
	}
	Title->SetText(FText::FromString(bStructures ? TEXT("Summon a structure") : TEXT("Conjure a piece")));
	FillCategories();
	Fill();
}

void UWWBuildMenuWidget::FillCategories()
{
	UWidgetTree* T = WidgetTree;
	CategoryList->ClearChildren();
	CategoryButtons.Reset();
	TArray<FString> Names;
	Names.Add(GAll);
	if (!bStructures)
	{
		for (const FWWPieceDef& Def : FWWBuildCatalog::Pieces())
		{
			Names.AddUnique(Def.Category);
		}
	}
	for (const FString& Name : Names)
	{
		int32 Count = 0;
		if (bStructures) { Count = FWWBuildCatalog::Structures().Num(); }
		else
		{
			for (const FWWPieceDef& Def : FWWBuildCatalog::Pieces()) { Count += Name == GAll || Def.Category == Name ? 1 : 0; }
		}
		UButton* B = Button(T, FString::Printf(TEXT("%s  (%d)"), *Name, Count), 14, false);
		AddTo(CategoryList, B, FMargin(0.f, 0.f, 0.f, 4.f));
		CategoryButtons.Add(Name, B);
		UWWUIRelay* R = NewObject<UWWUIRelay>(this);
		Relays.Add(R);
		R->OnClick = [this, Name]() { Category = Name; Fill(); };
		B->OnClicked.AddDynamic(R, &UWWUIRelay::Clicked);
	}
}

UButton* UWWBuildMenuWidget::Card(int32 Index)
{
	const int32 K = Key(bStructures, Index);
	if (const TObjectPtr<UButton>* Found = Cards.Find(K))
	{
		return *Found;
	}
	UWidgetTree* T = WidgetTree;
	const FString Name = bStructures ? FWWBuildCatalog::Structures()[Index].DisplayName : FWWBuildCatalog::Pieces()[Index].DisplayName;
	UButton* B = T->ConstructWidget<UWWButton>();
	StyleButton(B, false, false);
	UVerticalBox* Inside = T->ConstructWidget<UVerticalBox>();
	B->AddChild(Inside);
	USizeBox* PictureBox = T->ConstructWidget<USizeBox>();
	PictureBox->SetWidthOverride(GPicture);
	PictureBox->SetHeightOverride(GPicture);
	UImage* Image = T->ConstructWidget<UImage>();
	Image->SetOpacity(0.f);
	PictureBox->AddChild(Image);
	AddTo(Inside, PictureBox, FMargin(4.f, 2.f, 4.f, 2.f));
	UTextBlock* Label = Text(T, Name, 13, Ink, true);
	Label->SetJustification(ETextJustify::Center);
	USizeBox* LabelBox = T->ConstructWidget<USizeBox>();
	LabelBox->SetWidthOverride(GPicture + 8.f);
	LabelBox->SetHeightOverride(36.f);
	LabelBox->AddChild(Label);
	AddTo(Inside, LabelBox);
	UWWUIRelay* R = NewObject<UWWUIRelay>(this);
	Relays.Add(R);
	R->OnClick = [this, Index]() { Pick(Index); };
	B->OnClicked.AddDynamic(R, &UWWUIRelay::Clicked);
	Cards.Add(K, B);
	Images.Add(K, Image);
	return B;
}

void UWWBuildMenuWidget::Fill()
{
	Grid->ClearChildren();
	Shown.Reset();
	Pending.Reset();
	const int32 Total = bStructures ? FWWBuildCatalog::Structures().Num() : FWWBuildCatalog::Pieces().Num();
	auto InCategory = [this](int32 I) { return Category == GAll || (!bStructures && FWWBuildCatalog::Pieces()[I].Category == Category); };
	// What is found searches everything, but lists the open category's pieces first, so Enter takes the likely one.
	TArray<int32> Order;
	for (int32 Pass = 0; Pass < (Find.IsEmpty() ? 1 : 2); ++Pass)
	{
		for (int32 I = 0; I < Total; ++I)
		{
			const FString& Name = bStructures ? FWWBuildCatalog::Structures()[I].DisplayName : FWWBuildCatalog::Pieces()[I].DisplayName;
			const bool bWanted = Find.IsEmpty() ? InCategory(I) : (Name.Contains(Find) && InCategory(I) == (Pass == 0));
			if (bWanted)
			{
				Order.Add(I);
			}
		}
	}
	for (const int32 I : Order)
	{
		UButton* B = Card(I);
		StyleButton(B, false, I == Selected);
		UUniformGridSlot* GridSlot = Grid->AddChildToUniformGrid(B, Shown.Num() / GColumns, Shown.Num() % GColumns);
		GridSlot->SetHorizontalAlignment(HAlign_Fill);
		GridSlot->SetVerticalAlignment(VAlign_Fill);
		Shown.Add(I);
		if (!Pictures.Contains(Key(bStructures, I)))
		{
			Pending.Add(I);
		}
	}
	for (const TPair<FString, TObjectPtr<UButton>>& Pair : CategoryButtons)
	{
		StyleButton(Pair.Value, false, Find.IsEmpty() && Pair.Key == Category);
	}
	CountLine->SetText(FText::FromString(Find.IsEmpty()
		? FString::Printf(TEXT("%d %s in %s."), Shown.Num(), bStructures ? TEXT("structures") : TEXT("pieces"), Category == GAll ? TEXT("all") : *Category.ToLower())
		: FString::Printf(TEXT("%d found for \"%s\"."), Shown.Num(), *Find)));
	CardScroll->ScrollToStart();
}

void UWWBuildMenuWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	// A few pictures a frame, within about 8 ms, so opening the menu never stalls the game.
	const double Start = FPlatformTime::Seconds();
	while (Pending.Num() > 0 && FPlatformTime::Seconds() - Start < 0.008)
	{
		const int32 Index = Pending[0];
		Pending.RemoveAt(0);
		const int32 K = Key(bStructures, Index);
		UTexture2D* Picture = bStructures ? WWPiecePictures::Structure(this, FWWBuildCatalog::Structures()[Index], GPicture)
			: WWPiecePictures::Piece(this, FWWBuildCatalog::Pieces()[Index], GPicture);
		Pictures.Add(K, Picture);
		if (const TObjectPtr<UImage>* Image = Images.Find(K); Image && Picture)
		{
			(*Image)->SetBrushFromTexture(Picture, false);
			(*Image)->SetOpacity(1.f);
		}
	}
}

UButton* UWWBuildMenuWidget::GetCard(int32 Index) const
{
	const TObjectPtr<UButton>* Found = Cards.Find(Key(bStructures, Index));
	return Found ? Found->Get() : nullptr;
}

UButton* UWWBuildMenuWidget::GetCategoryButton(const FString& Name) const
{
	const TObjectPtr<UButton>* Found = CategoryButtons.Find(Name.IsEmpty() ? FString(GAll) : Name);
	return Found ? Found->Get() : nullptr;
}

void UWWBuildMenuWidget::Pick(int32 Index)
{
	if (OnPick) { OnPick(Index); }
}

void UWWBuildMenuWidget::Close()
{
	if (OnPick) { OnPick(-1); }
}

FReply UWWBuildMenuWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	SetFocus();
	return FReply::Handled();
}

FReply UWWBuildMenuWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Tab)
	{
		Close();
		return FReply::Handled();
	}
	if ((Event.GetKey() == EKeys::Enter || Event.GetKey() == EKeys::Virtual_Accept) && Shown.Num() > 0 && FindBox->HasKeyboardFocus())
	{
		Pick(Shown[0]);
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}
