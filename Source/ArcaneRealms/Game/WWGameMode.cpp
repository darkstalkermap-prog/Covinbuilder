// Arcane Realms: The Worldweaver
#include "Game/WWGameMode.h"
#include "Misc/CommandLine.h"

#include "ArcaneRealms.h"
#include "Audio/WWAudioDirector.h"
#include "Building/WWBuildCatalog.h"
#include "Building/WWBuildPiece.h"
#include "Building/WWTownPieces.h"
#include "Building/WWMechanismSubsystem.h"
#include "EngineUtils.h"
#include "Game/WWCaptureDirector.h"
#include "Game/WWPlaytest.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Game/WWSettings.h"
#include "Knowledge/WWKnowledgeComponent.h"
#include "Magic/WWSpellbookComponent.h"
#include "Player/WWWizardCharacter.h"
#include "Puzzle/WWPuzzleManager.h"
#include "Save/WWSaveGame.h"
#include "Textiles/WWTextileWorld.h"
#include "Textiles/WWWardrobeComponent.h"
#include "Items/WWSatchelComponent.h"
#include "UI/WWHUD.h"
#include "World/WWEnvironment.h"
#include "World/WWTerrain.h"
#include "Game/WWGraphics.h"
#include "World/WWMist.h"
#include "World/WWGlowGrove.h"
#include "World/WWKarst.h"
#include "World/WWUnderground.h"
#include "World/WWSculpture.h"
#include "World/WWVegetationManager.h"

namespace
{
	// Benchmark and play-through runs (-WWCapture) save to their own slot, never over the player's world.
	// Playtests (-WWPlaytestSet) have a slot of their own too, kept from one run to the next.
	const TCHAR* SaveSlotName()
	{
		static const bool bCapture = FCString::Strifind(FCommandLine::Get(), TEXT("-WWCapture=")) != nullptr;
		static const bool bPlaytest = !AWWPlaytest::RequestedSet().IsEmpty();
		return bCapture ? TEXT("ArcaneRealmsCaptureTest") : bPlaytest ? TEXT("ArcaneRealmsPlaytest") : TEXT("ArcaneRealmsWorld");
	}
	const int32 GSaveUserIndex = 0;
}

AWWGameMode::AWWGameMode()
{
	DefaultPawnClass = AWWWizardCharacter::StaticClass();
	HUDClass = AWWHUD::StaticClass();
}

AWWGameMode* AWWGameMode::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? Cast<AWWGameMode>(World->GetAuthGameMode()) : nullptr;
}

void AWWGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	WWGraphics::ApplyStartup();
	WWSettings::ApplyStartup();

	// The world is built here, before any player logs in, so the wizard spawns onto solid ground.
	UWorld* World = GetWorld();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Environment = World->SpawnActor<AWWEnvironment>(AWWEnvironment::StaticClass(), FTransform::Identity, Params);
	Terrain = World->SpawnActor<AWWTerrain>(AWWTerrain::StaticClass(), FTransform::Identity, Params);
	Vegetation = World->SpawnActor<AWWVegetationManager>(AWWVegetationManager::StaticClass(), FTransform::Identity, Params);
	Vegetation->Initialize(Terrain);
	Mist = World->SpawnActor<AWWMist>(AWWMist::StaticClass(), FTransform::Identity, Params);
	Glow = World->SpawnActor<AWWGlowGrove>(AWWGlowGrove::StaticClass(), FTransform::Identity, Params);
	Karst = World->SpawnActor<AWWKarst>(AWWKarst::StaticClass(), FTransform::Identity, Params);
	Karst->Initialize(Terrain);
	Underground = World->SpawnActor<AWWUnderground>(AWWUnderground::StaticClass(), FTransform::Identity, Params);
	Underground->Initialize(Terrain, Vegetation);
	Audio = World->SpawnActor<AWWAudioDirector>(AWWAudioDirector::StaticClass(), FTransform::Identity, Params);
	Audio->Initialize(this);
	Puzzles = World->SpawnActor<AWWPuzzleManager>(AWWPuzzleManager::StaticClass(), FTransform::Identity, Params);
	Puzzles->Initialize(Terrain, Vegetation);
	Textiles = World->SpawnActor<AWWTextileWorld>(AWWTextileWorld::StaticClass(), FTransform::Identity, Params);

	// Benchmark captures and scripted playtests start from the freshly generated world, except the
	// playtests that check a world comes back after quitting (and the hand-driven one).
	const FString PlaytestSet = AWWPlaytest::RequestedSet();
	const bool bFreshForTest = !AWWCaptureDirector::RequestedFolder().IsEmpty()
		|| (!PlaytestSet.IsEmpty() && PlaytestSet != TEXT("reload") && PlaytestSet != TEXT("craftload")
			&& PlaytestSet != TEXT("grimoireload") && PlaytestSet != TEXT("newworldload") && PlaytestSet != TEXT("mechanismsload")
			&& PlaytestSet != TEXT("undergroundload") && PlaytestSet != TEXT("sculptload") && PlaytestSet != TEXT("ashroadload")
			&& PlaytestSet != TEXT("manual"));
	UWWSaveGame* Save = (bAutoLoadOnStart && !bFreshForTest) ? ReadSaveSlot() : nullptr;
	if (Save)
	{
		ApplySaveToWorld(Save);
		PendingSave = Save;
	}
	else
	{
		GenerateFreshWorld(DefaultSeed);
	}
}

void AWWGameMode::RestartPlayer(AController* NewPlayer)
{
	if (!NewPlayer || NewPlayer->IsPendingKillPending())
	{
		return;
	}
	FTransform Start = GetDefaultStartTransform();
	if (PendingSave)
	{
		Start = FTransform(FRotator(0.f, PendingSave->PlayerControlRotation.Yaw, 0.f), PendingSave->PlayerLocation);
	}
	RestartPlayerAtTransform(NewPlayer, Start);
}

void AWWGameMode::StartPlay()
{
	Super::StartPlay();

	const bool bRestored = PendingSave != nullptr;
	if (PendingSave)
	{
		ApplySaveToPlayer(PendingSave);
		PendingSave = nullptr;
	}

	const FString CaptureFolder = AWWCaptureDirector::RequestedFolder();
	// A player starts at the title screen (the world already lives behind it); benchmark captures and playtests start
	// in the world, as does -WWNoTitle.
	AWWWizardCharacter* Wizard = Cast<AWWWizardCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	const bool bTitle = Wizard && CaptureFolder.IsEmpty() && AWWPlaytest::RequestedSet().IsEmpty()
		&& !FParse::Param(FCommandLine::Get(), TEXT("WWNoTitle"));
	if (bTitle)
	{
		Wizard->OpenTitle(bRestored);
	}
	else
	{
		ShowMessage(bRestored ? TEXT("World restored. Welcome back, Worldweaver.") : TEXT("A new world awaits. Shape it as you will."), bRestored ? 5.f : 6.f);
	}

	if (!CaptureFolder.IsEmpty())
	{
		if (AWWCaptureDirector* Capture = GetWorld()->SpawnActor<AWWCaptureDirector>())
		{
			Capture->Begin(CaptureFolder);
		}
	}
	const FString PlaytestFolder = AWWPlaytest::RequestedFolder();
	if (!PlaytestFolder.IsEmpty() && !AWWPlaytest::RequestedSet().IsEmpty() && AWWPlaytest::RequestedSet() != TEXT("manual"))
	{
		if (AWWPlaytest* Playtest = GetWorld()->SpawnActor<AWWPlaytest>())
		{
			Playtest->Begin(PlaytestFolder, AWWPlaytest::RequestedSet());
		}
	}
}

void AWWGameMode::CycleRuleset()
{
	Ruleset = static_cast<EWWRuleset>((static_cast<int32>(Ruleset) + 1) % static_cast<int32>(EWWRuleset::Count));
	ShowMessage(FString::Printf(TEXT("Mode: %s"), WWNames::Ruleset(Ruleset)));
}

// ----------------------------------------------------------------- World setup

FTransform AWWGameMode::GetDefaultStartTransform() const
{
	// In the meadow, facing the cottage door.
	const FVector2D Spot(0.f, -350.f);
	const float Ground = Terrain ? Terrain->GetHeightAt(Spot.X, Spot.Y) : 0.f;
	return FTransform(FRotator(0.f, 90.f, 0.f), FVector(Spot.X, Spot.Y, Ground + 140.f));
}

void AWWGameMode::GenerateFreshWorld(int32 Seed)
{
	Puzzles->ClearAll();
	DestroyAllPieces();
	Terrain->GenerateFromSeed(Seed);
	Underground->ClearAll();
	AWWSculpture::DestroyAll(GetWorld());
	Vegetation->GenerateInitial(Seed);
	if (Mist)
	{
		Mist->Initialize(Terrain, Environment);
	}
	Environment->SetTimeOfDay(9.5f);

	bBuildingWorld = true;
	// The clothier first: its levelled plot (a 16 m circle) reaches the cottage's doorstep, and the cottage, levelled
	// after it, keeps its own ground.
	Textiles->Reset(static_cast<uint32>(Seed));
	SummonClothier();
	const TArray<FWWStructureDef>& Structures = FWWBuildCatalog::Structures();
	if (Structures.Num() > 0)
	{
		SummonStructure(Structures[0], FVector(0.f, 1500.f, 0.f), 0.f);
	}
	SummonVillage();
	GenerateKarst(Seed);
	SummonStiltVillage();
	Glow->Initialize(Terrain, Vegetation, Environment, Seed);
	Puzzles->GenerateInitial(Seed);
	DoorwaysSettled = SettleDoorways();
	bBuildingWorld = false;
	UE_LOG(LogArcane, Log, TEXT("Generated world from seed %d: %d plants, %d doorsteps levelled."), Seed, Vegetation->GetPlantCount(), DoorwaysSettled);
}

TArray<AWWBuildPiece*> AWWGameMode::SummonStructure(const FWWStructureDef& Structure, const FVector& Location, float Yaw)
{
	if (!Terrain)
	{
		return {};
	}
	const float Ground = FMath::Max(Terrain->GetHeightAt(Location.X, Location.Y), Terrain->GetWaterLevel() + 30.f);
	const FVector Base(Location.X, Location.Y, Ground);

	// Level a building plot. The brush falls off towards its edge, so use a wide radius and a few passes.
	for (int32 Pass = 0; Pass < 5; ++Pass)
	{
		Terrain->ApplyBrush(EWWTerrainBrush::Flatten, Base, Structure.FootprintRadius * 2.2f, 1.f, Ground);
	}
	if (Vegetation)
	{
		Vegetation->RemovePlants(Base, Structure.FootprintRadius);
	}
	TArray<AWWBuildPiece*> Spawned = FWWBuildCatalog::SpawnStructure(GetWorld(), Structure, FTransform(FRotator(0.f, Yaw, 0.f), Base));
	if (!bBuildingWorld)
	{
		// A summons levels a wide plot: it may have left a neighbour's doorstep too high, or this one's.
		SettleDoorways();
	}
	return Spawned;
}

int32 AWWGameMode::SettleDoorways()
{
	if (!Terrain)
	{
		return 0;
	}
	// Doorways: where the middle of the sill is (piece space), and whether the outside is plainly local -Y (round walls).
	struct FDoorKind { const TCHAR* Id; FVector Local; bool bRing; };
	static const FDoorKind Kinds[] = {
		{ TEXT("WallDoor"), FVector::ZeroVector, false }, { TEXT("LaneDoor"), FVector::ZeroVector, false },
		{ TEXT("LaneShopFront"), FVector(-51.5f, 0.f, 0.f), false }, { TEXT("TowerBase"), FVector(0.f, -250.f, 20.f), true },
		{ TEXT("MushroomStem"), FVector(0.f, -230.f, 20.f), true }, { TEXT("TreeHouse"), FVector(0.f, -240.f, 20.f), true } };
	// Small things that stand on the ground and should go down or up with it.
	static const TSet<FName> Props = { TEXT("Planter"), TEXT("Lantern"), TEXT("Barrel"), TEXT("Crate"), TEXT("DryingLine"), TEXT("NetRack"),
		TEXT("Bench"), TEXT("Signpost"), TEXT("Well"), TEXT("Cart") };
	TArray<AWWBuildPiece*> All;
	for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
	{
		if (!It->IsGhost() && !It->IsActorBeingDestroyed())
		{
			All.Add(*It);
		}
	}
	const float Water = Terrain->GetWaterLevel();
	int32 Settled = 0;
	for (AWWBuildPiece* Door : All)
	{
		const FDoorKind* Kind = nullptr;
		for (const FDoorKind& K : Kinds)
		{
			if (Door->GetDefId() == FName(K.Id)) { Kind = &K; }
		}
		if (!Kind)
		{
			continue;
		}
		const FTransform X = Door->GetActorTransform();
		const FVector Sill = X.TransformPosition(Kind->Local);
		FVector Out = -X.GetUnitAxis(EAxis::Y);
		FVector Along = X.GetUnitAxis(EAxis::X);
		Out.Z = 0.f;
		Along.Z = 0.f;
		Out = Out.GetSafeNormal();
		Along = Along.GetSafeNormal();
		if (!Kind->bRing)
		{
			// The building stands on the side with more of its pieces.
			FVector Sum = FVector::ZeroVector;
			int32 Near = 0;
			for (const AWWBuildPiece* Other : All)
			{
				if (Other != Door && FVector::Dist2D(Other->GetActorLocation(), Sill) < 600.f)
				{
					Sum += Other->GetActorLocation();
					++Near;
				}
			}
			if (Near > 0 && FVector::DotProduct(Sum / Near - Sill, Out) > 0.f)
			{
				Out = -Out;
			}
		}
		const float Sill_Z = Sill.Z;
		const float Target = Sill_Z - 14.f;
		if (Target < Water + 10.f)
		{
			continue;   // a door at the water (a jetty, a stilt hut) is not on the land
		}
		bool bNeed = false, bRaised = false;
		float Lowest = TNumericLimits<float>::Max(), Highest = -TNumericLimits<float>::Max();
		for (float D : { 45.f, 105.f, 165.f })
		{
			for (float A : { -45.f, 0.f, 45.f })
			{
				const FVector P = Sill + Out * D + Along * A;
				const float H = Terrain->GetHeightAt(P.X, P.Y);
				Lowest = FMath::Min(Lowest, H);
				Highest = FMath::Max(Highest, H);
			}
		}
		bNeed = Lowest < Sill_Z - 32.f || Highest > Sill_Z - 4.f;
		bRaised = Sill_Z - Lowest > 160.f;   // a raised floor reached by its own stair or ramp: leave it
		if (!bNeed || bRaised)
		{
			continue;
		}
		const FVector Centre = Sill + Out * 110.f;
		// Props on the patch keep their height above the ground.
		TArray<TPair<AWWBuildPiece*, float>> Standing;
		for (AWWBuildPiece* Other : All)
		{
			const FVector L = Other->GetActorLocation();
			if (Props.Contains(Other->GetDefId()) && FVector::Dist2D(L, Centre) < 260.f)
			{
				const float Under = Terrain->GetHeightAt(L.X, L.Y);
				if (FMath::Abs(L.Z - Under) < 25.f)
				{
					Standing.Add({ Other, L.Z - Under });
				}
			}
		}
		for (int32 Pass = 0; Pass < 4; ++Pass)
		{
			Terrain->ApplyBrush(EWWTerrainBrush::Flatten, FVector(Centre.X, Centre.Y, Target), 230.f, 1.f, Target);
		}
		for (const TPair<AWWBuildPiece*, float>& S : Standing)
		{
			FVector L = S.Key->GetActorLocation();
			L.Z = Terrain->GetHeightAt(L.X, L.Y) + S.Value;
			S.Key->SetActorLocation(L);
		}
		if (Vegetation)
		{
			Vegetation->RemovePlants(FVector(Centre.X, Centre.Y, Target), 160.f);
		}
		++Settled;
		UE_LOG(LogArcane, Log, TEXT("Doorstep levelled at %s (%s): the ground there ran %.0f to %.0f cm against the sill."),
			*Sill.ToCompactString(), *Door->GetDefId().ToString(), Lowest - Sill_Z, Highest - Sill_Z);
	}
	return Settled;
}

void AWWGameMode::SummonClothier()
{
	for (const FWWStructureDef& Structure : FWWBuildCatalog::Structures())
	{
		if (Structure.Id == FName(TEXT("Clothier")))
		{
			// West of the meadow, its door turned toward where the wizard first stands.
			SummonStructure(Structure, FVector(-1350.f, 450.f, 0.f), 60.f);
			return;
		}
	}
}

void AWWGameMode::SummonVillage(const TArray<FName>& Only)
{
	if (Only.Num() == 0)
	{
		VillageSites.Reset();
	}
	if (!Terrain)
	{
		return;
	}
	// Ground to keep clear: the wizard's first spot, and everything already built (the cottage,
	// the clothier, mysteries, the player's own work). A summons levels a circle of 2.2 x its
	// footprint, so the gap is measured from that circle.
	// Plot: for a village structure already placed, how far its own ground reaches (its footprint, doorsteps and the
	// things outside them); a later plot's levelling must stay off it.
	struct FKeepOut { FVector2D At; float Radius; bool bVillage; float Plot = 0.f; };
	TArray<FKeepOut> Keep;
	Keep.Add({ FVector2D(0.f, -350.f), 600.f, false });
	for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
	{
		if (!It->IsGhost())
		{
			Keep.Add({ FVector2D(It->GetActorLocation()), 350.f, false });
		}
	}
	const FVector2D Hub(-1350.f, 450.f);
	const float Water = Terrain->GetWaterLevel();
	for (const FName& Id : WWTown::VillageStructures())
	{
		if (Only.Num() > 0 && !Only.Contains(Id))
		{
			continue;
		}
		const FWWStructureDef* Def = nullptr;
		for (const FWWStructureDef& S : FWWBuildCatalog::Structures())
		{
			if (S.Id == Id) { Def = &S; }
		}
		if (!Def)
		{
			continue;
		}
		const float Levelled = Def->FootprintRadius * 2.2f;
		float BestScore = TNumericLimits<float>::Max();
		FVector2D Best = FVector2D::ZeroVector;
		for (float Ring = 1600.f; Ring <= 9000.f; Ring += 350.f)
		{
			for (int32 Step = 0; Step < 32; ++Step)
			{
				const float A = 2.f * PI * (Step + 0.37f * Ring / 350.f) / 32.f;
				const FVector2D At = Hub + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Ring;
				if (!Terrain->IsInside(At.X, At.Y, Levelled + 500.f))
				{
					continue;
				}
				bool bClear = true;
				for (const FKeepOut& K : Keep)
				{
					// Village plots may share the soft outer rim of their levelling (their ground is alike), but a new
					// plot's levelling must not reach a placed one's own ground: it re-levelled its doorsteps before.
					const float Need = K.bVillage ? FMath::Max(K.Radius + 0.6f * Levelled, K.Plot + Levelled) : K.Radius + Levelled;
					if (FVector2D::Distance(K.At, At) < Need)
					{
						bClear = false;
						break;
					}
				}
				if (!bClear)
				{
					continue;
				}
				// How uneven is the plot? Sample its middle and two rings.
				float Lo = TNumericLimits<float>::Max(), Hi = -TNumericLimits<float>::Max();
				for (int32 S = 0; S < 17; ++S)
				{
					const float R = S == 0 ? 0.f : (S <= 8 ? 0.55f : 1.1f) * Def->FootprintRadius;
					const float B = 2.f * PI * S / 8.f;
					const float H = Terrain->GetHeightAt(At.X + R * FMath::Cos(B), At.Y + R * FMath::Sin(B));
					Lo = FMath::Min(Lo, H);
					Hi = FMath::Max(Hi, H);
				}
				if (Lo < Water + 80.f)
				{
					continue;
				}
				const float Score = (Hi - Lo) + 0.04f * Ring;
				if (Score < BestScore)
				{
					BestScore = Score;
					Best = At;
				}
			}
		}
		if (BestScore == TNumericLimits<float>::Max())
		{
			UE_LOG(LogArcane, Warning, TEXT("Village: no room for %s."), *Id.ToString());
			continue;
		}
		// Turn the front (local -Y) toward the clothier's meadow.
		const FVector2D ToHub = (Hub - Best).GetSafeNormal();
		const float Yaw = FMath::GridSnap(FMath::RadiansToDegrees(FMath::Atan2(ToHub.X, -ToHub.Y)), 15.f);
		SummonStructure(*Def, FVector(Best.X, Best.Y, 0.f), Yaw);
		const float Ground = FMath::Max(Terrain->GetHeightAt(Best.X, Best.Y), Water + 30.f);
		VillageSites.Add({ Id, FVector(Best.X, Best.Y, Ground), Yaw });
		Keep.Add({ Best, 0.6f * Levelled + 200.f, true, Def->FootprintRadius + 300.f });
		UE_LOG(LogArcane, Log, TEXT("Village: %s at %s, yaw %.0f."), *Id.ToString(), *Best.ToString(), Yaw);
	}
}

void AWWGameMode::SummonStiltVillage()
{
	if (!Terrain || !Karst || Karst->GetPillars().Num() == 0)
	{
		return;
	}
	const FWWStructureDef* Def = nullptr;
	for (const FWWStructureDef& S : FWWBuildCatalog::Structures())
	{
		if (S.Id == FName(TEXT("StiltVillage"))) { Def = &S; }
	}
	if (!Def)
	{
		return;
	}
	const float Water = Terrain->GetWaterLevel();
	// Points of the village in its own frame that must stand in water (huts, walks) and the pier's end.
	TArray<FVector2D> Wet;
	for (int32 I = -1; I <= 1; ++I)
	{
		for (int32 Corner = 0; Corner < 5; ++Corner)
		{
			const FVector2D Off = Corner == 0 ? FVector2D::ZeroVector : FVector2D(Corner % 2 ? -300.f : 300.f, Corner < 3 ? -380.f : 300.f);
			Wet.Add(FVector2D(1050.f * I, -45.f) + Off);
		}
		Wet.Add(FVector2D(1050.f * I, -725.f));
		Wet.Add(FVector2D(1400.f * I, -1100.f));
	}
	Wet.Add(FVector2D(0.f, -1700.f));
	const FVector2D PierEnd(0.f, -2975.f);
	const FVector2D Centre = Karst->GetCentre();
	float BestScore = TNumericLimits<float>::Max();
	FVector2D Best = FVector2D::ZeroVector;
	float BestYaw = 0.f;
	for (float Ring = 1200.f; Ring <= 9000.f; Ring += 400.f)
	{
		for (int32 Step = 0; Step < 36; ++Step)
		{
			const float A = 2.f * PI * Step / 36.f;
			const FVector2D At = Centre + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Ring;
			for (int32 Turn = 0; Turn < 24; ++Turn)
			{
				const float Yaw = 15.f * Turn;
				const float C = FMath::Cos(FMath::DegreesToRadians(Yaw)), Sn = FMath::Sin(FMath::DegreesToRadians(Yaw));
				auto ToWorld = [&](const FVector2D& L) { return At + FVector2D(L.X * C - L.Y * Sn, L.X * Sn + L.Y * C); };
				bool bOk = true;
				float DepthSum = 0.f;
				for (const FVector2D& L : Wet)
				{
					const FVector2D W = ToWorld(L);
					const float Depth = Water - Terrain->GetHeightAt(W.X, W.Y);
					// Deep enough to stand in water, shallow enough that the 7 m stilts reach the bed.
					if (!Terrain->IsInside(W.X, W.Y, 300.f) || Depth < 60.f || Depth > 560.f)
					{
						bOk = false;
						break;
					}
					for (const FWWKarstPillar& P : Karst->GetPillars())
					{
						if (FVector2D::Distance(P.At, W) < P.Radius + 450.f)
						{
							bOk = false;
							break;
						}
					}
					if (!bOk)
					{
						break;
					}
					DepthSum += Depth;
				}
				if (!bOk)
				{
					continue;
				}
				// Best: the pier ends at the water's edge, so it reaches the shore; then the shallower water.
				const FVector2D End = ToWorld(PierEnd);
				const float EndDepth = Water - Terrain->GetHeightAt(End.X, End.Y);
				const float Score = FMath::Abs(EndDepth - 20.f) * 4.f + DepthSum / Wet.Num() + 0.05f * Ring;
				if (Score < BestScore)
				{
					BestScore = Score;
					Best = At;
					BestYaw = Yaw;
				}
			}
		}
	}
	if (BestScore == TNumericLimits<float>::Max())
	{
		UE_LOG(LogArcane, Warning, TEXT("Stilt village: no open water deep enough near the pillars."));
		return;
	}
	// The decks stand 70 cm above the water; nothing is levelled. The pier is lengthened, a walk at a time,
	// until it reaches the shore (or six more walks).
	const FVector Base(Best.X, Best.Y, Water + 70.f);
	FWWStructureDef Built = *Def;
	const FVector2D PierDir(FMath::Sin(FMath::DegreesToRadians(BestYaw)), -FMath::Cos(FMath::DegreesToRadians(BestYaw)));
	int32 Added = 0;
	for (float Y = -3275.f; Added < 6; Y -= 600.f, ++Added)
	{
		const FVector2D Near = Best + PierDir * (-Y - 300.f);
		if (Water - Terrain->GetHeightAt(Near.X, Near.Y) < 10.f)
		{
			break;   // the last walk already reached dry ground
		}
		Built.Add(TEXT("Boardwalk"), FVector(0.f, Y, 0.f), 90.f);
	}
	FWWBuildCatalog::SpawnStructure(GetWorld(), Built, FTransform(FRotator(0.f, BestYaw, 0.f), Base));
	VillageSites.Add({ Def->Id, Base, BestYaw });
	UE_LOG(LogArcane, Log, TEXT("Stilt village at %s, yaw %.0f (score %.0f), pier lengthened by %d walks."), *Best.ToString(), BestYaw, BestScore, Added);
}

void AWWGameMode::GenerateKarst(int32 Seed)
{
	if (!Karst)
	{
		return;
	}
	// Places to keep clear: x, y, radius.
	TArray<FVector4> Keep;
	Keep.Add(FVector4(0.f, -350.f, 2500.f, 0.f));
	Keep.Add(FVector4(-1350.f, 450.f, 2000.f, 0.f));
	for (const FVillageSite& Site : VillageSites)
	{
		Keep.Add(FVector4(Site.Location.X, Site.Location.Y, 2500.f, 0.f));
	}
	for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
	{
		Keep.Add(FVector4(It->GetActorLocation().X, It->GetActorLocation().Y, 800.f, 0.f));
	}
	Karst->Generate(Seed, Keep);
	if (Vegetation)
	{
		for (const FWWKarstPillar& P : Karst->GetPillars())
		{
			Vegetation->RemovePlants(FVector(P.At.X, P.At.Y, 0.f), P.Radius * 1.3f);
		}
	}
}

void AWWGameMode::DestroyAllPieces()
{
	TArray<AWWBuildPiece*> ToDestroy;
	for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
	{
		if (!It->IsGhost())
		{
			ToDestroy.Add(*It);
		}
	}
	for (AWWBuildPiece* Piece : ToDestroy)
	{
		Piece->Destroy();
	}
}

// ------------------------------------------------------------------ Save / load

UWWSaveGame* AWWGameMode::ReadSaveSlot() const
{
	if (!UGameplayStatics::DoesSaveGameExist(SaveSlotName(), GSaveUserIndex))
	{
		return nullptr;
	}
	UWWSaveGame* Save = Cast<UWWSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlotName(), GSaveUserIndex));
	if (!Save || Save->Version != UWWSaveGame::CurrentVersion || Save->Resolution < 2
		|| Save->Heights.Num() != Save->Resolution * Save->Resolution)
	{
		UE_LOG(LogArcane, Warning, TEXT("Save slot '%s' is missing, damaged or from another version; ignoring it."), SaveSlotName());
		return nullptr;
	}
	return Save;
}

bool AWWGameMode::SaveWorld()
{
	UWWSaveGame* Save = Cast<UWWSaveGame>(UGameplayStatics::CreateSaveGameObject(UWWSaveGame::StaticClass()));
	if (!Save || !Terrain || !Vegetation || !Environment)
	{
		return false;
	}

	Save->Version = UWWSaveGame::CurrentVersion;
	Save->Seed = Terrain->GetSeed();
	Save->Resolution = Terrain->GetResolution();
	Save->CellSize = Terrain->GetCellSize();
	Terrain->GetHeights(Save->Heights);
	Vegetation->GetAllPlants(Save->Plants);
	Vegetation->GetGroundCleared(Save->GroundCleared);
	Save->Karst = Karst ? Karst->GetPillars() : TArray<FWWKarstPillar>();
	Save->Chambers = Underground ? Underground->GetChambers() : TArray<FWWChamber>();
	AWWSculpture::SaveAll(GetWorld(), Save->Sculptures);
	Save->TimeOfDay = Environment->GetTimeOfDay();
	Save->Ruleset = static_cast<uint8>(Ruleset);

	for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
	{
		// Pieces that belong to a mystery are saved with it.
		if (It->IsGhost() || It->IsActorBeingDestroyed() || AWWPuzzleManager::IsPuzzlePiece(*It))
		{
			continue;
		}
		FWWSavedPiece& Saved = Save->Pieces.AddDefaulted_GetRef();
		Saved.DefId = It->GetDefId();
		Saved.Transform = It->GetActorTransform();
		Saved.Colors = It->GetColors();
		UWWMechanismSubsystem::Capture(*It, Saved);
	}

	Save->bHasPuzzles = true;
	Puzzles->Capture(Save->Puzzles);
	Save->bHintsEnabled = Puzzles->AreHintsEnabled();

	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		Save->PlayerControlRotation = PC->GetControlRotation();
		if (AWWWizardCharacter* Wizard = Cast<AWWWizardCharacter>(PC->GetPawn()))
		{
			Save->PlayerLocation = Wizard->GetActorLocation();
			Save->bFlying = Wizard->GetCharacterMovement()->IsFlying();
			Save->Mana = Wizard->GetSpellbook()->GetMana();
			Save->SelectedSpell = Wizard->GetSpellbook()->GetSelectedIndex();
			Wizard->GetKnowledge()->Capture(Save->Grimoire);
			Wizard->GetWardrobe()->Capture(Save);
			Wizard->GetSatchel()->Capture(Save);
		}
	}
	Textiles->Capture(Save);

	const bool bSaved = UGameplayStatics::SaveGameToSlot(Save, SaveSlotName(), GSaveUserIndex);
	ShowMessage(bSaved
		? FString::Printf(TEXT("World saved (%d built pieces, %d plants)."), Save->Pieces.Num(), Save->Plants.Num())
		: FString(TEXT("Saving failed - see the log.")));
	return bSaved;
}

bool AWWGameMode::LoadWorld()
{
	UWWSaveGame* Save = ReadSaveSlot();
	if (!Save)
	{
		ShowMessage(TEXT("No saved world to load."));
		return false;
	}
	ApplySaveToWorld(Save);
	ApplySaveToPlayer(Save);
	ShowMessage(TEXT("World loaded."));
	return true;
}

void AWWGameMode::NewWorld()
{
	NewWorld(FMath::RandRange(1, 999999), nullptr);
}

void AWWGameMode::NewWorld(int32 Seed, const TArray<FName>* NewWizard)
{
	GenerateFreshWorld(Seed);
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		const FTransform Start = GetDefaultStartTransform();
		if (APawn* Pawn = PC->GetPawn())
		{
			Pawn->SetActorLocation(Start.GetLocation(), false, nullptr, ETeleportType::TeleportPhysics);
		}
		PC->SetControlRotation(Start.Rotator());
		if (AWWWizardCharacter* Wizard = NewWizard ? Cast<AWWWizardCharacter>(PC->GetPawn()) : nullptr)
		{
			Wizard->BeginAnew(*NewWizard);
		}
	}
	ShowMessage(FString::Printf(TEXT("New world woven from seed %d%s. (Not saved until you press F5.)"), Seed,
		NewWizard ? *FString::Printf(TEXT(", and a new wizard who knows %d ideas"), NewWizard->Num()) : TEXT("")), 6.f);
	UE_LOG(LogArcane, Log, TEXT("New world from seed %d%s."), Seed, NewWizard ? TEXT(" with a new wizard") : TEXT(""));
}

void AWWGameMode::ApplySaveToWorld(const UWWSaveGame* Save)
{
	bBuildingWorld = true;
	Puzzles->ClearAll();
	DestroyAllPieces();

	if (!Terrain->LoadHeights(Save->Seed, Save->Resolution, Save->CellSize, Save->Heights))
	{
		Terrain->GenerateFromSeed(Save->Seed);
	}
	// Delved rooms cut their openings into the restored ground.
	Underground->SetChambers(Save->Chambers);
	AWWSculpture::RestoreAll(GetWorld(), Save->Sculptures);
	Vegetation->SetAllPlants(Save->Plants);
	Vegetation->SetGroundCleared(Save->GroundCleared);
	if (Mist)
	{
		Mist->Initialize(Terrain, Environment);
	}
	Environment->SetTimeOfDay(Save->TimeOfDay);
	Ruleset = static_cast<EWWRuleset>(FMath::Min<int32>(Save->Ruleset, static_cast<int32>(EWWRuleset::Count) - 1));

	UWWMechanismSubsystem* Mechanisms = UWWMechanismSubsystem::Get(this);
	for (const FWWSavedPiece& Saved : Save->Pieces)
	{
		if (AWWBuildPiece* Piece = FWWBuildCatalog::SpawnPiece(GetWorld(), Saved.DefId, Saved.Transform))
		{
			Piece->SetColors(Saved.Colors);
			if (Mechanisms)
			{
				Mechanisms->Restore(Piece, Saved);
			}
		}
	}
	if (Mechanisms)
	{
		// Levers, doors and chests take their saved places at once, and nothing counts as just set off.
		Mechanisms->SettleAll();
	}

	if (Save->bHasPuzzles)
	{
		Puzzles->Restore(Save->Puzzles);
	}
	else
	{
		// A world saved before mysteries existed gets them now.
		Puzzles->GenerateInitial(Save->Seed);
	}
	Puzzles->SetHintsEnabled(Save->bHintsEnabled);

	if (!Textiles->Restore(Save))
	{
		// A world saved before the textile trade: the clothier opens a shop in it now.
		SummonClothier();
	}
	bool bHasVillage = false, bHasHamlet = false, bHasStilts = false;
	for (const FWWSavedPiece& Saved : Save->Pieces)
	{
		bHasVillage |= Saved.DefId == FName(TEXT("TowerRoof")) || Saved.DefId == FName(TEXT("CobbleLane"));
		bHasHamlet |= Saved.DefId == FName(TEXT("RopeBridge"));
		bHasStilts |= Saved.DefId == FName(TEXT("StiltHut"));
	}
	if (bHasVillage && !bHasHamlet)
	{
		// A village saved before the treetop hamlet: it grows beside the rest.
		SummonVillage({ FName(TEXT("TreetopHamlet")) });
	}
	if (!bHasVillage)
	{
		// A world saved before the town kit: the village grows up on open ground, clear of everything built.
		SummonVillage();
	}
	if (Save->Karst.Num() > 0)
	{
		Karst->SetPillars(Save->Karst);
		UE_LOG(LogArcane, Log, TEXT("Load: %d built pieces, %d karst pillars from the save, village %s."), Save->Pieces.Num(), Save->Karst.Num(),
			bHasVillage ? TEXT("kept") : TEXT("new"));
	}
	else
	{
		GenerateKarst(Save->Seed);
	}
	if (!bHasStilts)
	{
		// A world saved before the water village: it is built in the lake now.
		SummonStiltVillage();
	}
	Glow->Initialize(Terrain, Vegetation, Environment, Save->Seed);
	// Worlds saved before the doorsteps were looked after are mended here (and saved so at the next save).
	DoorwaysSettled = SettleDoorways();
	bBuildingWorld = false;
}

void AWWGameMode::ApplySaveToPlayer(const UWWSaveGame* Save)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	AWWWizardCharacter* Wizard = PC ? Cast<AWWWizardCharacter>(PC->GetPawn()) : nullptr;
	if (!Wizard)
	{
		return;
	}
	Wizard->SetActorLocation(Save->PlayerLocation, false, nullptr, ETeleportType::TeleportPhysics);
	PC->SetControlRotation(Save->PlayerControlRotation);
	Wizard->GetCharacterMovement()->SetMovementMode(Save->bFlying ? MOVE_Flying : MOVE_Falling);
	Wizard->GetSpellbook()->SetMana(Save->Mana);
	Wizard->GetSpellbook()->SelectSpell(Save->SelectedSpell);
	Wizard->GetKnowledge()->Restore(Save->Grimoire);
	Wizard->GetWardrobe()->Restore(Save);
	Wizard->GetSatchel()->Restore(Save);
}

// --------------------------------------------------------------------- Notices

void AWWGameMode::ShowMessage(const FString& Text, float Duration)
{
	MessageText = Text;
	MessageExpiry = FPlatformTime::Seconds() + Duration;
	UE_LOG(LogArcane, Log, TEXT("%s"), *Text);
}

bool AWWGameMode::GetActiveMessage(FString& OutText) const
{
	if (MessageText.IsEmpty() || FPlatformTime::Seconds() > MessageExpiry)
	{
		return false;
	}
	OutText = MessageText;
	return true;
}
