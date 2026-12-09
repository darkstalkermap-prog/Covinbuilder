// Arcane Realms: The Worldweaver
#include "Audio/WWFootstepComponent.h"

#include "Audio/WWAudioDirector.h"
#include "Building/WWBuildCatalog.h"
#include "Building/WWBuildPiece.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Game/WWGameMode.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "World/WWTerrain.h"

UWWFootstepComponent::UWWFootstepComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

EWWSurface UWWFootstepComponent::DetectSurface(FVector& OutGroundPoint) const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const float HalfHeight = Character ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	const FVector Start = GetOwner()->GetActorLocation();
	const FVector End = Start - FVector(0.f, 0.f, HalfHeight + 80.f);
	OutGroundPoint = Start - FVector(0.f, 0.f, HalfHeight);

	FHitResult Hit;
	FCollisionQueryParams Query(FName(TEXT("WWFootstep")), false, GetOwner());
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Query))
	{
		OutGroundPoint = Hit.ImpactPoint;
		if (const AWWBuildPiece* Piece = Cast<AWWBuildPiece>(Hit.GetActor()))
		{
			return FWWBuildCatalog::SurfaceOf(Piece->GetDefId());
		}
	}

	const AWWGameMode* GameMode = AWWGameMode::Get(this);
	const AWWTerrain* Terrain = GameMode ? GameMode->GetTerrain() : nullptr;
	return Terrain ? Terrain->GetSurfaceAt(Start.X, Start.Y) : EWWSurface::Grass;
}

void UWWFootstepComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	AWWAudioDirector* Audio = AWWAudioDirector::Get(this);
	if (!Character || !Audio)
	{
		return;
	}
	const UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	const bool bOnGround = Move->IsMovingOnGround();
	const FVector Velocity = Character->GetVelocity();

	if (bOnGround != bWasOnGround)
	{
		FVector Ground;
		Surface = DetectSurface(Ground);
		if (bOnGround)
		{
			// Landed: a body impact plus the surface it landed on. Harder falls are louder and lower.
			const float Impact = FMath::Clamp(LastFallSpeed / 1200.f, 0.25f, 1.5f);
			Audio->PlayAt(TEXT("Movement.Land"), Ground, Impact, FMath::Lerp(1.05f, 0.9f, FMath::Clamp(Impact, 0.f, 1.f)));
			Audio->PlayAt(FName(*FString::Printf(TEXT("Footstep.%s"), WWNames::Surface(Surface))), Ground, FMath::Min(1.4f, 0.8f + Impact * 0.5f), 0.92f);
			DistanceSinceStep = 0.f;
		}
		else if (!Move->IsFlying() && Velocity.Z > 100.f)
		{
			Audio->PlayAt(TEXT("Movement.Jump"), Ground);
		}
		bWasOnGround = bOnGround;
	}

	if (!bOnGround)
	{
		LastFallSpeed = FMath::Max(0.f, -Velocity.Z);
		return;
	}

	const float Speed = Velocity.Size2D();
	if (Speed < 40.f)
	{
		// Standing still: be ready to step as soon as the wizard moves off.
		DistanceSinceStep = FMath::Max(DistanceSinceStep, 60.f);
		return;
	}

	// Stride lengthens with speed: about 1.45 m walking, 2.1 m at a run.
	DistanceSinceStep += Speed * DeltaTime;
	const float Stride = 115.f + Speed * 0.105f;
	if (DistanceSinceStep < Stride)
	{
		return;
	}
	DistanceSinceStep = 0.f;

	FVector Ground;
	Surface = DetectSurface(Ground);
	const float Effort = FMath::GetMappedRangeValueClamped(FVector2D(150.f, 900.f), FVector2D(0.7f, 1.15f), Speed);
	Audio->PlayAt(FName(*FString::Printf(TEXT("Footstep.%s"), WWNames::Surface(Surface))), Ground, Effort);
}
