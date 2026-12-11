// Arcane Realms: The Worldweaver
// The craft playtest (phase 3): everything is done through the game's own keys, as a player would.
//   -WWPlaytestSet=craft      read the starting book, gather from two flowers, a tree and the riverbank, make kindling
//                             by hand, a clay cup and tea at the hearth, drink the tea, then Esc + Enter (save and quit).
//   -WWPlaytestSet=craftload  in the same folder: the satchel and the picked flower must be exactly as they were left.
// The wizard is placed beside each thing (a test does not need to walk there; the walk set covers walking).
#include "Game/WWPlaytest.h"

#include "ArcaneRealms.h"
#include "Building/WWBuildPiece.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "Game/WWGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Items/WWSatchelComponent.h"
#include "Knowledge/WWKnowledgeComponent.h"
#include "Magic/WWSpellbookComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Player/WWWizardCharacter.h"
#include "World/WWEnvironment.h"
#include "World/WWTerrain.h"
#include "World/WWVegetationManager.h"

namespace
{
	double CraftSettle()
	{
		double Settle = 6.0;
		FParse::Value(FCommandLine::Get(), TEXT("WWPlaytestSettle="), Settle);
		return Settle;
	}

	const TCHAR* GCraftState = TEXT("craft_state.txt");
}

void AWWPlaytest::NextPhase()
{
	++Phase;
	PhaseClock = 0.0;
	SubStep = 0;
	SubClock = 0.0;
}

int32 AWWPlaytest::SatchelCount(const FString& Id) const
{
	const AWWWizardCharacter* W = Wizard();
	return W && W->GetSatchel() ? W->GetSatchel()->Count(Id) : 0;
}

bool AWWPlaytest::StandNear(const FVector& Target, float Distance, const AActor* Expect)
{
	AWWWizardCharacter* W = Wizard();
	const AWWGameMode* Mode = AWWGameMode::Get(this);
	const AWWTerrain* Terrain = Mode ? Mode->GetTerrain() : nullptr;
	if (!W || !Terrain)
	{
		return false;
	}
	const UCapsuleComponent* Capsule = W->GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float Half = Capsule->GetScaledCapsuleHalfHeight();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PlaytestStand), false, W);
	const FVector From = W->GetActorLocation();
	const float StartYaw = FMath::RadiansToDegrees(FMath::Atan2(From.Y - Target.Y, From.X - Target.X));
	for (int32 Try = 0; Try < 32; ++Try)
	{
		// Round the target from the side the wizard is on, then further out.
		const int32 Ring = Try / 16, I = Try % 16;
		const float Yaw = StartYaw + ((I % 2) ? 1.f : -1.f) * static_cast<float>((I + 1) / 2) * 22.5f;
		const float Dist = Distance * (1.f + 0.4f * static_cast<float>(Ring));
		const FVector2D XY = FVector2D(Target) + FVector2D(FMath::Cos(FMath::DegreesToRadians(Yaw)), FMath::Sin(FMath::DegreesToRadians(Yaw))) * Dist;
		if (!Terrain->IsInside(XY.X, XY.Y, 500.f) || Terrain->IsUnderWater(XY.X, XY.Y))
		{
			continue;
		}
		const float Top = FMath::Max(Terrain->GetHeightAt(XY.X, XY.Y), Target.Z) + 180.f;
		FHitResult Floor;
		if (!GetWorld()->LineTraceSingleByChannel(Floor, FVector(XY.X, XY.Y, Top), FVector(XY.X, XY.Y, Top - 900.f), ECC_Visibility, Params)
			|| Floor.ImpactNormal.Z < 0.7f || Floor.ImpactPoint.Z < Terrain->GetWaterLevel() + 15.f)
		{
			continue;
		}
		const FVector Centre = Floor.ImpactPoint + FVector(0.f, 0.f, Half + 8.f);
		if (GetWorld()->OverlapBlockingTestByChannel(Centre, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius, Half), Params))
		{
			continue;
		}
		FHitResult Seen;
		const FVector Eye = Centre + FVector(0.f, 0.f, Half * 0.7f);
		const FVector Beyond = Target + (Target - Eye).GetSafeNormal() * 60.f;
		if (!GetWorld()->LineTraceSingleByChannel(Seen, Eye, Beyond, ECC_Visibility, Params))
		{
			continue;
		}
		if (Expect ? Seen.GetActor() != Expect : FVector::Dist(Seen.ImpactPoint, Target) > 80.f)
		{
			continue;
		}
		W->SetActorLocation(Centre, false, nullptr, ETeleportType::TeleportPhysics);
		W->GetCharacterMovement()->StopMovementImmediately();
		W->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		Note(FString::Printf(TEXT("standing at (%.0f, %.0f, %.0f), %.0f cm from the target"), Centre.X, Centre.Y, Centre.Z, Dist));
		return true;
	}
	return false;
}

bool AWWPlaytest::PickSatchelRow(const FString& Label)
{
	const AWWWizardCharacter* W = Wizard();
	const UWWSatchelComponent* Satchel = W ? W->GetSatchel() : nullptr;
	if (!Satchel || !Satchel->IsOpen() || Clock - LastTap < 0.18)
	{
		return false;
	}
	TArray<FWWPanelRow> Rows;
	FString Title, Help;
	Satchel->BuildRows(Rows, Title, Help);
	const int32 Selected = Satchel->GetSelectedRow();
	LastTap = Clock;
	if (Rows.IsValidIndex(Selected) && Rows[Selected].Label.StartsWith(Label))
	{
		Tap(EKeys::Enter);
		return true;
	}
	Tap(EKeys::Down);
	return false;
}

int32 AWWPlaytest::GatherStep(const FVector& Aim, const AActor* Expect, const FString& Item, float DeltaSeconds, float MaxMiss)
{
	AWWWizardCharacter* W = Wizard();
	if (!W)
	{
		return -1;
	}
	switch (SubStep)
	{
	case 0:
		if (!StandNear(Aim, 230.f, Expect))
		{
			Note(FString::Printf(TEXT("no place to stand by (%.0f, %.0f)"), Aim.X, Aim.Y));
			return -1;
		}
		SubStep = 1;
		SubClock = 0.0;
		return 0;
	case 1:
	{
		const float Miss = AimAt(Aim, DeltaSeconds);
		if (SubClock > 0.6 && Miss < MaxMiss && W->GetAimPrompt().StartsWith(TEXT("R  gather")))
		{
			CountBefore = SatchelCount(Item);
			Note(FString::Printf(TEXT("prompt '%s' (miss %.0f cm): R"), *W->GetAimPrompt(), Miss));
			Tap(EKeys::R);
			SubStep = 2;
			SubClock = 0.0;
		}
		else if (SubClock > 8.0)
		{
			Note(FString::Printf(TEXT("aim missed by %.0f cm; prompt '%s'"), Miss, *W->GetAimPrompt()));
			return -1;
		}
		return 0;
	}
	default:
		AimAt(Aim, DeltaSeconds);
		if (SubClock > 0.8)
		{
			const int32 Now = SatchelCount(Item);
			Note(FString::Printf(TEXT("%s: %d -> %d"), *Item, CountBefore, Now));
			return Now > CountBefore ? 1 : -1;
		}
		return 0;
	}
}

void AWWPlaytest::TickCraft(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	AWWGameMode* Mode = AWWGameMode::Get(this);
	if (!W || !Mode || !W->GetSatchel())
	{
		return;
	}
	SubClock += DeltaSeconds;
	UWWSatchelComponent* Satchel = W->GetSatchel();
	UWWKnowledgeComponent* Knowledge = W->GetKnowledge();
	auto Fail = [this](const FString& Why) { Finish(false, Why); PhaseClock = 0.0; };
	auto Gather = [&](int32 Aim, const FString& Item, const AActor* Expect, const TCHAR* What)
	{
		// Flowers are aimed at closely, so the one chosen is the one picked; a trunk is hit at its bark.
		const int32 Result = GatherStep(CraftAims[Aim], Expect, Item, DeltaSeconds, Expect ? 150.f : 50.f);
		if (Result != 0) { Check(Result > 0, FString::Printf(TEXT("gathered %s with R (%s %d -> %d)"), What, *Item, CountBefore, SatchelCount(Item))); SubStep = 0; SubClock = 0.0; }
	};

	switch (Phase)
	{
	case 0:
	{
		if (PhaseClock < CraftSettle())
		{
			return;
		}
		const FVector Me = W->GetActorLocation();
		// Two grown, unpicked wildflowers and a tree near the wizard; the hearth of the cottage; the nearest water's edge.
		TArray<FWWPlant> All;
		Mode->GetVegetation()->GetAllPlants(All);
		TArray<int32> Seen;
		Seen.Init(0, 32);
		struct FPick { float D = TNumericLimits<float>::Max(); int32 Species = INDEX_NONE, Index = INDEX_NONE; FVector At = FVector::ZeroVector; };
		FPick Tree;
		TArray<FPick> Flowers;
		for (const FWWPlant& P : All)
		{
			const int32 S = P.Species;
			const int32 Index = Seen.IsValidIndex(S) ? Seen[S]++ : 0;
			if (P.Growth < 0.9f || P.HarvestedAt > -100.f) { continue; }
			const float D = FVector2D::Distance(P.Position, FVector2D(Me));
			const FVector At = Ground(P.Position);
			if (S == static_cast<int32>(EWWSpecies::Wildflower) && D < 4000.f)
			{
				Flowers.Add({ D, S, Index, At });
			}
			else if ((S == static_cast<int32>(EWWSpecies::Pine) || S == static_cast<int32>(EWWSpecies::Oak)) && D < Tree.D && D > 600.f)
			{
				Tree = { D, S, Index, At + FVector(0.f, 0.f, 130.f) };
			}
		}
		// The three nearest flowers at least 4 m apart (one flower must not stand in for another).
		Flowers.Sort([](const FPick& L, const FPick& R) { return L.D < R.D; });
		TArray<FPick> Chosen;
		for (const FPick& F : Flowers)
		{
			bool bApart = true;
			for (const FPick& C : Chosen) { bApart = bApart && FVector::Dist2D(F.At, C.At) > 400.f; }
			if (bApart && Chosen.Num() < 3) { Chosen.Add(F); }
		}
		AWWBuildPiece* Fire = nullptr;
		for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
		{
			if (!It->IsGhost() && It->GetDefId() == FName(TEXT("Fireplace"))
				&& (!Fire || FVector::Dist(It->GetActorLocation(), Me) < FVector::Dist(Fire->GetActorLocation(), Me)))
			{
				Fire = *It;
			}
		}
		AWWBuildPiece* Pot = nullptr;
		for (TActorIterator<AWWBuildPiece> It(GetWorld()); It && Fire; ++It)
		{
			if (!It->IsGhost() && It->GetDefId() == FName(TEXT("Cauldron"))
				&& (!Pot || FVector::Dist(It->GetActorLocation(), Fire->GetActorLocation()) < FVector::Dist(Pot->GetActorLocation(), Fire->GetActorLocation())))
			{
				Pot = *It;
			}
		}
		const AWWTerrain* Terrain = Mode->GetTerrain();
		FVector Bank = FVector::ZeroVector;
		for (float R = 500.f; R < 30000.f && Bank.IsZero(); R += 250.f)
		{
			for (int32 A = 0; A < 36; ++A)
			{
				const FVector2D XY = FVector2D(Me) + FVector2D(FMath::Cos(A * 10.f * PI / 180.f), FMath::Sin(A * 10.f * PI / 180.f)) * R;
				if (!Terrain->IsInside(XY.X, XY.Y, 800.f)) { continue; }
				float Above = 0.f, Slope = 0.f, Wet = 0.f, Sun = 0.f;
				Terrain->GetSite(XY.X, XY.Y, Above, Slope, Wet, Sun);
				if (Above > 0.6f && Above < 1.8f && Slope < 0.25f)
				{
					Bank = Ground(XY);
					break;
				}
			}
		}
		// Open water just off that bank, to study.
		FVector Water = FVector::ZeroVector;
		for (float R = 200.f; R <= 600.f && Water.IsZero() && !Bank.IsZero(); R += 75.f)
		{
			for (int32 A = 0; A < 24; ++A)
			{
				const FVector2D XY = FVector2D(Bank) + FVector2D(FMath::Cos(A * 15.f * PI / 180.f), FMath::Sin(A * 15.f * PI / 180.f)) * R;
				if (Terrain->GetHeightAt(XY.X, XY.Y) < Terrain->GetWaterLevel() - 30.f)
				{
					Water = FVector(XY.X, XY.Y, Terrain->GetHeightAt(XY.X, XY.Y));
					break;
				}
			}
		}
		Note(FString::Printf(TEXT("%d flowers, tree %d/%d at %.0f cm, hearth %s, cauldron %s, riverbank at (%.0f, %.0f), water at (%.0f, %.0f)"),
			Chosen.Num(), Tree.Species, Tree.Index, Tree.D, Fire ? *Fire->GetName() : TEXT("none"), Pot ? *Pot->GetName() : TEXT("none"), Bank.X, Bank.Y, Water.X, Water.Y));
		if (Chosen.Num() < 3 || Tree.Index == INDEX_NONE || !Fire || !Pot || Bank.IsZero() || Water.IsZero())
		{
			Fail(TEXT("could not find three flowers, a tree, a hearth, a cauldron, a riverbank and open water"));
			return;
		}
		CraftAims = { Chosen[0].At, Chosen[1].At, Tree.At, Bank, Chosen[2].At, Water };
		FlowerSpecies = Chosen[0].Species;
		FlowerIndex = Chosen[0].Index;
		Hearth = Fire;
		Thing = Pot;
		ModeBefore = static_cast<uint8>(Knowledge->GetMode());
		Note(FString::Printf(TEXT("knowledge mode %s; satchel holds %d thing(s)"), UWWKnowledgeComponent::ModeName(Knowledge->GetMode()), Satchel->GetBag().Total()));
		Tap(EKeys::U);
		NextPhase();
		break;
	}
	case 1:
		if (PhaseClock > 0.5)
		{
			Check(Satchel->IsOpen() && SatchelCount(TEXT("Book.Hedgerow")) > 0, TEXT("U opens the satchel, and the starting book is in it"));
			HoursBefore = Mode->GetEnvironment()->GetTimeOfDay();
		}
		break;
	case 2:
		if (PickSatchelRow(TEXT("Hedgerow and Hearth"))) { NextPhase(); }
		else if (PhaseClock > 8.0) { Fail(TEXT("could not select the book")); }
		break;
	case 3:
		if (PhaseClock > 0.8)
		{
			float Hours = Mode->GetEnvironment()->GetTimeOfDay() - HoursBefore;
			if (Hours < -12.f) { Hours += 24.f; }
			Check(Knowledge->Knows(TEXT("Herb.Meadow")) && Knowledge->Knows(TEXT("Cooking.Hearth")) && SatchelCount(TEXT("Book.Hedgerow")) > 0,
				FString::Printf(TEXT("reading it taught meadow herbs and hearth cooking in %.1f hours, and the book was kept"), Hours));
			Tap(EKeys::U);
		}
		break;
	case 4:
		if (PhaseClock > 0.4) { Check(!Satchel->IsOpen(), TEXT("U closes the satchel")); }
		break;
	case 5: Gather(0, TEXT("Herbs"), nullptr, TEXT("meadow herbs from a wildflower")); break;
	case 6:
	{
		AimAt(CraftAims[0], DeltaSeconds);
		if (PhaseClock > 0.6)
		{
			const FWWPlant* P = Mode->GetVegetation()->GetPlant(FlowerSpecies, FlowerIndex);
			FlowerPicked = P ? P->HarvestedAt : -1000.f;
			Check(W->GetAimPrompt().StartsWith(TEXT("Picked over")) && FlowerPicked > -100.f,
				FString::Printf(TEXT("the picked flower now says '%s' (picked at hour %.2f)"), *W->GetAimPrompt(), FlowerPicked));
		}
		break;
	}
	case 7: Gather(1, TEXT("Herbs"), nullptr, TEXT("meadow herbs from a second wildflower")); break;
	case 8: Gather(4, TEXT("Herbs"), nullptr, TEXT("meadow herbs from a third wildflower")); break;
	case 9: Gather(2, TEXT("Branches"), Mode->GetVegetation(), TEXT("branches from a tree")); break;
	case 10: Gather(3, TEXT("Clay"), nullptr, TEXT("clay at the water's edge")); break;
	case 11:   // study the water (B): water is understood by watching it
		if (SubStep == 0)
		{
			if (!StandNear(CraftAims[5], 320.f, nullptr)) { Fail(TEXT("no place to stand at the water's edge")); break; }
			CountBefore = W->GetKnowledge()->Knows(TEXT("Element.Water")) ? 1 : 0;
			SubStep = 1;
			SubClock = 0.0;
		}
		else if (SubStep == 1)
		{
			// Press B only once the aim is on the water as the game judges it (StudySurroundings): the ray passes the water's
			// surface and meets the bed, within 9 m. Aiming a little further out each few seconds clears a raised bank.
			const AWWTerrain* Terrain = Mode->GetTerrain();
			const FVector Out = (CraftAims[5] - W->GetActorLocation()).GetSafeNormal2D();
			const FVector Target = CraftAims[5] + Out * 120.f * FMath::Min(3.0, FMath::FloorToDouble(SubClock / 2.5));
			const float Miss = AimAt(FVector(Target.X, Target.Y, Terrain->GetHeightAt(Target.X, Target.Y)), DeltaSeconds);
			FHitResult Hit;
			const APlayerController* PC = Controller();
			const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
			const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + PC->GetControlRotation().Vector() * 30000.f, ECC_Visibility, FCollisionQueryParams(NAME_None, false, W));
			const bool bOnWater = bHit && Hit.GetActor() == Terrain && Hit.ImpactPoint.Z < Terrain->GetWaterLevel() + 5.f
				&& FVector::Dist(W->GetActorLocation(), Hit.ImpactPoint) < 880.f;
			if (SubClock > 0.8 && bOnWater) { Note(FString::Printf(TEXT("looking at the water (miss %.0f cm, %.0f cm away): B"), Miss, FVector::Dist(W->GetActorLocation(), Hit.ImpactPoint))); Tap(EKeys::B); SubStep = 2; SubClock = 0.0; }
			else if (SubClock > 10.0) { Fail(FString::Printf(TEXT("could not look at the water (miss %.0f cm)"), Miss)); }
		}
		else if (SubClock > 0.8)
		{
			Check(Knowledge->Knows(TEXT("Element.Water")), FString::Printf(TEXT("studying the water (B) taught water%s"), CountBefore ? TEXT(" (already known)") : TEXT("")));
		}
		break;
	case 12:   // kindling by hand: U, Right (make), Kindling, Enter
		if (PhaseClock > 0.3 && SubStep == 0) { Tap(EKeys::U); SubStep = 1; SubClock = 0.0; }
		else if (SubStep == 1 && SubClock > 0.4) { Tap(EKeys::Right); SubStep = 2; SubClock = 0.0; CountBefore = SatchelCount(TEXT("Kindling")); }
		else if (SubStep == 2 && SubClock > 0.4 && PickSatchelRow(TEXT("Kindling"))) { SubStep = 3; SubClock = 0.0; }
		else if (SubStep == 3 && SubClock > 0.6)
		{
			Check(Satchel->GetView() == 1 && SatchelCount(TEXT("Kindling")) == CountBefore + 1, FString::Printf(TEXT("made kindling by hand (%d -> %d)"), CountBefore, SatchelCount(TEXT("Kindling"))));
			Tap(EKeys::U);
		}
		else if (PhaseClock > 10.0) { Fail(TEXT("could not make kindling")); }
		break;
	case 13:   // the cauldron: try something new (an experiment) with what is understood
	{
		const AActor* Pot = Thing.Get();
		if (!Pot) { Fail(TEXT("the cauldron is gone")); break; }
		const FVector Aim = Pot->GetComponentsBoundingBox().GetCenter();
		if (SubStep == 0)
		{
			if (!StandNear(Aim, 190.f, Pot)) { Fail(TEXT("no place to stand at the cauldron")); break; }
			SubStep = 1;
			SubClock = 0.0;
		}
		else if (SubStep == 1)
		{
			const float Miss = AimAt(Aim, DeltaSeconds);
			if (SubClock > 0.6 && W->GetAimPrompt() == UWWSatchelComponent::StationPrompt(WWItems::Cauldron))
			{
				Note(FString::Printf(TEXT("prompt '%s' (miss %.0f cm): R"), *W->GetAimPrompt(), Miss));
				Tap(EKeys::R);
				SubStep = 2;
				SubClock = 0.0;
				CountBefore = SatchelCount(TEXT("Herbs"));
			}
			else if (SubClock > 8.0) { Fail(FString::Printf(TEXT("no cauldron prompt (prompt '%s', miss %.0f cm)"), *W->GetAimPrompt(), Miss)); }
		}
		else if (SubStep == 2 && SubClock > 0.5 && !Satchel->CanOfferTrial(0)) { Fail(TEXT("the cauldron offers no experiment (are meadow herbs and water both understood?)")); }
		else if (SubStep == 2 && SubClock > 0.5 && PickSatchelRow(TEXT("Steep meadow herbs"))) { SubStep = 3; SubClock = 0.0; }
		else if (SubStep == 3 && SubClock > 0.8)
		{
			Check(Knowledge->Knows(TEXT("Alchemy.Remedies")) && SatchelCount(TEXT("Herbs")) == CountBefore - 1,
				FString::Printf(TEXT("steeping herbs at the cauldron (an experiment) taught simple remedies; herbs %d -> %d"), CountBefore, SatchelCount(TEXT("Herbs"))));
			Tap(EKeys::R);
		}
		else if (PhaseClock > 14.0) { Fail(TEXT("could not try the experiment at the cauldron")); }
		break;
	}
	case 14:   // clay is learned by weaving water and earth; the test switches to creative knowledge for the hearth (K)
		if (Knowledge->GetMode() == EWWKnowledgeMode::Creative) { Note(TEXT("knowledge mode: creative")); NextPhase(); }
		else if (Clock - LastTap > 0.35) { Tap(EKeys::K); LastTap = Clock; }
		if (PhaseClock > 5.0) { Fail(TEXT("K did not reach creative mode")); }
		break;
	case 15:   // the hearth
	{
		const AActor* Fire = Hearth.Get();
		if (!Fire) { Fail(TEXT("the hearth is gone")); break; }
		const FVector Aim = Fire->GetComponentsBoundingBox().GetCenter();
		if (SubStep == 0)
		{
			if (!StandNear(Aim, 210.f, Fire)) { Fail(TEXT("no place to stand at the hearth")); break; }
			SubStep = 1;
			SubClock = 0.0;
		}
		else
		{
			const float Miss = AimAt(Aim, DeltaSeconds);
			if (SubClock > 0.6 && W->GetAimPrompt() == UWWSatchelComponent::StationPrompt(WWItems::Hearth))
			{
				Note(FString::Printf(TEXT("prompt '%s' (miss %.0f cm): R"), *W->GetAimPrompt(), Miss));
				Tap(EKeys::R);
				NextPhase();
			}
			else if (SubClock > 8.0) { Fail(FString::Printf(TEXT("no hearth prompt (prompt '%s', miss %.0f cm)"), *W->GetAimPrompt(), Miss)); }
		}
		break;
	}
	case 16:
		if (PhaseClock > 0.5)
		{
			Check(Satchel->IsOpen() && Satchel->GetView() == 1, TEXT("R at the hearth opens the satchel on what can be made there"));
			CountBefore = SatchelCount(TEXT("ClayCup"));
		}
		break;
	case 17:
		if (SubStep == 0 && PickSatchelRow(TEXT("Fired clay cup"))) { SubStep = 1; SubClock = 0.0; }
		else if (SubStep == 1 && SubClock > 0.6)
		{
			Check(SatchelCount(TEXT("ClayCup")) == CountBefore + 2, FString::Printf(TEXT("fired two clay cups at the hearth (%d -> %d)"), CountBefore, SatchelCount(TEXT("ClayCup"))));
			CountBefore = SatchelCount(TEXT("Tea"));
		}
		else if (PhaseClock > 10.0) { Fail(TEXT("could not fire a cup")); }
		break;
	case 18:
		if (SubStep == 0 && PickSatchelRow(TEXT("Herbal tea"))) { SubStep = 1; SubClock = 0.0; }
		else if (SubStep == 1 && SubClock > 0.6)
		{
			Check(SatchelCount(TEXT("Tea")) == CountBefore + 1, FString::Printf(TEXT("brewed herbal tea at the hearth (%d -> %d)"), CountBefore, SatchelCount(TEXT("Tea"))));
			Tap(EKeys::R);
		}
		else if (PhaseClock > 10.0) { Fail(TEXT("could not brew tea")); }
		break;
	case 19:   // drink it: U, the tea, Enter. Magic is set low as Enter goes in and read on the frame the tea is gone,
	           // because it also comes back by itself (8 a second; all at once in God Mode).
		if (SubStep == 0 && PhaseClock > 0.5)
		{
			if (Satchel->IsOpen()) { Fail(TEXT("R at the hearth did not close the satchel")); break; }
			CountBefore = SatchelCount(TEXT("Tea"));
			Tap(EKeys::U);
			SubStep = 1;
			SubClock = 0.0;
		}
		else if (SubStep == 1 && SubClock > 0.4 && PickSatchelRow(TEXT("Herbal tea")))
		{
			W->GetSpellbook()->SetMana(40.f);
			Number = FMath::Min(W->GetSpellbook()->GetMaxMana(), 40.f + W->GetSpellbook()->GetMaxMana() * 0.35f);
			SubStep = 2;
			SubClock = 0.0;
		}
		else if (SubStep == 2 && SatchelCount(TEXT("Tea")) < CountBefore)
		{
			const float Mana = W->GetSpellbook()->GetMana();
			Check(Mana >= Number - 1.f && SubClock < 0.3, FString::Printf(TEXT("drinking the tea gave back magic (40 -> %.0f within %.2f s, expected %.0f)"), Mana, SubClock, Number));
			Tap(EKeys::U);
		}
		else if (SubStep == 2 && SubClock > 2.0) { Fail(TEXT("the tea was not drunk")); }
		else if (PhaseClock > 10.0) { Fail(TEXT("could not drink the tea")); }
		break;
	case 20:   // back to the knowledge mode the world had
		if (static_cast<uint8>(Knowledge->GetMode()) == ModeBefore && PhaseClock > 0.4) { Note(FString::Printf(TEXT("knowledge mode back to %s"), UWWKnowledgeComponent::ModeName(Knowledge->GetMode()))); NextPhase(); }
		else if (static_cast<uint8>(Knowledge->GetMode()) != ModeBefore && Clock - LastTap > 0.35) { Tap(EKeys::K); LastTap = Clock; }
		if (PhaseClock > 5.0) { Fail(TEXT("K did not return to the first mode")); }
		break;
	case 21:
	{
		// What the next run must find: the picked flower, then every stack in the satchel.
		FString State = FString::Printf(TEXT("%d %d %.3f\n"), FlowerSpecies, FlowerIndex, FlowerPicked);
		for (const WWItems::FStack& S : Satchel->GetBag().Stacks)
		{
			State += FString::Printf(TEXT("%s %d\n"), ANSI_TO_TCHAR(S.Id.c_str()), S.Count);
		}
		FFileHelper::SaveStringToFile(State, *FPaths::Combine(Folder, GCraftState));
		Note(TEXT("satchel: ") + State.Replace(TEXT("\n"), TEXT("; ")));
		Tap(EKeys::Escape);
		NextPhase();
		break;
	}
	case 22:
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

void AWWPlaytest::TickCraftLoad(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	AWWGameMode* Mode = AWWGameMode::Get(this);
	if (!W || !Mode || !W->GetSatchel())
	{
		return;
	}
	SubClock += DeltaSeconds;
	switch (Phase)
	{
	case 0:
	{
		if (PhaseClock < CraftSettle())
		{
			return;
		}
		FString State;
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToString(State, *FPaths::Combine(Folder, GCraftState)))
		{
			Finish(false, TEXT("no craft_state.txt from the craft run"));
			return;
		}
		State.ParseIntoArrayLines(Lines);
		TArray<FString> Flower;
		if (Lines.Num() > 0)
		{
			Lines[0].ParseIntoArrayWS(Flower);
		}
		if (Lines.Num() < 2 || Flower.Num() < 3)
		{
			Finish(false, TEXT("craft_state.txt is incomplete"));
			return;
		}
		// Every stack, in the same order, with the same count.
		const std::vector<WWItems::FStack>& Stacks = W->GetSatchel()->GetBag().Stacks;
		bool bSame = static_cast<int32>(Stacks.size()) == Lines.Num() - 1;
		for (int32 I = 1; I < Lines.Num() && bSame; ++I)
		{
			TArray<FString> Parts;
			Lines[I].ParseIntoArrayWS(Parts);
			bSame = Parts.Num() == 2 && Parts[0] == ANSI_TO_TCHAR(Stacks[I - 1].Id.c_str()) && FCString::Atoi(*Parts[1]) == Stacks[I - 1].Count;
		}
		FString Have;
		for (const WWItems::FStack& S : Stacks) { Have += FString::Printf(TEXT("%s %d; "), ANSI_TO_TCHAR(S.Id.c_str()), S.Count); }
		Check(bSame, TEXT("the satchel came back exactly: ") + Have);
		FlowerSpecies = FCString::Atoi(*Flower[0]);
		FlowerIndex = FCString::Atoi(*Flower[1]);
		FlowerPicked = FCString::Atof(*Flower[2]);
		const FWWPlant* P = Mode->GetVegetation()->GetPlant(FlowerSpecies, FlowerIndex);
		Check(P && FMath::Abs(P->HarvestedAt - FlowerPicked) < 0.01f, FString::Printf(TEXT("the picked flower still remembers it was picked (hour %.2f, saved %.2f)"), P ? P->HarvestedAt : -1.f, FlowerPicked));
		if (P) { CraftAims = { Ground(P->Position) }; }
		break;
	}
	case 2:
		if (CraftAims.Num() == 0) { Finish(false, TEXT("no flower to look at")); break; }
		if (SubStep == 0)
		{
			if (!StandNear(CraftAims[0], 230.f, nullptr)) { Finish(false, TEXT("no place to stand by the flower")); break; }
			SubStep = 1;
			SubClock = 0.0;
		}
		else
		{
			AimAt(CraftAims[0], DeltaSeconds);
			if (SubClock > 1.5)
			{
				Check(W->GetAimPrompt().StartsWith(TEXT("Picked over")), FString::Printf(TEXT("after reloading the flower says '%s'"), *W->GetAimPrompt()));
			}
		}
		break;
	case 3:
		if (PhaseClock > 1.0)
		{
			Finish(Failures == 0, Failures == 0 ? TEXT("satchel and picked plants survived saving, quitting and restarting") : TEXT("something was lost"));
			NextPhase();
		}
		break;
	default:
		break;
	}
}
