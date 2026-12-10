// Arcane Realms: The Worldweaver
#include "Game/WWCaptureDirector.h"

#include "ArcaneRealms.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Game/WWGameMode.h"
#include "Player/WWWizardCharacter.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RHI.h"
#include "RenderCore.h"
#include "UnrealClient.h"
#include "World/WWEnvironment.h"
#include "World/WWTerrain.h"

namespace
{
	// Seconds a view is held before its picture is taken (Lumen, shadows and streaming settle),
	// and after, so the file is written before the camera moves on.
	const float GSettleSeconds = 6.f;
	const float GAfterSeconds = 1.5f;
}

AWWCaptureDirector::AWWCaptureDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
}

FString AWWCaptureDirector::RequestedFolder()
{
	FString Value;
	if (FParse::Value(FCommandLine::Get(), TEXT("WWCapture="), Value))
	{
		return Value.TrimQuotes();
	}
	return FString();
}

void AWWCaptureDirector::BuildShots()
{
	// World positions in cm. The cottage stands at (0, 15 m), the wizard starts at (0, -3.5 m).
	Shots = {
		{ TEXT("01_start"),        9.5f,  FVector2D(0, 0),               0.f,    FVector2D(0, 0),            0.f,   true,  90.f },
		{ TEXT("02_cottage"),      9.5f,  FVector2D(-2400, -1800),       260.f,  FVector2D(0, 1500),         250.f, false, 70.f },
		{ TEXT("03_valley_high"),  9.5f,  FVector2D(-17000, -17000),     5500.f, FVector2D(2000, 3000),      0.f,   false, 75.f },
		{ TEXT("04_river"),        9.5f,  FVector2D(4200, -4500),        320.f,  FVector2D(8500, 2500),      0.f,   false, 75.f },
		{ TEXT("05_forest"),       9.5f,  FVector2D(-15000, 6000),       180.f,  FVector2D(-5000, 9000),     150.f, false, 80.f },
		{ TEXT("06_mountains"),    9.5f,  FVector2D(0, -6000),           450.f,  FVector2D(-3000, -24000),   2500.f, false, 70.f },
		{ TEXT("07_evening"),      17.5f, FVector2D(-17000, -17000),     5500.f, FVector2D(2000, 3000),      0.f,   false, 75.f },
		{ TEXT("08_misty_morning"), 6.7f, FVector2D(-2400, -1800),       260.f,  FVector2D(0, 1500),         250.f, false, 70.f },
		{ TEXT("09_night"),        23.0f, FVector2D(-2400, -1800),       260.f,  FVector2D(0, 1500),         250.f, false, 70.f },
		{ TEXT("10_meadow_close"), 9.5f, FVector2D(-2600, -2600),      150.f, FVector2D(-2100, -2100),     0.f,   false, 60.f },
		{ TEXT("11_forest_floor"), 9.5f, FVector2D(-15000, 6000),      160.f, FVector2D(-14400, 6500),     20.f,  false, 60.f },
		{ TEXT("12_night_sky"),    23.0f, FVector2D(4200, -4500),       320.f, FVector2D(8500, 2500),    3500.f, false, 80.f },
		{ TEXT("14_interior_night"), 22.5f, FVector2D(200, 1650),     185.f, FVector2D(-248, 1350),     90.f, false, 80.f },
		{ TEXT("15_interior_day"),   10.5f, FVector2D(-200, 1650),    185.f, FVector2D(200, 1250),      90.f, false, 80.f },
		{ TEXT("16_spell_night"),    23.0f, FVector2D(-1500, -1600),  220.f, FVector2D(-300, -400),     60.f, false, 70.f },
		{ TEXT("13_dawn_mist"),     7.0f, FVector2D(-17000, -17000),   5500.f, FVector2D(2000, 3000),       0.f, false, 75.f },
	};

	for (FShot& Shot : Shots)
	{
		if (Shot.Name == TEXT("16_spell_night"))
		{
			Shot.Spell = FLinearColor(0.35f, 0.95f, 0.45f, 1.f);   // nature magic
			Shot.SpellAt = FVector2D(-500, -600);
		}
	}

	// -WWCaptureSet=perf: five representative views for timing the graphics presets.
	FString PerfSet;
	if (FParse::Value(FCommandLine::Get(), TEXT("WWCaptureSet="), PerfSet) && PerfSet == TEXT("perf"))
	{
		const TArray<FString> Keep = { TEXT("02_cottage"), TEXT("03_valley_high"), TEXT("05_forest"), TEXT("10_meadow_close"), TEXT("14_interior_night") };
		Shots.RemoveAll([&Keep](const FShot& Shot) { return !Keep.Contains(Shot.Name); });
	}

	// -WWCaptureSet=wind: the same views three times a few seconds apart (plants should have moved).
	FString WindSet;
	if (FParse::Value(FCommandLine::Get(), TEXT("WWCaptureSet="), WindSet) && WindSet == TEXT("wind"))
	{
		const TArray<FShot> Base = { Shots[9], Shots[10], Shots[1] };
		Shots.Reset();
		for (const FShot& Shot : Base)
		{
			for (int32 I = 0; I < 3; ++I)
			{
				FShot Copy = Shot;
				Copy.Name = FString::Printf(TEXT("wind_%s_%d"), *Shot.Name, I);
				Shots.Add(Copy);
			}
		}
	}

	// -WWCaptureSet=ev: one day view and one night view at a ladder of fixed exposures.
	FString Set;
	if (FParse::Value(FCommandLine::Get(), TEXT("WWCaptureSet="), Set) && Set == TEXT("ev"))
	{
		Shots.Reset();
		for (int32 EV = -2; EV <= 10; EV += 2)
		{
			FShot Day { FString::Printf(TEXT("ev_day_%+03d"), EV), 9.5f, FVector2D(-2400, -1800), 260.f, FVector2D(0, 1500), 250.f, false, 70.f };
			Day.EV = static_cast<float>(EV);
			Shots.Add(Day);
			FShot Night { FString::Printf(TEXT("ev_night_%+03d"), EV - 6), 23.f, FVector2D(-2400, -1800), 260.f, FVector2D(0, 1500), 250.f, false, 70.f };
			Night.EV = static_cast<float>(EV - 6);
			Shots.Add(Night);
		}
	}
}

void AWWCaptureDirector::Begin(const FString& InFolder)
{
	Folder = FPaths::ConvertRelativePathToFull(InFolder);
	IFileManager::Get().MakeDirectory(*Folder, true);
	BuildShots();

	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (AHUD* Hud = PC->GetHUD())
		{
			Hud->bShowHUD = false;
		}
	}
	if (AWWGameMode* Mode = AWWGameMode::Get(this))
	{
		if (AWWEnvironment* Env = Mode->GetEnvironment())
		{
			Env->TimeScale = 0.f;
		}
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Camera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, Params);
	if (Camera)
	{
		Camera->GetCameraComponent()->bConstrainAspectRatio = false;
	}
	UE_LOG(LogArcane, Log, TEXT("Capture: %d views into %s"), Shots.Num(), *Folder);
	FFileHelper::SaveStringToFile(FString(TEXT("view,frame_ms,gpu_ms,game_ms,render_ms,frames\n")), *FPaths::Combine(Folder, TEXT("timings.csv")));
	Current = -1;
	Timer = 0.f;
	bTaken = true;
}

void AWWCaptureDirector::StartShot()
{
	const FShot& Shot = Shots[Current];
	AWWGameMode* Mode = AWWGameMode::Get(this);
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!Mode || !PC)
	{
		return;
	}
	if (AWWEnvironment* Env = Mode->GetEnvironment())
	{
		Env->SetExposureOverride(Shot.EV);
		Env->SetTimeOfDay(Shot.Hour);
	}
	if (Shot.bPawnView || !Camera)
	{
		PC->SetViewTarget(PC->GetPawn());
		return;
	}
	const AWWTerrain* Terrain = Mode->GetTerrain();
	auto Ground = [Terrain](const FVector2D& P)
	{
		return Terrain ? FMath::Max(Terrain->GetHeightAt(P.X, P.Y), Terrain->GetWaterLevel()) : 0.f;
	};
	const FVector Eye(Shot.Eye.X, Shot.Eye.Y, Ground(Shot.Eye) + Shot.EyeAboveGround);
	const FVector Target(Shot.Target.X, Shot.Target.Y, Ground(Shot.Target) + Shot.TargetAboveGround);
	Camera->SetActorLocationAndRotation(Eye, (Target - Eye).Rotation());
	Camera->GetCameraComponent()->SetFieldOfView(Shot.FieldOfView);
	PC->SetViewTarget(Camera);
}

void AWWCaptureDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Folder.IsEmpty())
	{
		return;
	}
	Timer += DeltaSeconds;
	if (!bTaken && Shots.IsValidIndex(Current) && Shots[Current].Spell.A > 0.f)
	{
		if (AWWWizardCharacter* Wizard = Cast<AWWWizardCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
		{
			const FShot& Shot = Shots[Current];
			const AWWGameMode* Mode = AWWGameMode::Get(this);
			const float Z = Mode && Mode->GetTerrain() ? Mode->GetTerrain()->GetHeightAt(Shot.SpellAt.X, Shot.SpellAt.Y) : 0.f;
			Wizard->SetCastGlow(FVector(Shot.SpellAt.X, Shot.SpellAt.Y, Z + 150.f), Shot.Spell);
		}
	}
	if (bTaken)
	{
		if (Current >= 0 && Timer < GAfterSeconds)
		{
			return;
		}
		++Current;
		if (!Shots.IsValidIndex(Current))
		{
			UE_LOG(LogArcane, Log, TEXT("Capture: done"));
			Folder.Empty();
			if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
			{
				PC->ConsoleCommand(TEXT("quit"));
			}
			return;
		}
		StartShot();
		Timer = 0.f;
		bTaken = false;
		return;
	}
	// Timings over the last two seconds before the picture (the view has settled by then).
	if (Timer >= GSettleSeconds - 2.f)
	{
		FrameMs += FApp::GetDeltaTime() * 1000.0;
		GpuMs += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0));
		GameMs += FPlatformTime::ToMilliseconds(GGameThreadTime);
		RenderMs += FPlatformTime::ToMilliseconds(GRenderThreadTime);
		++Frames;
	}
	if (Timer >= GSettleSeconds)
	{
		const FString File = FPaths::Combine(Folder, Shots[Current].Name + TEXT(".png"));
		if (Frames > 0)
		{
			const FString Line = FString::Printf(TEXT("%s,%.2f,%.2f,%.2f,%.2f,%d\n"), *Shots[Current].Name,
				FrameMs / Frames, GpuMs / Frames, GameMs / Frames, RenderMs / Frames, Frames);
			FFileHelper::SaveStringToFile(Line, *FPaths::Combine(Folder, TEXT("timings.csv")),
				FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
			UE_LOG(LogArcane, Log, TEXT("Capture timing %s"), *Line.TrimEnd());
		}
		FrameMs = GpuMs = GameMs = RenderMs = 0.0;
		Frames = 0;
		FScreenshotRequest::RequestScreenshot(File, false, false);
		UE_LOG(LogArcane, Log, TEXT("Capture: %s"), *File);
		bTaken = true;
		Timer = 0.f;
	}
}
