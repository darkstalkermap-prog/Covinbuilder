// Arcane Realms: The Worldweaver
#include "Magic/WWSpell.h"

#include "Components/LineBatchComponent.h"
#include "Engine/World.h"
#include "Player/WWWizardCharacter.h"
#include "Magic/WWSpellbookComponent.h"
#include "World/WWTerrain.h"

UWWSpellbookComponent* UWWSpell::GetSpellbook() const
{
	return Cast<UWWSpellbookComponent>(GetOuter());
}

bool UWWSpell::Spend(float Mana) const
{
	UWWSpellbookComponent* Book = GetSpellbook();
	return Book ? Book->ConsumeMana(Mana) : true;
}

// Aim marks go to the world's line batcher directly. DrawDebugLine and friends are compiled out of
// Shipping builds, so a release game would show no aim ring at all; the batcher itself is always there.
void UWWSpell::DrawAimLine(const UWorld* World, const FVector& Start, const FVector& End, const FLinearColor& LineColor, float Thickness)
{
	if (ULineBatchComponent* Lines = World ? World->GetLineBatcher(UWorld::ELineBatcherType::World) : nullptr)
	{
		Lines->DrawLine(Start, End, LineColor, SDPG_World, Thickness, Lines->DefaultLifeTime);
	}
}

void UWWSpell::DrawAimBox(const UWorld* World, const FVector& Center, const FVector& Extent, const FLinearColor& LineColor, float Thickness)
{
	if (ULineBatchComponent* Lines = World ? World->GetLineBatcher(UWorld::ELineBatcherType::World) : nullptr)
	{
		Lines->DrawBox(Center, Extent, LineColor, Lines->DefaultLifeTime, SDPG_World, Thickness);
	}
}

void UWWSpell::DrawGroundRing(const FWWSpellContext& Context, const FVector& Center, float Radius, const FLinearColor& RingColor)
{
	if (!Context.World)
	{
		return;
	}
	// While the wizard is on the move and not casting, the aim ring would only sweep across the view.
	const bool bCasting = Context.Input.bPrimaryDown || Context.Input.bSecondaryDown;
	if (!bCasting && Context.Caster && Context.Caster->GetVelocity().Size2D() > 150.f)
	{
		return;
	}
	const int32 Segments = 48;
	FVector Previous = FVector::ZeroVector;
	for (int32 I = 0; I <= Segments; ++I)
	{
		const float Angle = 2.f * PI * I / Segments;
		FVector Point(Center.X + FMath::Cos(Angle) * Radius, Center.Y + FMath::Sin(Angle) * Radius, Center.Z);
		if (Context.Terrain)
		{
			Point.Z = FMath::Max(Context.Terrain->GetHeightAt(Point.X, Point.Y), Context.Terrain->GetWaterLevel()) + 12.f;
		}
		if (I > 0)
		{
			DrawAimLine(Context.World, Previous, Point, RingColor, 5.f);
		}
		Previous = Point;
	}
}
