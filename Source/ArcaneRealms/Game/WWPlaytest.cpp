// Arcane Realms: The Worldweaver
#include "Game/WWPlaytest.h"

#include "ArcaneRealms.h"
#include "Building/WWBuildPiece.h"
#include "Items/WWSatchelComponent.h"
#include "Knowledge/WWKnowledgeComponent.h"
#include "Magic/WWSpellbookComponent.h"
#include "Puzzle/WWPuzzle.h"
#include "Puzzle/WWPuzzleManager.h"
#include "Components/PointLightComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Game/WWGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Async/Async.h"
#include "HAL/FileManager.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Modules/ModuleManager.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Player/WWWizardCharacter.h"
#include "UnrealClient.h"
#include "UObject/UObjectIterator.h"
#include "Components/LocalFogVolumeComponent.h"
#include "World/WWEnvironment.h"
#include "World/WWTerrain.h"
#include "World/WWVegetationManager.h"

namespace
{
	// Seconds for streaming, Lumen and exposure before a script starts (-WWPlaytestSettle=<s> to stand longer).
	double GSettle = 6.0;
	const double GFrameStep = 1.0 / 30.0;  // footage: at most one picture per 1/30 s of game time
	float GMouseGain = 0.084f;              // degrees of turn per unit of mouse movement (learned as it goes)
	FRotator GLastRotation = FRotator::ZeroRotator;
	FVector2D GLastMouse = FVector2D::ZeroVector;
	// Footage frames are read back on the game thread and compressed on worker threads.
	TAtomic<int32> GFramesInFlight(0);
}

AWWPlaytest::AWWPlaytest()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
}

FString AWWPlaytest::RequestedFolder()
{
	FString Value;
	return FParse::Value(FCommandLine::Get(), TEXT("WWPlaytest="), Value) ? Value.TrimQuotes() : FString();
}

FString AWWPlaytest::RequestedSet()
{
	FString Value;
	return FParse::Value(FCommandLine::Get(), TEXT("WWPlaytestSet="), Value) ? Value.TrimQuotes().ToLower() : FString();
}

void AWWPlaytest::Begin(const FString& InFolder, const FString& InSet)
{
	FParse::Value(FCommandLine::Get(), TEXT("WWPlaytestSettle="), GSettle);
	FParse::Value(FCommandLine::Get(), TEXT("WWCmds="), TimedCommands, false);
	Folder = InFolder;
	Set = InSet;
	FString Frames;
	bFrames = !(FParse::Value(FCommandLine::Get(), TEXT("WWPlaytestFrames="), Frames) && Frames == TEXT("0"));
	IFileManager::Get().MakeDirectory(*FPaths::Combine(Folder, TEXT("frames_") + Set), true);
	FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
	ShotHandle = UGameViewportClient::OnScreenshotCaptured().AddUObject(this, &AWWPlaytest::OnShot);
	FrameTimes = TEXT("frame,seconds\n");
	Note(FString::Printf(TEXT("Playtest '%s' into %s (frames %s)"), *Set, *Folder, bFrames ? TEXT("on") : TEXT("off")));
	bWasForeground = FPlatformApplicationMisc::IsThisApplicationForeground();
	if (!bWasForeground)
	{
		Note(TEXT("the game window does not have the focus: another program is in front"));
	}
	static const TCHAR* Known[] = { TEXT("walk"), TEXT("edit"), TEXT("reload"), TEXT("tour"), TEXT("craft"), TEXT("craftload"),
		TEXT("grimoire"), TEXT("grimoireload"), TEXT("newworld"), TEXT("newworldload"), TEXT("mechanisms"), TEXT("mechanismsload"),
		TEXT("puzzles"), TEXT("interiors"), TEXT("underground"), TEXT("undergroundload"),
		TEXT("sculpt"), TEXT("sculptload"), TEXT("doors"), TEXT("menus"), TEXT("ashroad"), TEXT("ashroadload") };
	bool bKnown = false;
	for (const TCHAR* K : Known) { bKnown = bKnown || Set == K; }
	if (!bKnown)
	{
		Finish(false, FString::Printf(TEXT("unknown set '%s'"), *Set));
	}
}

// ------------------------------------------------------------------------------------------------ input

APlayerController* AWWPlaytest::Controller() const
{
	return UGameplayStatics::GetPlayerController(this, 0);
}

AWWWizardCharacter* AWWPlaytest::Wizard() const
{
	return Cast<AWWWizardCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
}

void AWWPlaytest::KeyEvent(const FKey& Key, bool bDown)
{
	APlayerController* PC = Controller();
	if (!PC)
	{
		return;
	}
	FViewport* Viewport = GEngine && GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
	const FInputDeviceId Device = IPlatformInputDeviceMapper::Get().GetPrimaryInputDeviceForUser(PC->GetPlatformUserId());
	const FInputKeyEventArgs Args(Viewport, Device, Key, bDown ? IE_Pressed : IE_Released, FPlatformTime::Cycles64());
	PC->InputKey(Args);
}

void AWWPlaytest::Hold(const FKey& Key) { KeyEvent(Key, true); HeldKeys.Add(Key); }
void AWWPlaytest::Let(const FKey& Key) { KeyEvent(Key, false); HeldKeys.Remove(Key); }

void AWWPlaytest::Tap(const FKey& Key)
{
	KeyEvent(Key, true);
	TapFrames.Add(Key, 3);
}

void AWWPlaytest::PumpTaps()
{
	TArray<FKey> Up;
	for (TPair<FKey, int32>& Pair : TapFrames)
	{
		if (--Pair.Value <= 0)
		{
			Up.Add(Pair.Key);
		}
	}
	for (const FKey& Key : Up)
	{
		TapFrames.Remove(Key);
		KeyEvent(Key, false);
	}
}

void AWWPlaytest::MouseMove(float DeltaX, float DeltaY)
{
	APlayerController* PC = Controller();
	if (!PC || (DeltaX == 0.f && DeltaY == 0.f))
	{
		return;
	}
	FViewport* Viewport = GEngine && GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
	const FInputDeviceId Device = IPlatformInputDeviceMapper::Get().GetPrimaryInputDeviceForUser(PC->GetPlatformUserId());
	const uint64 Now = FPlatformTime::Cycles64();
	const float Dt = FApp::GetDeltaTime();
	if (DeltaX != 0.f) { PC->InputKey(FInputKeyEventArgs(Viewport, Device, EKeys::MouseX, DeltaX, Dt, 1, Now)); }
	if (DeltaY != 0.f) { PC->InputKey(FInputKeyEventArgs(Viewport, Device, EKeys::MouseY, DeltaY, Dt, 1, Now)); }
}

float AWWPlaytest::TurnToward(const FVector& Target, float PitchDeg, float DeltaSeconds, float MaxDegPerSecond)
{
	APlayerController* PC = Controller();
	AWWWizardCharacter* W = Wizard();
	if (!PC || !W)
	{
		return 180.f;
	}
	const FRotator Now = PC->GetControlRotation();
	// Learn how far the game turned for the mouse movement sent last frame.
	const float SentX = GLastMouse.X;
	if (FMath::Abs(SentX) > 2.f)
	{
		const float Turned = FRotator::NormalizeAxis(Now.Yaw - GLastRotation.Yaw);
		const float Seen = Turned / SentX;
		if (Seen > 0.005f && Seen < 2.f)
		{
			GMouseGain = FMath::Lerp(GMouseGain, Seen, 0.3f);
		}
	}
	const FVector To = Target - W->GetActorLocation();
	const float WantYaw = FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
	const float YawErr = FRotator::NormalizeAxis(WantYaw - Now.Yaw);
	const float PitchErr = PitchDeg - FRotator::NormalizeAxis(Now.Pitch);
	const float Step = MaxDegPerSecond * DeltaSeconds;
	const float DX = FMath::Clamp(YawErr * 0.35f, -Step, Step) / GMouseGain;
	const float DY = FMath::Clamp(PitchErr * 0.35f, -Step, Step) / GMouseGain;
	MouseMove(DX, DY);
	GLastRotation = Now;
	GLastMouse = FVector2D(DX, DY);
	return FMath::Abs(YawErr);
}

float AWWPlaytest::AimAt(const FVector& GroundPoint, float DeltaSeconds)
{
	APlayerController* PC = Controller();
	AWWWizardCharacter* W = Wizard();
	if (!PC || !W || !PC->PlayerCameraManager)
	{
		return 1e9f;
	}
	// The aim ray is the camera's centre line (see AWWWizardCharacter::BuildSpellContext).
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	const FRotator Want = (GroundPoint - Eye).Rotation();
	const FVector Far = W->GetActorLocation() + FRotator(0.f, Want.Yaw, 0.f).Vector() * 100000.f;
	TurnToward(Far, Want.Pitch, DeltaSeconds, 90.f);
	FHitResult Hit;
	FCollisionQueryParams Query(FName(TEXT("PlaytestAim")), false, W);
	const FVector Dir = PC->GetControlRotation().Vector();
	if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Dir * 30000.f, ECC_Visibility, Query))
	{
		return FVector::Dist2D(Hit.ImpactPoint, GroundPoint);
	}
	return 1e9f;
}

// ------------------------------------------------------------------------------------------------ helpers

void AWWPlaytest::Record(float DeltaSeconds)
{
	// The engine's screenshot request hands the finished picture (world and HUD) to OnShot; it is
	// compressed to JPEG on a worker thread so the game keeps running at close to its own pace.
	if (!bFrames || Clock < NextFrame || FScreenshotRequest::IsScreenshotRequested() || !PendingFrame.IsEmpty() || GFramesInFlight.Load() > 6)
	{
		return;
	}
	NextFrame = Clock + GFrameStep;
	PendingFrame = FPaths::Combine(Folder, TEXT("frames_") + Set, FString::Printf(TEXT("f_%05d.jpg"), FrameIndex));
	FrameTimes += FString::Printf(TEXT("%d,%.3f\n"), FrameIndex, Clock);
	++FrameIndex;
	FScreenshotRequest::RequestScreenshot(true);
}

void AWWPlaytest::OnShot(int32 Width, int32 Height, const TArray<FColor>& Colors)
{
	if (PendingFrame.IsEmpty())
	{
		return;
	}
	const FString File = PendingFrame;
	PendingFrame.Reset();
	++GFramesInFlight;
	Async(EAsyncExecution::ThreadPool, [Pixels = Colors, Width, Height, File]()
	{
		IImageWrapperModule& Images = FModuleManager::GetModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
		TSharedPtr<IImageWrapper> Jpeg = Images.CreateImageWrapper(EImageFormat::JPEG);
		if (Jpeg.IsValid() && Pixels.Num() == Width * Height
			&& Jpeg->SetRaw(Pixels.GetData(), Pixels.Num() * sizeof(FColor), Width, Height, ERGBFormat::BGRA, 8))
		{
			FFileHelper::SaveArrayToFile(Jpeg->GetCompressed(88), *File);
		}
		--GFramesInFlight;
	});
}

void AWWPlaytest::EndPlay(const EEndPlayReason::Type Reason)
{
	UGameViewportClient::OnScreenshotCaptured().Remove(ShotHandle);
	WaitForFrames();
	Super::EndPlay(Reason);
}

void AWWPlaytest::Note(const FString& Line)
{
	UE_LOG(LogArcane, Log, TEXT("Playtest: %s"), *Line);
	Log += FString::Printf(TEXT("[%6.2f] %s\n"), Clock, *Line);
}

void AWWPlaytest::Finish(bool bPass, const FString& Why)
{
	if (bDone)
	{
		return;
	}
	bDone = true;
	Note(FString::Printf(TEXT("PLAYTEST %s %s: %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), *Set, *Why));
	FFileHelper::SaveStringToFile(Log, *FPaths::Combine(Folder, FString::Printf(TEXT("result_%s.txt"), *Set)));
	FFileHelper::SaveStringToFile(FrameTimes, *FPaths::Combine(Folder, TEXT("frames_") + Set + TEXT(".csv")));
	WaitForFrames();
}

void AWWPlaytest::WaitForFrames()
{
	for (int32 Tries = 0; Tries < 500 && GFramesInFlight.Load() > 0; ++Tries)
	{
		FPlatformProcess::Sleep(0.01f);
	}
}

void AWWPlaytest::Quit()
{
	WaitForFrames();
	if (APlayerController* PC = Controller())
	{
		PC->ConsoleCommand(TEXT("quit"));
	}
}

int32 AWWPlaytest::CountPieces() const
{
	int32 Count = 0;
	for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
	{
		if (!It->IsGhost() && !It->IsActorBeingDestroyed())
		{
			++Count;
		}
	}
	return Count;
}

FVector AWWPlaytest::Ground(const FVector2D& At) const
{
	const AWWGameMode* Mode = AWWGameMode::Get(this);
	const AWWTerrain* Terrain = Mode ? Mode->GetTerrain() : nullptr;
	return FVector(At.X, At.Y, Terrain ? Terrain->GetHeightAt(At.X, At.Y) : 0.f);
}

// ------------------------------------------------------------------------------------------------ tick

void AWWPlaytest::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Folder.IsEmpty())
	{
		return;
	}
	Clock += DeltaSeconds;
	PhaseClock += DeltaSeconds;
	// When another program takes the focus, Unreal lets go of every held key (a scripted walk stops), and the game
	// view takes the mouse. Say so in the result and hold the keys again (the clicks let go of the mouse first).
	const bool bForeground = FPlatformApplicationMisc::IsThisApplicationForeground();
	if (bForeground != bWasForeground)
	{
		bWasForeground = bForeground;
		Note(FString::Printf(TEXT("the game window %s (%d held keys pressed again)"),
			bForeground ? TEXT("has the focus again") : TEXT("lost the focus to another program"), HeldKeys.Num()));
		for (const FKey& Key : HeldKeys) { KeyEvent(Key, true); }
	}
	PumpTaps();
	// Debug: -WWCmds=2=ww.Tune~SkyNight~0.5;5=ShowFlag.Fog~0 runs (~ for a space) console commands at those playtest seconds.
	if (!TimedCommands.IsEmpty() && Controller())
	{
		TArray<FString> Items;
		TimedCommands.ParseIntoArray(Items, TEXT(";"));
		for (const FString& Item : Items)
		{
			FString When, Command;
			if (Item.Split(TEXT("="), &When, &Command))
			{
				const double At = FCString::Atod(*When);
				if (Clock >= At && Clock - DeltaSeconds < At)
				{
					Command.ReplaceInline(TEXT("~"), TEXT(" "));   // no spaces on the command line
					Controller()->ConsoleCommand(Command);
					Note(FString::Printf(TEXT("command: %s"), *Command));
				}
			}
		}
	}
	if (bDone)
	{
		// Leave a moment for the last picture and the log, then quit (the edit set quits through the game).
		const bool bQuitsItself = Set == TEXT("edit") || Set == TEXT("craft") || Set == TEXT("grimoire") || Set == TEXT("newworld") || Set == TEXT("mechanisms") || Set == TEXT("puzzles") || Set == TEXT("interiors") || Set == TEXT("underground") || Set == TEXT("sculpt") || Set == TEXT("menus") || Set == TEXT("ashroad");
		if (PhaseClock > 1.5 && !bQuitsItself)
		{
			Folder.Empty();
			Quit();
		}
		else if (PhaseClock > 10.0 && bQuitsItself)
		{
			Note(TEXT("the game did not quit after Esc + Enter"));
			FFileHelper::SaveStringToFile(Log, *FPaths::Combine(Folder, FString::Printf(TEXT("result_%s.txt"), *Set)));
			Folder.Empty();
			Quit();
		}
		return;
	}
	Record(DeltaSeconds);
	if (Set == TEXT("walk")) { TickWalk(DeltaSeconds); }
	else if (Set == TEXT("edit")) { TickEdit(DeltaSeconds); }
	else if (Set == TEXT("reload")) { TickReload(DeltaSeconds); }
	else if (Set == TEXT("tour")) { TickTour(DeltaSeconds); }
	else if (Set == TEXT("craft")) { TickCraft(DeltaSeconds); }
	else if (Set == TEXT("craftload")) { TickCraftLoad(DeltaSeconds); }
	else if (Set == TEXT("grimoire")) { TickGrimoire(DeltaSeconds); }
	else if (Set == TEXT("grimoireload")) { TickGrimoireLoad(DeltaSeconds); }
	else if (Set == TEXT("newworld")) { TickNewWorld(DeltaSeconds); }
	else if (Set == TEXT("newworldload")) { TickNewWorldLoad(DeltaSeconds); }
	else if (Set == TEXT("mechanisms")) { TickMechanisms(DeltaSeconds); }
	else if (Set == TEXT("mechanismsload")) { TickMechanismsLoad(DeltaSeconds); }
	else if (Set == TEXT("puzzles")) { TickPuzzles(DeltaSeconds); }
	else if (Set == TEXT("interiors")) { TickInteriors(DeltaSeconds); }
	else if (Set == TEXT("underground")) { TickUnderground(DeltaSeconds); }
	else if (Set == TEXT("undergroundload")) { TickUndergroundLoad(DeltaSeconds); }
	else if (Set == TEXT("sculpt")) { TickSculpt(DeltaSeconds); }
	else if (Set == TEXT("sculptload")) { TickSculptLoad(DeltaSeconds); }
	else if (Set == TEXT("doors")) { TickDoors(DeltaSeconds); }
	else if (Set == TEXT("menus")) { TickMenus(DeltaSeconds); }
	else if (Set == TEXT("ashroad")) { TickAshroad(DeltaSeconds); }
	else if (Set == TEXT("ashroadload")) { TickAshroadLoad(DeltaSeconds); }
	if (Clock > (Set == TEXT("doors") ? 600.0 : 240.0))
	{
		Finish(false, TEXT("timed out"));
		PhaseClock = 0.0;
	}
}

// ------------------------------------------------------------------------------------------------ walk

bool AWWPlaytest::PlanWalk()
{
	AWWGameMode* Mode = AWWGameMode::Get(this);
	AWWWizardCharacter* W = Wizard();
	if (!Mode || !W || !Mode->GetTerrain() || !Mode->GetVegetation())
	{
		return false;
	}
	// The cottage's doorway: the WallDoor piece nearest the cottage's spot; inside = toward its neighbours.
	AWWBuildPiece* Door = nullptr;
	for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
	{
		if (!It->IsGhost() && It->GetDefId() == FName(TEXT("WallDoor"))
			&& (!Door || FVector::Dist2D(It->GetActorLocation(), FVector(0, 1500, 0)) < FVector::Dist2D(Door->GetActorLocation(), FVector(0, 1500, 0))))
		{
			Door = *It;
		}
	}
	if (!Door)
	{
		Note(TEXT("no cottage door found"));
		return false;
	}
	const FVector DoorAt = Door->GetActorLocation();
	FVector Sum = FVector::ZeroVector;
	int32 Near = 0;
	for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
	{
		if (!It->IsGhost() && FVector::Dist2D(It->GetActorLocation(), DoorAt) < 450.f)
		{
			Sum += It->GetActorLocation();
			++Near;
		}
	}
	CottageCentre = Sum / FMath::Max(1, Near);
	const FVector Out = FVector(DoorAt.X - CottageCentre.X, DoorAt.Y - CottageCentre.Y, 0.f).GetSafeNormal();

	// The nearest real forest in front of the house: most trees within 15 m of a clear spot.
	TArray<FWWPlant> Plants;
	Mode->GetVegetation()->GetAllPlants(Plants);
	TArray<FVector2D> Trees;
	for (const FWWPlant& Plant : Plants)
	{
		const EWWSpecies Kind = static_cast<EWWSpecies>(Plant.Species);
		if ((Kind == EWWSpecies::Pine || Kind == EWWSpecies::Oak) && Plant.Growth > 0.6f)
		{
			Trees.Add(Plant.Position);
		}
	}
	const AWWTerrain* Terrain = Mode->GetTerrain();
	FVector2D Best = FVector2D::ZeroVector;
	float BestScore = -1.f;
	int32 BestTrees = 0;
	for (float Radius = 2500.f; Radius <= 15000.f; Radius += 500.f)
	{
		for (int32 A = 0; A < 72; ++A)
		{
			const float Angle = A * 5.f;
			const FVector2D P = FVector2D(DoorAt) + FVector2D(FMath::Cos(FMath::DegreesToRadians(Angle)), FMath::Sin(FMath::DegreesToRadians(Angle))) * Radius;
			const FVector2D Dir = (P - FVector2D(DoorAt)).GetSafeNormal();
			if (Terrain->GetHeightAt(P.X, P.Y) < Terrain->GetWaterLevel() + 80.f)
			{
				continue;
			}
			int32 Count = 0;
			float Closest = 1e9f;
			for (const FVector2D& T : Trees)
			{
				const float D = FVector2D::Distance(T, P);
				Closest = FMath::Min(Closest, D);
				Count += D < 1500.f ? 1 : 0;
			}
			if (Closest < 250.f || Count < 10)
			{
				continue;
			}
			// Prefer near woods, and woods on the door's side of the house.
			const float Score = Count - Radius * 0.002f + 4.f * FVector2D::DotProduct(Dir, FVector2D(Out));
			if (Score > BestScore)
			{
				BestScore = Score;
				Best = P;
				BestTrees = Count;
			}
		}
	}
	if (BestScore < 0.f)
	{
		Note(TEXT("no forest found within 150 m of the cottage door"));
		return false;
	}
	const FVector Start = Ground(Best) + FVector(0, 0, 120.f);
	W->SetActorLocation(Start, false, nullptr, ETeleportType::TeleportPhysics);
	const FRotator Face = FVector(DoorAt.X - Start.X, DoorAt.Y - Start.Y, 0.f).Rotation();
	W->SetActorRotation(FRotator(0.f, Face.Yaw, 0.f));
	if (APlayerController* PC = Controller())
	{
		PC->SetControlRotation(FRotator(-8.f, Face.Yaw, 0.f));
	}
	Waypoints.Reset();
	// Coming from behind or beside the house: go round it, on the side nearer the start.
	const FVector2D FromHouse = (Best - FVector2D(CottageCentre)).GetSafeNormal();
	if (FVector2D::DotProduct(FromHouse, FVector2D(Out)) < 0.3f)
	{
		FVector2D Side(-Out.Y, Out.X);
		if (FVector2D::DotProduct(Side, FromHouse) < 0.f)
		{
			Side = -Side;
		}
		const FVector2D Corner = FVector2D(CottageCentre) + Side * 800.f + FVector2D(Out) * 300.f;
		Waypoints.Add(Ground(Corner));
	}
	Waypoints.Append({
		DoorAt + Out * 600.f,
		DoorAt + Out * 140.f,
		DoorAt,
		DoorAt - Out * 230.f,
	});
	Note(FString::Printf(TEXT("forest start (%.0f, %.0f), %d trees within 15 m, %.1f m from the door; door at (%.0f, %.0f), cottage centre (%.0f, %.0f)"),
		Best.X, Best.Y, BestTrees, FVector2D::Distance(Best, FVector2D(DoorAt)) / 100.f, DoorAt.X, DoorAt.Y, CottageCentre.X, CottageCentre.Y));
	return true;
}

void AWWPlaytest::TickWalk(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	if (!W)
	{
		return;
	}
	if (Phase == 0)
	{
		if (!PlanWalk())
		{
			Finish(false, TEXT("could not plan the walk"));
			return;
		}
		if (AWWGameMode* Mode = AWWGameMode::Get(this))
		{
			FString Hour;
			float H = 10.5f;
			if (FParse::Value(FCommandLine::Get(), TEXT("WWPlaytestHour="), Hour)) { H = FCString::Atof(*Hour); }
			if (Mode->GetEnvironment())
			{
				Mode->GetEnvironment()->SetTimeOfDay(H);
				Mode->GetEnvironment()->TimeScale = 0.f;
			}
			Note(FString::Printf(TEXT("hour %.1f"), H));
		}
		Phase = 1;
		PhaseClock = 0.0;
		return;
	}
	if (Phase == 1)
	{
		// Stand in the forest while the world settles, looking about a little.
		FString FlagList;
		if (FParse::Value(FCommandLine::Get(), TEXT("WWProbeFlags="), FlagList, false))
		{
			// Debug: each listed show flag off for 0.6 s in turn while the walk settles (logged), to find
			// which engine feature draws something odd. E.g. -WWProbeFlags=VolumetricCloud,SkyLighting,Fog
			TArray<FString> Flags;
			FlagList.ParseIntoArray(Flags, TEXT(","));
			for (int32 I = 0; I < Flags.Num() && I < 6; ++I)
			{
				const double On = 0.6 + I * 0.8, Off = On + 0.6;
				if (PhaseClock > On && PhaseClock - DeltaSeconds <= On) { Controller()->ConsoleCommand(FString::Printf(TEXT("ShowFlag.%s 0"), *Flags[I])); Note(FString::Printf(TEXT("probe flag %s off"), *Flags[I])); }
				if (PhaseClock > Off && PhaseClock - DeltaSeconds <= Off) { Controller()->ConsoleCommand(FString::Printf(TEXT("ShowFlag.%s 2"), *Flags[I])); Note(FString::Printf(TEXT("probe flag %s back"), *Flags[I])); }
			}
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("WWProbe")) && PhaseClock > 1.4 && PhaseClock - DeltaSeconds <= 1.4)
		{
			APlayerController* PC = Controller();
			// Debug: what lies under a screen pixel (-WWProbeX= -WWProbeY=, in 1280 x 720 terms).
			float PX = 170.f, PY = 190.f;
			FParse::Value(FCommandLine::Get(), TEXT("WWProbeX="), PX);
			FParse::Value(FCommandLine::Get(), TEXT("WWProbeY="), PY);
			int32 VX = 0, VY = 0;
			PC->GetViewportSize(VX, VY);
			FVector From, Dir;
			PC->DeprojectScreenPositionToWorld(PX * VX / 1280.f, PY * VY / 720.f, From, Dir);
			TArray<FHitResult> Hits;
			GetWorld()->LineTraceMultiByChannel(Hits, From, From + Dir * 60000.f, ECC_Camera, FCollisionQueryParams(NAME_None, true));
			FHitResult One;
			if (GetWorld()->LineTraceSingleByChannel(One, From, From + Dir * 60000.f, ECC_Visibility, FCollisionQueryParams(NAME_None, true))) { Hits.Add(One); }
			for (const FHitResult& H : Hits)
			{
				Note(FString::Printf(TEXT("probe hit %s / %s at %.0f m"), *GetNameSafe(H.GetActor()), *GetNameSafe(H.GetComponent()), H.Distance / 100.f));
			}
			for (TObjectIterator<ULocalFogVolumeComponent> It; It; ++It)
			{
				if (It->GetWorld() != GetWorld() || !It->IsRegistered()) { continue; }
				const FVector Half = It->GetComponentScale() * ULocalFogVolumeComponent::GetBaseVolumeSize() * 0.5f;
				const FBox Box(It->GetComponentLocation() - FVector(Half.GetMax()), It->GetComponentLocation() + FVector(Half.GetMax()));
				FVector HitAt, Normal; float Time;
				if (FMath::LineExtentBoxIntersection(Box, From, From + Dir * 60000.f, FVector::ZeroVector, HitAt, Normal, Time))
				{
					Note(FString::Printf(TEXT("probe fog %s at %.0f m: centre %s, half size %s, radial %.3f, height %.3f, emissive %s, visible %d"),
						*GetNameSafe(It->GetOwner()), Time * 600.f, *It->GetComponentLocation().ToCompactString(), *Half.ToCompactString(),
						It->RadialFogExtinction, It->HeightFogExtinction, *It->FogEmissive.ToString(), It->IsVisible() ? 1 : 0));
				}
			}
			for (TObjectIterator<UPrimitiveComponent> It; It; ++It)
			{
				if (It->GetWorld() != GetWorld() || !It->IsRegistered() || !It->IsVisible()) { continue; }
				const FBox Box = It->Bounds.GetBox();
				if (Box.GetExtent().GetMax() > 20000.f) { continue; }
				FVector HitAt, Normal; float Time;
				if (FMath::LineExtentBoxIntersection(Box, From, From + Dir * 60000.f, FVector::ZeroVector, HitAt, Normal, Time))
				{
					const FString Cls = It->GetClass()->GetName();
					if (!Cls.Contains(TEXT("Instanced")) || Time * 600.f > 25.f)
					{
						Note(FString::Printf(TEXT("probe passes %s %s (%s) at %.0f m, size %.0f m"), *GetNameSafe(It->GetOwner()), *It->GetName(), *Cls, Time * 600.f, Box.GetSize().GetMax() / 100.f));
					}
				}
			}
		}
		if (PhaseClock > GSettle)
		{
			Phase = 2;
			PhaseClock = 0.0;
			WalkStart = Clock;
			Hold(EKeys::W);
			Note(TEXT("walking (W held)"));
		}
		return;
	}
	if (Phase == 2)
	{
		FrameMs.Add(DeltaSeconds * 1000.f);
		const FVector At = W->GetActorLocation();
		const FVector Target = Waypoints[Waypoint];
		const float Dist = FVector::Dist2D(At, Target);
		const bool bLast = Waypoint == Waypoints.Num() - 1;
		const int32 FromEnd = Waypoints.Num() - 1 - Waypoint;
		const float Reach = FromEnd <= 2 ? 60.f : 150.f;
		// Sprint across open ground, walk the last stretch to the house.
		const bool bSprint = FromEnd >= 3 && Dist > 1500.f;
		static bool bSprinting = false;
		if (bSprint != bSprinting)
		{
			bSprint ? Hold(EKeys::LeftShift) : Let(EKeys::LeftShift);
			bSprinting = bSprint;
		}
		if (SidestepFor > 0.f)
		{
			SidestepFor -= DeltaSeconds;
			if (SidestepFor <= 0.f)
			{
				Let(bSidestepRight ? EKeys::D : EKeys::A);
				bSidestepRight = !bSidestepRight;
			}
		}
		else
		{
			TurnToward(Target, -8.f, DeltaSeconds);
		}
		const float Speed = W->GetVelocity().Size2D();
		StuckFor = Speed < 60.f ? StuckFor + DeltaSeconds : 0.f;
		if (StuckFor > 1.f && SidestepFor <= 0.f)
		{
			++Sidesteps;
			StuckFor = 0.f;
			SidestepFor = 0.7f;
			Hold(bSidestepRight ? EKeys::D : EKeys::A);
			Note(FString::Printf(TEXT("stuck at (%.0f, %.0f, %.0f) heading for waypoint %d: sidestep %s"), At.X, At.Y, At.Z, Waypoint, bSidestepRight ? TEXT("right") : TEXT("left")));
		}
		if (Dist < Reach)
		{
			Note(FString::Printf(TEXT("reached waypoint %d at (%.0f, %.0f, %.0f) after %.1f s"), Waypoint, At.X, At.Y, At.Z, Clock - WalkStart));
			if (bLast)
			{
				Let(EKeys::W);
				Let(EKeys::LeftShift);
				Phase = 3;
				PhaseClock = 0.0;
				return;
			}
			++Waypoint;
		}
		if (Sidesteps > 10 || Clock - WalkStart > 120.0)
		{
			Let(EKeys::W);
			Finish(false, FString::Printf(TEXT("did not reach the room (waypoint %d, %d sidesteps)"), Waypoint, Sidesteps));
			PhaseClock = 0.0;
		}
		return;
	}
	if (Phase == 3)
	{
		// Inside: look slowly round the room (mouse), as a player would.
		const float Turn = PhaseClock < 9.0 ? 40.f : 0.f;
		const float Want = Turn * DeltaSeconds;
		MouseMove(Want / GMouseGain, 0.f);
		if (PhaseClock > 10.0)
		{
			const FVector At = W->GetActorLocation();
			const bool bInside = FVector::Dist2D(At, CottageCentre) < 260.f;
			FrameMs.Sort();
			float Sum = 0.f;
			for (const float Ms : FrameMs) { Sum += Ms; }
			const float Avg = FrameMs.Num() ? Sum / FrameMs.Num() : 0.f;
			const float P99 = FrameMs.Num() ? FrameMs[FMath::Min(FrameMs.Num() - 1, FMath::FloorToInt(FrameMs.Num() * 0.99f))] : 0.f;
			Note(FString::Printf(TEXT("walk frame time: average %.1f ms, 99th percentile %.1f ms, worst %.1f ms over %d frames%s"),
				Avg, P99, FrameMs.Num() ? FrameMs.Last() : 0.f, FrameMs.Num(), bFrames ? TEXT(" (pictures were being written: not a clean timing)") : TEXT("")));
			Finish(bInside, FString::Printf(TEXT("wizard ends at (%.0f, %.0f, %.0f), %.0f cm from the room's middle, %d sidesteps, walk %.1f s"),
				At.X, At.Y, At.Z, FVector::Dist2D(At, CottageCentre), Sidesteps, Clock - WalkStart));
			PhaseClock = 0.0;
		}
	}
}

// ------------------------------------------------------------------------------------------------ edit, then reload

void AWWPlaytest::TickEdit(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	if (!W)
	{
		return;
	}
	const FVector Me = W->GetActorLocation();
	switch (Phase)
	{
	case 0:
		if (PhaseClock > GSettle)
		{
			// A spot in the open meadow to the wizard's right, and one for the piece to the left.
			const FVector2D Base(Me);
			HillAt = Ground(Base + FVector2D(1300.f, -350.f));
			PieceAim = Ground(Base + FVector2D(-700.f, 400.f));
			HillBefore = HillAt.Z;
			PiecesBefore = CountPieces();
			Note(FString::Printf(TEXT("start at (%.0f, %.0f); hill spot (%.0f, %.0f) ground %.1f cm; %d pieces"), Me.X, Me.Y, HillAt.X, HillAt.Y, HillBefore, PiecesBefore));
			Tap(EKeys::One);
			Phase = 1;
			PhaseClock = 0.0;
		}
		break;
	case 1:   // aim at the hill spot, then hold the left button for three seconds
	{
		const float Miss = AimAt(HillAt, DeltaSeconds);
		if (Miss < 120.f && PhaseClock > 1.0)
		{
			Note(FString::Printf(TEXT("aimed at the hill spot (miss %.0f cm): left button held"), Miss));
			Hold(EKeys::LeftMouseButton);
			Phase = 2;
			PhaseClock = 0.0;
		}
		else if (PhaseClock > 12.0)
		{
			Finish(false, FString::Printf(TEXT("could not aim at the hill spot (miss %.0f cm)"), Miss));
		}
		break;
	}
	case 2:
		AimAt(HillAt, DeltaSeconds);
		if (PhaseClock > 3.0)
		{
			Let(EKeys::LeftMouseButton);
			Phase = 3;
			PhaseClock = 0.0;
		}
		break;
	case 3:
		if (PhaseClock > 2.5)
		{
			HillAfter = Ground(FVector2D(HillAt)).Z;
			Note(FString::Printf(TEXT("terrain edit: ground at the spot %.1f -> %.1f cm (%+.1f)"), HillBefore, HillAfter, HillAfter - HillBefore));
			if (HillAfter - HillBefore < 50.f)
			{
				++Failures;
				Checks += TEXT("hill did not rise; ");
			}
			Tap(EKeys::Three);
			Phase = 4;
			PhaseClock = 0.0;
		}
		break;
	case 4:   // conjure: aim, click
	{
		const float Miss = AimAt(PieceAim, DeltaSeconds);
		if (Miss < 120.f && PhaseClock > 1.5)
		{
			Note(FString::Printf(TEXT("aimed at the piece spot (miss %.0f cm): click"), Miss));
			Tap(EKeys::LeftMouseButton);
			Phase = 5;
			PhaseClock = 0.0;
		}
		else if (PhaseClock > 12.0)
		{
			Finish(false, FString::Printf(TEXT("could not aim at the piece spot (miss %.0f cm)"), Miss));
		}
		break;
	}
	case 5:
		AimAt(PieceAim, DeltaSeconds);
		if (PhaseClock > 1.5)
		{
			// The newest piece near the aim is the one just conjured.
			AWWBuildPiece* Found = nullptr;
			for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
			{
				if (!It->IsGhost() && FVector::Dist2D(It->GetActorLocation(), PieceAim) < 400.f
					&& (!Found || It->CreationTime > Found->CreationTime))
				{
					Found = *It;
				}
			}
			const int32 Now = CountPieces();
			if (!Found || Now != PiecesBefore + 1)
			{
				++Failures;
				Checks += FString::Printf(TEXT("no new piece (%d -> %d); "), PiecesBefore, Now);
			}
			else
			{
				PieceDef = Found->GetDefId();
				PieceTransform = Found->GetActorTransform();
			}
			Note(FString::Printf(TEXT("conjured: %s at %s, pieces %d -> %d"), *PieceDef.ToString(), *PieceTransform.GetLocation().ToCompactString(), PiecesBefore, Now));
			Tap(EKeys::Two);
			Mark = Ground(FVector2D(Me) + FVector2D(600.f, 700.f));
			Phase = 8;
			PhaseClock = 0.0;
		}
		break;
	case 8:   // Verdant Growth, right button: clear the meadow grass on a patch
	{
		const float Miss = AimAt(Mark, DeltaSeconds);
		if (Miss < 120.f && PhaseClock > 1.5)
		{
			Tap(EKeys::RightMouseButton);
			Phase = 9;
			PhaseClock = 0.0;
		}
		else if (PhaseClock > 12.0)
		{
			Finish(false, TEXT("could not aim at the grass patch"));
		}
		break;
	}
	case 9:
		AimAt(Mark, DeltaSeconds);
		if (PhaseClock > 2.5)
		{
			TArray<FVector4f> Cleared;
			if (AWWGameMode* Mode = AWWGameMode::Get(this)) { Mode->GetVegetation()->GetGroundCleared(Cleared); }
			if (Cleared.Num() == 0) { ++Failures; Checks += TEXT("no grass cleared; "); }
			const FVector4f Last = Cleared.Num() ? Cleared.Last() : FVector4f(0, 0, 0, 0);
			Note(FString::Printf(TEXT("grass cleared: %d circle(s), last at (%.0f, %.0f) radius %.0f"), Cleared.Num(), Last.X, Last.Y, Last.Z));
			// What the next run must find, written before quitting.
			const FString State = FString::Printf(TEXT("%.2f %.2f %.2f\n%s %.2f %.2f %.2f %.2f\n%d\n%d %.1f %.1f %.1f\n"),
				HillAt.X, HillAt.Y, HillAfter, *PieceDef.ToString(), PieceTransform.GetLocation().X, PieceTransform.GetLocation().Y,
				PieceTransform.GetLocation().Z, PieceTransform.Rotator().Yaw, CountPieces(), Cleared.Num(), Last.X, Last.Y, Last.Z);
			FFileHelper::SaveStringToFile(State, *FPaths::Combine(Folder, TEXT("edit_state.txt")));
			Tap(EKeys::Escape);
			Note(TEXT("Esc pressed (leave the world?)"));
			Phase = 6;
			PhaseClock = 0.0;
		}
		break;
	case 6:
		if (PhaseClock > 1.5)
		{
			Finish(Failures == 0, Failures == 0 ? TEXT("hill raised, piece conjured, grass cleared; pressing Enter to save and quit") : Checks);
			Tap(EKeys::Enter);
			Phase = 7;
			PhaseClock = 0.0;
		}
		break;
	default:
		if (PhaseClock > 8.0)
		{
			Note(TEXT("the game did not quit after Esc + Enter"));
			FFileHelper::SaveStringToFile(Log, *FPaths::Combine(Folder, TEXT("result_edit.txt")));
			Quit();
		}
		break;
	}
}

void AWWPlaytest::TickReload(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	if (!W)
	{
		return;
	}
	switch (Phase)
	{
	case 0:
		if (PhaseClock > GSettle)
		{
			FString State;
			TArray<FString> Lines;
			if (!FFileHelper::LoadFileToString(State, *FPaths::Combine(Folder, TEXT("edit_state.txt"))))
			{
				Finish(false, TEXT("no edit_state.txt from the edit run"));
				return;
			}
			State.ParseIntoArrayLines(Lines);
			TArray<FString> Hill, Piece;
			Lines.IsValidIndex(0) ? Lines[0].ParseIntoArrayWS(Hill) : 0;
			Lines.IsValidIndex(1) ? Lines[1].ParseIntoArrayWS(Piece) : 0;
			if (Hill.Num() < 3 || Piece.Num() < 5 || !Lines.IsValidIndex(2))
			{
				Finish(false, TEXT("edit_state.txt is incomplete"));
				return;
			}
			HillAt = FVector(FCString::Atof(*Hill[0]), FCString::Atof(*Hill[1]), FCString::Atof(*Hill[2]));
			PieceDef = FName(*Piece[0]);
			PieceAim = FVector(FCString::Atof(*Piece[1]), FCString::Atof(*Piece[2]), FCString::Atof(*Piece[3]));
			const int32 PiecesWas = FCString::Atoi(*Lines[2]);

			const float HillNow = Ground(FVector2D(HillAt)).Z;
			const bool bHill = FMath::Abs(HillNow - HillAt.Z) < 2.f;
			Note(FString::Printf(TEXT("terrain: ground at (%.0f, %.0f) is %.1f cm, was %.1f before quitting: %s"), HillAt.X, HillAt.Y, HillNow, HillAt.Z, bHill ? TEXT("kept") : TEXT("LOST")));
			AWWBuildPiece* Match = nullptr;
			for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
			{
				if (!It->IsGhost() && It->GetDefId() == PieceDef && FVector::Dist(It->GetActorLocation(), PieceAim) < 5.f)
				{
					Match = *It;
				}
			}
			const int32 PiecesNow = CountPieces();
			Note(FString::Printf(TEXT("piece: %s at %s %s; pieces %d now, %d before quitting"), *PieceDef.ToString(), *PieceAim.ToCompactString(),
				Match ? TEXT("found") : TEXT("MISSING"), PiecesNow, PiecesWas));
			Failures = (bHill ? 0 : 1) + (Match ? 0 : 1) + (PiecesNow == PiecesWas ? 0 : 1);
			TArray<FString> Grass;
			Lines.IsValidIndex(3) ? Lines[3].ParseIntoArrayWS(Grass) : 0;
			TArray<FVector4f> Cleared;
			if (AWWGameMode* Mode = AWWGameMode::Get(this)) { Mode->GetVegetation()->GetGroundCleared(Cleared); }
			const bool bGrass = Grass.Num() >= 4 && Cleared.Num() == FCString::Atoi(*Grass[0]) && Cleared.Num() > 0
				&& FMath::Abs(Cleared.Last().X - FCString::Atof(*Grass[1])) < 1.f && FMath::Abs(Cleared.Last().Y - FCString::Atof(*Grass[2])) < 1.f;
			Note(FString::Printf(TEXT("cleared grass: %d circle(s) now, %s before quitting: %s"), Cleared.Num(), Grass.Num() ? *Grass[0] : TEXT("?"), bGrass ? TEXT("kept") : TEXT("LOST")));
			Failures += bGrass ? 0 : 1;
			Mark = Grass.Num() >= 4 ? Ground(FVector2D(FCString::Atof(*Grass[1]), FCString::Atof(*Grass[2]))) : HillAt;
			Phase = 1;
			PhaseClock = 0.0;
		}
		break;
	case 1:   // look at the hill, then the piece, for the footage
		AimAt(HillAt, DeltaSeconds);
		if (PhaseClock > 4.0)
		{
			Phase = 2;
			PhaseClock = 0.0;
		}
		break;
	case 2:
		AimAt(PieceAim, DeltaSeconds);
		if (PhaseClock > 4.0)
		{
			Phase = 3;
			PhaseClock = 0.0;
		}
		break;
	case 3:
		AimAt(Mark, DeltaSeconds);
		if (PhaseClock > 4.0)
		{
			Finish(Failures == 0, Failures == 0 ? TEXT("terrain edit, conjured piece and cleared grass survived quitting and restarting") : TEXT("something was lost"));
			PhaseClock = 0.0;
		}
		break;
	default:
		break;
	}
}

// ------------------------------------------------------------------------------------------------ tour

void AWWPlaytest::Check(bool bOk, const FString& What)
{
	Note(FString::Printf(TEXT("%s  %s"), bOk ? TEXT("ok  ") : TEXT("FAIL"), *What));
	bOk ? ++Passed : ++Failures;
	ActedAt = -1.0;
	Phase += 1;
	PhaseClock = 0.0;
	SubStep = 0;
	SubClock = 0.0;
}

void AWWPlaytest::TickTour(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	AWWGameMode* Mode = AWWGameMode::Get(this);
	APlayerController* PC = Controller();
	if (!W || !Mode || !PC)
	{
		return;
	}
	UCharacterMovementComponent* Move = W->GetCharacterMovement();
	UWWSpellbookComponent* Book = W->GetSpellbook();
	AWWVegetationManager* Plants = Mode->GetVegetation();
	const FVector Me = W->GetActorLocation();
	const FVector2D Base(0.f, -350.f);   // the meadow start; spots are picked around it
	auto Plot = [this, &Base](float X, float Y) { return Ground(Base + FVector2D(X, Y)); };
	const double T = PhaseClock;
	// True on the one frame the phase's clock passes When (a key is pressed once, not on every frame of a window).
	auto At = [T, DeltaSeconds](double When) { return T >= When && T - DeltaSeconds < When; };
	if (Book && Phase > 0 && Phase != 15)
	{
		Book->SetMana(Book->GetMaxMana());   // the tour checks effects, not the mana budget
	}

	switch (Phase)
	{
	case 0:
		if (T > GSettle) { Mark = Me; Tap(EKeys::SpaceBar); Phase = 1; PhaseClock = 0.0; Number = 0.f; }
		break;
	case 1:   // jump
		Number = FMath::Max(Number, static_cast<float>(Me.Z - Mark.Z));
		if (T > 1.5) { Check(Number > 30.f, FString::Printf(TEXT("jump (Space): rose %.0f cm"), Number)); Tap(EKeys::F); Mark = Me; }
		break;
	case 2:   // fly: F, hold Space
		if (At(0.3)) { Hold(EKeys::SpaceBar); }
		if (T > 2.0)
		{
			Let(EKeys::SpaceBar);
			Check(Move->IsFlying() && Me.Z - Mark.Z > 150.f, FString::Printf(TEXT("fly (F, hold Space): flying %d, rose %.0f cm"), Move->IsFlying() ? 1 : 0, Me.Z - Mark.Z));
			Tap(EKeys::F);
		}
		break;
	case 3:   // land again
		if (At(1.0) || At(2.0) || At(3.0)) { Note(FString::Printf(TEXT("    falling: z %.0f, mode %d"), Me.Z, static_cast<int32>(Move->MovementMode.GetValue()))); }
		if (Move->IsMovingOnGround() || T > 6.0) { Check(Move->IsMovingOnGround(), FString::Printf(TEXT("stop flying (F): on the ground again after %.1f s"), T)); }
		break;
	case 4:   // blink to an open spot about 14 m away that the wizard can see
		if (At(0.0) || BlinkAt.IsZero())
		{
			const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
			for (int32 Turn = 0; Turn < 16 && BlinkAt.IsZero(); ++Turn)
			{
				const FVector2D Dir = FVector2D(1.f, 0.f).GetRotated(static_cast<float>(Turn) * 22.5f + PC->GetControlRotation().Yaw);
				const FVector Spot = Ground(FVector2D(Me) + Dir * 1400.f);
				FHitResult Hit;
				const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Spot + FVector(0.f, 0.f, 20.f), ECC_Visibility, FCollisionQueryParams(NAME_None, false, W))
					&& FVector::Dist(Hit.ImpactPoint, Spot) > 150.f;
				if (!bBlocked) { BlinkAt = Spot; }
			}
			if (BlinkAt.IsZero()) { BlinkAt = Ground(FVector2D(Me) + FVector2D(1400.f, 0.f)); }
		}
		if (AimAt(BlinkAt, DeltaSeconds) < 150.f && T > 1.0) { Mark = Me; Tap(EKeys::X); Phase = 5; PhaseClock = 0.0; }
		else if (T > 10.0) { Check(false, TEXT("blink: could not aim")); Phase = 6; }
		break;
	case 5:
		if (T > 0.8) { Check(FVector::Dist2D(Me, Mark) > 600.f, FString::Printf(TEXT("blink (X): moved %.1f m"), FVector::Dist2D(Me, Mark) / 100.f)); Phase = 6; }
		break;
	case 6:   // back to the start for the spells
		W->SetActorLocation(Plot(0.f, 0.f) + FVector(0.f, 0.f, 120.f), false, nullptr, ETeleportType::TeleportPhysics);
		Tap(EKeys::Two);
		Number = Plants ? Plants->GetPlantCount() : 0;
		Phase = 7; PhaseClock = 0.0;
		break;
	case 7:   // growth: hold LMB on open ground
		if (T < 1.5) { AimAt(Plot(-900.f, -900.f), DeltaSeconds); }
		if (At(1.6)) { Hold(EKeys::LeftMouseButton); }
		else if (T < 5.0) { AimAt(Plot(-900.f, -900.f), DeltaSeconds); }
		else
		{
			Let(EKeys::LeftMouseButton);
			const int32 Now = Plants ? Plants->GetPlantCount() : 0;
			Check(Now > Number, FString::Printf(TEXT("Verdant Growth (2, hold LMB): plants %.0f -> %d"), Number, Now));
			Number = Now;
		}
		break;
	case 8:   // growth: RMB clears
		if (T < 1.0) { AimAt(Plot(-900.f, -900.f), DeltaSeconds); }
		if (At(1.0)) { Tap(EKeys::RightMouseButton); }
		else if (T > 2.5)
		{
			const int32 Now = Plants ? Plants->GetPlantCount() : 0;
			Check(Now < Number, FString::Printf(TEXT("Verdant Growth clear (RMB): plants %.0f -> %d"), Number, Now));
			Tap(EKeys::Three);
			Number = CountPieces();
		}
		break;
	case 9:   // conjure: aim at open ground, click once the aim is on it
		if (ActedAt < 0.0)
		{
			const float Miss = AimAt(Plot(700.f, 500.f), DeltaSeconds);
			if (Miss < 100.f && T > 1.0) { Tap(EKeys::LeftMouseButton); ActedAt = T; }
			else if (T > 12.0) { Check(false, FString::Printf(TEXT("Conjure: could not aim (miss %.0f cm)"), Miss)); }
		}
		else if (T > ActedAt + 1.0)
		{
			AActor* Newest = nullptr;
			for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
			{
				if (!It->IsGhost() && FVector::Dist2D(It->GetActorLocation(), Plot(700.f, 500.f)) < 400.f && (!Newest || It->CreationTime > Newest->CreationTime)) { Newest = *It; }
			}
			Thing = Newest;
			Check(CountPieces() == Number + 1 && Newest, FString::Printf(TEXT("Conjure (3, LMB): pieces %.0f -> %d"), Number, CountPieces()));
			Number = CountPieces();
		}
		break;
	case 10:  // dismiss it (RMB on the piece)
		if (ActedAt < 0.0)
		{
			if (!Thing.IsValid()) { Check(false, TEXT("dismiss: no piece")); break; }
			FVector Origin, Extent;
			Thing->GetActorBounds(false, Origin, Extent);
			AimAt(Origin, DeltaSeconds);
			FHitResult Hit;
			const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
			const bool bOn = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + PC->GetControlRotation().Vector() * 5000.f, ECC_Visibility, FCollisionQueryParams(NAME_None, false, W)) && Hit.GetActor() == Thing.Get();
			if (bOn && T > 1.0) { Tap(EKeys::RightMouseButton); ActedAt = T; }
			else if (T > 12.0) { Check(false, TEXT("dismiss: could not aim at the piece")); }
		}
		else if (T > ActedAt + 1.0)
		{
			Check(!Thing.IsValid() && CountPieces() == Number - 1, FString::Printf(TEXT("Conjure dismiss (RMB on it): pieces %.0f -> %d"), Number, CountPieces()));
			Number = CountPieces();
		}
		break;
	case 11:  // conjure another to carry
		if (ActedAt < 0.0)
		{
			const float Miss = AimAt(Plot(700.f, 500.f), DeltaSeconds);
			if (Miss < 100.f && T > 1.0) { Tap(EKeys::LeftMouseButton); ActedAt = T; }
			else if (T > 12.0) { Check(false, TEXT("Conjure (second): could not aim")); }
		}
		else if (T > ActedAt + 1.0)
		{
			AActor* Newest = nullptr;
			for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
			{
				if (!It->IsGhost() && FVector::Dist2D(It->GetActorLocation(), Plot(700.f, 500.f)) < 400.f && (!Newest || It->CreationTime > Newest->CreationTime)) { Newest = *It; }
			}
			Thing = Newest;
			Mark = Newest ? Newest->GetActorLocation() : FVector::ZeroVector;
			Phase = 12; PhaseClock = 0.0; ActedAt = -1.0;
			Note(FString::Printf(TEXT("     second piece %s at %s"), Newest ? *Newest->GetName() : TEXT("none"), *Mark.ToCompactString()));
			Tap(EKeys::Four);
		}
		break;
	case 12:  // levitate: hold LMB on it and turn away
		if (!Thing.IsValid()) { Check(false, TEXT("Levitate: no piece to carry")); break; }
		if (ActedAt < 0.0)
		{
			FVector Origin, Extent;
			Thing->GetActorBounds(false, Origin, Extent);
			AimAt(Origin, DeltaSeconds);
			FHitResult Hit;
			const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
			const bool bOn = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + PC->GetControlRotation().Vector() * 5000.f, ECC_Visibility, FCollisionQueryParams(NAME_None, false, W)) && Hit.GetActor() == Thing.Get();
			if (bOn && T > 1.0) { Hold(EKeys::LeftMouseButton); ActedAt = T; }
			else if (T > 12.0) { Check(false, TEXT("Levitate: could not aim at the piece")); }
		}
		else if (T < ActedAt + 3.0) { MouseMove(-30.f * DeltaSeconds / GMouseGain, 0.f); }
		else
		{
			Let(EKeys::LeftMouseButton);
			const float Moved = FVector::Dist2D(Thing->GetActorLocation(), Mark);
			Check(Moved > 150.f, FString::Printf(TEXT("Levitate (4, hold LMB, turn): carried %.1f m"), Moved / 100.f));
			Tap(EKeys::Five);
			Number = CountPieces();
		}
		break;
	case 13:  // summon a structure in the open
		if (T < 2.0) { AimAt(Plot(2600.f, -1800.f), DeltaSeconds); }
		if (At(2.1)) { Tap(EKeys::LeftMouseButton); }
		else if (T > 4.0)
		{
			Check(CountPieces() > Number + 3, FString::Printf(TEXT("Summon Structure (5, LMB): pieces %.0f -> %d"), Number, CountPieces()));
			// Into the cottage to study the hearth.
			W->SetActorLocation(Ground(FVector2D(-40.f, 1350.f)) + FVector(0.f, 0.f, 130.f), false, nullptr, ETeleportType::TeleportPhysics);
		}
		break;
	case 14:  // study the hearth fire (B)
	{
		FVector Fire = FVector::ZeroVector;
		for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
		{
			if (It->GetDefId() == FName(TEXT("Fireplace")) && (Fire.IsZero() || FVector::Dist2D(It->GetActorLocation(), Me) < FVector::Dist2D(Fire, Me))) { Fire = It->GetActorLocation(); }
		}
		const FVector Aim = Fire + FVector(0.f, 0.f, 70.f);
		const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
		TurnToward(Me + FVector((Aim - Eye).GetSafeNormal2D() * 1000.f), (Aim - Eye).Rotation().Pitch, DeltaSeconds, 90.f);
		if (At(2.5)) { Tap(EKeys::B); }
		if (T > 3.5)
		{
			const bool bKnows = W->GetKnowledge()->Knows(FName(TEXT("Element.Fire")));
			Check(bKnows, FString::Printf(TEXT("study the hearth (B): knows Fire %d"), bKnows ? 1 : 0));
			Tap(EKeys::Six);
		}
		break;
	}
	case 15:  // elements: cast fire at the floor
	{
		// God mode costs no mana: the cast shows as the wizard's spell light flaring.
		float Light = 0.f;
		TArray<UPointLightComponent*> Lights;
		W->GetComponents(Lights);
		for (UPointLightComponent* L : Lights) { if (L->GetName().Contains(TEXT("CastLight"))) { Light = L->Intensity; } }
		if (At(1.0)) { Number = 0.f; Tap(EKeys::LeftMouseButton); }
		if (T > 1.0) { Number = FMath::Max(Number, Light); }
		if (T > 2.0)
		{
			Check(Book->GetSelectedIndex() == 5 && Number > 1.f, FString::Printf(TEXT("Elements (6, LMB): spell %d, spell light %.0f"), Book->GetSelectedIndex() + 1, Number));
			Tap(EKeys::J);
		}
		break;
	}
	case 16:  // grimoire
		if (At(1.0)) { Number = W->GetKnowledge()->IsGrimoireOpen() ? 1.f : 0.f; Tap(EKeys::J); }
		if (T > 2.0) { Check(Number > 0.5f && !W->GetKnowledge()->IsGrimoireOpen(), TEXT("grimoire (J opens, J closes)")); Tap(EKeys::V); }
		break;
	case 17:  // first person and back
		if (At(1.0)) { Number = W->IsFirstPerson() ? 1.f : 0.f; Tap(EKeys::V); }
		if (T > 2.0) { Check(Number > 0.5f && !W->IsFirstPerson(), TEXT("first person (V on, V off)")); }
		break;
	case 18:  // a speaking stone: walk up to the nearest unsolved riddle
	{
		AWWPuzzle* Stone = nullptr;
		for (TActorIterator<AWWPuzzle> It(GetWorld()); It; ++It)
		{
			if (It->GetKind() == EWWPuzzleKind::Riddle && !It->IsSolved()
				&& (!Stone || FVector::Dist2D(It->GetActorLocation(), Me) < FVector::Dist2D(Stone->GetActorLocation(), Me))) { Stone = *It; }
		}
		if (!Stone) { Check(false, TEXT("riddle: no speaking stone in the world")); break; }
		Thing = Stone;
		const FVector At2 = Stone->GetActorLocation();
		const FVector Stand = Ground(FVector2D(At2) + FVector2D(-450.f, -250.f)) + FVector(0.f, 0.f, 130.f);
		W->SetActorLocation(Stand, false, nullptr, ETeleportType::TeleportPhysics);
		Note(FString::Printf(TEXT("     speaking stone %s at (%.0f, %.0f), %.0f m from the start"), *Stone->GetPuzzleId().ToString(), At2.X, At2.Y, FVector2D::Distance(FVector2D(At2), Base) / 100.f));
		Phase = 19; PhaseClock = 0.0; ActedAt = -1.0;
		break;
	}
	case 19:  // aim at it and press R
	{
		AWWPuzzle* Stone = Cast<AWWPuzzle>(Thing.Get());
		AWWPuzzleManager* Mysteries = Mode->GetPuzzles();
		if (!Stone || !Mysteries) { Check(false, TEXT("riddle: stone lost")); break; }
		if (ActedAt < 0.0)
		{
			FVector Origin, Extent;
			Stone->GetActorBounds(false, Origin, Extent);
			AimAt(Origin, DeltaSeconds);
			FHitResult Hit;
			const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
			const bool bOn = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + PC->GetControlRotation().Vector() * 5000.f, ECC_Visibility, FCollisionQueryParams(NAME_None, false, W)) && Hit.GetActor() == Stone;
			if (bOn && T > 1.5) { Tap(EKeys::R); ActedAt = T; }
			else if (T > 12.0) { Check(false, TEXT("riddle: could not aim at the stone")); }
		}
		else if (T > ActedAt + 1.5)
		{
			const bool bOpen = Mysteries->GetOpenRiddle() == Stone;
			TArray<FString> Options;
			Stone->GetRiddleOptions(Options);
			const FWWRiddle* Riddle = Stone->GetRiddle();
			int32 Right = INDEX_NONE;
			for (int32 I = 0; Riddle && I < Options.Num(); ++I) { if (Options[I] == Riddle->Answers[0]) { Right = I; } }
			Check(bOpen && Right != INDEX_NONE, FString::Printf(TEXT("speaking stone (R): riddle open %d, \"%s\" -> answer %d \"%s\""),
				bOpen ? 1 : 0, Riddle ? Riddle->Question : TEXT("?"), Right + 1, Right != INDEX_NONE ? *Options[Right] : TEXT("?")));
			static const FKey Numbers[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four };
			if (Right != INDEX_NONE) { Tap(Numbers[Right]); }
			// What the satchel holds before the stone pays out (phase 3: keepsakes and books are items).
			CountBefore = 0;
			for (const WWItems::FStack& S : W->GetSatchel()->GetBag().Stacks)
			{
				const int32 I = WWItems::FindItem(S.Id.c_str());
				CountBefore += I >= 0 && WWItems::GItems[I].Kind == WWItems::Keepsake ? 1000 * S.Count : (I >= 0 && WWItems::GItems[I].Kind == WWItems::Book ? S.Count : 0);
			}
		}
		break;
	}
	case 20:
		if (T > 2.0)
		{
			AWWPuzzle* Stone = Cast<AWWPuzzle>(Thing.Get());
			int32 Keepsakes = 0, Books = 0;
			for (const WWItems::FStack& S : W->GetSatchel()->GetBag().Stacks)
			{
				const int32 I = WWItems::FindItem(S.Id.c_str());
				Keepsakes += I >= 0 && WWItems::GItems[I].Kind == WWItems::Keepsake ? S.Count : 0;
				Books += I >= 0 && WWItems::GItems[I].Kind == WWItems::Book ? S.Count : 0;
			}
			const int32 KeepsakesBefore = CountBefore / 1000, BooksBefore = CountBefore % 1000;
			Check(Stone && Stone->IsSolved() && Keepsakes == KeepsakesBefore + 1 && Books >= BooksBefore,
				FString::Printf(TEXT("answer the riddle (number key): mystery solved; keepsakes in the satchel %d -> %d, books %d -> %d"), KeepsakesBefore, Keepsakes, BooksBefore, Books));
		}
		break;
	default:
		Finish(Failures == 0, FString::Printf(TEXT("%d of %d actions worked"), Passed, Passed + Failures));
		PhaseClock = 0.0;
		break;
	}
}
