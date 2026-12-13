// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "WWLookdev.generated.h"

class ACameraActor;
class AWWEnvironment;
class UAnimSequence;
class USkeletalMesh;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UWWDresserComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;

/**
 * Look development: a test scene for building and checking a character, apart from the game. Nothing here is used by
 * the game's own world. Started with
 *
 *     UnrealEditor.exe ArcaneRealms.uproject /Engine/Maps/Entry?game=/Script/ArcaneRealms.WWLookdevGameMode -game
 *         -WWLookdev=<folder> [-WWLookdevFigure=Ashroad] [-WWLookdevSet=all|stills|motion|outdoor|face|mouth] [-WWHideBeard] [-WWHideHair] [-WWOnlyMoustache] [-WWBeardMix=darker,lighter] [-WWMoustacheScatter=s] [-WWMoustacheAmbient=a]
 *
 * (or the map /Game/ArcaneRealms/Tests/L_Lookdev, which sets this game mode). The director builds a grey photo studio
 * like the reference sheets, dresses the figure, photographs a fixed list of views (high-resolution stills, then frame
 * sequences of an idle and a walk for clipping checks), then the same figure outdoors under the game's own sky at the
 * game camera's distance, writes everything into the folder and quits. Without -WWLookdev it builds the studio and
 * waits (for looking around in the editor).
 */
UCLASS()
class ARCANEREALMS_API AWWLookdevGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AWWLookdevGameMode();
	virtual void StartPlay() override;
};

/** A character on show: the game's human body dressed by the game's dresser, plus the pieces made for this character. */
UCLASS()
class ARCANEREALMS_API AWWLookdevFigure : public AActor
{
	GENERATED_BODY()

public:
	AWWLookdevFigure();

	/** Dresses the figure as the named character (Ashroad). False if the human assets are missing. */
	bool Dress(const FString& Who);
	/** Holds an animation at a time (seconds); null: the bind pose. */
	void Hold(UAnimSequence* Anim, float Time);
	USkeletalMeshComponent* GetBody() const { return Body; }
	UWWDresserComponent* GetDresser() const { return Dresser; }
	/** What went into the figure, for the report: one line per piece, "reused" or "new". */
	const TArray<FString>& GetParts() const { return Parts; }

private:
	void DressAshroad();
	/** A piece made for this character: a skeletal mesh in /Game/ArcaneRealms/Characters/Wizards/<Folder>/. */
	USkeletalMeshComponent* WearNew(const FString& Folder, const FString& Mesh, const FString& Note);
	/** Swaps a worn garment's cloth onto the weathered cloth material (ragged hems, patches) when it exists. */
	void Weather(int32 Slot, float Ragged, float Patches, const FLinearColor& PatchColour, float Dirt, float Seed);
	/** Strand hair made for this character (a groom asset in the same folder), riding rigidly on the head bone (a groom with a binding asset is moved onto the body afterwards: see Ashroad). */
	class UGroomComponent* WearGroom(const FString& Folder, const FString& Asset, const FLinearColor& Colour, const FString& Note,
		float RootDark = 0.8f, float TipLight = 1.f);

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UWWDresserComponent> Dresser;
	UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> Extras;
	UPROPERTY() TArray<TObjectPtr<class UGroomComponent>> Grooms;
	TArray<FString> Parts;
};

UCLASS()
class ARCANEREALMS_API AWWLookdevDirector : public AActor
{
	GENERATED_BODY()

public:
	AWWLookdevDirector();
	void Begin(const FString& InFolder, const FString& InFigure, const FString& InSet);
	virtual void Tick(float DeltaSeconds) override;

private:
	struct FShot
	{
		FString Name;
		/** Where the camera stands round the figure, degrees: 0 in front of him, 90 on his left, 180 behind. */
		float Yaw = 0.f;
		/** Height (cm) of the point looked at, and of the camera. */
		float LookAt = 120.f;
		float CameraAt = 120.f;
		/** The point looked at (and the camera with it) moved this far in front of him (cm): close views of the face. */
		float Forward = 0.f;
		/** Horizontal field of view, degrees, and the camera's distance (cm). */
		float FOV = 20.f;
		float Distance = 700.f;
		/** Still picture size; 0 = the window's own (frame sequences always use the window). */
		int32 Width = 0, Height = 0;
		/** A frame sequence: this animation, Frames frames at Fps. */
		FString Anim;
		int32 Frames = 0;
		float Fps = 30.f;
		float AnimStart = 0.f;
		/** Seconds to hold the view before the picture (lighting and anti-aliasing settle). */
		float Settle = 1.5f;
		bool bOutdoor = false;
	};

	void BuildShots();
	void BuildStudio();
	void BuildOutdoor();
	void StartShot();
	void PlaceCamera(const FShot& Shot);
	UStaticMeshComponent* Panel(const FVector& At, const FRotator& Rot, const FVector& Scale, UMaterialInterface* Material);
	void WriteReport();

	UPROPERTY() TObjectPtr<ACameraActor> Camera;
	UPROPERTY() TObjectPtr<AWWLookdevFigure> Figure;
	UPROPERTY() TArray<TObjectPtr<AActor>> StudioActors;
	/** Soft fill from the camera's side (a softbox by the lens): lifts what the key leaves in shadow, as on the sheets. */
	UPROPERTY() TObjectPtr<AActor> Fill;
	UPROPERTY() TObjectPtr<AActor> KeyLight;
	UPROPERTY() TObjectPtr<AActor> Bounce;
	UPROPERTY() TObjectPtr<AWWEnvironment> Outdoors;
	UPROPERTY() TObjectPtr<UAnimSequence> Clip;

	TArray<FShot> Shots;
	FString Folder, Who, Set;
	int32 Current = -1;
	int32 Frame = 0;
	float Timer = 0.f;
	bool bOutdoorBuilt = false;
	int32 QuitIn = -1;
	/** Tuning from -WWLookdevTune=key=3,fill=1,ev=8.5,... */
	TMap<FString, float> Tune;
	float T(const TCHAR* Key, float Default) const { const float* V = Tune.Find(Key); return V ? *V : Default; }
};
