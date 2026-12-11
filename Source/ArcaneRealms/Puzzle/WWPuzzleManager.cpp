// Arcane Realms: The Worldweaver
#include "Puzzle/WWPuzzleManager.h"

#include "ArcaneRealms.h"
#include "Building/WWBuildPiece.h"
#include "EngineUtils.h"
#include "Core/WWPuzzleLogic.h"
#include "Game/WWGameMode.h"
#include "Items/WWSatchelComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Knowledge/WWKnowledgeComponent.h"
#include "Player/WWWizardCharacter.h"
#include "Puzzle/WWPuzzle.h"
#include "World/WWTerrain.h"
#include "World/WWVegetationManager.h"

struct FWWSiteSearch
{
	WWPuzzle::FRng Rng;
	TArray<FVector> Taken;
	/** Everything already built (cottage, village, huts): a mystery levels 13 m of ground around itself. */
	TArray<FVector2D> Built;
	explicit FWWSiteSearch(uint32 Seed) : Rng(Seed) {}
};

namespace
{
	const FName GPuzzlePieceActorTag(TEXT("WWPuzzlePiece"));

	const TCHAR* LoreTopic(EWWPuzzleKind Kind)
	{
		switch (Kind)
		{
		case EWWPuzzleKind::RuneDoor: return TEXT("Lore.Vaults");
		case EWWPuzzleKind::Elemental: return TEXT("Lore.Circles");
		case EWWPuzzleKind::Telekinesis: return TEXT("Lore.RuneBlocks");
		case EWWPuzzleKind::Riddle: return TEXT("Lore.SpeakingStones");
		default: return TEXT("Lore.MirrorHalls");
		}
	}

	// What the old places keep: an item each in the satchel (Core/WWItems.h has the same names), noted in the grimoire.
	const TCHAR* const GKeepsakes[4][4] =
	{
		{ TEXT("A pouch of moonpetal seeds"), TEXT("A vial of river-pearl dust"), TEXT("A sprig of everbloom"), TEXT("A bundle of silverleaf") },
		{ TEXT("A blueprint for a rune-locked door"), TEXT("A jar of starlight dust"), TEXT("An enchanted reading lamp"), TEXT("A cutting of whispering ivy") },
		{ TEXT("A wand core of storm-struck oak"), TEXT("A shard of dragon-glass"), TEXT("A blueprint for a floating stair"), TEXT("A lens that shows hidden writing") },
		{ TEXT("The egg of an ember wren"), TEXT("A staff head of living amber"), TEXT("A key with no lock"), TEXT("A map of a place that is not there by day") },
	};
}

AWWPuzzleManager::AWWPuzzleManager()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AWWPuzzleManager::Initialize(AWWTerrain* InTerrain, AWWVegetationManager* InVegetation)
{
	Terrain = InTerrain;
	Vegetation = InVegetation;
}

bool AWWPuzzleManager::IsPuzzlePiece(const AActor* Actor)
{
	return Actor && Actor->ActorHasTag(GPuzzlePieceActorTag);
}

UWWKnowledgeComponent* AWWPuzzleManager::GetKnowledge() const
{
	const AWWWizardCharacter* Wizard = Cast<AWWWizardCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	return Wizard ? Wizard->GetKnowledge() : nullptr;
}

AWWPuzzle* AWWPuzzleManager::SpawnPuzzle(const FWWPuzzleSave& Data)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AWWPuzzle* Puzzle = GetWorld()->SpawnActor<AWWPuzzle>(AWWPuzzle::StaticClass(), FTransform(FRotator(0.f, Data.Yaw, 0.f), Data.Location), Params);
	if (Puzzle)
	{
		Puzzle->Setup(this, Data);
		Puzzles.Add(Puzzle);
	}
	return Puzzle;
}

bool AWWPuzzleManager::FindSite(FWWSiteSearch& Search, float MinRadius, float MaxRadius, FVector& OutLocation) const
{
	for (int32 Attempt = 0; Attempt < 80; ++Attempt)
	{
		const float Angle = FMath::DegreesToRadians(static_cast<float>(Search.Rng.Range(0, 359)));
		const float Radius = static_cast<float>(Search.Rng.Range(static_cast<int32>(MinRadius), static_cast<int32>(MaxRadius)));
		const float X = FMath::Cos(Angle) * Radius, Y = FMath::Sin(Angle) * Radius;
		if (!Terrain->IsInside(X, Y, 1600.f))
		{
			continue;
		}
		// Dry, fairly level ground, with room around it.
		bool bGood = true;
		for (const FVector2D& Probe : { FVector2D(0.f, 0.f), FVector2D(500.f, 0.f), FVector2D(-500.f, 0.f), FVector2D(0.f, 500.f), FVector2D(0.f, -500.f) })
		{
			bGood = bGood && Terrain->GetHeightAt(X + Probe.X, Y + Probe.Y) > Terrain->GetWaterLevel() + 80.f
				&& Terrain->GetNormalAt(X + Probe.X, Y + Probe.Y).Z > 0.9f;
		}
		const FVector Candidate(X, Y, Terrain->GetHeightAt(X, Y));
		for (const FVector& Other : Search.Taken)
		{
			bGood = bGood && FVector::DistSquared2D(Other, Candidate) > FMath::Square(1800.f);
		}
		for (const FVector2D& Piece : Search.Built)
		{
			bGood = bGood && FVector2D::DistSquared(Piece, FVector2D(Candidate)) > FMath::Square(1600.f);
		}
		if (bGood)
		{
			Search.Taken.Add(Candidate);
			OutLocation = Candidate;
			return true;
		}
	}
	return false;
}

void AWWPuzzleManager::GenerateInitial(int32 Seed)
{
	ClearAll();
	if (!Terrain)
	{
		return;
	}
	FWWSiteSearch Search(static_cast<uint32>(Seed) * 31u + 5u);
	Search.Taken.Add(FVector(0.f, 1500.f, 0.f));   // the cottage
	Search.Taken.Add(FVector(0.f, -350.f, 0.f));   // where the wizard arrives
	for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
	{
		if (!It->IsGhost() && !IsPuzzlePiece(*It))
		{
			Search.Built.Add(FVector2D(It->GetActorLocation()));
		}
	}

	const int32 NumKinds = static_cast<int32>(EWWPuzzleKind::Count);
	const int32 Total = NumKinds + 8;
	const float Reach = Terrain->GetHalfExtent() - 2500.f;
	for (int32 I = 0; I < Total; ++I)
	{
		FWWPuzzleSave Data;
		// The first five are one of each kind, close by and gentle; the rest are a mix, harder the further out they lie.
		const bool bStarter = I < NumKinds;
		const float Fraction = bStarter ? 0.f : static_cast<float>(I - NumKinds + 1) / static_cast<float>(Total - NumKinds);
		const float MinRadius = bStarter ? 2200.f : FMath::Lerp(5000.f, Reach - 2500.f, Fraction);
		const float MaxRadius = bStarter ? 4800.f : FMath::Lerp(8000.f, Reach, Fraction);
		// Starters go further out when the near ring is full of houses.
		if (!FindSite(Search, MinRadius, MaxRadius, Data.Location)
			&& (!bStarter || !FindSite(Search, MaxRadius, MaxRadius * 2.f, Data.Location)))
		{
			continue;
		}
		Data.Id = FName(*FString::Printf(TEXT("Mystery_%d_%d"), Seed, I));
		Data.Kind = static_cast<uint8>(bStarter ? I : Search.Rng.Range(0, NumKinds - 1));
		Data.Difficulty = static_cast<uint8>(bStarter ? 0 : FMath::Clamp(FMath::CeilToInt32(Fraction * 3.f), 1, 3));
		Data.Seed = Search.Rng.Range(1, 1000000);
		// The front of every mystery faces the heart of the valley.
		Data.Yaw = FMath::RadiansToDegrees(FMath::Atan2(Data.Location.Y, Data.Location.X));
		// Now and then a vault whose tablet can only be read by moonlight.
		if (!bStarter && Data.Kind == static_cast<uint8>(EWWPuzzleKind::RuneDoor) && Search.Rng.Range(0, 1) == 0)
		{
			Data.Condition = static_cast<uint8>(EWWPuzzleCondition::NightOnly);
		}

		// Level the site and clear it.
		for (int32 Pass = 0; Pass < 4; ++Pass)
		{
			Terrain->ApplyBrush(EWWTerrainBrush::Flatten, Data.Location, 1300.f, 1.f, Data.Location.Z);
		}
		Data.Location.Z = Terrain->GetHeightAt(Data.Location.X, Data.Location.Y);
		if (Vegetation)
		{
			Vegetation->RemovePlants(Data.Location, 800.f);
		}
		SpawnPuzzle(Data);
	}
	UE_LOG(LogArcane, Log, TEXT("Placed %d mysteries."), Puzzles.Num());
}

void AWWPuzzleManager::ClearAll()
{
	for (AWWPuzzle* Puzzle : Puzzles)
	{
		if (Puzzle)
		{
			Puzzle->Destroy();
		}
	}
	Puzzles.Reset();
	Riddle.Reset();
	HintTarget.Reset();
}

void AWWPuzzleManager::Capture(TArray<FWWPuzzleSave>& Out) const
{
	Out.Reset();
	for (const AWWPuzzle* Puzzle : Puzzles)
	{
		if (Puzzle)
		{
			Puzzle->Capture(Out.AddDefaulted_GetRef());
		}
	}
}

void AWWPuzzleManager::Restore(const TArray<FWWPuzzleSave>& In)
{
	ClearAll();
	for (const FWWPuzzleSave& Data : In)
	{
		SpawnPuzzle(Data);
	}
}

void AWWPuzzleManager::NotifySolved(AWWPuzzle* Puzzle)
{
	if (!Puzzle)
	{
		return;
	}
	if (Riddle.Get() == Puzzle)
	{
		Riddle.Reset();
	}
	const int32 Tier = FMath::Clamp(static_cast<int32>(Puzzle->GetDifficulty()), 0, 3);
	const FString Keepsake = GKeepsakes[Tier][FMath::Abs(Puzzle->GetSeed()) % 4];
	if (AWWGameMode* GameMode = AWWGameMode::Get(this))
	{
		GameMode->ShowMessage(FString::Printf(TEXT("The %s yields. Within: %s."), WWPuzzleNames::Kind(Puzzle->GetKind()), *Keepsake.ToLower()), 7.f);
	}

	// Mysteries pay in understanding and in things, never in power.
	const AWWWizardCharacter* Wizard = Cast<AWWWizardCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (UWWSatchelComponent* Satchel = Wizard ? Wizard->GetSatchel() : nullptr)
	{
		if (!Satchel->AddItemNamed(Keepsake))
		{
			UE_LOG(LogArcane, Warning, TEXT("Mysteries: keepsake '%s' has no item."), *Keepsake);
		}
		// And a book the wizard does not have yet, if the place keeps one: vaults keep notes, circles treatises.
		TArray<const TCHAR*> Books;
		switch (Puzzle->GetKind())
		{
		case EWWPuzzleKind::RuneDoor: Books = { TEXT("Book.Vaults"), TEXT("Book.Numerals") }; break;
		case EWWPuzzleKind::Elemental: Books = { TEXT("Book.Elements"), TEXT("Book.NightSky") }; break;
		case EWWPuzzleKind::Telekinesis: Books = { TEXT("Book.Woodwright"), TEXT("Book.Numerals") }; break;
		case EWWPuzzleKind::Riddle: Books = { TEXT("Book.Remedies"), TEXT("Book.Numerals") }; break;
		default: Books = { TEXT("Book.NightSky"), TEXT("Book.Vaults") }; break;
		}
		for (const TCHAR* Book : Books)
		{
			if (Satchel->Count(Book) == 0 && Satchel->AddItem(Book))
			{
				if (AWWGameMode* GameMode = AWWGameMode::Get(this))
				{
					GameMode->ShowMessage(FString::Printf(TEXT("The %s yields. Within: %s, and a book, %s."), WWPuzzleNames::Kind(Puzzle->GetKind()),
						*Keepsake.ToLower(), *UWWSatchelComponent::ItemName(Book)), 7.f);
				}
				break;
			}
		}
	}
	if (UWWKnowledgeComponent* Knowledge = GetKnowledge())
	{
		Knowledge->AddKeepsake(Keepsake);
		if (Puzzle->GetKind() == EWWPuzzleKind::RuneDoor || Puzzle->GetKind() == EWWPuzzleKind::Elemental)
		{
			Knowledge->Learn(TEXT("Rune.Numerals"), WWKnowledge::Puzzle);
		}
		Knowledge->Learn(LoreTopic(Puzzle->GetKind()), WWKnowledge::Puzzle);
		if (Puzzle->GetKind() == EWWPuzzleKind::Riddle)
		{
			// A speaking stone that is answered teaches in return: one element the wizard does not yet understand.
			for (const TCHAR* Element : { TEXT("Element.Fire"), TEXT("Element.Water"), TEXT("Element.Earth"), TEXT("Element.Air"), TEXT("Element.Lightning") })
			{
				if (Knowledge->Learn(Element, WWKnowledge::Instruction))
				{
					break;
				}
			}
		}
	}
}

void AWWPuzzleManager::OpenRiddle(AWWPuzzle* Puzzle)
{
	Riddle = Puzzle;
}

void AWWPuzzleManager::CloseRiddle()
{
	Riddle.Reset();
}

AWWPuzzle* AWWPuzzleManager::GetOpenRiddle() const
{
	return Riddle.Get();
}

void AWWPuzzleManager::AnswerRiddle(int32 Choice)
{
	if (AWWPuzzle* Puzzle = Riddle.Get())
	{
		Riddle.Reset();
		Puzzle->AnswerRiddle(Choice);
	}
}

void AWWPuzzleManager::ToggleHints()
{
	bHintsEnabled = !bHintsEnabled;
	if (AWWGameMode* GameMode = AWWGameMode::Get(this))
	{
		GameMode->ShowMessage(bHintsEnabled ? TEXT("Your journal will offer hints when asked [H].") : TEXT("Your journal keeps its own counsel. No hints."));
	}
}

void AWWPuzzleManager::GiveHint(const FVector& From, const FVector& Facing)
{
	AWWGameMode* GameMode = AWWGameMode::Get(this);
	if (!GameMode)
	{
		return;
	}
	if (!bHintsEnabled)
	{
		GameMode->ShowMessage(TEXT("Hints are turned off. [Shift+H] turns them on."));
		return;
	}
	AWWPuzzle* Nearest = nullptr;
	float Best = TNumericLimits<float>::Max();
	for (AWWPuzzle* Puzzle : Puzzles)
	{
		if (Puzzle && !Puzzle->IsSolved())
		{
			const float Distance = FVector::Dist2D(From, Puzzle->GetActorLocation());
			if (Distance < Best)
			{
				Best = Distance;
				Nearest = Puzzle;
			}
		}
	}
	if (!Nearest)
	{
		GameMode->ShowMessage(TEXT("Your journal has nothing to add. No mystery it knows of remains."));
		return;
	}
	if (Best > 2500.f)
	{
		// Too far to study: the journal only says which way something waits.
		const FVector To = (Nearest->GetActorLocation() - From).GetSafeNormal2D();
		const FVector Ahead = Facing.GetSafeNormal2D();
		const float Front = FVector::DotProduct(Ahead, To);
		const float Side = FVector::CrossProduct(Ahead, To).Z;
		const TCHAR* Direction = Front > 0.7f ? TEXT("ahead of you") : Front < -0.7f ? TEXT("behind you") : Side > 0.f ? TEXT("to your right") : TEXT("to your left");
		GameMode->ShowMessage(FString::Printf(TEXT("The journal's pages stir. Something waits %s, about %d paces off."), Direction, FMath::RoundToInt32(Best / 75.f)), 6.f);
		return;
	}
	if (HintTarget.Get() != Nearest)
	{
		HintTarget = Nearest;
		HintLevel = 0;
	}
	GameMode->ShowMessage(Nearest->GetHint(HintLevel), 9.f);
	HintLevel = FMath::Min(HintLevel + 1, 2);
}
