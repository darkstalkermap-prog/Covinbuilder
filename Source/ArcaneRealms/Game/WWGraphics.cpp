// Arcane Realms: The Worldweaver
#include "Game/WWGraphics.h"

#include "ArcaneRealms.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "RHI.h"
#include "Scalability.h"

namespace
{
	WWGraphics::EPreset GCurrent = WWGraphics::EPreset::Epic;
	const TCHAR* GSection = TEXT("ArcaneRealms.Graphics");

	struct FPresetDef
	{
		const TCHAR* Name;
		int32 Scalability;      // engine scalability level for every group (0 low .. 4 cinematic)
		float ScreenPercentage; // render resolution; TSR upscales to the window
		float GrassCell;        // cm between ground-cover candidates
		float GrassReach;       // cm where ground cover has faded out
	};
	const FPresetDef GPresets[] =
	{
		{ TEXT("Low"),       0,  50.f, 46.f, 2600.f },
		{ TEXT("Medium"),    1,  58.f, 34.f, 3400.f },
		{ TEXT("High"),      2,  67.f, 27.f, 4200.f },
		{ TEXT("Epic"),      3,  75.f, 24.f, 4800.f },
		{ TEXT("Cinematic"), 4, 100.f, 20.f, 6000.f },
	};
	static_assert(UE_ARRAY_COUNT(GPresets) == static_cast<int32>(WWGraphics::EPreset::Count), "one entry per preset");

	void SetCVar(const TCHAR* Name, float Value)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Var->Set(Value, ECVF_SetByGameSetting);
		}
	}
	void SetCVar(const TCHAR* Name, int32 Value)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Var->Set(Value, ECVF_SetByGameSetting);
		}
	}

	const FPresetDef& Def() { return GPresets[static_cast<int32>(GCurrent)]; }

	bool ParsePreset(const FString& Text, WWGraphics::EPreset& Out)
	{
		for (int32 I = 0; I < static_cast<int32>(WWGraphics::EPreset::Count); ++I)
		{
			if (Text.Equals(GPresets[I].Name, ESearchCase::IgnoreCase))
			{
				Out = static_cast<WWGraphics::EPreset>(I);
				return true;
			}
		}
		return false;
	}
}

namespace WWGraphics
{
	const TCHAR* Name(EPreset Preset)
	{
		return GPresets[FMath::Clamp(static_cast<int32>(Preset), 0, static_cast<int32>(EPreset::Count) - 1)].Name;
	}

	EPreset Current() { return GCurrent; }

	EPreset Next(EPreset Preset)
	{
		return static_cast<EPreset>((static_cast<int32>(Preset) + 1) % static_cast<int32>(EPreset::Count));
	}

	float GroundCoverCell() { return Def().GrassCell; }
	float GroundCoverReach() { return Def().GrassReach; }

	FSimpleMulticastDelegate& OnChanged()
	{
		static FSimpleMulticastDelegate Delegate;
		return Delegate;
	}

	EPreset Recommended(FString& OutReason)
	{
		FTextureMemoryStats Stats;
		RHIGetTextureMemoryStats(Stats);
		const double VramGB = Stats.DedicatedVideoMemory > 0 ? Stats.DedicatedVideoMemory / (1024.0 * 1024.0 * 1024.0) : 0.0;
		const FString Card = GRHIAdapterName;
		EPreset Pick = EPreset::Medium;
		if (GRHIDeviceIsIntegrated)
		{
			Pick = EPreset::Low;
		}
		else if (VramGB >= 11.5)
		{
			Pick = EPreset::Epic;      // e.g. Radeon RX 6800 (16 GB), RTX 3080 Ti / 4070 Ti and up
		}
		else if (VramGB >= 7.5)
		{
			Pick = EPreset::High;
		}
		else if (VramGB >= 3.5)
		{
			Pick = EPreset::Medium;
		}
		else if (VramGB > 0.0)
		{
			Pick = EPreset::Low;
		}
		OutReason = FString::Printf(TEXT("%s, %.1f GB video memory%s"), *Card, VramGB, GRHIDeviceIsIntegrated ? TEXT(", integrated") : TEXT(""));
		return Pick;
	}

	void Apply(EPreset Preset, bool bSave)
	{
		GCurrent = Preset;
		const FPresetDef& P = Def();

		Scalability::FQualityLevels Levels = Scalability::GetQualityLevels();
		Levels.SetFromSingleQualityLevel(P.Scalability);
		Scalability::SetQualityLevels(Levels);

		// Temporal Super Resolution (works on every vendor's card) upscales lower render resolutions.
		SetCVar(TEXT("r.AntiAliasingMethod"), 4);
		SetCVar(TEXT("r.ScreenPercentage"), P.ScreenPercentage);
		// Hardware ray-traced Lumen only at Cinematic, and only where the card can do it.
		SetCVar(TEXT("r.Lumen.HardwareRayTracing"), (Preset == EPreset::Cinematic && GRHISupportsRayTracing) ? 1 : 0);
		// The look this game wants at every level: no motion blur, colour fringing, lens flares or sharpening.
		SetCVar(TEXT("r.MotionBlurQuality"), 0);
		SetCVar(TEXT("r.SceneColorFringeQuality"), 0);
		SetCVar(TEXT("r.LensFlareQuality"), 0);
		SetCVar(TEXT("r.Tonemapper.Sharpen"), 0.f);

		if (bSave)
		{
			GConfig->SetString(GSection, TEXT("Preset"), P.Name, GGameUserSettingsIni);
			GConfig->Flush(false, GGameUserSettingsIni);
		}
		UE_LOG(LogArcane, Log, TEXT("Graphics preset: %s (scalability %d, %.0f%% resolution)"), P.Name, P.Scalability, P.ScreenPercentage);
		OnChanged().Broadcast();
	}

	void ApplyStartup()
	{
		// Development builds print "[VSM] Non-Nanite Marking Job Queue overflow" over the game when many build pieces
		// shadow one area. On overflow the shader marks those pages one thread at a time: same shadows, a little slower.
		// It is a note for engine programmers, not the player.
		if (IConsoleVariable* Cvar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.Virtual.AllowScreenOverflowMessages")))
		{
			Cvar->Set(0, ECVF_SetByCode);
		}
		FString Text;
		EPreset Preset;
		if (FParse::Value(FCommandLine::Get(), TEXT("WWPreset="), Text) && ParsePreset(Text, Preset))
		{
			Apply(Preset, false);
			return;
		}
		if (GConfig->GetString(GSection, TEXT("Preset"), Text, GGameUserSettingsIni) && ParsePreset(Text, Preset))
		{
			Apply(Preset, false);
			return;
		}
		FString Reason;
		Preset = Recommended(Reason);
		UE_LOG(LogArcane, Log, TEXT("Graphics: recommended %s for %s"), Name(Preset), *Reason);
		Apply(Preset, true);
	}
}
