// Arcane Realms: The Worldweaver
// The doors playtest:
//   -WWPlaytestSet=doors   In the first world, one of each kind of doorway the world builds (the cottage's and the
//                          clothier's doorway walls, a lane house's door, a shop front, the wizard tower, the mushroom
//                          house, the hollow tree, a stilt roundhouse). The wizard walks at each from outside four ways:
//                          straight at its middle, 35 cm to either side of its middle, and slanting in from about 30
//                          degrees off, holding W and steering at a point inside as a player would. Each walk must end
//                          inside within 9 seconds. Then, on a levelled yard, a doorway wall with a closed plank door:
//                          walking into the door pushes it open and the wizard walks through.
//                          With -WWNoDoorAssist the door assist is off (the "before" numbers).
#include "Game/WWPlaytest.h"

#include "ArcaneRealms.h"
#include "Building/WWBuildCatalog.h"
#include "Building/WWBuildPiece.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "Game/WWGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Player/WWWizardCharacter.h"
#include "World/WWTerrain.h"

namespace
{
	struct FDrDoorway
	{
		TWeakObjectPtr<AWWBuildPiece> Piece;
		FString Name;
		FVector At = FVector::ZeroVector;      // the opening's middle, at its floor
		FVector In = FVector::ZeroVector;      // into the building
		FVector Along = FVector::ZeroVector;   // across the opening
	};
	struct FDrWalk
	{
		FString Name;
		FVector Start = FVector::ZeroVector;
		FVector Target = FVector::ZeroVector;
	};

	TArray<FDrDoorway> GDrDoors;
	TArray<FDrWalk> GDrWalks;
	int32 GDrWalk = 0;
	int32 GDrIn = 0;
	float GDrSlowest = 0.f;
	TArray<FString> GDrStuck;
	int32 GDrAssistsBefore = 0;
	int32 GDrInAll = 0;
	int32 GDrWalksAll = 0;
	FVector GDrYard = FVector::ZeroVector;
	TWeakObjectPtr<AWWBuildPiece> GDrPlank;

	/** Kinds of doorway: the piece, where its opening's middle is (local), and whether it is a ring (inside is +Y). */
	struct FDrKind { const TCHAR* Id; const TCHAR* Name; FVector Local; bool bRing; int32 HowMany; };
	const FDrKind GDrKinds[] =
	{
		{ TEXT("WallDoor"), TEXT("doorway wall"), FVector(0.f, 0.f, 0.f), false, 2 },
		{ TEXT("LaneDoor"), TEXT("lane house door"), FVector(0.f, 0.f, 0.f), false, 1 },
		{ TEXT("LaneShopFront"), TEXT("shop front"), FVector(-51.5f, 0.f, 0.f), false, 1 },
		{ TEXT("TowerBase"), TEXT("wizard tower"), FVector(0.f, -250.f, 20.f), true, 1 },
		{ TEXT("MushroomStem"), TEXT("mushroom house"), FVector(0.f, -230.f, 20.f), true, 1 },
		{ TEXT("TreeHouse"), TEXT("hollow tree"), FVector(0.f, -240.f, 20.f), true, 1 },
		{ TEXT("StiltRoundHut"), TEXT("stilt roundhouse"), FVector(0.f, -155.f, 0.f), true, 1 },
	};
}

void AWWPlaytest::TickDoors(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	APlayerController* PC = Controller();
	AWWGameMode* Mode = AWWGameMode::Get(this);
	if (!W || !PC || !Mode || !Mode->GetTerrain())
	{
		return;
	}
	SubClock += DeltaSeconds;
	auto Step = [this](int32 Next) { SubStep = Next; SubClock = 0.0; };
	const float Half = W->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Radius = W->GetCapsuleComponent()->GetScaledCapsuleRadius();

	// Floor under a spot, near the given height (a deck, a plinth, the ground), with room for the wizard to stand.
	auto FloorAt = [&](const FVector2D& Spot, float NearZ, FVector& Out) -> bool
	{
		FHitResult Hit;
		FCollisionQueryParams Query(FName(TEXT("PlaytestDrFloor")), false, W);
		if (!GetWorld()->LineTraceSingleByChannel(Hit, FVector(Spot, NearZ + 200.f), FVector(Spot, NearZ - 400.f), ECC_Pawn, Query)
			|| Hit.ImpactPoint.Z < NearZ - 120.f || Hit.ImpactNormal.Z < 0.8f)
		{
			return false;
		}
		const FVector Stand = Hit.ImpactPoint + FVector(0.f, 0.f, Half + 4.f);
		if (GetWorld()->OverlapBlockingTestByChannel(Stand, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius, Half), Query))
		{
			return false;
		}
		Out = Stand;
		return true;
	};
	// A start spot: Back cm out from the opening (shortened until there is floor), Side cm across, plus a slant.
	auto StartFor = [&](const FDrDoorway& D, float Side, float Slant, FVector& Out) -> bool
	{
		for (const float Back : { 350.f, 290.f, 240.f, 190.f, 150.f })
		{
			const FVector P = D.At - D.In * (Back * (Slant != 0.f ? 0.86f : 1.f)) + D.Along * (Side + Slant * Back * 0.5f);
			if (FloorAt(FVector2D(P), static_cast<float>(D.At.Z), Out))
			{
				return true;
			}
		}
		return false;
	};

	if (Phase == 0)
	{
		double Settle = 6.0;
		FParse::Value(FCommandLine::Get(), TEXT("WWPlaytestSettle="), Settle);
		if (PhaseClock < Settle)
		{
			return;
		}
		// The doorways nearest the wizard's first spot, by kind.
		const FVector From = W->GetActorLocation();
		GDrDoors.Reset();
		for (const FDrKind& Kind : GDrKinds)
		{
			TArray<AWWBuildPiece*> Found;
			for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
			{
				if (!It->IsGhost() && It->GetDefId() == FName(Kind.Id)) { Found.Add(*It); }
			}
			Found.Sort([&](const AWWBuildPiece& A, const AWWBuildPiece& B) { return FVector::DistSquared2D(A.GetActorLocation(), From) < FVector::DistSquared2D(B.GetActorLocation(), From); });
			for (int32 I = 0; I < FMath::Min(Kind.HowMany, Found.Num()); ++I)
			{
				AWWBuildPiece* Piece = Found[I];
				const FTransform T = Piece->GetActorTransform();
				FDrDoorway D;
				D.Piece = Piece;
				D.Name = Kind.Name;
				D.At = T.TransformPosition(Kind.Local);
				D.Along = Piece->GetActorForwardVector().GetSafeNormal2D();
				D.In = Piece->GetActorRightVector().GetSafeNormal2D();
				if (!Kind.bRing)
				{
					// Inside is the side most of the building's other pieces stand on.
					FVector Sum = FVector::ZeroVector;
					int32 N = 0;
					for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
					{
						if (*It != Piece && !It->IsGhost() && FVector::Dist2D(It->GetActorLocation(), D.At) < 600.f) { Sum += It->GetActorLocation(); ++N; }
					}
					if (N > 0 && FVector::DotProduct(Sum / N - D.At, D.In) < 0.f) { D.In = -D.In; }
				}
				if (Kind.HowMany > 1) { D.Name += FString::Printf(TEXT(" %d"), I + 1); }
				GDrDoors.Add(D);
			}
			if (Found.Num() == 0)
			{
				Note(FString::Printf(TEXT("no %s in this world"), Kind.Name));
			}
		}
		Note(FString::Printf(TEXT("door assist %s; %d doorways to walk through; %d doorsteps levelled when the world was made"),
			AWWWizardCharacter::DoorAssistOn() ? TEXT("on") : TEXT("OFF"), GDrDoors.Num(), Mode->GetDoorwaysSettled()));
		GDrWalk = -1;
		NextPhase();
		return;
	}

	const int32 DoorPhase = Phase - 1;
	if (DoorPhase < GDrDoors.Num())
	{
		const FDrDoorway& D = GDrDoors[DoorPhase];
		if (GDrWalk < 0)
		{
			// This doorway's four walks.
			GDrWalks.Reset();
			GDrIn = 0;
			GDrSlowest = 0.f;
			GDrStuck.Reset();
			GDrAssistsBefore = W->GetDoorAssists();
			struct FWay { const TCHAR* Name; float Side; float Slant; float TargetSide; };
			const FWay Ways[] = { { TEXT("straight"), 0.f, 0.f, 0.f }, { TEXT("35 cm right"), 35.f, 0.f, 35.f },
				{ TEXT("35 cm left"), -35.f, 0.f, -35.f }, { TEXT("slanting"), 0.f, 1.f, -40.f } };
			for (const FWay& Way : Ways)
			{
				FDrWalk Walk;
				Walk.Name = Way.Name;
				if (!StartFor(D, Way.Side, Way.Slant, Walk.Start))
				{
					Note(FString::Printf(TEXT("%s: no floor to start the %s walk from"), *D.Name, Way.Name));
					continue;
				}
				Walk.Target = D.At + D.In * 260.f + D.Along * Way.TargetSide + FVector(0.f, 0.f, 120.f);
				GDrWalks.Add(Walk);
			}
			GDrWalk = 0;
			Step(0);
		}
		if (GDrWalk >= GDrWalks.Num())
		{
			const int32 Eased = W->GetDoorAssists() - GDrAssistsBefore;
			GDrInAll += GDrIn;
			GDrWalksAll += GDrWalks.Num();
			GDrWalk = -1;
			Check(GDrWalks.Num() >= 3 && GDrIn == GDrWalks.Num(),
				FString::Printf(TEXT("the %s: the wizard walks in %d of %d ways (slowest %.1f s; eased sideways on %d frames)%s"),
					*D.Name, GDrIn, GDrWalks.Num(), GDrSlowest, Eased,
					GDrStuck.Num() > 0 ? *(TEXT(", stuck: ") + FString::Join(GDrStuck, TEXT("; "))) : TEXT("")));
			return;
		}
		const FDrWalk& Walk = GDrWalks[GDrWalk];
		if (SubStep == 0)
		{
			W->SetActorLocation(Walk.Start, false, nullptr, ETeleportType::TeleportPhysics);
			W->GetCharacterMovement()->StopMovementImmediately();
			W->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			PC->SetControlRotation(FRotator(-10.f, (Walk.Target - Walk.Start).Rotation().Yaw, 0.f));
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.5)
		{
			TurnToward(Walk.Target, -10.f, DeltaSeconds);
			if (!bWalkHeld) { Hold(EKeys::W); bWalkHeld = true; }
			const float Depth = FVector::DotProduct(W->GetActorLocation() - D.At, D.In);
			const float Across = FVector::DotProduct(W->GetActorLocation() - D.At, D.Along);
			if (Depth > 120.f && FMath::Abs(Across) < 260.f)
			{
				Let(EKeys::W);
				bWalkHeld = false;
				++GDrIn;
				GDrSlowest = FMath::Max(GDrSlowest, static_cast<float>(SubClock - 0.5));
				Step(2);
			}
			else if (SubClock > 9.5)
			{
				Let(EKeys::W);
				bWalkHeld = false;
				// Name what stops the wizard: a capsule swept a little further toward the target.
				FString By;
				{
					const UCapsuleComponent* Cap = W->GetCapsuleComponent();
					FVector Ahead = Walk.Target - W->GetActorLocation();
					Ahead.Z = 0.f;
					Ahead = Ahead.GetSafeNormal();
					FHitResult Hit;
					FCollisionQueryParams Q(TEXT("DoorsStuck"), false, W);
					const FVector From = W->GetActorLocation();
					if (GetWorld()->SweepSingleByChannel(Hit, From, From + Ahead * 50.f, FQuat::Identity, ECC_Pawn,
						FCollisionShape::MakeCapsule(Cap->GetScaledCapsuleRadius() + 1.f, Cap->GetScaledCapsuleHalfHeight()), Q))
					{
						const AWWBuildPiece* P = Cast<AWWBuildPiece>(Hit.GetActor());
						By = FString::Printf(TEXT(" (by %s, %.0f cm up)"), P ? *P->GetDefId().ToString() : *GetNameSafe(Hit.GetActor()),
							Hit.ImpactPoint.Z - (From.Z - Cap->GetScaledCapsuleHalfHeight()));
					}
				}
				GDrStuck.Add(FString::Printf(TEXT("%s at %.0f cm out, %.0f across%s"), *Walk.Name, -Depth, Across, *By));
				Step(2);
			}
		}
		else if (SubStep == 2 && SubClock > 0.3)
		{
			++GDrWalk;
			Step(0);
		}
		return;
	}

	const int32 After = DoorPhase - GDrDoors.Num();
	if (After == 0)
	{
		// A doorway wall with a closed plank door on a levelled yard: walking into the door pushes it open.
		if (SubStep == 0)
		{
			float Spread = 0.f;
			if (!MakeYard(900.f, GDrYard, Spread))
			{
				Check(false, TEXT("no yard for the plank door"));
				return;
			}
			const FTransform T(FRotator::ZeroRotator, GDrYard);
			FWWBuildCatalog::SpawnPiece(GetWorld(), TEXT("WallDoor"), T);
			GDrPlank = FWWBuildCatalog::SpawnPiece(GetWorld(), TEXT("PlankDoor"), T);
			if (GDrPlank.IsValid()) { GDrPlank->SetOpen(false, true); }
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.6)
		{
			FVector Start;
			if (!GDrPlank.IsValid() || !FloorAt(FVector2D(GDrYard - FVector(0.f, 330.f, 0.f)), static_cast<float>(GDrYard.Z), Start))
			{
				Check(false, TEXT("no plank door, or no floor before it"));
				return;
			}
			W->SetActorLocation(Start, false, nullptr, ETeleportType::TeleportPhysics);
			W->GetCharacterMovement()->StopMovementImmediately();
			PC->SetControlRotation(FRotator(-10.f, 90.f, 0.f));
			Number = GDrPlank->IsOpen() ? 1.f : 0.f;
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 0.5)
		{
			TurnToward(GDrYard + FVector(0.f, 260.f, 120.f), -10.f, DeltaSeconds);
			if (!bWalkHeld) { Hold(EKeys::W); bWalkHeld = true; }
			const float Depth = static_cast<float>(W->GetActorLocation().Y - GDrYard.Y);
			if (Depth > 120.f || SubClock > 9.5)
			{
				Let(EKeys::W);
				bWalkHeld = false;
				Check(Number == 0.f && GDrPlank.IsValid() && GDrPlank->IsOpen() && Depth > 120.f,
					FString::Printf(TEXT("walking into a closed plank door pushes it open (it was %s, now %s) and the wizard walks through (%.0f cm past it, %.1f s)"),
						Number == 0.f ? TEXT("shut") : TEXT("open"), GDrPlank.IsValid() && GDrPlank->IsOpen() ? TEXT("open") : TEXT("shut"), Depth, SubClock - 0.5));
			}
		}
		return;
	}
	if (After == 1)
	{
		// A world saved with a doorstep left too high (as levelling by a later building could leave one): the ground
		// before the cottage door is dug 60 cm below its sill, the doorstep pass mends it, and the wizard walks in.
		static int32 Mended = 0;
		static float DugTo = 0.f;
		const FDrDoorway* Cottage = nullptr;
		for (const FDrDoorway& D : GDrDoors)
		{
			if (D.Piece.IsValid() && D.Piece->GetDefId() == FName(TEXT("WallDoor"))
				&& (!Cottage || FVector::Dist2D(D.At, FVector(-150.f, 1210.f, 0.f)) < FVector::Dist2D(Cottage->At, FVector(-150.f, 1210.f, 0.f))))
			{
				Cottage = &D;
			}
		}
		if (!Cottage)
		{
			Check(false, TEXT("no doorway wall to dig before"));
			return;
		}
		AWWTerrain* Terrain = Mode->GetTerrain();
		const FVector Outside = Cottage->At - Cottage->In * 110.f;
		auto GroundOut = [&](float D) { const FVector P = Cottage->At - Cottage->In * D; return Terrain->GetHeightAt(P.X, P.Y) - Cottage->At.Z; };
		if (SubStep == 0)
		{
			for (int32 Pass = 0; Pass < 5; ++Pass)
			{
				Terrain->ApplyBrush(EWWTerrainBrush::Flatten, FVector(Outside.X, Outside.Y, Cottage->At.Z - 60.f), 230.f, 1.f, Cottage->At.Z - 60.f);
			}
			DugTo = GroundOut(60.f);
			Mended = Mode->SettleDoorways();
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.5)
		{
			FVector Start;
			if (!FloorAt(FVector2D(Cottage->At - Cottage->In * 300.f), static_cast<float>(Cottage->At.Z), Start))
			{
				Check(false, TEXT("no ground before the dug doorstep"));
				return;
			}
			W->SetActorLocation(Start, false, nullptr, ETeleportType::TeleportPhysics);
			W->GetCharacterMovement()->StopMovementImmediately();
			PC->SetControlRotation(FRotator(-10.f, Cottage->In.Rotation().Yaw, 0.f));
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 0.5)
		{
			TurnToward(Cottage->At + Cottage->In * 260.f + FVector(0.f, 0.f, 120.f), -10.f, DeltaSeconds);
			if (!bWalkHeld) { Hold(EKeys::W); bWalkHeld = true; }
			const float Depth = FVector::DotProduct(W->GetActorLocation() - Cottage->At, Cottage->In);
			if (Depth > 120.f || SubClock > 9.5)
			{
				Let(EKeys::W);
				bWalkHeld = false;
				const float Now = GroundOut(60.f);
				Check(DugTo < -45.f && Mended >= 1 && Now > -32.f && Now < -4.f && Depth > 120.f,
					FString::Printf(TEXT("a doorstep dug %.0f cm below the sill is mended (%d doorway levelled; the ground now %.0f cm) and the wizard walks in (%.0f cm past it)"),
						-DugTo, Mended, -Now, Depth));
			}
		}
		return;
	}
	if (After == 2)
	{
		Finish(Failures == 0, FString::Printf(TEXT("%d checks passed, %d failed; %d of %d walks ended inside"), Passed, Failures, GDrInAll, GDrWalksAll));
		PhaseClock = 0.0;
	}
}
