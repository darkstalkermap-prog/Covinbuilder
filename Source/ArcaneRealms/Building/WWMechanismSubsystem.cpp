// Arcane Realms: The Worldweaver
#include "Building/WWMechanismSubsystem.h"

#include "ArcaneRealms.h"
#include "Audio/WWAudioDirector.h"
#include "Building/WWBuildPiece.h"
#include "Components/CapsuleComponent.h"
#include "Core/WWMechanisms.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Game/WWGameMode.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Items/WWSatchelComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Save/WWSaveGame.h"

using namespace WWMechanisms;

namespace
{
	std::vector<int32_t> ToStd(const TArray<int32>& In)
	{
		return std::vector<int32_t>(In.GetData(), In.GetData() + In.Num());
	}

	void FromStd(TArray<int32>& Out, const std::vector<int32_t>& In)
	{
		Out.Reset(static_cast<int32>(In.size()));
		for (const int32_t V : In) { Out.Add(V); }
	}

	const TCHAR* OpensName(int32 Kind)
	{
		switch (Kind)
		{
		case Door: return TEXT("door");
		case Wall: return TEXT("wall");
		case Stair: return TEXT("stair");
		case Trapdoor: return TEXT("trapdoor");
		case Chest: return TEXT("chest");
		case Circle: return TEXT("circle");
		case Vent: return TEXT("vent");
		case Snare: return TEXT("snare");
		default: return TEXT("piece");
		}
	}

	FString Compass(const FVector& From, const FVector& To)
	{
		const FVector D = To - From;
		const float Metres = FVector(D.X, D.Y, 0.f).Size() / 100.f;
		if (Metres < 1.5f) { return TEXT("here"); }
		// +X is north in this world (the compass on the HUD agrees), +Y east.
		static const TCHAR* Names[8] = { TEXT("north"), TEXT("north-east"), TEXT("east"), TEXT("south-east"),
			TEXT("south"), TEXT("south-west"), TEXT("west"), TEXT("north-west") };
		const float Deg = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)) + 360.f + 22.5f, 360.f);
		return FString::Printf(TEXT("%.0f m %s"), Metres, Names[FMath::Clamp(static_cast<int32>(Deg / 45.f), 0, 7)]);
	}
}

UWWMechanismSubsystem* UWWMechanismSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UWWMechanismSubsystem>() : nullptr;
}

TStatId UWWMechanismSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UWWMechanismSubsystem, STATGROUP_Tickables);
}

void UWWMechanismSubsystem::Register(AWWBuildPiece* Piece)
{
	if (!Piece)
	{
		return;
	}
	FWWMechanismData& M = Piece->Mechanism();
	if (M.Uid <= 0 || (ById.Contains(M.Uid) && ById[M.Uid].Get() != Piece))
	{
		M.Uid = NextUid++;
	}
	NextUid = FMath::Max(NextUid, M.Uid + 1);
	ById.Add(M.Uid, Piece);
}

void UWWMechanismSubsystem::Unregister(AWWBuildPiece* Piece)
{
	if (Piece && ById.Contains(Piece->Mechanism().Uid) && ById[Piece->Mechanism().Uid].Get() == Piece)
	{
		ById.Remove(Piece->Mechanism().Uid);
	}
}

AWWBuildPiece* UWWMechanismSubsystem::Find(int32 Uid) const
{
	const TWeakObjectPtr<AWWBuildPiece>* Found = Uid > 0 ? ById.Find(Uid) : nullptr;
	AWWBuildPiece* Piece = Found ? Found->Get() : nullptr;
	return Piece && !Piece->IsActorBeingDestroyed() ? Piece : nullptr;
}

TArray<AWWBuildPiece*> UWWMechanismSubsystem::AllPieces() const
{
	TArray<AWWBuildPiece*> Out;
	Out.Reserve(ById.Num());
	for (const TPair<int32, TWeakObjectPtr<AWWBuildPiece>>& Pair : ById)
	{
		AWWBuildPiece* Piece = Pair.Value.Get();
		if (Piece && !Piece->IsActorBeingDestroyed())
		{
			Out.Add(Piece);
		}
	}
	return Out;
}

// ------------------------------------------------------------------ every frame

void UWWMechanismSubsystem::Tick(float DeltaTime)
{
	Clock += DeltaTime;
	if (ById.Num() == 0)
	{
		return;
	}
	FeelPlates();
	StepOpenings(Clock, false);
	SendThroughCircles();
	FeelTraps();
}

void UWWMechanismSubsystem::FeelPlates()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	for (AWWBuildPiece* Pad : AllPieces())
	{
		if (Pad->GetTrigger() != Plate)
		{
			continue;
		}
		// A box over the plate's top: the wizard standing on it, or anything heavy set down on it.
		const FTransform& T = Pad->GetActorTransform();
		const FVector Scale = T.GetScale3D();
		const FVector Center = T.TransformPosition(FVector(0.f, 0.f, 36.f));
		const FCollisionShape Box = FCollisionShape::MakeBox(FVector(34.f * Scale.X, 34.f * Scale.Y, 25.f * Scale.Z));
		FCollisionQueryParams Query(SCENE_QUERY_STAT(WWPlate), false, Pad);
		TArray<FOverlapResult> Hits;
		World->OverlapMultiByObjectType(Hits, Center, T.GetRotation(), Objects, Box, Query);
		bool bPressed = false;
		for (const FOverlapResult& Hit : Hits)
		{
			const AActor* Other = Hit.GetActor();
			if (Cast<ACharacter>(Other))
			{
				bPressed = true;
			}
			else if (const AWWBuildPiece* Weight = Cast<AWWBuildPiece>(Other))
			{
				bPressed |= !Weight->IsGhost() && Weight->GetTrigger() != Plate;
			}
			if (bPressed)
			{
				break;
			}
		}
		FWWMechanismData& M = Pad->Mechanism();
		if ((M.Value == 1) != bPressed)
		{
			M.Value = bPressed ? 1 : 0;
			Pad->SetOpen(bPressed);
			Play(TEXT("Build.Settle.Stone"), Pad->GetActorLocation(), 0.6f, bPressed ? 1.15f : 0.9f);
		}
	}
}

void UWWMechanismSubsystem::StepOpenings(double Now, bool bSettle)
{
	for (AWWBuildPiece* Piece : AllPieces())
	{
		const int32 Trigger = Piece->GetTrigger();
		FWWMechanismData& M = Piece->Mechanism();
		if (Trigger >= 0)
		{
			// The trigger's own glow: lit while it is set off.
			Piece->SetLit(IsTriggerActive(Piece) ? 1.f : 0.f);
			continue;
		}
		const int32 Opens = Piece->GetOpens();
		if (Opens < 0)
		{
			continue;
		}
		// Threads to triggers that were dismissed are dropped.
		std::vector<int32_t> Ties = ToStd(M.Ties);
		if (Prune(Ties, [this](int32_t Id) { const AWWBuildPiece* T = Find(Id); return T && T->GetTrigger() >= 0; }) > 0)
		{
			FromStd(M.Ties, Ties);
		}
		if (M.Partner > 0 && !Find(M.Partner))
		{
			M.Partner = 0;
		}
		if (Wakes(Opens))
		{
			// Circles, vents and snares do not open: their rule only wakes them (and tied, it has to be stepped).
			if (M.Ties.Num() > 0)
			{
				std::vector<bool> Active;
				for (const int32 Id : M.Ties) { Active.push_back(IsTriggerActive(Find(Id))); }
				if (bSettle) { M.State.Was = Active; }
				else { Step(M.Rule, M.State, Active, Now); }
			}
			Piece->SetLit(IsAwake(Piece) ? 1.f : 0.f);
			continue;
		}
		if (M.Ties.Num() == 0)
		{
			continue;   // opened and shut by hand
		}
		std::vector<bool> Active;
		Active.reserve(static_cast<size_t>(M.Ties.Num()));
		for (const int32 Id : M.Ties)
		{
			Active.push_back(IsTriggerActive(Find(Id)));
		}
		if (bSettle)
		{
			// Loaded: the saved state stands, and triggers already set off are not counted again.
			M.State.Was = Active;
			continue;
		}
		const bool bOpen = Step(M.Rule, M.State, Active, Now);
		if (bOpen != Piece->IsOpen())
		{
			Piece->SetOpen(bOpen);
			const bool bStone = Opens == Wall || Opens == Stair;
			Play(bStone ? TEXT("Puzzle.Mechanism") : TEXT("Build.Settle.Wood"), Piece->GetActorLocation(), bStone ? 1.f : 0.7f, bOpen ? 1.1f : 0.85f);
			if (Opens == Chest && bOpen)
			{
				Play(TEXT("Puzzle.Solve"), Piece->GetActorLocation(), 0.8f);
			}
		}
	}
}

void UWWMechanismSubsystem::SendThroughCircles()
{
	ACharacter* Wizard = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Wizard)
	{
		return;
	}
	const FVector Feet = Wizard->GetActorLocation() - FVector(0.f, 0.f, Wizard->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	AWWBuildPiece* Standing = nullptr;
	for (AWWBuildPiece* Circle : AllPieces())
	{
		if (Circle->GetOpens() != WWMechanisms::Circle)
		{
			continue;
		}
		const FVector C = Circle->GetActorLocation();
		const float Radius = 92.f * Circle->GetActorScale3D().X;
		if (FVector::DistSquaredXY(Feet, C) < Radius * Radius && Feet.Z > C.Z - 40.f && Feet.Z < C.Z + 120.f)
		{
			Standing = Circle;
			break;
		}
	}
	if (!Standing)
	{
		InsideCircle = 0;
		return;
	}
	if (InsideCircle == Standing->Mechanism().Uid)
	{
		return;   // still standing where they arrived or stepped in
	}
	InsideCircle = Standing->Mechanism().Uid;
	AWWBuildPiece* To = PartnerOf(Standing);
	if (!To || !IsAwake(Standing))
	{
		return;
	}
	const FVector Arrive = To->GetActorLocation() + FVector(0.f, 0.f, Wizard->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 12.f);
	Play(TEXT("Spell.Blink.Depart"), Wizard->GetActorLocation());
	Wizard->SetActorLocation(Arrive, false, nullptr, ETeleportType::TeleportPhysics);
	Wizard->GetCharacterMovement()->StopMovementImmediately();
	Play(TEXT("Spell.Blink.Arrive"), Arrive);
	InsideCircle = To->Mechanism().Uid;
	UE_LOG(LogArcane, Log, TEXT("Teleport circle %d sent the wizard to circle %d."), Standing->Mechanism().Uid, To->Mechanism().Uid);
}

void UWWMechanismSubsystem::FeelTraps()
{
	ACharacter* Wizard = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	UCharacterMovementComponent* Move = Wizard ? Wizard->GetCharacterMovement() : nullptr;
	if (!Move)
	{
		return;
	}
	// A hold runs out: the wizard moves again (flying again if they were).
	if (HeldUntil > 0.0 && Clock >= HeldUntil)
	{
		HeldUntil = -1.0;
		Move->SetMovementMode(bHeldFlying ? MOVE_Flying : MOVE_Falling);
		Play(TEXT("Puzzle.Activate"), Wizard->GetActorLocation(), 0.6f, 1.3f);
		Say(TEXT("The snare lets you go."), 2.f);
	}
	if (HeldUntil > 0.0)
	{
		Wizard->SetActorLocation(HeldAt, false, nullptr, ETeleportType::TeleportPhysics);
		return;
	}

	const FVector Feet = Wizard->GetActorLocation() - FVector(0.f, 0.f, Wizard->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	// Snares side by side act as one: whoever is caught is let go only when off every one of them.
	bool bOnAnySnare = false;
	bool bThrown = false;
	for (AWWBuildPiece* Trap : AllPieces())
	{
		const int32 Kind = Trap->GetOpens();
		if (Kind != Vent && Kind != WWMechanisms::Snare)
		{
			continue;
		}
		const FTransform& T = Trap->GetActorTransform();
		const FVector Local = T.InverseTransformPosition(Feet);
		const bool bOn = FMath::Abs(Local.X) < 72.f && FMath::Abs(Local.Y) < 72.f && Local.Z > -30.f && Local.Z < (Kind == Vent ? 160.f : 60.f);
		if (!bOn)
		{
			continue;
		}
		const int32 Uid = Trap->Mechanism().Uid;
		if (Kind == WWMechanisms::Snare)
		{
			const bool bFresh = !bWasOnSnare && !bOnAnySnare;
			bOnAnySnare = true;
			if (bFresh && IsAwake(Trap))
			{
				// Caught: held where they stand for the rune's seconds.
				const int32 Seconds = HoldSeconds(Trap->Mechanism().Number);
				bHeldFlying = Move->IsFlying();
				Move->StopMovementImmediately();
				Move->DisableMovement();
				HeldAt = Wizard->GetActorLocation();
				HeldUntil = Clock + Seconds;
				++Snares;
				Play(TEXT("Puzzle.Fail"), Trap->GetActorLocation(), 0.8f, 0.7f);
				Say(FString::Printf(TEXT("A snare rune holds you fast for %d seconds."), Seconds), static_cast<float>(Seconds));
				UE_LOG(LogArcane, Log, TEXT("Snare rune %d holds the wizard for %d s."), Uid, Seconds);
			}
			continue;
		}
		const double* Ready = VentReady.Find(Uid);
		if (bThrown || !IsAwake(Trap) || (Ready && Clock < *Ready))
		{
			continue;
		}
		// Thrown up and away toward the vent's front (its local -Y, the way the arrow on its grate points).
		const WWMechanisms::FGust G = WWMechanisms::Gust(Trap->Mechanism().Number, FMath::Max(100.f, -Wizard->GetCharacterMovement()->GetGravityZ()));
		const FVector Front = -T.GetUnitAxis(EAxis::Y);
		Wizard->LaunchCharacter(FVector(Front.X, Front.Y, 0.f).GetSafeNormal() * G.Along + FVector(0.f, 0.f, G.Up), true, true);
		VentReady.Add(Uid, Clock + 1.0);
		bThrown = true;
		++Gusts;
		Play(TEXT("Spell.Levitate.Release"), Trap->GetActorLocation(), 1.f, 1.5f);
		Play(TEXT("Spell.Blink.Depart"), Trap->GetActorLocation(), 0.5f, 0.7f);
		UE_LOG(LogArcane, Log, TEXT("Gust vent %d throws the wizard."), Uid);
	}
	bWasOnSnare = bOnAnySnare;
}

// ------------------------------------------------------------------ queries

bool UWWMechanismSubsystem::IsTriggerActive(const AWWBuildPiece* Trigger) const
{
	if (!Trigger)
	{
		return false;
	}
	const FWWMechanismData& M = Trigger->Mechanism();
	switch (Trigger->GetTrigger())
	{
	case Lever: case Plate: case Lectern: case Bowl: return M.Value == 1;
	case Dial: return M.Value == M.Number;
	default: return false;
	}
}

bool UWWMechanismSubsystem::IsBound(const AWWBuildPiece* Opening)
{
	return Opening && Opening->GetOpens() >= 0 && Opening->Mechanism().Ties.Num() > 0;
}

AWWBuildPiece* UWWMechanismSubsystem::PartnerOf(const AWWBuildPiece* Circle) const
{
	AWWBuildPiece* To = Circle ? Find(Circle->Mechanism().Partner) : nullptr;
	return To && To->GetOpens() == WWMechanisms::Circle ? To : nullptr;
}

bool UWWMechanismSubsystem::IsAwake(const AWWBuildPiece* Piece) const
{
	if (!Piece || !Wakes(Piece->GetOpens()) || (Piece->GetOpens() == Circle && !PartnerOf(Piece)))
	{
		return false;
	}
	// Tied to triggers, it wakes by its rule; otherwise (a circle once paired) it is always awake.
	return Piece->Mechanism().Ties.Num() == 0 || Piece->Mechanism().State.bActive != Piece->Mechanism().Rule.bReversed;
}

void UWWMechanismSubsystem::TriggersOf(const AWWBuildPiece* Opening, TArray<AWWBuildPiece*>& Out) const
{
	Out.Reset();
	if (!Opening)
	{
		return;
	}
	for (const int32 Id : Opening->Mechanism().Ties)
	{
		if (AWWBuildPiece* T = Find(Id))
		{
			Out.Add(T);
		}
	}
}

void UWWMechanismSubsystem::OpeningsOf(const AWWBuildPiece* Trigger, TArray<AWWBuildPiece*>& Out) const
{
	Out.Reset();
	if (!Trigger)
	{
		return;
	}
	for (AWWBuildPiece* Piece : AllPieces())
	{
		if (Piece->GetOpens() >= 0 && Piece->Mechanism().Ties.Contains(Trigger->Mechanism().Uid))
		{
			Out.Add(Piece);
		}
	}
}

void UWWMechanismSubsystem::ThreadsNear(const FVector& At, float Radius, TArray<TPair<AWWBuildPiece*, AWWBuildPiece*>>& Out) const
{
	Out.Reset();
	const float R2 = Radius * Radius;
	for (AWWBuildPiece* Piece : AllPieces())
	{
		if (Piece->GetOpens() < 0)
		{
			continue;
		}
		const bool bNear = FVector::DistSquared(Piece->GetActorLocation(), At) < R2;
		for (const int32 Id : Piece->Mechanism().Ties)
		{
			AWWBuildPiece* T = Find(Id);
			if (T && (bNear || FVector::DistSquared(T->GetActorLocation(), At) < R2))
			{
				Out.Emplace(T, Piece);
			}
		}
		// Each pair of circles once.
		AWWBuildPiece* To = PartnerOf(Piece);
		if (To && Piece->Mechanism().Uid < To->Mechanism().Uid && (bNear || FVector::DistSquared(To->GetActorLocation(), At) < R2))
		{
			Out.Emplace(Piece, To);
		}
	}
}

FString UWWMechanismSubsystem::StatePhrase(const AWWBuildPiece* Piece) const
{
	if (!Piece)
	{
		return FString();
	}
	const FWWMechanismData& M = Piece->Mechanism();
	switch (Piece->GetTrigger())
	{
	case Lever: return M.Value == 1 ? TEXT("pulled") : TEXT("not pulled");
	case Plate: return M.Value == 1 ? TEXT("pressed") : TEXT("not pressed");
	case Lectern: return M.Value == 1 ? TEXT("holds its word") : TEXT("waiting for its word");
	case Bowl: return M.Value == 1 ? TEXT("holds its offering") : TEXT("empty");
	case Dial: return FString::Printf(TEXT("shows %d%s"), M.Value, M.Value == M.Number ? TEXT(", the right number") : TEXT(""));
	default: break;
	}
	switch (Piece->GetOpens())
	{
	case Circle: return IsAwake(Piece) ? TEXT("awake") : (PartnerOf(Piece) ? TEXT("asleep") : TEXT("leads nowhere yet"));
	case Vent: case Snare: return IsAwake(Piece) ? TEXT("awake") : TEXT("asleep");
	case Chest:
		return FString::Printf(TEXT("%s, %s"), Piece->IsOpen() ? TEXT("open") : (IsBound(Piece) ? TEXT("locked") : TEXT("shut")),
			Piece->Mechanism().Items.Num() > 0 ? TEXT("not empty") : TEXT("empty"));
	default: return Piece->IsOpen() ? TEXT("open") : TEXT("shut");
	}
}

FString UWWMechanismSubsystem::Describe(const AWWBuildPiece* Piece, const FVector& From) const
{
	return Piece ? FString::Printf(TEXT("%s (%s)"), *Piece->GetDisplayName(), *Compass(From, Piece->GetActorLocation())) : FString();
}

// ------------------------------------------------------------------ the wizard's hand

FString UWWMechanismSubsystem::Prompt(const AWWBuildPiece* Piece, const UWWSatchelComponent* Satchel) const
{
	if (!Piece)
	{
		return FString();
	}
	const FWWMechanismData& M = Piece->Mechanism();
	switch (Piece->GetTrigger())
	{
	case Lever: return M.Value == 1 ? TEXT("R  push the lever back") : TEXT("R  pull the lever");
	case Plate: return TEXT("A pressure plate: step on it, or set something heavy on it");
	case Lectern: return TEXT("R  speak a word to the lectern");
	case Dial: return FString::Printf(TEXT("R  turn the dial (it shows %d)"), M.Value);
	case Bowl:
		if (M.Value == 1) { return FString::Printf(TEXT("R  take the %s back"), *UWWSatchelComponent::ItemName(M.Word).ToLower()); }
		if (M.Word.IsEmpty()) { return TEXT("An offering bowl. It wants nothing yet"); }
		return FString::Printf(TEXT("R  set %s in the bowl%s"), *UWWSatchelComponent::ItemName(M.Word).ToLower(),
			Satchel && Satchel->Count(M.Word) > 0 ? TEXT("") : TEXT(" (you have none)"));
	default: break;
	}
	switch (Piece->GetOpens())
	{
	case Circle: return IsAwake(Piece) ? TEXT("A teleport circle, awake: step into it") : TEXT("A teleport circle, asleep");
	case Vent: return IsAwake(Piece) ? TEXT("A gust vent, awake: it throws whoever steps on it") : TEXT("A gust vent, asleep: safe to cross");
	case Snare:
		return IsAwake(Piece) ? FString::Printf(TEXT("A snare rune, awake: it holds whoever steps on it for %d seconds"), HoldSeconds(M.Number))
			: FString(TEXT("A snare rune, asleep: safe to cross"));
	case Chest:
		if (Piece->IsOpen()) { return M.Items.Num() > 0 ? TEXT("R  take what is in the chest") : (IsBound(Piece) ? TEXT("An empty chest") : TEXT("R  close the chest")); }
		return IsBound(Piece) ? TEXT("The chest is locked by an enchantment") : TEXT("R  open the chest");
	case Door: case Wall: case Stair: case Trapdoor:
		if (IsBound(Piece)) { return FString::Printf(TEXT("The %s is bound by an enchantment"), *Piece->GetDisplayName().ToLower()); }
		return FString::Printf(TEXT("R  %s the %s"), Piece->IsOpen() ? TEXT("close") : TEXT("open"), *Piece->GetDisplayName().ToLower());
	default: return FString();
	}
}

bool UWWMechanismSubsystem::Use(AWWBuildPiece* Piece, UWWSatchelComponent* Satchel)
{
	if (!Piece)
	{
		return false;
	}
	FWWMechanismData& M = Piece->Mechanism();
	const FVector At = Piece->GetActorLocation();
	switch (Piece->GetTrigger())
	{
	case Lever:
		M.Value = M.Value == 1 ? 0 : 1;
		Piece->SetOpen(M.Value == 1);
		Play(TEXT("Puzzle.Activate"), At, 0.8f, M.Value == 1 ? 1.f : 0.85f);
		return false;
	case Dial:
		M.Value = NextFace(M.Value);
		Piece->SetFace(M.Value);
		Play(TEXT("Build.Settle.Stone"), At, 0.7f, 1.3f);
		return false;
	case Lectern:
		return true;
	case Bowl:
		if (M.Value == 1)
		{
			M.Value = 0;
			if (Satchel) { Satchel->AddItem(M.Word); }
			Say(FString::Printf(TEXT("You take back the %s."), *UWWSatchelComponent::ItemName(M.Word).ToLower()));
		}
		else if (M.Word.IsEmpty())
		{
			Say(TEXT("The bowl wants nothing yet. (The Enchant spell, R on the bowl, says what it wants.)"));
		}
		else if (Satchel && Satchel->RemoveItem(M.Word))
		{
			M.Value = 1;
			Play(TEXT("Puzzle.Activate"), At);
			Say(FString::Printf(TEXT("You set the %s in the bowl."), *UWWSatchelComponent::ItemName(M.Word).ToLower()));
		}
		else
		{
			Play(TEXT("Puzzle.Fail"), At, 0.6f);
			Say(FString::Printf(TEXT("The bowl wants: %s. You have none."), *UWWSatchelComponent::ItemName(M.Word).ToLower()));
		}
		return false;
	default:
		break;
	}

	const int32 Opens = Piece->GetOpens();
	if (Opens == Chest)
	{
		if (!Piece->IsOpen() && IsBound(Piece))
		{
			Play(TEXT("Puzzle.Fail"), At, 0.6f);
			Say(TEXT("The chest is locked by an enchantment."));
			return false;
		}
		if (!Piece->IsOpen())
		{
			Piece->SetOpen(true);
			Play(TEXT("Build.Settle.Wood"), At, 0.7f, 1.1f);
		}
		if (M.Items.Num() > 0)
		{
			TArray<FString> Found;
			for (const TPair<FString, int32>& Item : M.Items)
			{
				if (Satchel) { Satchel->AddItem(Item.Key, Item.Value); }
				Found.Add(Item.Value > 1 ? FString::Printf(TEXT("%d %s"), Item.Value, *UWWSatchelComponent::ItemName(Item.Key).ToLower())
					: UWWSatchelComponent::ItemName(Item.Key).ToLower());
			}
			M.Items.Reset();
			Play(TEXT("Puzzle.Solve"), At, 0.8f);
			Say(FString::Printf(TEXT("In the chest: %s. Into your satchel it goes."), *FString::Join(Found, TEXT(", "))), 5.f);
		}
		else if (Piece->IsOpen() && !IsBound(Piece))
		{
			Piece->SetOpen(false);
			Play(TEXT("Build.Settle.Wood"), At, 0.7f, 0.85f);
		}
		return false;
	}
	if (Opens == Door || Opens == Wall || Opens == Stair || Opens == Trapdoor)
	{
		if (IsBound(Piece))
		{
			Play(TEXT("Puzzle.Fail"), At, 0.5f);
			Say(FString::Printf(TEXT("The %s is bound by an enchantment. Something else must open it."), *Piece->GetDisplayName().ToLower()));
			return false;
		}
		const bool bOpen = !Piece->IsOpen();
		Piece->SetOpen(bOpen);
		const bool bStone = Opens == Wall || Opens == Stair;
		Play(bStone ? TEXT("Puzzle.Mechanism") : TEXT("Build.Settle.Wood"), At, bStone ? 1.f : 0.7f, bOpen ? 1.1f : 0.85f);
	}
	return false;
}

bool UWWMechanismSubsystem::Say(AWWBuildPiece* Lectern, const FString& Word)
{
	if (!Lectern || Lectern->GetTrigger() != WWMechanisms::Lectern)
	{
		return false;
	}
	FWWMechanismData& M = Lectern->Mechanism();
	const bool bRight = SameWord(TCHAR_TO_UTF8(*Word), TCHAR_TO_UTF8(*M.Word));
	M.Value = bRight ? 1 : 0;
	Play(bRight ? TEXT("Puzzle.Solve") : TEXT("Puzzle.Fail"), Lectern->GetActorLocation(), 0.8f);
	if (M.Word.TrimStartAndEnd().IsEmpty())
	{
		Say(TEXT("The lectern has no word yet. (The Enchant spell, R on the lectern, gives it one.)"));
	}
	else
	{
		Say(bRight ? TEXT("The lectern's pages glow. It knows that word.") : TEXT("Nothing stirs. The pages stay dark."));
	}
	return bRight;
}

// ------------------------------------------------------------------ threads

AWWBuildPiece* UWWMechanismSubsystem::Aimed(const FHitResult& Hit) const
{
	AWWBuildPiece* Piece = Cast<AWWBuildPiece>(Hit.GetActor());
	if (Piece && !Piece->IsGhost() && Piece->HasMechanism())
	{
		return Piece;
	}
	if (!Hit.bBlockingHit)
	{
		return nullptr;
	}
	// Flat pieces are aimed at by what lies inside them: a circle's ground, the hole of an open trapdoor (and the pit under
	// it), the ground under a vent's grate or a snare's rune.
	for (const TPair<int32, TWeakObjectPtr<AWWBuildPiece>>& Pair : ById)
	{
		AWWBuildPiece* Flat = Pair.Value.Get();
		const int32 Opens = Flat ? Flat->GetOpens() : -1;
		if (Opens != WWMechanisms::Circle && Opens != WWMechanisms::Trapdoor && Opens != WWMechanisms::Vent && Opens != WWMechanisms::Snare)
		{
			continue;
		}
		const FVector Local = Flat->GetActorTransform().InverseTransformPosition(Hit.ImpactPoint);
		const bool bTrap = Opens == WWMechanisms::Vent || Opens == WWMechanisms::Snare;
		const bool bInside = Opens == WWMechanisms::Circle
			? FVector2D(Local).SizeSquared() < 108.f * 108.f && Local.Z > -60.f && Local.Z < 80.f
			: FMath::Abs(Local.X) < 66.f && FMath::Abs(Local.Y) < 66.f && Local.Z > (bTrap ? -30.f : -500.f) && Local.Z < 60.f;
		if (bInside)
		{
			return Flat;
		}
	}
	return nullptr;
}

bool UWWMechanismSubsystem::CanStartThread(const AWWBuildPiece* Piece)
{
	return Piece && !Piece->IsGhost() && (Piece->GetTrigger() >= 0 || Piece->GetOpens() == WWMechanisms::Circle);
}

FString UWWMechanismSubsystem::Tie(AWWBuildPiece* From, AWWBuildPiece* To, bool& bTied)
{
	bTied = false;
	if (!From || !To || From == To)
	{
		return TEXT("A thread needs two ends.");
	}
	if (From->GetOpens() == WWMechanisms::Circle)
	{
		if (To->GetOpens() != WWMechanisms::Circle)
		{
			return TEXT("A circle pairs only with another circle.");
		}
		// Each circle may lead to one other; pairing a new one frees the old partners.
		for (AWWBuildPiece* Piece : { From, To })
		{
			if (AWWBuildPiece* Old = PartnerOf(Piece))
			{
				Old->Mechanism().Partner = 0;
			}
		}
		From->Mechanism().Partner = To->Mechanism().Uid;
		To->Mechanism().Partner = From->Mechanism().Uid;
		bTied = true;
		return TEXT("The two circles are paired: step into one and you step out of the other.");
	}
	if (From->GetTrigger() < 0)
	{
		return TEXT("Start a thread at a trigger: a lever, pressure plate, lectern, bowl or dial.");
	}
	if (To->GetOpens() < 0)
	{
		return To->GetTrigger() >= 0
			? FString(TEXT("A trigger opens nothing by itself: tie it to a door, wall, stair, trapdoor, chest, circle, vent or snare."))
			: FString::Printf(TEXT("The %s cannot be opened by an enchantment."), *To->GetDisplayName().ToLower());
	}
	std::vector<int32_t> Ties = ToStd(To->Mechanism().Ties);
	if (std::find(Ties.begin(), Ties.end(), From->Mechanism().Uid) != Ties.end())
	{
		return FString::Printf(TEXT("The %s is already tied to it."), *From->GetDisplayName().ToLower());
	}
	if (!WWMechanisms::Tie(Ties, From->Mechanism().Uid))
	{
		return FString::Printf(TEXT("A %s can listen to at most %d triggers."), OpensName(To->GetOpens()), MaxThreads);
	}
	FromStd(To->Mechanism().Ties, Ties);
	bTied = true;
	return FString::Printf(TEXT("Tied: the %s now %s the %s."), *From->GetDisplayName().ToLower(),
		Wakes(To->GetOpens()) ? TEXT("wakes") : TEXT("opens"), *To->GetDisplayName().ToLower());
}

int32 UWWMechanismSubsystem::CutThreads(AWWBuildPiece* Piece)
{
	if (!Piece)
	{
		return 0;
	}
	int32 Cut = 0;
	FWWMechanismData& M = Piece->Mechanism();
	if (Piece->GetOpens() >= 0)
	{
		Cut += M.Ties.Num();
		M.Ties.Reset();
		M.State = FState();
		if (AWWBuildPiece* To = PartnerOf(Piece))
		{
			To->Mechanism().Partner = 0;
			M.Partner = 0;
			++Cut;
		}
	}
	if (Piece->GetTrigger() >= 0)
	{
		for (AWWBuildPiece* Other : AllPieces())
		{
			Cut += Other->Mechanism().Ties.Remove(M.Uid);
		}
	}
	return Cut;
}

FString UWWMechanismSubsystem::CutThread(AWWBuildPiece* From, AWWBuildPiece* To, bool& bCut)
{
	bCut = false;
	if (!From || !To || From == To)
	{
		return TEXT("A thread needs two ends.");
	}
	if (From->GetOpens() == WWMechanisms::Circle && To->GetOpens() == WWMechanisms::Circle)
	{
		if (From->Mechanism().Partner != To->Mechanism().Uid)
		{
			return TEXT("These two circles are not paired.");
		}
		From->Mechanism().Partner = 0;
		To->Mechanism().Partner = 0;
		bCut = true;
		return TEXT("The circles are parted: neither sends anyone anywhere now.");
	}
	// Either order: the thread runs from the trigger to what it opens.
	if (From->GetTrigger() < 0 && To->GetTrigger() >= 0)
	{
		Swap(From, To);
	}
	if (From->GetTrigger() < 0 || To->GetOpens() < 0 || To->Mechanism().Ties.Remove(From->Mechanism().Uid) == 0)
	{
		return TEXT("There is no thread between these two.");
	}
	To->Mechanism().State = FState();
	bCut = true;
	return FString::Printf(TEXT("Cut: the %s no longer %s the %s."), *From->GetDisplayName().ToLower(),
		Wakes(To->GetOpens()) ? TEXT("wakes") : TEXT("opens"), *To->GetDisplayName().ToLower());
}

void UWWMechanismSubsystem::PiecesNear(const FVector& At, float Radius, TArray<AWWBuildPiece*>& Out) const
{
	Out.Reset();
	for (AWWBuildPiece* Piece : AllPieces())
	{
		if (!Piece->IsGhost() && FVector::DistSquared2D(Piece->GetActorLocation(), At) <= Radius * Radius)
		{
			Out.Add(Piece);
		}
	}
}

// ------------------------------------------------------------------ saving

void UWWMechanismSubsystem::Capture(const AWWBuildPiece* Piece, FWWSavedPiece& Out)
{
	if (!Piece || !Piece->HasMechanism())
	{
		return;
	}
	const FWWMechanismData& M = Piece->Mechanism();
	Out.Uid = M.Uid;
	Out.Ties = M.Ties;
	Out.Partner = M.Partner;
	Out.When = static_cast<uint8>(M.Rule.When);
	Out.bStays = M.Rule.bStays;
	Out.Seconds = M.Rule.Seconds;
	Out.bReversed = M.Rule.bReversed;
	Out.Word = M.Word;
	Out.Number = M.Number;
	Out.Value = M.Value;
	Out.bOpen = Piece->IsOpen();
	Out.bActive = M.State.bActive;
	Out.bLatched = M.State.bLatched;
	Out.Progress = M.State.Progress;
	Out.Items.Reset();
	for (const TPair<FString, int32>& Item : M.Items)
	{
		FWWItemStack& Stack = Out.Items.AddDefaulted_GetRef();
		Stack.Id = Item.Key;
		Stack.Count = Item.Value;
	}
}

void UWWMechanismSubsystem::Restore(AWWBuildPiece* Piece, const FWWSavedPiece& In)
{
	if (!Piece || !Piece->HasMechanism())
	{
		return;
	}
	FWWMechanismData& M = Piece->Mechanism();
	if (In.Uid > 0 && In.Uid != M.Uid)
	{
		// The saved id wins; a piece that happens to hold it already (spawned earlier this load) gets a fresh one.
		Unregister(Piece);
		if (AWWBuildPiece* Holder = Find(In.Uid))
		{
			Unregister(Holder);
			Holder->Mechanism().Uid = 0;
			M.Uid = In.Uid;
			Register(Piece);
			Register(Holder);
			UE_LOG(LogArcane, Warning, TEXT("Mechanism id %d was taken while loading; the other piece now has %d."), In.Uid, Holder->Mechanism().Uid);
		}
		else
		{
			M.Uid = In.Uid;
			Register(Piece);
		}
	}
	M.Ties = In.Ties;
	M.Partner = In.Partner;
	M.Rule.When = static_cast<EWhen>(FMath::Clamp<int32>(In.When, 0, WhenCount - 1));
	M.Rule.bStays = In.bStays;
	M.Rule.Seconds = ClampSeconds(In.Seconds);
	M.Rule.bReversed = In.bReversed;
	M.Word = In.Word.Left(MaxWordChars);
	M.Number = FMath::Clamp(In.Number, 0, DialFaces - 1);
	M.Value = Piece->GetTrigger() == WWMechanisms::Dial ? FMath::Clamp(In.Value, 0, DialFaces - 1) : FMath::Clamp(In.Value, 0, 1);
	M.State = FState();
	M.State.bActive = In.bActive;
	M.State.bLatched = In.bLatched;
	M.State.Progress = FMath::Max(In.Progress, 0);
	M.Items.Reset();
	for (const FWWItemStack& Stack : In.Items)
	{
		if (Stack.Count > 0)
		{
			M.Items.Emplace(Stack.Id, Stack.Count);
		}
	}
	// Triggers show their own state (a pulled lever, a pressed plate); openings their saved one.
	const bool bShown = Piece->GetTrigger() == Lever || Piece->GetTrigger() == Plate ? M.Value == 1 : In.bOpen;
	Piece->SetOpen(bShown, true);
	Piece->SetFace(M.Value);
}

void UWWMechanismSubsystem::SettleAll()
{
	StepOpenings(Clock, true);
	InsideCircle = 0;
}

// ------------------------------------------------------------------ helpers

void UWWMechanismSubsystem::Say(const FString& Text, float Seconds) const
{
	if (AWWGameMode* GameMode = AWWGameMode::Get(this))
	{
		GameMode->ShowMessage(Text, Seconds);
	}
}

void UWWMechanismSubsystem::Play(const TCHAR* Event, const FVector& At, float Volume, float Pitch) const
{
	if (AWWAudioDirector* Audio = AWWAudioDirector::Get(this))
	{
		Audio->PlayAt(FName(Event), At, Volume, Pitch);
	}
}
