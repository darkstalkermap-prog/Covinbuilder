// Arcane Realms: The Worldweaver
// The underground playtests (phase 4):
//   -WWPlaytestSet=underground      On a levelled yard, Shape the Land (1) is turned to its fifth mode, Delve (Tab four
//                                   times), aimed and clicked: a middling room is delved, its stair leading away from
//                                   the wizard, the ground's cells over the opening cut out (a ray falls through onto the
//                                   steps, beside it the land is solid), its torches lit. The wizard walks down the stair
//                                   into the chamber and stays there (nothing lifts them back to the surface), looks round,
//                                   conjures a bookshelf on its floor (3), and walks back up. A room overlapping the first
//                                   is refused, as is one by the water (it would flood). A small room (wheel down) is
//                                   delved beside the first and filled in again (right button). Back to Raise (Tab
//                                   twice): the land over the room refuses to move, beside it the ground rises. Save
//                                   and quit.
//   -WWPlaytestSet=undergroundload  After a restart: the room, its opening and its torches are back, the bookshelf still
//                                   stands in it, and the wizard walks down the stair again.
#include "Game/WWPlaytest.h"

#include "ArcaneRealms.h"
#include "Building/WWBuildCatalog.h"
#include "Building/WWBuildPiece.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Core/WWDelve.h"
#include "EngineUtils.h"
#include "Game/WWGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Magic/WWSpellbookComponent.h"
#include "Magic/WWSpells.h"
#include "Misc/CommandLine.h"
#include "Player/WWWizardCharacter.h"
#include "World/WWEnvironment.h"
#include "World/WWTerrain.h"
#include "World/WWUnderground.h"

namespace
{
	FVector GUgSite = FVector::ZeroVector;
	TSet<TWeakObjectPtr<AActor>> GUgBefore;
	int32 GUgHoles = 0;
	FString GUgSaid;

	WWDelve::FRoom UgRoom(const FWWChamber& C)
	{
		WWDelve::FRoom R;
		R.X = static_cast<float>(C.At.X);
		R.Y = static_cast<float>(C.At.Y);
		R.Yaw = C.Yaw;
		R.Top = C.Top;
		R.Floor = C.Floor;
		R.Size = C.Size;
		return R;
	}
	/** A point in a room's own frame (Lx down the stair, Ly to its left) at height Z. */
	FVector UgAt(const FWWChamber& C, float Lx, float Ly, float Z)
	{
		float Wx, Wy;
		WWDelve::ToWorld(UgRoom(C), Lx, Ly, Wx, Wy);
		return FVector(Wx, Wy, Z);
	}
	/** A point's place along a room's stair (Lx). */
	float UgAlong(const FWWChamber& C, const FVector& P)
	{
		float Lx, Ly;
		WWDelve::ToLocal(UgRoom(C), static_cast<float>(P.X), static_cast<float>(P.Y), Lx, Ly);
		return Lx;
	}
	/** What a ray straight down at (X, Y) meets first. */
	AActor* UgDown(UWorld* World, const AActor* Ignore, float X, float Y, float From, float& OutZ)
	{
		FHitResult Hit;
		FCollisionQueryParams Query(FName(TEXT("PlaytestUgDown")), false, Ignore);
		OutZ = 0.f;
		if (World && World->LineTraceSingleByChannel(Hit, FVector(X, Y, From), FVector(X, Y, From - 5000.f), ECC_Visibility, Query))
		{
			OutZ = static_cast<float>(Hit.ImpactPoint.Z);
			return Hit.GetActor();
		}
		return nullptr;
	}
	int32 UgLit(const AWWChamberActor* Room)
	{
		int32 Lit = 0;
		if (Room)
		{
			for (const UPointLightComponent* L : Room->GetTorches()) { Lit += L && L->IsVisible() && L->Intensity > 0.f ? 1 : 0; }
		}
		return Lit;
	}
}

void AWWPlaytest::TickUnderground(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	APlayerController* PC = Controller();
	AWWGameMode* Mode = AWWGameMode::Get(this);
	AWWUnderground* Under = Mode ? Mode->GetUnderground() : nullptr;
	AWWTerrain* Land = Mode ? Mode->GetTerrain() : nullptr;
	if (!W || !PC || !Mode || !Under || !Land)
	{
		return;
	}
	SubClock += DeltaSeconds;
	auto Fail = [this](const FString& Why) { Finish(false, Why); PhaseClock = 0.0; };
	auto Step = [this](int32 Next) { SubStep = Next; SubClock = 0.0; };
	auto Selected = [W]() { return W->GetSpellbook() ? W->GetSpellbook()->GetSelectedSpell() : nullptr; };
	auto Said = [Mode]() { FString Text; Mode->GetActiveMessage(Text); return Text; };
	const float Half = W->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector& Site = GUgSite;
	// Stand at a spot, on whatever is underfoot there (looked for from a little above Top), facing a way.
	auto Place = [&](const FVector& At, float Top, float FacingYaw)
	{
		FHitResult Hit;
		FCollisionQueryParams Query(FName(TEXT("PlaytestUgPlace")), false, W);
		const FVector Floor = GetWorld()->LineTraceSingleByChannel(Hit, FVector(At.X, At.Y, Top), FVector(At.X, At.Y, Top - 3000.f), ECC_Pawn, Query)
			? Hit.ImpactPoint : FVector(At.X, At.Y, Top - 250.f);
		W->SetActorLocation(Floor + FVector(0.f, 0.f, Half + 6.f), false, nullptr, ETeleportType::TeleportPhysics);
		W->GetCharacterMovement()->StopMovementImmediately();
		W->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		PC->SetControlRotation(FRotator(-8.f, FacingYaw, 0.f));
	};
	const FWWChamber* First = Under->GetChambers().Num() > 0 ? &Under->GetChambers()[0] : nullptr;

	switch (Phase)
	{
	case 0:
	{
		double Settle = 6.0;
		FParse::Value(FCommandLine::Get(), TEXT("WWPlaytestSettle="), Settle);
		if (PhaseClock < Settle)
		{
			return;
		}
		float Spread = 0.f;
		// High ground: a room needs about 6 m of land over the water table (the low meadow by the start has less).
		if (!MakeYard(2800.f, GUgSite, Spread, 700.f))
		{
			Fail(TEXT("no dry, open yard to delve in"));
			return;
		}
		float Hour = 11.f;
		FString HourText;
		if (FParse::Value(FCommandLine::Get(), TEXT("WWPlaytestHour="), HourText)) { Hour = FCString::Atof(*HourText); }
		if (Mode->GetEnvironment())
		{
			Mode->GetEnvironment()->SetTimeOfDay(Hour);
			Mode->GetEnvironment()->TimeScale = 0.f;
		}
		Note(FString::Printf(TEXT("yard at (%.0f, %.0f), levelled at %.0f cm (it varied %.0f cm); water at %.0f; hour %.1f"),
			GUgSite.X, GUgSite.Y, GUgSite.Z, Spread, Land->GetWaterLevel(), Hour));
		NextPhase();
		break;
	}
	case 1:   // Shape the Land, Delve mode, aimed and clicked
	{
		const FVector Mouth = Site + FVector(-900.f, 0.f, 0.f);
		if (SubStep == 0)
		{
			Place(Site + FVector(-1500.f, 0.f, 0.f), Site.Z + 300.f, 0.f);
			Tap(EKeys::One);
			Step(1);
		}
		else if (SubStep >= 1 && SubStep <= 4 && SubClock > 0.35)
		{
			Tap(EKeys::Tab);
			Step(SubStep + 1);
		}
		else if (SubStep == 5 && SubClock > 0.5)
		{
			const UWWSpell_Terraform* Shape = Cast<UWWSpell_Terraform>(Selected());
			if (!Shape || !Shape->IsDelving())
			{
				Fail(FString::Printf(TEXT("1 then Tab four times did not reach the Delve mode (%s)"), Shape ? *Shape->GetStatusText() : TEXT("no Shape the Land")));
				break;
			}
			Note(FString::Printf(TEXT("status: %s"), *Shape->GetStatusText()));
			Step(6);
		}
		else if (SubStep == 6)
		{
			const float Miss = AimAt(Mouth, DeltaSeconds);
			if (Miss < 40.f && SubClock > 1.2)
			{
				Tap(EKeys::LeftMouseButton);
				Step(7);
			}
			else if (SubClock > 8.0) { Fail(FString::Printf(TEXT("could not aim at the room's entrance (%.0f cm off)"), Miss)); }
		}
		else if (SubStep == 7 && SubClock > 1.0)
		{
			const AWWChamberActor* Built = Under->GetBuilt(0);
			GUgHoles = Land->GetHoleCount();
			const int32 Steps = First ? WWDelve::Steps(UgRoom(*First)) : 0;
			const FString Text = Said();
			Check(Under->GetChambers().Num() == 1 && First && First->Size == 1 && FMath::IsNearlyEqual(First->Yaw, 0.f) && Steps >= 20 && GUgHoles > 0
				&& Built && UgLit(Built) == 5 && Text.Contains(TEXT("Delved")),
				FString::Printf(TEXT("Delve (1, Tab x4, aimed, clicked) digs a middling room, its stair leading away from the wizard: %d steps, %.1f m down, %d ground cells cut, %d torches lit (\"%s\")"),
					Steps, First ? (First->Top - First->Floor) / 100.f : 0.f, GUgHoles, UgLit(Built), *Text));
		}
		break;
	}
	case 2:   // the opening is a hole in the land; beside it the land is solid
	{
		if (!First) { Fail(TEXT("the room is gone")); break; }
		const FVector In = UgAt(*First, 0.5f * WWDelve::OpenLength(UgRoom(*First)), 0.f, 0.f);
		const FVector Beside = UgAt(*First, 0.5f * WWDelve::OpenLength(UgRoom(*First)), 700.f, 0.f);
		float InZ = 0.f, BesideZ = 0.f;
		const AActor* InHit = UgDown(GetWorld(), W, In.X, In.Y, First->Top + 400.f, InZ);
		const AActor* BesideHit = UgDown(GetWorld(), W, Beside.X, Beside.Y, First->Top + 400.f, BesideZ);
		Check(Cast<AWWChamberActor>(InHit) && InZ < First->Top - 100.f && Cast<AWWTerrain>(BesideHit) && FMath::Abs(BesideZ - First->Top) < 30.f
			&& Land->IsHoleAt(In.X, In.Y) && !Land->IsHoleAt(Beside.X, Beside.Y),
			FString::Printf(TEXT("a ray down the opening falls through the land onto a step %.0f cm down; 7 m aside it meets solid ground (%s, %.0f cm off the entrance's height)"),
				First->Top - InZ, BesideHit ? *BesideHit->GetClass()->GetName() : TEXT("nothing"), BesideZ - First->Top));
		break;
	}
	case 3:   // down the stair into the chamber
	{
		if (!First) { Fail(TEXT("the room is gone")); break; }
		const WWDelve::FRoom R = UgRoom(*First);
		const float Run = WWDelve::Run(R), Side = WWDelve::Side(First->Size);
		if (SubStep == 0)
		{
			Place(UgAt(*First, -200.f, 0.f, 0.f), First->Top + 300.f, First->Yaw);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.6)
		{
			TurnToward(UgAt(*First, Run + 0.5f * Side, 0.f, First->Floor + 120.f), -6.f, DeltaSeconds);
			if (!bWalkHeld) { Hold(EKeys::W); bWalkHeld = true; }
			const FVector L = W->GetActorLocation();
			if (UgAlong(*First, L) > Run + 200.f)
			{
				Let(EKeys::W);
				bWalkHeld = false;
				Number = static_cast<float>(SubClock);
				Step(2);
			}
			else if (SubClock > 25.0) { Let(EKeys::W); bWalkHeld = false; Fail(FString::Printf(TEXT("the wizard did not get down the stair (stuck %.0f cm along it, %.0f cm up)"), UgAlong(*First, L), L.Z - First->Floor)); }
		}
		else if (SubStep == 2 && SubClock > 3.0)
		{
			// Three seconds standing in the chamber: nothing has lifted the wizard back to the surface.
			const FVector L = W->GetActorLocation();
			const float Up = static_cast<float>(L.Z) - First->Floor;
			Check(Under->FindAt(L) == 0 && Up > Half - 10.f && Up < Half + 40.f,
				FString::Printf(TEXT("the wizard walks down the %d steps into the chamber (%.1f s) and stays there, %.1f m under the ground (feet %.0f cm off its floor)"),
					WWDelve::Steps(R), Number, (First->Top - L.Z + Half) / 100.f, Up - Half));
		}
		break;
	}
	case 4:   // a look round the chamber by torchlight
	{
		if (!First) { Fail(TEXT("the room is gone")); break; }
		const float Run = WWDelve::Run(UgRoom(*First)), Side = WWDelve::Side(First->Size);
		const float Fl = First->Floor;
		if (SubStep == 0)
		{
			AimAt(UgAt(*First, Run + Side, 0.f, Fl + 150.f), DeltaSeconds);
			if (SubClock > 2.5) { Step(1); }
		}
		else if (SubStep == 1)
		{
			AimAt(UgAt(*First, Run + 0.5f * Side, 0.5f * Side, Fl + 120.f), DeltaSeconds);
			if (SubClock > 2.5) { Step(2); }
		}
		else if (SubStep == 2)
		{
			AimAt(UgAt(*First, Run + 0.5f * Side, -0.5f * Side, Fl + 120.f), DeltaSeconds);
			if (SubClock > 2.5) { Step(3); }
		}
		else if (SubStep == 3)
		{
			AimAt(UgAt(*First, Run - 300.f, 0.f, Fl + 250.f), DeltaSeconds);
			if (SubClock > 2.5)
			{
				const AWWChamberActor* Built = Under->GetBuilt(0);
				const UPointLightComponent* Far = Built && Built->GetTorches().Num() > 0 ? Built->GetTorches()[0].Get() : nullptr;
				Check(Built && UgLit(Built) == 5 && Far && Far->CastShadows,
					TEXT("a look round the chamber by its torchlight: the far wall, both sides, back up the stair to the daylight"));
			}
		}
		break;
	}
	case 5:   // Conjure a bookshelf on the chamber's floor
	{
		if (!First) { Fail(TEXT("the room is gone")); break; }
		const float Run = WWDelve::Run(UgRoom(*First)), Side = WWDelve::Side(First->Size);
		const FVector Spot = UgAt(*First, Run + 0.5f * Side + 150.f, 150.f, First->Floor);
		if (SubStep == 0)
		{
			Place(UgAt(*First, Run + 0.5f * Side - 150.f, 0.f, 0.f), First->Floor + 200.f, First->Yaw);
			Tap(EKeys::Three);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.8)
		{
			UWWSpell_Conjure* Conjure = Cast<UWWSpell_Conjure>(Selected());
			const int32 Index = FWWBuildCatalog::Pieces().IndexOfByPredicate([](const FWWPieceDef& D) { return D.Id == FName(TEXT("Bookshelf")); });
			if (!Conjure || Index < 0) { Fail(TEXT("3 did not take up Conjure, or there is no bookshelf")); break; }
			Conjure->SetPieceIndex(Index);
			Step(2);
		}
		else if (SubStep == 2)
		{
			const float Miss = AimAt(Spot, DeltaSeconds);
			if (Miss < 25.f && SubClock > 1.0)
			{
				GUgBefore.Reset();
				for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It) { GUgBefore.Add(*It); }
				Tap(EKeys::LeftMouseButton);
				Step(3);
			}
			else if (SubClock > 10.0) { Fail(FString::Printf(TEXT("could not aim at the bookshelf's spot (%.0f cm off)"), Miss)); }
		}
		else if (SubStep == 3 && SubClock > 1.0)
		{
			AWWBuildPiece* Shelf = nullptr;
			for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
			{
				if (!GUgBefore.Contains(*It) && !It->IsGhost() && It->GetDefId() == FName(TEXT("Bookshelf"))) { Shelf = *It; }
			}
			const float Off = Shelf ? FVector::Dist2D(Shelf->GetActorLocation(), Spot) : -1.f;
			const float Up = Shelf ? static_cast<float>(Shelf->GetActorLocation().Z) - First->Floor : -1.f;
			Check(Shelf && Off < 80.f && FMath::Abs(Up) < 30.f && Under->FindAt(Shelf->GetActorLocation() + FVector(0.f, 0.f, 50.f)) == 0,
				FString::Printf(TEXT("Conjure (3) sets a bookshelf on the chamber's floor where the wizard looks (%.0f cm from the aim, %.0f cm off the floor)"), Off, Up));
		}
		break;
	}
	case 6:   // back up the stair to the daylight
	{
		if (!First) { Fail(TEXT("the room is gone")); break; }
		const float Run = WWDelve::Run(UgRoom(*First)), Side = WWDelve::Side(First->Size);
		if (SubStep == 0)
		{
			Tap(EKeys::One);
			Place(UgAt(*First, Run + 0.5f * Side, -100.f, 0.f), First->Floor + 200.f, First->Yaw + 180.f);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.6)
		{
			const float Along = UgAlong(*First, W->GetActorLocation());
			// Into the stairwell first, then up it to the paving.
			const FVector Toward = Along > Run + 60.f ? UgAt(*First, Run - 100.f, 0.f, First->Floor + 120.f) : UgAt(*First, -250.f, 0.f, First->Top + 120.f);
			TurnToward(Toward, 6.f, DeltaSeconds);
			if (!bWalkHeld) { Hold(EKeys::W); bWalkHeld = true; }
			if (Along < -80.f)
			{
				Let(EKeys::W);
				bWalkHeld = false;
				Number = static_cast<float>(SubClock);
				Step(2);
			}
			else if (SubClock > 25.0) { Let(EKeys::W); bWalkHeld = false; Fail(FString::Printf(TEXT("the wizard did not get back up the stair (stuck %.0f cm along it)"), Along)); }
		}
		else if (SubStep == 2 && SubClock > 1.0)
		{
			const float Up = static_cast<float>(W->GetActorLocation().Z) - Half - First->Top;
			Check(FMath::Abs(Up) < 40.f, FString::Printf(TEXT("the wizard walks back up the stair onto the paving round the opening (%.1f s, feet %.0f cm off the ground's height)"), Number, Up));
		}
		break;
	}
	case 7:   // refused: a room overlapping the first, and one by the water
	{
		if (!First) { Fail(TEXT("the room is gone")); break; }
		const FVector Mouth = Site + FVector(-700.f, 500.f, 0.f);
		if (SubStep == 0)
		{
			Place(Site + FVector(-1400.f, 500.f, 0.f), Site.Z + 300.f, 0.f);
			Step(1);
		}
		else if (SubStep == 1)
		{
			const float Miss = AimAt(Mouth, DeltaSeconds);
			if (Miss < 40.f && SubClock > 1.2)
			{
				Tap(EKeys::LeftMouseButton);
				Step(2);
			}
			else if (SubClock > 8.0) { Fail(FString::Printf(TEXT("could not aim beside the room (%.0f cm off)"), Miss)); }
		}
		else if (SubStep == 2 && SubClock > 0.8)
		{
			const FString Text = Said();
			// By the water: the lowest dry spot found on a coarse search of the land.
			FVector Shore = FVector::ZeroVector;
			float Best = 1e9f;
			const float Lim = Land->GetHalfExtent() - 3000.f, Water = Land->GetWaterLevel();
			for (float X = -Lim; X <= Lim; X += 800.f)
			{
				for (float Y = -Lim; Y <= Lim; Y += 800.f)
				{
					const float H = Land->GetHeightAt(X, Y);
					if (H > Water + 60.f && H < Best) { Best = H; Shore = FVector(X, Y, H); }
				}
			}
			FWWChamber Wet;
			const EWWDelveResult WetResult = Under->Plan(Shore, 0.f, 1, Wet);
			Check(Under->GetChambers().Num() == 1 && Text.Contains(TEXT("Too close")) && WetResult == EWWDelveResult::Flooded,
				FString::Printf(TEXT("refused: a room overlapping the first (\"%s\"), and one on low ground %.0f cm above the water (\"%s\")"),
					*Text, Best - Water, *AWWUnderground::Explain(WetResult)));
		}
		break;
	}
	case 8:   // a small room beside the first (wheel down), then filled in again (right button)
	{
		if (!First) { Fail(TEXT("the room is gone")); break; }
		// Far enough that levelling round its opening leaves the land over the first room alone.
		const FVector Mouth = Site + FVector(1650.f, -1350.f, 0.f);
		if (SubStep == 0)
		{
			Place(Site + FVector(1650.f, -1800.f, 0.f), Site.Z + 300.f, 90.f);
			Tap(EKeys::MouseScrollDown);
			Step(1);
		}
		else if (SubStep == 1)
		{
			const float Miss = AimAt(Mouth, DeltaSeconds);
			if (Miss < 40.f && SubClock > 1.2)
			{
				const UWWSpell_Terraform* Shape = Cast<UWWSpell_Terraform>(Selected());
				if (!Shape || Shape->GetRoomSize() != 0) { Fail(TEXT("the wheel did not make the room small")); break; }
				Tap(EKeys::LeftMouseButton);
				Step(2);
			}
			else if (SubClock > 8.0) { Fail(FString::Printf(TEXT("could not aim at the small room's entrance (%.0f cm off)"), Miss)); }
		}
		else if (SubStep == 2 && SubClock > 1.0)
		{
			const TArray<FWWChamber>& All = Under->GetChambers();
			if (All.Num() != 2 || All[1].Size != 0 || !FMath::IsNearlyEqual(All[1].Yaw, 90.f))
			{
				Fail(FString::Printf(TEXT("the small room was not delved (%d rooms; \"%s\")"), All.Num(), *Said()));
				break;
			}
			Number = static_cast<float>(Land->GetHoleCount());
			Note(FString::Printf(TEXT("small room: \"%s\" (%d ground cells cut in all)"), *Said(), Land->GetHoleCount()));
			Step(3);
		}
		else if (SubStep == 3)
		{
			// Aim at the paving behind its entrance and fill it in.
			const FWWChamber& Small = Under->GetChambers()[1];
			const float Miss = AimAt(UgAt(Small, -60.f, 0.f, Small.Top + 3.f), DeltaSeconds);
			if (Miss < 40.f && SubClock > 1.2)
			{
				Tap(EKeys::RightMouseButton);
				Step(4);
			}
			else if (SubClock > 8.0) { Fail(FString::Printf(TEXT("could not aim at the small room's entrance (%.0f cm off)"), Miss)); }
		}
		else if (SubStep == 4 && SubClock > 1.0)
		{
			const FString Text = Said();
			Check(Under->GetChambers().Num() == 1 && Land->GetHoleCount() == GUgHoles && Text.Contains(TEXT("filled in")),
				FString::Printf(TEXT("a small room (wheel down) is delved beside the first, then filled in again with the right button: %.0f ground cells cut, back to %d (\"%s\")"),
					Number, Land->GetHoleCount(), *Text));
		}
		break;
	}
	case 9:   // the land over a room is held: Raise refuses there, and works beside it
	{
		if (!First) { Fail(TEXT("the room is gone")); break; }
		const float Run = WWDelve::Run(UgRoom(*First)), Side = WWDelve::Side(First->Size);
		const FVector Over = UgAt(*First, Run + 0.5f * Side, 0.f, First->Top);
		// Beside the room: further from its footprint than the brush reaches, close enough to aim at well.
		const FVector Away = Site + FVector(1500.f, -1700.f, 0.f);
		const UWWSpell_Terraform* Shape = Cast<UWWSpell_Terraform>(Selected());
		if (SubStep == 0)
		{
			Place(Site + FVector(1500.f, -900.f, 0.f), Site.Z + 300.f, 140.f);
			Tap(EKeys::Tab);   // Sculpt
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.4)
		{
			Tap(EKeys::Tab);   // Raise
			Step(2);
		}
		else if (SubStep == 2)
		{
			const float Miss = AimAt(Over, DeltaSeconds);
			if (Miss < 60.f && SubClock > 1.2)
			{
				if (!Shape || Shape->IsDelving() || Shape->IsSculpting()) { Fail(TEXT("Tab twice did not come back round to Raise")); break; }
				Mark = FVector(Land->GetHeightAt(Over.X, Over.Y), Land->GetHeightAt(Away.X, Away.Y), 0.f);
				Hold(EKeys::LeftMouseButton);
				Step(3);
			}
			else if (SubClock > 8.0) { Fail(FString::Printf(TEXT("could not aim at the ground over the room (%.0f cm off)"), Miss)); }
		}
		else if (SubStep == 3)
		{
			AimAt(Over, DeltaSeconds);
			if (SubClock > 1.2)
			{
				Let(EKeys::LeftMouseButton);
				Number = Land->GetHeightAt(Over.X, Over.Y) - static_cast<float>(Mark.X);
				GUgSaid = Said();
				Step(4);
			}
		}
		else if (SubStep == 4)
		{
			const float Miss = AimAt(Away, DeltaSeconds);
			if (Miss < 100.f && SubClock > 1.5)
			{
				Hold(EKeys::LeftMouseButton);
				Step(5);
			}
			else if (SubClock > 9.0) { Fail(FString::Printf(TEXT("could not aim at the ground away from the room (%.0f cm off)"), Miss)); }
		}
		else if (SubStep == 5)
		{
			AimAt(Away, DeltaSeconds);
			if (SubClock > 1.0)
			{
				Let(EKeys::LeftMouseButton);
				const float Rose = Land->GetHeightAt(Away.X, Away.Y) - static_cast<float>(Mark.Y);
				Check(FMath::Abs(Number) < 1.f && GUgSaid.Contains(TEXT("held by its stone")) && Rose > 20.f,
					FString::Printf(TEXT("Raise refuses over the room (the ground moved %.1f cm: \"%s\") and works beside it (%.0f cm up)"), Number, *GUgSaid, Rose));
			}
		}
		break;
	}
	case 10:
		Tap(EKeys::Escape);
		NextPhase();
		break;
	case 11:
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

void AWWPlaytest::TickUndergroundLoad(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	APlayerController* PC = Controller();
	AWWGameMode* Mode = AWWGameMode::Get(this);
	AWWUnderground* Under = Mode ? Mode->GetUnderground() : nullptr;
	AWWTerrain* Land = Mode ? Mode->GetTerrain() : nullptr;
	if (!W || !PC || !Mode || !Under || !Land)
	{
		return;
	}
	SubClock += DeltaSeconds;
	auto Fail = [this](const FString& Why) { Finish(false, Why); PhaseClock = 0.0; };
	auto Step = [this](int32 Next) { SubStep = Next; SubClock = 0.0; };
	const float Half = W->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FWWChamber* First = Under->GetChambers().Num() > 0 ? &Under->GetChambers()[0] : nullptr;

	switch (Phase)
	{
	case 0:
		if (PhaseClock > 6.0)
		{
			NextPhase();
		}
		break;
	case 1:   // the room came back with its opening, torches and bookshelf
	{
		if (!First) { Fail(TEXT("no delved room came back from the save")); break; }
		const AWWChamberActor* Built = Under->GetBuilt(0);
		const FVector In = UgAt(*First, 0.5f * WWDelve::OpenLength(UgRoom(*First)), 0.f, 0.f);
		float InZ = 0.f;
		const AActor* InHit = UgDown(GetWorld(), W, In.X, In.Y, First->Top + 400.f, InZ);
		int32 Shelves = 0;
		for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
		{
			if (!It->IsGhost() && It->GetDefId() == FName(TEXT("Bookshelf")) && Under->FindAt(It->GetActorLocation() + FVector(0.f, 0.f, 50.f)) == 0) { ++Shelves; }
		}
		Check(Under->GetChambers().Num() == 1 && Built && UgLit(Built) == 5 && Land->GetHoleCount() > 0 && Cast<AWWChamberActor>(InHit) && Shelves == 1,
			FString::Printf(TEXT("after a restart the delved room is back: %.1f m down, %d torches lit, %d ground cells cut over its opening (a ray falls onto a step), %d bookshelf in it"),
				(First->Top - First->Floor) / 100.f, UgLit(Built), Land->GetHoleCount(), Shelves));
		break;
	}
	case 2:   // and the wizard walks down it again
	{
		if (!First) { Fail(TEXT("the room is gone")); break; }
		const float Run = WWDelve::Run(UgRoom(*First)), Side = WWDelve::Side(First->Size);
		if (SubStep == 0)
		{
			FHitResult Hit;
			FCollisionQueryParams Query(FName(TEXT("PlaytestUgLoad")), false, W);
			const FVector At = UgAt(*First, -200.f, 0.f, First->Top + 300.f);
			const FVector Floor = GetWorld()->LineTraceSingleByChannel(Hit, At, At - FVector(0.f, 0.f, 3000.f), ECC_Pawn, Query) ? Hit.ImpactPoint : At;
			W->SetActorLocation(Floor + FVector(0.f, 0.f, Half + 6.f), false, nullptr, ETeleportType::TeleportPhysics);
			W->GetCharacterMovement()->StopMovementImmediately();
			PC->SetControlRotation(FRotator(-8.f, First->Yaw, 0.f));
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.6)
		{
			TurnToward(UgAt(*First, Run + 0.5f * Side, 0.f, First->Floor + 120.f), -6.f, DeltaSeconds);
			if (!bWalkHeld) { Hold(EKeys::W); bWalkHeld = true; }
			if (UgAlong(*First, W->GetActorLocation()) > Run + 200.f)
			{
				Let(EKeys::W);
				bWalkHeld = false;
				Step(2);
			}
			else if (SubClock > 25.0) { Let(EKeys::W); bWalkHeld = false; Fail(TEXT("the wizard did not get down the stair after the restart")); }
		}
		else if (SubStep == 2 && SubClock > 2.0)
		{
			const FVector L = W->GetActorLocation();
			Check(Under->FindAt(L) == 0 && FMath::Abs(static_cast<float>(L.Z) - Half - First->Floor) < 40.f,
				TEXT("and the wizard walks down its stair into the chamber again"));
		}
		break;
	}
	case 3:
		Finish(Failures == 0, Failures == 0 ? FString::Printf(TEXT("%d checks passed"), Passed) : FString::Printf(TEXT("%d check(s) failed"), Failures));
		break;
	default:
		break;
	}
}
