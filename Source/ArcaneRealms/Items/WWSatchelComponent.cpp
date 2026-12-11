// Arcane Realms: The Worldweaver
#include "Items/WWSatchelComponent.h"

#include "ArcaneRealms.h"
#include "Audio/WWAudioDirector.h"
#include "Building/WWBuildPiece.h"
#include "Game/WWGameMode.h"
#include "Knowledge/WWKnowledgeComponent.h"
#include "Magic/WWSpellbookComponent.h"
#include "Save/WWSaveGame.h"
#include "Textiles/WWTextileWorld.h"
#include "World/WWEnvironment.h"
#include "World/WWTerrain.h"
#include "World/WWVegetationManager.h"

#include "GameFramework/PlayerController.h"

using namespace WWItems;

namespace
{
	FString Text(const char* S) { return FString(ANSI_TO_TCHAR(S ? S : "")); }

	int32 Wrap(int32 V, int32 N) { return N <= 0 ? 0 : ((V % N) + N) % N; }

	/** The source a plant species is gathered as, or -1 (grass and leaf litter give nothing). */
	int32 SourceForSpecies(int32 Species)
	{
		switch (static_cast<EWWSpecies>(Species))
		{
		case EWWSpecies::Pine: return Pine;
		case EWWSpecies::Oak: return Oak;
		case EWWSpecies::Bush: return Bush;
		case EWWSpecies::Wildflower: return Wildflower;
		case EWWSpecies::Boulder: return Boulder;
		case EWWSpecies::Fern: return Fern;
		case EWWSpecies::Deadwood: return Deadwood;
		default: return -1;
		}
	}

	/** Metres above the lake that count as high ground (the upper meadows, below the snow). */
	const float GHighGroundM = 60.f;
}

UWWSatchelComponent::UWWSatchelComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UWWSatchelComponent::Setup(UWWKnowledgeComponent* InKnowledge, UWWSpellbookComponent* InSpellbook, UWWWardrobeComponent* InWardrobe)
{
	Knowledge = InKnowledge;
	Spellbook = InSpellbook;
	Wardrobe = InWardrobe;
}

void UWWSatchelComponent::NewSatchel()
{
	Bag = FBag();
	// A wizard sets out with one book: enough to start picking and brewing.
	Bag.Add("Book.Hedgerow");
}

void UWWSatchelComponent::Capture(UWWSaveGame* Save) const
{
	if (!Save)
	{
		return;
	}
	Save->bHasSatchel = true;
	Save->Items.Reset(static_cast<int32>(Bag.Stacks.size()));
	for (const FStack& S : Bag.Stacks)
	{
		FWWItemStack& Out = Save->Items.AddDefaulted_GetRef();
		Out.Id = Text(S.Id.c_str());
		Out.Count = S.Count;
	}
}

void UWWSatchelComponent::Restore(const UWWSaveGame* Save)
{
	if (!Save)
	{
		return;
	}
	Close();
	if (!Save->bHasSatchel)
	{
		// Before the satchel existed: a new one, and what the old places gave is moved into it by name.
		NewSatchel();
		int32 Moved = 0;
		for (const FString& Name : Save->Grimoire.Keepsakes)
		{
			Moved += AddItemNamed(Name) ? 1 : 0;
		}
		UE_LOG(LogArcane, Log, TEXT("Satchel: older save, %d keepsake(s) moved from the grimoire into a new satchel."), Moved);
		return;
	}
	Bag = FBag();
	for (const FWWItemStack& S : Save->Items)
	{
		if (!Bag.Add(TCHAR_TO_ANSI(*S.Id), S.Count))
		{
			UE_LOG(LogArcane, Warning, TEXT("Satchel: '%s' x%d in the save is not a known item; left out."), *S.Id, S.Count);
		}
	}
}

bool UWWSatchelComponent::AddItem(const FString& Id, int32 N)
{
	return Bag.Add(TCHAR_TO_ANSI(*Id), N);
}

bool UWWSatchelComponent::RemoveItem(const FString& Id, int32 N)
{
	return N > 0 && Bag.Remove(TCHAR_TO_ANSI(*Id), N);
}

bool UWWSatchelComponent::AddItemNamed(const FString& Name)
{
	const int32 I = FindItemByName(TCHAR_TO_ANSI(*Name));
	return I >= 0 && Bag.Add(GItems[I].Id);
}

FString UWWSatchelComponent::ItemName(const FString& Id)
{
	const int32 I = FindItem(TCHAR_TO_ANSI(*Id));
	return I >= 0 ? Text(GItems[I].Name) : Id;
}

// ------------------------------------------------------------------ helpers

bool UWWSatchelComponent::Knows(const char* Topic) const
{
	return Knowledge && Topic && Knowledge->Knows(FName(ANSI_TO_TCHAR(Topic)));
}

std::function<bool(const char*)> UWWSatchelComponent::KnowsFn() const
{
	return [this](const char* Topic) { return Knows(Topic); };
}

void UWWSatchelComponent::Say(const FString& Message, float Seconds) const
{
	if (AWWGameMode* Mode = AWWGameMode::Get(this))
	{
		Mode->ShowMessage(Message, Seconds);
	}
}

void UWWSatchelComponent::PassTime(float Hours) const
{
	if (AWWGameMode* Mode = AWWGameMode::Get(this))
	{
		if (AWWEnvironment* Env = Mode->GetEnvironment())
		{
			Env->AdvanceTime(Hours);
		}
	}
}

double UWWSatchelComponent::WorldHours() const
{
	// The textile world keeps the running clock (days of the shop and the commissions); it is saved with the world.
	const AWWGameMode* Mode = AWWGameMode::Get(this);
	const AWWTextileWorld* Textiles = Mode ? Mode->GetTextiles() : nullptr;
	const AWWEnvironment* Env = Mode ? Mode->GetEnvironment() : nullptr;
	return Textiles ? Textiles->GetHours() : (Env ? Env->GetTimeOfDay() : 0.0);
}

void UWWSatchelComponent::Play(const TCHAR* Event, const FVector& At) const
{
	const AWWGameMode* Mode = AWWGameMode::Get(this);
	if (AWWAudioDirector* Audio = Mode ? Mode->GetAudio() : nullptr)
	{
		Audio->PlayAt(FName(Event), At);
	}
}

FVector UWWSatchelComponent::Here() const
{
	return GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector;
}

// ------------------------------------------------------------------ stations

int32 UWWSatchelComponent::StationFor(FName PieceId)
{
	static const FName WorkbenchId(TEXT("Workbench")), FireplaceId(TEXT("Fireplace")), CauldronId(TEXT("Cauldron"));
	if (PieceId == WorkbenchId) { return WWItems::Workbench; }
	if (PieceId == FireplaceId) { return WWItems::Hearth; }
	if (PieceId == CauldronId) { return WWItems::Cauldron; }
	return -1;
}

FString UWWSatchelComponent::StationPrompt(int32 InStation)
{
	switch (InStation)
	{
	case WWItems::Workbench: return TEXT("R  work at the bench");
	case WWItems::Hearth: return TEXT("R  cook and fire at the hearth");
	case WWItems::Cauldron: return TEXT("R  brew at the cauldron");
	default: return FString();
	}
}

// ------------------------------------------------------------------ gathering

bool UWWSatchelComponent::FindGathering(const FHitResult& Aim, FWWGatherTarget& Out) const
{
	Out = FWWGatherTarget();
	const AWWGameMode* Mode = AWWGameMode::Get(this);
	const AWWTerrain* Terrain = Mode ? Mode->GetTerrain() : nullptr;
	const AWWVegetationManager* Vegetation = Mode ? Mode->GetVegetation() : nullptr;
	if (!Terrain || !Aim.bBlockingHit)
	{
		return false;
	}
	const AActor* Hit = Aim.GetActor();
	const FVector P = Aim.ImpactPoint;
	float AboveM = 0.f, Slope = 0.f, Wet = 0.f, Sun = 0.f;
	Terrain->GetSite(P.X, P.Y, AboveM, Slope, Wet, Sun);
	Out.bHigh = AboveM > GHighGroundM;

	// Plants first: trees and stones are hit directly, flowers and ferns stand on the ground being looked at.
	if (Vegetation && (Hit == Vegetation || Hit == Terrain))
	{
		int32 Species = INDEX_NONE, Index = INDEX_NONE;
		if (Vegetation->FindGatherablePlant(FVector2D(P.X, P.Y), Species, Index))
		{
			const FWWPlant* Plant = Vegetation->GetPlant(Species, Index);
			const int32 Source = SourceForSpecies(Species);
			if (Plant && Source >= 0)
			{
				Out.Source = Source;
				Out.Species = Species;
				Out.Plant = Index;
				Out.Location = FVector(Plant->Position.X, Plant->Position.Y, Terrain->GetHeightAt(Plant->Position.X, Plant->Position.Y));
				Out.bTooYoung = Plant->Growth < 0.5f;
				const float Recover = GSources[Source].RecoverHours;
				Out.HoursLeft = FMath::Max(0.f, static_cast<float>(Plant->HarvestedAt + Recover - WorldHours()));
				return true;
			}
		}
	}
	if (Hit != Terrain)
	{
		return false;
	}
	// The water's edge gives clay; bare high ground gives red earth to someone who can tell it apart.
	const float Water = Terrain->GetWaterLevel();
	if (P.Z > Water - 30.f && AboveM < 2.5f && Slope < 0.5f)
	{
		Out.Source = Riverbank;
		Out.Location = P;
		return true;
	}
	const EWWSurface Surface = Terrain->GetSurfaceAt(P.X, P.Y);
	if ((Surface == EWWSurface::Rock || Surface == EWWSurface::Gravel) && AboveM > 30.f && Knows("Element.Earth"))
	{
		Out.Source = HighGround;
		Out.Location = P;
		return true;
	}
	return false;
}

FString UWWSatchelComponent::GatherPrompt(const FWWGatherTarget& Target) const
{
	if (Target.Source < 0)
	{
		return FString();
	}
	const FSourceDef& Def = GSources[Target.Source];
	if (Target.bTooYoung)
	{
		return FString::Printf(TEXT("A young %s: nothing to take yet"), *Text(Def.Name).ToLower());
	}
	if (Target.HoursLeft > 0.f)
	{
		const int32 Hours = FMath::CeilToInt(Target.HoursLeft);
		return Hours > 30 ? FString::Printf(TEXT("Picked over: it gives again in %d days"), FMath::CeilToInt(Target.HoursLeft / 24.f))
			: FString::Printf(TEXT("Picked over: it gives again in %d hour%s"), Hours, Hours == 1 ? TEXT("") : TEXT("s"));
	}
	return FString::Printf(TEXT("R  gather %s"), *Text(Def.Verb));
}

void UWWSatchelComponent::Gather(const FWWGatherTarget& Target)
{
	if (Target.Source < 0 || Target.bTooYoung || Target.HoursLeft > 0.f)
	{
		return;
	}
	const AWWGameMode* Mode = AWWGameMode::Get(this);
	const AWWEnvironment* Env = Mode ? Mode->GetEnvironment() : nullptr;
	FGatherContext Ctx;
	Ctx.bNight = Env && Env->GetDaylight() < 0.15f;
	Ctx.bHigh = Target.bHigh;
	Ctx.Knows = KnowsFn();
	// The same plant on the same day gives the same handful; another day, another.
	const double Now = WorldHours();
	const uint32 Seed = Hash(static_cast<uint32>(FMath::RoundToInt(Target.Location.X)) * 73856093u
		^ static_cast<uint32>(FMath::RoundToInt(Target.Location.Y)) * 19349663u
		^ static_cast<uint32>(FMath::FloorToDouble(Now / 24.0)) * 83492791u);
	const std::vector<FGathered> Got = WWItems::Gather(Target.Source, Ctx, Seed);

	TArray<FString> Parts;
	for (const FGathered& G : Got)
	{
		if (!G.Item.empty())
		{
			Bag.Add(G.Item.c_str(), G.Count);
			const int32 I = FindItem(G.Item.c_str());
			Parts.Add(FString::Printf(TEXT("%d %s"), G.Count, *Text(GItems[I].Name).ToLower()));
		}
		else if (G.Dye >= 0 && Wardrobe)
		{
			Wardrobe->AddDye(G.Dye, G.Count);
			const WWTextiles::FDyeDef& Dye = WWTextiles::GDyes[G.Dye];
			Parts.Add(FString::Printf(TEXT("%d measure%s of %s"), G.Count, G.Count == 1 ? TEXT("") : TEXT("s"), *Text(Dye.Name).ToLower()));
			// Seeing where a dye comes from teaches it, where looking is a way to learn it.
			const WWKnowledge::FTopic* Topic = UWWKnowledgeComponent::FindTopic(FName(ANSI_TO_TCHAR(Dye.Knowledge)));
			if (Knowledge && Topic && (Topic->Paths & WWKnowledge::Observation) && !Knows(Dye.Knowledge))
			{
				Knowledge->Learn(FName(ANSI_TO_TCHAR(Dye.Knowledge)), WWKnowledge::Observation);
			}
		}
	}
	if (Target.Plant != INDEX_NONE && Mode && Mode->GetVegetation())
	{
		Mode->GetVegetation()->SetHarvested(Target.Species, Target.Plant, static_cast<float>(Now));
	}
	const bool bStone = Target.Source == Boulder || Target.Source == HighGround;
	Play(bStone ? TEXT("Footstep.Gravel") : (Target.Source == Riverbank ? TEXT("Footstep.Mud") : TEXT("Foliage.Rustle")), Target.Location);
	PassTime(0.1f);
	if (Parts.Num() == 0)
	{
		Say(TEXT("You search a while and come away with nothing."), 3.f);
		return;
	}
	Say(TEXT("Gathered ") + FString::Join(Parts, TEXT(", ")) + TEXT("."), 3.5f);
	UE_LOG(LogArcane, Log, TEXT("Satchel: gathered at %s: %s"), *Text(GSources[Target.Source].Name), *FString::Join(Parts, TEXT(", ")));
}

// ------------------------------------------------------------------ the panel

void UWWSatchelComponent::Open(int32 InStation, AWWBuildPiece* At)
{
	bOpen = true;
	AtStation = InStation;
	Station = At;
	View = At ? 1 : 0;
	Row = 0;
}

void UWWSatchelComponent::Close()
{
	bOpen = false;
	Station.Reset();
	AtStation = WWItems::Hand;
}

void UWWSatchelComponent::KnownRecipes(TArray<int32>& Out) const
{
	for (int32 R = 0; R < GNumRecipes; ++R)
	{
		bool bKnown = true;
		for (const char* Need : GRecipes[R].Needs) { bKnown = bKnown && (!Need || Knows(Need)); }
		if (bKnown) { Out.Add(R); }
	}
}

FString UWWSatchelComponent::RecipeTitle(const FRecipe& R)
{
	const FString Made = R.Makes ? Text(GItems[FindItem(R.Makes)].Name) : TEXT("Ground ") + Text(WWTextiles::GDyes[R.Dye].Name).ToLower();
	return R.Count > 1 ? FString::Printf(TEXT("%s (%d)"), *Made, R.Count) : Made;
}

FString UWWSatchelComponent::PlaceName(int32 Station)
{
	return Station == WWItems::Hand ? FString(TEXT("By hand")) : Text(StationName(Station));
}

FString UWWSatchelComponent::InputsText(const FRecipe& R)
{
	TArray<FString> Parts;
	for (const FInput& In : R.Inputs)
	{
		if (!In.Item) { continue; }
		FString Name = Text(GItems[FindItem(In.Item)].Name).ToLower();
		if (In.Or) { Name += TEXT(" or ") + Text(GItems[FindItem(In.Or)].Name).ToLower(); }
		Parts.Add(FString::Printf(TEXT("%d %s"), In.Count, *Name));
	}
	if (R.Tool) { Parts.Add(TEXT("with a ") + Text(GItems[FindItem(R.Tool)].Name).ToLower()); }
	return FString::Join(Parts, TEXT(", "));
}

void UWWSatchelComponent::BuildRows(TArray<FWWPanelRow>& Out, FString& Title, FString& Help) const
{
	Out.Reset();
	auto Add = [&Out](int32 Id, const FString& Label, const FString& Value = FString(), int32 Arg = 0) -> FWWPanelRow&
	{
		FWWPanelRow& R = Out.AddDefaulted_GetRef();
		R.Id = Id;
		R.Label = Label;
		R.Value = Value;
		R.Arg = Arg;
		R.bSelectable = true;
		return R;
	};
	auto Heading = [&Out](const FString& Label)
	{
		FWWPanelRow& R = Out.AddDefaulted_GetRef();
		R.Id = RNote;
		R.Label = Label;
		R.bHeading = true;
		R.bSelectable = false;
	};
	auto Note = [&Out](const FString& Label, const FString& Value = FString())
	{
		FWWPanelRow& R = Out.AddDefaulted_GetRef();
		R.Id = RNote;
		R.Label = Label;
		R.Value = Value;
		R.bDim = true;
		R.bSelectable = false;
	};

	const FString Place = AtStation == WWItems::Hand ? FString(TEXT("by hand")) : (AtStation == WWItems::Hearth ? FString(TEXT("at the hearth")) : TEXT("at the ") + Text(StationName(AtStation)).ToLower());
	Title = View == 0 ? FString(TEXT("Satchel")) : TEXT("Satchel: make ") + Place;
	Add(RView, View == 0 ? FString(TEXT("[ Carried ]    Make")) : FString(TEXT("Carried    [ Make ]")), TEXT("Left / Right"));

	if (View == 0)
	{
		Help = TEXT("Up/Down choose    Enter read / drink / eat    Left/Right view    U or Backspace close");
		bool bAny = false;
		for (int32 Kind = 0; Kind < KindCount; ++Kind)
		{
			bool bHeading = false;
			for (const FStack& S : Bag.Stacks)
			{
				const int32 I = FindItem(S.Id.c_str());
				if (I < 0 || GItems[I].Kind != Kind) { continue; }
				if (!bHeading) { Heading(Text(KindName(Kind))); bHeading = true; }
				FString Value = FString::Printf(TEXT("x%d"), S.Count);
				if (Kind == Book) { Value += TEXT("    Enter: read"); }
				else if (GItems[I].Mana > 0.f) { Value += Kind == Drink ? TEXT("    Enter: drink") : TEXT("    Enter: eat"); }
				else if (Kind == Food) { Value += TEXT("    Enter: eat"); }
				Add(RItem, Text(GItems[I].Name), Value, I);
				bAny = true;
			}
		}
		if (!bAny)
		{
			Note(TEXT("Nothing yet. R gathers from trees, plants, stones and the water's edge."));
		}
		if (Wardrobe)
		{
			const WWTextiles::FInventory& Inv = Wardrobe->GetInventory();
			Heading(TEXT("Stores"));
			Note(TEXT("Money"), UWWWardrobeComponent::Money(Inv.Coins));
			for (int32 D = 0; D < WWTextiles::DyeCount; ++D)
			{
				if (Inv.Dyes[D] <= 0) { continue; }
				FWWPanelRow& R = Out.AddDefaulted_GetRef();
				R.Id = RNote;
				R.Label = Text(WWTextiles::GDyes[D].Name);
				R.Value = FString::Printf(TEXT("%d measure%s of dye"), Inv.Dyes[D], Inv.Dyes[D] == 1 ? TEXT("") : TEXT("s"));
				R.bSelectable = false;
				R.bSwatch = true;
				const WWTextiles::FColour& A = WWTextiles::GDyes[D].Absorb;
				R.Swatch = FLinearColor(FMath::Pow(10.f, -A.R), FMath::Pow(10.f, -A.G), FMath::Pow(10.f, -A.B));
				R.Swatch2 = R.Swatch;
			}
			for (int32 F = 0; F < WWTextiles::FibreCount; ++F)
			{
				if (Inv.Raw[F] > 0) { Note(Text(WWTextiles::GFibres[F].Name), FString::Printf(TEXT("%d hank%s of raw fibre"), Inv.Raw[F], Inv.Raw[F] == 1 ? TEXT("") : TEXT("s"))); }
			}
			Note(TEXT("Cloth and clothes are in the wardrobe (I)."));
		}
		return;
	}

	Help = TEXT("Up/Down choose    Enter make    Left/Right view    U, R or Backspace close");
	TArray<int32> Known;
	KnownRecipes(Known);
	const auto Knowing = KnowsFn();
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		// Things that can be made here first, then the rest the wizard knows of.
		bool bHeading = false;
		for (const int32 RI : Known)
		{
			const FRecipe& Rec = GRecipes[RI];
			const bool bHere = Rec.Station == WWItems::Hand || Rec.Station == AtStation;
			if (bHere != (Pass == 0)) { continue; }
			if (!bHeading) { Heading(Pass == 0 ? TEXT("Can be made ") + Place : FString(TEXT("Made elsewhere"))); bHeading = true; }
			const FString Made = Rec.Makes ? Text(GItems[FindItem(Rec.Makes)].Name) : TEXT("Ground ") + Text(WWTextiles::GDyes[Rec.Dye].Name).ToLower();
			const FString Label = Rec.Count > 1 ? FString::Printf(TEXT("%s (%d)"), *Made, Rec.Count) : Made;
			const FCraftCheck Check = CheckCraft(Rec, Bag, AtStation, Knowing);
			FString Value = InputsText(Rec);
			if (Pass == 1) { Value = Text(StationName(Rec.Station)) + TEXT(": ") + Value; }
			FWWPanelRow& R = Add(RRecipe, Label, Value, RI);
			R.bDim = Check.Issue != CraftOk;
		}
	}
	bool bTrialHeading = false;
	for (int32 T = 0; T < GNumTrials; ++T)
	{
		if (!CanOfferTrial(T)) { continue; }
		if (!bTrialHeading) { Heading(TEXT("Try something new")); bTrialHeading = true; }
		const FTrial& Trial = GTrials[T];
		FWWPanelRow& R = Add(RTrial, Text(Trial.Label), FString::Printf(TEXT("uses 1 %s"), *Text(GItems[FindItem(Trial.Uses)].Name).ToLower()), T);
		R.bDim = !Bag.Has(Trial.Uses);
	}
	if (Known.Num() == 0)
	{
		Note(TEXT("You know how to make nothing yet."));
	}
	const int32 Unknown = GNumRecipes - Known.Num();
	if (Unknown > 0)
	{
		Note(FString::Printf(TEXT("Understanding more would show you %s."), Unknown == 1 ? TEXT("another thing to make") : TEXT("other things to make")));
	}
}

bool UWWSatchelComponent::HandleInput(APlayerController* PC)
{
	if (!bOpen || !PC)
	{
		return false;
	}
	if (PC->WasInputKeyJustPressed(EKeys::BackSpace) || PC->WasInputKeyJustPressed(EKeys::U) || (Station.IsValid() && PC->WasInputKeyJustPressed(EKeys::R)))
	{
		Close();
		return true;
	}
	// A station's view closes when the wizard walks away from it.
	if (Station.IsValid() && FVector::Dist(Station->GetActorLocation(), Here()) > 800.f)
	{
		Close();
		return true;
	}
	if (!Station.IsValid() && AtStation != WWItems::Hand)
	{
		AtStation = WWItems::Hand;   // the piece was taken away
	}
	if (PC->WasInputKeyJustPressed(EKeys::Left) || PC->WasInputKeyJustPressed(EKeys::Right))
	{
		View = 1 - View;
		Row = 0;
	}
	TArray<FWWPanelRow> Rows;
	FString Title, Help;
	BuildRows(Rows, Title, Help);
	if (Rows.Num() == 0)
	{
		return true;
	}
	Row = FMath::Clamp(Row, 0, Rows.Num() - 1);
	auto Move = [&Rows, this](int32 Dir)
	{
		for (int32 Step = 0; Step < Rows.Num(); ++Step)
		{
			Row = Wrap(Row + Dir, Rows.Num());
			if (Rows[Row].bSelectable) { break; }
		}
	};
	if (!Rows[Row].bSelectable) { Move(1); }
	if (PC->WasInputKeyJustPressed(EKeys::Up)) { Move(-1); }
	if (PC->WasInputKeyJustPressed(EKeys::Down)) { Move(1); }
	if (PC->WasInputKeyJustPressed(EKeys::Enter) && Rows.IsValidIndex(Row))
	{
		const FWWPanelRow R = Rows[Row];
		switch (R.Id)
		{
		case RView: View = 1 - View; Row = 0; break;
		case RItem: Use(R.Arg); break;
		case RRecipe: Make(R.Arg); break;
		case RTrial: Try(R.Arg); break;
		default: break;
		}
	}
	return true;
}

// ------------------------------------------------------------------ using things

void UWWSatchelComponent::Use(int32 ItemIndex)
{
	if (ItemIndex < 0 || ItemIndex >= GNumItems || !Bag.Has(GItems[ItemIndex].Id))
	{
		return;
	}
	const FItemDef& Item = GItems[ItemIndex];
	if (Item.Kind == Book)
	{
		Read(ItemIndex);
		return;
	}
	if (Item.Kind == Food || Item.Kind == Drink)
	{
		Bag.Remove(Item.Id);
		if (Item.Mana > 0.f && Spellbook)
		{
			const float Before = Spellbook->GetMana();
			Spellbook->SetMana(Before + Spellbook->GetMaxMana() * Item.Mana);
			Say(FString::Printf(TEXT("%s. Your strength for magic comes back (%d of %d)."), *Text(Item.Name), FMath::RoundToInt(Spellbook->GetMana()), FMath::RoundToInt(Spellbook->GetMaxMana())), 3.5f);
		}
		else
		{
			Say(FString::Printf(TEXT("You eat the %s. %s"), *Text(Item.Name).ToLower(), Item.Kind == Food ? TEXT("Sour, but it fills a gap.") : TEXT("")), 3.f);
		}
		PassTime(0.1f);
		return;
	}
	Say(Text(Item.Name) + TEXT(": ") + Text(Item.Text), 5.f);
}

void UWWSatchelComponent::Read(int32 ItemIndex)
{
	const FItemDef& Item = GItems[ItemIndex];
	if (!Knowledge)
	{
		return;
	}
	int32 Met = 0, Learned = 0;
	for (const char* Topic : Item.Teaches)
	{
		if (!Topic || Knows(Topic)) { continue; }
		++Met;
		if (Knowledge->Learn(FName(ANSI_TO_TCHAR(Topic)), WWKnowledge::Book)) { ++Learned; }
	}
	if (Met == 0)
	{
		Say(FString::Printf(TEXT("You leaf through %s. There is nothing in it you do not already understand."), *Text(Item.Name)), 4.f);
		return;
	}
	// An hour for every idea the book puts in front of the wizard, understood or not.
	PassTime(static_cast<float>(Met));
	UE_LOG(LogArcane, Log, TEXT("Satchel: read %s: %d idea(s) met, %d understood."), *Text(Item.Name), Met, Learned);
	if (Learned == 0)
	{
		Say(FString::Printf(TEXT("You read %s for %d hour%s, but it rests on things you do not understand yet. The questions are in your grimoire."), *Text(Item.Name), Met, Met == 1 ? TEXT("") : TEXT("s")), 6.f);
	}
}

bool UWWSatchelComponent::CanOfferTrial(int32 TrialIndex) const
{
	if (TrialIndex < 0 || TrialIndex >= GNumTrials || !Knowledge || Knowledge->GetMode() == EWWKnowledgeMode::Creative)
	{
		return false;
	}
	const FTrial& Trial = GTrials[TrialIndex];
	const WWKnowledge::FReaction* Reaction = WWKnowledge::FindReaction(WWKnowledge::GReactions, WWKnowledge::GNumReactions, Trial.A, Trial.B);
	return Trial.Station == AtStation && Knows(Trial.A) && Knows(Trial.B) && Reaction && Reaction->Result && !Knows(Reaction->Result);
}

void UWWSatchelComponent::Try(int32 TrialIndex)
{
	if (!CanOfferTrial(TrialIndex))
	{
		return;
	}
	const FTrial& Trial = GTrials[TrialIndex];
	if (!Bag.Remove(Trial.Uses))
	{
		Say(FString::Printf(TEXT("You need %s to try that."), *Text(GItems[FindItem(Trial.Uses)].Name).ToLower()), 3.f);
		return;
	}
	PassTime(0.5f);
	Play(TEXT("Spell.Conjure.Place"), Station.IsValid() ? Station->GetActorLocation() : Here());
	Knowledge->Experiment(FName(ANSI_TO_TCHAR(Trial.A)), FName(ANSI_TO_TCHAR(Trial.B)));
	UE_LOG(LogArcane, Log, TEXT("Satchel: tried '%s' at %s."), *Text(Trial.Label), *Text(StationName(AtStation)));
}

void UWWSatchelComponent::Make(int32 RecipeIndex)
{
	if (RecipeIndex < 0 || RecipeIndex >= GNumRecipes)
	{
		return;
	}
	const FRecipe& Rec = GRecipes[RecipeIndex];
	const auto Knowing = KnowsFn();
	const FCraftCheck Check = CheckCraft(Rec, Bag, AtStation, Knowing);
	switch (Check.Issue)
	{
	case NotUnderstood: Say(TEXT("You do not understand how to make that yet."), 3.f); return;
	case WrongPlace: Say(FString::Printf(TEXT("That is made at the %s."), *Text(Check.What.c_str()).ToLower()), 3.f); return;
	case MissingTool: Say(FString::Printf(TEXT("You need a %s for that."), *Text(GItems[FindItem(Check.What.c_str())].Name).ToLower()), 3.f); return;
	case MissingItem: Say(TEXT("You do not have enough: ") + InputsText(Rec) + TEXT("."), 3.5f); return;
	default: break;
	}
	int32 Dye = -1, DyeCount = 0;
	if (!Craft(Rec, Bag, AtStation, Knowing, &Dye, &DyeCount))
	{
		return;
	}
	if (Dye >= 0 && Wardrobe)
	{
		Wardrobe->AddDye(Dye, DyeCount);
	}
	PassTime(Rec.Hours);
	// What was understood is now also practised.
	for (const char* Need : Rec.Needs)
	{
		if (Need && Knowledge) { Knowledge->Practise(FName(ANSI_TO_TCHAR(Need))); }
	}
	const FString Made = Rec.Makes ? Text(GItems[FindItem(Rec.Makes)].Name).ToLower() : Text(WWTextiles::GDyes[Rec.Dye].Name).ToLower() + TEXT(" dye");
	const FVector At = Station.IsValid() ? Station->GetActorLocation() : Here();
	Play(AtStation == WWItems::Workbench ? TEXT("Build.Settle.Wood") : (AtStation == WWItems::Hand ? TEXT("Foliage.Rustle") : TEXT("Spell.Conjure.Place")), At);
	const int32 Minutes = FMath::RoundToInt(Rec.Hours * 60.f);
	Say(FString::Printf(TEXT("Made %s%s (%s)."), *Made, Rec.Count > 1 ? *FString::Printf(TEXT(", %d of them"), Rec.Count) : TEXT(""),
		Minutes < 60 ? *FString::Printf(TEXT("%d minutes"), Minutes) : *FString::Printf(TEXT("%.1f hours"), Rec.Hours)), 3.5f);
	UE_LOG(LogArcane, Log, TEXT("Satchel: made %s x%d at %s."), *Made, Rec.Count, *Text(StationName(AtStation)));
}
