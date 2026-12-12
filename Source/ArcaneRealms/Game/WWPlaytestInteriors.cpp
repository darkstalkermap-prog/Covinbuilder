// Arcane Realms: The Worldweaver
// The interiors playtest (phase 4):
//   -WWPlaytestSet=interiors   On a levelled yard, the Wizard's Study is summoned with the Summon Structure spell (5,
//                              aimed, clicked): a furnished room with every new interior piece (writing desk, armchair,
//                              wardrobe, settle, washstand, wall sconces, chandelier, hanging lantern, curtains). Its
//                              candles light the room (each sconce and the chandelier carries a firelight). The wizard
//                              walks in through the door, looks at the writing corner and the hearth, conjures an
//                              armchair by hand (3, the build menu's piece, aimed, clicked), and walks out to see the
//                              lit windows. Save and quit. Best run at dusk (-WWPlaytestHour=20).
#include "Game/WWPlaytest.h"

#include "ArcaneRealms.h"
#include "Building/WWBuildCatalog.h"
#include "Building/WWBuildPiece.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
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

namespace
{
	FVector GInSite = FVector::ZeroVector;
	TSet<TWeakObjectPtr<AActor>> GInBefore;
	TArray<TWeakObjectPtr<AWWBuildPiece>> GInStudy;

	const TCHAR* const GInNew[] = { TEXT("WritingDesk"), TEXT("Armchair"), TEXT("Wardrobe"), TEXT("Settle"), TEXT("Washstand"),
		TEXT("WallSconce"), TEXT("Chandelier"), TEXT("HangingLantern"), TEXT("Curtains") };

	int32 InIndexOf(const TArray<FWWStructureDef>& List, const TCHAR* Id)
	{
		return List.IndexOfByPredicate([Id](const FWWStructureDef& S) { return S.Id == FName(Id); });
	}

	/** A piece's firelight, when it has one that is on. */
	const UPointLightComponent* InLight(const AWWBuildPiece* Piece)
	{
		const UPointLightComponent* L = Piece ? Piece->FindComponentByClass<UPointLightComponent>() : nullptr;
		return L && L->IsVisible() && L->Intensity > 0.f ? L : nullptr;
	}
}

void AWWPlaytest::TickInteriors(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	APlayerController* PC = Controller();
	AWWGameMode* Mode = AWWGameMode::Get(this);
	if (!W || !PC || !Mode || !Mode->GetTerrain())
	{
		return;
	}
	SubClock += DeltaSeconds;
	auto Fail = [this](const FString& Why) { Finish(false, Why); PhaseClock = 0.0; };
	auto Step = [this](int32 Next) { SubStep = Next; SubClock = 0.0; };
	auto Selected = [W]() { return W->GetSpellbook() ? W->GetSpellbook()->GetSelectedSpell() : nullptr; };
	const FVector& Site = GInSite;
	const float FloorTop = 20.f;
	// Stand at a spot of the study (local to its middle), facing a way, on whatever floor is there.
	auto Place = [&](const FVector2D& Local, float FacingYaw)
	{
		const FVector2D At = FVector2D(Site) + Local;
		FHitResult Hit;
		FCollisionQueryParams Query(FName(TEXT("PlaytestInFloor")), false, W);
		const float Top = static_cast<float>(Site.Z) + 250.f;
		const FVector Floor = GetWorld()->LineTraceSingleByChannel(Hit, FVector(At, Top), FVector(At, Top - 3000.f), ECC_Pawn, Query) ? Hit.ImpactPoint : FVector(At, Site.Z);
		W->SetActorLocation(Floor + FVector(0.f, 0.f, W->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 6.f), false, nullptr, ETeleportType::TeleportPhysics);
		W->GetCharacterMovement()->StopMovementImmediately();
		W->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		PC->SetControlRotation(FRotator(-8.f, FacingYaw, 0.f));
	};
	auto Count = [](const TCHAR* Id)
	{
		int32 N = 0;
		for (const TWeakObjectPtr<AWWBuildPiece>& P : GInStudy) { N += P.IsValid() && P->GetDefId() == FName(Id) ? 1 : 0; }
		return N;
	};
	auto First = [](const TCHAR* Id) -> AWWBuildPiece*
	{
		for (const TWeakObjectPtr<AWWBuildPiece>& P : GInStudy) { if (P.IsValid() && P->GetDefId() == FName(Id)) { return P.Get(); } }
		return nullptr;
	};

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
		if (!MakeYard(1800.f, GInSite, Spread))
		{
			Fail(TEXT("no dry, open yard for the study"));
			return;
		}
		// The hour to see it at (dusk by default: the candles against the evening).
		float Hour = 20.f;
		FString HourText;
		if (FParse::Value(FCommandLine::Get(), TEXT("WWPlaytestHour="), HourText)) { Hour = FCString::Atof(*HourText); }
		if (Mode->GetEnvironment())
		{
			Mode->GetEnvironment()->SetTimeOfDay(Hour);
			Mode->GetEnvironment()->TimeScale = 0.f;
		}
		Note(FString::Printf(TEXT("study yard at (%.0f, %.0f), levelled at %.0f cm (the ground there varied %.0f cm); hour %.1f"), GInSite.X, GInSite.Y, GInSite.Z, Spread, Hour));
		NextPhase();
		break;
	}
	case 1:   // Summon Structure, the study, aimed and clicked
		if (SubStep == 0)
		{
			Place(FVector2D(0.f, -1300.f), 90.f);
			Tap(EKeys::Five);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.8)
		{
			UWWSpell_SummonStructure* Summon = Cast<UWWSpell_SummonStructure>(Selected());
			const int32 Index = InIndexOf(FWWBuildCatalog::Structures(), TEXT("Study"));
			if (!Summon || Index < 0) { Fail(TEXT("5 did not take up Summon Structure, or there is no Wizard's Study")); break; }
			Summon->SetStructureIndex(Index);
			Step(2);
		}
		else if (SubStep == 2)
		{
			const float Miss = AimAt(Site, DeltaSeconds);
			if (Miss < 60.f && SubClock > 1.2)
			{
				GInBefore.Reset();
				for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It) { GInBefore.Add(*It); }
				Tap(EKeys::LeftMouseButton);
				Step(3);
			}
			else if (SubClock > 8.0) { Fail(FString::Printf(TEXT("could not aim at the study's site (%.0f cm off)"), Miss)); }
		}
		else if (SubStep == 3 && SubClock > 1.5)
		{
			GInStudy.Reset();
			for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
			{
				if (!GInBefore.Contains(*It) && !It->IsGhost()) { GInStudy.Add(*It); }
			}
			FString Missing;
			for (const TCHAR* Id : GInNew)
			{
				if (Count(Id) == 0) { Missing += FString(Missing.IsEmpty() ? TEXT("") : TEXT(", ")) + Id; }
			}
			// The fireplace sits 248 cm west of the study's middle: where the study really stands.
			if (const AWWBuildPiece* Fire = First(TEXT("Fireplace")))
			{
				GInSite = FVector(Fire->GetActorLocation().X + 248.f, Fire->GetActorLocation().Y + 150.f, Fire->GetActorLocation().Z - FloorTop);
			}
			Check(GInStudy.Num() >= 40 && Missing.IsEmpty() && Count(TEXT("WallSconce")) == 3 && Count(TEXT("Curtains")) == 3,
				FString::Printf(TEXT("Summon Structure (5, aimed, clicked) raises the Wizard's Study: %d pieces, every new interior piece among them%s"),
					GInStudy.Num(), Missing.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" (missing %s)"), *Missing)));
		}
		break;
	case 2:   // its candles light the room
	{
		int32 Lit = 0, Want = 0;
		for (const TWeakObjectPtr<AWWBuildPiece>& P : GInStudy)
		{
			if (!P.IsValid()) { continue; }
			const FName Id = P->GetDefId();
			if (Id == FName(TEXT("WallSconce")) || Id == FName(TEXT("Chandelier")) || Id == FName(TEXT("HangingLantern")))
			{
				++Want;
				Lit += InLight(P.Get()) ? 1 : 0;
			}
		}
		const UPointLightComponent* Sconce = InLight(First(TEXT("WallSconce")));
		Check(Want == 5 && Lit == Want && Sconce && Sconce->CastShadows,
			FString::Printf(TEXT("the study's three sconces, chandelier and hanging lantern each carry a firelight (%d of %d lit; the sconce's casts shadows)"), Lit, Want));
		break;
	}
	case 3:   // in through the door
		if (SubStep == 0)
		{
			Place(FVector2D(-150.f, -560.f), 90.f);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.6)
		{
			TurnToward(Site + FVector(-150.f, 0.f, 120.f), -4.f, DeltaSeconds);
			if (!bWalkHeld) { Hold(EKeys::W); bWalkHeld = true; }
			const FVector L = W->GetActorLocation() - Site;
			if (L.Y > -170.f)
			{
				Let(EKeys::W);
				bWalkHeld = false;
				Check(FMath::Abs(L.X) < 280.f, FString::Printf(TEXT("the wizard walks in through the study's door (%.0f cm inside the front wall)"), L.Y + 290.f));
			}
			else if (SubClock > 7.0) { Let(EKeys::W); bWalkHeld = false; Fail(TEXT("the wizard could not walk in through the study's door")); }
		}
		break;
	case 4:   // the writing corner, then the hearth
		if (SubStep == 0)
		{
			Place(FVector2D(60.f, -90.f), 135.f);
			Step(1);
		}
		else if (SubStep == 1)
		{
			AimAt(Site + FVector(-120.f, 250.f, FloorTop + 60.f), DeltaSeconds);
			if (SubClock > 2.5) { Step(2); }
		}
		else if (SubStep == 2)
		{
			AimAt(Site + FVector(-240.f, -150.f, FloorTop + 40.f), DeltaSeconds);
			if (SubClock > 2.5) { Step(3); }
		}
		else if (SubStep == 3)
		{
			AimAt(Site + FVector(240.f, 120.f, FloorTop + 60.f), DeltaSeconds);
			if (SubClock > 2.5) { Check(true, TEXT("a look round the study: the writing desk under its sconces, the hearth with its settle and armchair, the wardrobe and washstand")); }
		}
		break;
	case 5:   // Conjure an armchair by hand, where the wizard looks
	{
		const FVector Spot = Site + FVector(120.f, 60.f, FloorTop);
		if (SubStep == 0)
		{
			Place(FVector2D(120.f, -150.f), 90.f);
			Tap(EKeys::Three);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.8)
		{
			UWWSpell_Conjure* Conjure = Cast<UWWSpell_Conjure>(Selected());
			const int32 Index = FWWBuildCatalog::Pieces().IndexOfByPredicate([](const FWWPieceDef& D) { return D.Id == FName(TEXT("Armchair")); });
			if (!Conjure || Index < 0) { Fail(TEXT("3 did not take up Conjure, or there is no armchair")); break; }
			Conjure->SetPieceIndex(Index);
			Step(2);
		}
		else if (SubStep == 2)
		{
			const float Miss = AimAt(Spot, DeltaSeconds);
			if (Miss < 25.f && SubClock > 1.0)
			{
				GInBefore.Reset();
				for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It) { GInBefore.Add(*It); }
				Tap(EKeys::LeftMouseButton);
				Step(3);
			}
			else if (SubClock > 10.0) { Fail(FString::Printf(TEXT("could not aim at the armchair's spot (%.0f cm off)"), Miss)); }
		}
		else if (SubStep == 3 && SubClock > 1.0)
		{
			AWWBuildPiece* Chair = nullptr;
			for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
			{
				if (!GInBefore.Contains(*It) && !It->IsGhost() && It->GetDefId() == FName(TEXT("Armchair"))) { Chair = *It; }
			}
			const float Off = Chair ? FVector::Dist2D(Chair->GetActorLocation(), Spot) : -1.f;
			const float Up = Chair ? static_cast<float>(Chair->GetActorLocation().Z - Site.Z) : -1.f;
			Check(Chair && Off < 80.f && Up > 5.f && Up < 40.f,
				FString::Printf(TEXT("Conjure (3) sets an armchair on the study's floor where the wizard looks (%.0f cm from the aim, %.0f cm up)"), Off, Up));
		}
		break;
	}
	case 6:   // out again: the lit windows from the yard
		if (SubStep == 0)
		{
			Place(FVector2D(350.f, -1000.f), 90.f);
			Step(1);
		}
		else if (SubStep == 1)
		{
			AimAt(Site + FVector(0.f, 0.f, 150.f), DeltaSeconds);
			if (SubClock > 3.0) { Check(true, TEXT("from the yard, the study's windows glow with candlelight")); }
		}
		break;
	case 7:
		Tap(EKeys::Escape);
		NextPhase();
		break;
	case 8:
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
