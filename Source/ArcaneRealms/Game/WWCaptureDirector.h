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
		TArray<int32> Steps;   // indices into PlaySteps, run before the picture (play-through set)
		int32 Panel = 0;       // textiles set: a craft panel (EWWPanel) opened before the picture, drawn with the HUD
		FName Station;         // ... at the nearest build piece of this kind (the wizard is put in front of it)
		int32 PanelRow = -1;
		int32 DesignPattern = -1;  // a sewing design to show on the body (with DesignFabric from the sample cloth)
		int32 DesignFabric = 0;
		bool bUI = false;
		FName Site;            // town set: Eye and Target are in this village structure's own frame (front -Y)
		bool bClearView = false;   // step the eye round the target until nothing stands between them
	};

	/** One scripted cast in the play-through: a spell held at a point for a while. */
	struct FPlayStep
	{
		FString Label;
		int32 Spell;          // spellbook index: 0 terraform, 1 growth, 2 conjure, 3 levitate, 4 summon
		FVector2D Aim;
		float Start;          // seconds into the shot
		float Duration;
		bool bPrimary = false;
		bool bSecondary = false;
		int32 Tabs = 0;       // mode changes on the first frames
		bool bStarted = false;
		bool bDone = false;
	};
	TArray<FPlayStep> PlaySteps;
	void RunSteps(const FShot& Shot);
	float SettleFor(const FShot& Shot) const;

	void StartShot();
	void SetUpPanel(const FShot& Shot);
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
