// Arcane Realms: The Worldweaver
#include "UI/WWEnchantWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Building/WWBuildPiece.h"
#include "Building/WWMechanismSubsystem.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Core/WWMechanisms.h"
#include "Items/WWSatchelComponent.h"
#include "UI/WWUIKit.h"

using namespace WWUI;

// ------------------------------------------------------------------ the Enchantment screen

TSharedRef<SWidget> UWWEnchantWidget::RebuildWidget()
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

UWWUIRelay* UWWEnchantWidget::Relay()
{
	UWWUIRelay* R = NewObject<UWWUIRelay>(this);
	Relays.Add(R);
	return R;
}

UButton* UWWEnchantWidget::AddButton(UPanelWidget* Row, const FString& Label, TFunction<void()> Click, bool bSelected, bool bPrimary)
{
	UButton* B = Button(WidgetTree, Label, 15, false, bPrimary);
	StyleButton(B, false, bSelected, bPrimary);
	AddTo(Row, B, FMargin(0.f, 0.f, 6.f, 0.f));
	UWWUIRelay* R = Relay();
	R->OnClick = MoveTemp(Click);
	B->OnClicked.AddDynamic(R, &UWWUIRelay::Clicked);
	return B;
}

void UWWEnchantWidget::Heading(const FString& Label, const FString& Note)
{
	AddTo(Content, Text(WidgetTree, Label, 19, Rubric, false, TEXT("Bold")), FMargin(0.f, 12.f, 0.f, 2.f));
	if (!Note.IsEmpty())
	{
		AddTo(Content, Text(WidgetTree, Note, 14, InkFaint, true, TEXT("Italic")), FMargin(0.f, 0.f, 0.f, 4.f));
	}
}

void UWWEnchantWidget::Build()
{
	SetIsFocusable(true);
	UWidgetTree* T = WidgetTree;
	UPanelWidget* Frame = ScreenFrame(T, 960.f, 900.f, 0.5f);
	UBorder* Cover = Panel(T, Leather, 14.f, FMargin(14.f));
	Frame->AddChild(Cover);
	UBorder* Paper = Panel(T, Parchment, 8.f, FMargin(34.f, 24.f));
	Cover->AddChild(Paper);
	UVerticalBox* Body = T->ConstructWidget<UVerticalBox>();
	Paper->AddChild(Body);

	AddTo(Body, Text(T, TEXT("Enchantment"), 15, InkFaint, false, TEXT("Italic")));
	Title = Text(T, TEXT(""), 30, Rubric, false, TEXT("Bold"));
	AddTo(Body, Title);
	StateLine = Text(T, TEXT(""), 16, Ink, true, TEXT("Italic"));
	AddTo(Body, StateLine, FMargin(0.f, 2.f, 0.f, 8.f));
	AddTo(Body, Rule(T, InkFaint));
	UScrollBox* Scroll = T->ConstructWidget<UScrollBox>();
	AddTo(Body, Scroll, FMargin(0.f, 4.f, 0.f, 10.f), true);
	Content = T->ConstructWidget<UVerticalBox>();
	Scroll->AddChild(Content);

	UHorizontalBox* Bottom = T->ConstructWidget<UHorizontalBox>();
	AddTo(Body, Bottom);
	AddTo(Bottom, Text(T, TEXT("Threads are tied in the world (with Enchant in hand, click a trigger, then what it opens) or on the puzzle map.   Esc closes."), 13, InkFaint, true),
		FMargin(0.f, 0.f, 12.f, 0.f), true);
	MapButton = Button(T, TEXT("Puzzle map"), 17, false, false);
	StyleButton(MapButton, false, false, false);
	AddTo(Bottom, MapButton, FMargin(0.f, 0.f, 8.f, 0.f));
	UWWUIRelay* MapRelay = Relay();
	MapRelay->OnClick = [this]() { if (OnMap) { OnMap(); } };
	MapButton->OnClicked.AddDynamic(MapRelay, &UWWUIRelay::Clicked);
	DoneButton = Button(T, TEXT("Done"), 17, false, true);
	AddTo(Bottom, DoneButton);
	UWWUIRelay* DoneRelay = Relay();
	DoneRelay->OnClick = [this]() { if (OnDone) { OnDone(); } };
	DoneButton->OnClicked.AddDynamic(DoneRelay, &UWWUIRelay::Clicked);
	FixedRelays = Relays.Num();
}

void UWWEnchantWidget::Open(AWWBuildPiece* InPiece, UWWSatchelComponent* InSatchel)
{
	if (!WidgetTree || !WidgetTree->RootWidget)
	{
		TakeWidget();
	}
	Piece = InPiece;
	Satchel = InSatchel;
	Refill();
}

UButton* UWWEnchantWidget::GetWantButton(const FString& ItemId) const
{
	const TObjectPtr<UButton>* Found = WantButtons.Find(ItemId);
	return Found ? Found->Get() : nullptr;
}

UButton* UWWEnchantWidget::GetPutInButton(const FString& ItemId) const
{
	const TObjectPtr<UButton>* Found = PutInButtons.Find(ItemId);
	return Found ? Found->Get() : nullptr;
}

void UWWEnchantWidget::Refill()
{
	// The old controls go, and their relays with them (a click may be running in one: it is only collected later).
	Content->ClearChildren();
	Relays.SetNum(FixedRelays);
	WhenButtons.Reset();
	StaysButton = ClosesButton = nullptr;
	SecondsBox = WordBox = nullptr;
	ReversedBox = nullptr;
	NumberButtons.Reset();
	WantButtons.Reset();
	PutInButtons.Reset();
	TakeButtons.Reset();
	UntieButtons.Reset();

	AWWBuildPiece* P = Piece.Get();
	UWWMechanismSubsystem* Mechanisms = UWWMechanismSubsystem::Get(P);
	if (!P || !Mechanisms)
	{
		return;
	}
	UWidgetTree* T = WidgetTree;
	FWWMechanismData& M = P->Mechanism();
	const FVector From = P->GetActorLocation();
	Title->SetText(FText::FromString(P->GetDisplayName()));
	ShowState();
	auto Row = [this, T]() { UHorizontalBox* R = T->ConstructWidget<UHorizontalBox>(); AddTo(Content, R, FMargin(0.f, 2.f, 0.f, 2.f)); return R; };
	TWeakObjectPtr<AWWBuildPiece> Weak = P;

	if (P->GetTrigger() >= 0)
	{
		switch (P->GetTrigger())
		{
		case WWMechanisms::Lectern:
		{
			Heading(TEXT("Its word"), TEXT("Whoever speaks this word at the lectern sets it off. Capitals and extra spaces do not matter."));
			WordBox = LineBox(T, M.Word, TEXT("a word or a few"), 17);
			USizeBox* Size = T->ConstructWidget<USizeBox>();
			Size->SetWidthOverride(460.f);
			Size->AddChild(WordBox);
			AddTo(Row(), Size);
			UWWUIRelay* R = Relay();
			R->OnText = [Weak](const FText& Typed) { if (Weak.IsValid()) { Weak->Mechanism().Word = Typed.ToString().Left(WWMechanisms::MaxWordChars); } };
			WordBox->OnTextChanged.AddDynamic(R, &UWWUIRelay::TextChanged);
			break;
		}
		case WWMechanisms::Bowl:
		{
			Heading(TEXT("It wants"), M.Word.IsEmpty() ? FString(TEXT("Nothing yet. Choose something you carry; whoever sets one in the bowl sets it off."))
				: FString::Printf(TEXT("%s. Whoever sets one in the bowl sets it off."), *UWWSatchelComponent::ItemName(M.Word)));
			UHorizontalBox* Line = nullptr;
			int32 InLine = 0;
			if (UWWSatchelComponent* Bag = Satchel.Get())
			{
				for (const WWItems::FStack& Stack : Bag->GetBag().Stacks)
				{
					const FString Id = UTF8_TO_TCHAR(Stack.Id.c_str());
					if (!Line || InLine == 3) { Line = Row(); InLine = 0; }
					WantButtons.Add(Id, AddButton(Line, UWWSatchelComponent::ItemName(Id), [this, Weak, Id]()
					{
						if (Weak.IsValid()) { Weak->Mechanism().Word = Id; Weak->Mechanism().Value = 0; }
						Refill();
					}, M.Word == Id));
					++InLine;
				}
			}
			if (WantButtons.Num() == 0)
			{
				AddTo(Content, Text(T, TEXT("Your satchel is empty: gather something first."), 15, Ink, true));
			}
			if (!M.Word.IsEmpty())
			{
				AddButton(Row(), TEXT("Want nothing"), [this, Weak]() { if (Weak.IsValid()) { Weak->Mechanism().Word.Reset(); Weak->Mechanism().Value = 0; } Refill(); });
			}
			break;
		}
		case WWMechanisms::Dial:
		{
			Heading(TEXT("The right number"), FString::Printf(TEXT("The dial is set off while it shows this number. It shows %d now; R on it turns it on by one."), M.Value));
			UHorizontalBox* Line = Row();
			for (int32 N = 0; N < WWMechanisms::DialFaces; ++N)
			{
				NumberButtons.Add(AddButton(Line, FString::FromInt(N), [this, Weak, N]() { if (Weak.IsValid()) { Weak->Mechanism().Number = N; } Refill(); }, M.Number == N));
			}
			break;
		}
		case WWMechanisms::Lever:
			Heading(TEXT("A lever"), TEXT("Set off while it is pulled. R pulls it and pushes it back."));
			break;
		case WWMechanisms::Plate:
			Heading(TEXT("A pressure plate"), TEXT("Set off while the wizard stands on it, or while any built piece rests on it."));
			break;
		default:
			break;
		}

		TArray<AWWBuildPiece*> Opens;
		Mechanisms->OpeningsOf(P, Opens);
		Heading(TEXT("It opens"), Opens.Num() == 0 ? FString(TEXT("Nothing yet. With Enchant in hand, click this, then a door, wall, stair, trapdoor, chest, circle, vent or snare.")) : FString());
		for (AWWBuildPiece* O : Opens)
		{
			UHorizontalBox* Line = Row();
			AddTo(Line, Text(T, FString::Printf(TEXT("%s, %s"), *Mechanisms->Describe(O, From), *Mechanisms->StatePhrase(O)), 15, Ink), FMargin(0.f, 4.f, 12.f, 0.f), true);
			TWeakObjectPtr<AWWBuildPiece> WeakO = O;
			UntieButtons.Add(AddButton(Line, TEXT("Untie"), [this, Weak, WeakO]()
			{
				if (Weak.IsValid() && WeakO.IsValid()) { WeakO->Mechanism().Ties.Remove(Weak->Mechanism().Uid); WeakO->Mechanism().State = WWMechanisms::FState(); }
				Refill();
			}));
		}
		return;
	}

	// Something that opens.
	const int32 Opens = P->GetOpens();
	if (Opens == WWMechanisms::Circle)
	{
		AWWBuildPiece* To = Mechanisms->PartnerOf(P);
		Heading(TEXT("It leads to"), To ? FString() : FString(TEXT("Nowhere yet. With Enchant in hand, click this circle, then another: they are paired.")));
		if (To)
		{
			UHorizontalBox* Line = Row();
			AddTo(Line, Text(T, Mechanisms->Describe(To, From), 15, Ink), FMargin(0.f, 4.f, 12.f, 0.f), true);
			AddButton(Line, TEXT("Unpair"), [this, Weak]()
			{
				if (UWWMechanismSubsystem* Sub = UWWMechanismSubsystem::Get(Weak.Get()))
				{
					if (AWWBuildPiece* Other = Sub->PartnerOf(Weak.Get())) { Other->Mechanism().Partner = 0; }
					Weak->Mechanism().Partner = 0;
				}
				Refill();
			});
		}
	}

	const bool bWakes = WWMechanisms::Wakes(Opens);
	if (Opens == WWMechanisms::Vent)
	{
		Heading(TEXT("Its push"), TEXT("How hard it throws whoever steps on it: up, and back the way the arrow on its grate points."));
		UHorizontalBox* Line = Row();
		static const TCHAR* Pushes[] = { TEXT("Soft (3 m)"), TEXT("Middling (5 m)"), TEXT("Strong (7 m)") };
		const int32 Now = M.Number <= 0 ? 2 : FMath::Min(M.Number, 3);
		for (int32 N = 1; N <= 3; ++N)
		{
			NumberButtons.Add(AddButton(Line, Pushes[N - 1], [this, Weak, N]() { if (Weak.IsValid()) { Weak->Mechanism().Number = N; } Refill(); }, Now == N));
		}
	}
	else if (Opens == WWMechanisms::Snare)
	{
		Heading(TEXT("It holds for"), TEXT("Whoever steps on it while it is awake cannot move for this long. It catches again only once they step off and back on."));
		UHorizontalBox* Line = Row();
		const int32 Now = WWMechanisms::HoldSeconds(M.Number);
		for (const int32 N : { 1, 2, 3, 5, 8, 12 })
		{
			NumberButtons.Add(AddButton(Line, FString::Printf(TEXT("%d s"), N), [this, Weak, N]() { if (Weak.IsValid()) { Weak->Mechanism().Number = N; } Refill(); }, Now == N));
		}
	}

	TArray<AWWBuildPiece*> Triggers;
	Mechanisms->TriggersOf(P, Triggers);
	const FString Thing = P->GetDisplayName().ToLower();
	Heading(bWakes ? TEXT("Woken by") : TEXT("Opened by"), Triggers.Num() == 0
		? FString::Printf(TEXT("No threads yet: %s. With Enchant in hand, click a trigger, then this."),
			Opens == WWMechanisms::Circle ? TEXT("a paired circle is always awake") : (bWakes ? TEXT("it is always awake") : TEXT("it opens and shuts by hand")))
		: FString());
	for (int32 I = 0; I < Triggers.Num(); ++I)
	{
		UHorizontalBox* Line = Row();
		AddTo(Line, Text(T, FString::Printf(TEXT("%d.  %s, %s"), I + 1, *Mechanisms->Describe(Triggers[I], From), *Mechanisms->StatePhrase(Triggers[I])), 15, Ink),
			FMargin(0.f, 4.f, 12.f, 0.f), true);
		const int32 Id = Triggers[I]->Mechanism().Uid;
		auto Move = [this, Weak, Id](int32 By)
		{
			if (!Weak.IsValid()) { return; }
			std::vector<int32_t> Ties(Weak->Mechanism().Ties.GetData(), Weak->Mechanism().Ties.GetData() + Weak->Mechanism().Ties.Num());
			if (WWMechanisms::MoveThread(Ties, Id, By))
			{
				Weak->Mechanism().Ties.Reset();
				for (const int32_t V : Ties) { Weak->Mechanism().Ties.Add(V); }
				Weak->Mechanism().State = WWMechanisms::FState();
			}
			Refill();
		};
		if (Triggers.Num() > 1)
		{
			AddButton(Line, TEXT("Up"), [Move]() { Move(-1); });
			AddButton(Line, TEXT("Down"), [Move]() { Move(1); });
		}
		UntieButtons.Add(AddButton(Line, TEXT("Untie"), [this, Weak, Id]()
		{
			if (Weak.IsValid()) { Weak->Mechanism().Ties.Remove(Id); Weak->Mechanism().State = WWMechanisms::FState(); }
			Refill();
		}));
	}

	Heading(bWakes ? TEXT("Wakes when") : TEXT("Opens when"), Triggers.Num() < 2 ? FString(TEXT("With one thread these are all the same.")) : FString());
	{
		UHorizontalBox* Line = Row();
		static const TCHAR* Whens[] = { TEXT("Any one is set off"), TEXT("All are set off"), TEXT("All, in this order") };
		for (int32 W = 0; W < WWMechanisms::WhenCount; ++W)
		{
			WhenButtons.Add(AddButton(Line, Whens[W], [this, Weak, W]()
			{
				if (Weak.IsValid()) { Weak->Mechanism().Rule.When = static_cast<WWMechanisms::EWhen>(W); Weak->Mechanism().State = WWMechanisms::FState(); }
				Refill();
			}, static_cast<int32>(M.Rule.When) == W));
		}
	}
	if (M.Rule.When == WWMechanisms::InOrder)
	{
		AddTo(Content, Text(T, TEXT("Set them off from first to last; one out of turn starts the count again."), 14, InkFaint, true, TEXT("Italic")));
	}

	Heading(TEXT("Then"));
	{
		UHorizontalBox* Line = Row();
		StaysButton = AddButton(Line, bWakes ? TEXT("Stays awake for good") : TEXT("Stays open for good"), [this, Weak]() { if (Weak.IsValid()) { Weak->Mechanism().Rule.bStays = true; } Refill(); }, M.Rule.bStays);
		ClosesButton = AddButton(Line, bWakes ? TEXT("Sleeps again") : TEXT("Closes again"), [this, Weak]() { if (Weak.IsValid()) { Weak->Mechanism().Rule.bStays = false; Weak->Mechanism().State.bLatched = false; } Refill(); }, !M.Rule.bStays);
		if (!M.Rule.bStays)
		{
			AddTo(Line, Text(T, TEXT("when let go, after"), 15, Ink), FMargin(8.f, 5.f, 8.f, 0.f));
			SecondsBox = LineBox(T, FString::SanitizeFloat(M.Rule.Seconds, 0), TEXT("0"), 16);
			USizeBox* Size = T->ConstructWidget<USizeBox>();
			Size->SetWidthOverride(90.f);
			Size->AddChild(SecondsBox);
			AddTo(Line, Size);
			AddTo(Line, Text(T, TEXT("seconds"), 15, Ink), FMargin(8.f, 5.f, 0.f, 0.f));
			UWWUIRelay* R = Relay();
			R->OnText = [Weak](const FText& Typed)
			{
				float Seconds = 0.f;
				if (Weak.IsValid() && LexTryParseString(Seconds, *Typed.ToString().TrimStartAndEnd()))
				{
					Weak->Mechanism().Rule.Seconds = WWMechanisms::ClampSeconds(Seconds);
				}
			};
			SecondsBox->OnTextChanged.AddDynamic(R, &UWWUIRelay::TextChanged);
		}
	}
	{
		UHorizontalBox* Line = Row();
		ReversedBox = TickBox(T);
		ReversedBox->SetIsChecked(M.Rule.bReversed);
		AddTo(Line, ReversedBox, FMargin(0.f, 2.f, 8.f, 0.f));
		const FString Other = bWakes ? FString::Printf(TEXT("The other way round: the %s is awake, and sleeps when its rule is met"), *Thing)
			: FString::Printf(TEXT("The other way round: the %s stands open, and shuts when its rule is met"), *Thing);
		AddTo(Line, Text(T, Other, 15, Ink, true), FMargin(0.f), true);
		UWWUIRelay* R = Relay();
		R->OnCheck = [Weak](bool bOn) { if (Weak.IsValid()) { Weak->Mechanism().Rule.bReversed = bOn; } };
		ReversedBox->OnCheckStateChanged.AddDynamic(R, &UWWUIRelay::Checked);
	}

	if (Opens == WWMechanisms::Chest)
	{
		Heading(TEXT("In the chest"), M.Items.Num() == 0 ? FString(TEXT("Nothing. Whoever opens it takes what is inside.")) : FString(TEXT("Whoever opens it takes all of this.")));
		for (int32 I = 0; I < M.Items.Num(); ++I)
		{
			UHorizontalBox* Line = Row();
			AddTo(Line, Text(T, FString::Printf(TEXT("%s  x%d"), *UWWSatchelComponent::ItemName(M.Items[I].Key), M.Items[I].Value), 15, Ink), FMargin(0.f, 4.f, 12.f, 0.f), true);
			TakeButtons.Add(AddButton(Line, TEXT("Take back"), [this, Weak, I]()
			{
				if (Weak.IsValid() && Weak->Mechanism().Items.IsValidIndex(I))
				{
					const TPair<FString, int32> Item = Weak->Mechanism().Items[I];
					if (Satchel.IsValid()) { Satchel->AddItem(Item.Key, Item.Value); }
					Weak->Mechanism().Items.RemoveAt(I);
				}
				Refill();
			}));
		}
		Heading(TEXT("Put in from your satchel"));
		if (UWWSatchelComponent* Bag = Satchel.Get())
		{
			for (const WWItems::FStack& Stack : Bag->GetBag().Stacks)
			{
				const FString Id = UTF8_TO_TCHAR(Stack.Id.c_str());
				UHorizontalBox* Line = Row();
				AddTo(Line, Text(T, FString::Printf(TEXT("%s  (you carry %d)"), *UWWSatchelComponent::ItemName(Id), Stack.Count), 15, Ink), FMargin(0.f, 4.f, 12.f, 0.f), true);
				auto Put = [this, Weak, Id](bool bAll)
				{
					UWWSatchelComponent* S = Satchel.Get();
					const int32 N = S ? (bAll ? S->Count(Id) : 1) : 0;
					if (Weak.IsValid() && N > 0 && S->RemoveItem(Id, N))
					{
						TArray<TPair<FString, int32>>& Items = Weak->Mechanism().Items;
						TPair<FString, int32>* Same = Items.FindByPredicate([&Id](const TPair<FString, int32>& Item) { return Item.Key == Id; });
						if (Same) { Same->Value += N; } else { Items.Emplace(Id, N); }
					}
					Refill();
				};
				PutInButtons.Add(Id, AddButton(Line, TEXT("Put one in"), [Put]() { Put(false); }));
				if (Stack.Count > 1)
				{
					AddButton(Line, TEXT("All"), [Put]() { Put(true); });
				}
			}
		}
	}
}

void UWWEnchantWidget::ShowState()
{
	AWWBuildPiece* P = Piece.Get();
	UWWMechanismSubsystem* Mechanisms = UWWMechanismSubsystem::Get(P);
	if (P && Mechanisms)
	{
		StateLine->SetText(FText::FromString(FString::Printf(TEXT("Now: %s."), *Mechanisms->StatePhrase(P))));
	}
}

void UWWEnchantWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	StateClock += DeltaTime;
	if (StateClock > 0.25f)
	{
		StateClock = 0.f;
		ShowState();
	}
}

FReply UWWEnchantWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	SetFocus();
	return FReply::Handled();
}

FReply UWWEnchantWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const bool bTyping = (WordBox && WordBox->HasKeyboardFocus()) || (SecondsBox && SecondsBox->HasKeyboardFocus());
	if (Event.GetKey() == EKeys::Escape || (Event.GetKey() == EKeys::R && !bTyping))
	{
		if (OnDone) { OnDone(); }
		return FReply::Handled();
	}
	if (Event.GetKey() == EKeys::Enter && bTyping)
	{
		SetFocus();   // ends typing; what was typed is already kept
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

// ------------------------------------------------------------------ speaking to a lectern

TSharedRef<SWidget> UWWWordWidget::RebuildWidget()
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

void UWWWordWidget::Build()
{
	SetIsFocusable(true);
	UWidgetTree* T = WidgetTree;
	UPanelWidget* Frame = ScreenFrame(T, 700.f, 330.f, 0.35f);
	UBorder* Cover = Panel(T, Leather, 14.f, FMargin(14.f));
	Frame->AddChild(Cover);
	UBorder* Paper = Panel(T, Parchment, 8.f, FMargin(34.f, 24.f));
	Cover->AddChild(Paper);
	UVerticalBox* Body = T->ConstructWidget<UVerticalBox>();
	Paper->AddChild(Body);
	AddTo(Body, Text(T, TEXT("The lectern waits"), 28, Rubric, false, TEXT("Bold")));
	AddTo(Body, Text(T, TEXT("Its pages are blank until the right word is spoken over them."), 15, InkFaint, true, TEXT("Italic")), FMargin(0.f, 2.f, 0.f, 12.f));
	WordBox = LineBox(T, TEXT(""), TEXT("speak a word"), 19);
	AddTo(Body, WordBox, FMargin(0.f, 0.f, 0.f, 14.f));
	UHorizontalBox* Bottom = T->ConstructWidget<UHorizontalBox>();
	AddTo(Body, Bottom);
	AddTo(Bottom, Text(T, TEXT("Enter speaks.   Esc walks away."), 13, InkFaint), FMargin(0.f, 6.f, 12.f, 0.f), true);
	UButton* Away = Button(T, TEXT("Walk away"), 16, false);
	AddTo(Bottom, Away, FMargin(0.f, 0.f, 8.f, 0.f));
	SpeakButton = Button(T, TEXT("Speak"), 17, false, true);
	AddTo(Bottom, SpeakButton);
	UWWUIRelay* AwayRelay = NewObject<UWWUIRelay>(this);
	Relays.Add(AwayRelay);
	AwayRelay->OnClick = [this]() { if (OnDone) { OnDone(TOptional<FString>()); } };
	Away->OnClicked.AddDynamic(AwayRelay, &UWWUIRelay::Clicked);
	UWWUIRelay* SpeakRelay = NewObject<UWWUIRelay>(this);
	Relays.Add(SpeakRelay);
	SpeakRelay->OnClick = [this]() { Speak(); };
	SpeakButton->OnClicked.AddDynamic(SpeakRelay, &UWWUIRelay::Clicked);
}

void UWWWordWidget::Open()
{
	if (!WidgetTree || !WidgetTree->RootWidget)
	{
		TakeWidget();
	}
	WordBox->SetText(FText::GetEmpty());
}

void UWWWordWidget::Speak()
{
	const FString Word = WordBox->GetText().ToString();
	if (OnDone) { OnDone(TOptional<FString>(Word)); }
}

FReply UWWWordWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	SetFocus();
	return FReply::Handled();
}

FReply UWWWordWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape)
	{
		if (OnDone) { OnDone(TOptional<FString>()); }
		return FReply::Handled();
	}
	if (Event.GetKey() == EKeys::Enter || Event.GetKey() == EKeys::Virtual_Accept)
	{
		Speak();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}
