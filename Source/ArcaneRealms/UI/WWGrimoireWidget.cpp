// Arcane Realms: The Worldweaver
#include "UI/WWGrimoireWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/MultiLineEditableTextBox.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Core/WWItems.h"
#include "Framework/Application/SlateApplication.h"
#include "Items/WWSatchelComponent.h"
#include "Knowledge/WWKnowledgeComponent.h"
#include "UI/WWSketchPad.h"
#include "UI/WWUIKit.h"

using namespace WWUI;

namespace
{
	FString Ansi(const char* S) { return FString(ANSI_TO_TCHAR(S ? S : "")); }
}

void UWWGrimoireWidget::Setup(UWWKnowledgeComponent* InKnowledge)
{
	Knowledge = InKnowledge;
	SetIsFocusable(true);
}

UWWUIRelay* UWWGrimoireWidget::Relay(bool bPage)
{
	UWWUIRelay* R = NewObject<UWWUIRelay>(this);
	(bPage ? PageRelays : ListRelays).Add(R);
	return R;
}

TSharedRef<SWidget> UWWGrimoireWidget::RebuildWidget()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (!WidgetTree->RootWidget)
	{
		BuildFrame();
	}
	return Super::RebuildWidget();
}

void UWWGrimoireWidget::BuildFrame()
{
	UWidgetTree* T = WidgetTree;
	// The world shows dimly behind the book.
	UPanelWidget* Frame = ScreenFrame(T, 1560.f, 900.f, 0.55f);

	UBorder* Cover = Panel(T, Leather, 14.f, FMargin(16.f));
	Frame->AddChild(Cover);
	UHorizontalBox* Spread = T->ConstructWidget<UHorizontalBox>();
	Cover->AddChild(Spread);

	// Left: the chapters.
	USizeBox* LeftSize = T->ConstructWidget<USizeBox>();
	LeftSize->SetWidthOverride(360.f);
	AddTo(Spread, LeftSize, FMargin(0.f, 0.f, 14.f, 0.f));
	Cast<UHorizontalBoxSlot>(LeftSize->Slot)->SetVerticalAlignment(VAlign_Fill);
	UBorder* LeftPanel = Panel(T, LeatherDark, 10.f, FMargin(14.f, 12.f));
	LeftSize->AddChild(LeftPanel);
	UVerticalBox* Left = T->ConstructWidget<UVerticalBox>();
	LeftPanel->AddChild(Left);
	AddTo(Left, Text(T, TEXT("Grimoire"), 34, Gold, false, TEXT("Bold")));
	ModeLine = Text(T, TEXT(""), 13, Parchment * 0.8f, true, TEXT("Italic"));
	AddTo(Left, ModeLine, FMargin(0.f, 2.f, 0.f, 8.f));
	AddTo(Left, Rule(T, Gold * FLinearColor(1.f, 1.f, 1.f, 0.5f), 1.5f), FMargin(0.f, 0.f, 0.f, 8.f));
	UScrollBox* ListScroll = T->ConstructWidget<UScrollBox>();
	AddTo(Left, ListScroll, FMargin(0.f), true);
	ChapterList = T->ConstructWidget<UVerticalBox>();
	ListScroll->AddChild(ChapterList);
	AddTo(Left, Rule(T, Gold * FLinearColor(1.f, 1.f, 1.f, 0.5f), 1.5f), FMargin(0.f, 8.f));
	UHorizontalBox* MoveRow = T->ConstructWidget<UHorizontalBox>();
	AddTo(Left, MoveRow);
	MoveUpButton = Button(T, TEXT("Move up"), 15, true);
	MoveDownButton = Button(T, TEXT("Move down"), 15, true);
	AddTo(MoveRow, MoveUpButton, FMargin(0.f, 0.f, 6.f, 0.f), true);
	AddTo(MoveRow, MoveDownButton, FMargin(0.f), true);
	NewChapterButton = Button(T, TEXT("+  A chapter of my own"), 16, true);
	AddTo(Left, NewChapterButton, FMargin(0.f, 6.f, 0.f, 6.f));
	NoticeLine = Text(T, TEXT(""), 14, Gold, true, TEXT("Italic"));
	AddTo(Left, NoticeLine, FMargin(0.f, 0.f, 0.f, 4.f));
	AddTo(Left, Text(T, TEXT("Up / Down choose a chapter.   J or Esc closes."), 12, Parchment * 0.7f, true));

	UWWUIRelay* Up = NewObject<UWWUIRelay>(this);
	UWWUIRelay* Down = NewObject<UWWUIRelay>(this);
	UWWUIRelay* Add = NewObject<UWWUIRelay>(this);
	Up->OnClick = [this]() { if (Knowledge.IsValid() && Knowledge->MoveChapter(Selected, -1)) { BuildList(); } };
	Down->OnClick = [this]() { if (Knowledge.IsValid() && Knowledge->MoveChapter(Selected, 1)) { BuildList(); } };
	Add->OnClick = [this]()
	{
		if (!Knowledge.IsValid()) { return; }
		const int32 Id = Knowledge->AddOwnChapter();
		if (Id == 0)
		{
			SetNotice(TEXT("Your grimoire has no blank pages left. Tear out a chapter of your own to make room."));
			return;
		}
		SelectChapter(FString::Printf(TEXT("own:%d"), Id));
	};
	MoveUpButton->OnClicked.AddDynamic(Up, &UWWUIRelay::Clicked);
	MoveDownButton->OnClicked.AddDynamic(Down, &UWWUIRelay::Clicked);
	NewChapterButton->OnClicked.AddDynamic(Add, &UWWUIRelay::Clicked);
	ListRelays.Append({ Up, Down, Add });   // the list's own relays are rebuilt below; these three stay
	ListRelays.SetNum(3);

	// Right: the page.
	UBorder* PagePanel = Panel(T, Parchment, 8.f, FMargin(36.f, 26.f, 30.f, 22.f));
	AddTo(Spread, PagePanel, FMargin(0.f), true);
	Cast<UHorizontalBoxSlot>(PagePanel->Slot)->SetVerticalAlignment(VAlign_Fill);
	UVerticalBox* Right = T->ConstructWidget<UVerticalBox>();
	PagePanel->AddChild(Right);
	PageTitle = Text(T, TEXT(""), 30, Rubric, false, TEXT("Bold"));
	AddTo(Right, PageTitle);
	AddTo(Right, Rule(T, Rubric * FLinearColor(1.f, 1.f, 1.f, 0.6f), 2.f), FMargin(0.f, 6.f, 0.f, 12.f));
	PageScroll = T->ConstructWidget<UScrollBox>();
	AddTo(Right, PageScroll, FMargin(0.f), true);
	Page = T->ConstructWidget<UVerticalBox>();
	PageScroll->AddChild(Page);
	if (UScrollBoxSlot* S = Cast<UScrollBoxSlot>(Page->Slot)) { S->SetPadding(FMargin(0.f, 0.f, 18.f, 0.f)); }
}

void UWWGrimoireWidget::Refresh()
{
	if (!WidgetTree || !WidgetTree->RootWidget)
	{
		TakeWidget();
	}
	if (!Knowledge.IsValid())
	{
		return;
	}
	ModeLine->SetText(FText::FromString(FString::Printf(TEXT("Learning: %s"), UWWKnowledgeComponent::ModeName(Knowledge->GetMode()))));
	TArray<FWWChapterInfo> Chapters;
	Knowledge->GetChapters(Chapters);
	if (!Chapters.ContainsByPredicate([this](const FWWChapterInfo& C) { return C.Key == Selected; }) && Chapters.Num() > 0)
	{
		Selected = Chapters[0].Key;
	}
	BuildList();
	BuildPage();
}

void UWWGrimoireWidget::SetNotice(const FString& Notice)
{
	if (NoticeLine) { NoticeLine->SetText(FText::FromString(Notice)); }
}

void UWWGrimoireWidget::SelectChapter(const FString& Key)
{
	SetNotice(FString());
	Selected = Key;
	ClearArmed = TearArmed = 0;
	BuildList();
	BuildPage();
	if (PageScroll) { PageScroll->ScrollToStart(); }
}

UButton* UWWGrimoireWidget::GetChapterButton(const FString& Key) const
{
	const TObjectPtr<UButton>* Found = ChapterButtons.Find(Key);
	return Found ? Found->Get() : nullptr;
}

UMultiLineEditableTextBox* UWWGrimoireWidget::GetNoteBox(FName Topic) const
{
	const TObjectPtr<UMultiLineEditableTextBox>* Found = NoteBoxes.Find(Topic);
	return Found ? Found->Get() : nullptr;
}

void UWWGrimoireWidget::BuildList()
{
	if (!ChapterList || !Knowledge.IsValid())
	{
		return;
	}
	UWidgetTree* T = WidgetTree;
	ChapterList->ClearChildren();
	ChapterButtons.Reset();
	ChapterLabels.Reset();
	ListRelays.SetNum(FMath::Min(ListRelays.Num(), 3));
	TArray<FWWChapterInfo> Chapters;
	Knowledge->GetChapters(Chapters);
	for (const FWWChapterInfo& C : Chapters)
	{
		UTextBlock* Label = nullptr;
		UButton* B = Button(T, C.Title, 17, true, false, &Label);
		const bool bSelected = C.Key == Selected;
		StyleButton(B, true, bSelected);
		Label->SetColorAndOpacity(FSlateColor(bSelected ? Gold : Parchment));
		if (C.Kind == FWWChapterInfo::Own) { Label->SetFont(Font(17, TEXT("Italic"))); }
		Label->SetAutoWrapText(true);
		// Fill the button, so the name wraps at the list's width (left-aligned wrapping text shrinks to its last wrap).
		if (UButtonSlot* S = Cast<UButtonSlot>(Label->Slot)) { S->SetHorizontalAlignment(HAlign_Fill); }
		Label->SetJustification(ETextJustify::Left);
		AddTo(ChapterList, B, FMargin(0.f, 1.f));
		ChapterButtons.Add(C.Key, B);
		ChapterLabels.Add(C.Key, Label);
		UWWUIRelay* R = Relay(false);
		const FString Key = C.Key;
		R->OnClick = [this, Key]() { SelectChapter(Key); };
		B->OnClicked.AddDynamic(R, &UWWUIRelay::Clicked);
	}
}

void UWWGrimoireWidget::BuildPage()
{
	if (!Page || !Knowledge.IsValid())
	{
		return;
	}
	Page->ClearChildren();
	PageRelays.Reset();
	NoteBoxes.Reset();
	TitleBox = nullptr;
	TextBox = nullptr;
	Sketch = nullptr;
	InkButtons.Reset();
	UndoButton = nullptr;

	TArray<FWWChapterInfo> Chapters;
	Knowledge->GetChapters(Chapters);
	const FWWChapterInfo* Open = Chapters.FindByPredicate([this](const FWWChapterInfo& C) { return C.Key == Selected; });
	if (!Open)
	{
		PageTitle->SetText(FText::FromString(TEXT("Blank pages")));
		return;
	}
	PageTitle->SetText(FText::FromString(Open->Title));
	switch (Open->Kind)
	{
	case FWWChapterInfo::Discipline: BuildDisciplinePage(Open->Key.RightChop(2)); break;
	case FWWChapterInfo::Questions: BuildQuestionsPage(); break;
	case FWWChapterInfo::Experiments: BuildLinesPage(Knowledge->GetExperiments(), TEXT("No experiments yet.")); break;
	case FWWChapterInfo::Keepsakes: BuildLinesPage(Knowledge->GetKeepsakes(), TEXT("Nothing kept yet.")); break;
	case FWWChapterInfo::Recipes: BuildRecipesPage(); break;
	case FWWChapterInfo::Own: BuildOwnPage(Open->OwnId); break;
	}
}

void UWWGrimoireWidget::BuildDisciplinePage(const FString& Discipline)
{
	UWidgetTree* T = WidgetTree;
	for (const FWWKnowledgeRecord& Record : Knowledge->GetRecords())
	{
		const WWKnowledge::FTopic* Topic = UWWKnowledgeComponent::FindTopic(Record.Id);
		if (!Topic || Discipline != Ansi(Topic->Discipline))
		{
			continue;
		}
		AddTo(Page, Text(T, Ansi(Topic->Title), 21, Ink, true, TEXT("Bold")));
		AddTo(Page, Text(T, FString::Printf(TEXT("%s, %s"), UWWKnowledgeComponent::PathPhrase(Record.Path),
			UWWKnowledgeComponent::MasteryPhrase(Knowledge->GetMastery(Record.Id))), 14, InkFaint, false, TEXT("Italic")), FMargin(0.f, 1.f, 0.f, 4.f));
		AddTo(Page, Text(T, Ansi(Topic->Text), 16, Ink, true));
		AddTo(Page, Text(T, TEXT("My note"), 13, Rubric, false, TEXT("Bold")), FMargin(0.f, 8.f, 0.f, 2.f));
		UMultiLineEditableTextBox* Note = PageBox(T, Record.Note, TEXT("Write what you noticed, or what to try next..."), 15);
		USizeBox* NoteSize = T->ConstructWidget<USizeBox>();
		NoteSize->SetMinDesiredHeight(58.f);
		NoteSize->AddChild(Note);
		AddTo(Page, NoteSize, FMargin(0.f, 0.f, 0.f, 22.f));
		NoteBoxes.Add(Record.Id, Note);
		UWWUIRelay* R = Relay(true);
		const FName Id = Record.Id;
		R->OnText = [this, Id](const FText& Text) { if (Knowledge.IsValid()) { Knowledge->SetNote(Id, Text.ToString()); } };
		Note->OnTextChanged.AddDynamic(R, &UWWUIRelay::TextChanged);
	}
}

void UWWGrimoireWidget::BuildQuestionsPage()
{
	UWidgetTree* T = WidgetTree;
	const bool bNatural = Knowledge->GetMode() == EWWKnowledgeMode::Natural;
	AddTo(Page, Text(T, TEXT("Things met but not yet understood. Each rests on something you do not know yet."), 15, InkFaint, true, TEXT("Italic")), FMargin(0.f, 0.f, 0.f, 12.f));
	for (const FName& Question : Knowledge->GetOpenQuestions())
	{
		AddTo(Page, Text(T, UWWKnowledgeComponent::TopicTitle(Question), 19, Ink, true, TEXT("Bold")));
		const WWKnowledge::FTopic* Topic = UWWKnowledgeComponent::FindTopic(Question);
		if (!Topic || bNatural)
		{
			AddTo(Page, Text(T, TEXT("You cannot yet say what it rests on."), 15, InkFaint, true), FMargin(0.f, 2.f, 0.f, 14.f));
			continue;
		}
		for (const char* Prereq : Topic->Prereqs)
		{
			const FName Needed = Prereq ? FName(ANSI_TO_TCHAR(Prereq)) : NAME_None;
			if (Needed.IsNone() || Knowledge->Knows(Needed)) { continue; }
			AddTo(Page, Text(T, FString::Printf(TEXT("Rests on: %s"), *UWWKnowledgeComponent::TopicTitle(Needed)), 15, Ink, true), FMargin(12.f, 2.f, 0.f, 0.f));
			if (const WWKnowledge::FTopic* N = UWWKnowledgeComponent::FindTopic(Needed))
			{
				AddTo(Page, Text(T, FString::Printf(TEXT("Might be met through: %s"), *UWWKnowledgeComponent::RouteSuggestions(N->Paths)), 15, InkFaint, true, TEXT("Italic")), FMargin(12.f, 0.f, 0.f, 0.f));
			}
		}
		AddTo(Page, WWUI::Gap(T, 14.f));
	}
}

void UWWGrimoireWidget::BuildLinesPage(const TArray<FString>& Lines, const FString& Empty)
{
	UWidgetTree* T = WidgetTree;
	if (Lines.Num() == 0)
	{
		AddTo(Page, Text(T, Empty, 16, InkFaint, true, TEXT("Italic")));
	}
	for (const FString& Line : Lines)
	{
		AddTo(Page, Text(T, Line, 16, Ink, true), FMargin(0.f, 0.f, 0.f, 12.f));
	}
}

void UWWGrimoireWidget::BuildRecipesPage()
{
	UWidgetTree* T = WidgetTree;
	AddTo(Page, Text(T, TEXT("What you know how to make, and where. Open the satchel (U) by hand, or press R at a workbench, hearth or cauldron."), 15, InkFaint, true, TEXT("Italic")), FMargin(0.f, 0.f, 0.f, 14.f));
	for (int32 R = 0; R < WWItems::GNumRecipes; ++R)
	{
		const WWItems::FRecipe& Rec = WWItems::GRecipes[R];
		bool bKnown = true;
		for (const char* Need : Rec.Needs) { bKnown = bKnown && (!Need || Knowledge->Knows(FName(ANSI_TO_TCHAR(Need)))); }
		if (!bKnown) { continue; }
		AddTo(Page, Text(T, UWWSatchelComponent::RecipeTitle(Rec), 18, Ink, true, TEXT("Bold")));
		AddTo(Page, Text(T, FString::Printf(TEXT("%s: %s"), *UWWSatchelComponent::PlaceName(Rec.Station), *UWWSatchelComponent::InputsText(Rec)), 15, InkFaint, true), FMargin(0.f, 1.f, 0.f, 12.f));
	}
}

void UWWGrimoireWidget::BuildOwnPage(int32 Id)
{
	UWidgetTree* T = WidgetTree;
	const FWWGrimoireChapter* Chapter = Knowledge->FindOwnChapter(Id);
	if (!Chapter)
	{
		return;
	}
	const FString Key = FString::Printf(TEXT("own:%d"), Id);

	AddTo(Page, Text(T, TEXT("Title"), 13, Rubric, false, TEXT("Bold")), FMargin(0.f, 0.f, 0.f, 2.f));
	TitleBox = LineBox(T, Chapter->Title, TEXT("Name this chapter"), 20);
	AddTo(Page, TitleBox, FMargin(0.f, 0.f, 0.f, 12.f));
	UWWUIRelay* TitleRelay = Relay(true);
	TitleRelay->OnText = [this, Id, Key](const FText& Text)
	{
		if (!Knowledge.IsValid()) { return; }
		Knowledge->SetOwnTitle(Id, Text.ToString());
		const FString Shown = Text.ToString().IsEmpty() ? FString(TEXT("Untitled")) : Text.ToString().Left(60);
		PageTitle->SetText(FText::FromString(Shown));
		if (const TObjectPtr<UTextBlock>* Label = ChapterLabels.Find(Key)) { (*Label)->SetText(FText::FromString(Shown)); }
	};
	TitleBox->OnTextChanged.AddDynamic(TitleRelay, &UWWUIRelay::TextChanged);

	AddTo(Page, Text(T, TEXT("Pages"), 13, Rubric, false, TEXT("Bold")), FMargin(0.f, 0.f, 0.f, 2.f));
	TextBox = PageBox(T, Chapter->Text, TEXT("Write anything: the way to the river, a recipe of your own, a riddle you could not answer..."), 16);
	USizeBox* TextSize = T->ConstructWidget<USizeBox>();
	TextSize->SetMinDesiredHeight(150.f);
	TextSize->AddChild(TextBox);
	AddTo(Page, TextSize, FMargin(0.f, 0.f, 0.f, 14.f));
	UWWUIRelay* TextRelay = Relay(true);
	TextRelay->OnText = [this, Id](const FText& Text) { if (Knowledge.IsValid()) { Knowledge->SetOwnText(Id, Text.ToString()); } };
	TextBox->OnTextChanged.AddDynamic(TextRelay, &UWWUIRelay::TextChanged);

	// Drawing tools, then the drawing.
	UHorizontalBox* Tools = T->ConstructWidget<UHorizontalBox>();
	AddTo(Page, Tools, FMargin(0.f, 0.f, 0.f, 6.f));
	AddTo(Tools, Text(T, TEXT("Drawing"), 13, Rubric, false, TEXT("Bold")), FMargin(0.f, 0.f, 14.f, 0.f));
	static const TCHAR* InkNames[] = { TEXT("Ink"), TEXT("Red ochre"), TEXT("Woad blue") };
	Sketch = T->ConstructWidget<UWWSketchPad>();
	for (int32 I = 0; I < 3; ++I)
	{
		UTextBlock* Label = nullptr;
		UButton* B = Button(T, InkNames[I], 14, false, false, &Label);
		Label->SetColorAndOpacity(FSlateColor(I == 0 ? Ink : Inks[I]));
		StyleButton(B, false, I == Sketch->Ink);
		AddTo(Tools, B, FMargin(0.f, 0.f, 6.f, 0.f));
		InkButtons.Add(B);
		UWWUIRelay* R = Relay(true);
		R->OnClick = [this, I]()
		{
			if (!Sketch) { return; }
			Sketch->Ink = I;
			for (int32 J = 0; J < InkButtons.Num(); ++J) { StyleButton(InkButtons[J], false, J == I); }
		};
		B->OnClicked.AddDynamic(R, &UWWUIRelay::Clicked);
	}
	UndoButton = Button(T, TEXT("Undo line"), 14, false);
	AddTo(Tools, UndoButton, FMargin(18.f, 0.f, 6.f, 0.f));
	UTextBlock* ClearLabel = nullptr;
	UButton* Clear = Button(T, TEXT("Clear drawing"), 14, false, false, &ClearLabel);
	AddTo(Tools, Clear);
	UWWUIRelay* UndoRelay = Relay(true);
	UndoRelay->OnClick = [this, Id]() { if (Knowledge.IsValid()) { Knowledge->UndoStroke(Id); } };
	UndoButton->OnClicked.AddDynamic(UndoRelay, &UWWUIRelay::Clicked);
	UWWUIRelay* ClearRelay = Relay(true);
	ClearRelay->OnClick = [this, Id, ClearLabel]()
	{
		if (!Knowledge.IsValid()) { return; }
		if (ClearArmed == Id) { Knowledge->ClearStrokes(Id); ClearArmed = 0; ClearLabel->SetText(FText::FromString(TEXT("Clear drawing"))); }
		else { ClearArmed = Id; ClearLabel->SetText(FText::FromString(TEXT("Press again to clear"))); }
	};
	Clear->OnClicked.AddDynamic(ClearRelay, &UWWUIRelay::Clicked);

	Sketch->OnPenDown = [this]() { if (!HasKeyboardFocus()) { SetFocus(); } };
	TWeakObjectPtr<UWWKnowledgeComponent> WeakKnowledge = Knowledge;
	Sketch->GetStrokes = [WeakKnowledge, Id]() -> const TArray<FWWSketchStroke>*
	{
		const FWWGrimoireChapter* C = WeakKnowledge.IsValid() ? WeakKnowledge->FindOwnChapter(Id) : nullptr;
		return C ? &C->Strokes : nullptr;
	};
	Sketch->OnStroke = [this, Id](const FWWSketchStroke& Stroke)
	{
		if (Knowledge.IsValid() && !Knowledge->AddStroke(Id, Stroke))
		{
			SetNotice(TEXT("There is no room left on this page for more lines."));
		}
	};
	USizeBox* PadSize = T->ConstructWidget<USizeBox>();
	PadSize->SetWidthOverride(880.f);
	PadSize->SetHeightOverride(400.f);
	PadSize->AddChild(Sketch);
	AddTo(Page, PadSize, FMargin(0.f, 0.f, 0.f, 18.f));

	UTextBlock* TearLabel = nullptr;
	UButton* Tear = Button(T, TEXT("Tear out this chapter"), 14, false, false, &TearLabel);
	UHorizontalBox* TearRow = T->ConstructWidget<UHorizontalBox>();
	AddTo(TearRow, Tear);
	AddTo(Page, TearRow, FMargin(0.f, 0.f, 0.f, 10.f));
	UWWUIRelay* TearRelay = Relay(true);
	TearRelay->OnClick = [this, Id, TearLabel]()
	{
		if (!Knowledge.IsValid()) { return; }
		if (TearArmed != Id) { TearArmed = Id; TearLabel->SetText(FText::FromString(TEXT("Press again to tear it out for good"))); return; }
		TearArmed = 0;
		Knowledge->RemoveOwnChapter(Id);
		Selected.Reset();
		Refresh();
	};
	Tear->OnClicked.AddDynamic(TearRelay, &UWWUIRelay::Clicked);
}

FReply UWWGrimoireWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	// A click on the page or the dim world behind it stops typing and stays in the book (it must not reach the game).
	SetFocus();
	return FReply::Handled();
}

bool UWWGrimoireWidget::IsTyping()
{
	if (!FSlateApplication::IsInitialized())
	{
		return false;
	}
	const TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetKeyboardFocusedWidget();
	const FName Type = Focused.IsValid() ? Focused->GetType() : NAME_None;
	return Type == FName(TEXT("SEditableText")) || Type == FName(TEXT("SMultiLineEditableText"));
}

void UWWGrimoireWidget::Close()
{
	if (Knowledge.IsValid())
	{
		Knowledge->SetGrimoireOpen(false);
	}
}

FReply UWWGrimoireWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	// Esc first leaves a box being typed in, then closes the book.
	if (Event.GetKey() == EKeys::Escape)
	{
		if (IsTyping())
		{
			SetFocus();
		}
		else
		{
			Close();
		}
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

FReply UWWGrimoireWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (IsTyping())
	{
		return FReply::Unhandled();
	}
	const FKey Key = Event.GetKey();
	if (Key == EKeys::J)
	{
		Close();
		return FReply::Handled();
	}
	if (Key == EKeys::Up || Key == EKeys::Down || Key == EKeys::Left || Key == EKeys::Right)
	{
		TArray<FWWChapterInfo> Chapters;
		if (Knowledge.IsValid()) { Knowledge->GetChapters(Chapters); }
		const int32 At = Chapters.IndexOfByPredicate([this](const FWWChapterInfo& C) { return C.Key == Selected; });
		const int32 Step = (Key == EKeys::Up || Key == EKeys::Left) ? -1 : 1;
		if (Chapters.Num() > 0)
		{
			SelectChapter(Chapters[((At < 0 ? 0 : At) + Step + Chapters.Num()) % Chapters.Num()].Key);
		}
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geometry, Event);
}
