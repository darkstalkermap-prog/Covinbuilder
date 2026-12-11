// Arcane Realms: The Worldweaver
#include "Magic/WWSpell.h"

#include "DrawDebugHelpers.h"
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
	const FColor LineColor = RingColor.ToFColor(true);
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
			DrawDebugLine(Context.World, Previous, Point, LineColor, false, -1.f, 0, 5.f);
		}
		Previous = Point;
	}
}
