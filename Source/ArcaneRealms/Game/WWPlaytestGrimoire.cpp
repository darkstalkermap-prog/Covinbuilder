// Arcane Realms: The Worldweaver
// The grimoire and new-world playtests (phase 3). Both are mouse screens, so these sets click, drag and type through
// Slate the way the game window passes a player's mouse and keyboard on. J, F7 and the quit keys still go through the
// player controller, as in the other sets.
//   -WWPlaytestSet=grimoire      J; open "Things I can make"; write a note under an idea; Esc leaves the box and Down
//                                turns to the next chapter; a chapter of one's own with a title, pages and a drawing in
//                                three inks (with an undo); move it up; Esc closes; J opens it as it was; save and quit.
//   -WWPlaytestSet=grimoireload  the note, the chapter, its drawing and the chapter order must all be back.
//   -WWPlaytestSet=newworld      F7, "Stay in this world"; F7, a new wizard, "Nothing at all", tick an idea (what it rests
//                                on is ticked too), untick what it rests on (it goes too), tick it again, seed 4242,
//                                weave: that seed, exactly those ideas, a blank grimoire and a new satchel; save and quit.
//   -WWPlaytestSet=newworldload  the seed and exactly the chosen ideas come back (the usual starting ideas stay away).
#include "Game/WWPlaytest.h"

#include "ArcaneRealms.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/EditableTextBox.h"
#include "Components/MultiLineEditableTextBox.h"
#include "Components/ScrollBox.h"
#include "Core/WWGrimoire.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/WWGameMode.h"
#include "GameFramework/PlayerController.h"
#include "Items/WWSatchelComponent.h"
#include "Knowledge/WWKnowledgeComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Player/WWWizardCharacter.h"
#include "UI/WWGrimoireWidget.h"
#include "UI/WWNewWorldWidget.h"
#include "UI/WWSketchPad.h"
#include "Widgets/SWindow.h"
#include "World/WWTerrain.h"

namespace
{
	double Settle()
	{
		double S = 6.0;
		FParse::Value(FCommandLine::Get(), TEXT("WWPlaytestSettle="), S);
		return S;
	}

	const TCHAR* GGrimoireState = TEXT("grimoire_state.txt");
	const TCHAR* GNewWorldState = TEXT("newworld_state.txt");
	const TCHAR* GNoteText = TEXT("Grows thick by the river. Try it steeped in warm water.");
	const TCHAR* GOwnTitle = TEXT("The old mill by the ford");
	const TCHAR* GOwnText = TEXT("Two bends west of the cottage the river runs shallow. Red ochre stones lie on the far bank, past the mill.");
	const int32 GSeed = 4242;

	TSharedPtr<FGenericWindow> NativeWindow()
	{
		TSharedPtr<SWindow> Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
		return Window.IsValid() ? Window->GetNativeWindow() : nullptr;
	}

	/** Where on the screen a point of a widget is (At: shares of its size); false while it has not been laid out. */
	bool PointOn(UWidget* Widget, const FVector2D& At, FVector2D& Out)
	{
		if (!Widget || !FSlateApplication::IsInitialized())
		{
			return false;
		}
		// Tick-space geometry is in screen space, where Slate hit-tests the pointer (paint space is the window's own).
		const FGeometry& G = Widget->GetTickSpaceGeometry();
		const FVector2f Size = G.GetLocalSize();
		if (Size.X < 2.f || Size.Y < 2.f)
		{
			return false;
		}
		Out = FVector2D(G.LocalToAbsolute(FVector2f(Size.X * static_cast<float>(At.X), Size.Y * static_cast<float>(At.Y))));
		return true;
	}

	int64 StrokeSum(const FWWGrimoireChapter& C)
	{
		int64 Sum = 0;
		for (const FWWSketchStroke& S : C.Strokes)
		{
			Sum += S.Ink * 7919;
			for (int32 I = 0; I < S.Points.Num(); ++I) { Sum += static_cast<int64>(S.Points[I]) * (I % 13 + 1); }
		}
		return Sum;
	}

	TArray<FName> ToNames(const WWGrimoire::FChoice& Choice)
	{
		TArray<FName> Out;
		for (const std::string& Id : Choice) { Out.Add(FName(UTF8_TO_TCHAR(Id.c_str()))); }
		return Out;
	}

	/** What ticking an idea should tick: it and everything it rests on. */
	WWGrimoire::FChoice Closure(FName Id)
	{
		WWGrimoire::FChoice C;
		WWGrimoire::Select(C, TCHAR_TO_UTF8(*Id.ToString()));
		return C;
	}

	bool SameSet(TArray<FName> A, TArray<FName> B)
	{
		auto Less = [](const FName& X, const FName& Y) { return X.ToString() < Y.ToString(); };
		A.Sort(Less);
		B.Sort(Less);
		return A == B;
	}

	FString Titles(const TArray<FName>& Ids)
	{
		TArray<FString> Out;
		for (const FName& Id : Ids) { Out.Add(UWWKnowledgeComponent::TopicTitle(Id)); }
		return Out.Num() > 0 ? FString::Join(Out, TEXT(", ")) : FString(TEXT("nothing"));
	}

	TArray<FName> KnownIds(const UWWKnowledgeComponent* K)
	{
		TArray<FName> Out;
		for (const FWWKnowledgeRecord& R : K->GetRecords()) { Out.Add(R.Id); }
		return Out;
	}

	/** Points from A to B in small steps, as a hand moves the mouse. */
	void AddLine(TArray<FVector2D>& Out, const FVector2D& A, const FVector2D& B, int32 Steps)
	{
		for (int32 I = 0; I <= Steps; ++I) { Out.Add(FMath::Lerp(A, B, static_cast<double>(I) / Steps)); }
	}

	TMap<FString, FString> ReadState(const FString& File)
	{
		TMap<FString, FString> Out;
		FString Text;
		TArray<FString> Lines;
		if (FFileHelper::LoadFileToString(Text, *File))
		{
			Text.ParseIntoArrayLines(Lines);
			for (const FString& Line : Lines)
			{
				FString Key, Value;
				if (Line.Split(TEXT(" "), &Key, &Value)) { Out.Add(Key, Value); }
				else { Out.Add(Line, FString()); }
			}
		}
		return Out;
	}
}

// ------------------------------------------------------------------------------------------------ Slate input

bool AWWPlaytest::UiPlaced(UWidget* Widget)
{
	FVector2D P;
	return PointOn(Widget, FVector2D(0.5, 0.5), P);
}

bool AWWPlaytest::UiClick(UWidget* Widget, const FVector2D& At)
{
	FVector2D P;
	if (!PointOn(Widget, At, P))
	{
		Note(TEXT("cannot click: the widget has no place on the screen yet"));
		return false;
	}
	FSlateApplication& App = FSlateApplication::Get();
	const TSet<FKey> NoButtons;
	const TSet<FKey> Left = { EKeys::LeftMouseButton };
	// Move first (so the button under the pointer is hovered), then press and let go; all at once, so the real
	// pointer, wherever it is, cannot slip in between. A widget still holding the mouse (the game view takes it
	// when the window's focus changes) would get the click instead of the one under the pointer: let it go first.
	App.ReleaseAllPointerCapture();
	App.ProcessMouseMoveEvent(FPointerEvent(0, P, P - FVector2D(1.0, 1.0), NoButtons, EKeys::Invalid, 0.f, FModifierKeysState()));
	App.ProcessMouseButtonDownEvent(NativeWindow(), FPointerEvent(0, P, P, Left, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
	App.ProcessMouseButtonUpEvent(FPointerEvent(0, P, P, NoButtons, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
	return true;
}

bool AWWPlaytest::UiDrag(UWidget* Widget, const TArray<FVector2D>& Points)
{
	TArray<FVector2D> Screen;
	for (const FVector2D& At : Points)
	{
		FVector2D P;
		if (!PointOn(Widget, At, P))
		{
			Note(TEXT("cannot draw: the pad has no place on the screen yet"));
			return false;
		}
		Screen.Add(P);
	}
	if (Screen.Num() < 2)
	{
		return false;
	}
	FSlateApplication& App = FSlateApplication::Get();
	const TSet<FKey> NoButtons;
	const TSet<FKey> Left = { EKeys::LeftMouseButton };
	App.ReleaseAllPointerCapture();
	App.ProcessMouseMoveEvent(FPointerEvent(0, Screen[0], Screen[0] - FVector2D(1.0, 1.0), NoButtons, EKeys::Invalid, 0.f, FModifierKeysState()));
	App.ProcessMouseButtonDownEvent(NativeWindow(), FPointerEvent(0, Screen[0], Screen[0], Left, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
	for (int32 I = 1; I < Screen.Num(); ++I)
	{
		App.ProcessMouseMoveEvent(FPointerEvent(0, Screen[I], Screen[I - 1], Left, EKeys::Invalid, 0.f, FModifierKeysState()));
	}
	App.ProcessMouseButtonUpEvent(FPointerEvent(0, Screen.Last(), Screen.Last(), NoButtons, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
	return true;
}

void AWWPlaytest::UiKey(const FKey& Key, bool bControl)
{
	const FModifierKeysState Mods(false, false, bControl, false, false, false, false, false, false);
	const uint32* KeyCode = nullptr;
	const uint32* CharCode = nullptr;
	FInputKeyManager::Get().GetCodesFromKey(Key, KeyCode, CharCode);
	const FKeyEvent Event(Key, Mods, 0, false, CharCode ? *CharCode : 0, KeyCode ? *KeyCode : 0);
	FSlateApplication::Get().ProcessKeyDownEvent(Event);
	FSlateApplication::Get().ProcessKeyUpEvent(Event);
}

void AWWPlaytest::UiType(const FString& Text)
{
	for (const TCHAR C : Text)
	{
		FSlateApplication::Get().ProcessKeyCharEvent(FCharacterEvent(C, FModifierKeysState(), 0, false));
	}
}

// ------------------------------------------------------------------------------------------------ grimoire

void AWWPlaytest::TickGrimoire(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	APlayerController* PC = Controller();
	if (!W || !PC || !W->GetKnowledge())
	{
		return;
	}
	SubClock += DeltaSeconds;
	UWWKnowledgeComponent* K = W->GetKnowledge();
	UWWGrimoireWidget* G = W->GetGrimoireScreen();
	const bool bShown = G && G->IsInViewport();
	auto Fail = [this](const FString& Why) { Finish(false, Why); PhaseClock = 0.0; };
	auto Step = [this](int32 Next) { SubStep = Next; SubClock = 0.0; };
	auto Chapters = [K]() { TArray<FWWChapterInfo> C; K->GetChapters(C); return C; };
	auto PlaceOf = [&](const FString& Key) { return Chapters().IndexOfByPredicate([&Key](const FWWChapterInfo& C) { return C.Key == Key; }); };
	const FString OwnKey = FString::Printf(TEXT("own:%d"), OwnId);

	switch (Phase)
	{
	case 0:
		if (PhaseClock < Settle())
		{
			return;
		}
		Note(FString::Printf(TEXT("the wizard knows %d ideas; pressing J"), K->GetRecords().Num()));
		Tap(EKeys::J);
		NextPhase();
		break;
	case 1:
		if (bShown && PhaseClock > 0.8)   // a moment for the screen to lay itself out
		{
			TArray<FString> Names;
			int32 Placed = 0;
			bool bRecipes = false;
			for (const FWWChapterInfo& C : Chapters())
			{
				FVector2D P;
				Names.Add(C.Title);
				Placed += PointOn(G->GetChapterButton(C.Key), FVector2D(0.5, 0.5), P) ? 1 : 0;
				bRecipes = bRecipes || C.Key == TEXT("recipes");
			}
			Check(PC->bShowMouseCursor && Placed == Names.Num() && bRecipes,
				FString::Printf(TEXT("J opens the grimoire as a screen with the mouse; %d of %d chapters on the list: %s"), Placed, Names.Num(), *FString::Join(Names, TEXT(", "))));
		}
		else if (PhaseClock > 4.0)
		{
			Fail(TEXT("J did not open the grimoire screen"));
		}
		break;
	case 2:   // "Things I can make"
		if (SubStep == 0)
		{
			if (UiClick(G->GetChapterButton(TEXT("recipes")))) { Step(1); }
			else if (PhaseClock > 2.0) { Fail(TEXT("no \"Things I can make\" chapter to click")); }
		}
		else if (SubStep == 1 && SubClock > 1.5 && !bWasForeground && G->GetSelectedKey() != TEXT("recipes"))
		{
			// Seen once in a battery: with another program in front, a click lit the chapter under the pointer but did not
			// open it. Only then, once more (a click that fails with the window in front still fails the check).
			Note(TEXT("the click came with the game window in the background and opened nothing: clicking once more"));
			if (UiClick(G->GetChapterButton(TEXT("recipes")))) { Step(2); }
			else { Fail(TEXT("no \"Things I can make\" chapter to click")); }
		}
		else if (SubClock > 1.5)
		{
			Check(G->GetSelectedKey() == TEXT("recipes"), FString::Printf(TEXT("a click opens \"Things I can make\" (open: %s)"), *G->GetSelectedKey()));
		}
		break;
	case 3:   // a note under the first idea the wizard understands
		if (SubStep == 0)
		{
			for (const FWWKnowledgeRecord& R : K->GetRecords())
			{
				if (const WWKnowledge::FTopic* T = UWWKnowledgeComponent::FindTopic(R.Id))
				{
					TopicA = R.Id;
					KeyBefore = FString(TEXT("d:")) + ANSI_TO_TCHAR(T->Discipline);
					break;
				}
			}
			if (TopicA.IsNone() || !UiClick(G->GetChapterButton(KeyBefore))) { Fail(TEXT("no understood idea or its chapter to open")); break; }
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.5)
		{
			if (!G->GetNoteBox(TopicA)) { Fail(FString::Printf(TEXT("no note box under '%s'"), *UWWKnowledgeComponent::TopicTitle(TopicA))); break; }
			G->GetPageScroll()->ScrollWidgetIntoView(G->GetNoteBox(TopicA), false);
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 0.4)
		{
			if (UiClick(G->GetNoteBox(TopicA))) { Step(3); } else { Fail(TEXT("the note box was not on the page")); }
		}
		else if (SubStep == 3 && SubClock > 0.2)
		{
			UiType(GNoteText);
			Step(4);
		}
		else if (SubStep == 4 && SubClock > 1.0)
		{
			Check(K->GetNote(TopicA) == GNoteText, FString::Printf(TEXT("a note typed under '%s' is in the grimoire: \"%s\""), *UWWKnowledgeComponent::TopicTitle(TopicA), *K->GetNote(TopicA)));
		}
		break;
	case 4:   // Esc leaves the note box (the book stays open), then Down turns to the next chapter
		if (SubStep == 0)
		{
			UiKey(EKeys::Escape);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.3)
		{
			if (!K->IsGrimoireOpen()) { Fail(TEXT("Esc while typing closed the book instead of leaving the note")); break; }
			UiKey(EKeys::Down);
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 0.4)
		{
			const TArray<FWWChapterInfo> All = Chapters();
			const int32 At = PlaceOf(KeyBefore);
			const FString Expected = All.IsValidIndex(At) ? All[(At + 1) % All.Num()].Key : FString();
			Check(K->IsGrimoireOpen() && G->GetSelectedKey() == Expected,
				FString::Printf(TEXT("Esc leaves the note box and the book stays open; Down turns to the next chapter (%s, expected %s)"), *G->GetSelectedKey(), *Expected));
		}
		break;
	case 5:   // a chapter of one's own
		if (SubStep == 0)
		{
			if (UiClick(G->GetNewChapterButton())) { Step(1); } else { Fail(TEXT("no new-chapter button")); }
		}
		else if (SubClock > 0.6)
		{
			const TArray<FWWGrimoireChapter>& Own = K->GetOwnChapters();
			OwnId = Own.Num() == 1 ? Own[0].Id : 0;
			Check(OwnId != 0 && G->GetSelectedKey() == FString::Printf(TEXT("own:%d"), OwnId),
				FString::Printf(TEXT("\"A chapter of my own\" adds one and opens it ('%s')"), Own.Num() > 0 ? *Own[0].Title : TEXT("none")));
		}
		break;
	case 6:   // its title: click the box, select all, type
		if (SubStep == 0)
		{
			if (UiClick(G->GetTitleBox())) { Step(1); } else { Fail(TEXT("no title box on the chapter's page")); }
		}
		else if (SubStep == 1 && SubClock > 0.2)
		{
			UiKey(EKeys::A, true);
			UiType(GOwnTitle);
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 0.5)
		{
			const FWWGrimoireChapter* C = K->FindOwnChapter(OwnId);
			Check(C && C->Title == GOwnTitle, FString::Printf(TEXT("the chapter is named by typing: '%s'"), C ? *C->Title : TEXT("")));
		}
		break;
	case 7:   // its pages
		if (SubStep == 0)
		{
			if (UiClick(G->GetTextBox())) { Step(1); } else { Fail(TEXT("no text box on the chapter's page")); }
		}
		else if (SubStep == 1 && SubClock > 0.2)
		{
			UiType(GOwnText);
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 0.8)
		{
			const FWWGrimoireChapter* C = K->FindOwnChapter(OwnId);
			Check(C && C->Text == GOwnText, FString::Printf(TEXT("free text is written on its pages (%d letters)"), C ? C->Text.Len() : 0));
		}
		break;
	case 8:   // a drawing: a woad-blue river, an ink mill, a red-ochre cross (its second line undone and drawn again)
	{
		UWWSketchPad* Pad = G->GetSketchPad();
		const FWWGrimoireChapter* C = K->FindOwnChapter(OwnId);
		if (!Pad || !C) { Fail(TEXT("no drawing pad on the chapter's page")); break; }
		TArray<FVector2D> River, Mill, CrossA, CrossB;
		for (int32 I = 0; I <= 60; ++I)
		{
			const double X = 0.04 + 0.56 * I / 60.0;
			River.Add(FVector2D(X, 0.62 + 0.10 * FMath::Sin(X * 13.0) - 0.25 * (X - 0.04)));
		}
		AddLine(Mill, FVector2D(0.68, 0.22), FVector2D(0.86, 0.22), 18);
		AddLine(Mill, FVector2D(0.86, 0.22), FVector2D(0.86, 0.50), 20);
		AddLine(Mill, FVector2D(0.86, 0.50), FVector2D(0.68, 0.50), 18);
		AddLine(Mill, FVector2D(0.68, 0.50), FVector2D(0.68, 0.22), 20);
		AddLine(Mill, FVector2D(0.68, 0.22), FVector2D(0.77, 0.08), 12);
		AddLine(Mill, FVector2D(0.77, 0.08), FVector2D(0.86, 0.22), 12);
		AddLine(CrossA, FVector2D(0.30, 0.18), FVector2D(0.40, 0.38), 16);
		AddLine(CrossB, FVector2D(0.40, 0.18), FVector2D(0.30, 0.38), 16);
		auto Inks = [C]() { FString S; for (const FWWSketchStroke& St : C->Strokes) { S += FString::FromInt(St.Ink); } return S; };
		if (SubStep == 0)
		{
			G->GetPageScroll()->ScrollWidgetIntoView(Pad, false);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.5)
		{
			UiClick(G->GetInkButton(2));
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 0.2)
		{
			if (Pad->Ink != 2) { Fail(TEXT("the woad-blue button did not choose woad blue")); break; }
			UiDrag(Pad, River);
			Step(3);
		}
		else if (SubStep == 3 && SubClock > 0.3)
		{
			if (Inks() != TEXT("2")) { Fail(FString::Printf(TEXT("the river was not drawn in woad blue (inks '%s')"), *Inks())); break; }
			UiClick(G->GetInkButton(0));
			UiDrag(Pad, Mill);
			Step(4);
		}
		else if (SubStep == 4 && SubClock > 0.3)
		{
			UiClick(G->GetInkButton(1));
			UiDrag(Pad, CrossA);
			UiDrag(Pad, CrossB);
			Step(5);
		}
		else if (SubStep == 5 && SubClock > 0.4)
		{
			if (Inks() != TEXT("2011")) { Fail(FString::Printf(TEXT("four lines in blue, ink, red, red were expected (inks '%s')"), *Inks())); break; }
			UiClick(G->GetUndoButton());
			Step(6);
		}
		else if (SubStep == 6 && SubClock > 0.4)
		{
			if (Inks() != TEXT("201")) { Fail(FString::Printf(TEXT("Undo line did not take the last line away (inks '%s')"), *Inks())); break; }
			UiDrag(Pad, CrossB);
			Step(7);
		}
		else if (SubStep == 7 && SubClock > 1.2)
		{
			int32 Points = 0;
			for (const FWWSketchStroke& St : C->Strokes) { Points += St.Points.Num() / 2; }
			Check(Inks() == TEXT("2011") && Points > 60, FString::Printf(TEXT("a drawing in three inks with the mouse, one line undone and drawn again: %d lines, %d points, inks %s"), C->Strokes.Num(), Points, *Inks()));
		}
		break;
	}
	case 9:   // move the chapter up the list
		if (SubStep == 0)
		{
			CountBefore = PlaceOf(OwnKey);
			if (UiClick(G->GetMoveButton(-1))) { Step(1); } else { Fail(TEXT("no Move up button")); }
		}
		else if (SubClock > 0.5)
		{
			const int32 Now = PlaceOf(OwnKey);
			Check(CountBefore > 0 && Now == CountBefore - 1, FString::Printf(TEXT("Move up moves the chapter up the list (place %d -> %d of %d)"), CountBefore + 1, Now + 1, Chapters().Num()));
		}
		break;
	case 10:   // Esc closes the book (one press: the last click ended the typing)
		if (SubStep == 0 && PhaseClock > 1.0)
		{
			UiKey(EKeys::Escape);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.5)
		{
			Check(!K->IsGrimoireOpen() && !(G && G->IsInViewport()) && !PC->bShowMouseCursor, TEXT("Esc closes the book and gives the mouse back to the game"));
		}
		break;
	case 11:   // J opens it where it was left; J (a real key, through the screen) closes it
		if (SubStep == 0)
		{
			Tap(EKeys::J);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 1.2)
		{
			const int32 Lines = G && G->GetSketchPad() && G->GetSketchPad()->GetStrokes ? G->GetSketchPad()->GetStrokes()->Num() : -1;
			if (!bShown || G->GetSelectedKey() != OwnKey || Lines != 4)
			{
				Fail(FString::Printf(TEXT("J did not reopen the book at the chapter with its drawing (open %d, chapter %s, lines %d)"), bShown ? 1 : 0, G ? *G->GetSelectedKey() : TEXT("-"), Lines));
				break;
			}
			UiKey(EKeys::J);
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 0.5)
		{
			Check(!K->IsGrimoireOpen() && !(G && G->IsInViewport()), TEXT("J reopens the book at the same chapter with its drawing; J on the screen closes it"));
		}
		break;
	case 12:
	{
		const FWWGrimoireChapter* C = K->FindOwnChapter(OwnId);
		FString State;
		State += FString::Printf(TEXT("own %d\n"), OwnId);
		State += FString::Printf(TEXT("strokes %d %lld\n"), C ? C->Strokes.Num() : 0, C ? StrokeSum(*C) : 0ll);
		State += FString::Printf(TEXT("place %d\n"), PlaceOf(OwnKey));
		State += FString::Printf(TEXT("note %s\n"), *TopicA.ToString());
		State += FString::Printf(TEXT("chapter %s\n"), *KeyBefore);
		FFileHelper::SaveStringToFile(State, *FPaths::Combine(Folder, GGrimoireState));
		Note(TEXT("grimoire: ") + State.Replace(TEXT("\n"), TEXT("; ")));
		Tap(EKeys::Escape);
		NextPhase();
		break;
	}
	case 13:
		if (PhaseClock > 1.5)
		{
			Finish(Failures == 0, Failures == 0 ? FString::Printf(TEXT("%d checks passed; pressing Enter to save and quit"), Passed) : FString::Printf(TEXT("%d check(s) failed"), Failures));
			Tap(EKeys::Enter);
			NextPhase();
		}
		break;
	default:
		break;
	}
}

void AWWPlaytest::TickGrimoireLoad(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	APlayerController* PC = Controller();
	if (!W || !PC || !W->GetKnowledge())
	{
		return;
	}
	SubClock += DeltaSeconds;
	UWWKnowledgeComponent* K = W->GetKnowledge();
	UWWGrimoireWidget* G = W->GetGrimoireScreen();
	auto Step = [this](int32 Next) { SubStep = Next; SubClock = 0.0; };

	switch (Phase)
	{
	case 0:
	{
		if (PhaseClock < Settle())
		{
			return;
		}
		const TMap<FString, FString> S = ReadState(FPaths::Combine(Folder, GGrimoireState));
		if (!S.Contains(TEXT("own")) || !S.Contains(TEXT("strokes")) || !S.Contains(TEXT("note")))
		{
			Finish(false, TEXT("no grimoire_state.txt from the grimoire run"));
			return;
		}
		OwnId = FCString::Atoi(*S[TEXT("own")]);
		TopicA = FName(*S[TEXT("note")]);
		KeyBefore = S.FindRef(TEXT("chapter"));
		TArray<FString> Strokes;
		S[TEXT("strokes")].ParseIntoArrayWS(Strokes);
		CountBefore = Strokes.Num() > 0 ? FCString::Atoi(*Strokes[0]) : -1;
		const int64 Sum = Strokes.Num() > 1 ? FCString::Atoi64(*Strokes[1]) : -1;
		const FWWGrimoireChapter* C = K->FindOwnChapter(OwnId);
		TArray<FWWChapterInfo> All;
		K->GetChapters(All);
		const int32 Place = All.IndexOfByPredicate([this](const FWWChapterInfo& I) { return I.Key == FString::Printf(TEXT("own:%d"), OwnId); });
		const bool bWords = C && C->Title == GOwnTitle && C->Text == GOwnText;
		const bool bDrawing = C && C->Strokes.Num() == CountBefore && StrokeSum(*C) == Sum;
		const bool bNote = K->GetNote(TopicA) == GNoteText;
		const bool bPlace = Place == FCString::Atoi(*S.FindRef(TEXT("place")));
		Note(FString::Printf(TEXT("%s  the chapter's title and pages came back ('%s')"), bWords ? TEXT("ok  ") : TEXT("FAIL"), C ? *C->Title : TEXT("missing")));
		Note(FString::Printf(TEXT("%s  its drawing came back point for point (%d lines)"), bDrawing ? TEXT("ok  ") : TEXT("FAIL"), C ? C->Strokes.Num() : 0));
		Note(FString::Printf(TEXT("%s  the note under '%s' came back"), bNote ? TEXT("ok  ") : TEXT("FAIL"), *UWWKnowledgeComponent::TopicTitle(TopicA)));
		Note(FString::Printf(TEXT("%s  the chapter is where it was moved to (place %d)"), bPlace ? TEXT("ok  ") : TEXT("FAIL"), Place + 1));
		Passed += (bWords ? 1 : 0) + (bDrawing ? 1 : 0) + (bNote ? 1 : 0) + (bPlace ? 1 : 0);
		Failures += (bWords ? 0 : 1) + (bDrawing ? 0 : 1) + (bNote ? 0 : 1) + (bPlace ? 0 : 1);
		Tap(EKeys::J);
		NextPhase();
		break;
	}
	case 1:   // open the chapter and its drawing, for the eye and the pictures
		if (SubStep == 0 && PhaseClock > 0.8)
		{
			if (UiClick(G ? G->GetChapterButton(FString::Printf(TEXT("own:%d"), OwnId)) : nullptr)) { Step(1); }
			else { Finish(false, TEXT("the reloaded chapter is not on the list")); }
		}
		else if (SubStep == 1 && SubClock > 0.3)
		{
			if (G->GetSketchPad()) { G->GetPageScroll()->ScrollWidgetIntoView(G->GetSketchPad(), false); }
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 1.5)
		{
			const int32 Lines = G->GetSketchPad() && G->GetSketchPad()->GetStrokes ? G->GetSketchPad()->GetStrokes()->Num() : -1;
			Check(Lines == CountBefore, FString::Printf(TEXT("after reloading the chapter opens with its drawing (%d lines)"), Lines));
		}
		break;
	case 2:
		if (SubStep == 0)
		{
			UiClick(G->GetChapterButton(KeyBefore));
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.5)
		{
			if (UMultiLineEditableTextBox* Box = G->GetNoteBox(TopicA)) { G->GetPageScroll()->ScrollWidgetIntoView(Box, false); }
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 1.5)
		{
			UMultiLineEditableTextBox* Box = G->GetNoteBox(TopicA);
			Check(Box && Box->GetText().ToString() == GNoteText, TEXT("the note shows under its idea again"));
		}
		break;
	case 3:
		if (SubStep == 0)
		{
			UiKey(EKeys::Escape);
			Step(1);
		}
		else if (SubClock > 0.6)
		{
			Finish(Failures == 0 && !K->IsGrimoireOpen(), Failures == 0 ? FString::Printf(TEXT("%d checks passed: the grimoire came back as it was written"), Passed) : FString::Printf(TEXT("%d check(s) failed"), Failures));
			NextPhase();
		}
		break;
	default:
		break;
	}
}

// ------------------------------------------------------------------------------------------------ new world

void AWWPlaytest::TickNewWorld(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	APlayerController* PC = Controller();
	AWWGameMode* Mode = AWWGameMode::Get(this);
	if (!W || !PC || !Mode || !W->GetKnowledge())
	{
		return;
	}
	SubClock += DeltaSeconds;
	UWWKnowledgeComponent* K = W->GetKnowledge();
	UWWNewWorldWidget* M = W->GetNewWorldScreen();
	const bool bShown = M && M->IsInViewport();
	auto Fail = [this](const FString& Why) { Finish(false, Why); PhaseClock = 0.0; };
	auto Step = [this](int32 Next) { SubStep = Next; SubClock = 0.0; };
	auto Expect = [this](bool bOk, const FString& What) { Note(FString::Printf(TEXT("%s  %s"), bOk ? TEXT("ok  ") : TEXT("FAIL"), *What)); bOk ? ++Passed : ++Failures; };
	auto ClickTick = [&](FName Topic) -> bool
	{
		UCheckBox* Box = M ? M->GetTickBox(Topic) : nullptr;
		return Box && UiClick(Box);
	};

	switch (Phase)
	{
	case 0:
	{
		if (PhaseClock < Settle())
		{
			return;
		}
		// Something of the old wizard's for a new one not to have: a chapter of their own with a line in it.
		SeedBefore = Mode->GetTerrain()->GetSeed();
		OwnId = K->AddOwnChapter();
		FWWSketchStroke Line;
		Line.Points = { 1000, 1000, 30000, 20000 };
		K->AddStroke(OwnId, Line);
		Note(FString::Printf(TEXT("world seed %d; the wizard knows %d ideas and has a chapter of their own; pressing F7"), SeedBefore, K->GetRecords().Num()));
		Tap(EKeys::F7);
		NextPhase();
		break;
	}
	case 1:
		if (bShown && PhaseClock > 0.8)
		{
			Check(PC->bShowMouseCursor && !M->IsNewWizard(), TEXT("F7 opens the new-world menu with the mouse, the same wizard chosen"));
		}
		else if (PhaseClock > 4.0)
		{
			Fail(TEXT("F7 did not open the new-world menu"));
		}
		break;
	case 2:
		if (SubStep == 0)
		{
			if (UiClick(M->GetStayButton())) { Step(1); } else { Fail(TEXT("no \"Stay in this world\" button")); }
		}
		else if (SubClock > 0.6)
		{
			Check(!W->IsNewWorldMenuOpen() && !M->IsInViewport() && Mode->GetTerrain()->GetSeed() == SeedBefore && K->FindOwnChapter(OwnId) && !PC->bShowMouseCursor,
				TEXT("\"Stay in this world\" closes the menu and changes nothing"));
		}
		break;
	case 3:   // a new wizard who knows nothing yet
		if (SubStep == 0)
		{
			Tap(EKeys::F7);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.8)
		{
			if (!bShown) { Fail(TEXT("F7 did not open the menu a second time")); break; }
			UiClick(M->GetWizardButton(true));
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 0.3)
		{
			UiClick(M->GetPresetButton(1));
			Step(3);
		}
		else if (SubStep == 3 && SubClock > 0.4)
		{
			Check(M->IsNewWizard() && M->GetTicked().Num() == 0, FString::Printf(TEXT("\"A new wizard\", then \"Nothing at all\" unticks every idea (%d ticked)"), M->GetTicked().Num()));
		}
		break;
	case 4:   // tick the idea that rests on the most: everything under it is ticked too
		if (SubStep == 0)
		{
			size_t Most = 0;
			for (int32 I = 0; I < WWKnowledge::GNumTopics; ++I)
			{
				const FName Id(ANSI_TO_TCHAR(WWKnowledge::GTopics[I].Id));
				if (Closure(Id).size() > Most) { Most = Closure(Id).size(); TopicA = Id; }
			}
			const std::vector<std::string> Under = WWGrimoire::RestsOn(TCHAR_TO_UTF8(*TopicA.ToString()));
			TopicB = Under.empty() ? NAME_None : FName(UTF8_TO_TCHAR(Under[0].c_str()));
			if (Most < 2 || TopicB.IsNone() || !M->GetTickBox(TopicA)) { Fail(TEXT("no idea that rests on another")); break; }
			M->GetKnowledgeScroll()->ScrollWidgetIntoView(M->GetTickBox(TopicA), false);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.4)
		{
			if (ClickTick(TopicA)) { Step(2); } else { Fail(TEXT("the tick box was not on the screen")); }
		}
		else if (SubStep == 2 && SubClock > 0.4)
		{
			const TArray<FName> Want = ToNames(Closure(TopicA));
			Check(SameSet(M->GetTicked(), Want), FString::Printf(TEXT("ticking '%s' also ticks what it rests on: %s"), *UWWKnowledgeComponent::TopicTitle(TopicA), *Titles(M->GetTicked())));
		}
		break;
	case 5:   // untick what it rests on: it goes too; tick it again: all back
		if (SubStep == 0)
		{
			M->GetKnowledgeScroll()->ScrollWidgetIntoView(M->GetTickBox(TopicB), false);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.4)
		{
			if (ClickTick(TopicB)) { Step(2); } else { Fail(TEXT("the tick box was not on the screen")); }
		}
		else if (SubStep == 2 && SubClock > 0.4)
		{
			WWGrimoire::FChoice Want = Closure(TopicA);
			WWGrimoire::Deselect(Want, TCHAR_TO_UTF8(*TopicB.ToString()));
			const TArray<FName> Now = M->GetTicked();
			Expect(SameSet(Now, ToNames(Want)) && !Now.Contains(TopicA) && !Now.Contains(TopicB),
				FString::Printf(TEXT("unticking '%s' also unticks '%s', which rests on it (left: %s)"), *UWWKnowledgeComponent::TopicTitle(TopicB), *UWWKnowledgeComponent::TopicTitle(TopicA), *Titles(Now)));
			M->GetKnowledgeScroll()->ScrollWidgetIntoView(M->GetTickBox(TopicA), false);
			Step(3);
		}
		else if (SubStep == 3 && SubClock > 0.4)
		{
			ClickTick(TopicA);
			Step(4);
		}
		else if (SubStep == 4 && SubClock > 0.4)
		{
			Ticked = M->GetTicked();
			Check(SameSet(Ticked, ToNames(Closure(TopicA))), FString::Printf(TEXT("ticking it again brings back all it rests on (%d ideas)"), Ticked.Num()));
		}
		break;
	case 6:   // the seed
		if (SubStep == 0)
		{
			if (UiClick(M->GetSeedBox())) { Step(1); } else { Fail(TEXT("no seed box")); }
		}
		else if (SubStep == 1 && SubClock > 0.2)
		{
			UiKey(EKeys::A, true);
			UiType(FString::FromInt(GSeed));
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 0.4)
		{
			Check(M->GetSeedBox()->GetText().ToString() == FString::FromInt(GSeed), FString::Printf(TEXT("a seed is typed into the seed box ('%s')"), *M->GetSeedBox()->GetText().ToString()));
		}
		break;
	case 7:   // weave
		if (SubStep == 0 && PhaseClock > 1.5)
		{
			if (UiClick(M->GetWeaveButton())) { Step(1); } else { Fail(TEXT("no \"Weave the world\" button")); }
		}
		else if (SubStep == 1 && SubClock > 1.5)
		{
			const TArray<FName> Known = KnownIds(K);
			const std::vector<WWItems::FStack>& Stacks = W->GetSatchel()->GetBag().Stacks;
			Expect(Mode->GetTerrain()->GetSeed() == GSeed, FString::Printf(TEXT("the world is woven from the typed seed (%d)"), Mode->GetTerrain()->GetSeed()));
			Expect(SameSet(Known, Ticked), FString::Printf(TEXT("the new wizard knows exactly the ticked ideas: %s"), *Titles(Known)));
			Expect(K->GetOwnChapters().Num() == 0 && K->GetOpenQuestions().Num() == 0 && K->GetExperiments().Num() == 0 && K->GetKeepsakes().Num() == 0,
				TEXT("the new wizard's grimoire is blank: no chapters of their own, questions, experiments or keepsakes"));
			Expect(Stacks.size() == 1 && Stacks[0].Id == "Book.Hedgerow" && Stacks[0].Count == 1, FString::Printf(TEXT("a new satchel with one book (%d stacks)"), static_cast<int32>(Stacks.size())));
			Expect(!W->IsNewWorldMenuOpen() && !PC->bShowMouseCursor, TEXT("the menu has closed and the mouse is back with the game"));
			NextPhase();
		}
		break;
	case 8:   // the new wizard's grimoire
		if (SubStep == 0)
		{
			Tap(EKeys::J);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 1.5)
		{
			TArray<FWWChapterInfo> All;
			K->GetChapters(All);
			TSet<FString> Want = { TEXT("recipes") };
			for (const FName& Id : Ticked)
			{
				if (const WWKnowledge::FTopic* T = UWWKnowledgeComponent::FindTopic(Id)) { Want.Add(FString(TEXT("d:")) + ANSI_TO_TCHAR(T->Discipline)); }
			}
			TSet<FString> Have;
			TArray<FString> Names;
			for (const FWWChapterInfo& C : All) { Have.Add(C.Key); Names.Add(C.Title); }
			Expect(Have.Num() == Want.Num() && Have.Includes(Want), FString::Printf(TEXT("the new wizard's grimoire holds only what they know: %s"), *FString::Join(Names, TEXT(", "))));
			UiKey(EKeys::Escape);
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 0.5)
		{
			NextPhase();
		}
		break;
	case 9:
	{
		TArray<FString> Ids;
		for (const FName& Id : Ticked) { Ids.Add(Id.ToString()); }
		const FString State = FString::Printf(TEXT("seed %d\nknows %s\n"), GSeed, *FString::Join(Ids, TEXT(" ")));
		FFileHelper::SaveStringToFile(State, *FPaths::Combine(Folder, GNewWorldState));
		Tap(EKeys::Escape);
		NextPhase();
		break;
	}
	case 10:
		if (PhaseClock > 1.5)
		{
			Finish(Failures == 0, Failures == 0 ? FString::Printf(TEXT("%d checks passed; pressing Enter to save and quit"), Passed) : FString::Printf(TEXT("%d check(s) failed"), Failures));
			Tap(EKeys::Enter);
			NextPhase();
		}
		break;
	default:
		break;
	}
}

void AWWPlaytest::TickNewWorldLoad(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	AWWGameMode* Mode = AWWGameMode::Get(this);
	if (!W || !Mode || !W->GetKnowledge() || Phase != 0 || PhaseClock < Settle())
	{
		return;
	}
	const TMap<FString, FString> S = ReadState(FPaths::Combine(Folder, GNewWorldState));
	if (!S.Contains(TEXT("seed")) || !S.Contains(TEXT("knows")))
	{
		Finish(false, TEXT("no newworld_state.txt from the newworld run"));
		return;
	}
	TArray<FString> Ids;
	S[TEXT("knows")].ParseIntoArrayWS(Ids);
	TArray<FName> Want;
	for (const FString& Id : Ids) { Want.Add(FName(*Id)); }
	const TArray<FName> Known = KnownIds(W->GetKnowledge());
	const int32 Seed = Mode->GetTerrain()->GetSeed();
	const bool bSeed = Seed == FCString::Atoi(*S[TEXT("seed")]);
	const bool bKnows = SameSet(Known, Want);
	const bool bBlank = W->GetKnowledge()->GetOwnChapters().Num() == 0;
	Note(FString::Printf(TEXT("%s  the world came back from seed %d"), bSeed ? TEXT("ok  ") : TEXT("FAIL"), Seed));
	Note(FString::Printf(TEXT("%s  the wizard still knows exactly what was chosen, and the usual starting ideas stayed away: %s"), bKnows ? TEXT("ok  ") : TEXT("FAIL"), *Titles(Known)));
	Note(FString::Printf(TEXT("%s  the grimoire is still blank of chapters of their own"), bBlank ? TEXT("ok  ") : TEXT("FAIL")));
	Finish(bSeed && bKnows && bBlank, bSeed && bKnows && bBlank ? TEXT("3 checks passed: the new wizard and their world came back") : TEXT("something did not come back"));
	NextPhase();
}
