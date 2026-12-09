// Arcane Realms: The Worldweaver
#include "Puzzle/WWPuzzle.h"

#include "Audio/WWAudioDirector.h"
#include "Building/WWBuildCatalog.h"
#include "Building/WWBuildPiece.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/WWAssets.h"
#include "Game/WWGameMode.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Puzzle/WWPuzzleManager.h"
#include "World/WWEnvironment.h"
#include "World/WWTerrain.h"

namespace
{
	const FLinearColor GPuzzleStone(0.22f, 0.21f, 0.20f);
	const FLinearColor GRuneLight(0.35f, 0.85f, 1.f);
	const FLinearColor GBeamGold(1.f, 0.78f, 0.35f);
	const float GLightCell = 240.f;
	const float GDoorTravel = 350.f;
	const FName GPuzzlePieceTag(TEXT("WWPuzzlePiece"));

	const FLinearColor GBlockColors[] =
	{
		FLinearColor(1.f, 0.25f, 0.12f), FLinearColor(0.15f, 0.55f, 1.f), FLinearColor(0.25f, 0.9f, 0.3f),
		FLinearColor(0.95f, 0.8f, 0.2f), FLinearColor(0.7f, 0.3f, 1.f),
	};

	// Original riddles drawing on nature, the sky, alchemy and old northern myth.
	const FWWRiddle GRiddles[] =
	{
		{ EWWPuzzleDifficulty::Beginner, TEXT("Scattered each dusk and gathered each dawn; no field holds us and no barn stores us. What are we?"),
			{ TEXT("The stars"), TEXT("Dewdrops"), TEXT("Fireflies"), TEXT("Dreams") } },
		{ EWWPuzzleDifficulty::Beginner, TEXT("I eat wood and fear the rain. I have a tongue but no teeth, and the cauldron sings when I am near. What am I?"),
			{ TEXT("Fire"), TEXT("A woodworm"), TEXT("The wind"), TEXT("A beaver") } },
		{ EWWPuzzleDifficulty::Beginner, TEXT("I follow you all day, grow tall at evening, and vanish when the lamp goes out. What am I?"),
			{ TEXT("Your shadow"), TEXT("An echo"), TEXT("A familiar"), TEXT("The mist") } },
		{ EWWPuzzleDifficulty::Beginner, TEXT("I wear a crown of leaves in summer and of snow in winter, and I have stood in one place since before your grandmother's grandmother. What am I?"),
			{ TEXT("An old oak"), TEXT("A king"), TEXT("A river"), TEXT("A scarecrow") } },

		{ EWWPuzzleDifficulty::Intermediate, TEXT("Every month I am born thin, grow fat, and am eaten to a sliver, and the sea follows me like a hound. What am I?"),
			{ TEXT("The moon"), TEXT("The sun"), TEXT("A comet"), TEXT("The north wind") } },
		{ EWWPuzzleDifficulty::Intermediate, TEXT("The alchemist seeks me in lead, the miser in the ground, the farmer in ripe wheat, and the dawn spills me for nothing. What am I?"),
			{ TEXT("Gold"), TEXT("Honey"), TEXT("Fire"), TEXT("Rain") } },
		{ EWWPuzzleDifficulty::Intermediate, TEXT("I have no wings, yet I cross the valley. I have no voice, yet I answer every shout. I own nothing but what you give me. What am I?"),
			{ TEXT("An echo"), TEXT("A raven"), TEXT("A ghost"), TEXT("The wind") } },
		{ EWWPuzzleDifficulty::Intermediate, TEXT("I point the way but never walk it. Sailors trust me though I have never touched the sea. I alone keep my place while the sky turns. What am I?"),
			{ TEXT("The north star"), TEXT("A lighthouse"), TEXT("A weathervane"), TEXT("A signpost") } },

		{ EWWPuzzleDifficulty::Advanced, TEXT("Quick as water yet a metal, bright as silver yet no smith can forge me; I flee the finger that tries to hold me. What am I?"),
			{ TEXT("Quicksilver"), TEXT("Moonlight"), TEXT("Ice"), TEXT("Tin") } },
		{ EWWPuzzleDifficulty::Advanced, TEXT("Twice a year I make the day and the night equal, and balance the world on a blade of grass. What am I?"),
			{ TEXT("The equinox"), TEXT("The solstice"), TEXT("An eclipse"), TEXT("Midnight") } },
		{ EWWPuzzleDifficulty::Advanced, TEXT("Winter makes me from the lake and spring gives me back. I am the lake's own roof, and I float upon what I am made of. What am I?"),
			{ TEXT("Ice"), TEXT("Mist"), TEXT("A water lily"), TEXT("Snow") } },
		{ EWWPuzzleDifficulty::Advanced, TEXT("I hide the sun at noon without a cloud, and I am gone before the birds have finished falling silent. What am I?"),
			{ TEXT("An eclipse"), TEXT("A thunderstorm"), TEXT("A dragon's wing"), TEXT("Dusk") } },

		{ EWWPuzzleDifficulty::Legendary, TEXT("The first work is black, the second white, the third red. What does the alchemist hope to hold when the red work is done?"),
			{ TEXT("The philosopher's stone"), TEXT("A ruby"), TEXT("Dragon's blood"), TEXT("Molten gold") } },
		{ EWWPuzzleDifficulty::Legendary, TEXT("I am the number of wanderers the old stargazers counted, and the days the moon takes to change her face. What number am I?"),
			{ TEXT("Seven"), TEXT("Nine"), TEXT("Twelve"), TEXT("Thirteen") } },
		{ EWWPuzzleDifficulty::Legendary, TEXT("A wolf chases my golden chariot across the sky and will not catch me until the end of all things. What am I?"),
			{ TEXT("The sun"), TEXT("A falling star"), TEXT("The dawn"), TEXT("The harvest") } },
		{ EWWPuzzleDifficulty::Legendary, TEXT("No book holds me, yet every seed has read me. I tell the oak to wake and the swallow to leave, and I never come twice the same. What am I?"),
			{ TEXT("The seasons"), TEXT("The wind"), TEXT("The moon"), TEXT("A prophecy") } },
	};

	FVector LightCellLocal(const WWPuzzle::FLightGrid& Grid, int32 X, int32 Y)
	{
		return FVector((X - (Grid.Width - 1) * 0.5f) * GLightCell, (Y - (Grid.Height - 1) * 0.5f) * GLightCell, 0.f);
	}
}

namespace WWPuzzleNames
{
	const TCHAR* Kind(EWWPuzzleKind Kind)
	{
		switch (Kind)
		{
		case EWWPuzzleKind::RuneDoor: return TEXT("Rune vault");
		case EWWPuzzleKind::Elemental: return TEXT("Elemental circle");
		case EWWPuzzleKind::Telekinesis: return TEXT("Scattered runes");
		case EWWPuzzleKind::Riddle: return TEXT("Speaking stone");
		case EWWPuzzleKind::LightBeam: return TEXT("Hall of mirrors");
		default: return TEXT("Mystery");
		}
	}

	const TCHAR* Element(EWWElement Element)
	{
		switch (Element)
		{
		case EWWElement::Fire: return TEXT("Fire");
		case EWWElement::Water: return TEXT("Water");
		case EWWElement::Earth: return TEXT("Earth");
		case EWWElement::Air: return TEXT("Air");
		case EWWElement::Lightning: return TEXT("Lightning");
		default: return TEXT("Element");
		}
	}

	FLinearColor ElementColor(EWWElement Element)
	{
		switch (Element)
		{
		case EWWElement::Fire: return FLinearColor(1.f, 0.22f, 0.05f);
		case EWWElement::Water: return FLinearColor(0.1f, 0.4f, 1.f);
		case EWWElement::Earth: return FLinearColor(0.2f, 0.8f, 0.15f);
		case EWWElement::Air: return FLinearColor(0.9f, 0.95f, 1.f);
		case EWWElement::Lightning: return FLinearColor(0.65f, 0.3f, 1.f);
		default: return FLinearColor::White;
		}
	}

	const TCHAR* Difficulty(EWWPuzzleDifficulty Difficulty)
	{
		switch (Difficulty)
		{
		case EWWPuzzleDifficulty::Beginner: return TEXT("Beginner");
		case EWWPuzzleDifficulty::Intermediate: return TEXT("Intermediate");
		case EWWPuzzleDifficulty::Advanced: return TEXT("Advanced");
		case EWWPuzzleDifficulty::Legendary: return TEXT("Legendary");
		default: return TEXT("Unknown");
		}
	}
}

AWWPuzzle::AWWPuzzle()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

// ------------------------------------------------------------------- Building

UMaterialInstanceDynamic* AWWPuzzle::Stone()
{
	if (!StoneMaterial)
	{
		StoneMaterial = WWAssets::MakeSurface(this, TEXT("Stone"), FLinearColor(0.8f, 0.8f, 0.8f));
		if (!StoneMaterial)
		{
			StoneMaterial = WWAssets::MakeTint(this, GPuzzleStone, 0.95f);
		}
	}
	return StoneMaterial;
}

UMaterialInstanceDynamic* AWWPuzzle::Glow(const FLinearColor& Color, float Strength)
{
	return WWAssets::MakeTint(this, Color, 0.3f, Strength);
}

UStaticMeshComponent* AWWPuzzle::AddShape(UStaticMesh* Shape, const FVector& Local, const FRotator& Rotation, const FVector& SizeCm, UMaterialInterface* Material, bool bCollide)
{
	UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(this);
	Component->SetupAttachment(GetRootComponent());
	Component->SetStaticMesh(Shape);
	Component->SetRelativeLocationAndRotation(Local, Rotation);
	Component->SetRelativeScale3D(SizeCm / 100.f);   // engine shapes are 100 units across
	Component->SetMaterial(0, Material);
	Component->SetCollisionProfileName(bCollide ? TEXT("BlockAll") : TEXT("NoCollision"));
	Component->SetMobility(EComponentMobility::Movable);
	Component->RegisterComponent();
	Shapes.Add(Component);
	return Component;
}

AWWPuzzle::FPart& AWWPuzzle::AddPart(EPart Type, int32 Index, UStaticMeshComponent* Body, UStaticMeshComponent* Accent, const FVector& Local)
{
	FPart& Part = Parts.AddDefaulted_GetRef();
	Part.Type = Type;
	Part.Index = Index;
	Part.Body = Body;
	Part.Accent = Accent;
	Part.Local = Local;
	return Part;
}

const AWWPuzzle::FPart* AWWPuzzle::FindPart(const UPrimitiveComponent* Component) const
{
	if (!Component)
	{
		return nullptr;
	}
	for (const FPart& Part : Parts)
	{
		if (Part.Body == Component || Part.Accent == Component)
		{
			return &Part;
		}
	}
	return nullptr;
}

float AWWPuzzle::GroundAt(float LocalX, float LocalY) const
{
	const AWWGameMode* GameMode = AWWGameMode::Get(this);
	const AWWTerrain* Terrain = GameMode ? GameMode->GetTerrain() : nullptr;
	if (!Terrain)
	{
		return 0.f;
	}
	const FVector World = GetActorTransform().TransformPosition(FVector(LocalX, LocalY, 0.f));
	return Terrain->GetHeightAt(World.X, World.Y) - GetActorLocation().Z;
}

void AWWPuzzle::Setup(AWWPuzzleManager* InManager, const FWWPuzzleSave& In)
{
	Manager = InManager;
	Data = In;
	Data.Kind = FMath::Min<uint8>(Data.Kind, static_cast<uint8>(EWWPuzzleKind::Count) - 1);
	Data.Difficulty = FMath::Min<uint8>(Data.Difficulty, static_cast<uint8>(EWWPuzzleDifficulty::Count) - 1);
	SetActorLocationAndRotation(In.Location, FRotator(0.f, In.Yaw, 0.f));

	Dots = NewObject<UInstancedStaticMeshComponent>(this, TEXT("RuneDots"));
	Bars = NewObject<UInstancedStaticMeshComponent>(this, TEXT("RuneBars"));
	for (UInstancedStaticMeshComponent* Runes : { Dots.Get(), Bars.Get() })
	{
		Runes->SetupAttachment(GetRootComponent());
		Runes->SetStaticMesh(Runes == Dots ? WWAssets::Sphere() : WWAssets::Cube());
		Runes->SetMaterial(0, Glow(GRuneLight, 6.f));
		Runes->SetCollisionProfileName(TEXT("NoCollision"));
		Runes->SetCastShadow(false);
		Runes->RegisterComponent();
	}

	switch (GetKind())
	{
	case EWWPuzzleKind::RuneDoor: BuildRuneDoor(); break;
	case EWWPuzzleKind::Elemental: BuildElemental(); break;
	case EWWPuzzleKind::Telekinesis: BuildTelekinesis(In.Movables); break;
	case EWWPuzzleKind::Riddle: BuildRiddle(); break;
	default: BuildLightBeam(); break;
	}

	if (Data.bSolved)
	{
		DoorDrop = GDoorTravel;
		if (Door)
		{
			Door->SetRelativeLocation(DoorHome - FVector(0.f, 0.f, DoorDrop));
		}
	}
	bClueWasVisible = ClueVisible();
	Refresh();
}

void AWWPuzzle::BuildRuneDoor()
{
	const WWPuzzle::FRuneSequence Sequence = WWPuzzle::MakeRuneSequence(static_cast<uint32>(Data.Seed), Data.Difficulty);
	Numbers.Reset();
	for (int32 I = 0; I < Sequence.Count; ++I)
	{
		Numbers.Add(Sequence.Terms[I]);
	}
	Answer = Sequence.Answer;
	RuneRule = Sequence.Rule;
	if (Data.State.Num() != Sequence.Dials)
	{
		Data.State.Init(0, Sequence.Dials);
	}

	// A small stone vault, entered from -X. The door slab sinks into the ground when the answer is dialled.
	const float Base = GroundAt(150.f, 0.f) - 20.f;
	UStaticMesh* Cube = WWAssets::Cube();
	for (const float Side : { -1.f, 1.f })
	{
		AddShape(Cube, FVector(150.f, Side * 170.f, Base + 170.f), FRotator::ZeroRotator, FVector(340.f, 40.f, 340.f), Stone());
	}
	AddShape(Cube, FVector(320.f, 0.f, Base + 170.f), FRotator::ZeroRotator, FVector(40.f, 380.f, 340.f), Stone());
	AddShape(Cube, FVector(150.f, 0.f, Base + 365.f), FRotator::ZeroRotator, FVector(420.f, 440.f, 50.f), Stone());

	DoorHome = FVector(-10.f, 0.f, Base + 170.f);
	UMaterialInstanceDynamic* DoorMaterial = WWAssets::MakeSurface(this, TEXT("Slate"), FLinearColor::White);
	Door = AddShape(Cube, DoorHome, FRotator::ZeroRotator, FVector(30.f, 300.f, 340.f), DoorMaterial ? DoorMaterial : WWAssets::MakeTint(this, FLinearColor(0.09f, 0.095f, 0.11f), 0.8f));

	// What the vault keeps.
	UMaterialInstanceDynamic* Wood = WWAssets::MakeSurface(this, TEXT("Oak"), FLinearColor::White);
	AddShape(Cube, FVector(200.f, 0.f, Base + 50.f), FRotator::ZeroRotator, FVector(70.f, 110.f, 60.f), Wood ? Wood : WWAssets::MakeTint(this, FLinearColor(0.22f, 0.13f, 0.06f), 0.8f));
	AddShape(Cube, FVector(200.f, 0.f, Base + 84.f), FRotator::ZeroRotator, FVector(74.f, 114.f, 8.f), Glow(GBeamGold, 4.f), false);

	Light = NewObject<UPointLightComponent>(this, TEXT("VaultLight"));
	Light->SetupAttachment(GetRootComponent());
	Light->SetRelativeLocation(FVector(180.f, 0.f, Base + 220.f));
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetLightColor(GBeamGold);
	Light->SetAttenuationRadius(900.f);
	Light->SetIntensity(Data.bSolved ? 30.f : 0.f);
	Light->RegisterComponent();

	// The clue tablet stands to the left of the door.
	AddShape(Cube, FVector(-30.f, -340.f, Base + 150.f), FRotator::ZeroRotator, FVector(24.f, 330.f, 210.f), Stone());

	// One pillar per digit of the answer.
	for (int32 I = 0; I < Sequence.Dials; ++I)
	{
		const float Y = (I - (Sequence.Dials - 1) * 0.5f) * 120.f;
		const float Ground = GroundAt(-230.f, Y);
		UStaticMeshComponent* Pillar = AddShape(WWAssets::Cylinder(), FVector(-230.f, Y, Ground + 50.f), FRotator::ZeroRotator, FVector(70.f, 70.f, 120.f), Stone());
		AddPart(EPart::Dial, I, Pillar, nullptr, FVector(-230.f, Y, Ground + 110.f));
	}
}

void AWWPuzzle::BuildElemental()
{
	const WWPuzzle::FElementOrder Order = WWPuzzle::MakeElementOrder(static_cast<uint32>(Data.Seed), Data.Difficulty, static_cast<int32>(EWWElement::Count));
	Numbers.Reset();
	Elements.Reset();
	Wanted.Reset();
	for (int32 I = 0; I < Order.Count; ++I)
	{
		Numbers.Add(Order.Numbers[I]);
		Elements.Add(Order.Elements[I]);
		Wanted.Add(Order.Sequence[I]);
	}
	if (Data.State.Num() != 1)
	{
		Data.State.Init(0, 1);
	}
	Data.State[0] = FMath::Clamp(Data.State[0], 0, Order.Count);

	// Pedestals in a shallow arc facing -X.
	for (int32 I = 0; I < Order.Count; ++I)
	{
		const float Offset = I - (Order.Count - 1) * 0.5f;
		const float X = Offset * Offset * 28.f, Y = Offset * 200.f;
		const float Ground = GroundAt(X, Y);
		const FLinearColor ElementTint = WWPuzzleNames::ElementColor(static_cast<EWWElement>(Elements[I]));
		UStaticMeshComponent* Pedestal = AddShape(WWAssets::Cylinder(), FVector(X, Y, Ground + 50.f), FRotator::ZeroRotator, FVector(90.f, 90.f, 120.f), Stone());
		UStaticMeshComponent* Bowl = AddShape(WWAssets::Sphere(), FVector(X, Y, Ground + 118.f), FRotator::ZeroRotator, FVector(70.f, 70.f, 36.f), Glow(ElementTint * 0.1f, 0.f));
		AddShape(WWAssets::Cube(), FVector(X - 46.f, Y, Ground + 52.f), FRotator::ZeroRotator, FVector(8.f, 24.f, 24.f), Glow(ElementTint, 3.f), false);
		AddPart(EPart::Pedestal, I, Pedestal, Bowl, FVector(X, Y, Ground + 110.f));
	}
}

void AWWPuzzle::BuildTelekinesis(const TArray<FTransform>& SavedMovables)
{
	const int32 Count = FMath::Min<int32>(2 + Data.Difficulty, UE_ARRAY_COUNT(GBlockColors));
	WWPuzzle::FRng Rng(static_cast<uint32>(Data.Seed));
	const AWWGameMode* GameMode = AWWGameMode::Get(this);
	const AWWTerrain* Terrain = GameMode ? GameMode->GetTerrain() : nullptr;

	for (int32 I = 0; I < Count; ++I)
	{
		const float Y = (I - (Count - 1) * 0.5f) * 230.f;
		const float Ground = GroundAt(0.f, Y);
		UStaticMeshComponent* Ring = AddShape(WWAssets::Cylinder(), FVector(0.f, Y, Ground + 8.f), FRotator::ZeroRotator, FVector(160.f, 160.f, 24.f), Stone());
		UStaticMeshComponent* Mark = AddShape(WWAssets::Cylinder(), FVector(0.f, Y, Ground + 10.f), FRotator::ZeroRotator, FVector(110.f, 110.f, 24.f), Glow(GBlockColors[I], 1.5f), false);
		AddPart(EPart::Socket, I, Ring, Mark, FVector(0.f, Y, Ground + 22.f));

		// The block that belongs here lies somewhere nearby, or where the wizard last left it.
		FTransform Where;
		if (SavedMovables.IsValidIndex(I))
		{
			Where = SavedMovables[I];
		}
		else
		{
			const float Angle = FMath::DegreesToRadians(static_cast<float>(Rng.Range(0, 359)));
			const float Distance = static_cast<float>(Rng.Range(450, 800 + Data.Difficulty * 250));
			FVector World = GetActorTransform().TransformPosition(FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.f));
			World.Z = Terrain ? Terrain->GetHeightAt(World.X, World.Y) : World.Z;
			Where = FTransform(FRotator(0.f, static_cast<float>(Rng.Range(0, 359)), 0.f), World);
		}
		AWWBuildPiece* Block = FWWBuildCatalog::SpawnPiece(GetWorld(), TEXT("RuneBlock"), Where);
		if (Block)
		{
			Block->Tags.Add(GPuzzlePieceTag);
			TArray<FLinearColor> BlockColors = Block->GetColors();
			if (BlockColors.IsValidIndex(WWBuildSlot::Accent))
			{
				BlockColors[WWBuildSlot::Accent] = GBlockColors[I];
				Block->SetColors(BlockColors);
			}
		}
		Movables.Add(Block);
	}
}

void AWWPuzzle::BuildRiddle()
{
	// Prefer a riddle of this stone's difficulty.
	TArray<int32> Candidates;
	for (int32 I = 0; I < static_cast<int32>(UE_ARRAY_COUNT(GRiddles)); ++I)
	{
		if (static_cast<uint8>(GRiddles[I].Difficulty) == Data.Difficulty)
		{
			Candidates.Add(I);
		}
	}
	WWPuzzle::FRng Rng(static_cast<uint32>(Data.Seed));
	RiddleIndex = Candidates.Num() > 0 ? Candidates[Rng.Range(0, Candidates.Num() - 1)] : Rng.Range(0, static_cast<int32>(UE_ARRAY_COUNT(GRiddles)) - 1);
	for (int32 I = 3; I > 0; --I)
	{
		Swap(RiddleOrder[I], RiddleOrder[Rng.Range(0, I)]);
	}

	// A leaning standing stone with a slit of light where its voice comes from.
	const float Ground = GroundAt(0.f, 0.f);
	UStaticMeshComponent* Menhir = AddShape(WWAssets::Cube(), FVector(0.f, 0.f, Ground + 130.f), FRotator(3.f, 8.f, 0.f), FVector(60.f, 95.f, 300.f), Stone());
	UStaticMeshComponent* Voice = AddShape(WWAssets::Cube(), FVector(-33.f, 0.f, Ground + 215.f), FRotator(3.f, 8.f, 0.f), FVector(5.f, 46.f, 7.f), Glow(GRuneLight, 8.f), false);
	AddPart(EPart::Speaker, 0, Menhir, Voice, FVector(0.f, 0.f, Ground + 215.f));
}

void AWWPuzzle::BuildLightBeam()
{
	Grid = WWPuzzle::MakeLightGrid(static_cast<uint32>(Data.Seed), Data.Difficulty);

	TArray<int32> MirrorCells;
	for (int32 I = 0; I < WWPuzzle::MaxLightSize * WWPuzzle::MaxLightSize; ++I)
	{
		if (Grid.Cells[I] != WWPuzzle::Empty)
		{
			MirrorCells.Add(I);
		}
	}
	if (Data.State.Num() == MirrorCells.Num())
	{
		for (int32 I = 0; I < MirrorCells.Num(); ++I)
		{
			Grid.Cells[MirrorCells[I]] = Data.State[I] == WWPuzzle::MirrorRising ? WWPuzzle::MirrorRising : WWPuzzle::MirrorFalling;
		}
	}

	BeamZ = GroundAt(0.f, 0.f) + 150.f;
	auto AddStand = [this](const FVector& Local, float Diameter, float TopBelowBeam)
	{
		const float Ground = GroundAt(Local.X, Local.Y) - 15.f;
		const float Top = BeamZ - TopBelowBeam;
		AddShape(WWAssets::Cylinder(), FVector(Local.X, Local.Y, (Ground + Top) * 0.5f), FRotator::ZeroRotator, FVector(Diameter, Diameter, FMath::Max(10.f, Top - Ground)), Stone());
	};

	const FVector EmitterLocal = LightCellLocal(Grid, Grid.EmitterX, Grid.EmitterY);
	AddStand(EmitterLocal, 60.f, 40.f);
	AddShape(WWAssets::Cone(), FVector(EmitterLocal.X, EmitterLocal.Y, BeamZ), FRotator::ZeroRotator, FVector(44.f, 44.f, 80.f), Glow(GBeamGold, 20.f));

	const FVector ReceiverLocal = LightCellLocal(Grid, Grid.ReceiverX, Grid.ReceiverY);
	AddStand(ReceiverLocal, 60.f, 30.f);
	Receiver = AddShape(WWAssets::Sphere(), FVector(ReceiverLocal.X, ReceiverLocal.Y, BeamZ), FRotator::ZeroRotator, FVector(56.f), Glow(GBeamGold * 0.05f, 0.f));

	UMaterialInstanceDynamic* Silver = WWAssets::MakeTint(this, FLinearColor(0.82f, 0.86f, 0.9f), 0.04f);
	for (const int32 Cell : MirrorCells)
	{
		const FVector Local = LightCellLocal(Grid, Cell % WWPuzzle::MaxLightSize, Cell / WWPuzzle::MaxLightSize);
		AddStand(Local, 46.f, 66.f);
		UStaticMeshComponent* Plate = AddShape(WWAssets::Cube(), FVector(Local.X, Local.Y, BeamZ), FRotator::ZeroRotator, FVector(6.f, 150.f, 130.f), Silver);
		AddPart(EPart::Mirror, Cell, Plate, nullptr, FVector(Local.X, Local.Y, BeamZ));
	}
}

// --------------------------------------------------------------------- Drawing

void AWWPuzzle::AddDigit(int32 Digit, const FVector& Center, const FVector& Right, const FVector& Facing, float Size)
{
	// The old numerals: a bar counts five, a dot counts one, an upright stroke is nothing.
	const FVector Up = FVector::UpVector;
	const FQuat Rotation = FRotationMatrix::MakeFromXZ(Facing, Up).ToQuat();
	const FVector Front = Center + Facing * 1.5f;
	if (Digit <= 0)
	{
		Bars->AddInstance(FTransform(Rotation, Front, FVector(0.02f, Size * 0.001f, Size * 0.0055f)));
		return;
	}
	const int32 NumBars = Digit / 5, NumDots = Digit % 5;
	if (NumBars > 0)
	{
		const FVector At = Front - Up * (NumDots > 0 ? Size * 0.16f : 0.f);
		Bars->AddInstance(FTransform(Rotation, At, FVector(0.02f, Size * 0.0075f, Size * 0.001f)));
	}
	for (int32 I = 0; I < NumDots; ++I)
	{
		const FVector At = Front + Right * ((I - (NumDots - 1) * 0.5f) * Size * 0.19f) + Up * (NumBars > 0 ? Size * 0.12f : 0.f);
		Dots->AddInstance(FTransform(FQuat::Identity, At, FVector(Size * 0.0014f)));
	}
}

void AWWPuzzle::AddNumber(int32 Value, int32 Digits, const FVector& Center, const FVector& Facing, float DigitSize)
{
	TArray<int32, TInlineAllocator<4>> Places;
	Value = FMath::Max(0, Value);
	do
	{
		Places.Insert(Value % 10, 0);
		Value /= 10;
	} while (Value > 0 || Places.Num() < Digits);

	// As seen by someone facing the carving.
	const FVector Right = FVector::CrossProduct(FVector::UpVector, -Facing).GetSafeNormal();
	for (int32 I = 0; I < Places.Num(); ++I)
	{
		AddDigit(Places[I], Center + Right * ((I - (Places.Num() - 1) * 0.5f) * DigitSize), Right, Facing, DigitSize);
	}
}

bool AWWPuzzle::ClueVisible() const
{
	if (static_cast<EWWPuzzleCondition>(Data.Condition) != EWWPuzzleCondition::NightOnly || Data.bSolved)
	{
		return true;
	}
	const AWWGameMode* GameMode = AWWGameMode::Get(this);
	const AWWEnvironment* Environment = GameMode ? GameMode->GetEnvironment() : nullptr;
	const float Hour = Environment ? Environment->GetTimeOfDay() : 0.f;
	return Hour < 5.5f || Hour > 19.5f;
}

void AWWPuzzle::Refresh()
{
	Dots->ClearInstances();
	Bars->ClearInstances();
	const FVector Front(-1.f, 0.f, 0.f);

	switch (GetKind())
	{
	case EWWPuzzleKind::RuneDoor:
	{
		if (ClueVisible())
		{
			// Three numbers to a row on the tablet; the space after the last is the question.
			const float Base = DoorHome.Z;
			for (int32 I = 0; I < Numbers.Num(); ++I)
			{
				const FVector At(-43.f, -340.f + (I % 3 - 1) * 105.f, Base - 20.f + (I / 3 == 0 ? 45.f : -45.f));
				AddNumber(Numbers[I], 0, At, Front, 28.f);
			}
		}
		for (const FPart& Part : Parts)
		{
			if (Part.Type == EPart::Dial && Data.State.IsValidIndex(Part.Index))
			{
				AddNumber(Data.State[Part.Index], 1, Part.Local + FVector(0.f, 0.f, 40.f), Front, 46.f);
			}
		}
		break;
	}
	case EWWPuzzleKind::Elemental:
	{
		const int32 Progress = Data.State.Num() > 0 ? Data.State[0] : 0;
		for (const FPart& Part : Parts)
		{
			if (Part.Type != EPart::Pedestal)
			{
				continue;
			}
			AddNumber(Numbers[Part.Index], 0, Part.Local + FVector(-47.f, 0.f, -20.f), Front, 24.f);
			const bool bLit = Data.bSolved || (Wanted.Find(Part.Index) != INDEX_NONE && Wanted.Find(Part.Index) < Progress);
			const FLinearColor ElementTint = WWPuzzleNames::ElementColor(static_cast<EWWElement>(Elements[Part.Index]));
			Part.Accent->SetMaterial(0, bLit ? Glow(ElementTint, 14.f) : Glow(ElementTint * 0.1f, 0.f));
		}
		break;
	}
	case EWWPuzzleKind::Telekinesis:
		for (const FPart& Part : Parts)
		{
			if (Part.Type == EPart::Socket && Part.Index < static_cast<int32>(UE_ARRAY_COUNT(GBlockColors)))
			{
				const bool bFilled = Data.bSolved || (SocketMask & (1 << Part.Index)) != 0;
				Part.Accent->SetMaterial(0, Glow(GBlockColors[Part.Index], bFilled ? 12.f : 1.5f));
			}
		}
		break;
	case EWWPuzzleKind::Riddle:
		for (const FPart& Part : Parts)
		{
			if (Part.Type == EPart::Speaker)
			{
				const bool bLocked = GetWorld() && GetWorld()->GetTimeSeconds() < RiddleLockedUntil;
				Part.Accent->SetMaterial(0, Data.bSolved ? Glow(GBeamGold, 10.f) : (bLocked ? Glow(GRuneLight * 0.1f, 0.f) : Glow(GRuneLight, 8.f)));
			}
		}
		break;
	default:
		for (const FPart& Part : Parts)
		{
			if (Part.Type == EPart::Mirror)
			{
				Part.Body->SetRelativeRotation(FRotator(0.f, Grid.Cells[Part.Index] == WWPuzzle::MirrorRising ? -45.f : 45.f, 0.f));
			}
		}
		RefreshBeam();
		break;
	}
}

void AWWPuzzle::RefreshBeam()
{
	int32 PathX[WWPuzzle::MaxLightPath], PathY[WWPuzzle::MaxLightPath], Length = 0;
	const bool bArrives = WWPuzzle::TraceLight(Grid, PathX, PathY, &Length);

	for (int32 I = 0; I + 1 < Length; ++I)
	{
		if (!BeamShapes.IsValidIndex(I))
		{
			UStaticMeshComponent* Segment = NewObject<UStaticMeshComponent>(this);
			Segment->SetupAttachment(GetRootComponent());
			Segment->SetStaticMesh(WWAssets::Cylinder());
			Segment->SetMaterial(0, Glow(GBeamGold, 40.f));
			Segment->SetCollisionProfileName(TEXT("NoCollision"));
			Segment->SetCastShadow(false);
			Segment->SetMobility(EComponentMobility::Movable);
			Segment->RegisterComponent();
			BeamShapes.Add(Segment);
		}
		const FVector A = LightCellLocal(Grid, PathX[I], PathY[I]) + FVector(0.f, 0.f, BeamZ);
		const FVector B = LightCellLocal(Grid, PathX[I + 1], PathY[I + 1]) + FVector(0.f, 0.f, BeamZ);
		const FVector Along = B - A;
		BeamShapes[I]->SetRelativeLocationAndRotation((A + B) * 0.5f, FRotationMatrix::MakeFromZ(Along.GetSafeNormal()).Rotator());
		BeamShapes[I]->SetRelativeScale3D(FVector(0.035f, 0.035f, Along.Size() / 100.f));
		BeamShapes[I]->SetVisibility(true);
	}
	for (int32 I = FMath::Max(0, Length - 1); I < BeamShapes.Num(); ++I)
	{
		BeamShapes[I]->SetVisibility(false);
	}
	if (Receiver)
	{
		Receiver->SetMaterial(0, bArrives ? Glow(GBeamGold, 25.f) : Glow(GBeamGold * 0.05f, 0.f));
	}
}

// ----------------------------------------------------------------- Interaction

FString AWWPuzzle::GetPrompt(const UPrimitiveComponent* Part) const
{
	const FPart* Found = FindPart(Part);
	if (!Found || Data.bSolved)
	{
		return FString();
	}
	switch (Found->Type)
	{
	case EPart::Dial: return TEXT("[R] Turn the rune pillar");
	case EPart::Mirror: return TEXT("[R] Turn the mirror");
	case EPart::Speaker: return TEXT("[R] Listen to the speaking stone");
	case EPart::Pedestal: return TEXT("Cast an element at the pedestal");
	case EPart::Socket: return TEXT("Something belongs in this ring");
	default: return FString();
	}
}

void AWWPuzzle::Interact(UPrimitiveComponent* Part)
{
	const FPart* Found = FindPart(Part);
	if (!Found)
	{
		return;
	}
	Data.bDiscovered = true;
	if (Data.bSolved)
	{
		Say(TEXT("This mystery has given up its secret."), 3.f);
		return;
	}

	if (Found->Type == EPart::Dial && Data.State.IsValidIndex(Found->Index))
	{
		Data.State[Found->Index] = (Data.State[Found->Index] + 1) % 10;
		PlaySound(TEXT("Puzzle.Mechanism"), Found->Local);
		int32 Shown = 0;
		for (const int32 Digit : Data.State)
		{
			Shown = Shown * 10 + Digit;
		}
		if (Shown == Answer)
		{
			Solve(true);
		}
		Refresh();
	}
	else if (Found->Type == EPart::Mirror)
	{
		Grid.Cells[Found->Index] = Grid.Cells[Found->Index] == WWPuzzle::MirrorRising ? WWPuzzle::MirrorFalling : WWPuzzle::MirrorRising;
		PlaySound(TEXT("Puzzle.Mechanism"), Found->Local);
		if (WWPuzzle::TraceLight(Grid))
		{
			Solve(true);
		}
		Refresh();
	}
	else if (Found->Type == EPart::Speaker)
	{
		if (GetWorld()->GetTimeSeconds() < RiddleLockedUntil)
		{
			Say(TEXT("The stone is silent. It will speak again when it has forgotten your answer."), 4.f);
		}
		else if (Manager)
		{
			Manager->OpenRiddle(this);
		}
	}
}

bool AWWPuzzle::ApplyElement(UPrimitiveComponent* Part, EWWElement Element)
{
	const FPart* Found = FindPart(Part);
	if (!Found || Found->Type != EPart::Pedestal || Data.bSolved || Data.State.Num() < 1)
	{
		return false;
	}
	Data.bDiscovered = true;
	int32& Progress = Data.State[0];
	const int32 Place = Wanted.Find(Found->Index);
	if (Place != INDEX_NONE && Place < Progress)
	{
		return true;   // already awake
	}
	if (Wanted.IsValidIndex(Progress) && Wanted[Progress] == Found->Index && Elements[Found->Index] == static_cast<int32>(Element))
	{
		++Progress;
		PlaySound(TEXT("Puzzle.Activate"), Found->Local);
		if (Progress >= Wanted.Num())
		{
			Solve(true);
		}
	}
	else
	{
		if (Progress > 0)
		{
			Say(TEXT("The pedestals fall dark. Something was out of turn."), 4.f);
		}
		Progress = 0;
		PlaySound(TEXT("Puzzle.Fail"), Found->Local);
	}
	Refresh();
	return true;
}

const FWWRiddle* AWWPuzzle::GetRiddle() const
{
	return GetKind() == EWWPuzzleKind::Riddle ? &GRiddles[FMath::Clamp<int32>(RiddleIndex, 0, UE_ARRAY_COUNT(GRiddles) - 1)] : nullptr;
}

void AWWPuzzle::GetRiddleOptions(TArray<FString>& Out) const
{
	Out.Reset();
	if (const FWWRiddle* Riddle = GetRiddle())
	{
		for (const int32 Which : RiddleOrder)
		{
			Out.Add(Riddle->Answers[Which]);
		}
	}
}

void AWWPuzzle::AnswerRiddle(int32 Choice)
{
	if (Data.bSolved || GetKind() != EWWPuzzleKind::Riddle || Choice < 0 || Choice > 3)
	{
		return;
	}
	if (RiddleOrder[Choice] == 0)
	{
		Solve(true);
	}
	else
	{
		RiddleLockedUntil = GetWorld()->GetTimeSeconds() + 30.0;
		bRiddleWasLocked = true;
		PlaySound(TEXT("Puzzle.Fail"), FVector::ZeroVector);
		Say(TEXT("\"No.\" The light in the stone gutters out. It will not listen again for a while."), 5.f);
	}
	Refresh();
}

FString AWWPuzzle::GetHint(int32 Level) const
{
	Level = FMath::Clamp(Level, 0, 2);
	switch (GetKind())
	{
	case EWWPuzzleKind::RuneDoor:
	{
		if (!ClueVisible())
		{
			return TEXT("The tablet is blank by day. Some carvings only drink moonlight.");
		}
		if (Level == 0) { return TEXT("The carved numbers follow a pattern. The pillars must show the number that comes next."); }
		if (Level == 1) { return TEXT("The old numerals: a bar counts five, a dot counts one, an upright stroke is nothing. Each group is one digit."); }
		switch (RuneRule)
		{
		case WWPuzzle::Arithmetic: return TEXT("Each number grows by the same amount.");
		case WWPuzzle::Geometric: return TEXT("Each number is the one before it, multiplied by the same amount.");
		case WWPuzzle::Additive: return TEXT("Each number is the sum of the two before it.");
		case WWPuzzle::Squares: return TEXT("Each is a whole number multiplied by itself.");
		case WWPuzzle::Alternating: return TEXT("Two different steps take turns.");
		default: return TEXT("None of these numbers can be divided, except by one and by itself.");
		}
	}
	case EWWPuzzleKind::Elemental:
	{
		if (Level == 0) { return TEXT("Each pedestal bears a number and a coloured gem. They must be woken in the right order."); }
		if (Level == 1) { return TEXT("Lowest number first. The gem names the element: red fire, blue water, green earth, white air, violet lightning."); }
		const int32 Progress = Data.State.Num() > 0 ? Data.State[0] : 0;
		if (Wanted.IsValidIndex(Progress))
		{
			return FString::Printf(TEXT("Next: the pedestal marked %d wants %s."), Numbers[Wanted[Progress]],
				WWPuzzleNames::Element(static_cast<EWWElement>(Elements[Wanted[Progress]])));
		}
		return FString();
	}
	case EWWPuzzleKind::Telekinesis:
		if (Level == 0) { return TEXT("Things lie scattered here that belong together."); }
		if (Level == 1) { return TEXT("Each rune block glows with the colour of one ring. The Levitate spell will carry them."); }
		return TEXT("Set each block down in the middle of the ring of its own colour.");
	case EWWPuzzleKind::Riddle:
	{
		if (Level == 0) { return TEXT("The stone answers only to the right word. Think on what it describes, line by line."); }
		if (Level == 1) { return TEXT("A wrong answer silences it for a short while. Nothing worse."); }
		const FWWRiddle* Riddle = GetRiddle();
		return Riddle ? FString::Printf(TEXT("It is neither \"%s\" nor \"%s\"."), Riddle->Answers[1], Riddle->Answers[2]) : FString();
	}
	default:
	{
		if (Level == 0) { return TEXT("The light wants to reach the dark crystal."); }
		if (Level == 1) { return TEXT("Each mirror turns the beam a quarter turn. Not every mirror need be touched."); }
		const int32 Flips = WWPuzzle::MinLightFlips(Grid);
		return FString::Printf(TEXT("%d mirror%s must be turned."), Flips, Flips == 1 ? TEXT("") : TEXT("s"));
	}
	}
}

// --------------------------------------------------------------------- Running

void AWWPuzzle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (Data.bSolved && Door && DoorDrop < GDoorTravel)
	{
		DoorDrop = FMath::Min(GDoorTravel, DoorDrop + DeltaSeconds * 110.f);
		Door->SetRelativeLocation(DoorHome - FVector(0.f, 0.f, DoorDrop));
	}

	CheckTimer += DeltaSeconds;
	if (CheckTimer < 0.25f)
	{
		return;
	}
	CheckTimer = 0.f;

	bool bRefresh = false;
	const bool bClue = ClueVisible();
	if (bClue != bClueWasVisible)
	{
		bClueWasVisible = bClue;
		bRefresh = true;
	}
	if (bRiddleWasLocked && GetWorld()->GetTimeSeconds() >= RiddleLockedUntil)
	{
		bRiddleWasLocked = false;
		bRefresh = true;
	}

	if (GetKind() == EWWPuzzleKind::Telekinesis && !Data.bSolved)
	{
		int32 Mask = 0, Sockets = 0;
		for (const FPart& Part : Parts)
		{
			if (Part.Type != EPart::Socket)
			{
				continue;
			}
			++Sockets;
			const AWWBuildPiece* Block = Movables.IsValidIndex(Part.Index) ? Movables[Part.Index].Get() : nullptr;
			if (Block)
			{
				const FVector Socket = GetActorTransform().TransformPosition(Part.Local);
				const FVector Delta = Block->GetActorLocation() - Socket;
				if (Delta.Size2D() < 75.f && FMath::Abs(Delta.Z) < 90.f)
				{
					Mask |= 1 << Part.Index;
				}
			}
		}
		if (Mask != SocketMask)
		{
			if ((Mask & ~SocketMask) != 0)
			{
				PlaySound(TEXT("Puzzle.Activate"), FVector::ZeroVector);
				Data.bDiscovered = true;
			}
			SocketMask = Mask;
			bRefresh = true;
		}
		if (Sockets > 0 && Mask == (1 << Sockets) - 1)
		{
			Solve(true);
		}
	}

	if (bRefresh)
	{
		Refresh();
	}
}

void AWWPuzzle::Solve(bool bAnnounce)
{
	if (Data.bSolved)
	{
		return;
	}
	Data.bSolved = true;
	Data.bDiscovered = true;
	if (Light)
	{
		Light->SetIntensity(30.f);
	}
	Refresh();
	PlaySound(TEXT("Puzzle.Solve"), FVector::ZeroVector);
	if (bAnnounce && Manager)
	{
		Manager->NotifySolved(this);
	}
}

void AWWPuzzle::Capture(FWWPuzzleSave& Out) const
{
	Out = Data;
	Out.Location = GetActorLocation();
	Out.Yaw = GetActorRotation().Yaw;
	Out.Movables.Reset();
	if (GetKind() == EWWPuzzleKind::LightBeam)
	{
		Out.State.Reset();
		for (int32 I = 0; I < WWPuzzle::MaxLightSize * WWPuzzle::MaxLightSize; ++I)
		{
			if (Grid.Cells[I] != WWPuzzle::Empty)
			{
				Out.State.Add(Grid.Cells[I]);
			}
		}
	}
	for (const TWeakObjectPtr<AWWBuildPiece>& Block : Movables)
	{
		// Keep one entry per block so the order still matches the rings.
		Out.Movables.Add(Block.IsValid() ? Block->GetActorTransform() : GetActorTransform());
	}
}

void AWWPuzzle::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (const TWeakObjectPtr<AWWBuildPiece>& Block : Movables)
	{
		if (Block.IsValid() && !Block->IsActorBeingDestroyed())
		{
			Block->Destroy();
		}
	}
	Movables.Reset();
	Super::EndPlay(EndPlayReason);
}

void AWWPuzzle::Say(const FString& Text, float Duration) const
{
	if (AWWGameMode* GameMode = AWWGameMode::Get(this))
	{
		GameMode->ShowMessage(Text, Duration);
	}
}

void AWWPuzzle::PlaySound(const TCHAR* Event, const FVector& Local) const
{
	const AWWGameMode* GameMode = AWWGameMode::Get(this);
	if (AWWAudioDirector* Audio = GameMode ? GameMode->GetAudio() : nullptr)
	{
		Audio->PlayAt(Event, GetActorTransform().TransformPosition(Local));
	}
}
