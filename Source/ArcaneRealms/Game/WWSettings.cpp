// Arcane Realms: The Worldweaver
#include "Game/WWSettings.h"

#include "ArcaneRealms.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* GControlsSection = TEXT("Worldweaver.Controls");

	WWSettings::FControls& Mutable()
	{
		static WWSettings::FControls C;
		static bool bLoaded = false;
		if (!bLoaded && GConfig)
		{
			bLoaded = true;
			GConfig->GetFloat(GControlsSection, TEXT("MouseSpeed"), C.MouseSpeed, GGameUserSettingsIni);
			GConfig->GetBool(GControlsSection, TEXT("InvertY"), C.bInvertY, GGameUserSettingsIni);
			GConfig->GetFloat(GControlsSection, TEXT("FieldOfView"), C.FieldOfView, GGameUserSettingsIni);
			C.MouseSpeed = FMath::Clamp(C.MouseSpeed, 0.25f, 3.f);
			C.FieldOfView = FMath::Clamp(C.FieldOfView, 60.f, 110.f);
		}
		return C;
	}

	void SaveControls()
	{
		const WWSettings::FControls& C = Mutable();
		GConfig->SetFloat(GControlsSection, TEXT("MouseSpeed"), C.MouseSpeed, GGameUserSettingsIni);
		GConfig->SetBool(GControlsSection, TEXT("InvertY"), C.bInvertY, GGameUserSettingsIni);
		GConfig->SetFloat(GControlsSection, TEXT("FieldOfView"), C.FieldOfView, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
		WWSettings::OnControlsChanged().Broadcast();
	}

	UGameUserSettings* Engine()
	{
		return GEngine ? GEngine->GetGameUserSettings() : nullptr;
	}

	void SetCVar(const TCHAR* Name, int32 Value)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Var->Set(Value, ECVF_SetByGameSetting);
		}
	}
}

namespace WWSettings
{
	const FControls& Controls() { return Mutable(); }

	void SetMouseSpeed(float Speed) { Mutable().MouseSpeed = FMath::Clamp(Speed, 0.25f, 3.f); SaveControls(); }
	void SetInvertY(bool bInvert) { Mutable().bInvertY = bInvert; SaveControls(); }
	void SetFieldOfView(float Degrees) { Mutable().FieldOfView = FMath::Clamp(Degrees, 60.f, 110.f); SaveControls(); }

	FSimpleMulticastDelegate& OnControlsChanged()
	{
		static FSimpleMulticastDelegate Delegate;
		return Delegate;
	}

	const TArray<EWindowMode::Type>& WindowModes()
	{
		static const TArray<EWindowMode::Type> List = { EWindowMode::Fullscreen, EWindowMode::WindowedFullscreen, EWindowMode::Windowed };
		return List;
	}

	const TCHAR* WindowModeName(EWindowMode::Type Mode)
	{
		switch (Mode)
		{
		case EWindowMode::Fullscreen: return TEXT("Full screen");
		case EWindowMode::WindowedFullscreen: return TEXT("Borderless window");
		default: return TEXT("Window");
		}
	}

	EWindowMode::Type GetWindowMode()
	{
		const UGameUserSettings* S = Engine();
		return S ? S->GetFullscreenMode() : EWindowMode::Windowed;
	}

	void SetWindowMode(EWindowMode::Type Mode)
	{
		if (UGameUserSettings* S = Engine())
		{
			S->SetFullscreenMode(Mode);
			if (Mode == EWindowMode::WindowedFullscreen)
			{
				// A borderless window covers the whole desktop.
				S->SetScreenResolution(S->GetDesktopResolution());
			}
			S->ApplyResolutionSettings(false);
			S->SaveSettings();
			UE_LOG(LogArcane, Log, TEXT("Window: %s, %dx%d"), WindowModeName(Mode), S->GetScreenResolution().X, S->GetScreenResolution().Y);
		}
	}

	TArray<FIntPoint> Resolutions()
	{
		TArray<FIntPoint> Found;
		UKismetSystemLibrary::GetSupportedFullscreenResolutions(Found);
		TArray<FIntPoint> Out;
		for (const FIntPoint& R : Found)
		{
			if (R.X >= 1024 && R.Y >= 600) { Out.AddUnique(R); }
		}
		Out.AddUnique(GetResolution());
		Out.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
		return Out;
	}

	FIntPoint GetResolution()
	{
		const UGameUserSettings* S = Engine();
		return S ? S->GetScreenResolution() : FIntPoint(1920, 1080);
	}

	void SetResolution(FIntPoint Resolution)
	{
		if (UGameUserSettings* S = Engine())
		{
			S->SetScreenResolution(Resolution);
			S->ApplyResolutionSettings(false);
			S->SaveSettings();
			UE_LOG(LogArcane, Log, TEXT("Resolution: %dx%d"), Resolution.X, Resolution.Y);
		}
	}

	bool GetVSync()
	{
		const UGameUserSettings* S = Engine();
		return S && S->IsVSyncEnabled();
	}

	void SetVSync(bool bOn)
	{
		SetCVar(TEXT("r.VSync"), bOn ? 1 : 0);
		if (UGameUserSettings* S = Engine())
		{
			S->SetVSyncEnabled(bOn);
			S->SaveSettings();
		}
	}

	const TArray<float>& FrameLimits()
	{
		static const TArray<float> List = { 30.f, 60.f, 90.f, 120.f, 144.f, 165.f, 240.f, 0.f };
		return List;
	}

	float GetFrameLimit()
	{
		const UGameUserSettings* S = Engine();
		return S ? S->GetFrameRateLimit() : 0.f;
	}

	void SetFrameLimit(float Limit)
	{
		if (GEngine) { GEngine->SetMaxFPS(Limit); }
		if (UGameUserSettings* S = Engine())
		{
			S->SetFrameRateLimit(Limit);
			S->SaveSettings();
		}
	}

	void ApplyStartup()
	{
		if (UGameUserSettings* S = Engine())
		{
			if (GEngine) { GEngine->SetMaxFPS(S->GetFrameRateLimit()); }
			SetCVar(TEXT("r.VSync"), S->IsVSyncEnabled() ? 1 : 0);
		}
		Mutable();
	}
}
