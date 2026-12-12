// Arcane Realms: The Worldweaver
// The sculpting playtests (phase 4):
//   -WWPlaytestSet=sculpt      On a levelled yard, Shape the Land (1) is turned to its sixth mode, Sculpt (Tab five times),
//                              aimed at the ground and clicked: a block of stone rises. Holding the left button on its
//                              face carves a hollow into it, the right button adds a knob of stone to its side, the middle
//                              button turns smoothing on and the left button then rounds its top; the wheel makes the
//                              chisel bigger. A look round it, then save and quit (the block's checksum is written beside
//                              the run's folder).
//   -WWPlaytestSet=sculptload  After a restart: the block is back, sample for sample (the same checksum), solid to aim at.
#include "Game/WWPlaytest.h"

#include "ArcaneRealms.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "Game/WWGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Magic/WWSpellbookComponent.h"
#include "Magic/WWSpells.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Player/WWWizardCharacter.h"
#include "World/WWEnvironment.h"
#include "World/WWSculpture.h"
#include "World/WWTerrain.h"

namespace
{
	FVector GScSite = FVector::ZeroVector;
	TWeakObjectPtr<AWWSculpture> GScBlock;
	float GScVolume = 0.f;
	uint32 GScHash = 0;

	FString ScHashFile(const FString& Folder)
	{
		return FPaths::GetPath(Folder) / TEXT("sculpt_hash.txt");
	}
}

void AWWPlaytest::TickSculpt(float DeltaSeconds)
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
	auto Shape = [W]() { return Cast<UWWSpell_Terraform>(W->GetSpellbook() ? W->GetSpellbook()->GetSelectedSpell() : nullptr); };
	auto Said = [Mode]() { FString Text; Mode->GetActiveMessage(Text); return Text; };
	const float Half = W->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector& Site = GScSite;
	auto Place = [&](const FVector2D& Offset, float FacingYaw, float Pitch = -8.f)
	{
		const FVector2D At = FVector2D(Site) + Offset;
		W->SetActorLocation(FVector(At, Mode->GetTerrain()->GetHeightAt(At.X, At.Y) + Half + 6.f), false, nullptr, ETeleportType::TeleportPhysics);
		W->GetCharacterMovement()->StopMovementImmediately();
		W->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		PC->SetControlRotation(FRotator(Pitch, FacingYaw, 0.f));
	};
	AWWSculpture* Block = GScBlock.Get();
	// A point on the block, in its own frame (+X faces where the wizard stood when it was raised).
	auto On = [Block](float X, float Y, float Z) { return Block ? Block->GetActorTransform().TransformPosition(FVector(X, Y, Z)) : FVector::ZeroVector; };
	// Holds a mouse button on a point of the block for Seconds, then lets go; true when done.
	auto Work = [&](const FVector& Point, const FKey& Button, double Seconds) -> bool
	{
		const float Miss = AimAt(Point, DeltaSeconds);
		if (SubClock < 1.0)
		{
			return false;
		}
		if (!bWalkHeld && Miss < 25.f)
		{
			Hold(Button);
			bWalkHeld = true;
			Number = static_cast<float>(SubClock);
		}
		if (bWalkHeld && SubClock - Number > Seconds)
		{
			Let(Button);
			bWalkHeld = false;
			return true;
		}
		return false;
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
		if (!MakeYard(1500.f, GScSite, Spread))
		{
			Fail(TEXT("no dry, open yard to sculpt in"));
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
		Note(FString::Printf(TEXT("yard at (%.0f, %.0f), levelled at %.0f cm; hour %.1f"), GScSite.X, GScSite.Y, GScSite.Z, Hour));
		NextPhase();
		break;
	}
	case 1:   // Sculpt mode; a block of stone raised from the ground
		if (SubStep == 0)
		{
			Place(FVector2D(-450.f, 0.f), 0.f);
			Tap(EKeys::One);
			Step(1);
		}
		else if (SubStep >= 1 && SubStep <= 5 && SubClock > 0.35)
		{
			Tap(EKeys::Tab);
			Step(SubStep + 1);
		}
		else if (SubStep == 6 && SubClock > 0.5)
		{
			if (!Shape() || !Shape()->IsSculpting())
			{
				Fail(FString::Printf(TEXT("1 then Tab five times did not reach the Sculpt mode (%s)"), Shape() ? *Shape()->GetStatusText() : TEXT("no Shape the Land")));
				break;
			}
			Note(FString::Printf(TEXT("status: %s"), *Shape()->GetStatusText()));
			Step(7);
		}
		else if (SubStep == 7)
		{
			const float Miss = AimAt(Site, DeltaSeconds);
			if (Miss < 30.f && SubClock > 1.2)
			{
				Tap(EKeys::LeftMouseButton);
				Step(8);
			}
			else if (SubClock > 8.0) { Fail(FString::Printf(TEXT("could not aim at the yard (%.0f cm off)"), Miss)); }
		}
		else if (SubStep == 8 && SubClock > 1.0)
		{
			int32 Count = 0;
			for (TActorIterator<AWWSculpture> It(GetWorld()); It; ++It) { ++Count; GScBlock = *It; }
			Block = GScBlock.Get();
			GScVolume = Block ? Block->GetVolume() : 0.f;
			const float Off = Block ? FVector::Dist2D(Block->GetActorLocation(), Site) : -1.f;
			const float Want = 150.f * 150.f * 180.f;
			Check(Count == 1 && Block && Off < 60.f && FMath::Abs(GScVolume - Want) < 0.12f * Want && Block->GetTriangleCount() > 500 && Said().Contains(TEXT("block of stone")),
				FString::Printf(TEXT("Sculpt (1, Tab x5) raises a block of stone where the wizard looks (%.0f cm from the aim): %.2f cubic metres, %d triangles"),
					Off, GScVolume / 1e6f, Block ? Block->GetTriangleCount() : 0));
		}
		break;
	case 2:   // carve a hollow into its face
	{
		if (!Block) { Fail(TEXT("the block is gone")); break; }
		const FVector Face = On(75.f, 0.f, 120.f);
		if (Work(Face, EKeys::LeftMouseButton, 2.0))
		{
			const float Now = Block->GetVolume();
			const float Inside = Block->StoneAt(On(65.f, 0.f, 120.f));
			Check(GScVolume - Now > 15000.f && Inside < 0.5f,
				FString::Printf(TEXT("holding the left button on its face carves a hollow: %.0f litres of stone gone, the face 10 cm in is open (%.2f)"), (GScVolume - Now) / 1000.f, Inside));
			GScVolume = Now;
		}
		else if (SubClock > 10.0) { Let(EKeys::LeftMouseButton); bWalkHeld = false; Fail(TEXT("could not aim at the block's face to carve")); }
		break;
	}
	case 3:   // add a knob of stone to its side
	{
		if (!Block) { Fail(TEXT("the block is gone")); break; }
		const FVector Side = On(75.f, -45.f, 50.f);
		if (Work(Side, EKeys::RightMouseButton, 1.5))
		{
			const float Now = Block->GetVolume();
			const float Out = Block->StoneAt(On(85.f, -45.f, 50.f));
			Check(Now - GScVolume > 5000.f && Out > 0.5f,
				FString::Printf(TEXT("holding the right button adds a knob of stone: %.0f litres more, stone now 10 cm out from the old face (%.2f)"), (Now - GScVolume) / 1000.f, Out));
			GScVolume = Now;
		}
		else if (SubClock > 10.0) { Let(EKeys::RightMouseButton); bWalkHeld = false; Fail(TEXT("could not aim at the block's side to add stone")); }
		break;
	}
	case 4:   // smoothing on (MMB), round its top
	{
		if (!Block) { Fail(TEXT("the block is gone")); break; }
		if (SubStep == 0)
		{
			Tap(EKeys::MiddleMouseButton);
			GScHash = Block->GetHash();
			Step(1);
		}
		else if (SubStep == 1)
		{
			if (Work(On(72.f, 30.f, 176.f), EKeys::LeftMouseButton, 2.0))
			{
				const float Now = Block->GetVolume();
				const bool bSmooth = Shape() && Shape()->IsSmoothing();
				Check(bSmooth && Block->GetHash() != GScHash && FMath::Abs(Now - GScVolume) < 0.1f * GScVolume,
					FString::Printf(TEXT("the middle button turns smoothing on, and the left button then rounds the block's top edge (its stone changes, %.1f%% of its volume)"),
						100.f * (Now - GScVolume) / FMath::Max(1.f, GScVolume)));
				GScVolume = Now;
				Tap(EKeys::MiddleMouseButton);
			}
			else if (SubClock > 10.0) { Let(EKeys::LeftMouseButton); bWalkHeld = false; Fail(TEXT("could not aim at the block's top to smooth")); }
		}
		break;
	}
	case 5:   // a bigger chisel (wheel up twice)
		if (SubStep == 0)
		{
			Number = Shape() ? Shape()->GetChiselRadius() : 0.f;
			Tap(EKeys::MouseScrollUp);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.3)
		{
			Tap(EKeys::MouseScrollUp);
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 0.5)
		{
			const float Now = Shape() ? Shape()->GetChiselRadius() : 0.f;
			Check(Shape() && !Shape()->IsSmoothing() && Now > Number * 1.5f,
				FString::Printf(TEXT("the wheel makes the chisel bigger (%.0f to %.0f cm); smoothing is off again"), Number, Now));
		}
		break;
	case 6:   // a look round it
		if (!Block) { Fail(TEXT("the block is gone")); break; }
		if (SubStep == 0)
		{
			Place(FVector2D(-330.f, -260.f), 38.f);
			Step(1);
		}
		else if (SubStep == 1)
		{
			AimAt(On(0.f, 0.f, 110.f), DeltaSeconds);
			if (SubClock > 2.5) { Place(FVector2D(-120.f, -420.f), 75.f); Step(2); }
		}
		else if (SubStep == 2)
		{
			AimAt(On(0.f, 0.f, 110.f), DeltaSeconds);
			if (SubClock > 2.5)
			{
				Check(Block->GetTriangleCount() > 500, FString::Printf(TEXT("a look round the carved block (%d triangles)"), Block->GetTriangleCount()));
			}
		}
		break;
	case 7:
		if (Block)
		{
			FFileHelper::SaveStringToFile(FString::Printf(TEXT("%u"), Block->GetHash()), *ScHashFile(Folder));
			Note(FString::Printf(TEXT("block checksum %u written to %s"), Block->GetHash(), *ScHashFile(Folder)));
		}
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

void AWWPlaytest::TickSculptLoad(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	if (!W)
	{
		return;
	}
	switch (Phase)
	{
	case 0:
		if (PhaseClock > 6.0)
		{
			NextPhase();
		}
		break;
	case 1:
	{
		int32 Count = 0;
		AWWSculpture* Block = nullptr;
		for (TActorIterator<AWWSculpture> It(GetWorld()); It; ++It) { ++Count; Block = *It; }
		FString Text;
		const bool bRead = FFileHelper::LoadFileToString(Text, *ScHashFile(Folder));
		const uint32 Want = bRead ? static_cast<uint32>(FCString::Strtoui64(*Text, nullptr, 10)) : 0;
		// Solid to aim at: a ray at its middle from the side meets it.
		bool bSolid = false;
		if (Block)
		{
			FHitResult Hit;
			FCollisionQueryParams Query(FName(TEXT("PlaytestScLoad")), false, W);
			const FVector Mid = Block->GetActorTransform().TransformPosition(FVector(0.f, 0.f, 100.f));
			bSolid = GetWorld()->LineTraceSingleByChannel(Hit, Mid + FVector(0.f, 600.f, 0.f), Mid, ECC_Visibility, Query) && Hit.GetActor() == Block;
		}
		Check(Count == 1 && Block && bRead && Block->GetHash() == Want && Block->GetTriangleCount() > 500 && bSolid,
			FString::Printf(TEXT("after a restart the carved block is back sample for sample (checksum %u, saved %u), %d triangles, solid to aim at"),
				Block ? Block->GetHash() : 0u, Want, Block ? Block->GetTriangleCount() : 0));
		break;
	}
	case 2:
		Finish(Failures == 0, Failures == 0 ? FString::Printf(TEXT("%d checks passed"), Passed) : FString::Printf(TEXT("%d check(s) failed"), Failures));
		break;
	default:
		break;
	}
}
