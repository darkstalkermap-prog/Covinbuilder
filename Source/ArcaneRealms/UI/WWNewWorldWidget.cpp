// Arcane Realms: The Worldweaver
#include "UI/WWNewWorldWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Game/WWGameMode.h"
#include "UI/WWUIKit.h"

using namespace WWUI;

TSharedRef<SWidget> UWWNewWorldWidget::RebuildWidget()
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

void UWWNewWorldWidget::Build()
{
	SetIsFocusable(true);
	UWidgetTree* T = WidgetTree;
	UPanelWidget* Frame = ScreenFrame(T, 1180.f, 940.f, 0.6f);
	UBorder* Cover = Panel(T, Leather, 14.f, FMargin(14.f));
	Frame->AddChild(Cover);
	UBorder* Paper = Panel(T, Parchment, 8.f, FMargin(36.f, 26.f));
	Cover->AddChild(Paper);
	UVerticalBox* Body = T->ConstructWidget<UVerticalBox>();
	Paper->AddChild(Body);

	auto Relay = [this]() { UWWUIRelay* R = NewObject<UWWUIRelay>(this); Relays.Add(R); return R; };

	AddTo(Body, Text(T, TEXT("A new world"), 32, Rubric, false, TEXT("Bold")));
	AddTo(Body, Text(T, TEXT("The land is woven afresh from a seed: new hills, rivers, woods and mysteries. Nothing is saved until you press F5."), 16, InkFaint, true, TEXT("Italic")), FMargin(0.f, 2.f, 0.f, 10.f));

	UHorizontalBox* SeedRow = T->ConstructWidget<UHorizontalBox>();
	AddTo(Body, SeedRow, FMargin(0.f, 0.f, 0.f, 12.f));
	AddTo(SeedRow, Text(T, TEXT("Seed"), 17, Ink, false, TEXT("Bold")), FMargin(0.f, 0.f, 12.f, 0.f));
	SeedBox = LineBox(T, TEXT(""), TEXT("a number"), 17);
	USizeBox* SeedSize = T->ConstructWidget<USizeBox>();
	SeedSize->SetWidthOverride(200.f);
	SeedSize->AddChild(SeedBox);
	AddTo(SeedRow, SeedSize, FMargin(0.f, 0.f, 10.f, 0.f));
	UButton* Another = Button(T, TEXT("Another seed"), 15, false);
	AddTo(SeedRow, Another);
	UWWUIRelay* AnotherRelay = Relay();
	AnotherRelay->OnClick = [this]() { SeedBox->SetText(FText::AsNumber(FMath::RandRange(1, 999999), &FNumberFormattingOptions::DefaultNoGrouping())); };
	Another->OnClicked.AddDynamic(AnotherRelay, &UWWUIRelay::Clicked);

	AddTo(Body, Text(T, TEXT("Who walks into it?"), 19, Ink, false, TEXT("Bold")), FMargin(0.f, 4.f, 0.f, 6.f));
	UHorizontalBox* WhoRow = T->ConstructWidget<UHorizontalBox>();
	AddTo(Body, WhoRow, FMargin(0.f, 0.f, 0.f, 4.f));
	SameWizardButton = Button(T, TEXT("The same wizard"), 17, false);
	NewWizardButton = Button(T, TEXT("A new wizard"), 17, false);
	AddTo(WhoRow, SameWizardButton, FMargin(0.f, 0.f, 8.f, 0.f), true);
	AddTo(WhoRow, NewWizardButton, FMargin(0.f), true);
	UWWUIRelay* SameRelay = Relay();
	SameRelay->OnClick = [this]() { bNewWizard = false; ShowChoice(); };
	SameWizardButton->OnClicked.AddDynamic(SameRelay, &UWWUIRelay::Clicked);
	UWWUIRelay* NewRelay = Relay();
	NewRelay->OnClick = [this]() { bNewWizard = true; ShowChoice(); };
	NewWizardButton->OnClicked.AddDynamic(NewRelay, &UWWUIRelay::Clicked);
	CountLine = Text(T, TEXT(""), 15, InkFaint, true, TEXT("Italic"));
	AddTo(Body, CountLine, FMargin(0.f, 2.f, 0.f, 8.f));

	// What a new wizard already knows.
	UHorizontalBox* Presets = T->ConstructWidget<UHorizontalBox>();
	AddTo(Body, Presets, FMargin(0.f, 0.f, 0.f, 6.f));
	AddTo(Presets, Text(T, TEXT("Already knows:"), 15, Ink, false, TEXT("Bold")), FMargin(0.f, 0.f, 10.f, 0.f));
	static const TCHAR* PresetNames[] = { TEXT("The usual start"), TEXT("Nothing at all"), TEXT("Everything") };
	for (int32 P = 0; P < 3; ++P)
	{
		UButton* B = Button(T, PresetNames[P], 14, false);
		AddTo(Presets, B, FMargin(0.f, 0.f, 6.f, 0.f));
		PresetButtons.Add(B);
		UWWUIRelay* R = Relay();
		R->OnClick = [this, P]() { SetTicked(P == 0 ? WWGrimoire::UsualStart() : (P == 1 ? WWGrimoire::FChoice() : WWGrimoire::Everything())); };
		B->OnClicked.AddDynamic(R, &UWWUIRelay::Clicked);
	}
	UScrollBox* Scroll = T->ConstructWidget<UScrollBox>();
	KnowledgeScroll = Scroll;
	UBorder* ListPaper = Panel(T, ParchmentDark * FLinearColor(1.f, 1.f, 1.f, 0.5f), 6.f, FMargin(14.f, 8.f));
	ListPaper->AddChild(Scroll);
	AddTo(Body, ListPaper, FMargin(0.f, 0.f, 0.f, 12.f), true);
	KnowledgeList = T->ConstructWidget<UVerticalBox>();
	Scroll->AddChild(KnowledgeList);
	for (int32 D = 0; D < WWKnowledge::GNumDisciplines; ++D)
	{
		bool bHeading = false;
		for (int32 I = 0; I < WWKnowledge::GNumTopics; ++I)
		{
			const WWKnowledge::FTopic& Topic = WWKnowledge::GTopics[I];
			if (FCStringAnsi::Strcmp(Topic.Discipline, WWKnowledge::GDisciplines[D]) != 0) { continue; }
			if (!bHeading)
			{
				AddTo(KnowledgeList, Text(T, ANSI_TO_TCHAR(WWKnowledge::GDisciplines[D]), 16, Rubric, false, TEXT("Bold")), FMargin(0.f, 8.f, 0.f, 2.f));
				bHeading = true;
			}
			UHorizontalBox* Row = T->ConstructWidget<UHorizontalBox>();
			AddTo(KnowledgeList, Row, FMargin(10.f, 1.f, 0.f, 1.f));
			UCheckBox* Box = TickBox(T);
			AddTo(Row, Box, FMargin(0.f, 0.f, 8.f, 0.f));
			FString Label = ANSI_TO_TCHAR(Topic.Title);
			TArray<FString> Under;
			for (const std::string& U : WWGrimoire::RestsOn(Topic.Id))
			{
				if (const WWKnowledge::FTopic* UT = WWGrimoire::Topic(U)) { Under.Add(ANSI_TO_TCHAR(UT->Title)); }
			}
			AddTo(Row, Text(T, Label, 15, Ink), FMargin(0.f, 0.f, 10.f, 0.f));
			if (Under.Num() > 0)
			{
				AddTo(Row, Text(T, TEXT("rests on ") + FString::Join(Under, TEXT(", ")), 13, InkFaint, false, TEXT("Italic")));
			}
			const FName Id(ANSI_TO_TCHAR(Topic.Id));
			TickBoxes.Add(Id, Box);
			UWWUIRelay* R = Relay();
			const std::string Key = Topic.Id;
			R->OnCheck = [this, Key](bool bOn)
			{
				WWGrimoire::FChoice Next = Choice;
				if (bOn) { WWGrimoire::Select(Next, Key); } else { WWGrimoire::Deselect(Next, Key); }
				SetTicked(Next);
			};
			Box->OnCheckStateChanged.AddDynamic(R, &UWWUIRelay::Checked);
		}
	}

	UHorizontalBox* Bottom = T->ConstructWidget<UHorizontalBox>();
	AddTo(Body, Bottom);
	AddTo(Bottom, Text(T, TEXT("Ticking an idea also ticks what it rests on.   Esc goes back."), 13, InkFaint, true), FMargin(0.f, 0.f, 12.f, 0.f), true);
	UButton* Stay = Button(T, TEXT("Stay in this world"), 16, false);
	StayButton = Stay;
	AddTo(Bottom, Stay, FMargin(0.f, 0.f, 8.f, 0.f));
	WeaveButton = Button(T, TEXT("Weave the world"), 17, false, true);
	AddTo(Bottom, WeaveButton);
	UWWUIRelay* StayRelay = Relay();
	StayRelay->OnClick = [this]() { if (OnDone) { OnDone(false); } };
	Stay->OnClicked.AddDynamic(StayRelay, &UWWUIRelay::Clicked);
	UWWUIRelay* WeaveRelay = Relay();
	WeaveRelay->OnClick = [this]() { Weave(); };
	WeaveButton->OnClicked.AddDynamic(WeaveRelay, &UWWUIRelay::Clicked);
}

void UWWNewWorldWidget::Open(const TArray<FName>& Ticked)
{
	if (!WidgetTree || !WidgetTree->RootWidget)
	{
		TakeWidget();
	}
	SeedBox->SetText(FText::AsNumber(FMath::RandRange(1, 999999), &FNumberFormattingOptions::DefaultNoGrouping()));
	bNewWizard = false;
	WWGrimoire::FChoice Start;
	for (const FName& Id : Ticked) { WWGrimoire::Select(Start, TCHAR_TO_UTF8(*Id.ToString())); }
	SetTicked(Start);
}

UCheckBox* UWWNewWorldWidget::GetTickBox(FName Topic) const
{
	const TObjectPtr<UCheckBox>* Found = TickBoxes.Find(Topic);
	return Found ? Found->Get() : nullptr;
}

TArray<FName> UWWNewWorldWidget::GetTicked() const
{
	TArray<FName> Out;
	for (const std::string& Id : Choice) { Out.Add(FName(UTF8_TO_TCHAR(Id.c_str()))); }
	return Out;
}

void UWWNewWorldWidget::SetTicked(const WWGrimoire::FChoice& InChoice)
{
	Choice = InChoice;
	for (const TPair<FName, TObjectPtr<UCheckBox>>& Pair : TickBoxes)
	{
		Pair.Value->SetIsChecked(Choice.count(TCHAR_TO_UTF8(*Pair.Key.ToString())) > 0);
	}
	ShowChoice();
}

void UWWNewWorldWidget::ShowChoice()
{
	StyleButton(SameWizardButton, false, !bNewWizard);
	StyleButton(NewWizardButton, false, bNewWizard);
	KnowledgeList->SetIsEnabled(bNewWizard);
	for (UButton* B : PresetButtons) { B->SetIsEnabled(bNewWizard); }
	CountLine->SetText(FText::FromString(bNewWizard
		? FString::Printf(TEXT("A new wizard begins with a blank grimoire, a new satchel and plain clothes, knowing %d of the %d ideas below."), static_cast<int32>(Choice.size()), WWKnowledge::GNumTopics)
		: FString(TEXT("The same wizard keeps what they know, their grimoire, clothes and satchel."))));
}

void UWWNewWorldWidget::Weave()
{
	int32 Seed = 0;
	const FString Typed = SeedBox->GetText().ToString().TrimStartAndEnd();
	if (!Typed.IsNumeric() || !LexTryParseString(Seed, *Typed) || Seed <= 0)
	{
		Seed = FMath::RandRange(1, 999999);
	}
	if (AWWGameMode* Mode = AWWGameMode::Get(this))
	{
		const TArray<FName> Known = GetTicked();
		Mode->NewWorld(Seed, bNewWizard ? &Known : nullptr);
	}
	if (OnDone) { OnDone(true); }
}

FReply UWWNewWorldWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	SetFocus();
	return FReply::Handled();
}

FReply UWWNewWorldWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape || (Event.GetKey() == EKeys::F7 && !SeedBox->HasKeyboardFocus()))
	{
		if (OnDone) { OnDone(false); }
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}
