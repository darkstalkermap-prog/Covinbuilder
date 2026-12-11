// Arcane Realms: The Worldweaver
// The player-made puzzle playtests (phase 4). A plot is levelled away from the cottage and the puzzle pieces are set
// out on it; then everything a player does goes through the game's own input:
//   -WWPlaytestSet=mechanisms      Conjure, Tab: the build menu; a category, the Find box and a card are clicked; the
//                                  lever is placed where the wizard looks; the menu again (Find, Enter) for a plank
//                                  door, which snaps into a doorway wall. Enchant (7): threads tied by aiming and
//                                  clicking (lever to sinking wall, plate to rising stair, circle to circle); R opens
//                                  the settings screen: the lectern's word, the dial's number, an item put in the
//                                  chest, the stair told to stay open, the bowl's wanted offering. Then the puzzles are
//                                  solved by hand: the lever sinks the wall; the door, bound, will not open by hand; a
//                                  wrong word does nothing and the right one opens it; standing on the plate raises the
//                                  stair, which stays; the dial turned to 7 unlocks the chest, whose item comes back;
//                                  a trapdoor by hand, then bound to the bowl and opened by an offering; the wizard
//                                  walks through the illusory wall and into a circle, out of the other. Save and quit.
//   -WWPlaytestSet=mechanismsload  every piece, thread, word, number and state is back; the lever pushed back closes
//                                  the wall; the circles still carry the wizard.
#include "Game/WWPlaytest.h"

#include "ArcaneRealms.h"
#include "Building/WWBuildCatalog.h"
#include "Building/WWBuildPiece.h"
#include "Building/WWMechanismSubsystem.h"
#include "Components/Button.h"
#include "Components/CapsuleComponent.h"
#include "Components/EditableTextBox.h"
#include "Core/WWMechanisms.h"
#include "EngineUtils.h"
#include "Game/WWGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Items/WWSatchelComponent.h"
#include "Magic/WWSpellbookComponent.h"
#include "Magic/WWSpells.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Player/WWWizardCharacter.h"
#include "UI/WWBuildMenuWidget.h"
#include "UI/WWEnchantWidget.h"
#include "World/WWTerrain.h"
#include "World/WWVegetationManager.h"

namespace
{
	double MechSettle()
	{
		double S = 6.0;
		FParse::Value(FCommandLine::Get(), TEXT("WWPlaytestSettle="), S);
		return S;
	}

	const TCHAR* GMechState = TEXT("mechanisms_state.txt");
	int32 MechSteady = 0;   // frames in a row the playtest's aim has stayed on its piece
	const TCHAR* GWord = TEXT("Moonlight");

	/** Where each piece goes, from the plot's centre (all face -Y, toward where the wizard comes from). */
	struct FMechSpot { const TCHAR* Who; const TCHAR* Def; FVector2D At; };
	const FMechSpot GMechSpots[] = {
		{ TEXT("doorway"), TEXT("WallDoor"), FVector2D(0.f, 300.f) },
		{ TEXT("wall"), TEXT("SinkingWall"), FVector2D(-420.f, 300.f) },
		{ TEXT("stair"), TEXT("RisingStair"), FVector2D(520.f, 420.f) },
		{ TEXT("trap"), TEXT("Trapdoor"), FVector2D(-850.f, 250.f) },
		{ TEXT("chest"), TEXT("Chest"), FVector2D(-700.f, -250.f) },
		{ TEXT("lectern"), TEXT("Lectern"), FVector2D(-250.f, -250.f) },
		{ TEXT("plate"), TEXT("PressurePlate"), FVector2D(620.f, -200.f) },
		{ TEXT("dial"), TEXT("RuneDial"), FVector2D(-430.f, -560.f) },
		{ TEXT("bowl"), TEXT("OfferingBowl"), FVector2D(-1000.f, -250.f) },
		{ TEXT("circleA"), TEXT("TeleportCircle"), FVector2D(-300.f, -1050.f) },
		{ TEXT("circleB"), TEXT("TeleportCircle"), FVector2D(800.f, -1050.f) },
		{ TEXT("illusion"), TEXT("IllusoryWall"), FVector2D(1050.f, -450.f) },
		{ TEXT("rug"), TEXT("Rug"), FVector2D(150.f, -650.f) },
		{ TEXT("candles"), TEXT("CandleStand"), FVector2D(380.f, -640.f) },
		{ TEXT("fern"), TEXT("PottedFern"), FVector2D(-80.f, -700.f) },
		{ TEXT("shelf"), TEXT("WallShelf"), FVector2D(-850.f, 500.f) },
		{ TEXT("tapestry"), TEXT("Tapestry"), FVector2D(-420.f, 360.f) },
	};
	const FVector2D GLeverAt(250.f, -260.f);

	int32 MechPieceIndex(const TCHAR* Id)
	{
		const TArray<FWWPieceDef>& All = FWWBuildCatalog::Pieces();
		return All.IndexOfByPredicate([Id](const FWWPieceDef& D) { return D.Id == FName(Id); });
	}

	FString MechIds(const TArray<int32>& In)
	{
		TArray<FString> Out;
		for (const int32 V : In) { Out.Add(FString::FromInt(V)); }
		return FString::Join(Out, TEXT(","));
	}

	TMap<FString, FString> MechReadState(const FString& File)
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

bool AWWPlaytest::AimOn(const AActor* Target, const FVector& Point, float DeltaSeconds)
{
	AimAt(Point, DeltaSeconds);
	APlayerController* PC = Controller();
	AWWWizardCharacter* W = Wizard();
	if (!PC || !W || !PC->PlayerCameraManager || !Target)
	{
		return false;
	}
	// The same ray as AWWWizardCharacter::BuildSpellContext: from the camera, started level with the wizard.
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	const FVector Dir = PC->GetControlRotation().Vector();
	const float Skip = FMath::Max(0.f, FVector::DotProduct(W->GetActorLocation() - Eye, Dir));
	FHitResult Hit;
	FCollisionQueryParams Query(FName(TEXT("PlaytestAimOn")), false, W);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye + Dir * Skip, Eye + Dir * 30000.f, ECC_Visibility, Query))
	{
		return false;
	}
	const UWWMechanismSubsystem* Sub = UWWMechanismSubsystem::Get(this);
	return Hit.GetActor() == Target || (Sub && Sub->Aimed(Hit) == Target);
}

void AWWPlaytest::TickMechanisms(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	APlayerController* PC = Controller();
	AWWGameMode* Mode = AWWGameMode::Get(this);
	UWWMechanismSubsystem* Sub = UWWMechanismSubsystem::Get(this);
	if (!W || !PC || !Mode || !Sub || !W->GetSatchel())
	{
		return;
	}
	SubClock += DeltaSeconds;
	UWWSatchelComponent* Satchel = W->GetSatchel();
	auto Fail = [this](const FString& Why) { Finish(false, Why); PhaseClock = 0.0; };
	auto Step = [this](int32 Next) { SubStep = Next; SubClock = 0.0; };
	auto P = [this](const TCHAR* Who) { const TWeakObjectPtr<AActor>* Found = Mech.Find(FName(Who)); return Found ? Cast<AWWBuildPiece>(Found->Get()) : nullptr; };
	// Where to aim at a piece: its thread point, or for a circle one of its standing stones (its middle is open ground).
	auto Point = [](const AWWBuildPiece* Piece)
	{
		if (!Piece) { return FVector::ZeroVector; }
		if (Piece->GetOpens() == WWMechanisms::Circle) { return Piece->GetActorTransform().TransformPosition(FVector(0.f, -45.f, 0.f)); }   // its ground
		if (Piece->GetTrigger() == WWMechanisms::Lever) { return Piece->GetActorTransform().TransformPosition(FVector(0.f, 0.f, 14.f)); }  // its base: the handle is thin
		return Piece->GetThreadPoint();
	};
	// What a place to stand must see: the piece, or for a circle (aimed at by its ground) just the spot.
	auto Expect = [](const AWWBuildPiece* Piece) -> const AActor* { return Piece && Piece->GetOpens() == WWMechanisms::Circle ? nullptr : Piece; };
	// Stand near a piece and aim at it: 0 still going, 1 on the frame the aim lands, 2 afterwards (the aim is held), -1 failed.
	auto Approach = [&](AWWBuildPiece* Piece, float Distance, const FVector* Where = nullptr) -> int32
	{
		const FVector At = Where ? *Where : Point(Piece);
		if (SubStep == 0)
		{
			if (!Piece || !StandNear(At, Distance, Expect(Piece))) { return -1; }
			Step(1);
			return 0;
		}
		const bool bOn = AimOn(Piece, At, DeltaSeconds);
		// The aim must have stayed on the piece for a few frames, as a player waits for the prompt before pressing.
		MechSteady = bOn ? MechSteady + 1 : 0;
		if (SubStep == 1)
		{
			if (MechSteady >= 5 && SubClock > 0.7) { Step(2); return 1; }
			return SubClock > 9.0 ? -1 : 0;
		}
		return 2;
	};
	auto Selected = [W]() { return W->GetSpellbook() ? W->GetSpellbook()->GetSelectedSpell() : nullptr; };
	UWWBuildMenuWidget* Menu = W->GetBuildMenuScreen();
	UWWEnchantWidget* Screen = W->GetEnchantScreen();
	const bool bMenuUp = Menu && Menu->IsInViewport();
	const bool bScreenUp = Screen && Screen->IsInViewport();
	// R with Enchant in hand opens a piece's settings; Do runs on the screen once it is up, then Done is clicked.
	auto Settings = [&](const TCHAR* Who, TFunction<bool()> Do, TFunction<void()> Verify)
	{
		AWWBuildPiece* Piece = P(Who);
		const int32 A = SubStep <= 2 ? Approach(Piece, 600.f) : 2;
		if (A < 0) { Fail(FString::Printf(TEXT("could not aim at the %s"), Who)); return; }
		if (A == 1) { Tap(EKeys::R); }
		else if (SubStep == 2 && bScreenUp && Screen->GetPiece() == Piece && SubClock > 0.8) { Step(3); }
		else if (SubStep == 2 && SubClock > 4.0) { Fail(FString::Printf(TEXT("R with Enchant did not open the %s's settings"), Who)); }
		else if (SubStep == 3 && Do()) { Step(4); }
		else if (SubStep == 4 && SubClock > 0.6) { UiClick(Screen->GetDoneButton()); Step(5); }
		else if (SubStep == 5 && SubClock > 0.6) { Verify(); }
	};

	switch (Phase)
	{
	case 0:
	{
		if (PhaseClock < MechSettle())
		{
			return;
		}
		// A plot away from the cottage and the village: the flattest of a ring of candidates, levelled like a summoned one.
		AWWTerrain* Terrain = Mode->GetTerrain();
		const FVector Me = W->GetActorLocation();
		float Best = TNumericLimits<float>::Max();
		for (int32 Ring = 0; Ring < 3; ++Ring)
		{
			for (int32 I = 0; I < 12; ++I)
			{
				const float Yaw = FMath::DegreesToRadians(I * 30.f + Ring * 15.f);
				const FVector2D C = FVector2D(Me) + FVector2D(FMath::Cos(Yaw), FMath::Sin(Yaw)) * (2800.f + Ring * 1200.f);
				if (!Terrain->IsInside(C.X, C.Y, 2500.f))
				{
					continue;
				}
				bool bClear = true;
				for (TActorIterator<AWWBuildPiece> It(GetWorld()); It && bClear; ++It)
				{
					bClear = FVector::Dist2D(It->GetActorLocation(), FVector(C, 0.f)) > 2600.f;
				}
				float Lo = TNumericLimits<float>::Max(), Hi = -Lo;
				bool bDry = true;
				for (int32 X = -2; X <= 2 && bDry; ++X)
				{
					for (int32 Y = -2; Y <= 2 && bDry; ++Y)
					{
						const FVector2D S = C + FVector2D(X * 550.f, Y * 450.f - 250.f);
						bDry = !Terrain->IsUnderWater(S.X, S.Y);
						const float H = Terrain->GetHeightAt(S.X, S.Y);
						Lo = FMath::Min(Lo, H);
						Hi = FMath::Max(Hi, H);
					}
				}
				if (bClear && bDry && Hi - Lo < Best)
				{
					Best = Hi - Lo;
					MechCentre = FVector(C, 0.f);
				}
			}
		}
		if (Best == TNumericLimits<float>::Max())
		{
			Fail(TEXT("no dry, open plot for the puzzle yard"));
			return;
		}
		const FVector Plot(MechCentre.X, MechCentre.Y - 250.f, 0.f);
		const float Height = FMath::Max(Terrain->GetHeightAt(Plot.X, Plot.Y), Terrain->GetWaterLevel() + 40.f);
		for (int32 Pass = 0; Pass < 6; ++Pass)
		{
			Terrain->ApplyBrush(EWWTerrainBrush::Flatten, FVector(Plot.X, Plot.Y, Height), 3200.f, 1.f, Height);
		}
		if (AWWVegetationManager* Plants = Mode->GetVegetation())
		{
			Plants->RemovePlants(FVector(Plot.X, Plot.Y, Height), 1900.f);
		}
		MechCentre.Z = Height;
		for (const FMechSpot& Spot : GMechSpots)
		{
			const FVector At = Ground(FVector2D(MechCentre) + Spot.At);
			AWWBuildPiece* Piece = FWWBuildCatalog::SpawnPiece(GetWorld(), FName(Spot.Def), FTransform(FRotator::ZeroRotator, At));
			if (!Piece) { Fail(FString::Printf(TEXT("could not set out a %s"), Spot.Def)); return; }
			Mech.Add(FName(Spot.Who), Piece);
		}
		Satchel->AddItem(TEXT("Branches"), 3);
		Satchel->AddItem(TEXT("Resin"), 2);
		Note(FString::Printf(TEXT("puzzle yard at (%.0f, %.0f), levelled at %.0f cm (the ground there varied %.0f cm); %d pieces set out; satchel: %d branches, %d resin"),
			MechCentre.X, MechCentre.Y, Height, Best, Mech.Num(), Satchel->Count(TEXT("Branches")), Satchel->Count(TEXT("Resin"))));
		NextPhase();
		break;
	}
	case 1:   // Conjure in hand, then Tab: the build menu
		if (SubStep == 0)
		{
			if (!StandNear(Ground(FVector2D(MechCentre) + GLeverAt), 420.f, nullptr)) { Fail(TEXT("nowhere to stand by the lever's spot")); break; }
			Tap(EKeys::Three);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.8)
		{
			if (!Cast<UWWSpell_Conjure>(Selected())) { Fail(TEXT("3 did not take up Conjure")); break; }
			Tap(EKeys::Tab);
			Step(2);
		}
		else if (SubStep == 2 && bMenuUp && SubClock > 1.0 && (Menu->PicturesPending() == 0 || SubClock > 8.0))
		{
			Check(PC->bShowMouseCursor && !Menu->IsStructures() && Menu->GetShown().Num() > 0 && Menu->PicturesPending() == 0,
				FString::Printf(TEXT("Tab with Conjure opens the build menu with the mouse: %d cards in '%s', every picture drawn (%d still to draw)"),
					Menu->GetShown().Num(), *Menu->GetCategory(), Menu->PicturesPending()));
		}
		else if (SubStep == 2 && SubClock > 5.0 && !bMenuUp)
		{
			Fail(TEXT("Tab with Conjure did not open the build menu"));
		}
		break;
	case 2:   // the "Doors and mechanisms" category
		if (SubStep == 0)
		{
			if (UiClick(Menu->GetCategoryButton(TEXT("Doors and mechanisms")))) { Step(1); }
			else if (PhaseClock > 2.0) { Fail(TEXT("no 'Doors and mechanisms' category to click")); }
		}
		else if (SubClock > 1.2)
		{
			int32 Mechanisms = 0;
			for (const int32 I : Menu->GetShown()) { Mechanisms += FWWBuildCatalog::Pieces()[I].Category == TEXT("Doors and mechanisms") ? 1 : 0; }
			Check(Menu->GetCategory() == TEXT("Doors and mechanisms") && Mechanisms == Menu->GetShown().Num() && Menu->GetShown().Contains(MechPieceIndex(TEXT("Lever"))),
				FString::Printf(TEXT("a click shows the doors and mechanisms: %d cards, the lever among them"), Menu->GetShown().Num()));
		}
		break;
	case 3:   // Find "lev", then click the lever's card
		if (SubStep == 0)
		{
			if (UiClick(Menu->GetFindBox())) { Step(1); } else { Fail(TEXT("no Find box")); }
		}
		else if (SubStep == 1 && SubClock > 0.2)
		{
			UiType(TEXT("lev"));
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 0.8)
		{
			Number = Menu->GetShown().Num();
			if (!Menu->GetShown().Contains(MechPieceIndex(TEXT("Lever")))) { Fail(FString::Printf(TEXT("'lev' did not find the lever (%d found)"), Menu->GetShown().Num())); break; }
			UiClick(Menu->GetCard(MechPieceIndex(TEXT("Lever"))));
			Step(3);
		}
		else if (SubStep == 3 && SubClock > 0.8)
		{
			const UWWSpell_Conjure* Conjure = Cast<UWWSpell_Conjure>(Selected());
			Check(!W->IsBuildMenuOpen() && !bMenuUp && !PC->bShowMouseCursor && Conjure && Conjure->GetPieceIndex() == MechPieceIndex(TEXT("Lever")),
				FString::Printf(TEXT("typing 'lev' finds %d card(s); clicking the lever closes the menu with the lever in hand"), static_cast<int32>(Number)));
		}
		break;
	case 4:   // the lever goes where the wizard looks
	{
		const FVector Spot = Ground(FVector2D(MechCentre) + GLeverAt);
		const float Miss = AimAt(Spot, DeltaSeconds);
		if (SubStep == 0 && Miss < 25.f && PhaseClock > 1.0)
		{
			PiecesBefore = CountPieces();
			Tap(EKeys::LeftMouseButton);
			Step(1);
		}
		else if (SubStep == 0 && PhaseClock > 12.0)
		{
			Fail(FString::Printf(TEXT("could not aim at the lever's spot (miss %.0f cm)"), Miss));
		}
		else if (SubStep == 1 && SubClock > 1.0)
		{
			AWWBuildPiece* Found = nullptr;
			for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
			{
				if (!It->IsGhost() && It->GetDefId() == FName(TEXT("Lever")) && FVector::Dist2D(It->GetActorLocation(), Spot) < 150.f) { Found = *It; }
			}
			Mech.Add(TEXT("lever"), Found);
			Check(Found && CountPieces() == PiecesBefore + 1 && Found->GetTrigger() == WWMechanisms::Lever,
				FString::Printf(TEXT("a click conjures the lever where the wizard looks (%.0f cm from the aim)"), Found ? FVector::Dist2D(Found->GetActorLocation(), Spot) : -1.f));
		}
		break;
	}
	case 5:   // the menu again: Find "plank", Enter takes the first
		if (SubStep == 0)
		{
			Tap(EKeys::Tab);
			Step(1);
		}
		else if (SubStep == 1 && bMenuUp && SubClock > 0.8)
		{
			UiType(TEXT("plank"));   // the Find box has the keyboard as soon as the menu opens; the open category's pieces come first
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 0.6)
		{
			Number = Menu->GetShown().Num() > 0 ? Menu->GetShown()[0] : -1;
			UiKey(EKeys::Enter);
			Step(3);
		}
		else if (SubStep == 3 && SubClock > 0.8)
		{
			const UWWSpell_Conjure* Conjure = Cast<UWWSpell_Conjure>(Selected());
			Check(!bMenuUp && Conjure && Conjure->GetPieceIndex() == MechPieceIndex(TEXT("PlankDoor")) && static_cast<int32>(Number) == MechPieceIndex(TEXT("PlankDoor")),
				FString::Printf(TEXT("typing 'plank' at once (%d found, this category's first) and pressing Enter takes the plank door in hand"), Menu->GetShown().Num()));
		}
		else if (SubStep == 1 && SubClock > 5.0)
		{
			Fail(TEXT("Tab did not open the build menu a second time"));
		}
		break;
	case 6:   // aimed at the doorway wall, the door snaps into its opening
	{
		AWWBuildPiece* Doorway = P(TEXT("doorway"));
		const FVector WallPoint = Doorway ? Doorway->GetActorTransform().TransformPosition(FVector(105.f, -10.f, 150.f)) : FVector::ZeroVector;
		const int32 A = Approach(Doorway, 450.f, &WallPoint);
		if (A < 0) { Fail(TEXT("could not aim at the doorway wall")); break; }
		if (A == 1) { PiecesBefore = CountPieces(); Tap(EKeys::LeftMouseButton); }
		else if (A == 2 && SubClock > 1.0)
		{
			AWWBuildPiece* Door = nullptr;
			for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
			{
				if (!It->IsGhost() && It->GetDefId() == FName(TEXT("PlankDoor"))) { Door = *It; }
			}
			Mech.Add(TEXT("door"), Door);
			const float Off = Door ? FVector::Dist(Door->GetActorLocation(), Doorway->GetActorLocation()) : -1.f;
			const float Turn = Door ? FMath::Abs(FRotator::NormalizeAxis(Door->GetActorRotation().Yaw - Doorway->GetActorRotation().Yaw)) : -1.f;
			Check(Door && Off < 1.f && Turn < 0.5f, FString::Printf(TEXT("conjured at a doorway wall, the plank door hangs in its opening (%.1f cm, %.1f degrees off)"), Off, Turn));
		}
		break;
	}
	case 7:   // Enchant in hand
		if (SubStep == 0)
		{
			Tap(EKeys::Seven);
			Step(1);
		}
		else if (SubClock > 0.8)
		{
			Check(Cast<UWWSpell_Enchant>(Selected()) != nullptr, FString::Printf(TEXT("7 takes up Enchant (%d spells in the book)"), W->GetSpellbook()->GetSpells().Num()));
		}
		break;
	case 8:   // a thread from the lever to the sinking wall, by aiming and clicking
	case 9:   // and from the pressure plate to the rising stair
	case 10:  // and the two circles paired
	{
		const TCHAR* FromRole = Phase == 8 ? TEXT("lever") : (Phase == 9 ? TEXT("plate") : TEXT("circleA"));
		const TCHAR* ToRole = Phase == 8 ? TEXT("wall") : (Phase == 9 ? TEXT("stair") : TEXT("circleB"));
		AWWBuildPiece* From = P(FromRole);
		AWWBuildPiece* To = P(ToRole);
		if (SubStep <= 2)
		{
			const int32 A = Approach(From, 700.f);
			if (A < 0) { Fail(FString::Printf(TEXT("could not aim at the %s"), FromRole)); break; }
			if (A == 1) { Tap(EKeys::LeftMouseButton); }
			else if (A == 2 && SubClock > 0.5)
			{
				const UWWSpell_Enchant* Enchant = Cast<UWWSpell_Enchant>(Selected());
				if (!Enchant || Enchant->GetThreadStart() != From) { Fail(FString::Printf(TEXT("clicking the %s did not start a thread"), FromRole)); break; }
				Step(3);
			}
		}
		else if (SubStep == 3)
		{
			const FVector At = Point(To);
			if (AimOn(To, At, DeltaSeconds) && SubClock > 0.7) { Tap(EKeys::LeftMouseButton); Step(4); }
			else if (SubClock > 9.0)
			{
				// The far end may be out of sight from here: stand where both are seen.
				if (!StandNear(At, 700.f, Expect(To))) { Fail(FString::Printf(TEXT("could not aim at the %s"), ToRole)); }
				SubClock = 0.0;
			}
		}
		else if (SubStep == 4 && SubClock > 0.8)
		{
			const bool bTied = Phase == 10 ? Sub->PartnerOf(From) == To && Sub->PartnerOf(To) == From : To->Mechanism().Ties.Contains(From->Mechanism().Uid);
			Check(bTied && Cast<UWWSpell_Enchant>(Selected())->GetThreadStart() == nullptr,
				FString::Printf(TEXT("Enchant: click the %s, then the %s: %s"), FromRole, ToRole, Phase == 10 ? TEXT("the circles are paired") : TEXT("tied")));
		}
		break;
	}
	case 11:  // two more threads, tied the same way but straight through the rules (the clicks are proven above)
	{
		bool bA = false, bB = false;
		Sub->Tie(P(TEXT("lectern")), P(TEXT("door")), bA);
		Sub->Tie(P(TEXT("dial")), P(TEXT("chest")), bB);
		Check(bA && bB, TEXT("the lectern is tied to the plank door and the dial to the chest"));
		break;
	}
	case 12:  // the lectern's word, on the Enchantment screen
		Settings(TEXT("lectern"), [&]()
		{
			if (SubClock < 0.3) { return false; }
			if (SubClock < 0.6) { if (MechTaps == 0) { UiClick(Screen->GetWordBox()); MechTaps = 1; } return false; }
			UiType(GWord);
			MechTaps = 0;
			return true;
		}, [&]()
		{
			Check(!bScreenUp && P(TEXT("lectern"))->Mechanism().Word == GWord,
				FString::Printf(TEXT("R with Enchant opens the lectern's settings; its word is typed there: '%s'"), *P(TEXT("lectern"))->Mechanism().Word));
		});
		break;
	case 13:  // the dial's right number
		Settings(TEXT("dial"), [&]() { return SubClock > 0.3 && UiClick(Screen->GetNumberButton(7)); }, [&]()
		{
			Check(P(TEXT("dial"))->Mechanism().Number == 7, FString::Printf(TEXT("the dial's right number is chosen: %d"), P(TEXT("dial"))->Mechanism().Number));
		});
		break;
	case 14:  // something in the chest
		Settings(TEXT("chest"), [&]() { return SubClock > 0.3 && UiClick(Screen->GetPutInButton(TEXT("Branches"))); }, [&]()
		{
			const TArray<TPair<FString, int32>>& Items = P(TEXT("chest"))->Mechanism().Items;
			Check(Items.Num() == 1 && Items[0].Key == TEXT("Branches") && Items[0].Value == 1 && Satchel->Count(TEXT("Branches")) == 2,
				FString::Printf(TEXT("one branch goes from the satchel into the chest (%d left in the satchel)"), Satchel->Count(TEXT("Branches"))));
		});
		break;
	case 15:  // the stair stays up once raised
		Settings(TEXT("stair"), [&]() { return SubClock > 0.3 && UiClick(Screen->GetStaysButton(true)); }, [&]()
		{
			Check(P(TEXT("stair"))->Mechanism().Rule.bStays, TEXT("the rising stair is told to stay open for good"));
		});
		break;
	case 16:  // the bowl wants resin
		Settings(TEXT("bowl"), [&]() { return SubClock > 0.3 && UiClick(Screen->GetWantButton(TEXT("Resin"))); }, [&]()
		{
			Check(P(TEXT("bowl"))->Mechanism().Word == TEXT("Resin"), FString::Printf(TEXT("the offering bowl wants '%s'"), *UWWSatchelComponent::ItemName(P(TEXT("bowl"))->Mechanism().Word)));
		});
		break;
	case 17:  // now solve them: another spell in hand
		if (SubStep == 0)
		{
			Tap(EKeys::Four);
			Step(1);
		}
		else if (SubClock > 0.6)
		{
			Check(Cast<UWWSpell_Levitate>(Selected()) != nullptr, TEXT("4 takes up Levitate (R now works the puzzles by hand)"));
		}
		break;
	case 18:  // the lever sinks the wall
	{
		const int32 A = Approach(P(TEXT("lever")), 300.f);
		if (A < 0) { Fail(TEXT("could not reach the lever")); break; }
		if (A == 1) { Note(TEXT("prompt: ") + W->GetAimPrompt()); Tap(EKeys::R); }
		else if (A == 2 && SubClock > 3.4)
		{
			AWWBuildPiece* Wall = P(TEXT("wall"));
			Check(P(TEXT("lever"))->Mechanism().Value == 1 && Wall->IsOpen() && Wall->GetOpenAmount() > 0.99f,
				FString::Printf(TEXT("R pulls the lever and the stone wall sinks (open %.2f)"), Wall->GetOpenAmount()));
		}
		break;
	}
	case 19:  // the plank door is bound: R does not open it
	{
		AWWBuildPiece* Door = P(TEXT("door"));
		const FVector Leaf = Door ? Door->GetActorTransform().TransformPosition(FVector(0.f, 0.f, 120.f)) : FVector::ZeroVector;
		const int32 A = Approach(Door, 300.f, &Leaf);
		if (A < 0) { Fail(TEXT("could not reach the plank door")); break; }
		if (A == 1) { Number = 0.f; Note(TEXT("prompt: ") + W->GetAimPrompt()); Tap(EKeys::R); }
		else if (A == 2 && SubClock > 1.2)
		{
			Check(!Door->IsOpen() && W->GetAimPrompt().Contains(TEXT("bound")), FString::Printf(TEXT("the door tied to the lectern stays shut under R: '%s'"), *W->GetAimPrompt()));
		}
		break;
	}
	case 20:  // a wrong word, then the right one
	case 21:
	{
		AWWBuildPiece* Lectern = P(TEXT("lectern"));
		const int32 A = SubStep <= 2 ? Approach(Lectern, 300.f) : 2;
		if (A < 0) { Fail(TEXT("could not reach the lectern")); break; }
		if (A == 1) { Tap(EKeys::R); }
		else if (SubStep == 2 && W->GetWordScreen() && W->GetWordScreen()->IsInViewport() && SubClock > 0.8)
		{
			UiType(Phase == 20 ? TEXT("sunlight") : TEXT("  moonlight "));
			Step(3);
		}
		else if (SubStep == 2 && SubClock > 4.0) { Fail(TEXT("R at the lectern did not open the word line")); }
		else if (SubStep == 3 && SubClock > 0.5) { UiKey(EKeys::Enter); Step(4); }
		else if (SubStep == 4 && SubClock > 1.6)
		{
			const bool bRight = Phase == 21;
			Check(!W->GetWordScreen()->IsInViewport() && (Lectern->Mechanism().Value == 1) == bRight && P(TEXT("door"))->IsOpen() == bRight,
				bRight ? FString(TEXT("'  moonlight ' spoken at the lectern (capitals and spaces aside): its word; the plank door swings open"))
					: FString(TEXT("a wrong word ('sunlight') typed straight into the line and spoken: nothing opens")));
		}
		break;
	}
	case 22:  // standing on the plate raises the stair, and it stays up after stepping off
		if (SubStep == 0)
		{
			AWWBuildPiece* Plate = P(TEXT("plate"));
			const float Half = W->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			W->SetActorLocation(Plate->GetActorLocation() + FVector(0.f, 0.f, Half + 12.f), false, nullptr, ETeleportType::TeleportPhysics);
			W->GetCharacterMovement()->StopMovementImmediately();
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.8)
		{
			if (P(TEXT("plate"))->Mechanism().Value != 1) { Fail(TEXT("the plate did not feel the wizard standing on it")); break; }
			StandNear(P(TEXT("stair"))->GetActorLocation(), 700.f, nullptr);
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 3.6)
		{
			AWWBuildPiece* Stair = P(TEXT("stair"));
			Check(P(TEXT("plate"))->Mechanism().Value == 0 && Stair->IsOpen() && Stair->GetOpenAmount() > 0.99f,
				FString::Printf(TEXT("standing on the plate presses it; the stair rises and stays up after stepping off (open %.2f)"), Stair->GetOpenAmount()));
		}
		break;
	case 23:  // the dial turned to 7 unlocks the chest
	{
		AWWBuildPiece* Dial = P(TEXT("dial"));
		const int32 A = Approach(Dial, 300.f);
		if (A < 0) { Fail(TEXT("could not reach the dial")); break; }
		if (A == 1) { Tap(EKeys::R); MechTaps = 1; LastTap = Clock; }
		else if (A == 2 && MechTaps < 7 && Clock - LastTap > 0.35) { Tap(EKeys::R); ++MechTaps; LastTap = Clock; }
		else if (A == 2 && MechTaps >= 7 && Clock - LastTap > 1.4)
		{
			MechTaps = 0;
			Check(Dial->Mechanism().Value == 7 && P(TEXT("chest"))->IsOpen(), FString::Printf(TEXT("R turns the dial seven times: it shows %d and the chest unlocks"), Dial->Mechanism().Value));
		}
		break;
	}
	case 24:  // the chest's branch goes back into the satchel
	{
		AWWBuildPiece* Chest = P(TEXT("chest"));
		const int32 A = Approach(Chest, 300.f);
		if (A < 0) { Fail(TEXT("could not reach the chest")); break; }
		if (A == 1) { Tap(EKeys::R); }
		else if (A == 2 && SubClock > 1.0)
		{
			Check(Chest->Mechanism().Items.Num() == 0 && Satchel->Count(TEXT("Branches")) == 3, FString::Printf(TEXT("R at the open chest: the branch is taken (%d in the satchel)"), Satchel->Count(TEXT("Branches"))));
		}
		break;
	}
	case 25:  // a trapdoor by hand, then bound to the bowl and opened by an offering
	{
		AWWBuildPiece* Trap = P(TEXT("trap"));
		AWWBuildPiece* Bowl = P(TEXT("bowl"));
		if (SubStep <= 2)
		{
			const int32 A = Approach(Trap, 300.f);
			if (A < 0) { Fail(TEXT("could not reach the trapdoor")); break; }
			if (A == 1) { Tap(EKeys::R); }
			else if (A == 2 && SubClock > 0.8 && W->GetAimPrompt().Contains(TEXT("close the trapdoor"))) { Number = Trap->IsOpen() ? 1.f : 0.f; Tap(EKeys::R); Step(3); }
			else if (A == 2 && SubClock > 6.0) { Fail(FString::Printf(TEXT("the trapdoor did not open by hand, or its open hole could not be aimed at ('%s')"), *W->GetAimPrompt())); }
		}
		else if (SubStep == 3 && !AimOn(Trap, Point(Trap), DeltaSeconds) && SubClock < 4.0)
		{
		}
		else if (SubStep == 3 && SubClock > 0.8)
		{
			const bool bOpenedShut = Number > 0.f && !Trap->IsOpen();
			bool bTied = false;
			Sub->Tie(Bowl, Trap, bTied);
			if (!bOpenedShut || !bTied) { Fail(FString::Printf(TEXT("the trapdoor did not open and shut by hand (%s), or would not tie"), Number > 0.f ? TEXT("opened") : TEXT("stayed shut"))); break; }
			Tap(EKeys::R);
			Step(4);
		}
		else if (SubStep == 4 && SubClock > 0.8)
		{
			AimOn(Trap, Point(Trap), DeltaSeconds);
			if (Trap->IsOpen() || !W->GetAimPrompt().Contains(TEXT("bound"))) { Fail(FString::Printf(TEXT("the trapdoor tied to the bowl opened by hand, or did not say it is bound ('%s')"), *W->GetAimPrompt())); break; }
			SubStep = 0;
			Step(5);
		}
		else if (SubStep == 5)
		{
			if (!StandNear(Point(Bowl), 300.f, Bowl)) { Fail(TEXT("could not reach the bowl")); break; }
			Step(6);
		}
		else if (SubStep == 6)
		{
			if (AimOn(Bowl, Point(Bowl), DeltaSeconds) && SubClock > 0.7) { Note(TEXT("prompt: ") + W->GetAimPrompt()); Tap(EKeys::R); Step(7); }
			else if (SubClock > 9.0) { Fail(TEXT("could not aim at the bowl")); }
		}
		else if (SubStep == 7 && SubClock > 1.2)
		{
			Check(Bowl->Mechanism().Value == 1 && Satchel->Count(TEXT("Resin")) == 1 && Trap->IsOpen(),
				TEXT("the trapdoor opens and shuts by hand; tied to the bowl it will not; resin set in the bowl opens it"));
		}
		break;
	}
	case 26:  // walking through the illusory wall
	{
		AWWBuildPiece* Wall = P(TEXT("illusion"));
		const FVector Base = Wall->GetActorLocation();
		if (SubStep == 0)
		{
			const float Half = W->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			W->SetActorLocation(Ground(FVector2D(Base) + FVector2D(0.f, -260.f)) + FVector(0.f, 0.f, Half + 10.f), false, nullptr, ETeleportType::TeleportPhysics);
			W->GetCharacterMovement()->StopMovementImmediately();
			Step(1);
		}
		else if (SubStep == 1)
		{
			if (TurnToward(Base + FVector(0.f, 3000.f, 0.f), -5.f, DeltaSeconds) < 2.f && SubClock > 0.8) { Hold(EKeys::W); Step(2); }
			else if (SubClock > 6.0) { Fail(TEXT("could not turn toward the illusory wall")); }
		}
		else if (SubStep == 2 && SubClock > 1.6)
		{
			Let(EKeys::W);
			FHitResult Hit;
			const FVector Eye = Base + FVector(0.f, -200.f, 150.f);
			// Simple collision, as the game's aim traces (a complex trace passes through built pieces).
			const bool bSeen = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + FVector(0.f, 400.f, 0.f), ECC_Visibility,
				FCollisionQueryParams(FName(TEXT("PlaytestIllusion")), false, W)) && Hit.GetActor() == Wall;
			const float Past = W->GetActorLocation().Y - Base.Y;
			Check(Past > 120.f && bSeen, FString::Printf(TEXT("the illusory wall looks solid (the aim ray stops on it) yet the wizard walks %.0f cm through and beyond it"), Past));
		}
		break;
	}
	case 27:  // into one circle, out of the other
	{
		AWWBuildPiece* A = P(TEXT("circleA"));
		AWWBuildPiece* B = P(TEXT("circleB"));
		if (SubStep == 0)
		{
			const float Half = W->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			W->SetActorLocation(Ground(FVector2D(A->GetActorLocation()) + FVector2D(0.f, -330.f)) + FVector(0.f, 0.f, Half + 10.f), false, nullptr, ETeleportType::TeleportPhysics);
			W->GetCharacterMovement()->StopMovementImmediately();
			Step(1);
		}
		else if (SubStep == 1)
		{
			if (TurnToward(A->GetActorLocation(), -10.f, DeltaSeconds) < 2.f && SubClock > 0.6) { Hold(EKeys::W); Step(2); }
			else if (SubClock > 6.0) { Fail(TEXT("could not turn toward the circle")); }
		}
		else if (SubStep == 2 && (FVector::Dist2D(W->GetActorLocation(), B->GetActorLocation()) < 150.f || SubClock > 4.0))
		{
			Let(EKeys::W);
			Step(3);
		}
		else if (SubStep == 3 && SubClock > 1.0)
		{
			const float FromB = FVector::Dist2D(W->GetActorLocation(), B->GetActorLocation());
			Check(FromB < 250.f && Sub->IsAwake(A), FString::Printf(TEXT("walking into one teleport circle, the wizard steps out of the other, 11 m away (%.0f cm from its middle)"), FromB));
		}
		break;
	}
	case 28:  // a look at the yard with the threads showing
		if (SubStep == 0)
		{
			Tap(EKeys::Seven);
			StandNear(Ground(FVector2D(MechCentre) + FVector2D(0.f, -400.f)), 1300.f, nullptr);
			Step(1);
		}
		else if (SubStep == 1)
		{
			AimAt(MechCentre + FVector(-150.f, 0.f, 0.f), DeltaSeconds);
			if (SubClock > 2.5)
			{
				Check(true, TEXT("a look over the yard with Enchant in hand (threads drawn)"));
			}
		}
		break;
	case 29:
	{
		FString State;
		for (const TPair<FName, TWeakObjectPtr<AActor>>& Pair : Mech)
		{
			if (const AWWBuildPiece* Piece = Cast<AWWBuildPiece>(Pair.Value.Get()))
			{
				const FVector L = Piece->GetActorLocation();
				State += FString::Printf(TEXT("%s %s %d %.0f %.0f %s\n"), *Pair.Key.ToString(), *Piece->GetDefId().ToString(), Piece->Mechanism().Uid, L.X, L.Y, *MechIds(Piece->Mechanism().Ties));
			}
		}
		State += FString::Printf(TEXT("branches %d\nresin %d\n"), Satchel->Count(TEXT("Branches")), Satchel->Count(TEXT("Resin")));
		FFileHelper::SaveStringToFile(State, *FPaths::Combine(Folder, GMechState));
		Note(TEXT("mechanisms: ") + State.Replace(TEXT("\n"), TEXT("; ")));
		Tap(EKeys::Escape);
		NextPhase();
		break;
	}
	case 30:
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

void AWWPlaytest::TickMechanismsLoad(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	APlayerController* PC = Controller();
	UWWMechanismSubsystem* Sub = UWWMechanismSubsystem::Get(this);
	if (!W || !PC || !Sub || !W->GetSatchel())
	{
		return;
	}
	SubClock += DeltaSeconds;
	auto Fail = [this](const FString& Why) { Finish(false, Why); PhaseClock = 0.0; };
	auto Step = [this](int32 Next) { SubStep = Next; SubClock = 0.0; };
	auto P = [this](const TCHAR* Who) { const TWeakObjectPtr<AActor>* Found = Mech.Find(FName(Who)); return Found ? Cast<AWWBuildPiece>(Found->Get()) : nullptr; };

	switch (Phase)
	{
	case 0:
	{
		if (PhaseClock < MechSettle())
		{
			return;
		}
		const TMap<FString, FString> S = MechReadState(FPaths::Combine(Folder, GMechState));
		if (!S.Contains(TEXT("lever")) || !S.Contains(TEXT("circleB")))
		{
			Fail(TEXT("no mechanisms_state.txt from the mechanisms run"));
			return;
		}
		// Each piece is found again where it stood, by its kind, and must carry the same id and threads.
		TArray<FString> Wrong;
		for (const TPair<FString, FString>& Pair : S)
		{
			TArray<FString> Parts;
			Pair.Value.ParseIntoArray(Parts, TEXT(" "));
			if (Parts.Num() < 4) { continue; }
			const FName Def(*Parts[0]);
			const int32 Uid = FCString::Atoi(*Parts[1]);
			const FVector2D At(FCString::Atof(*Parts[2]), FCString::Atof(*Parts[3]));
			const FString Ties = Parts.Num() > 4 ? Parts[4] : FString();
			AWWBuildPiece* Found = nullptr;
			for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
			{
				// The kind matters: a door stands exactly where its doorway wall stands.
				if (!It->IsGhost() && It->GetDefId() == Def && FVector2D::Distance(FVector2D(It->GetActorLocation()), At) < 2.f) { Found = *It; }
			}
			Mech.Add(FName(*Pair.Key), Found);
			if (!Found) { Wrong.Add(Pair.Key + TEXT(" missing")); continue; }
			if (Found->HasMechanism() && (Found->Mechanism().Uid != Uid || MechIds(Found->Mechanism().Ties) != Ties))
			{
				Wrong.Add(FString::Printf(TEXT("%s id %d threads '%s' (was %d '%s')"), *Pair.Key, Found->Mechanism().Uid, *MechIds(Found->Mechanism().Ties), Uid, *Ties));
			}
		}
		Check(Wrong.Num() == 0, Wrong.Num() == 0 ? FString::Printf(TEXT("all %d pieces are back where they stood, with their ids and threads"), Mech.Num())
			: TEXT("pieces did not come back as they were: ") + FString::Join(Wrong, TEXT("; ")));
		break;
	}
	case 1:
	{
		for (const TCHAR* Who : { TEXT("lever"), TEXT("wall"), TEXT("door"), TEXT("stair"), TEXT("chest"), TEXT("trap"), TEXT("lectern"), TEXT("dial"), TEXT("bowl"), TEXT("circleA"), TEXT("circleB") })
		{
			if (!P(Who)) { Fail(FString::Printf(TEXT("the %s did not come back"), Who)); return; }
		}
		AWWBuildPiece* Lectern = P(TEXT("lectern"));
		AWWBuildPiece* Dial = P(TEXT("dial"));
		AWWBuildPiece* Chest = P(TEXT("chest"));
		AWWBuildPiece* Bowl = P(TEXT("bowl"));
		AWWBuildPiece* Stair = P(TEXT("stair"));
		// Each thing that should have come back, named when it did not.
		TArray<FString> Wrong;
		auto Want = [&Wrong](bool bOk, const TCHAR* What) { if (!bOk) { Wrong.Add(What); } };
		Want(Lectern->Mechanism().Word == GWord, TEXT("the lectern's word"));
		Want(Dial->Mechanism().Number == 7 && Dial->Mechanism().Value == 7, TEXT("the dial's number and face"));
		Want(Bowl->Mechanism().Word == TEXT("Resin") && Bowl->Mechanism().Value == 1, TEXT("the bowl's wish and offering"));
		Want(Stair->Mechanism().Rule.bStays, TEXT("the stair's rule"));
		Want(Sub->PartnerOf(P(TEXT("circleA"))) == P(TEXT("circleB")), TEXT("the circles' pairing"));
		Want(P(TEXT("lever"))->Mechanism().Value == 1, TEXT("the lever pulled"));
		Want(P(TEXT("wall"))->GetOpenAmount() > 0.99f, TEXT("the wall sunk"));
		Want(Stair->GetOpenAmount() > 0.99f, TEXT("the stair up"));
		Want(P(TEXT("door"))->GetOpenAmount() > 0.99f, TEXT("the door open"));
		Want(Chest->IsOpen() && Chest->Mechanism().Items.Num() == 0, TEXT("the chest open and empty"));
		Want(P(TEXT("trap"))->IsOpen(), TEXT("the trapdoor open"));
		const UWWSatchelComponent* Satchel = W->GetSatchel();
		Want(Satchel->Count(TEXT("Branches")) == 3 && Satchel->Count(TEXT("Resin")) == 1, TEXT("the satchel"));
		Check(Wrong.Num() == 0, Wrong.Num() == 0
			? FString::Printf(TEXT("settings back (word '%s', dial %d of %d, bowl holds %s, stair stays, circles paired), states back (lever pulled, wall sunk, stair up, door open, chest open and empty, trapdoor open) and the satchel"),
				*Lectern->Mechanism().Word, Dial->Mechanism().Value, Dial->Mechanism().Number, *UWWSatchelComponent::ItemName(Bowl->Mechanism().Word).ToLower())
			: TEXT("not back as they were: ") + FString::Join(Wrong, TEXT(", ")));
		break;
	}
	case 2:   // the lever pushed back closes the wall again (it closes when let go, after 0 s)
	{
		AWWBuildPiece* Lever = P(TEXT("lever"));
		const FVector Base = Lever->GetActorTransform().TransformPosition(FVector(0.f, 0.f, 14.f));   // the handle is thin
		if (SubStep == 0)
		{
			if (!StandNear(Base, 300.f, Lever)) { Fail(TEXT("could not reach the lever")); break; }
			Tap(EKeys::Four);   // the world was saved with Enchant in hand, whose R opens settings instead
			Step(1);
		}
		else if (SubStep == 1)
		{
			if (SubClock < 0.6) { AimOn(Lever, Base, DeltaSeconds); break; }
			MechSteady = AimOn(Lever, Base, DeltaSeconds) ? MechSteady + 1 : 0;
			if (MechSteady >= 5 && SubClock > 0.7) { Tap(EKeys::R); Step(2); }
			else if (SubClock > 9.0) { Fail(TEXT("could not aim at the lever")); }
		}
		else if (SubStep == 2)
		{
			AimOn(Lever, Base, DeltaSeconds);
			if (SubClock > 3.4)
			{
				AWWBuildPiece* Wall = P(TEXT("wall"));
				Check(Lever->Mechanism().Value == 0 && !Wall->IsOpen() && Wall->GetOpenAmount() < 0.01f,
					FString::Printf(TEXT("after loading, R pushes the lever back and the wall rises again (open %.2f)"), Wall->GetOpenAmount()));
			}
		}
		break;
	}
	case 3:   // the circles still carry the wizard
	{
		AWWBuildPiece* A = P(TEXT("circleA"));
		AWWBuildPiece* B = P(TEXT("circleB"));
		if (SubStep == 0)
		{
			const float Half = W->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			W->SetActorLocation(Ground(FVector2D(B->GetActorLocation()) + FVector2D(0.f, -330.f)) + FVector(0.f, 0.f, Half + 10.f), false, nullptr, ETeleportType::TeleportPhysics);
			W->GetCharacterMovement()->StopMovementImmediately();
			Step(1);
		}
		else if (SubStep == 1)
		{
			if (TurnToward(B->GetActorLocation(), -10.f, DeltaSeconds) < 2.f && SubClock > 0.6) { Hold(EKeys::W); Step(2); }
			else if (SubClock > 6.0) { Fail(TEXT("could not turn toward the circle")); }
		}
		else if (SubStep == 2 && (FVector::Dist2D(W->GetActorLocation(), A->GetActorLocation()) < 150.f || SubClock > 4.0))
		{
			Let(EKeys::W);
			Step(3);
		}
		else if (SubStep == 3 && SubClock > 1.0)
		{
			const float FromA = FVector::Dist2D(W->GetActorLocation(), A->GetActorLocation());
			Check(FromA < 250.f, FString::Printf(TEXT("after loading, walking into the far circle brings the wizard back to the first (%.0f cm from its middle)"), FromA));
		}
		break;
	}
	case 4:
		Finish(Failures == 0, Failures == 0 ? FString::Printf(TEXT("%d checks passed"), Passed) : FString::Printf(TEXT("%d check(s) failed"), Failures));
		break;
	default:
		break;
	}
}
