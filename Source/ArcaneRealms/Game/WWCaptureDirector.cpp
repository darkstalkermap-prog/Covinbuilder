// Arcane Realms: The Worldweaver
#include "Game/WWCaptureDirector.h"

#include "ArcaneRealms.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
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
#include "Magic/WWSpellbookComponent.h"
#include "Building/WWBuildPiece.h"
#include "Textiles/WWWardrobeComponent.h"
#include "World/WWGlowGrove.h"
#include "World/WWKarst.h"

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
		// The cottage views are fixed points, but the village around the cottage is generated: a tower
		// stood between camera and cottage in some worlds. These three look for an open line of sight.
		Shot.bClearView = Shot.Name == TEXT("02_cottage") || Shot.Name == TEXT("08_misty_morning") || Shot.Name == TEXT("09_night");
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

	// -WWCaptureSet=play: the world-building spells cast for real at fixed spots near the start
	// meadow, each result photographed from the same high camera and from the ground.
	if (FParse::Value(FCommandLine::Get(), TEXT("WWCaptureSet="), PerfSet) && PerfSet == TEXT("play"))
	{
		Shots.Reset();
		PlaySteps.Reset();
		auto Step = [this](const TCHAR* Label, int32 Spell, FVector2D Aim, float Start, float Duration, bool bPrimary, bool bSecondary, int32 Tabs = 0)
		{
			FPlayStep S;
			S.Label = Label; S.Spell = Spell; S.Aim = Aim; S.Start = Start; S.Duration = Duration;
			S.bPrimary = bPrimary; S.bSecondary = bSecondary; S.Tabs = Tabs;
			return PlaySteps.Add(S);
		};
		const FVector2D HighEye(-3800, -3800), HighAt(0, -200);
		auto High = [&](const TCHAR* Name, TArray<int32> Steps, float Hour = 10.5f)
		{
			FShot Shot{ Name, Hour, HighEye, 2600.f, HighAt, 0.f, false, 60.f };
			Shot.Steps = MoveTemp(Steps);
			Shots.Add(Shot);
		};
		auto Low = [&](const TCHAR* Name, FVector2D Eye, FVector2D At, float Hour = 10.5f)
		{
			Shots.Add({ Name, Hour, Eye, 220.f, At, 80.f, false, 70.f });
		};
		const FVector2D Hill(1300, -700), Lake(-1300, -300), Grove(1600, 500), Wall(-300, -1500), Site(400, -2400);
		High(TEXT("p00_start"), {});
		High(TEXT("p01_raise_hill"), { Step(TEXT("raise"), 0, Hill, 0.5f, 4.f, true, false) });
		Shots.Add({ TEXT("p02_hill_ground"), 10.5f, Hill + FVector2D(-2600, -1500), 220.f, Hill, 0.f, false, 70.f });
		High(TEXT("p03_dig_lake"), { Step(TEXT("dig"), 0, Lake, 0.5f, 7.f, false, true) });
		Shots.Add({ TEXT("p04_lake_shore"), 10.5f, Lake + FVector2D(-900, -1000), 450.f, Lake, -300.f, false, 70.f });
		High(TEXT("p05_grow_grove"), { Step(TEXT("grow"), 1, Grove, 0.5f, 5.f, true, false) });
		Low(TEXT("p06_grove_ground"), Grove + FVector2D(-2000, -1600), Grove);
		High(TEXT("p07_clear_grove"), { Step(TEXT("clear"), 1, Grove + FVector2D(300, 0), 0.5f, 0.5f, false, true) });
		Low(TEXT("p08_cleared_ground"), Grove + FVector2D(-2000, -1600), Grove);
		High(TEXT("p09_conjure_pieces"), {
			Step(TEXT("piece1"), 2, Wall, 0.5f, 0.3f, true, false),
			Step(TEXT("piece2"), 2, Wall + FVector2D(450, 0), 1.2f, 0.3f, true, false),
			Step(TEXT("piece3"), 2, Wall + FVector2D(900, 0), 1.9f, 0.3f, true, false) });
		Low(TEXT("p10_pieces_ground"), Wall + FVector2D(-600, -1600), Wall + FVector2D(450, 0));
		High(TEXT("p11_dismiss_piece"), { Step(TEXT("dismiss"), 2, Wall + FVector2D(450, 0), 0.5f, 0.3f, false, true) });
		Low(TEXT("p12_dismissed_ground"), Wall + FVector2D(-600, -1600), Wall + FVector2D(450, 0));
		High(TEXT("p13_summon_cottage"), { Step(TEXT("summon"), 4, Site, 0.5f, 0.3f, true, false) });
		Low(TEXT("p14_summoned_ground"), Site + FVector2D(-1600, -1800), Site);
		// Save, spoil the world (dig a pit beside the new cottage), load: the pit must be gone again.
		Low(TEXT("p15a_before_dig_ground"), Site + FVector2D(-2600, -400), Site + FVector2D(-1500, 600));
		High(TEXT("p15_saved_then_dug"), {
			Step(TEXT("save"), -1, Site, 0.3f, 0.2f, false, false),
			Step(TEXT("dig_after_save"), 0, Site + FVector2D(-1500, 600), 0.8f, 4.f, false, true) });
		High(TEXT("p15b_loaded"), { Step(TEXT("load"), -2, Site, 0.3f, 0.2f, false, false) });
		Low(TEXT("p15b_loaded_ground"), Site + FVector2D(-2600, -400), Site + FVector2D(-1500, 600));
		// Flatten takes the height where the cast starts: aimed at the hill's foot it levels the hill.
		High(TEXT("p15c_flatten_hill"), { Step(TEXT("flatten"), 0, Hill + FVector2D(-700, -400), 0.5f, 6.f, true, false, 2) });
		Low(TEXT("p16_summoned_night"), Site + FVector2D(-1600, -1800), Site, 22.5f);
		High(TEXT("p17_all_dawn"), {}, 7.f);
	}

	// -WWCaptureSet=tex: the clothier's shop, its stations and the wardrobe panels on the dressed wizard.
	if (FParse::Value(FCommandLine::Get(), TEXT("WWCaptureSet="), PerfSet) && PerfSet == TEXT("tex"))
	{
		Shots.Reset();
		// The shop stands at (-1350, 450) turned 60 degrees (WWGameMode::SummonClothier); views in its own frame.
		const FVector2D C(-1350.f, 450.f);
		const float Cs = FMath::Cos(FMath::DegreesToRadians(60.f)), Sn = FMath::Sin(FMath::DegreesToRadians(60.f));
		auto L = [&](float X, float Y) { return C + FVector2D(X * Cs - Y * Sn, X * Sn + Y * Cs); };
		Shots.Add({ TEXT("s00_start_pawn"), 10.f, FVector2D::ZeroVector, 0.f, FVector2D::ZeroVector, 0.f, true, 90.f });
		Shots.Add({ TEXT("t01_shop_outside"), 10.f, L(-650, -1250), 230.f, L(0, 0), 300.f, false, 70.f });
		Shots.Add({ TEXT("t02_shop_inside"), 10.f, L(330, -230), 175.f, L(-120, 150), 110.f, false, 80.f });
		Shots.Add({ TEXT("t03_workroom"), 10.f, L(-120, -200), 175.f, L(320, 80), 90.f, false, 80.f });
		auto PanelShot = [&](const TCHAR* Name, EWWPanel Panel, const TCHAR* Station, int32 Row = -1)
		{
			FShot Shot{ Name, 10.f, FVector2D::ZeroVector, 0.f, FVector2D::ZeroVector, 0.f, true, 90.f };
			Shot.Panel = static_cast<int32>(Panel);
			Shot.Station = Station ? FName(Station) : NAME_None;
			Shot.PanelRow = Row;
			Shot.bUI = true;
			Shots.Add(Shot);
		};
		PanelShot(TEXT("t00_wardrobe_meadow"), EWWPanel::Wardrobe, nullptr, 3);
		PanelShot(TEXT("t04_wardrobe"), EWWPanel::Wardrobe, TEXT("MerchantCounter"), 3);
		PanelShot(TEXT("t05_mirror"), EWWPanel::Looks, TEXT("MerchantCounter"), 0);
		PanelShot(TEXT("t06_shop_browse"), EWWPanel::Shop, TEXT("MerchantCounter"), 1);
		PanelShot(TEXT("t07_shop_tryon"), EWWPanel::Shop, TEXT("MerchantCounter"), 5);
		PanelShot(TEXT("t08_loom"), EWWPanel::Weave, TEXT("Loom"), 3);
		PanelShot(TEXT("t09_dye"), EWWPanel::Dye, TEXT("DyeVat"), 2);
		PanelShot(TEXT("t10_tailor"), EWWPanel::Sew, TEXT("SewingTable"), 1);
		Shots.Add({ TEXT("t11_shop_evening"), 20.5f, L(-650, -1250), 230.f, L(0, 0), 300.f, false, 70.f });
	}

	// -WWCaptureSet=town: the village from the style brief (crooked lane, tower, mushroom cottage, tree house, thatch).
	FString TownSet;
	if (FParse::Value(FCommandLine::Get(), TEXT("WWCaptureSet="), TownSet) && TownSet == TEXT("town"))
	{
		Shots.Reset();
		auto At = [&](const TCHAR* Name, const TCHAR* Site, FVector2D Eye, float EyeUp, FVector2D Target, float TargetUp, float Hour = 10.f, float Fov = 70.f)
		{
			FShot Shot{ Name, Hour, Eye, EyeUp, Target, TargetUp, false, Fov };
			Shot.Site = FName(Site);
			Shots.Add(Shot);
		};
		At(TEXT("v00_lane_from_afar"), TEXT("CrookedLane"), FVector2D(-2400.f, -2600.f), 700.f, FVector2D(0.f, 0.f), 350.f);
		At(TEXT("v01_lane_entry"), TEXT("CrookedLane"), FVector2D(1250.f, -40.f), 170.f, FVector2D(-500.f, 0.f), 330.f, 10.f, 75.f);
		At(TEXT("v02_lane_jetties"), TEXT("CrookedLane"), FVector2D(250.f, -150.f), 160.f, FVector2D(-250.f, 120.f), 650.f, 10.f, 80.f);
		At(TEXT("v03_lane_market"), TEXT("CrookedLane"), FVector2D(-1500.f, -700.f), 200.f, FVector2D(-700.f, 0.f), 250.f);
		At(TEXT("v04_tower"), TEXT("WizardTower"), FVector2D(-1300.f, -2900.f), 300.f, FVector2D(0.f, 0.f), 950.f);
		At(TEXT("v05_mushroom"), TEXT("MushroomCottage"), FVector2D(-650.f, -1350.f), 220.f, FVector2D(0.f, 0.f), 330.f);
		At(TEXT("v06_tree_house"), TEXT("TreeHouse"), FVector2D(-700.f, -1900.f), 250.f, FVector2D(0.f, 0.f), 650.f);
		At(TEXT("v07_thatched"), TEXT("ThatchedCottage"), FVector2D(-800.f, -1300.f), 220.f, FVector2D(0.f, 0.f), 260.f);
		At(TEXT("v08_lane_evening"), TEXT("CrookedLane"), FVector2D(1250.f, -40.f), 170.f, FVector2D(-500.f, 0.f), 330.f, 20.6f, 75.f);
		At(TEXT("v09_tower_night"), TEXT("WizardTower"), FVector2D(-1300.f, -2900.f), 300.f, FVector2D(0.f, 0.f), 950.f, 21.5f);
		At(TEXT("v11_treetop_hamlet"), TEXT("TreetopHamlet"), FVector2D(-1500.f, -2900.f), 420.f, FVector2D(0.f, 0.f), 600.f);
		At(TEXT("v12_rope_bridge"), TEXT("TreetopHamlet"), FVector2D(-640.f, -180.f), 700.f, FVector2D(600.f, 60.f), 560.f, 10.f, 80.f);
		At(TEXT("v13_hamlet_night"), TEXT("TreetopHamlet"), FVector2D(-1500.f, -2900.f), 420.f, FVector2D(0.f, 0.f), 600.f, 21.8f);
		At(TEXT("v14_mushroom_gills"), TEXT("MushroomCottage"), FVector2D(-120.f, -640.f), 120.f, FVector2D(0.f, -320.f), 330.f, 10.f, 80.f);
		At(TEXT("w01_stilt_village"), TEXT("StiltVillage"), FVector2D(-1900.f, -2300.f), 1100.f, FVector2D(0.f, -500.f), 100.f, 10.f, 70.f);
		At(TEXT("w02_stilt_pier"), TEXT("StiltVillage"), FVector2D(250.f, -2700.f), 190.f, FVector2D(0.f, 0.f), 220.f, 17.f, 75.f);
		At(TEXT("w03_stilt_night"), TEXT("StiltVillage"), FVector2D(-120.f, -2300.f), 190.f, FVector2D(0.f, 0.f), 200.f, 21.5f, 75.f);
		At(TEXT("k04_falls_foot"), TEXT("Falls"), FVector2D(1300.f, -700.f), 950.f, FVector2D(0.f, 0.f), 60.f, 13.f, 70.f);
		At(TEXT("w04_stilt_huts_close"), TEXT("StiltVillage"), FVector2D(-700.f, -2000.f), 260.f, FVector2D(-500.f, -400.f), 220.f, 16.f, 75.f);
		At(TEXT("k03_waterfall"), TEXT("Karst"), FVector2D(-4200.f, -2600.f), 500.f, FVector2D(0.f, 0.f), 1200.f, 15.f, 70.f);
		for (int32 Fabric = 0; Fabric < 2; ++Fabric)
		{
			FShot Gown{ Fabric == 0 ? TEXT("e01_elven_gown") : TEXT("e02_elven_gown_other_cloth"), 10.f, FVector2D::ZeroVector, 0.f, FVector2D::ZeroVector, 0.f, true, 90.f };
			Gown.Panel = static_cast<int32>(EWWPanel::Wardrobe);
			Gown.Station = TEXT("MerchantCounter");
			Gown.bUI = true;
			Gown.DesignPattern = WWTextiles::ElvenGown;
			Gown.DesignFabric = Fabric + 1;
			Shots.Add(Gown);
		}
		At(TEXT("k01_karst"), TEXT("Karst"), FVector2D(-5200.f, -4200.f), 900.f, FVector2D(0.f, 0.f), 1400.f, 9.f, 70.f);
		At(TEXT("k02_karst_low"), TEXT("Karst"), FVector2D(-3200.f, -900.f), 250.f, FVector2D(0.f, 0.f), 1500.f, 7.5f, 75.f);
		At(TEXT("g01_glow_forest_night"), TEXT("Glow"), FVector2D(-480.f, -420.f), 165.f, FVector2D(150.f, 130.f), 0.f, 22.f, 80.f);
		At(TEXT("g02_glow_forest_dusk"), TEXT("Glow"), FVector2D(-480.f, -420.f), 165.f, FVector2D(150.f, 130.f), 0.f, 20.6f, 80.f);
		At(TEXT("g03_glow_mist_wide"), TEXT("Glow"), FVector2D(-1500.f, -1200.f), 420.f, FVector2D(0.f, 0.f), 60.f, 23.f, 70.f);
		At(TEXT("v10_mushroom_evening"), TEXT("MushroomCottage"), FVector2D(-650.f, -1350.f), 220.f, FVector2D(0.f, 0.f), 330.f, 20.4f);
		// Last: save the world and load it straight back; the pillars, falls and village must come back as they were.
		PlaySteps.Reset();
		FShot Reload{ TEXT("z01_karst_after_reload"), 15.f, FVector2D(-4200.f, -2600.f), 500.f, FVector2D(0.f, 0.f), 1200.f, false, 70.f };
		Reload.Site = FName(TEXT("Karst"));
		for (int32 I = 0; I < 2; ++I)
		{
			FPlayStep Step;
			Step.Label = I == 0 ? TEXT("save") : TEXT("load");
			Step.Spell = I == 0 ? -1 : -2;
			Step.Start = I == 0 ? 0.3f : 1.2f;
			Step.Duration = 0.2f;
			Reload.Steps.Add(PlaySteps.Add(Step));
		}
		Shots.Add(Reload);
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
		if (AWWEnvironment* WorldEnv = Mode->GetEnvironment())
		{
			WorldEnv->TimeScale = 0.f;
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
	if (AHUD* Hud = PC->GetHUD())
	{
		Hud->bShowHUD = Shot.bUI;
	}
	if (AWWEnvironment* WorldEnv = Mode->GetEnvironment())
	{
		WorldEnv->SetExposureOverride(Shot.EV);
		WorldEnv->SetTimeOfDay(Shot.Hour);
	}
	if (Shot.bPawnView || !Camera)
	{
		PC->SetViewTarget(PC->GetPawn());
		SetUpPanel(Shot);
		return;
	}
	if (AWWWizardCharacter* Wizard = Cast<AWWWizardCharacter>(PC->GetPawn()))
	{
		Wizard->GetWardrobe()->ClosePanel();
	}
	const AWWTerrain* Terrain = Mode->GetTerrain();
	auto Ground = [Terrain](const FVector2D& P)
	{
		return Terrain ? FMath::Max(Terrain->GetHeightAt(P.X, P.Y), Terrain->GetWaterLevel()) : 0.f;
	};
	FVector2D EyeAt = Shot.Eye, TargetAt = Shot.Target;
	float SiteGround = NAN;
	if (!Shot.Site.IsNone())
	{
		for (const AWWGameMode::FVillageSite& Site : Mode->GetVillageSites())
		{
			if (Site.Id == Shot.Site)
			{
				const FRotator R(0.f, Site.Yaw, 0.f);
				EyeAt = FVector2D(Site.Location) + FVector2D(R.RotateVector(FVector(Shot.Eye, 0.f)));
				TargetAt = FVector2D(Site.Location) + FVector2D(R.RotateVector(FVector(Shot.Target, 0.f)));
				SiteGround = Site.Location.Z;
			}
		}
		// Two places that are not structures: the karst cluster and the thickest glowing undergrowth.
		const bool bKarst = Shot.Site == FName(TEXT("Karst")) && Mode->GetKarst();
		const bool bGlow = Shot.Site == FName(TEXT("Glow")) && Mode->GetGlow();
		if (Shot.Site == FName(TEXT("Falls")) && Mode->GetKarst() && Mode->GetKarst()->GetFallSpots().Num() > 0)
		{
			// Eye.X out from the cluster through the first waterfall's foot, Eye.Y to its side.
			const FVector Spot = Mode->GetKarst()->GetFallSpots()[0];
			const FVector2D Foot(Spot.X, Spot.Y);
			const FVector2D Out = (Foot - Mode->GetKarst()->GetCentre()).GetSafeNormal();
			const FVector2D Side(-Out.Y, Out.X);
			EyeAt = Foot + Out * Shot.Eye.X + Side * Shot.Eye.Y;
			TargetAt = Foot + Out * Shot.Target.X + Side * Shot.Target.Y;
			SiteGround = Terrain->GetWaterLevel();
		}
		if (bKarst || bGlow)
		{
			const FVector2D Centre = bKarst ? Mode->GetKarst()->GetCentre() : Mode->GetGlow()->GetDensestSpot();
			EyeAt = Centre + Shot.Eye;
			TargetAt = Centre + Shot.Target;
			SiteGround = bKarst ? Terrain->GetWaterLevel() : Terrain->GetHeightAt(Centre.X, Centre.Y);
		}
		if (FMath::IsNaN(SiteGround))
		{
			UE_LOG(LogArcane, Warning, TEXT("Capture: no village site %s."), *Shot.Site.ToString());
		}
	}
	const float EyeGround = FMath::IsNaN(SiteGround) ? Ground(EyeAt) : FMath::Max(Ground(EyeAt), SiteGround);
	FVector Eye(EyeAt.X, EyeAt.Y, EyeGround + Shot.EyeAboveGround);
	const FVector Target(TargetAt.X, TargetAt.Y, (FMath::IsNaN(SiteGround) ? Ground(TargetAt) : SiteGround) + Shot.TargetAboveGround);
	if (Shot.bClearView)
	{
		// Same distance and height, turned round the target 0, +20, -20, +40 ... degrees. "Clear" = nothing at all
		// between the eye and a point 8 m short of the target (the cottage itself may block the last 8 m).
		FCollisionQueryParams Params(SCENE_QUERY_STAT(CaptureClearView), false);   // build pieces have simple shapes only
		Params.AddIgnoredActor(PC->GetPawn());
		const FVector2D Offset = EyeAt - TargetAt;
		for (int32 Try = 0; Try < 17; ++Try)
		{
			const float Angle = (Try + 1) / 2 * 20.f * (Try % 2 == 1 ? 1.f : -1.f);
			const FVector2D At = TargetAt + Offset.GetRotated(Angle);
			const FVector Candidate(At.X, At.Y, Ground(At) + Shot.EyeAboveGround);
			// Both ways along the stretch that must be open: a ray that starts inside a mesh (the camera inside
			// a tower) does not hit its walls, but the ray coming back from outside does.
			const FVector Near = Target + (Candidate - Target).GetSafeNormal() * 800.f;
			FHitResult Hit;
			const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, Candidate, Near, ECC_Visibility, Params)
				|| GetWorld()->LineTraceSingleByChannel(Hit, Near, Candidate, ECC_Visibility, Params);
			if (!bBlocked)
			{
				if (Try > 0)
				{
					UE_LOG(LogArcane, Log, TEXT("Capture: %s eye turned %.0f degrees round the target for a clear view."), *Shot.Name, Angle);
				}
				Eye = Candidate;
				break;
			}
			if (Try == 16)
			{
				UE_LOG(LogArcane, Warning, TEXT("Capture: %s found no clear view; kept the first eye (blocked by %s)."),
					*Shot.Name, Hit.GetActor() ? *Hit.GetActor()->GetName() : TEXT("?"));
			}
		}
	}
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
	RunSteps(Shots[Current]);
	const float Settle = SettleFor(Shots[Current]);
	if (Timer >= Settle - 2.f)
	{
		FrameMs += FApp::GetDeltaTime() * 1000.0;
		GpuMs += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0));
		GameMs += FPlatformTime::ToMilliseconds(GGameThreadTime);
		RenderMs += FPlatformTime::ToMilliseconds(GRenderThreadTime);
		++Frames;
	}
	if (Timer >= Settle)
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
		FScreenshotRequest::RequestScreenshot(File, Shots[Current].bUI, false);
		UE_LOG(LogArcane, Log, TEXT("Capture: %s"), *File);
		bTaken = true;
		Timer = 0.f;
	}
}

void AWWCaptureDirector::SetUpPanel(const FShot& Shot)
{
	AWWWizardCharacter* Wizard = Cast<AWWWizardCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Wizard)
	{
		return;
	}
	UWWWardrobeComponent* Wardrobe = Wizard->GetWardrobe();
	Wardrobe->ClosePanel();
	Wardrobe->ClosePanel();
	if (Shot.Panel == 0)
	{
		return;
	}
	static bool bGiven = false;
	if (!bGiven)
	{
		bGiven = true;
		Wardrobe->GiveSampleMaterials();
	}
	AWWBuildPiece* Station = nullptr;
	TArray<AActor*> Found;
	UGameplayStatics::GetAllActorsOfClass(this, AWWBuildPiece::StaticClass(), Found);
	for (AActor* Actor : Found)
	{
		AWWBuildPiece* Piece = Cast<AWWBuildPiece>(Actor);
		if (Piece && !Piece->IsGhost() && Piece->GetDefId() == Shot.Station)
		{
			Station = Piece;
			break;
		}
	}
	if (Station)
	{
		// Stand beside it on the room's side (the dye vats stand outside: on the side toward the street).
		const FVector2D C(-1350.f, 450.f);
		const float Cs = FMath::Cos(FMath::DegreesToRadians(60.f)), Sn = FMath::Sin(FMath::DegreesToRadians(60.f));
		auto L = [&](float X, float Y) { const FVector2D P = C + FVector2D(X * Cs - Y * Sn, X * Sn + Y * Cs); return FVector(P.X, P.Y, 0.f); };
		const bool bOutside = Shot.Station == FName(TEXT("DyeVat"));
		const FVector Toward = bOutside ? L(0.f, -800.f) : L(-60.f, -100.f);
		const FVector From = Station->GetActorLocation();
		FVector Dir = FVector(Toward.X - From.X, Toward.Y - From.Y, 0.f).GetSafeNormal();
		FVector At = From + Dir * (Shot.Station == FName(TEXT("MerchantCounter")) ? 200.f : 150.f);
		FRotator Face = (-Dir).Rotation();
		const EWWPanel Want = static_cast<EWWPanel>(Shot.Panel);
		if (Want == EWWPanel::Wardrobe || Want == EWWPanel::Looks || Want == EWWPanel::Shop)
		{
			// The studio camera stands in front of him: put him in the open middle of the shop, facing its length.
			At = L(-230.f, 20.f);
			Face = FRotator(0.f, 60.f, 0.f);
		}
		At.Z = From.Z + 100.f;
		Wizard->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
		Wizard->SetActorRotation(FRotator(0.f, Face.Yaw, 0.f));
		if (AController* Controller = Wizard->GetController()) { Controller->SetControlRotation(FRotator(-10.f, Face.Yaw, 0.f)); }
		UE_LOG(LogArcane, Log, TEXT("Capture: wizard at %s beside %s"), *At.ToCompactString(), *Shot.Station.ToString());
	}
	if (!Station)
	{
		// In the open meadow by the start.
		const AWWGameMode* Mode = AWWGameMode::Get(this);
		const float Z = Mode && Mode->GetTerrain() ? Mode->GetTerrain()->GetHeightAt(0.f, -350.f) : 0.f;
		Wizard->SetActorLocation(FVector(0.f, -350.f, Z + 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		Wizard->SetActorRotation(FRotator(0.f, 90.f, 0.f));
		if (AController* Controller = Wizard->GetController()) { Controller->SetControlRotation(FRotator(-10.f, 90.f, 0.f)); }
	}
	const EWWPanel Panel = static_cast<EWWPanel>(Shot.Panel);
	const bool bStation = Panel != EWWPanel::Wardrobe && Panel != EWWPanel::Looks;
	Wardrobe->OpenPanel(Panel, bStation ? Station : nullptr);
	if (Shot.PanelRow >= 0) { Wardrobe->SetSelectedRow(Shot.PanelRow); }
	if (Shot.DesignPattern >= 0)
	{
		Wardrobe->CaptureWearDesign(Shot.DesignPattern, Shot.DesignFabric, 3, 0, WWTextiles::AtBand, WWTextiles::GoldThread);
	}
}

float AWWCaptureDirector::SettleFor(const FShot& Shot) const
{
	float End = 0.f;
	for (const int32 Index : Shot.Steps)
	{
		End = FMath::Max(End, PlaySteps[Index].Start + PlaySteps[Index].Duration);
	}
	// After a cast: water depth, ground cover, mist (re-placed 2 s after an edit) and Lumen settle.
	return Shot.Steps.Num() > 0 ? End + 7.f : GSettleSeconds;
}

void AWWCaptureDirector::RunSteps(const FShot& Shot)
{
	if (PlaySteps.Num() == 0)
	{
		return;
	}
	AWWWizardCharacter* Wizard = Cast<AWWWizardCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	AWWGameMode* Mode = AWWGameMode::Get(this);
	if (!Wizard || !Mode)
	{
		return;
	}
	AWWWizardCharacter::FScriptedCast& Script = Wizard->Scripted;
	Script.bActive = true;
	Script.bNoAim = true;
	if (UWWSpellbookComponent* Book = Wizard->GetSpellbook())
	{
		Book->SetMana(Book->GetMaxMana());
	}
	for (const int32 Index : Shot.Steps)
	{
		FPlayStep& Step = PlaySteps[Index];
		if (Step.bDone || Timer < Step.Start)
		{
			continue;
		}
		if (Timer >= Step.Start + Step.Duration)
		{
			Step.bDone = true;
			Script.Input = FWWSpellInput();
			Script.Input.bPrimaryReleased = Step.bPrimary;
			Script.Aim = Step.Aim;
			Script.bNoAim = false;
			const AWWTerrain* Terrain = Mode->GetTerrain();
			UE_LOG(LogArcane, Log, TEXT("Play: %s done at (%.0f, %.0f): ground %.0f cm, water %.0f cm, %d pieces"), *Step.Label, Step.Aim.X, Step.Aim.Y,
				Terrain ? Terrain->GetHeightAt(Step.Aim.X, Step.Aim.Y) : 0.f, Terrain ? Terrain->GetWaterLevel() : 0.f,
				[this]() { TArray<AActor*> Found; UGameplayStatics::GetAllActorsOfClass(this, AWWBuildPiece::StaticClass(), Found); return Found.Num(); }());
			continue;
		}
		UWWSpellbookComponent* Book = Wizard->GetSpellbook();
		if (Step.Spell < 0)
		{
			// Not a spell: save (-1) or load (-2) the world, once.
			if (!Step.bStarted)
			{
				Step.bStarted = true;
				const bool bOk = Step.Spell == -1 ? Mode->SaveWorld() : Mode->LoadWorld();
				UE_LOG(LogArcane, Log, TEXT("Play: %s %s"), *Step.Label, bOk ? TEXT("ok") : TEXT("FAILED"));
			}
			continue;
		}
		if (!Step.bStarted)
		{
			Step.bStarted = true;
			if (Book && Book->GetSelectedIndex() != Step.Spell)
			{
				Book->SelectSpell(Step.Spell);
			}
			Script.Input = FWWSpellInput();
			Script.Input.bPrimaryPressed = Step.bPrimary;
			Script.Input.bSecondaryPressed = Step.bSecondary;
			UE_LOG(LogArcane, Log, TEXT("Play: %s (spell %d)"), *Step.Label, Step.Spell);
		}
		else if (Step.Tabs > 0)
		{
			Script.Input.bNextMode = true;
			--Step.Tabs;
		}
		Script.Input.bPrimaryDown = Step.bPrimary;
		Script.Input.bSecondaryDown = Step.bSecondary;
		Script.Aim = Step.Aim;
		Script.bNoAim = false;
	}
}
