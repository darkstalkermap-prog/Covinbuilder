// Arcane Realms: The Worldweaver
#include "Audio/WWAudioDirector.h"
#include "World/WWKarst.h"
#include "GameFramework/Pawn.h"

#include "ArcaneRealms.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Building/WWBuildPiece.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Core/WWHeightField.h"
#include "EngineUtils.h"
#include "Game/WWGameMode.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/ReverbEffect.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"
#include "World/WWEnvironment.h"
#include "World/WWTerrain.h"

namespace
{
	const TCHAR* GAudioRoot = TEXT("/Game/ArcaneRealms/Audio");
	const TCHAR* GAudioConfigSection = TEXT("ArcaneRealms.Audio");
	const FName GReverbTag(TEXT("WWAcoustics"));

	const EWWAudioCategory Env = EWWAudioCategory::Environment;
	const EWWAudioCategory Mag = EWWAudioCategory::Magic;
	const EWWAudioCategory Wea = EWWAudioCategory::Weather;
	const EWWAudioCategory Mus = EWWAudioCategory::Music;

	// Name, Folder, Category, Loop, Spatial, InnerRadius, Falloff, Volume, PitchJitter, VolumeJitter, Fade, Variations, Brief
	const FWWSoundEventDef GEventTable[] =
	{
		// --- Footsteps: one footfall per file, dry, close-miked, no room tone.
		{ TEXT("Footstep.Grass"),  TEXT("Footsteps/Grass"),  Env, false, true, 120.f, 2200.f, 0.75f, 0.06f, 0.15f, 0.f, 8, TEXT("Single leather-boot footstep on grass / soft earth") },
		{ TEXT("Footstep.Mud"),    TEXT("Footsteps/Mud"),    Env, false, true, 120.f, 2200.f, 0.80f, 0.06f, 0.15f, 0.f, 8, TEXT("Single footstep in wet mud, slight suction") },
		{ TEXT("Footstep.Gravel"), TEXT("Footsteps/Gravel"), Env, false, true, 120.f, 2600.f, 0.80f, 0.06f, 0.15f, 0.f, 8, TEXT("Single footstep on gravel / shingle") },
		{ TEXT("Footstep.Rock"),   TEXT("Footsteps/Rock"),   Env, false, true, 120.f, 2600.f, 0.75f, 0.05f, 0.15f, 0.f, 8, TEXT("Single footstep on bare rock") },
		{ TEXT("Footstep.Snow"),   TEXT("Footsteps/Snow"),   Env, false, true, 120.f, 2000.f, 0.75f, 0.05f, 0.15f, 0.f, 8, TEXT("Single footstep in compacting snow") },
		{ TEXT("Footstep.Wood"),   TEXT("Footsteps/Wood"),   Env, false, true, 120.f, 2600.f, 0.80f, 0.05f, 0.15f, 0.f, 8, TEXT("Single footstep on wooden floorboards") },
		{ TEXT("Footstep.Stone"),  TEXT("Footsteps/Stone"),  Env, false, true, 120.f, 2800.f, 0.80f, 0.05f, 0.15f, 0.f, 8, TEXT("Single footstep on cobblestone / flagstone") },
		{ TEXT("Footstep.Water"),  TEXT("Footsteps/Water"),  Env, false, true, 120.f, 2600.f, 0.85f, 0.06f, 0.15f, 0.f, 8, TEXT("Single wading step in shallow water") },
		{ TEXT("Movement.Land"),   TEXT("Movement/Land"),    Env, false, true, 120.f, 2600.f, 0.90f, 0.05f, 0.10f, 0.f, 5, TEXT("Body landing from a jump: boots, cloth and gear") },
		{ TEXT("Movement.Jump"),   TEXT("Movement/Jump"),    Env, false, true, 120.f, 1800.f, 0.55f, 0.06f, 0.10f, 0.f, 5, TEXT("Push-off: cloth movement and a short effort breath") },

		// --- Ambient beds: seamless stereo loops, 60 s or longer, no distinct one-off events.
		{ TEXT("Ambience.Forest.Day"),   TEXT("Ambience/ForestDay"),   Env, true, false, 0.f, 0.f, 0.55f, 0.f, 0.f, 3.f, 1, TEXT("Temperate forest by day: leaves, distant birds, air") },
		{ TEXT("Ambience.Forest.Night"), TEXT("Ambience/ForestNight"), Env, true, false, 0.f, 0.f, 0.50f, 0.f, 0.f, 3.f, 1, TEXT("Temperate forest at night: crickets, stillness") },
		{ TEXT("Ambience.Meadow.Day"),   TEXT("Ambience/MeadowDay"),   Env, true, false, 0.f, 0.f, 0.50f, 0.f, 0.f, 3.f, 1, TEXT("Open meadow by day: grass in breeze, insects, larks") },
		{ TEXT("Ambience.Meadow.Night"), TEXT("Ambience/MeadowNight"), Env, true, false, 0.f, 0.f, 0.45f, 0.f, 0.f, 3.f, 1, TEXT("Open meadow at night: crickets, soft wind") },
		{ TEXT("Ambience.Interior"),     TEXT("Ambience/Interior"),    Env, true, false, 0.f, 0.f, 0.30f, 0.f, 0.f, 2.f, 1, TEXT("Quiet timber-house room tone: creaks, muffled outdoors") },

		// --- Positional environment sources.
		{ TEXT("Water.River.Loop"),     TEXT("Water/River"),      Env, true,  true, 500.f, 6500.f, 0.85f, 0.f, 0.f, 1.5f, 1, TEXT("Mono loop: steady flowing river, medium distance") },
		{ TEXT("Water.Shore.Loop"),     TEXT("Water/Shore"),      Env, true,  true, 400.f, 4500.f, 0.60f, 0.f, 0.f, 1.5f, 1, TEXT("Mono loop: gentle lake water lapping at a bank") },
		{ TEXT("Water.Falls.Loop"),     TEXT("Water/River"),      Env, true,  true, 900.f, 9000.f, 1.00f, 0.f, 0.f, 2.0f, 1, TEXT("Mono loop: a waterfall pounding into a pool (shares the river recording)") },
		{ TEXT("Fire.Hearth.Loop"),     TEXT("Fire/Hearth"),      Env, true,  true, 150.f, 2200.f, 0.80f, 0.f, 0.f, 0.8f, 1, TEXT("Mono loop: log fire crackling in a stone hearth") },
		{ TEXT("Alchemy.Cauldron.Loop"),TEXT("Alchemy/Cauldron"), Env, true,  true, 100.f, 1500.f, 0.60f, 0.f, 0.f, 0.8f, 1, TEXT("Mono loop: thick liquid simmering and bubbling in iron") },
		{ TEXT("Wildlife.Birdsong"),    TEXT("Wildlife/Birdsong"),Env, false, true, 400.f, 7000.f, 0.60f, 0.04f, 0.25f, 0.f, 10, TEXT("One bird call or short phrase per file, European woodland species") },
		{ TEXT("Wildlife.Owl"),         TEXT("Wildlife/Owl"),     Env, false, true, 400.f, 9000.f, 0.60f, 0.03f, 0.20f, 0.f, 5, TEXT("One owl call per file") },
		{ TEXT("Foliage.Rustle"),       TEXT("Foliage/Rustle"),   Env, false, true, 300.f, 4000.f, 0.50f, 0.06f, 0.25f, 0.f, 6, TEXT("Short gust through leaves / small animal in undergrowth") },
		{ TEXT("Build.Settle.Wood"),    TEXT("Build/SettleWood"), Env, false, true, 200.f, 4500.f, 0.85f, 0.06f, 0.15f, 0.f, 6, TEXT("Heavy timber set down: creak and thud") },
		{ TEXT("Build.Settle.Stone"),   TEXT("Build/SettleStone"),Env, false, true, 200.f, 5500.f, 0.90f, 0.05f, 0.15f, 0.f, 6, TEXT("Stone block set down: grinding scrape and deep thud") },

		// --- Weather.
		{ TEXT("Weather.Wind.Light"),  TEXT("Weather/WindLight"),  Wea, true, false, 0.f, 0.f, 0.45f, 0.f, 0.f, 4.f, 1, TEXT("Stereo loop: light steady breeze, no gusts") },
		{ TEXT("Weather.Wind.Strong"), TEXT("Weather/WindStrong"), Wea, true, false, 0.f, 0.f, 0.70f, 0.f, 0.f, 4.f, 1, TEXT("Stereo loop: strong exposed mountain wind") },

		// --- Magic. Each spell has its own cast, sustain and residual sound.
		{ TEXT("Spell.Terraform.Cast"),    TEXT("Magic/Terraform/Cast"),    Mag, false, true, 300.f, 9000.f,  0.85f, 0.04f, 0.10f, 0.f,  5, TEXT("Earth magic ignites: low stone groan with an airy swell") },
		{ TEXT("Spell.Terraform.Loop"),    TEXT("Magic/Terraform/Loop"),    Mag, true,  true, 400.f, 12000.f, 0.85f, 0.f,   0.f,   0.25f, 1, TEXT("Mono loop: earth grinding and shifting, rock on rock") },
		{ TEXT("Spell.Terraform.Rumble"),  TEXT("Magic/Terraform/Rumble"),  Mag, true,  true, 800.f, 20000.f, 1.00f, 0.f,   0.f,   0.35f, 1, TEXT("Mono loop: sub-bass tectonic rumble (30-80 Hz weighted)") },
		{ TEXT("Spell.Terraform.Release"), TEXT("Magic/Terraform/Release"), Mag, false, true, 300.f, 9000.f,  0.80f, 0.04f, 0.10f, 0.f,  5, TEXT("Residual: ground settling, pebbles and dust falling") },
		{ TEXT("Spell.Growth.Cast"),       TEXT("Magic/Growth/Cast"),       Mag, false, true, 300.f, 7000.f,  0.80f, 0.04f, 0.10f, 0.f,  5, TEXT("Nature magic ignites: breathy organic swell") },
		{ TEXT("Spell.Growth.Loop"),       TEXT("Magic/Growth/Loop"),       Mag, true,  true, 400.f, 9000.f,  0.75f, 0.f,   0.f,   0.3f, 1, TEXT("Mono loop: wood creaking as it grows, leaves unfurling") },
		{ TEXT("Spell.Growth.Release"),    TEXT("Magic/Growth/Release"),    Mag, false, true, 300.f, 7000.f,  0.70f, 0.04f, 0.10f, 0.f,  5, TEXT("Residual: leaves settling, soft exhale") },
		{ TEXT("Spell.Growth.Clear"),      TEXT("Magic/Growth/Clear"),      Mag, false, true, 300.f, 9000.f,  0.85f, 0.04f, 0.10f, 0.f,  5, TEXT("Vegetation withering away: dry crackle and rush") },
		{ TEXT("Spell.Conjure.Place"),     TEXT("Magic/Conjure/Place"),     Mag, false, true, 200.f, 6000.f,  0.80f, 0.05f, 0.10f, 0.f,  6, TEXT("Matter snapping into existence: short airy implosion") },
		{ TEXT("Spell.Conjure.Dismiss"),   TEXT("Magic/Conjure/Dismiss"),   Mag, false, true, 200.f, 6000.f,  0.75f, 0.05f, 0.10f, 0.f,  5, TEXT("Matter dissolving: reversed shimmer into silence") },
		{ TEXT("Spell.Levitate.Grab"),     TEXT("Magic/Levitate/Grab"),     Mag, false, true, 200.f, 5000.f,  0.75f, 0.05f, 0.10f, 0.f,  5, TEXT("Air magic taking hold: quick rising whoosh") },
		{ TEXT("Spell.Levitate.Loop"),     TEXT("Magic/Levitate/Loop"),     Mag, true,  true, 200.f, 5000.f,  0.60f, 0.f,   0.f,   0.2f, 1, TEXT("Mono loop: suspended object, soft turbulent air hum") },
		{ TEXT("Spell.Levitate.Release"),  TEXT("Magic/Levitate/Release"),  Mag, false, true, 200.f, 5000.f,  0.70f, 0.05f, 0.10f, 0.f,  5, TEXT("Air magic letting go: falling whoosh") },
		{ TEXT("Spell.Summon.Cast"),       TEXT("Magic/Summon/Cast"),       Mag, false, true, 300.f, 9000.f,  0.90f, 0.03f, 0.08f, 0.f,  3, TEXT("Great working begins: deep building swell, 1-2 s") },
		{ TEXT("Spell.Summon.Impact"),     TEXT("Magic/Summon/Impact"),     Mag, false, true, 800.f, 25000.f, 1.00f, 0.03f, 0.08f, 0.f,  3, TEXT("A building arriving: heavy bass impact, timber and stone") },
		{ TEXT("Spell.Summon.Echo"),       TEXT("Magic/Summon/Echo"),       Mag, false, true, 2000.f, 60000.f, 0.80f, 0.03f, 0.08f, 0.f, 3, TEXT("Distant echo of the impact rolling off far hills") },
		{ TEXT("Spell.Blink.Depart"),      TEXT("Magic/Blink/Depart"),      Mag, false, true, 200.f, 6000.f,  0.80f, 0.05f, 0.10f, 0.f,  5, TEXT("Teleport out: sharp inward rush of air") },
		{ TEXT("Spell.Blink.Arrive"),      TEXT("Magic/Blink/Arrive"),      Mag, false, true, 200.f, 6000.f,  0.80f, 0.05f, 0.10f, 0.f,  5, TEXT("Teleport in: outward burst of displaced air") },
		{ TEXT("Spell.Fizzle"),            TEXT("Magic/Fizzle"),            Mag, false, true, 100.f, 3000.f,  0.60f, 0.06f, 0.10f, 0.f,  5, TEXT("Spell failing for lack of mana: sputter and fading breath") },

		// --- Mysteries.
		{ TEXT("Puzzle.Mechanism"), TEXT("Puzzle/Mechanism"), Env, false, true, 150.f, 4000.f, 0.80f, 0.05f, 0.12f, 0.f, 5, TEXT("Heavy stone turning on stone: short grinding rotation and a click") },
		{ TEXT("Puzzle.Activate"),  TEXT("Puzzle/Activate"),  Mag, false, true, 200.f, 5000.f, 0.75f, 0.04f, 0.10f, 0.f, 4, TEXT("An old enchantment waking: soft resonant chime with a breath of air") },
		{ TEXT("Puzzle.Fail"),      TEXT("Puzzle/Fail"),      Mag, false, true, 200.f, 4000.f, 0.65f, 0.04f, 0.10f, 0.f, 3, TEXT("An enchantment collapsing: falling tone guttering out into silence") },
		{ TEXT("Puzzle.Solve"),     TEXT("Puzzle/Solve"),     Mag, false, true, 400.f, 12000.f, 0.90f, 0.02f, 0.05f, 0.f, 3, TEXT("A sealed place opening: deep stone release under a rising, warm harmonic swell") },

		// --- Music: seamless stereo loops, 2 minutes or longer.
		{ TEXT("Music.Explore.Day"),   TEXT("Music/ExploreDay"),   Mus, true, false, 0.f, 0.f, 0.40f, 0.f, 0.f, 6.f, 1, TEXT("Sparse medieval-fantasy exploration score, daytime") },
		{ TEXT("Music.Explore.Night"), TEXT("Music/ExploreNight"), Mus, true, false, 0.f, 0.f, 0.35f, 0.f, 0.f, 6.f, 1, TEXT("Sparse medieval-fantasy exploration score, night") },
	};

	bool IsPlaying(const TWeakObjectPtr<UAudioComponent>& Voice)
	{
		const UAudioComponent* Component = Voice.Get();
		return Component && Component->IsPlaying();
	}
}

AWWAudioDirector::AWWAudioDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	for (float& Volume : CategoryVolumes)
	{
		Volume = 1.f;
	}
	Rng.Initialize(90210);
}

AWWAudioDirector* AWWAudioDirector::Get(const UObject* WorldContext)
{
	const AWWGameMode* Mode = AWWGameMode::Get(WorldContext);
	return Mode ? Mode->GetAudio() : nullptr;
}

const TArray<FWWSoundEventDef>& AWWAudioDirector::GetEventTable()
{
	static const TArray<FWWSoundEventDef> Table(GEventTable, UE_ARRAY_COUNT(GEventTable));
	return Table;
}

// ------------------------------------------------------------------- Loading

void AWWAudioDirector::Initialize(AWWGameMode* InGameMode)
{
	GameMode = InGameMode;
	LoadSettings();

	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	Registry.ScanPathsSynchronous({ FString(GAudioRoot) }, false);

	const TArray<FWWSoundEventDef>& Table = GetEventTable();
	InstalledEvents = 0;
	Loaded.Reset();
	for (int32 Index = 0; Index < Table.Num(); ++Index)
	{
		const FWWSoundEventDef& Def = Table[Index];
		FWWLoadedSoundEvent& Entry = Loaded.Add(FName(Def.Name));
		Entry.DefIndex = Index;

		TArray<FAssetData> Assets;
		Registry.GetAssetsByPath(FName(*FString::Printf(TEXT("%s/%s"), GAudioRoot, Def.Folder)), Assets, false);
		Assets.Sort([](const FAssetData& A, const FAssetData& B) { return A.AssetName.LexicalLess(B.AssetName); });
		for (const FAssetData& Asset : Assets)
		{
			USoundBase* Sound = Cast<USoundBase>(Asset.GetAsset());
			if (!Sound)
			{
				continue;
			}
			if (Def.bLoop)
			{
				if (USoundWave* Wave = Cast<USoundWave>(Sound))
				{
					Wave->bLooping = true;
				}
			}
			Entry.Sounds.Add(Sound);
		}

		if (Entry.Sounds.Num() > 0)
		{
			++InstalledEvents;
			if (Def.bSpatial)
			{
				Entry.Attenuation = MakeAttenuation(Def);
			}
		}
		else
		{
			UE_LOG(LogArcane, Log, TEXT("Audio: no files for '%s' - add %d sound(s) to %s/%s (%s)"),
				Def.Name, Def.WantedVariations, GAudioRoot, Def.Folder, Def.Brief);
		}
	}
	UE_LOG(LogArcane, Log, TEXT("Audio: %d of %d sound events have audio installed."), InstalledEvents, Table.Num());

	// Reverb presets, indexed by EAcousticSpace (Outdoors has none).
	auto MakeReverb = [this](float DecayTime, float Density, float Diffusion, float Gain, float GainHF, float LateGain, float ReflectionsDelay, float LateDelay)
	{
		UReverbEffect* Effect = NewObject<UReverbEffect>(this);
		Effect->DecayTime = DecayTime;
		Effect->Density = Density;
		Effect->Diffusion = Diffusion;
		Effect->Gain = Gain;
		Effect->GainHF = GainHF;
		Effect->LateGain = LateGain;
		Effect->ReflectionsDelay = ReflectionsDelay;
		Effect->LateDelay = LateDelay;
		return Effect;
	};
	ReverbPresets.Reset();
	ReverbPresets.Add(nullptr);
	ReverbPresets.Add(MakeReverb(0.55f, 0.9f, 0.85f, 0.30f, 0.45f, 0.9f, 0.005f, 0.010f));  // Room: small furnished timber interior
	ReverbPresets.Add(MakeReverb(2.80f, 1.0f, 1.00f, 0.32f, 0.60f, 1.2f, 0.020f, 0.030f));  // Hall: stone hall / castle
	ReverbPresets.Add(MakeReverb(4.50f, 1.0f, 0.75f, 0.35f, 0.75f, 1.4f, 0.040f, 0.060f));  // Cave: hard rock, long tail
}

USoundAttenuation* AWWAudioDirector::MakeAttenuation(const FWWSoundEventDef& Def)
{
	USoundAttenuation* Asset = NewObject<USoundAttenuation>(this);
	FSoundAttenuationSettings& S = Asset->Attenuation;

	// Distance.
	S.bAttenuate = true;
	S.AttenuationShape = EAttenuationShape::Sphere;
	S.AttenuationShapeExtents = FVector(Def.InnerRadius, 0.f, 0.f);
	S.FalloffDistance = Def.Falloff;
	S.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
	S.dBAttenuationAtMax = -60.f;

	// Direction.
	S.bSpatialize = true;
	S.SpatializationAlgorithm = bUseHRTF ? ESoundSpatializationAlgorithm::SPATIALIZATION_HRTF : ESoundSpatializationAlgorithm::SPATIALIZATION_Default;

	// Air absorption: distant sounds lose their high frequencies.
	S.bAttenuateWithLPF = true;
	S.LPFRadiusMin = Def.InnerRadius + Def.Falloff * 0.2f;
	S.LPFRadiusMax = Def.InnerRadius + Def.Falloff;
	S.LPFFrequencyAtMin = 20000.f;
	S.LPFFrequencyAtMax = 3500.f;

	// Orientation: sounds behind the listener are slightly quieter and lower priority.
	S.bEnableListenerFocus = true;
	S.FocusAzimuth = 40.f;
	S.NonFocusAzimuth = 130.f;
	S.FocusVolumeAttenuation = 1.f;
	S.NonFocusVolumeAttenuation = 0.8f;
	S.FocusPriorityScale = 1.f;
	S.NonFocusPriorityScale = 0.7f;

	// Occlusion: walls, doors, roofs and hillsides between source and listener muffle the sound.
	S.bEnableOcclusion = true;
	S.OcclusionTraceChannel = ECC_Visibility;
	S.OcclusionLowPassFilterFrequency = 900.f;
	S.OcclusionVolumeAttenuation = 0.45f;
	S.OcclusionInterpolationTime = 0.25f;
	S.bUseComplexCollisionForOcclusion = false;

	// Reverb: distant sounds are wetter than close ones.
	S.bEnableReverbSend = true;
	S.ReverbWetLevelMin = 0.25f;
	S.ReverbWetLevelMax = 0.85f;
	S.ReverbDistanceMin = Def.InnerRadius;
	S.ReverbDistanceMax = Def.InnerRadius + Def.Falloff;

	// Voice priority falls with distance, so nearby sounds win when the mix is busy.
	S.bEnablePriorityAttenuation = true;
	return Asset;
}

const FWWSoundEventDef* AWWAudioDirector::FindDef(FName Event) const
{
	const FWWLoadedSoundEvent* Entry = Loaded.Find(Event);
	return Entry && GetEventTable().IsValidIndex(Entry->DefIndex) ? &GetEventTable()[Entry->DefIndex] : nullptr;
}

FWWLoadedSoundEvent* AWWAudioDirector::FindLoaded(FName Event)
{
	FWWLoadedSoundEvent* Entry = Loaded.Find(Event);
	return Entry && Entry->Sounds.Num() > 0 ? Entry : nullptr;
}

USoundBase* AWWAudioDirector::PickVariation(FWWLoadedSoundEvent& Entry)
{
	const int32 Count = Entry.Sounds.Num();
	if (Count == 0)
	{
		return nullptr;
	}
	// Never repeat the last sound, and avoid the one before it when there is enough choice.
	int32 Pick = 0;
	if (Count > 1)
	{
		for (int32 Attempt = 0; Attempt < 8; ++Attempt)
		{
			Pick = Rng.RandRange(0, Count - 1);
			if (Pick != Entry.LastPlayed && (Count <= 2 || Pick != Entry.PlayedBefore))
			{
				break;
			}
		}
		if (Pick == Entry.LastPlayed)
		{
			Pick = (Pick + 1) % Count;
		}
	}
	Entry.PlayedBefore = Entry.LastPlayed;
	Entry.LastPlayed = Pick;
	return Entry.Sounds[Pick];
}

// ------------------------------------------------------------------- Playback

bool AWWAudioDirector::GetListener(FVector& OutLocation) const
{
	if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		OutLocation = Camera->GetCameraLocation();
		return true;
	}
	return false;
}

void AWWAudioDirector::PlayAt(FName Event, const FVector& Location, float VolumeScale, float PitchScale)
{
	FWWLoadedSoundEvent* Entry = FindLoaded(Event);
	if (!Entry || VolumeScale <= 0.f)
	{
		return;
	}
	const FWWSoundEventDef& Def = GetEventTable()[Entry->DefIndex];
	const float Mix = GetMix(Def.Category);
	if (Mix <= 0.001f)
	{
		return;
	}

	// Do not spend a voice on something too far away to hear.
	FVector Listener;
	if (Def.bSpatial && GetListener(Listener) && FVector::DistSquared(Listener, Location) > FMath::Square(Def.InnerRadius + Def.Falloff))
	{
		return;
	}

	// Voice budget per channel.
	TArray<TWeakObjectPtr<UAudioComponent>>& Channel = Voices[static_cast<int32>(Def.Category)];
	Channel.RemoveAllSwap([](const TWeakObjectPtr<UAudioComponent>& Voice) { return !IsPlaying(Voice); });
	if (Channel.Num() >= MaxVoicesPerCategory)
	{
		return;
	}

	USoundBase* Sound = PickVariation(*Entry);
	const float Volume = Def.Volume * VolumeScale * Mix * (1.f + Rng.FRandRange(-Def.VolumeJitter, Def.VolumeJitter));
	const float Pitch = PitchScale * (1.f + Rng.FRandRange(-Def.PitchJitter, Def.PitchJitter));

	UAudioComponent* Component = Def.bSpatial
		? UGameplayStatics::SpawnSoundAtLocation(this, Sound, Location, FRotator::ZeroRotator, Volume, Pitch, 0.f, Entry->Attenuation)
		: UGameplayStatics::SpawnSound2D(this, Sound, Volume, Pitch);
	if (Component)
	{
		Channel.Add(Component);
	}
}

void AWWAudioDirector::PlayDelayedAt(FName Event, const FVector& Location, float DelaySeconds, float VolumeScale)
{
	if (!FindLoaded(Event))
	{
		return;
	}
	FWWDelayedSound& Item = Delayed.AddDefaulted_GetRef();
	Item.Event = Event;
	Item.Location = Location;
	Item.VolumeScale = VolumeScale;
	Item.PlayTime = GetWorld()->GetTimeSeconds() + DelaySeconds;
}

void AWWAudioDirector::SustainLoop(FName Key, FName Event, const FVector& Location, float Volume, float HoldSeconds)
{
	FWWLoadedSoundEvent* Entry = FindLoaded(Event);
	if (!Entry)
	{
		return;
	}
	const FWWSoundEventDef& Def = GetEventTable()[Entry->DefIndex];

	FWWActiveLoop* Loop = Loops.Find(Key);
	if (Loop && Loop->Event != Event)
	{
		// The key now wants a different sound: let the old one fade under a private key.
		FWWActiveLoop Old = *Loop;
		Old.TargetVolume = 0.f;
		Old.ExpireTime = 0.0;
		Loops.Remove(Key);
		Loops.Add(FName(*FString::Printf(TEXT("%s_Fading_%d"), *Key.ToString(), Rng.RandRange(0, 1 << 30))), Old);
		Loop = nullptr;
	}

	if (!Loop)
	{
		if (Volume <= 0.001f)
		{
			return;
		}
		USoundBase* Sound = PickVariation(*Entry);
		UAudioComponent* Component = Def.bSpatial
			? UGameplayStatics::SpawnSoundAtLocation(this, Sound, Location, FRotator::ZeroRotator, 0.001f, 1.f, 0.f, Entry->Attenuation, nullptr, false)
			: UGameplayStatics::SpawnSound2D(this, Sound, 0.001f, 1.f, 0.f, nullptr, false, false);
		if (!Component)
		{
			return;
		}
		Loop = &Loops.Add(Key);
		Loop->Component = Component;
		Loop->Event = Event;
		Loop->CurrentVolume = 0.f;
	}

	Loop->TargetVolume = FMath::Clamp(Volume, 0.f, 2.f);
	Loop->ExpireTime = GetWorld()->GetTimeSeconds() + HoldSeconds;
	if (Def.bSpatial && Loop->Component)
	{
		Loop->Component->SetWorldLocation(Location);
	}
}

void AWWAudioDirector::UpdateLoops(float DeltaSeconds)
{
	const double Now = GetWorld()->GetTimeSeconds();
	for (auto It = Loops.CreateIterator(); It; ++It)
	{
		FWWActiveLoop& Loop = It.Value();
		const FWWSoundEventDef* Def = FindDef(Loop.Event);
		if (!Def || !Loop.Component)
		{
			It.RemoveCurrent();
			continue;
		}
		if (Now > Loop.ExpireTime)
		{
			Loop.TargetVolume = 0.f;
		}
		const float FadeRate = 1.f / FMath::Max(Def->FadeSeconds, 0.05f);
		Loop.CurrentVolume = FMath::FInterpConstantTo(Loop.CurrentVolume, Loop.TargetVolume, DeltaSeconds, FadeRate);

		if (Loop.CurrentVolume <= 0.001f && Loop.TargetVolume <= 0.001f)
		{
			Loop.Component->Stop();
			Loop.Component->DestroyComponent();
			It.RemoveCurrent();
			continue;
		}
		Loop.Component->SetVolumeMultiplier(FMath::Max(0.001f, Loop.CurrentVolume * Def->Volume * GetMix(Def->Category)));
	}
}

void AWWAudioDirector::UpdateDelayed()
{
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 Index = Delayed.Num() - 1; Index >= 0; --Index)
	{
		if (Now >= Delayed[Index].PlayTime)
		{
			const FWWDelayedSound Item = Delayed[Index];
			Delayed.RemoveAtSwap(Index);
			PlayAt(Item.Event, Item.Location, Item.VolumeScale);
		}
	}
}

void AWWAudioDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	FVector Listener;
	if (GetListener(Listener))
	{
		Enclosure = FMath::FInterpTo(Enclosure, EnclosureTarget, DeltaSeconds, 2.5f);

		AmbienceTimer -= DeltaSeconds;
		if (AmbienceTimer <= 0.f)
		{
			AmbienceTimer = 0.25f;
			UpdateAmbience(Listener);
		}
		SourceTimer -= DeltaSeconds;
		if (SourceTimer <= 0.f)
		{
			SourceTimer = 0.4f;
			UpdateWaterSource(Listener);
			UpdateFallSources(Listener);
			UpdatePieceSources(Listener);
		}
		AcousticsTimer -= DeltaSeconds;
		if (AcousticsTimer <= 0.f)
		{
			AcousticsTimer = 0.5f;
			UpdateAcoustics(Listener);
		}
		UpdateWildlife(Listener, DeltaSeconds);
	}

	UpdateDelayed();
	UpdateLoops(DeltaSeconds);
}

void AWWAudioDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (TPair<FName, FWWActiveLoop>& Pair : Loops)
	{
		if (Pair.Value.Component)
		{
			Pair.Value.Component->Stop();
		}
	}
	Loops.Reset();
	UGameplayStatics::DeactivateReverbEffect(this, GReverbTag);
	Super::EndPlay(EndPlayReason);
}

// ------------------------------------------------------------------- Ambience

void AWWAudioDirector::UpdateAmbience(const FVector& Listener)
{
	const AWWTerrain* Terrain = GameMode ? GameMode->GetTerrain() : nullptr;
	const AWWEnvironment* Environment = GameMode ? GameMode->GetEnvironment() : nullptr;

	const float Hour = Environment ? Environment->GetTimeOfDay() : 12.f;
	DayWeight = FMath::SmoothStep(5.f, 7.f, Hour) * (1.f - FMath::SmoothStep(18.5f, 20.5f, Hour));
	const float NightWeight = 1.f - DayWeight;

	const float Meadow = WWCore::MeadowMask(Listener.X * 0.01f, Listener.Y * 0.01f);
	const float Ground = Terrain ? Terrain->GetHeightAt(Listener.X, Listener.Y) : 0.f;
	// Exposure rises with altitude and with height above the ground (flying).
	const float ListenerZ = static_cast<float>(Listener.Z);
	const float Exposure = FMath::Max(FMath::SmoothStep(3000.f, 9000.f, ListenerZ), FMath::SmoothStep(1500.f, 8000.f, ListenerZ - Ground));
	ForestWeight = (1.f - Meadow) * (1.f - Exposure);
	const float MeadowWeight = Meadow * (1.f - Exposure);

	// Shelter turns the outdoors down and brings up the room tone.
	const float Outdoors = 1.f - 0.65f * Enclosure;
	const float Hold = 1.f;
	const FVector None = FVector::ZeroVector;

	SustainLoop(TEXT("Bed.ForestDay"),   TEXT("Ambience.Forest.Day"),   None, ForestWeight * DayWeight * Outdoors, Hold);
	SustainLoop(TEXT("Bed.ForestNight"), TEXT("Ambience.Forest.Night"), None, ForestWeight * NightWeight * Outdoors, Hold);
	SustainLoop(TEXT("Bed.MeadowDay"),   TEXT("Ambience.Meadow.Day"),   None, MeadowWeight * DayWeight * Outdoors, Hold);
	SustainLoop(TEXT("Bed.MeadowNight"), TEXT("Ambience.Meadow.Night"), None, MeadowWeight * NightWeight * Outdoors, Hold);
	SustainLoop(TEXT("Bed.Interior"),    TEXT("Ambience.Interior"),     None, Space == EAcousticSpace::Room ? Enclosure : 0.f, Hold);

	SustainLoop(TEXT("Bed.WindLight"),   TEXT("Weather.Wind.Light"),    None, (0.35f + 0.4f * (1.f - ForestWeight)) * (1.f - Exposure) * Outdoors, Hold);
	SustainLoop(TEXT("Bed.WindStrong"),  TEXT("Weather.Wind.Strong"),   None, Exposure * Outdoors, Hold);

	SustainLoop(TEXT("Music.Day"),   TEXT("Music.Explore.Day"),   None, DayWeight, Hold);
	SustainLoop(TEXT("Music.Night"), TEXT("Music.Explore.Night"), None, NightWeight, Hold);
}

void AWWAudioDirector::UpdateWaterSource(const FVector& Listener)
{
	const AWWTerrain* Terrain = GameMode ? GameMode->GetTerrain() : nullptr;
	if (!Terrain)
	{
		return;
	}

	// Find the nearest open water by sampling rings around the listener, so that
	// lakes and rivers the wizard digs are heard exactly like the original ones.
	static const float Rings[] = { 0.f, 500.f, 1200.f, 2400.f, 4000.f, 6000.f };
	bool bFound = false;
	FVector2D Nearest = FVector2D::ZeroVector;
	for (const float Radius : Rings)
	{
		const int32 Samples = Radius <= 0.f ? 1 : 16;
		for (int32 I = 0; I < Samples; ++I)
		{
			const float Angle = 2.f * PI * I / Samples;
			const FVector2D Point(Listener.X + FMath::Cos(Angle) * Radius, Listener.Y + FMath::Sin(Angle) * Radius);
			if (Terrain->IsInside(Point.X, Point.Y) && Terrain->GetHeightAt(Point.X, Point.Y) < Terrain->GetWaterLevel() - 25.f)
			{
				Nearest = Point;
				bFound = true;
				break;
			}
		}
		if (bFound)
		{
			break;
		}
	}
	if (!bFound)
	{
		return;
	}

	const bool bRiver = FMath::Abs(Nearest.X * 0.01f - WWCore::RiverCenterX(Nearest.Y * 0.01f)) < 40.f;
	SustainLoop(TEXT("Source.Water"), bRiver ? TEXT("Water.River.Loop") : TEXT("Water.Shore.Loop"),
		FVector(Nearest.X, Nearest.Y, Terrain->GetWaterLevel()), 1.f, 1.2f);
}

void AWWAudioDirector::UpdateFallSources(const FVector& Listener)
{
	// Each karst waterfall is heard from where it strikes the pool.
	const AWWKarst* Karst = GameMode ? GameMode->GetKarst() : nullptr;
	if (!Karst)
	{
		return;
	}
	const TArray<FVector>& Spots = Karst->GetFallSpots();
	for (int32 I = 0; I < Spots.Num(); ++I)
	{
		if (FVector::DistSquared(Spots[I], Listener) < FMath::Square(10000.f))
		{
			SustainLoop(FName(*FString::Printf(TEXT("Source.Falls.%d"), I)), TEXT("Water.Falls.Loop"), Spots[I] + FVector(0.f, 0.f, 150.f), 1.f, 1.2f);
		}
	}
}

void AWWAudioDirector::UpdatePieceSources(const FVector& Listener)
{
	// Fires and cauldrons are real positional sources: walk outside and close
	// to the wall and the hearth is heard muffled through it.
	static const FName FireplaceId(TEXT("Fireplace"));
	static const FName CauldronId(TEXT("Cauldron"));
	const float MaxDistSq = FMath::Square(3000.f);

	for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
	{
		if (It->IsGhost() || FVector::DistSquared(It->GetActorLocation(), Listener) > MaxDistSq)
		{
			continue;
		}
		const FName Id = It->GetDefId();
		if (Id == FireplaceId)
		{
			SustainLoop(It->GetFName(), TEXT("Fire.Hearth.Loop"), It->GetActorLocation() + FVector(0.f, 0.f, 40.f), 1.f, 1.2f);
		}
		else if (Id == CauldronId)
		{
			SustainLoop(It->GetFName(), TEXT("Alchemy.Cauldron.Loop"), It->GetActorLocation() + FVector(0.f, 0.f, 80.f), 1.f, 1.2f);
		}
	}
}

void AWWAudioDirector::UpdateWildlife(const FVector& Listener, float DeltaSeconds)
{
	// Individual calls from real positions in the trees keep the world alive
	// while the wizard stands still.
	WildlifeTimer -= DeltaSeconds;
	if (WildlifeTimer > 0.f)
	{
		return;
	}
	const float Activity = FMath::Max(ForestWeight, 0.15f);
	WildlifeTimer = Rng.FRandRange(2.5f, 8.f) / Activity;
	if (Enclosure > 0.85f)
	{
		return;
	}

	const AWWTerrain* Terrain = GameMode ? GameMode->GetTerrain() : nullptr;
	const float Angle = Rng.FRandRange(0.f, 2.f * PI);
	const float Distance = Rng.FRandRange(1200.f, 4500.f);
	FVector Location(Listener.X + FMath::Cos(Angle) * Distance, Listener.Y + FMath::Sin(Angle) * Distance, Listener.Z);
	if (Terrain)
	{
		if (Terrain->IsUnderWater(Location.X, Location.Y))
		{
			return;
		}
		Location.Z = Terrain->GetHeightAt(Location.X, Location.Y);
	}

	const float Roll = Rng.FRand();
	if (Roll < 0.3f)
	{
		PlayAt(TEXT("Foliage.Rustle"), Location + FVector(0.f, 0.f, 150.f));
	}
	else if (DayWeight > 0.5f)
	{
		PlayAt(TEXT("Wildlife.Birdsong"), Location + FVector(0.f, 0.f, Rng.FRandRange(400.f, 1100.f)));
	}
	else if (Roll < 0.6f)
	{
		PlayAt(TEXT("Wildlife.Owl"), Location + FVector(0.f, 0.f, Rng.FRandRange(500.f, 1000.f)));
	}
}

// ------------------------------------------------------------------ Acoustics

void AWWAudioDirector::UpdateAcoustics(const FVector& Listener)
{
	// Probe the surroundings: straight up and eight directions around. What the
	// probes hit, and how far away, decides the reverb for the space.
	UWorld* World = GetWorld();
	FCollisionQueryParams Query(FName(TEXT("WWAcoustics")), false);
	if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		Query.AddIgnoredActor(Pawn);
	}

	const float Reach = 3000.f;
	FHitResult Hit;
	const bool bRoof = World->LineTraceSingleByChannel(Hit, Listener, Listener + FVector(0.f, 0.f, Reach), ECC_Visibility, Query);
	const bool bBuiltRoof = bRoof && Cast<AWWBuildPiece>(Hit.GetActor()) != nullptr;
	const float RoofDistance = bRoof ? Hit.Distance : Reach;

	int32 WallHits = 0;
	float WallDistance = 0.f;
	for (int32 I = 0; I < 8; ++I)
	{
		const float Angle = 2.f * PI * I / 8.f;
		const FVector Direction(FMath::Cos(Angle), FMath::Sin(Angle), 0.12f);
		if (World->LineTraceSingleByChannel(Hit, Listener, Listener + Direction * Reach, ECC_Visibility, Query))
		{
			++WallHits;
			WallDistance += Hit.Distance;
		}
	}
	const float AverageWall = WallHits > 0 ? WallDistance / WallHits : Reach;

	EAcousticSpace NewSpace = EAcousticSpace::Outdoors;
	if (bRoof && WallHits >= 5)
	{
		const float Size = FMath::Max(AverageWall, RoofDistance);
		if (!bBuiltRoof)
		{
			NewSpace = EAcousticSpace::Cave;
		}
		else
		{
			NewSpace = Size < 700.f ? EAcousticSpace::Room : EAcousticSpace::Hall;
		}
	}
	EnclosureTarget = bRoof ? FMath::Clamp(WallHits / 8.f, 0.f, 1.f) : 0.f;
	ApplyAcousticSpace(NewSpace);
}

void AWWAudioDirector::ApplyAcousticSpace(EAcousticSpace NewSpace)
{
	if (NewSpace == Space)
	{
		return;
	}
	Space = NewSpace;
	UReverbEffect* Effect = ReverbPresets.IsValidIndex(static_cast<int32>(Space)) ? ReverbPresets[static_cast<int32>(Space)].Get() : nullptr;
	if (Effect)
	{
		UGameplayStatics::ActivateReverbEffect(this, Effect, GReverbTag, 1.f, 0.8f, 1.2f);
	}
	else
	{
		UGameplayStatics::DeactivateReverbEffect(this, GReverbTag);
	}
}

FString AWWAudioDirector::GetAcousticSpaceName() const
{
	switch (Space)
	{
	case EAcousticSpace::Room: return TEXT("Room");
	case EAcousticSpace::Hall: return TEXT("Hall");
	case EAcousticSpace::Cave: return TEXT("Cave");
	default:                   return TEXT("Open air");
	}
}

// ------------------------------------------------------------------------ Mix

void AWWAudioDirector::SetMasterVolume(float Volume)
{
	MasterVolume = FMath::Clamp(Volume, 0.f, 1.f);
	SaveSettings();
}

void AWWAudioDirector::SetCategoryVolume(EWWAudioCategory Category, float Volume)
{
	CategoryVolumes[static_cast<int32>(Category)] = FMath::Clamp(Volume, 0.f, 1.f);
	SaveSettings();
}

void AWWAudioDirector::MoveMixerRow(int32 Delta)
{
	MixerRow = ((MixerRow + Delta) % NumMixerRows() + NumMixerRows()) % NumMixerRows();
}

void AWWAudioDirector::AdjustMixerRow(float Delta)
{
	if (MixerRow == 0)
	{
		SetMasterVolume(MasterVolume + Delta);
	}
	else
	{
		const EWWAudioCategory Category = static_cast<EWWAudioCategory>(MixerRow - 1);
		SetCategoryVolume(Category, GetCategoryVolume(Category) + Delta);
	}
}

FString AWWAudioDirector::GetMixerRowLabel(int32 Row) const
{
	return Row == 0 ? FString(TEXT("Master")) : FString(WWNames::AudioCategory(static_cast<EWWAudioCategory>(Row - 1)));
}

float AWWAudioDirector::GetMixerRowValue(int32 Row) const
{
	return Row == 0 ? MasterVolume : CategoryVolumes[FMath::Clamp(Row - 1, 0, static_cast<int32>(EWWAudioCategory::Count) - 1)];
}

void AWWAudioDirector::LoadSettings()
{
	if (!GConfig)
	{
		return;
	}
	GConfig->GetFloat(GAudioConfigSection, TEXT("Master"), MasterVolume, GGameUserSettingsIni);
	GConfig->GetBool(GAudioConfigSection, TEXT("UseHRTF"), bUseHRTF, GGameUserSettingsIni);
	for (int32 I = 0; I < static_cast<int32>(EWWAudioCategory::Count); ++I)
	{
		GConfig->GetFloat(GAudioConfigSection, WWNames::AudioCategory(static_cast<EWWAudioCategory>(I)), CategoryVolumes[I], GGameUserSettingsIni);
		CategoryVolumes[I] = FMath::Clamp(CategoryVolumes[I], 0.f, 1.f);
	}
	MasterVolume = FMath::Clamp(MasterVolume, 0.f, 1.f);
}

void AWWAudioDirector::SaveSettings() const
{
	if (!GConfig)
	{
		return;
	}
	GConfig->SetFloat(GAudioConfigSection, TEXT("Master"), MasterVolume, GGameUserSettingsIni);
	GConfig->SetBool(GAudioConfigSection, TEXT("UseHRTF"), bUseHRTF, GGameUserSettingsIni);
	for (int32 I = 0; I < static_cast<int32>(EWWAudioCategory::Count); ++I)
	{
		GConfig->SetFloat(GAudioConfigSection, WWNames::AudioCategory(static_cast<EWWAudioCategory>(I)), CategoryVolumes[I], GGameUserSettingsIni);
	}
	GConfig->Flush(false, GGameUserSettingsIni);
}
