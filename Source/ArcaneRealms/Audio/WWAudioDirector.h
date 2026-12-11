// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Game/WWTypes.h"
#include "WWAudioDirector.generated.h"

class UAudioComponent;
class USoundBase;
class USoundAttenuation;
class UReverbEffect;
class AWWGameMode;

/**
 * Static description of one sound event. The audio files for an event live in
 * /Game/ArcaneRealms/Audio/<Folder>/ - every sound asset in that folder is a
 * variation. The full table is in WWAudioDirector.cpp and docs/AUDIO_ASSETS.md.
 */
struct FWWSoundEventDef
{
	const TCHAR* Name;
	const TCHAR* Folder;
	EWWAudioCategory Category;
	bool bLoop;
	bool bSpatial;
	float InnerRadius;      // cm at full volume
	float Falloff;          // cm from inner radius to silence
	float Volume;
	float PitchJitter;      // +/- fraction per play
	float VolumeJitter;     // +/- fraction per play
	float FadeSeconds;      // loops: fade in/out time
	int32 WantedVariations; // recommended number of files
	const TCHAR* Brief;     // what the recording should be
};

USTRUCT()
struct FWWLoadedSoundEvent
{
	GENERATED_BODY()

	UPROPERTY() TArray<TObjectPtr<USoundBase>> Sounds;
	UPROPERTY() TObjectPtr<USoundAttenuation> Attenuation;
	int32 DefIndex = INDEX_NONE;
	int32 LastPlayed = INDEX_NONE;
	int32 PlayedBefore = INDEX_NONE;
};

USTRUCT()
struct FWWActiveLoop
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<UAudioComponent> Component;
	FName Event;
	float CurrentVolume = 0.f;
	float TargetVolume = 0.f;
	double ExpireTime = 0.0;
};

USTRUCT()
struct FWWDelayedSound
{
	GENERATED_BODY()

	FName Event;
	FVector Location = FVector::ZeroVector;
	float VolumeScale = 1.f;
	double PlayTime = 0.0;
};

/**
 * The game's audio system.
 *  - Plays named sound events with randomised, non-repeating variations.
 *  - True 3D positioning with distance attenuation, air absorption, listener
 *    focus, trace-based occlusion (muffling through walls) and optional HRTF.
 *  - Dynamic reverb chosen from the geometry around the listener.
 *  - Layered, crossfading ambience driven by biome, altitude, time of day and
 *    shelter, plus positional water, hearth and wildlife sources.
 *  - Six independent mix channels with saved volume controls.
 * Gameplay code only ever names an event; it never touches audio assets.
 */
UCLASS()
class ARCANEREALMS_API AWWAudioDirector : public AActor
{
	GENERATED_BODY()

public:
	AWWAudioDirector();

	static AWWAudioDirector* Get(const UObject* WorldContext);
	static const TArray<FWWSoundEventDef>& GetEventTable();

	/** Scans the audio folders and loads settings. Called once by the game mode. */
	void Initialize(AWWGameMode* InGameMode);

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** One-shot at a world position. Silently does nothing if the event has no audio installed. */
	void PlayAt(FName Event, const FVector& Location, float VolumeScale = 1.f, float PitchScale = 1.f);
	void PlayDelayedAt(FName Event, const FVector& Location, float DelaySeconds, float VolumeScale = 1.f);

	/**
	 * Keeps a looping sound alive. Call repeatedly (every frame, or at least every
	 * HoldSeconds); the loop fades out by itself once the calls stop. Key
	 * identifies the instance, so several sources can share one event.
	 */
	void SustainLoop(FName Key, FName Event, const FVector& Location, float Volume = 1.f, float HoldSeconds = 0.3f);

	// Mix controls -----------------------------------------------------------
	float GetMasterVolume() const { return MasterVolume; }
	float GetCategoryVolume(EWWAudioCategory Category) const { return CategoryVolumes[static_cast<int32>(Category)]; }
	void SetMasterVolume(float Volume);
	void SetCategoryVolume(EWWAudioCategory Category, float Volume);

	// In-game mixer panel (drawn by the HUD) ---------------------------------
	bool IsMixerOpen() const { return bMixerOpen; }
	void ToggleMixer() { bMixerOpen = !bMixerOpen; }
	int32 GetMixerRow() const { return MixerRow; }
	void MoveMixerRow(int32 Delta);
	void AdjustMixerRow(float Delta);
	static int32 NumMixerRows() { return static_cast<int32>(EWWAudioCategory::Count) + 1; }
	FString GetMixerRowLabel(int32 Row) const;
	float GetMixerRowValue(int32 Row) const;

	int32 GetInstalledEventCount() const { return InstalledEvents; }
	/** 0 = open air, 1 = fully enclosed. */
	float GetEnclosure() const { return Enclosure; }
	FString GetAcousticSpaceName() const;

	/** Use binaural (HRTF) spatialisation when a spatialisation plugin is active. */
	UPROPERTY(EditAnywhere, Category = "Audio")
	bool bUseHRTF = true;

	/** Most one-shots allowed to play at once in a single channel. */
	UPROPERTY(EditAnywhere, Category = "Audio")
	int32 MaxVoicesPerCategory = 24;

private:
	enum class EAcousticSpace : uint8 { Outdoors, Room, Hall, Cave };

	const FWWSoundEventDef* FindDef(FName Event) const;
	FWWLoadedSoundEvent* FindLoaded(FName Event);
	USoundBase* PickVariation(FWWLoadedSoundEvent& Loaded);
	USoundAttenuation* MakeAttenuation(const FWWSoundEventDef& Def);
	float GetMix(EWWAudioCategory Category) const { return MasterVolume * CategoryVolumes[static_cast<int32>(Category)]; }
	bool GetListener(FVector& OutLocation) const;

	void UpdateLoops(float DeltaSeconds);
	void UpdateDelayed();
	void UpdateAmbience(const FVector& Listener);
	void UpdateWaterSource(const FVector& Listener);
	void UpdateFallSources(const FVector& Listener);
	void UpdatePieceSources(const FVector& Listener);
	void UpdateWildlife(const FVector& Listener, float DeltaSeconds);
	void UpdateAcoustics(const FVector& Listener);
	void ApplyAcousticSpace(EAcousticSpace NewSpace);
	void LoadSettings();
	void SaveSettings() const;

	UPROPERTY() TObjectPtr<AWWGameMode> GameMode;
	UPROPERTY() TMap<FName, FWWLoadedSoundEvent> Loaded;
	UPROPERTY() TMap<FName, FWWActiveLoop> Loops;
	UPROPERTY() TArray<FWWDelayedSound> Delayed;
	UPROPERTY() TArray<TObjectPtr<UReverbEffect>> ReverbPresets;

	TArray<TWeakObjectPtr<UAudioComponent>> Voices[static_cast<int32>(EWWAudioCategory::Count)];

	float MasterVolume = 1.f;
	float CategoryVolumes[static_cast<int32>(EWWAudioCategory::Count)];

	bool bMixerOpen = false;
	int32 MixerRow = 0;
	int32 InstalledEvents = 0;

	// Ambience state.
	float AmbienceTimer = 0.f;
	float SourceTimer = 0.f;
	float AcousticsTimer = 0.f;
	float WildlifeTimer = 4.f;
	float ForestWeight = 0.f;
	float DayWeight = 1.f;
	float Enclosure = 0.f;
	float EnclosureTarget = 0.f;
	EAcousticSpace Space = EAcousticSpace::Outdoors;
	FRandomStream Rng;
};
