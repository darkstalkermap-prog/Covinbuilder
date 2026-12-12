// Arcane Realms: The Worldweaver
#include "Magic/WWSpells.h"
#include "Magic/WWSpellbookComponent.h"

#include "Audio/WWAudioDirector.h"
#include "Building/WWBuildCatalog.h"
#include "Building/WWBuildPiece.h"
#include "Building/WWMechanismSubsystem.h"
#include "Game/WWGameMode.h"
#include "Knowledge/WWKnowledgeComponent.h"
#include "Player/WWWizardCharacter.h"
#include "Puzzle/WWPuzzle.h"
#include "Puzzle/WWPuzzleManager.h"
#include "World/WWTerrain.h"
#include "World/WWUnderground.h"
#include "World/WWSculpture.h"
#include "Core/WWDelve.h"
#include "World/WWVegetationManager.h"

namespace
{
	const float GSpellReach = 12000.f;
	const float GBuildReach = 4000.f;

	bool AimWithin(const FWWSpellContext& Context, float Reach)
	{
		return Context.bHasAim && FVector::Dist(Context.ViewLocation, Context.Aim.ImpactPoint) <= Reach;
	}

	int32 WrapIndex(int32 Index, int32 Count)
	{
		return Count > 0 ? ((Index % Count) + Count) % Count : 0;
	}

	const TCHAR* BrushName(EWWTerrainBrush Brush)
	{
		switch (Brush)
		{
		case EWWTerrainBrush::Raise:   return TEXT("Raise");
		case EWWTerrainBrush::Lower:   return TEXT("Lower");
		case EWWTerrainBrush::Flatten: return TEXT("Flatten");
		default:                       return TEXT("Smooth");
		}
	}
}

// ------------------------------------------------------------------ Terraform

UWWSpell_Terraform::UWWSpell_Terraform()
{
	DisplayName = TEXT("Shape the Land");
	School = EWWMagicSchool::Earth;
	Color = FLinearColor(1.f, 0.62f, 0.2f);
}

void UWWSpell_Terraform::TickSpell(float DeltaSeconds, const FWWSpellContext& Context)
{
	const FWWSpellInput& In = Context.Input;
	if (In.bNextMode || In.bPrevMode)
	{
		// Raise, Lower, Flatten, Smooth, then Delve and Sculpt.
		const int32 Was = bDelve ? 4 : (bSculpt ? 5 : static_cast<int32>(Mode));
		const int32 Index = WrapIndex(Was + (In.bNextMode ? 1 : 0) - (In.bPrevMode ? 1 : 0), 6);
		bDelve = Index == 4;
		bSculpt = Index == 5;
		if (Index < 4)
		{
			Mode = static_cast<EWWTerrainBrush>(Index);
		}
	}
	if (bSculpt)
	{
		bCasting = false;
		TickSculpt(DeltaSeconds, Context);
		return;
	}
	if (bDelve)
	{
		if (bCasting)
		{
			bCasting = false;
		}
		Accumulator = 0.f;
		TickDelve(Context);
		return;
	}
	Radius = FMath::Clamp(Radius * (1.f + 0.12f * In.Wheel), 200.f, 6000.f);

	const bool bAiming = Context.Terrain && AimWithin(Context, GSpellReach);
	const bool bWantsCast = bAiming && (In.bPrimaryDown || In.bSecondaryDown);
	if (bCasting && !bWantsCast)
	{
		// Residual: the ground settles where the magic let go.
		bCasting = false;
		if (Context.Audio) { Context.Audio->PlayAt(TEXT("Spell.Terraform.Release"), LastCenter); }
	}
	if (!bAiming)
	{
		Accumulator = 0.f;
		return;
	}

	const FVector Center = Context.Aim.ImpactPoint;
	// The land over a delved room is held up by the room's stone: reshaping it would open the room or bury its stair.
	const AWWUnderground* Underground = AWWUnderground::Get(Context.World);
	const bool bOverRoom = Underground && Underground->FindUnderBrush(Center, Radius * 0.85f) != INDEX_NONE;
	DrawGroundRing(Context, Center, Radius, bOverRoom ? FLinearColor(1.f, 0.15f, 0.1f) : Color);
	if (bOverRoom)
	{
		if ((In.bPrimaryPressed || In.bSecondaryPressed) && Context.GameMode)
		{
			Context.GameMode->ShowMessage(TEXT("The land over a delved room is held by its stone. Fill the room in first (Delve mode, right button), or work the ground beside it."), 4.f);
			if (Context.Audio) { Context.Audio->PlayAt(TEXT("Spell.Fizzle"), Center); }
		}
		if (bCasting)
		{
			bCasting = false;
			if (Context.Audio) { Context.Audio->PlayAt(TEXT("Spell.Terraform.Release"), LastCenter); }
		}
		Accumulator = 0.f;
		return;
	}

	if (In.bPrimaryPressed || In.bSecondaryPressed)
	{
		FlattenTarget = Context.Terrain->GetHeightAt(Center.X, Center.Y);
	}
	if (!bWantsCast)
	{
		Accumulator = 0.f;
		return;
	}
	if (bCasting && Context.Audio)
	{
		// Sustain: grinding earth at the brush, with a sub-bass rumble that grows with the size of the working.
		Context.Audio->SustainLoop(TEXT("Spell.Terraform"), TEXT("Spell.Terraform.Loop"), Center, 1.f);
		Context.Audio->SustainLoop(TEXT("Spell.Terraform.Sub"), TEXT("Spell.Terraform.Rumble"), Center, FMath::SmoothStep(500.f, 3500.f, Radius));
	}

	// Apply at a fixed cadence so chunk rebuilds stay affordable.
	Accumulator += DeltaSeconds;
	if (Accumulator < 1.f / 30.f)
	{
		return;
	}
	const float Step = FMath::Min(Accumulator, 0.1f);
	Accumulator = 0.f;

	if (!Spend(12.f * Step))
	{
		// Out of mana: the working collapses.
		if (bCasting)
		{
			bCasting = false;
			if (Context.Audio) { Context.Audio->PlayAt(TEXT("Spell.Fizzle"), Context.ViewLocation); }
		}
		return;
	}
	if (!bCasting)
	{
		bCasting = true;
		if (Context.Audio) { Context.Audio->PlayAt(TEXT("Spell.Terraform.Cast"), Center); }
	}
	LastCenter = Center;

	// The secondary button casts the opposite of the selected mode.
	EWWTerrainBrush Brush = Mode;
	if (!In.bPrimaryDown)
	{
		switch (Mode)
		{
		case EWWTerrainBrush::Raise:   Brush = EWWTerrainBrush::Lower; break;
		case EWWTerrainBrush::Lower:   Brush = EWWTerrainBrush::Raise; break;
		case EWWTerrainBrush::Flatten: Brush = EWWTerrainBrush::Smooth; break;
		default:                       Brush = EWWTerrainBrush::Flatten; break;
		}
	}

	float Strength = 0.f;
	switch (Brush)
	{
	case EWWTerrainBrush::Raise:
	// Raise and dig scale with the brush: the centre moves 13 % of the radius a second, so the
	// slopes steepen at the same pace whatever the size (a few seconds: a rounded hill or a pond;
	// hold on for crags and gorges). A fixed 750 cm/s raised a 33 m needle in 4 s on a 9 m brush.
	case EWWTerrainBrush::Lower:   Strength = 0.13f * Radius * Step; break;
	case EWWTerrainBrush::Flatten: Strength = FMath::Min(1.f, 5.f * Step); break;
	default:                       Strength = FMath::Min(1.f, 8.f * Step); break;
	}

	Context.Terrain->ApplyBrush(Brush, Center, Radius, Strength, FlattenTarget);
	if (Context.Caster)
	{
		Context.Caster->SetCastGlow(Center + FVector(0.f, 0.f, 200.f), Color);
	}
}

void UWWSpell_Terraform::TickDelve(const FWWSpellContext& Context)
{
	const FWWSpellInput& In = Context.Input;
	if (In.Wheel > 0.f) { RoomSize = FMath::Min(RoomSize + 1, WWDelve::SizeCount - 1); }
	if (In.Wheel < 0.f) { RoomSize = FMath::Max(RoomSize - 1, 0); }
	AWWUnderground* Underground = AWWUnderground::Get(Context.World);
	if (!Underground || !Context.Terrain || !AimWithin(Context, GBuildReach))
	{
		DelveNote = TEXT("aim at the ground");
		return;
	}
	const FVector Aim = Context.Aim.ImpactPoint;
	const FVector From = Context.Caster ? Context.Caster->GetActorLocation() : Context.ViewLocation;
	// The stair leads away from the wizard: they stand at its head.
	const float Facing = FMath::RadiansToDegrees(FMath::Atan2(Aim.Y - From.Y, Aim.X - From.X));
	const int32 Existing = Underground->FindNear(Aim, 900.f);
	FWWChamber Room;
	const EWWDelveResult Result = Underground->Plan(Aim, Facing, RoomSize, Room);

	// The room's outline on the ground: the spell's colour where it can be delved, red where not, amber over a
	// room already made (which the right button fills in).
	const FWWChamber* Shown = &Room;
	FLinearColor Mark = Result == EWWDelveResult::Ok ? Color : FLinearColor(1.f, 0.15f, 0.1f);
	if (Existing != INDEX_NONE && Underground->GetChambers().IsValidIndex(Existing))
	{
		Shown = &Underground->GetChambers()[Existing];
		Mark = FLinearColor(1.f, 0.7f, 0.15f);
	}
	TArray<FVector2D> Corners;
	AWWUnderground::Outline(*Shown, Corners);
	for (int32 Loop = 0; Loop < 2; ++Loop)
	{
		for (int32 K = 0; K < 4; ++K)
		{
			const FVector2D A = Corners[Loop * 4 + K], B = Corners[Loop * 4 + (K + 1) % 4];
			const int32 Pieces = FMath::Max(1, FMath::CeilToInt32(FVector2D::Distance(A, B) / 100.f));
			FVector Previous = FVector::ZeroVector;
			for (int32 I = 0; I <= Pieces; ++I)
			{
				const FVector2D P = FMath::Lerp(A, B, static_cast<float>(I) / Pieces);
				const FVector Point(P.X, P.Y, FMath::Max(Context.Terrain->GetHeightAt(P.X, P.Y), Context.Terrain->GetWaterLevel()) + 15.f);
				if (I > 0)
				{
					DrawAimLine(Context.World, Previous, Point, Mark, 6.f);
				}
				Previous = Point;
			}
		}
	}
	DelveNote = Existing != INDEX_NONE ? FString(TEXT("RMB fills in this room"))
		: (Result == EWWDelveResult::Ok ? FString::Printf(TEXT("%.1f m down"), (Room.Top - Room.Floor) / 100.f) : AWWUnderground::Explain(Result));

	auto Say = [&Context](const FString& Text) { if (Context.GameMode) { Context.GameMode->ShowMessage(Text, 5.f); } };
	if (In.bPrimaryPressed)
	{
		if (Result != EWWDelveResult::Ok)
		{
			Say(AWWUnderground::Explain(Result));
			if (Context.Audio) { Context.Audio->PlayAt(TEXT("Spell.Fizzle"), Aim); }
		}
		else if (!Spend(40.f))
		{
			Say(TEXT("Not enough mana to delve a room."));
			if (Context.Audio) { Context.Audio->PlayAt(TEXT("Spell.Fizzle"), Aim); }
		}
		else
		{
			FString Message;
			Underground->Delve(Aim, Facing, RoomSize, Message);
			Say(Message);
			if (Context.Audio)
			{
				Context.Audio->PlayAt(TEXT("Spell.Terraform.Cast"), Aim);
				Context.Audio->PlayAt(TEXT("Spell.Terraform.Release"), Aim);
			}
			if (Context.Caster) { Context.Caster->SetCastGlow(Aim + FVector(0.f, 0.f, 200.f), Color); }
		}
	}
	else if (In.bSecondaryPressed)
	{
		FString Message;
		if (Existing == INDEX_NONE)
		{
			Message = TEXT("There is no delved room here to fill in.");
		}
		else if (Context.Caster && Underground->FindAt(Context.Caster->GetActorLocation(), 100.f) == Existing)
		{
			Message = TEXT("Step out of the room before filling it in.");
		}
		else
		{
			Underground->FillIn(Existing, Message);
			if (Context.Audio) { Context.Audio->PlayAt(TEXT("Spell.Terraform.Release"), Aim); }
		}
		Say(Message);
	}
}

void UWWSpell_Terraform::TickSculpt(float DeltaSeconds, const FWWSpellContext& Context)
{
	const FWWSpellInput& In = Context.Input;
	if (In.Wheel != 0.f)
	{
		Chisel = FMath::Clamp(Chisel * (In.Wheel > 0.f ? 1.25f : 0.8f), 10.f, 80.f);
	}
	if (In.bTertiaryPressed)
	{
		bSmoothTool = !bSmoothTool;
	}
	auto Say = [&Context](const FString& Text, float Seconds) { if (Context.GameMode) { Context.GameMode->ShowMessage(Text, Seconds); } };
	if (!Context.bHasAim || FVector::Dist(Context.ViewLocation, Context.Aim.ImpactPoint) > 2500.f)
	{
		Accumulator = 0.f;
		return;
	}
	const FVector Hit = Context.Aim.ImpactPoint;
	const FVector Normal = Context.Aim.ImpactNormal;
	AWWSculpture* Block = Cast<AWWSculpture>(Context.Aim.GetActor());
	if (!Block)
	{
		// On open ground (or a floor): a ring the size of a block, and the left button raises one.
		Accumulator = 0.f;
		const bool bLevel = Normal.Z > 0.7f;
		DrawGroundRing(Context, Hit, 110.f, bLevel ? Color : FLinearColor(1.f, 0.15f, 0.1f));
		if (In.bPrimaryPressed)
		{
			if (!bLevel)
			{
				Say(TEXT("A block of stone needs level ground to stand on."), 3.f);
			}
			else if (!Spend(15.f))
			{
				Say(TEXT("Not enough mana to raise a block of stone."), 3.f);
			}
			else
			{
				const FVector From = Context.Caster ? Context.Caster->GetActorLocation() : Context.ViewLocation;
				const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(From.Y - Hit.Y, From.X - Hit.X));
				AWWSculpture::Raise(Context.World, Hit - FVector(0.f, 0.f, 10.f), Yaw);
				Say(TEXT("A block of stone rises. Carve it with the left button, add stone with the right, middle button to smooth; the wheel sizes the chisel."), 6.f);
				if (Context.Audio) { Context.Audio->PlayAt(TEXT("Spell.Terraform.Cast"), Hit); }
				if (Context.Caster) { Context.Caster->SetCastGlow(Hit + FVector(0.f, 0.f, 120.f), Color); }
			}
		}
		return;
	}

	// On a block: the chisel's ring round the aimed point, square to the surface.
	{
		const FVector U = FVector::CrossProduct(Normal, FMath::Abs(Normal.Z) < 0.9f ? FVector::UpVector : FVector::ForwardVector).GetSafeNormal();
		const FVector V = FVector::CrossProduct(Normal, U);
		const FLinearColor Ring = bSmoothTool ? FLinearColor(0.5f, 0.85f, 1.f) : Color;
		FVector Previous = FVector::ZeroVector;
		for (int32 I = 0; I <= 24; ++I)
		{
			const float A = 2.f * PI * I / 24.f;
			const FVector P = Hit + Normal * 2.f + (U * FMath::Cos(A) + V * FMath::Sin(A)) * Chisel;
			if (I > 0) { DrawAimLine(Context.World, Previous, P, Ring, 2.f); }
			Previous = P;
		}
	}
	const bool bWorking = In.bPrimaryDown || In.bSecondaryDown;
	if (!bWorking)
	{
		Accumulator = 0.f;
		return;
	}
	if (Context.Audio)
	{
		Context.Audio->SustainLoop(TEXT("Spell.Sculpt"), TEXT("Spell.Terraform.Loop"), Hit, 0.45f);
	}
	// Strokes at a steady pace, so the stone goes at the same speed whatever the frame rate.
	Accumulator += DeltaSeconds;
	if (Accumulator < 1.f / 15.f)
	{
		return;
	}
	const float Step = FMath::Min(Accumulator, 0.2f);
	Accumulator = 0.f;
	if (!Spend(3.f * Step))
	{
		return;
	}
	WWSculpt::EBrush Brush = WWSculpt::EBrush::Smooth;
	FVector At = Hit;
	if (!bSmoothTool)
	{
		const bool bCarve = In.bPrimaryDown;
		Brush = bCarve ? WWSculpt::EBrush::Carve : WWSculpt::EBrush::Add;
		// Carve a little into the stone, add a little out from it.
		At = Hit + Normal * (bCarve ? -0.25f : 0.25f) * Chisel;
	}
	Block->Stroke(Brush, At, Chisel, FMath::Min(1.f, 5.f * Step));
	if (Context.Caster)
	{
		Context.Caster->SetCastGlow(Hit, bSmoothTool ? FLinearColor(0.5f, 0.85f, 1.f) : Color);
	}
	if (Block->IsEmpty())
	{
		Block->Destroy();
		Say(TEXT("The last of the stone is carved away."), 3.f);
	}
}

FString UWWSpell_Terraform::GetStatusText() const
{
	if (bSculpt)
	{
		return FString::Printf(TEXT("Sculpt   chisel %.0f cm   %s"), Chisel, bSmoothTool ? TEXT("smoothing (MMB to carve)") : TEXT("carve / add (MMB to smooth)"));
	}
	if (bDelve)
	{
		return FString::Printf(TEXT("Delve   %s room (%.0f m)   %s"), ANSI_TO_TCHAR(WWDelve::SizeName(RoomSize)), WWDelve::Side(RoomSize) / 100.f, *DelveNote);
	}
	return FString::Printf(TEXT("%s   radius %.0f m"), BrushName(Mode), Radius / 100.f);
}

FString UWWSpell_Terraform::GetHelpText() const
{
	if (bSculpt)
	{
		return TEXT("On the ground LMB raises a block of stone   On a block: LMB carve   RMB add   MMB smoothing   Wheel chisel size   Tab mode");
	}
	if (bDelve)
	{
		return TEXT("LMB delve a room (the stair leads away from you)   RMB fill a room in   Wheel room size   Tab mode");
	}
	return TEXT("LMB cast   RMB reverse   Wheel radius   Tab mode (then Delve: rooms underground, Sculpt: blocks of stone)");
}

// --------------------------------------------------------------------- Growth

UWWSpell_Growth::UWWSpell_Growth()
{
	DisplayName = TEXT("Verdant Growth");
	School = EWWMagicSchool::Nature;
	Color = FLinearColor(0.3f, 1.f, 0.35f);
	Rng.Initialize(20240917);
}

void UWWSpell_Growth::TickSpell(float DeltaSeconds, const FWWSpellContext& Context)
{
	const FWWSpellInput& In = Context.Input;
	Radius = FMath::Clamp(Radius * (1.f + 0.12f * In.Wheel), 200.f, 5000.f);
	const int32 Options = AWWVegetationManager::NumSpecies() + 1;
	if (In.bNextMode) { Species = WrapIndex(Species + 1 + 1, Options) - 1; }
	if (In.bPrevMode) { Species = WrapIndex(Species + 1 - 1, Options) - 1; }

	const bool bAiming = Context.Vegetation && AimWithin(Context, GSpellReach);
	if (bCasting && !(bAiming && In.bPrimaryDown))
	{
		bCasting = false;
		if (Context.Audio) { Context.Audio->PlayAt(TEXT("Spell.Growth.Release"), LastCenter); }
	}
	if (!bAiming)
	{
		return;
	}

	const FVector Center = Context.Aim.ImpactPoint;
	DrawGroundRing(Context, Center, Radius, In.bSecondaryDown ? FLinearColor(1.f, 0.3f, 0.2f) : Color);

	if (In.bSecondaryPressed)
	{
		if (Spend(5.f))
		{
			const int32 Removed = Context.Vegetation->RemovePlants(Center, Radius);
			if (Removed > 0 && Context.Audio) { Context.Audio->PlayAt(TEXT("Spell.Growth.Clear"), Center, FMath::Clamp(0.5f + Removed / 60.f, 0.5f, 1.3f)); }
		}
		return;
	}
	if (!In.bPrimaryDown)
	{
		Accumulator = 0.f;
		return;
	}
	if (bCasting && Context.Audio)
	{
		Context.Audio->SustainLoop(TEXT("Spell.Growth"), TEXT("Spell.Growth.Loop"), Center, 1.f, 0.4f);
	}

	Accumulator += DeltaSeconds;
	if (Accumulator < 0.1f)
	{
		return;
	}
	const float Step = FMath::Min(Accumulator, 0.25f);
	Accumulator = 0.f;

	if (!Spend(10.f * Step))
	{
		return;
	}
	if (!bCasting)
	{
		bCasting = true;
		if (Context.Audio) { Context.Audio->PlayAt(TEXT("Spell.Growth.Cast"), Center); }
	}
	LastCenter = Center;

	// Seed in proportion to the area, then pour life into everything inside the circle.
	const float Area = PI * FMath::Square(Radius / 100.f);
	const int32 Attempts = FMath::Clamp(FMath::RoundToInt(Area * 0.012f * Step * 10.f), 1, 60);
	Context.Vegetation->SeedPlants(Center, Radius, Attempts, Species, Rng);
	Context.Vegetation->AccelerateGrowth(Center, Radius, Step / 4.f);
	if (Context.Caster)
	{
		Context.Caster->SetCastGlow(Center + FVector(0.f, 0.f, 250.f), Color);
	}
}

FString UWWSpell_Growth::GetStatusText() const
{
	const TCHAR* Name = Species < 0 ? TEXT("Mixed forest") : AWWVegetationManager::GetSpeciesDef(Species).Name;
	return FString::Printf(TEXT("%s   radius %.0f m"), Name, Radius / 100.f);
}

FString UWWSpell_Growth::GetHelpText() const
{
	return TEXT("Hold LMB grow   RMB clear vegetation   Wheel radius   Tab species");
}

// -------------------------------------------------------------------- Conjure

UWWSpell_Conjure::UWWSpell_Conjure()
{
	DisplayName = TEXT("Conjure");
	School = EWWMagicSchool::Creation;
	Color = FLinearColor(0.35f, 0.75f, 1.f);
}

void UWWSpell_Conjure::OnDeselected()
{
	DestroyGhost();
}

void UWWSpell_Conjure::SetPieceIndex(int32 Index)
{
	if (FWWBuildCatalog::Pieces().IsValidIndex(Index) && Index != PieceIndex)
	{
		PieceIndex = Index;
		DestroyGhost();
	}
}

void UWWSpell_Conjure::DestroyGhost()
{
	if (AWWBuildPiece* Piece = Ghost.Get())
	{
		Piece->Destroy();
	}
	Ghost.Reset();
}

void UWWSpell_Conjure::TickSpell(float DeltaSeconds, const FWWSpellContext& Context)
{
	const FWWSpellInput& In = Context.Input;
	const TArray<FWWPieceDef>& Catalog = FWWBuildCatalog::Pieces();
	if (Catalog.Num() == 0 || !Context.World)
	{
		return;
	}

	const int32 PreviousIndex = PieceIndex;
	if (In.bNextMode || In.Wheel < 0.f) { PieceIndex = WrapIndex(PieceIndex + 1, Catalog.Num()); }
	if (In.bPrevMode || In.Wheel > 0.f) { PieceIndex = WrapIndex(PieceIndex - 1, Catalog.Num()); }
	PieceIndex = WrapIndex(PieceIndex, Catalog.Num());
	if (In.bToggleSnap) { bSnap = !bSnap; }
	Yaw = FMath::Fmod(Yaw + In.Rotate * 90.f * DeltaSeconds, 360.f);
	PieceScale = FMath::Clamp(PieceScale * (1.f + In.Scale * 0.8f * DeltaSeconds), 0.25f, 6.f);

	AWWBuildPiece* AimedPiece = Context.bHasAim ? Cast<AWWBuildPiece>(Context.Aim.GetActor()) : nullptr;
	if (AimedPiece && AimedPiece->IsGhost())
	{
		AimedPiece = nullptr;
	}

	// Editing what already exists.
	if (AimedPiece && AimWithin(Context, GBuildReach))
	{
		if (In.bSecondaryPressed && AWWPuzzleManager::IsPuzzlePiece(AimedPiece))
		{
			if (Context.GameMode) { Context.GameMode->ShowMessage(TEXT("This belongs to something older. It will not be unmade."), 3.f); }
		}
		else if (In.bSecondaryPressed)
		{
			if (Context.Audio) { Context.Audio->PlayAt(TEXT("Spell.Conjure.Dismiss"), AimedPiece->GetActorLocation()); }
			AimedPiece->Destroy();
			AimedPiece = nullptr;
		}
		else if (In.bTertiaryPressed)
		{
			AimedPiece->CyclePrimaryColor();
		}
	}

	if (!AimWithin(Context, GBuildReach))
	{
		DestroyGhost();
		return;
	}

	// Work out where the new piece would go.
	FVector Location = Context.Aim.ImpactPoint;
	float FinalYaw = Yaw;
	if (bSnap)
	{
		FinalYaw = FMath::GridSnap(Yaw, 15.f);
		if (AimedPiece)
		{
			// Snap in the local frame of the piece being aimed at, so walls and
			// floors line up with what is already built without any world grid.
			const float BaseYaw = AimedPiece->GetActorRotation().Yaw;
			const FTransform Frame(FRotator(0.f, BaseYaw, 0.f), AimedPiece->GetActorLocation());
			FVector Local = Frame.InverseTransformPosition(Location);
			Local.X = FMath::GridSnap(Local.X, 50.0);
			Local.Y = FMath::GridSnap(Local.Y, 50.0);
			Local.Z = FMath::GridSnap(Local.Z, 10.0);
			Location = Frame.TransformPosition(Local);
			FinalYaw += BaseYaw;
		}
	}
	FTransform Target(FRotator(0.f, FinalYaw, 0.f), Location, FVector(PieceScale));
	// A door aimed at a Doorway Wall hangs in its opening.
	if (Catalog[PieceIndex].bFitsDoorway && AimedPiece && AimedPiece->GetDefId() == FName(TEXT("WallDoor")))
	{
		Target = AimedPiece->GetActorTransform();
		Location = Target.GetLocation();
	}

	// Keep the preview in sync with the selection.
	const FName WantedId = Catalog[PieceIndex].Id;
	if (Ghost.IsValid() && (PreviousIndex != PieceIndex || Ghost->GetDefId() != WantedId))
	{
		DestroyGhost();
	}
	if (!Ghost.IsValid())
	{
		Ghost = FWWBuildCatalog::SpawnPiece(Context.World, WantedId, Target, true);
	}
	if (AWWBuildPiece* Preview = Ghost.Get())
	{
		Preview->SetActorTransform(Target);
	}

	if (In.bPrimaryPressed)
	{
		if (!Spend(4.f))
		{
			if (Context.Audio) { Context.Audio->PlayAt(TEXT("Spell.Fizzle"), Context.ViewLocation); }
		}
		else
		{
			FWWBuildCatalog::SpawnPiece(Context.World, WantedId, Target, false);
			if (Context.Audio)
			{
				// The conjuring itself, then the weight of the material arriving.
				Context.Audio->PlayAt(TEXT("Spell.Conjure.Place"), Location);
				Context.Audio->PlayDelayedAt(FWWBuildCatalog::SurfaceOf(WantedId) == EWWSurface::Stone ? TEXT("Build.Settle.Stone") : TEXT("Build.Settle.Wood"),
					Location, 0.12f, FMath::Clamp(PieceScale, 0.6f, 1.4f));
			}
			if (Context.Caster)
			{
				Context.Caster->SetCastGlow(Location + FVector(0.f, 0.f, 150.f), Color);
			}
		}
	}
}

FString UWWSpell_Conjure::GetStatusText() const
{
	const TArray<FWWPieceDef>& Catalog = FWWBuildCatalog::Pieces();
	if (!Catalog.IsValidIndex(PieceIndex))
	{
		return FString();
	}
	const FWWPieceDef& Def = Catalog[PieceIndex];
	return FString::Printf(TEXT("%s: %s  (%d/%d)   scale %.2f   snap %s"), *Def.Category, *Def.DisplayName,
		PieceIndex + 1, Catalog.Num(), PieceScale, bSnap ? TEXT("on") : TEXT("off"));
}

FString UWWSpell_Conjure::GetHelpText() const
{
	return TEXT("LMB place   RMB dismiss aimed piece   MMB recolour   Tab build menu   Wheel next piece   Q/E rotate   Z/C size   G snap");
}

// ------------------------------------------------------------------- Levitate

UWWSpell_Levitate::UWWSpell_Levitate()
{
	DisplayName = TEXT("Levitate");
	School = EWWMagicSchool::Air;
	Color = FLinearColor(0.75f, 0.85f, 1.f);
}

void UWWSpell_Levitate::OnDeselected()
{
	Release(AWWAudioDirector::Get(GetSpellbook()));
}

void UWWSpell_Levitate::Release(AWWAudioDirector* Audio)
{
	if (AWWBuildPiece* Piece = Held.Get())
	{
		Piece->SetActorEnableCollision(true);
		if (Audio)
		{
			Audio->PlayAt(TEXT("Spell.Levitate.Release"), Piece->GetActorLocation());
			Audio->PlayDelayedAt(FWWBuildCatalog::SurfaceOf(Piece->GetDefId()) == EWWSurface::Stone ? TEXT("Build.Settle.Stone") : TEXT("Build.Settle.Wood"),
				Piece->GetActorLocation(), 0.1f, 0.8f);
		}
	}
	Held.Reset();
}

void UWWSpell_Levitate::TickSpell(float DeltaSeconds, const FWWSpellContext& Context)
{
	const FWWSpellInput& In = Context.Input;

	if (!Held.IsValid())
	{
		Held.Reset();
		AWWBuildPiece* Aimed = AimWithin(Context, GBuildReach) ? Cast<AWWBuildPiece>(Context.Aim.GetActor()) : nullptr;
		if (Aimed && !Aimed->IsGhost())
		{
			FVector Origin, Extent;
			Aimed->GetActorBounds(false, Origin, Extent);
			DrawAimBox(Context.World, Origin, Extent, Color, 3.f);
			if (In.bPrimaryPressed)
			{
				Held = Aimed;
				HoldDistance = FMath::Clamp(FVector::Dist(Context.ViewLocation, Aimed->GetActorLocation()), 250.f, GBuildReach);
				// The held object should not shove the wizard around or block the aim.
				Aimed->SetActorEnableCollision(false);
				if (Context.Audio) { Context.Audio->PlayAt(TEXT("Spell.Levitate.Grab"), Aimed->GetActorLocation()); }
			}
		}
		return;
	}

	AWWBuildPiece* Piece = Held.Get();
	if (!In.bPrimaryDown || !Spend(6.f * DeltaSeconds))
	{
		Release(Context.Audio);
		return;
	}
	if (Context.Audio)
	{
		Context.Audio->SustainLoop(TEXT("Spell.Levitate"), TEXT("Spell.Levitate.Loop"), Piece->GetActorLocation(), 1.f);
	}

	HoldDistance = FMath::Clamp(HoldDistance * (1.f + 0.1f * In.Wheel), 250.f, GBuildReach);
	const FVector Wanted = Context.ViewLocation + Context.ViewDirection * HoldDistance;
	Piece->SetActorLocation(FMath::VInterpTo(Piece->GetActorLocation(), Wanted, DeltaSeconds, 10.f));

	if (In.Rotate != 0.f)
	{
		Piece->AddActorWorldRotation(FRotator(0.f, In.Rotate * 90.f * DeltaSeconds, 0.f));
	}
	if (In.Scale != 0.f)
	{
		const float NewScale = FMath::Clamp(Piece->GetActorScale3D().X * (1.f + In.Scale * 0.8f * DeltaSeconds), 0.25f, 6.f);
		Piece->SetActorScale3D(FVector(NewScale));
	}
	if (Context.Caster)
	{
		Context.Caster->SetCastGlow(Piece->GetActorLocation() + FVector(0.f, 0.f, 80.f), Color);
	}
}

FString UWWSpell_Levitate::GetStatusText() const
{
	const AWWBuildPiece* Piece = Held.Get();
	return Piece ? FString::Printf(TEXT("Holding %s   %.1f m"), *Piece->GetDisplayName(), HoldDistance / 100.f) : FString(TEXT("Aim at something you built"));
}

FString UWWSpell_Levitate::GetHelpText() const
{
	return TEXT("Hold LMB lift and carry   Wheel distance   Q/E rotate   Z/C resize   release to set down");
}

// ----------------------------------------------------------- Summon structure

UWWSpell_SummonStructure::UWWSpell_SummonStructure()
{
	DisplayName = TEXT("Summon Structure");
	School = EWWMagicSchool::Creation;
	Color = FLinearColor(0.8f, 0.5f, 1.f);
}

void UWWSpell_SummonStructure::SetStructureIndex(int32 Index)
{
	if (FWWBuildCatalog::Structures().IsValidIndex(Index))
	{
		StructureIndex = Index;
	}
}

void UWWSpell_SummonStructure::TickSpell(float DeltaSeconds, const FWWSpellContext& Context)
{
	const FWWSpellInput& In = Context.Input;
	const TArray<FWWStructureDef>& Catalog = FWWBuildCatalog::Structures();
	if (Catalog.Num() == 0)
	{
		return;
	}
	if (In.bNextMode || In.Wheel < 0.f) { StructureIndex = WrapIndex(StructureIndex + 1, Catalog.Num()); }
	if (In.bPrevMode || In.Wheel > 0.f) { StructureIndex = WrapIndex(StructureIndex - 1, Catalog.Num()); }
	StructureIndex = WrapIndex(StructureIndex, Catalog.Num());
	Yaw = FMath::Fmod(Yaw + In.Rotate * 90.f * DeltaSeconds, 360.f);

	if (!Context.GameMode || !AimWithin(Context, GSpellReach))
	{
		return;
	}

	const FWWStructureDef& Structure = Catalog[StructureIndex];
	const FVector Center = Context.Aim.ImpactPoint;
	const float FinalYaw = FMath::GridSnap(Yaw, 15.f);
	DrawGroundRing(Context, Center, Structure.FootprintRadius, Color);

	// Show which way the front (door) will face.
	const FVector Front = FRotator(0.f, FinalYaw, 0.f).RotateVector(FVector(0.f, -1.f, 0.f));
	DrawAimLine(Context.World, Center + FVector(0.f, 0.f, 60.f), Center + Front * Structure.FootprintRadius + FVector(0.f, 0.f, 60.f), Color, 6.f);

	if (In.bPrimaryPressed && !Spend(40.f))
	{
		if (Context.Audio) { Context.Audio->PlayAt(TEXT("Spell.Fizzle"), Context.ViewLocation); }
	}
	else if (In.bPrimaryPressed)
	{
		Context.GameMode->SummonStructure(Structure, Center, FinalYaw);
		if (!Structure.Note.IsEmpty())
		{
			Context.GameMode->ShowMessage(Structure.Note, 9.f);
		}
		if (Context.Audio)
		{
			// A great working: the cast at the wizard, a heavy arrival at the site,
			// then its echo coming back from the hills a moment later.
			Context.Audio->PlayAt(TEXT("Spell.Summon.Cast"), Context.ViewLocation);
			Context.Audio->PlayDelayedAt(TEXT("Spell.Summon.Impact"), Center, 0.15f);
			const FVector Away = (Center - Context.ViewLocation).GetSafeNormal2D();
			Context.Audio->PlayDelayedAt(TEXT("Spell.Summon.Echo"), Center + Away * 15000.f + FVector(0.f, 0.f, 3000.f), 1.1f);
		}
		if (Context.Caster)
		{
			Context.Caster->SetCastGlow(Center + FVector(0.f, 0.f, 400.f), Color);
		}
	}
}

FString UWWSpell_SummonStructure::GetStatusText() const
{
	const TArray<FWWStructureDef>& Catalog = FWWBuildCatalog::Structures();
	return Catalog.IsValidIndex(StructureIndex) ? Catalog[StructureIndex].DisplayName : FString();
}

FString UWWSpell_SummonStructure::GetHelpText() const
{
	return TEXT("LMB summon (levels the ground)   Tab build menu   Wheel next structure   Q/E rotate   then edit it with Conjure and Levitate");
}

// -------------------------------------------------------------------- Enchant

UWWSpell_Enchant::UWWSpell_Enchant()
{
	DisplayName = TEXT("Enchant");
	School = EWWMagicSchool::Enchantment;
	Color = FLinearColor(1.f, 0.72f, 0.3f);
}

void UWWSpell_Enchant::OnDeselected()
{
	From.Reset();
}

void UWWSpell_Enchant::TickSpell(float DeltaSeconds, const FWWSpellContext& Context)
{
	UWWMechanismSubsystem* Mechanisms = UWWMechanismSubsystem::Get(Context.World);
	if (!Mechanisms || !Context.Caster)
	{
		return;
	}
	const FWWSpellInput& In = Context.Input;
	auto Say = [&Context](const FString& Text) { if (Context.GameMode) { Context.GameMode->ShowMessage(Text, 4.f); } };
	auto Play = [&Context](const TCHAR* Event, const FVector& At) { if (Context.Audio) { Context.Audio->PlayAt(FName(Event), At); } };

	AWWBuildPiece* Aimed = AimWithin(Context, GBuildReach) ? Mechanisms->Aimed(Context.Aim) : nullptr;
	if (From.IsValid() && From->IsActorBeingDestroyed())
	{
		From.Reset();
	}

	// The threads round the wizard, drawn as light: gold from a trigger that is set off, dim amber otherwise;
	// pale violet between paired circles.
	TArray<TPair<AWWBuildPiece*, AWWBuildPiece*>> Threads;
	Mechanisms->ThreadsNear(Context.Caster->GetActorLocation(), 6000.f, Threads);
	for (const TPair<AWWBuildPiece*, AWWBuildPiece*>& Thread : Threads)
	{
		const bool bCircles = Thread.Key->GetOpens() == WWMechanisms::Circle;
		const bool bLive = bCircles ? Mechanisms->IsAwake(Thread.Key) : Mechanisms->IsTriggerActive(Thread.Key);
		const FLinearColor Glow = bCircles ? FLinearColor(0.7f, 0.5f, 1.f) : (bLive ? FLinearColor(1.f, 0.8f, 0.3f) : FLinearColor(0.6f, 0.32f, 0.1f));
		DrawAimLine(Context.World, Thread.Key->GetThreadPoint(), Thread.Value->GetThreadPoint(), Glow, bLive ? 4.f : 2.5f);
	}
	if (Aimed)
	{
		const FBox Box = Aimed->GetComponentsBoundingBox(false);
		DrawAimBox(Context.World, Box.GetCenter(), Box.GetExtent() + FVector(6.f), Color, 2.f);
	}
	if (AWWBuildPiece* Start = From.Get())
	{
		const FVector End = Aimed ? Aimed->GetThreadPoint() : (Context.bHasAim ? FVector(Context.Aim.ImpactPoint) : Context.ViewLocation + Context.ViewDirection * 800.f);
		DrawAimLine(Context.World, Start->GetThreadPoint(), End, FLinearColor(1.f, 0.9f, 0.55f), 3.5f);
		Context.Caster->SetCastGlow(Start->GetThreadPoint(), Color);
	}

	if (In.bPrimaryPressed)
	{
		AWWBuildPiece* Start = From.Get();
		if (!Aimed)
		{
			if (Start)
			{
				From.Reset();
				Say(TEXT("The thread fades."));
			}
			else
			{
				Say(TEXT("Aim at a trigger (lever, pressure plate, lectern, bowl, dial) or a teleport circle to start a thread."));
			}
		}
		else if (!Start)
		{
			if (UWWMechanismSubsystem::CanStartThread(Aimed))
			{
				From = Aimed;
				Play(TEXT("Puzzle.Activate"), Aimed->GetActorLocation());
				Say(Aimed->GetOpens() == WWMechanisms::Circle
					? FString(TEXT("A thread from the circle: now click the circle it should lead to."))
					: FString::Printf(TEXT("A thread from the %s: now click what it should open."), *Aimed->GetDisplayName().ToLower()));
			}
			else
			{
				Say(FString::Printf(TEXT("Start a thread at a trigger and tie it to the %s."), *Aimed->GetDisplayName().ToLower()));
			}
		}
		else if (Aimed == Start)
		{
			From.Reset();
			Say(TEXT("The thread fades."));
		}
		else if (!Spend(3.f))
		{
			Play(TEXT("Spell.Fizzle"), Context.ViewLocation);
		}
		else
		{
			bool bTied = false;
			const FString Result = Mechanisms->Tie(Start, Aimed, bTied);
			Say(Result);
			if (bTied)
			{
				From.Reset();
				Play(TEXT("Puzzle.Solve"), Aimed->GetActorLocation());
			}
			else if (Start->GetTrigger() >= 0 && Aimed->GetTrigger() >= 0)
			{
				From = Aimed;   // clicked another trigger: the thread starts there instead
				Say(FString::Printf(TEXT("The thread now starts at the %s."), *Aimed->GetDisplayName().ToLower()));
			}
			else
			{
				Play(TEXT("Puzzle.Fail"), Aimed->GetActorLocation());
			}
		}
	}
	else if (In.bSecondaryPressed)
	{
		if (From.IsValid())
		{
			From.Reset();
			Say(TEXT("The thread fades."));
		}
		else if (Aimed)
		{
			const int32 Cut = Mechanisms->CutThreads(Aimed);
			Play(TEXT("Spell.Conjure.Dismiss"), Aimed->GetActorLocation());
			Say(Cut > 0 ? FString::Printf(TEXT("%d thread%s cut."), Cut, Cut == 1 ? TEXT("") : TEXT("s")) : FString(TEXT("No threads to cut here.")));
		}
	}

	if (const AWWBuildPiece* Start = From.Get())
	{
		Status = FString::Printf(TEXT("Thread from the %s: click what it ties to"), *Start->GetDisplayName().ToLower());
	}
	else if (Aimed)
	{
		Status = FString::Printf(TEXT("%s: %s"), *Aimed->GetDisplayName(), *Mechanisms->StatePhrase(Aimed));
	}
	else
	{
		Status = TEXT("Aim at a trigger, a door or a circle");
	}
}

FString UWWSpell_Enchant::GetHelpText() const
{
	return TEXT("LMB start / tie a thread   RMB cut threads   R settings of the aimed piece   Tab puzzle map");
}

// -------------------------------------------------------------------- Elements

namespace
{
	FName ElementTopic(int32 Element)
	{
		return FName(*FString::Printf(TEXT("Element.%s"), WWPuzzleNames::Element(static_cast<EWWElement>(Element))));
	}
}

UWWSpell_Elements::UWWSpell_Elements()
{
	DisplayName = TEXT("Elements");
	School = EWWMagicSchool::Fire;
	Color = FLinearColor(1.f, 0.55f, 0.2f);
}

void UWWSpell_Elements::TickSpell(float DeltaSeconds, const FWWSpellContext& Context)
{
	UWWKnowledgeComponent* Knowledge = Context.Caster ? Context.Caster->GetKnowledge() : nullptr;
	if (!Knowledge)
	{
		return;
	}
	// Only elements that are understood can be called on.
	Understood.Reset();
	for (int32 Element = 0; Element < static_cast<int32>(EWWElement::Count); ++Element)
	{
		if (Knowledge->Knows(ElementTopic(Element)))
		{
			Understood.Add(Element);
		}
	}
	if (Understood.Num() == 0)
	{
		return;
	}

	const FWWSpellInput& In = Context.Input;
	int32 Slot = FMath::Max(0, Understood.Find(Current));
	const int32 Step = (In.bNextMode || In.Wheel < 0.f ? 1 : 0) - (In.bPrevMode || In.Wheel > 0.f ? 1 : 0);
	if (Step != 0 && Understood.Num() > 1)
	{
		Previous = Understood[Slot];
		Slot = WrapIndex(Slot + Step, Understood.Num());
	}
	Current = Understood[Slot];
	const FName Topic = ElementTopic(Current);
	const FLinearColor Tint = WWPuzzleNames::ElementColor(static_cast<EWWElement>(Current));

	if (In.bTertiaryPressed)
	{
		// Experiment: weave this element with the one held before it.
		if (Previous == INDEX_NONE || Previous == Current)
		{
			if (Context.GameMode) { Context.GameMode->ShowMessage(TEXT("Choose one element, then another, and weave them together."), 4.f); }
		}
		else if (Spend(12.f))
		{
			Knowledge->Experiment(ElementTopic(Previous), Topic);
		}
		return;
	}

	if (In.bPrimaryPressed && AimWithin(Context, 2500.f))
	{
		// Understanding and practice make the working cheaper, never stronger.
		if (!Spend(10.f * WWKnowledge::EffortFactor(Knowledge->GetMastery(Topic))))
		{
			if (Context.Audio) { Context.Audio->PlayAt(TEXT("Spell.Fizzle"), Context.ViewLocation); }
			return;
		}
		Context.Caster->SetCastGlow(Context.Aim.ImpactPoint + Context.Aim.ImpactNormal * 40.f, Tint);
		AWWPuzzle* Puzzle = Cast<AWWPuzzle>(Context.Aim.GetActor());
		if (Puzzle && Puzzle->ApplyElement(Context.Aim.GetComponent(), static_cast<EWWElement>(Current)))
		{
			// Only use that achieves something counts as practice.
			Knowledge->Practise(Topic);
		}
	}
}

FString UWWSpell_Elements::GetStatusText() const
{
	if (Understood.Num() == 0)
	{
		return TEXT("You do not yet understand any element");
	}
	return FString::Printf(TEXT("%s"), WWPuzzleNames::Element(static_cast<EWWElement>(Current)));
}

FString UWWSpell_Elements::GetHelpText() const
{
	if (Understood.Num() == 0)
	{
		return TEXT("Study a hearth fire, open water, bare rock or the high air with [B]. A speaking stone may also teach you.");
	}
	return TEXT("LMB cast at what you are looking at   Wheel / Tab choose element   MMB weave it with the element chosen before");
}
