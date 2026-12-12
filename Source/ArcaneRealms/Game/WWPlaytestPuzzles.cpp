// Arcane Realms: The Worldweaver
// The ready-made puzzle playtest (phase 4, second part):
//   -WWPlaytestSet=puzzles   Four puzzle structures on a levelled yard. The Rune Vault is summoned with the Summon
//                            Structure spell (5, aimed, clicked): its sinking door is tied to three dials, which R turns
//                            to 3, 1, 4; the door sinks, the wizard walks in, the chest gives its reward. The Secret
//                            Library: a wrong word at the lectern does nothing, "lumen" swings the bookshelf door aside,
//                            the wizard walks into the hidden room and opens its chest. The Teleport Shrine: its lower
//                            circle sleeps until R pulls the lever, then carries the wizard up to the platform and back.
//                            The Trap Corridor, walked with W: the plate drops the gate behind, a gust vent throws the
//                            wizard back, the lever puts the vents to sleep, a snare rune holds the wizard for three
//                            seconds, the shut gate bars the way until R turns the dial to 5, and the chest at the end
//                            gives its reward; the first gate rises again on its own. The puzzle map (Tab with Enchant):
//                            the vault's door and dials as cards, a right-click cuts a thread, a drag ties it again, a
//                            click on a card opens its enchantment and Done brings the map back; Esc closes it; "Puzzle
//                            map" on the shrine lever's enchantment opens it round the lever. Save and quit.
#include "Game/WWPlaytest.h"

#include "ArcaneRealms.h"
#include "Building/WWBuildCatalog.h"
#include "Building/WWBuildPiece.h"
#include "Building/WWMechanismSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Core/WWMechanisms.h"
#include "EngineUtils.h"
#include "Game/WWGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Items/WWSatchelComponent.h"
#include "Magic/WWSpellbookComponent.h"
#include "Magic/WWSpells.h"
#include "Misc/CommandLine.h"
#include "Player/WWWizardCharacter.h"
#include "Components/Button.h"
#include "UI/WWEnchantWidget.h"
#include "UI/WWPuzzleMap.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SWindow.h"
#include "World/WWTerrain.h"
#include "World/WWVegetationManager.h"

namespace
{
	double PzSettle()
	{
		double S = 6.0;
		FParse::Value(FCommandLine::Get(), TEXT("WWPlaytestSettle="), S);
		return S;
	}

	/** The four sites (vault, library, shrine, corridor), each a structure's origin once summoned. */
	FVector GPzSite[4];
	int32 GPzSteady = 0;
	int32 GPzGusts = 0;
	FVector GPzHeldAt = FVector::ZeroVector;
	double GPzHeldClock = 0.0;
	TSet<TWeakObjectPtr<AActor>> GPzBefore;

	int32 PzStructure(const TCHAR* Id)
	{
		return FWWBuildCatalog::Structures().IndexOfByPredicate([Id](const FWWStructureDef& S) { return S.Id == FName(Id); });
	}

	/** The floor under a spot: the highest surface a capsule would stand on (terrain or built floor). */
	FVector PzFloor(UWorld* World, const FVector2D& At, float Top, const AActor* Ignore)
	{
		FHitResult Hit;
		FCollisionQueryParams Query(FName(TEXT("PlaytestPzFloor")), false, Ignore);
		if (World->LineTraceSingleByChannel(Hit, FVector(At, Top), FVector(At, Top - 3000.f), ECC_Pawn, Query))
		{
			return Hit.ImpactPoint;
		}
		return FVector(At, Top - 3000.f);
	}

	/** A click of any mouse button on a point of a widget (At: shares of its size), through Slate as a real click goes. */
	bool PzMouse(UWidget* Widget, const FVector2D& At, const FKey& Button)
	{
		if (!Widget || !FSlateApplication::IsInitialized())
		{
			return false;
		}
		const FGeometry& G = Widget->GetTickSpaceGeometry();
		const FVector2f Size = G.GetLocalSize();
		if (Size.X < 2.f || Size.Y < 2.f)
		{
			return false;
		}
		const FVector2D P(G.LocalToAbsolute(FVector2f(Size.X * static_cast<float>(At.X), Size.Y * static_cast<float>(At.Y))));
		TSharedPtr<SWindow> Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
		FSlateApplication& App = FSlateApplication::Get();
		const TSet<FKey> None;
		const TSet<FKey> Down = { Button };
		App.ProcessMouseMoveEvent(FPointerEvent(0, P, P - FVector2D(1.0, 1.0), None, EKeys::Invalid, 0.f, FModifierKeysState()));
		App.ProcessMouseButtonDownEvent(Window.IsValid() ? Window->GetNativeWindow() : nullptr, FPointerEvent(0, P, P, Down, Button, 0.f, FModifierKeysState()));
		App.ProcessMouseButtonUpEvent(FPointerEvent(0, P, P, None, Button, 0.f, FModifierKeysState()));
		return true;
	}
}

bool AWWPlaytest::MakeYard(float Radius, FVector& OutCentre, float& OutSpread, float MinAbove)
{
	AWWWizardCharacter* W = Wizard();
	AWWGameMode* Mode = AWWGameMode::Get(this);
	AWWTerrain* Terrain = Mode ? Mode->GetTerrain() : nullptr;
	if (!W || !Terrain)
	{
		return false;
	}
	// A yard away from everything built: the flattest dry spot of three rings of candidates round the wizard.
	const FVector Me = W->GetActorLocation();
	float Best = TNumericLimits<float>::Max();
	FVector2D Centre = FVector2D::ZeroVector;
	const float Step = Radius * 0.19f;
	// A yard that must stand high above the water looks further afield.
	const bool bHigh = MinAbove > -1e8f;
	for (int32 Ring = 0; Ring < (bHigh ? 22 : 3); ++Ring)
	{
		for (int32 I = 0; I < 12; ++I)
		{
			const float Yaw = FMath::DegreesToRadians(I * 30.f + Ring * 15.f);
			const FVector2D C = FVector2D(Me) + FVector2D(FMath::Cos(Yaw), FMath::Sin(Yaw)) * (Radius + 300.f + Ring * 1500.f);
			if (!Terrain->IsInside(C.X, C.Y, Radius - 200.f))
			{
				continue;
			}
			bool bClear = true;
			for (TActorIterator<AWWBuildPiece> It(GetWorld()); It && bClear; ++It)
			{
				bClear = FVector::Dist2D(It->GetActorLocation(), FVector(C, 0.f)) > Radius;
			}
			float Lo = TNumericLimits<float>::Max(), Hi = -Lo;
			bool bDry = true;
			for (int32 X = -3; X <= 3 && bDry; ++X)
			{
				for (int32 Y = -3; Y <= 3 && bDry; ++Y)
				{
					const FVector2D S = C + FVector2D(X * Step, Y * Step);
					bDry = !Terrain->IsUnderWater(S.X, S.Y);
					const float H = Terrain->GetHeightAt(S.X, S.Y);
					Lo = FMath::Min(Lo, H);
					Hi = FMath::Max(Hi, H);
				}
			}
			if (bClear && bDry && Lo >= Terrain->GetWaterLevel() + MinAbove && Hi - Lo < Best)
			{
				Best = Hi - Lo;
				Centre = C;
			}
		}
	}
	if (Best == TNumericLimits<float>::Max())
	{
		return false;
	}
	// Level it, and clear its plants.
	const float Height = FMath::Max(Terrain->GetHeightAt(Centre.X, Centre.Y), Terrain->GetWaterLevel() + 60.f);
	for (int32 Pass = 0; Pass < 6; ++Pass)
	{
		Terrain->ApplyBrush(EWWTerrainBrush::Flatten, FVector(Centre, Height), Radius, 1.f, Height);
	}
	if (AWWVegetationManager* Plants = Mode->GetVegetation())
	{
		Plants->RemovePlants(FVector(Centre, Height), Radius * 0.86f);
	}
	OutCentre = FVector(Centre, Height);
	OutSpread = Best;
	return true;
}

void AWWPlaytest::TickPuzzles(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	APlayerController* PC = Controller();
	AWWGameMode* Mode = AWWGameMode::Get(this);
	UWWMechanismSubsystem* Sub = UWWMechanismSubsystem::Get(this);
	if (!W || !PC || !Mode || !Sub || !W->GetSatchel() || !Mode->GetTerrain())
	{
		return;
	}
	SubClock += DeltaSeconds;
	AWWTerrain* Terrain = Mode->GetTerrain();
	UWWSatchelComponent* Satchel = W->GetSatchel();
	auto Fail = [this](const FString& Why) { Finish(false, Why); PhaseClock = 0.0; };
	auto Step = [this](int32 Next) { SubStep = Next; SubClock = 0.0; };
	auto P = [this](const FString& Who) { const TWeakObjectPtr<AActor>* Found = Mech.Find(FName(*Who)); return Found ? Cast<AWWBuildPiece>(Found->Get()) : nullptr; };
	// Puzzle pieces of a structure, named "<prefix>.<piece id><n>" in the order the structure lists them.
	auto Register = [this](const FString& Prefix, const TArray<AWWBuildPiece*>& Pieces)
	{
		TMap<FName, int32> Seen;
		for (AWWBuildPiece* Piece : Pieces)
		{
			if (Piece && Piece->HasMechanism())
			{
				int32& N = Seen.FindOrAdd(Piece->GetDefId());
				Mech.Add(FName(*FString::Printf(TEXT("%s.%s%d"), *Prefix, *Piece->GetDefId().ToString(), N)), Piece);
				++N;
			}
		}
	};
	auto Place = [&](const FVector& Site, const FVector2D& Local, float FacingYaw)
	{
		const float Half = W->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector Floor = PzFloor(GetWorld(), FVector2D(Site) + Local, Site.Z + 300.f, W);
		W->SetActorLocation(Floor + FVector(0.f, 0.f, Half + 6.f), false, nullptr, ETeleportType::TeleportPhysics);
		W->GetCharacterMovement()->StopMovementImmediately();
		W->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		PC->SetControlRotation(FRotator(-8.f, FacingYaw, 0.f));
	};
	auto Selected = [W]() { return W->GetSpellbook() ? W->GetSpellbook()->GetSelectedSpell() : nullptr; };
	// Where R is aimed on a piece: a lever by its base (the handle is thin), anything else by its thread point.
	auto Point = [](const AWWBuildPiece* Piece)
	{
		if (!Piece) { return FVector::ZeroVector; }
		if (Piece->GetTrigger() == WWMechanisms::Lever) { return Piece->GetActorTransform().TransformPosition(FVector(0.f, 0.f, 14.f)); }
		return Piece->GetThreadPoint();
	};
	// Aim at a piece from where the wizard stands until the aim has held for a few frames: 0 going, 1 on, -1 failed.
	auto Aim = [&](AWWBuildPiece* Piece) -> int32
	{
		const bool bOn = AimOn(Piece, Point(Piece), DeltaSeconds);
		GPzSteady = bOn ? GPzSteady + 1 : 0;
		if (GPzSteady >= 5 && SubClock > 0.7) { return 1; }
		return SubClock > 9.0 ? -1 : 0;
	};
	// R on a piece N times (a dial turned to its number, a lever pulled, a chest opened): stand in front, aim, press.
	// Returns true once the presses are done and Done() holds; fails the run on a timeout.
	auto PressR = [&](AWWBuildPiece* Piece, const FVector2D& StandFrom, TFunction<bool()> Done, const TCHAR* What) -> bool
	{
		if (!Piece) { Fail(FString::Printf(TEXT("no %s"), What)); return false; }
		if (SubStep == 0)
		{
			Place(Piece->GetActorLocation(), StandFrom, FMath::RadiansToDegrees(FMath::Atan2(-StandFrom.Y, -StandFrom.X)));
			Step(1);
		}
		else if (SubStep == 1)
		{
			const int32 A = Aim(Piece);
			if (A < 0) { Fail(FString::Printf(TEXT("could not aim at the %s"), What)); }
			else if (A == 1) { Step(2); }
		}
		else if (SubStep == 2)
		{
			AimOn(Piece, Point(Piece), DeltaSeconds);
			if (Done()) { Step(3); return true; }
			if (Clock - LastTap > 0.45) { Tap(EKeys::R); LastTap = Clock; }
			if (SubClock > 9.0) { Fail(FString::Printf(TEXT("R on the %s did not do it"), What)); }
		}
		else if (SubStep == 3)
		{
			return true;
		}
		return false;
	};
	// Walk with W toward a point until Arrived() or a timeout: 0 going, 1 arrived, -1 timed out.
	auto Walk = [&](const FVector& Toward, TFunction<bool()> Arrived, double Timeout) -> int32
	{
		TurnToward(Toward, -6.f, DeltaSeconds);
		if (!bWalkHeld) { Hold(EKeys::W); bWalkHeld = true; }
		if (Arrived()) { Let(EKeys::W); bWalkHeld = false; return 1; }
		if (SubClock > Timeout) { Let(EKeys::W); bWalkHeld = false; return -1; }
		return 0;
	};
	auto Local = [](const FVector& Site, const FVector& At) { return At - Site; };

	const FVector& Vault = GPzSite[0];
	const FVector& Library = GPzSite[1];
	const FVector& Shrine = GPzSite[2];
	const FVector& Corridor = GPzSite[3];

	switch (Phase)
	{
	case 0:
	{
		if (PhaseClock < PzSettle())
		{
			return;
		}
		FVector Yard;
		float Spread = 0.f;
		if (!MakeYard(4200.f, Yard, Spread))
		{
			Fail(TEXT("no dry, open yard for the puzzle structures"));
			return;
		}
		const FVector2D Centre(Yard);
		const float Height = static_cast<float>(Yard.Z);
		const float Best = Spread;
		const FVector2D Offsets[4] = { FVector2D(-1500.f, -1500.f), FVector2D(1500.f, -1500.f), FVector2D(-1500.f, 1500.f), FVector2D(1500.f, 1500.f) };
		for (int32 I = 0; I < 4; ++I)
		{
			GPzSite[I] = FVector(Centre + Offsets[I], 0.f);
		}
		const TCHAR* Ids[4] = { TEXT("RuneVault"), TEXT("SecretLibrary"), TEXT("TeleportShrine"), TEXT("TrapCorridor") };
		const TCHAR* Prefixes[4] = { TEXT("vault"), TEXT("lib"), TEXT("shrine"), TEXT("trap") };
		for (int32 I = 1; I < 4; ++I)
		{
			const int32 Index = PzStructure(Ids[I]);
			if (Index < 0) { Fail(FString::Printf(TEXT("no structure %s in the catalogue"), Ids[I])); return; }
			const TArray<AWWBuildPiece*> Pieces = Mode->SummonStructure(FWWBuildCatalog::Structures()[Index], GPzSite[I], 0.f);
			GPzSite[I].Z = Terrain->GetHeightAt(GPzSite[I].X, GPzSite[I].Y);
			Register(Prefixes[I], Pieces);
		}
		GPzSite[0].Z = Terrain->GetHeightAt(GPzSite[0].X, GPzSite[0].Y);
		Note(FString::Printf(TEXT("puzzle yard at (%.0f, %.0f), levelled at %.0f cm (it varied %.0f cm); library, shrine and corridor summoned: %d puzzle pieces"),
			Centre.X, Centre.Y, Height, Best, Mech.Num()));
		NextPhase();
		break;
	}

	// ---------------------------------------------------------------- the Rune Vault, summoned by the spell
	case 1:
		if (SubStep == 0)
		{
			Place(Vault, FVector2D(0.f, -1300.f), 90.f);
			Tap(EKeys::Five);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.8)
		{
			UWWSpell_SummonStructure* Summon = Cast<UWWSpell_SummonStructure>(Selected());
			if (!Summon) { Fail(TEXT("5 did not take up Summon Structure")); break; }
			Summon->SetStructureIndex(PzStructure(TEXT("RuneVault")));
			Step(2);
		}
		else if (SubStep == 2)
		{
			const float Miss = AimAt(Vault, DeltaSeconds);
			if (Miss < 60.f && SubClock > 1.2)
			{
				GPzBefore.Reset();
				for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It) { GPzBefore.Add(*It); }
				Tap(EKeys::LeftMouseButton);
				Step(3);
			}
			else if (SubClock > 8.0) { Fail(FString::Printf(TEXT("could not aim at the vault's site (%.0f cm off)"), Miss)); }
		}
		else if (SubStep == 3 && SubClock > 1.5)
		{
			TArray<AWWBuildPiece*> New, Dials;
			for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
			{
				if (!GPzBefore.Contains(*It)) { New.Add(*It); }
			}
			for (AWWBuildPiece* Piece : New)
			{
				if (Piece->GetDefId() == FName(TEXT("RuneDial"))) { Dials.Add(Piece); }
				else if (Piece->GetDefId() == FName(TEXT("SinkingWall"))) { Mech.Add(TEXT("vault.door"), Piece); }
				else if (Piece->GetDefId() == FName(TEXT("Chest"))) { Mech.Add(TEXT("vault.chest"), Piece); }
			}
			Dials.Sort([](const AWWBuildPiece& A, const AWWBuildPiece& B) { return A.GetActorLocation().X < B.GetActorLocation().X; });
			for (int32 I = 0; I < Dials.Num(); ++I) { Mech.Add(FName(*FString::Printf(TEXT("vault.dial%d"), I)), Dials[I]); }
			AWWBuildPiece* Door = P(TEXT("vault.door"));
			if (Door) { GPzSite[0] = FVector(Door->GetActorLocation().X, Door->GetActorLocation().Y + 300.f, Door->GetActorLocation().Z); }
			Check(New.Num() >= 30 && Dials.Num() == 3 && Door && P(TEXT("vault.chest")),
				FString::Printf(TEXT("Summon Structure (5, aimed, clicked) raises the Rune Vault: %d pieces, %d dials, its door and chest"), New.Num(), Dials.Num()));
		}
		break;
	case 2:
	{
		AWWBuildPiece* Door = P(TEXT("vault.door"));
		AWWBuildPiece* D0 = P(TEXT("vault.dial0"));
		AWWBuildPiece* D1 = P(TEXT("vault.dial1"));
		AWWBuildPiece* D2 = P(TEXT("vault.dial2"));
		const FWWMechanismData& M = Door->Mechanism();
		const bool bTies = M.Ties.Num() == 3 && M.Ties[0] == D0->Mechanism().Uid && M.Ties[1] == D1->Mechanism().Uid && M.Ties[2] == D2->Mechanism().Uid;
		Check(bTies && M.Rule.When == WWMechanisms::All && M.Rule.bStays && !Door->IsOpen() && UWWMechanismSubsystem::IsBound(Door)
			&& D0->Mechanism().Number == 3 && D1->Mechanism().Number == 1 && D2->Mechanism().Number == 4,
			FString::Printf(TEXT("the vault comes enchanted: its door is tied to the three dials (all of them, stays open), the dials want %d, %d, %d, the door is shut"),
				D0->Mechanism().Number, D1->Mechanism().Number, D2->Mechanism().Number));
		break;
	}
	case 3: case 4: case 5:   // R turns each dial to its number
	{
		AWWBuildPiece* Dial = P(FString::Printf(TEXT("vault.dial%d"), Phase - 3));
		const int32 Want = Dial ? Dial->Mechanism().Number : -1;
		if (PressR(Dial, FVector2D(0.f, -230.f), [Dial, Want]() { return Dial->Mechanism().Value == Want; }, TEXT("vault dial")))
		{
			Check(Dial->Mechanism().Value == Want, FString::Printf(TEXT("R turns dial %d to %d"), Phase - 2, Want));
		}
		break;
	}
	case 6:
	{
		AWWBuildPiece* Door = P(TEXT("vault.door"));
		if (Door->IsOpen() && SubClock > 3.0)
		{
			Check(true, TEXT("with all three dials right, the vault's stone door sinks into the ground"));
		}
		else if (SubClock > 5.0)
		{
			Fail(TEXT("the vault's door did not sink"));
		}
		break;
	}
	case 7:   // walk in
		if (SubStep == 0)
		{
			Place(Vault, FVector2D(0.f, -620.f), 90.f);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.4)
		{
			const int32 R = Walk(Vault + FVector(0.f, 120.f, 100.f), [&]() { return Local(Vault, W->GetActorLocation()).Y > -60.f; }, 7.0);
			if (R != 0)
			{
				Check(R > 0, FString::Printf(TEXT("the wizard walks in through the sunken door (%.0f cm inside the front wall)"), Local(Vault, W->GetActorLocation()).Y + 300.f));
			}
		}
		break;
	case 8:
	{
		AWWBuildPiece* Chest = P(TEXT("vault.chest"));
		if (SubStep == 0) { Number = SatchelCount(TEXT("Flint")); Mark.X = SatchelCount(TEXT("Ochre")); }
		if (PressR(Chest, FVector2D(0.f, -170.f), [&]() { return SatchelCount(TEXT("Flint")) >= Number + 3; }, TEXT("vault chest")))
		{
			Check(SatchelCount(TEXT("Flint")) == Number + 3 && SatchelCount(TEXT("Ochre")) == Mark.X + 2,
				FString::Printf(TEXT("R on the vault's chest: its reward goes into the satchel (flint %d, ochre %d)"), SatchelCount(TEXT("Flint")), SatchelCount(TEXT("Ochre"))));
		}
		break;
	}

	// ---------------------------------------------------------------- the Secret Library
	case 9:
	{
		AWWBuildPiece* Lectern = P(TEXT("lib.Lectern0"));
		AWWBuildPiece* Shelf = P(TEXT("lib.ShelfDoor0"));
		if (!Lectern || !Shelf) { Fail(TEXT("the library has no lectern or bookshelf door")); break; }
		if (SubStep == 0)
		{
			Place(Library, FVector2D(-150.f, -150.f), 90.f);
			Sub->Say(Lectern, TEXT("open sesame"));
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 2.0)
		{
			Mark.Y = Shelf->IsOpen() ? 1.f : 0.f;
			Sub->Say(Lectern, TEXT("  Lumen "));
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 2.5)
		{
			Check(Mark.Y == 0.f && Shelf->IsOpen() && Shelf->Mechanism().Ties.Num() == 1 && Shelf->Mechanism().Ties[0] == Lectern->Mechanism().Uid,
				TEXT("the library's bookshelf door is tied to its lectern: a wrong word leaves it shut, \"lumen\" swings it aside"));
		}
		break;
	}
	case 10:   // through the bookshelf doorway into the hidden room
		if (SubStep == 0)
		{
			Place(Library, FVector2D(-60.f, -150.f), 0.f);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.5)
		{
			const int32 R = Walk(Library + FVector(320.f, -150.f, 100.f), [&]() { return Local(Library, W->GetActorLocation()).X > 220.f; }, 6.0);
			if (R != 0)
			{
				Check(R > 0, FString::Printf(TEXT("the wizard walks through the bookshelf's doorway into the hidden room (%.0f cm past the partition)"), Local(Library, W->GetActorLocation()).X - 150.f));
			}
		}
		break;
	case 11:
	{
		AWWBuildPiece* Chest = P(TEXT("lib.Chest0"));
		if (SubStep == 0) { Number = SatchelCount(TEXT("Herbs")); Mark.X = SatchelCount(TEXT("Resin")); }
		if (PressR(Chest, FVector2D(-160.f, 0.f), [&]() { return SatchelCount(TEXT("Herbs")) >= Number + 3; }, TEXT("library chest")))
		{
			Check(SatchelCount(TEXT("Herbs")) == Number + 3 && SatchelCount(TEXT("Resin")) == Mark.X + 2,
				FString::Printf(TEXT("the hidden room's chest gives herbs and resin (herbs %d, resin %d)"), SatchelCount(TEXT("Herbs")), SatchelCount(TEXT("Resin"))));
		}
		break;
	}

	// ---------------------------------------------------------------- the Teleport Shrine
	case 12:
	{
		AWWBuildPiece* Low = P(TEXT("shrine.TeleportCircle0"));
		AWWBuildPiece* High = P(TEXT("shrine.TeleportCircle1"));
		AWWBuildPiece* Lever = P(TEXT("shrine.Lever0"));
		if (!Low || !High || !Lever) { Fail(TEXT("the shrine is missing a circle or its lever")); break; }
		if (SubStep == 0) { Place(Shrine, FVector2D(0.f, -700.f), 90.f); Step(1); }
		else if (SubStep == 1 && SubClock > 1.0)
		{
			Check(Sub->PartnerOf(Low) == High && Low->Mechanism().Ties.Num() == 1 && Low->Mechanism().Ties[0] == Lever->Mechanism().Uid
				&& !Sub->IsAwake(Low) && Sub->IsAwake(High),
				TEXT("the shrine's circles are paired; the lower one is tied to the lever and sleeps until it is pulled; the upper one is awake"));
		}
		break;
	}
	case 13:
	{
		AWWBuildPiece* Low = P(TEXT("shrine.TeleportCircle0"));
		AWWBuildPiece* Lever = P(TEXT("shrine.Lever0"));
		if (PressR(Lever, FVector2D(0.f, -200.f), [Lever]() { return Lever->Mechanism().Value == 1; }, TEXT("shrine lever")) && SubClock > 0.6)
		{
			Check(Sub->IsAwake(Low), TEXT("R pulls the lever and the lower circle wakes (a circle tied to a trigger follows its rule)"));
		}
		break;
	}
	case 14: case 16:   // up into the platform's circle, and back down
	{
		AWWBuildPiece* From = P(Phase == 14 ? TEXT("shrine.TeleportCircle0") : TEXT("shrine.TeleportCircle1"));
		AWWBuildPiece* To = P(Phase == 14 ? TEXT("shrine.TeleportCircle1") : TEXT("shrine.TeleportCircle0"));
		if (SubStep == 0)
		{
			const FVector F = From->GetActorLocation();
			Place(FVector(F.X, F.Y, F.Z), Phase == 14 ? FVector2D(0.f, -330.f) : FVector2D(250.f, 0.f), Phase == 14 ? 90.f : 180.f);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.6)
		{
			const int32 R = Walk(From->GetActorLocation(), [&]() { return FVector::Dist2D(W->GetActorLocation(), To->GetActorLocation()) < 150.f; }, 5.0);
			if (R != 0) { Step(2); }
		}
		else if (SubStep == 2 && SubClock > 1.0)
		{
			const FVector At = W->GetActorLocation();
			const float Off = FVector::Dist2D(At, To->GetActorLocation());
			Check(Off < 250.f && FMath::Abs(At.Z - To->GetActorLocation().Z) < 200.f,
				FString::Printf(TEXT("stepping into the %s circle, the wizard arrives in the %s one (%.0f cm from its middle, %.0f m up)"),
					Phase == 14 ? TEXT("lower") : TEXT("upper"), Phase == 14 ? TEXT("upper") : TEXT("lower"), Off, (At.Z - Shrine.Z) / 100.f));
		}
		break;
	}
	case 15:
	{
		AWWBuildPiece* Chest = P(TEXT("shrine.Chest0"));
		if (SubStep == 0) { Number = SatchelCount(TEXT("Clay")); }
		if (PressR(Chest, FVector2D(-150.f, 0.f), [&]() { return SatchelCount(TEXT("Clay")) >= Number + 3; }, TEXT("platform chest")))
		{
			Check(SatchelCount(TEXT("Clay")) == Number + 3, FString::Printf(TEXT("the platform's chest gives its clay (%d)"), SatchelCount(TEXT("Clay"))));
		}
		break;
	}

	// ---------------------------------------------------------------- the Trap Corridor, walked
	case 17:
	{
		AWWBuildPiece* GateIn = P(TEXT("trap.Portcullis0"));
		AWWBuildPiece* GateOut = P(TEXT("trap.Portcullis1"));
		AWWBuildPiece* V0 = P(TEXT("trap.GustVent0"));
		AWWBuildPiece* V1 = P(TEXT("trap.GustVent1"));
		AWWBuildPiece* S0 = P(TEXT("trap.SnareRune0"));
		AWWBuildPiece* S1 = P(TEXT("trap.SnareRune1"));
		AWWBuildPiece* Dial = P(TEXT("trap.RuneDial0"));
		if (!GateIn || !GateOut || !V0 || !V1 || !S0 || !S1 || !Dial) { Fail(TEXT("the corridor is missing a piece")); break; }
		if (SubStep == 0) { Place(Corridor, FVector2D(0.f, -900.f), 90.f); Step(1); }
		else if (SubStep == 1 && SubClock > 1.5)
		{
			Check(GateIn->IsOpen() && GateIn->Mechanism().Rule.bReversed && !GateOut->IsOpen() && Sub->IsAwake(V0) && Sub->IsAwake(V1)
				&& Sub->IsAwake(S0) && Sub->IsAwake(S1) && Dial->Mechanism().Number == 5,
				TEXT("the corridor comes armed: the first gate stands open (tied the other way round to the plate), the last is shut, both vents and both snares are awake"));
		}
		break;
	}
	case 18:   // in past the gate, onto the plate: the gate drops behind
	{
		AWWBuildPiece* GateIn = P(TEXT("trap.Portcullis0"));
		if (SubStep == 0) { Place(Corridor, FVector2D(0.f, -760.f), 90.f); GPzGusts = Sub->GetGusts(); Step(1); }
		else if (SubStep == 1 && SubClock > 0.5)
		{
			TurnToward(Corridor + FVector(0.f, 600.f, 100.f), -6.f, DeltaSeconds);
			if (!bWalkHeld) { Hold(EKeys::W); bWalkHeld = true; }
			if (!GateIn->IsOpen())
			{
				Check(Local(Corridor, W->GetActorLocation()).Y > -470.f,
					FString::Printf(TEXT("walking in, the wizard steps on the plate and the gate drops behind (wizard %.0f cm past it)"), Local(Corridor, W->GetActorLocation()).Y + 540.f));
			}
			else if (SubClock > 6.0) { Let(EKeys::W); bWalkHeld = false; Fail(TEXT("the gate did not drop behind the wizard")); }
		}
		break;
	}
	case 19:   // still walking: a vent throws the wizard back
		TurnToward(Corridor + FVector(0.f, 600.f, 100.f), -6.f, DeltaSeconds);
		if (SubStep == 0 && Sub->GetGusts() > GPzGusts)
		{
			Let(EKeys::W);
			bWalkHeld = false;
			Mark = W->GetActorLocation();
			Step(1);
		}
		else if (SubStep == 0 && SubClock > 6.0) { Let(EKeys::W); bWalkHeld = false; Fail(TEXT("no gust vent threw the wizard")); }
		else if (SubStep == 1 && SubClock > 2.0 && W->GetCharacterMovement()->IsMovingOnGround())
		{
			const float Back = Local(Corridor, Mark).Y - Local(Corridor, W->GetActorLocation()).Y;
			const float Y = Local(Corridor, W->GetActorLocation()).Y;
			Check(Back > 150.f && Back < 600.f && Y > -540.f && Y < 450.f && FMath::Abs(Local(Corridor, W->GetActorLocation()).X) < 190.f,
				FString::Printf(TEXT("a soft gust vent throws the wizard up and %.1f m back down the corridor, still inside it (in front of the shut gate)"), Back / 100.f));
		}
		break;
	case 20:   // the lever puts the vents to sleep
	{
		AWWBuildPiece* Lever = P(TEXT("trap.Lever0"));
		if (PressR(Lever, FVector2D(-160.f, -60.f), [Lever]() { return Lever->Mechanism().Value == 1; }, TEXT("corridor lever")) && SubClock > 0.6)
		{
			Check(!Sub->IsAwake(P(TEXT("trap.GustVent0"))) && !Sub->IsAwake(P(TEXT("trap.GustVent1"))), TEXT("R on the lever puts both vents to sleep"));
		}
		break;
	}
	case 21:   // over the sleeping vents, onto a snare: held fast
		if (SubStep == 0) { Place(Corridor, FVector2D(0.f, -250.f), 90.f); GPzGusts = Sub->GetGusts(); Step(1); }
		else if (SubStep == 1 && SubClock > 0.4)
		{
			TurnToward(Corridor + FVector(0.f, 600.f, 100.f), -6.f, DeltaSeconds);
			if (!bWalkHeld) { Hold(EKeys::W); bWalkHeld = true; }
			if (Sub->IsHeld()) { GPzHeldAt = W->GetActorLocation(); GPzHeldClock = Clock; Step(2); }
			else if (SubClock > 8.0) { Let(EKeys::W); bWalkHeld = false; Fail(TEXT("no snare rune caught the wizard")); }
		}
		else if (SubStep == 2 && SubClock > 2.0)
		{
			// Still holding W: the wizard has not moved.
			Mark.Z = FVector::Dist(W->GetActorLocation(), GPzHeldAt);
			Mark.Y = Sub->IsHeld() ? 1.f : 0.f;
			Step(3);
		}
		else if (SubStep == 3 && !Sub->IsHeld())
		{
			const double Held = Clock - GPzHeldClock;
			Check(Sub->GetGusts() == GPzGusts && Mark.Y == 1.f && Mark.Z < 15.f && Held > 2.5 && Held < 4.0,
				FString::Printf(TEXT("the sleeping vents let the wizard pass; a snare rune holds them %.1f s (moved %.0f cm with W held), then lets go"), Held, Mark.Z));
		}
		else if (SubStep == 3 && SubClock > 6.0) { Let(EKeys::W); bWalkHeld = false; Fail(TEXT("the snare did not let go")); }
		break;
	case 22:   // on to the shut gate, which bars the way
		TurnToward(Corridor + FVector(0.f, 600.f, 100.f), -6.f, DeltaSeconds);
		if (SubClock > 3.5)
		{
			Let(EKeys::W);
			bWalkHeld = false;
			const float Y = Local(Corridor, W->GetActorLocation()).Y;
			Check(Y > 250.f && Y < 400.f, FString::Printf(TEXT("released, the wizard walks on until the shut gate bars the way (stopped %.0f cm short of it)"), 420.f - Y));
		}
		break;
	case 23:
	{
		AWWBuildPiece* Dial = P(TEXT("trap.RuneDial0"));
		AWWBuildPiece* GateOut = P(TEXT("trap.Portcullis1"));
		if (PressR(Dial, FVector2D(-200.f, 0.f), [Dial]() { return Dial->Mechanism().Value == Dial->Mechanism().Number; }, TEXT("corridor dial")) && SubClock > 1.5)
		{
			Check(GateOut->IsOpen(), FString::Printf(TEXT("R turns the dial to %d and the last gate rises"), Dial->Mechanism().Value));
		}
		break;
	}
	case 24:
	{
		AWWBuildPiece* Chest = P(TEXT("trap.Chest0"));
		if (SubStep == 0) { Number = SatchelCount(TEXT("Fieldstone")); Mark.X = SatchelCount(TEXT("Kindling")); }
		if (PressR(Chest, FVector2D(0.f, -170.f), [&]() { return SatchelCount(TEXT("Fieldstone")) >= Number + 3; }, TEXT("corridor chest")))
		{
			Check(SatchelCount(TEXT("Fieldstone")) == Number + 3 && SatchelCount(TEXT("Kindling")) == Mark.X + 2,
				FString::Printf(TEXT("the chest at the corridor's end gives its reward (fieldstone %d, kindling %d)"), SatchelCount(TEXT("Fieldstone")), SatchelCount(TEXT("Kindling"))));
		}
		break;
	}
	case 25:
		Check(P(TEXT("trap.Portcullis0"))->IsOpen(), TEXT("the first gate has risen again by itself, six seconds after the plate was let go"));
		break;
	case 26:   // the puzzle map: Tab with Enchant in hand shows the vault's door and dials, threads between them
	{
		AWWBuildPiece* Door = P(TEXT("vault.door"));
		AWWBuildPiece* D2 = P(TEXT("vault.dial2"));
		UWWPuzzleMapScreen* Screen = W->GetPuzzleMapScreen();
		if (SubStep == 0)
		{
			Place(Vault, FVector2D(0.f, -900.f), 90.f);
			Tap(EKeys::Seven);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.6)
		{
			if (!Cast<UWWSpell_Enchant>(Selected())) { Fail(TEXT("7 did not take up Enchant")); break; }
			Tap(EKeys::Tab);
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 0.8)
		{
			if (!W->IsPuzzleMapOpen() || !Screen || !Screen->IsInViewport()) { Fail(TEXT("Tab with Enchant in hand did not open the puzzle map")); break; }
			// Frame the vault's front: between the door and its dials, close in.
			UWWPuzzleMap* Map = Screen->GetMap();
			const FVector Dials = (P(TEXT("vault.dial0"))->GetActorLocation() + D2->GetActorLocation()) * 0.5f;
			Map->Show((Door->GetActorLocation() + Dials) * 0.5f);
			Map->ZoomBy(7.f);
			Step(3);
		}
		else if (SubStep == 3 && SubClock > 1.2)
		{
			UWWPuzzleMap* Map = Screen->GetMap();
			int32 ToDoor = 0;
			for (const FWWMapThread& T : Map->GetThreads())
			{
				ToDoor += Map->GetNodes().IsValidIndex(T.To) && Map->GetNodes()[T.To].Piece.Get() == Door ? 1 : 0;
			}
			FVector2D A, B, C, D;
			const bool bCards = Map->CardShare(Door, A) && Map->CardShare(P(TEXT("vault.dial0")), B) && Map->CardShare(P(TEXT("vault.dial1")), C) && Map->CardShare(D2, D);
			Check(ToDoor == 3 && bCards && Map->GetNodes().Num() >= 10,
				FString::Printf(TEXT("Tab with Enchant in hand opens the puzzle map: %d pieces round the wizard; the vault's door and its three dials as cards, %d threads into the door"),
					Map->GetNodes().Num(), ToDoor));
		}
		break;
	}
	case 27:   // right-click the third dial's thread to cut it; drag from the dial to the door to tie it again
	{
		AWWBuildPiece* Door = P(TEXT("vault.door"));
		AWWBuildPiece* D2 = P(TEXT("vault.dial2"));
		UWWPuzzleMapScreen* Screen = W->GetPuzzleMapScreen();
		UWWPuzzleMap* Map = Screen ? Screen->GetMap() : nullptr;
		if (!Map) { Fail(TEXT("the puzzle map closed")); break; }
		if (SubStep == 0)
		{
			FVector2D Mid;
			if (!Map->ThreadShare(D2, Door, Mid)) { Fail(TEXT("no thread from the third dial to the door on the map")); break; }
			PzMouse(Map, Mid, EKeys::RightMouseButton);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.6)
		{
			const bool bCut = Door->Mechanism().Ties.Num() == 2 && !Door->Mechanism().Ties.Contains(D2->Mechanism().Uid);
			if (!bCut) { Fail(FString::Printf(TEXT("right-click on the thread did not cut it (door has %d threads; said '%s')"), Door->Mechanism().Ties.Num(), *Screen->GetSaid())); break; }
			Mark.X = 1.f;
			Number = 0.0;
			Note(FString::Printf(TEXT("map says: %s"), *Screen->GetSaid()));
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 0.6)
		{
			FVector2D From, To;
			if (!Map->CardShare(D2, From) || !Map->CardShare(Door, To)) { Fail(TEXT("the dial or the door has no card on the map")); break; }
			UiDrag(Map, { From, FMath::Lerp(From, To, 0.3), FMath::Lerp(From, To, 0.7), To });
			Step(3);
		}
		else if (SubStep == 3 && SubClock > 0.6)
		{
			const TArray<int32>& Ties = Door->Mechanism().Ties;
			Check(Ties.Num() == 3 && Ties.Last() == D2->Mechanism().Uid && Screen->GetSaid().StartsWith(TEXT("Tied")),
				FString::Printf(TEXT("on the map, a right-click cuts the third dial's thread and a drag from the dial to the door ties it again (\"%s\")"), *Screen->GetSaid()));
		}
		break;
	}
	case 28:   // click the door's card: its enchantment opens; Done brings the map back as it was
	{
		AWWBuildPiece* Door = P(TEXT("vault.door"));
		UWWPuzzleMapScreen* Screen = W->GetPuzzleMapScreen();
		UWWPuzzleMap* Map = Screen ? Screen->GetMap() : nullptr;
		if (SubStep == 0)
		{
			FVector2D At;
			if (!Map || !Map->CardShare(Door, At)) { Fail(TEXT("the door has no card on the map")); break; }
			Number = Map->GetSpan();
			UiClick(Map, At);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.8)
		{
			UWWEnchantWidget* Enchant = W->GetEnchantScreen();
			if (W->GetEnchantTarget() != Door || !Enchant || !Enchant->IsInViewport()) { Fail(TEXT("clicking the door's card did not open its enchantment")); break; }
			Mark.Y = 1.f;
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 1.0)
		{
			UiClick(W->GetEnchantScreen()->GetDoneButton());
			Step(3);
		}
		else if (SubStep == 3 && SubClock > 0.8)
		{
			Check(W->IsPuzzleMapOpen() && Screen->IsInViewport() && FMath::IsNearlyEqual(Map->GetSpan(), static_cast<float>(Number), 0.01f) && !W->GetEnchantTarget(),
				TEXT("clicking the door's card opens its enchantment; Done there brings the map back, still framed as it was"));
		}
		break;
	}
	case 29:   // Esc closes the map; "Puzzle map" on an enchantment opens it round that piece
	{
		AWWBuildPiece* Lever = P(TEXT("shrine.Lever0"));
		UWWPuzzleMapScreen* Screen = W->GetPuzzleMapScreen();
		if (SubStep == 0)
		{
			UiKey(EKeys::Escape);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.6)
		{
			if (W->IsScreenOpen() || Screen->IsInViewport()) { Fail(TEXT("Esc did not close the puzzle map")); break; }
			W->OpenEnchantScreen(Lever);
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 0.8)
		{
			if (!W->GetEnchantScreen() || !W->GetEnchantScreen()->IsInViewport()) { Fail(TEXT("the lever's enchantment did not open")); break; }
			UiClick(W->GetEnchantScreen()->GetMapButton());
			Step(3);
		}
		else if (SubStep == 3 && SubClock > 1.2)
		{
			FVector2D At;
			const bool bOnLever = Screen->GetMap()->CardShare(Lever, At) && FVector2D::Distance(At, FVector2D(0.5, 0.5)) < 0.2;
			if (!W->IsPuzzleMapOpen() || !bOnLever) { Fail(TEXT("\"Puzzle map\" on the lever's enchantment did not show the map round the lever")); break; }
			UiKey(EKeys::Escape);
			Step(4);
		}
		else if (SubStep == 4 && SubClock > 0.6)
		{
			Check(!W->IsScreenOpen(), TEXT("Esc closes the map; \"Puzzle map\" on the shrine lever's enchantment opens it centred on the lever"));
		}
		break;
	}
	case 30:   // a look over the yard
		if (SubStep == 0)
		{
			const FVector2D Mid = (FVector2D(Vault) + FVector2D(Corridor)) * 0.5f;
			Place(FVector(Mid, Vault.Z), FVector2D(0.f, -4200.f), 90.f);
			Step(1);
		}
		else if (SubStep == 1)
		{
			AimAt(FVector((FVector2D(Vault) + FVector2D(Corridor)) * 0.5f, Vault.Z), DeltaSeconds);
			if (SubClock > 3.0) { Check(true, TEXT("a look over the four puzzle structures")); }
		}
		break;
	case 31:
		Tap(EKeys::Escape);
		NextPhase();
		break;
	case 32:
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
