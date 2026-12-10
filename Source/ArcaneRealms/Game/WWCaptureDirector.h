// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WWCaptureDirector.generated.h"

class ACameraActor;

/**
 * Benchmark screenshots. Started by the command line option -WWCapture=<folder>:
 * the world is generated fresh from the default seed (the save slot is ignored),
 * the HUD is hidden, and a fixed list of views is photographed one after another,
 * then the game quits. The views are fixed world positions, so pictures taken
 * before and after a change are directly comparable.
 */
UCLASS()
class ARCANEREALMS_API AWWCaptureDirector : public AActor
{
	GENERATED_BODY()

public:
	AWWCaptureDirector();

	/** Folder from -WWCapture=, or empty when the option is absent. */
	static FString RequestedFolder();

	void Begin(const FString& InFolder);
	virtual void Tick(float DeltaSeconds) override;

private:
	struct FShot
	{
		FString Name;
		float Hour;
		FVector2D Eye;      // cm
		float EyeAboveGround;
		FVector2D Target;
		float TargetAboveGround;
		bool bPawnView;     // the wizard's own third-person camera
		float FieldOfView;
		float EV = NAN;     // fixed exposure for calibration pictures; NaN = eye adaptation
		FLinearColor Spell = FLinearColor::Transparent;   // alpha > 0: a spell glows at SpellAt during the shot
		FVector2D SpellAt = FVector2D::ZeroVector;
	};

	void StartShot();
	void BuildShots();

	TArray<FShot> Shots;
	FString Folder;
	int32 Current = -1;
	float Timer = 0.f;
	double FrameMs = 0.0, GpuMs = 0.0, GameMs = 0.0, RenderMs = 0.0;
	int32 Frames = 0;
	bool bTaken = false;

	UPROPERTY() TObjectPtr<ACameraActor> Camera;
};
