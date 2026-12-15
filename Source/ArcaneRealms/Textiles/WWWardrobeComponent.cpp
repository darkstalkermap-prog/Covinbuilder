// Arcane Realms: The Worldweaver
#include "Textiles/WWWardrobeComponent.h"

#include "Items/WWSatchelComponent.h"

#include "Building/WWBuildPiece.h"
#include "Game/WWGameMode.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Knowledge/WWKnowledgeComponent.h"
#include "Magic/WWSpellbookComponent.h"
#include "Player/WWWizardCharacter.h"
#include "Save/WWSaveGame.h"
#include "Textiles/WWDresser.h"
#include "Textiles/WWTextileWorld.h"
#include "World/WWEnvironment.h"
#include <cctype>

using namespace WWTextiles;

namespace
{
	FString ToF(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
	std::string ToS(const FString& S) { return std::string(TCHAR_TO_UTF8(*S)); }
	FLinearColor Lin(const FColour& C) { return FLinearColor(C.R, C.G, C.B); }

	int32 Wrap(int32 V, int32 N) { return N <= 0 ? 0 : ((V % N) + N) % N; }
	/** Cycles -1 (none), 0 .. N-1. */
	int32 WrapOptional(int32 V, int32 N) { return Wrap(V + 1, N + 1) - 1; }

	const TCHAR* GSkinWords[] = { TEXT("fair"), TEXT("fair, rosy"), TEXT("fair, lined"), TEXT("fair, weathered"), TEXT("deep brown"), TEXT("deep, warm"), TEXT("deep, lined") };
	const TCHAR* GWeightWords[] = { TEXT("fine"), TEXT("medium"), TEXT("bulky") };
	const TCHAR* GDensityWords[] = { TEXT("loose"), TEXT("standard"), TEXT("dense") };
	const TCHAR* GTrimWords[] = { TEXT("none"), TEXT("cloth band"), TEXT("braid"), TEXT("metal band") };
	const TCHAR* GTabWords[] = { TEXT("Browse"), TEXT("Sell"), TEXT("Supplies"), TEXT("Lessons"), TEXT("Commission") };

	/** The clothier's book shelf (Lessons tab): satchel item id and price in bits. */
	const TPair<const TCHAR*, int32> GShopBooks[] = {
		{ TEXT("Book.Dyer"), 900 }, { TEXT("Book.Woodwright"), 600 }, { TEXT("Book.Hedgerow"), 400 },
	};

	FString Bar(float V, bool bSigned)
	{
		const int32 Cells = 10;
		FString S;
		if (bSigned)
		{
			const int32 Pos = FMath::RoundToInt((V + 1.f) * 0.5f * Cells);
			for (int32 I = 0; I <= Cells; ++I) { S += I == Pos ? TEXT("|") : (I == Cells / 2 ? TEXT(":") : TEXT("-")); }
		}
		else
		{
			const int32 Fill = FMath::RoundToInt(FMath::Clamp(V, 0.f, 1.f) * Cells);
			for (int32 I = 0; I < Cells; ++I) { S += I < Fill ? TEXT("#") : TEXT("-"); }
		}
		return S;
	}

	/** Studying this garment teaches the pattern: one cut from it, or a named wizard's own piece that stands for it (his robes
	 *  for the travelling robe: the same knowledge). */
	bool TeachesPattern(const WWTextiles::FGarment& G, int32 Pattern)
	{
		using namespace WWTextiles;
		if (G.Pattern == Pattern)
		{
			return true;
		}
		return G.Pattern >= 0 && G.Pattern < PatternCount && Pattern >= 0 && Pattern < PatternCount
			&& FCStringAnsi::Strcmp(GPatterns[G.Pattern].Knowledge, GPatterns[Pattern].Knowledge) == 0;
	}
}

UWWWardrobeComponent::UWWWardrobeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	for (int32& W : Worn) { W = -1; }
	ResetDesign(Tunic);
	EditMotif = BuiltinMotif(MotifStars);
}

const TArray<UWWWardrobeComponent::FPaletteColour>& UWWWardrobeComponent::Palette()
{
	static const TArray<FPaletteColour> List = {
		{ TEXT("gold"), FColour{ 0.80f, 0.58f, 0.20f } },
		{ TEXT("silver"), FColour{ 0.72f, 0.74f, 0.78f } },
		{ TEXT("ivory"), FColour{ 0.75f, 0.70f, 0.58f } },
		{ TEXT("black"), FColour{ 0.012f, 0.012f, 0.015f } },
		{ TEXT("madder red"), FColour{ 0.50f, 0.05f, 0.04f } },
		{ TEXT("woad blue"), FColour{ 0.05f, 0.10f, 0.35f } },
		{ TEXT("moss green"), FColour{ 0.10f, 0.22f, 0.06f } },
		{ TEXT("violet"), FColour{ 0.18f, 0.05f, 0.35f } },
		{ TEXT("saffron"), FColour{ 0.85f, 0.50f, 0.05f } },
		{ TEXT("rose"), FColour{ 0.70f, 0.25f, 0.30f } },
		{ TEXT("teal"), FColour{ 0.04f, 0.30f, 0.28f } },
		{ TEXT("copper"), FColour{ 0.55f, 0.22f, 0.08f } },
		{ TEXT("white"), FColour{ 0.85f, 0.84f, 0.80f } },
	};
	return List;
}

FString UWWWardrobeComponent::Money(int64 Bits)
{
	// 100 bits make a copper, 12 copper a silver, 20 silver a gold.
	if (Bits < 100)
	{
		return FString::Printf(TEXT("%lld bits"), static_cast<long long>(Bits));
	}
	const int64 Copper = Bits / 100;
	const int64 Gold = Copper / 240, Silver = (Copper / 12) % 20, Cu = Copper % 12;
	TArray<FString> Parts;
	if (Gold) { Parts.Add(FString::Printf(TEXT("%lld gold"), static_cast<long long>(Gold))); }
	if (Silver) { Parts.Add(FString::Printf(TEXT("%lld silver"), static_cast<long long>(Silver))); }
	if (Cu || Parts.Num() == 0) { Parts.Add(FString::Printf(TEXT("%lld copper"), static_cast<long long>(Cu))); }
	return FString::Join(Parts, TEXT(" "));
}

FString UWWWardrobeComponent::ColourWord(const FColour& Colour)
{
	const float L = Luma(Colour);
	const float H = Hue(Colour);
	const float Mx = FMath::Max3(Colour.R, Colour.G, Colour.B), Mn = FMath::Min3(Colour.R, Colour.G, Colour.B);
	const float Sat = Mx > 0.001f ? (Mx - Mn) / Mx : 0.f;
	const TCHAR* Tone = L < 0.02f ? TEXT("deep ") : L < 0.08f ? TEXT("dark ") : L > 0.45f ? TEXT("pale ") : TEXT("");
	if (H < 0.f || Sat < 0.18f)
	{
		return L < 0.03f ? TEXT("black") : L < 0.12f ? TEXT("charcoal") : L < 0.35f ? TEXT("grey") : L < 0.6f ? TEXT("undyed") : TEXT("white");
	}
	const TCHAR* Name = H < 15.f ? TEXT("red") : H < 40.f ? (L < 0.15f ? TEXT("brown") : TEXT("orange")) : H < 65.f ? (L < 0.2f ? TEXT("olive") : TEXT("yellow"))
		: H < 160.f ? TEXT("green") : H < 200.f ? TEXT("teal") : H < 255.f ? TEXT("blue") : H < 290.f ? TEXT("violet") : H < 340.f ? TEXT("purple") : TEXT("red");
	return FString(Tone) + Name;
}

FString UWWWardrobeComponent::Describe(const FFabric& F)
{
	const FString Fibre = ANSI_TO_TCHAR(GFibres[F.Warp.Fibre].Name);
	return FString::Printf(TEXT("%s %s %s, %.1f m"), *ColourWord(FabricProps(F).Colour), *Fibre.ToLower(), *FString(ANSI_TO_TCHAR(GWeaves[F.Weave].Name)).ToLower(), F.Metres);
}

void UWWWardrobeComponent::Setup(UWWDresserComponent* InDresser, UWWKnowledgeComponent* InKnowledge)
{
	Dresser = InDresser;
	Knowledge = InKnowledge;
}

FName UWWWardrobeComponent::WizardName(EWWWho Who)
{
	return Who == EWWWho::Ashroad ? FName(TEXT("Ashroad")) : NAME_None;
}

EWWWho UWWWardrobeComponent::GetWho() const
{
	if (Wizard == WizardName(EWWWho::Ashroad)) { return EWWWho::Ashroad; }
	return IsWomanLook(Look) ? EWWWho::Woman : EWWWho::Man;
}

FWWLook UWWWardrobeComponent::StartingLook(EWWWho Who)
{
	FWWLook L;
	if (UWWDresserComponent::NamedLook(WizardName(Who), L))
	{
		return L;
	}
	if (Who == EWWWho::Woman)
	{
		L.Skin = 0;               // young_caucasian_female
		L.Eyes = 5;               // blue
		L.Hair = 0;               // long, down her back (a braid hid under the hat)
		L.HairColour = 4;         // copper: auburn read as black in the shade of the brim
		L.Beard = -1;
		L.Values[0] = 1.f;        // body form: curved
		L.Values[1] = 0.05f;      // age
		L.Values[5] = 0.55f;      // chest: fuller
		L.Values[7] = -0.2f;      // head shape: rounder
		L.Values[12] = -0.2f;     // chin: softer
		L.Values[13] = -0.3f;     // jaw: narrower
		L.Values[14] = 0.5f;      // cheekbones: high
		L.Values[16] = 0.2f;      // eyes: larger
		L.Values[18] = 0.35f;     // lips: fuller
	}
	else
	{
		L.Skin = 1;               // young_caucasian_male
		L.Eyes = 3;               // green
		L.Hair = 1;               // short
		L.HairColour = 2;         // chestnut
		L.Beard = 1;              // full
		L.BeardColour = 2;
		L.Values[1] = 0.25f;      // a little older than the model
		L.Values[2] = 0.1f;       // weight
		L.Values[3] = 0.45f;      // muscle: broad shoulders and arms
		L.Values[7] = 0.3f;       // head shape: squarer
		L.Values[12] = 0.3f;      // chin: strong
		L.Values[13] = 0.35f;     // jaw: wide
		L.Values[14] = 0.3f;      // cheekbones
		L.Values[17] = -0.15f;    // brows: lower
	}
	return L;
}

void UWWWardrobeComponent::NewWardrobe(EWWWho Who)
{
	const bool bWoman = Who == EWWWho::Woman;
	Wizard = WizardName(Who);
	Inv = FInventory();
	Inv.Coins = 6000;
	Inv.Raw[Wool] = 4;
	Inv.Dyes[Walnut] = 3;
	Inv.Dyes[OnionSkin] = 3;
	Inv.Mordants[Alum] = 3;
	Inv.Hides = 1;
	Designs.clear();
	Motifs.clear();
	Recipes.Reset();
	for (int32& W : Worn) { W = -1; }

	const FColour Midnight{ 0.012f, 0.016f, 0.06f };
	const FFabric Leather = [] { FFabric F = PlainCloth(Wool, PlainWeave, FColour{ 0.07f, 0.04f, 0.022f }, 1.f); F.Density = EDensity::Dense; return F; }();
	if (!Wizard.IsNone())
	{
		// Ashroad's own clothes, generated from his sheet and painted with it (docs/TEXTILES.md); their cloth only names a colour
		// for the wardrobe's swatch. Under the robes the game's dark wool trousers gathered into his boots (a long stride shows
		// legs, not bare skin). A spare linen tunic and belt, not worn.
		const FColour Charcoal{ 0.050f, 0.048f, 0.045f };
		const FFabric HisLeather = [] { FFabric F = PlainCloth(Wool, PlainWeave, FColour{ 0.10f, 0.060f, 0.036f }, 1.f); F.Density = EDensity::Dense; return F; }();
		Inv.Garments.push_back(ReadyMade(AshroadRobes, PlainCloth(Wool, Twill, Charcoal, 6.f), "Ashroad's mantle and robes", "Ashroad"));
		Inv.Garments.push_back(ReadyMade(AshroadHat, PlainCloth(Wool, PlainWeave, Charcoal, 2.f), "Ashroad's crooked hat", "Ashroad"));
		Inv.Garments.push_back(ReadyMade(AshroadBoots, HisLeather, "Ashroad's boots", "Ashroad"));
		FGarment Under = ReadyMade(Trousers, PlainCloth(Wool, PlainWeave, FColour{ 0.075f, 0.070f, 0.062f }, 3.f), "Dark wool trousers", "Ashroad");
		Under.Params[0] = 0.45f;   // width
		Under.Params[1] = 1.f;     // gathered into the boots
		Under.Wear = 0.7f;
		Inv.Garments.push_back(Under);
		for (int32 I = 0; I < static_cast<int32>(Inv.Garments.size()); ++I)
		{
			Worn[GPatterns[Inv.Garments[I].Pattern].Slot] = I;
		}
		Inv.Garments.push_back(ReadyMade(Tunic, PlainCloth(Flax, PlainWeave, FColour{ 0.62f, 0.56f, 0.44f }, 4.f), "Linen tunic", "Ashroad"));
		Inv.Garments.push_back(ReadyMade(Belt, Leather, "Belt", "A cobbler"));
		Look = StartingLook(Who);
		if (Dresser)
		{
			Dresser->WearNamed(Wizard);
			Dresser->ApplyLook(Look);
		}
		RefreshBody();
		return;
	}
	Inv.Garments.push_back(ReadyMade(Tunic, PlainCloth(Flax, PlainWeave, FColour{ 0.62f, 0.56f, 0.44f }, 4.f), "Linen tunic", "Your mother"));
	Inv.Garments.push_back(ReadyMade(Trousers, PlainCloth(Wool, Twill, FColour{ 0.06f, 0.04f, 0.025f }, 3.f), "Brown trousers", "Your mother"));
	Inv.Garments.push_back(ReadyMade(Boots, Leather, "Old boots", "A cobbler"));
	Inv.Garments.push_back(ReadyMade(Belt, Leather, "Belt", "A cobbler"));
	FGarment Robe = ReadyMade(TravelRobe, PlainCloth(Wool, Twill, Midnight, 5.f), "Midnight travelling robe", "Your teacher");
	Robe.Trim = 1;
	Robe.TrimColour = FColour{ 0.35f, 0.28f, 0.12f };
	Robe.Wear = 0.3f;
	Inv.Garments.push_back(Robe);
	// A wizard's crumpled pointed hat, or a witch's wide brim.
	FGarment Hat = bWoman ? ReadyMade(WideBrimHat, PlainCloth(Wool, PlainWeave, Midnight, 2.f), "Old wide-brimmed hat", "Your teacher")
		: ReadyMade(PointedHat, PlainCloth(Wool, PlainWeave, Midnight, 2.f), "Old pointed hat", "Your teacher");
	Hat.Params[2] = bWoman ? 0.35f : 0.65f;
	Hat.Params[3] = bWoman ? 0.3f : 0.6f;
	Hat.Wear = 0.4f;
	Inv.Garments.push_back(Hat);
	for (int32 I = 0; I < static_cast<int32>(Inv.Garments.size()); ++I)
	{
		Worn[GPatterns[Inv.Garments[I].Pattern].Slot] = I;
	}

	Look = StartingLook(Who);
	if (Dresser)
	{
		Dresser->WearNamed(NAME_None);
		Dresser->ApplyLook(Look);
	}
	RefreshBody();
}

void UWWWardrobeComponent::Capture(UWWSaveGame* Save) const
{
	Save->Inventory = ToF(InventoryToText(Inv));
	Save->Look = Look.ToText();
	Save->Wizard = Wizard.IsNone() ? FString() : Wizard.ToString();
	Save->Worn.Reset();
	for (int32 W : Worn) { Save->Worn.Add(W); }
	Save->Designs.Reset();
	for (const FGarment& D : Designs) { Save->Designs.Add(ToF(GarmentToText(D))); }
	Save->Motifs.Reset();
	for (const FMotif& M : Motifs) { Save->Motifs.Add(ToF(MotifToText(M))); }
	Save->Recipes = Recipes;
}

bool UWWWardrobeComponent::Restore(const UWWSaveGame* Save)
{
	FInventory Loaded;
	if (!Save->bHasTextiles || !InventoryFromText(ToS(Save->Inventory), Loaded))
	{
		return false;
	}
	Inv = Loaded;
	FWWLook L;
	if (L.FromText(Save->Look)) { Look = L; }
	for (int32 S = 0; S < SlotCount; ++S)
	{
		const int32 W = Save->Worn.IsValidIndex(S) ? Save->Worn[S] : -1;
		Worn[S] = (W >= 0 && W < static_cast<int32>(Inv.Garments.size()) && GPatterns[Inv.Garments[W].Pattern].Slot == S) ? W : -1;
	}
	Designs.clear();
	for (const FString& T : Save->Designs) { FGarment G; if (GarmentFromText(ToS(T), G)) { Designs.push_back(G); } }
	Motifs.clear();
	for (const FString& T : Save->Motifs) { FMotif M; if (MotifFromText(ToS(T), M)) { Motifs.push_back(M); } }
	Recipes = Save->Recipes;
	// A named wizard comes back as himself (saves made before named wizards have none).
	Wizard = UWWDresserComponent::IsNamedWizard(FName(*Save->Wizard)) ? FName(*Save->Wizard) : NAME_None;
	if (Dresser)
	{
		Dresser->WearNamed(Wizard);
		Dresser->ApplyLook(Look);
	}
	RefreshBody();
	return true;
}

bool UWWWardrobeComponent::IsWorn(int32 GarmentIndex) const
{
	for (int32 W : Worn) { if (W == GarmentIndex && W >= 0) { return true; } }
	return false;
}

bool UWWWardrobeComponent::GetMotif(int32 Index, FMotif& Out) const
{
	if (Index >= 0 && Index < BuiltinMotifCount) { Out = BuiltinMotif(Index); return true; }
	if (Index >= 100 && Index - 100 < static_cast<int32>(Motifs.size())) { Out = Motifs[Index - 100]; return true; }
	return false;
}

FString UWWWardrobeComponent::MotifName(int32 Index) const
{
	if (Index < 0) { return TEXT("none"); }
	if (Index < BuiltinMotifCount) { return FString(ANSI_TO_TCHAR(BuiltinMotifName(Index))).ToLower(); }
	FMotif M;
	return GetMotif(Index, M) ? ToF(M.Name) : TEXT("?");
}

// ------------------------------------------------------------------ dressing

bool UWWWardrobeComponent::PreviewGarment(FGarment& Out) const
{
	if (Panel == EWWPanel::Sew)
	{
		Out = DesignPreview();
		return true;
	}
	if (Panel == EWWPanel::Shop && ShopTab == 0)
	{
		TArray<FWWPanelRow> Rows;
		FString T, H;
		BuildRows(Rows, T, H);
		if (Rows.IsValidIndex(Row) && Rows[Row].Id == RShopBuy)
		{
			if (const AWWTextileWorld* World = TextileWorld())
			{
				const FShop& Shop = World->GetTown();
				if (Rows[Row].Arg >= 0 && Rows[Row].Arg < static_cast<int32>(Shop.Lines.size()))
				{
					Out = Shop.Lines[Rows[Row].Arg].Item;
					return true;
				}
			}
		}
	}
	return false;
}

void UWWWardrobeComponent::RefreshBody()
{
	if (!Dresser || !Dresser->HasHuman())
	{
		return;
	}
	FGarment Preview;
	const bool bPreview = PreviewGarment(Preview);
	const int32 PreviewSlot = bPreview ? GPatterns[Preview.Pattern].Slot : -1;
	for (int32 S = 0; S < SlotCount; ++S)
	{
		if (S == PreviewSlot)
		{
			Dresser->Wear(S, &Preview, &Motifs);
		}
		else
		{
			const int32 W = Worn[S];
			Dresser->Wear(S, W >= 0 && W < static_cast<int32>(Inv.Garments.size()) ? &Inv.Garments[W] : nullptr, &Motifs);
		}
	}
}

void UWWWardrobeComponent::PreviewChanged()
{
	RefreshBody();
}

void UWWWardrobeComponent::Wear(int32 GarmentIndex, bool bOn)
{
	if (GarmentIndex < 0 || GarmentIndex >= static_cast<int32>(Inv.Garments.size()))
	{
		return;
	}
	const int32 Slot = GPatterns[Inv.Garments[GarmentIndex].Pattern].Slot;
	Worn[Slot] = bOn ? GarmentIndex : (Worn[Slot] == GarmentIndex ? -1 : Worn[Slot]);
	RefreshBody();
}

void UWWWardrobeComponent::RemoveGarment(int32 GarmentIndex)
{
	if (GarmentIndex < 0 || GarmentIndex >= static_cast<int32>(Inv.Garments.size()))
	{
		return;
	}
	Inv.Garments.erase(Inv.Garments.begin() + GarmentIndex);
	for (int32& W : Worn)
	{
		W = W == GarmentIndex ? -1 : (W > GarmentIndex ? W - 1 : W);
	}
	RefreshBody();
}

// ------------------------------------------------------------------ helpers

bool UWWWardrobeComponent::Knows(const char* Topic) const
{
	return !Topic || !Topic[0] || !Knowledge || Knowledge->Knows(FName(ANSI_TO_TCHAR(Topic)));
}

bool UWWWardrobeComponent::KnowsOrTries(const char* Topic)
{
	if (Knows(Topic))
	{
		return true;
	}
	Knowledge->Learn(FName(ANSI_TO_TCHAR(Topic)), WWKnowledge::Practice);
	return Knows(Topic);
}

void UWWWardrobeComponent::Practise(const char* Topic)
{
	if (Knowledge && Topic && Topic[0])
	{
		Knowledge->Practise(FName(ANSI_TO_TCHAR(Topic)));
	}
}

void UWWWardrobeComponent::Say(const FString& Text, float Seconds) const
{
	if (AWWGameMode* Mode = AWWGameMode::Get(this))
	{
		Mode->ShowMessage(Text, Seconds);
	}
}

void UWWWardrobeComponent::PassTime(float Hours) const
{
	if (AWWGameMode* Mode = AWWGameMode::Get(this))
	{
		if (AWWEnvironment* Env = Mode->GetEnvironment())
		{
			Env->AdvanceTime(Hours);
		}
	}
}

AWWTextileWorld* UWWWardrobeComponent::TextileWorld() const
{
	AWWGameMode* Mode = AWWGameMode::Get(this);
	return Mode ? Mode->GetTextiles() : nullptr;
}

FString UWWWardrobeComponent::GarmentLine(const FGarment& G) const
{
	const FFabricProps F = FabricProps(G.Main);
	FString S = FString::Printf(TEXT("%s %s"), *ColourWord(F.Colour), *FString(ANSI_TO_TCHAR(GFibres[G.Main.Warp.Fibre].Name)).ToLower());
	if (GPatterns[G.Pattern].bLeather) { S = TEXT("leather"); }
	if (G.Wear > 0.25f) { S += G.Wear > 0.6f ? TEXT(", worn thin") : TEXT(", well worn"); }
	if (G.Enchantments) { S += TEXT(", enchanted"); }
	return S;
}

void UWWWardrobeComponent::ResetDesign(int32 Pattern)
{
	Design = FGarment();
	Design.Pattern = FMath::Clamp(Pattern, 0, PatternCount - 1);
	DefaultParams(Design.Pattern, Design.Params);
	Design.Name = GPatterns[Design.Pattern].Name;
}

void UWWWardrobeComponent::CaptureWearDesign(int32 Pattern, int32 Fabric, int32 Trim, int32 Motif, int32 Placement, int32 Thread)
{
	ResetDesign(Pattern);
	Design.Trim = FMath::Clamp(Trim, 0, 3);
	SewFabric = Inv.Fabrics.empty() ? 0 : Fabric % static_cast<int32>(Inv.Fabrics.size());
	SewLining = -1;
	TrimColour = 0;
	EmMotif = Motif;
	EmPlacement = Placement;
	EmThread = Thread;
	FGarment G = DesignPreview();
	G.Quality = 0.9f;
	Inv.Garments.push_back(G);
	for (const int32 Off : { static_cast<int32>(SlotOuter), static_cast<int32>(SlotCloak), static_cast<int32>(SlotHead), static_cast<int32>(SlotWaist) })
	{
		Worn[Off] = -1;
	}
	Worn[GPatterns[G.Pattern].Slot] = static_cast<int32>(Inv.Garments.size()) - 1;
	RefreshBody();
}

FGarment UWWWardrobeComponent::DesignPreview() const
{
	FGarment G = Design;
	const FPatternDef& P = GPatterns[G.Pattern];
	if (P.bLeather)
	{
		G.Main = PlainCloth(Wool, PlainWeave, FColour{ 0.08f, 0.045f, 0.025f }, 1.f);
	}
	else if (SewFabric >= 0 && SewFabric < static_cast<int32>(Inv.Fabrics.size()))
	{
		G.Main = Inv.Fabrics[SewFabric];
	}
	G.bLined = !P.bLeather && SewLining >= 0 && SewLining < static_cast<int32>(Inv.Fabrics.size()) && SewLining != SewFabric;
	if (G.bLined) { G.Lining = Inv.Fabrics[SewLining]; }
	G.TrimColour = Palette()[Wrap(TrimColour, Palette().Num())].Colour;
	G.Embroidery.clear();
	if (EmMotif >= 0)
	{
		FEmbroidery E;
		E.Motif = EmMotif;
		E.Placement = EmPlacement;
		E.Thread = EmThread;
		E.Colour = EmThread == GoldThread ? Palette()[0].Colour : EmThread == SilverThread ? Palette()[1].Colour : Palette()[Wrap(EmColour, Palette().Num())].Colour;
		// Runes stitched by someone who understands warding protect; otherwise they are ornament.
		E.bWarding = EmMotif == MotifRunes && Knows("Textile.Enchant.Warding");
		G.Embroidery.push_back(E);
	}
	if (Enchant >= 0) { G.Enchantments = 1u << Enchant; }
	return G;
}

// ------------------------------------------------------------------ panels

EWWPanel UWWWardrobeComponent::PanelFor(FName PieceId)
{
	static const FName Wheel(TEXT("SpinningWheel")), Loom(TEXT("Loom")), Vat(TEXT("DyeVat")), Table(TEXT("SewingTable")),
		Counter(TEXT("MerchantCounter")), Own(TEXT("BoutiqueCounter")), Stand(TEXT("Mannequin")), Rack(TEXT("ClothesRack")), Shelf(TEXT("BoltShelf"));
	if (PieceId == Wheel) { return EWWPanel::Spin; }
	if (PieceId == Loom) { return EWWPanel::Weave; }
	if (PieceId == Vat) { return EWWPanel::Dye; }
	if (PieceId == Table) { return EWWPanel::Sew; }
	if (PieceId == Counter || PieceId == Rack || PieceId == Shelf) { return EWWPanel::Shop; }
	if (PieceId == Own) { return EWWPanel::Boutique; }
	if (PieceId == Stand) { return EWWPanel::Shop; }
	return EWWPanel::None;
}

FString UWWWardrobeComponent::PromptFor(FName PieceId)
{
	switch (PanelFor(PieceId))
	{
	case EWWPanel::Spin: return TEXT("[R] Spinning wheel: prepare and spin fibre");
	case EWWPanel::Weave: return TEXT("[R] Loom: weave cloth");
	case EWWPanel::Dye: return TEXT("[R] Dye vats: dye yarn");
	case EWWPanel::Sew: return TEXT("[R] Tailor's table: design and sew");
	case EWWPanel::Shop: return FString::Printf(TEXT("[R] %s, clothier: browse, try on, buy and sell"), *AWWTextileWorld::ClothierName());
	case EWWPanel::Boutique: return TEXT("[R] Your boutique");
	default: return FString();
	}
}

void UWWWardrobeComponent::OpenPanel(EWWPanel InPanel, AWWBuildPiece* At)
{
	if (InPanel == EWWPanel::Boutique && !Knows("Textile.Boutique"))
	{
		Say(FString::Printf(TEXT("You do not know how to keep a shop yet. %s can teach you."), *AWWTextileWorld::ClothierName()));
		return;
	}
	Panel = InPanel;
	Station = At;
	++OpenCount;
	Row = 0;
	ShopRowSeen = -1;
	if (Panel == EWWPanel::Shop)
	{
		// Finished commissions are handed over as soon as the wizard comes in.
		if (AWWTextileWorld* World = TextileWorld())
		{
			std::vector<FGarment> Ready;
			World->CollectReady(Ready);
			for (const FGarment& G : Ready) { Inv.Garments.push_back(G); }
			if (!Ready.empty())
			{
				Say(FString::Printf(TEXT("%s hands you what you ordered: %s%s."), *AWWTextileWorld::ClothierName(), *ToF(Ready[0].Name),
					Ready.size() > 1 ? *FString::Printf(TEXT(" and %d more"), static_cast<int32>(Ready.size()) - 1) : TEXT("")), 6.f);
			}
		}
	}
	ClampSelections();
	TArray<FWWPanelRow> Rows;
	FString T, H;
	BuildRows(Rows, T, H);
	while (Rows.IsValidIndex(Row) && !Rows[Row].bSelectable) { ++Row; }
	RefreshBody();
}

void UWWWardrobeComponent::ClosePanel()
{
	if (Panel == EWWPanel::Motif)
	{
		Panel = EWWPanel::Sew;
		Row = 0;
		return;
	}
	Panel = EWWPanel::None;
	Station = nullptr;
	RefreshBody();
}

bool UWWWardrobeComponent::WantsStudioView() const
{
	return Panel == EWWPanel::Wardrobe || Panel == EWWPanel::Looks || Panel == EWWPanel::Sew || Panel == EWWPanel::Motif || (Panel == EWWPanel::Shop && ShopTab == 0);
}

void UWWWardrobeComponent::ClampSelections()
{
	const int32 NY = static_cast<int32>(Inv.Yarns.size()), NF = static_cast<int32>(Inv.Fabrics.size());
	DyeYarn = FMath::Clamp(DyeYarn, 0, FMath::Max(0, NY - 1));
	DyeHanks = FMath::Clamp(DyeHanks, 1, NY > 0 ? FMath::Max(1, Inv.Yarns[DyeYarn].Hanks) : 1);
	WarpYarn = FMath::Clamp(WarpYarn, 0, FMath::Max(0, NY - 1));
	WeftYarn = FMath::Clamp(WeftYarn, 0, FMath::Max(0, NY - 1));
	SewFabric = FMath::Clamp(SewFabric, 0, FMath::Max(0, NF - 1));
	if (SewLining >= NF) { SewLining = -1; }
	if (SpinBlend >= static_cast<int32>(Inv.Lots.size())) { SpinBlend = -1; }
	SpinHanks = FMath::Max(1, SpinHanks);
	DesignSlot = FMath::Clamp(DesignSlot, -1, static_cast<int32>(Designs.size()) - 1);
}

void UWWWardrobeComponent::Lessons(TArray<FString>& Ids, TArray<int32>& Prices) const
{
	static const TPair<const TCHAR*, int32> List[] = {
		{ TEXT("Textile.Fibre.Flax"), 300 }, { TEXT("Textile.Fibre.Cotton"), 300 }, { TEXT("Textile.Fibre.Hemp"), 250 }, { TEXT("Textile.Fibre.Alpaca"), 400 },
		{ TEXT("Textile.Fibre.Silk"), 800 }, { TEXT("Textile.Fibre.Moonpetal"), 1500 }, { TEXT("Textile.Spin.Blend"), 400 }, { TEXT("Textile.Dye.Mordants"), 300 },
		{ TEXT("Textile.Dye.Mixing"), 300 }, { TEXT("Textile.Weave.Twill"), 400 }, { TEXT("Textile.Weave.Satin"), 700 }, { TEXT("Textile.Weave.Jacquard"), 1200 },
		{ TEXT("Textile.Weave.Brocade"), 1500 }, { TEXT("Textile.Sew.Draft"), 300 }, { TEXT("Textile.Sew.Hood"), 400 }, { TEXT("Textile.Sew.Lining"), 400 },
		{ TEXT("Textile.Sew.Collar"), 300 }, { TEXT("Textile.Sew.Fasteners"), 300 }, { TEXT("Textile.Sew.Pleats"), 400 }, { TEXT("Textile.Sew.Gather"), 300 },
		{ TEXT("Textile.Sew.Blocking"), 500 }, { TEXT("Textile.Sew.Leather"), 500 }, { TEXT("Textile.Pattern.TravelRobe"), 600 },
		{ TEXT("Textile.Pattern.CeremonialRobe"), 900 }, { TEXT("Textile.Pattern.PointedHat"), 500 }, { TEXT("Textile.Pattern.WideBrimHat"), 500 },
		{ TEXT("Textile.Pattern.Cloak"), 600 }, { TEXT("Textile.Pattern.Dress"), 800 }, { TEXT("Textile.Pattern.ElvenGown"), 1400 }, { TEXT("Textile.Pattern.Waistcoat"), 600 },
		{ TEXT("Textile.Embroidery"), 600 }, { TEXT("Textile.Design"), 500 }, { TEXT("Textile.Trade"), 300 }, { TEXT("Textile.Boutique"), 1000 },
		{ TEXT("Textile.Enchant.Waterproof"), 1500 }, { TEXT("Textile.Enchant.SelfCleaning"), 1500 }, { TEXT("Textile.Enchant.MoonGlow"), 2000 },
	};
	for (const TPair<const TCHAR*, int32>& L : List)
	{
		if (UWWKnowledgeComponent::FindTopic(FName(L.Key)))
		{
			Ids.Add(L.Key);
			Prices.Add(L.Value);
		}
	}
}

bool UWWWardrobeComponent::GetClothPreview(FFabric& Out) const
{
	if (Panel == EWWPanel::Weave && WarpYarn < static_cast<int32>(Inv.Yarns.size()) && WeftYarn < static_cast<int32>(Inv.Yarns.size()))
	{
		if (Weave(WeaveKind, Inv.Yarns[WarpYarn], Inv.Yarns[WeftYarn], WeaveDensity, WeaveMotif, 1.f, Out))
		{
			Out.Figure = Palette()[Wrap(FigureColour, Palette().Num())].Colour;
			return true;
		}
		return false;
	}
	if (Panel == EWWPanel::Sew)
	{
		Out = DesignPreview().Main;
		return true;
	}
	if (Panel == EWWPanel::Dye && DyeYarn < static_cast<int32>(Inv.Yarns.size()))
	{
		FYarn Y = Inv.Yarns[DyeYarn];
		FDyeBath Bath;
		if (DyeA >= 0) { Bath.Dye[0] = DyeA; Bath.Amount[0] = DyeAmtA; }
		if (DyeB >= 0) { Bath.Dye[1] = DyeB; Bath.Amount[1] = DyeAmtB; }
		Bath.Mordant = DyeMordant;
		Bath.Temperature = DyeTemp;
		WWTextiles::Dye(Y, Bath);
		Out = FFabric();
		Out.Warp = Out.Weft = Y;
		return true;
	}
	return false;
}

void UWWWardrobeComponent::BuildRows(TArray<FWWPanelRow>& Out, FString& Title, FString& Help) const
{
	Out.Reset();
	auto Add = [&Out](int32 Id, const FString& Label, const FString& Value = FString(), int32 Arg = 0) -> FWWPanelRow&
	{
		FWWPanelRow& R = Out.AddDefaulted_GetRef();
		R.Id = Id;
		R.Label = Label;
		R.Value = Value;
		R.Arg = Arg;
		return R;
	};
	auto Info = [&Add](const FString& Label, const FString& Value = FString()) -> FWWPanelRow&
	{
		FWWPanelRow& R = Add(RInfo, Label, Value);
		R.bSelectable = false;
		return R;
	};
	auto Heading = [&Info](const FString& Label) { Info(Label).bHeading = true; };
	auto Swatch = [](FWWPanelRow& R, const FColour& A, const FColour& B) { R.bSwatch = true; R.Swatch = Lin(A); R.Swatch2 = Lin(B); };
	auto YarnText = [](const FYarn& Y)
	{
		FString S = FString::Printf(TEXT("%d hank%s %s %s, %s"), Y.Hanks, Y.Hanks == 1 ? TEXT("") : TEXT("s"), *ColourWord(Y.Colour),
			*FString(ANSI_TO_TCHAR(GFibres[Y.Fibre].Name)).ToLower(), GWeightWords[FMath::Clamp(Y.Weight, 0, 2)]);
		if (Y.Fibre2 >= 0 && Y.Blend > 0.f) { S += FString::Printf(TEXT(" + %d%% %s"), FMath::RoundToInt(Y.Blend * 100.f), *FString(ANSI_TO_TCHAR(GFibres[Y.Fibre2].Name)).ToLower()); }
		return S;
	};
	const int32 NY = static_cast<int32>(Inv.Yarns.size()), NF = static_cast<int32>(Inv.Fabrics.size());
	const FString Purse = Money(Inv.Coins);

	switch (Panel)
	{
	case EWWPanel::Wardrobe:
	{
		Title = TEXT("WARDROBE");
		Help = TEXT("Enter wear / take off    Left/Right hood up or down    Q/E turn    I close");
		Info(TEXT("Purse"), Purse);
		Heading(TEXT("Clothes"));
		for (int32 I = 0; I < static_cast<int32>(Inv.Garments.size()); ++I)
		{
			const FGarment& G = Inv.Garments[I];
			FWWPanelRow& R = Add(RWear, FString::Printf(TEXT("%s%s"), IsWorn(I) ? TEXT("worn  ") : TEXT("      "), *ToF(G.Name)), GarmentLine(G), I);
			Swatch(R, FabricProps(G.Main).Colour, G.TrimColour);
		}
		Heading(TEXT("Materials"));
		FString Raw;
		for (int32 F = 0; F < FibreCount; ++F) { if (Inv.Raw[F] > 0) { Raw += FString::Printf(TEXT("%s%d %s"), Raw.IsEmpty() ? TEXT("") : TEXT(", "), Inv.Raw[F], *FString(ANSI_TO_TCHAR(GFibres[F].Name)).ToLower()); } }
		Info(TEXT("Raw fibre (hanks)"), Raw.IsEmpty() ? TEXT("none") : Raw);
		Info(TEXT("Fibre being prepared"), FString::Printf(TEXT("%d lot%s"), static_cast<int32>(Inv.Lots.size()), Inv.Lots.size() == 1 ? TEXT("") : TEXT("s")));
		for (const FYarn& Y : Inv.Yarns) { Swatch(Info(TEXT("Yarn"), YarnText(Y)), Y.Colour, Y.Colour2); }
		for (const FFabric& F : Inv.Fabrics) { Swatch(Info(TEXT("Cloth"), Describe(F)), FabricProps(F).Colour, F.Figure); }
		FString Dyes;
		for (int32 D = 0; D < DyeCount; ++D) { if (Inv.Dyes[D] > 0) { Dyes += FString::Printf(TEXT("%s%d %s"), Dyes.IsEmpty() ? TEXT("") : TEXT(", "), Inv.Dyes[D], *FString(ANSI_TO_TCHAR(GDyes[D].Name)).ToLower()); } }
		for (int32 M = Alum; M < MordantCount; ++M) { if (Inv.Mordants[M] > 0) { Dyes += FString::Printf(TEXT("%s%d %s"), Dyes.IsEmpty() ? TEXT("") : TEXT(", "), Inv.Mordants[M], *FString(ANSI_TO_TCHAR(MordantName(M))).ToLower()); } }
		Info(TEXT("Dyes and mordants"), Dyes.IsEmpty() ? TEXT("none") : Dyes);
		Info(TEXT("Tanned hides"), FString::FromInt(Inv.Hides));
		break;
	}
	case EWWPanel::Looks:
	{
		Title = TEXT("MIRROR");
		Help = TEXT("Left/Right change    Q/E turn    P close");
		Add(RLookSkin, TEXT("Skin"), GSkinWords[FMath::Clamp(Look.Skin, 0, 6)]);
		Add(RLookTone, TEXT("Skin tone"), Bar(Look.Tone, true) + (Look.Tone < 0.f ? TEXT("  deeper") : Look.Tone > 0.f ? TEXT("  lighter") : TEXT("")));
		Add(RLookEyes, TEXT("Eyes"), FWWLook::EyeNames()[Look.Eyes].ToLower());
		const FString NoneWord = Wizard.IsNone() ? FString(TEXT("none")) : FString(TEXT("his own"));
		Add(RLookHair, TEXT("Hair"), Look.Hair < 0 ? NoneWord : FWWLook::HairNames()[Look.Hair].ToLower());
		Add(RLookHairCol, TEXT("Hair colour"), FWWLook::HairColours()[Look.HairColour].Name);
		Add(RLookBeard, TEXT("Beard"), Look.Beard < 0 ? NoneWord : FWWLook::BeardNames()[Look.Beard].ToLower());
		Add(RLookBeardCol, TEXT("Beard colour"), FWWLook::HairColours()[Look.BeardColour].Name);
		const TArray<FWWLook::FSlider>& Sliders = FWWLook::Sliders();
		for (int32 I = 0; I < Sliders.Num(); ++I)
		{
			const float V = Look.Get(I);
			const bool bSigned = Look.IsSigned(I);
			const TCHAR* Word = V > 0.05f ? Sliders[I].PlusWord : (bSigned && V < -0.05f) ? Sliders[I].MinusWord : (bSigned ? TEXT("") : Sliders[I].MinusWord);
			Add(RLookSlider, Sliders[I].Label, Bar(V, bSigned) + TEXT("  ") + Word, I);
		}
		break;
	}
	case EWWPanel::Spin:
	{
		Title = TEXT("SPINNING WHEEL");
		Help = TEXT("Enter on a lot: next step (ready lots are spun)    R close");
		const FFibreDef& Fib = GFibres[SpinFibre];
		FWWPanelRow& F = Add(RSpinFibre, TEXT("Raw fibre"), FString::Printf(TEXT("%s (you have %d)%s"), ANSI_TO_TCHAR(Fib.Name), Inv.Raw[SpinFibre], Knows(Fib.Knowledge) ? TEXT("") : TEXT("  - not learned")));
		F.bDim = !Knows(Fib.Knowledge) || Inv.Raw[SpinFibre] == 0;
		Swatch(F, Fib.Natural, Fib.Natural);
		Add(RSpinHanks, TEXT("Hanks to prepare"), FString::FromInt(SpinHanks));
		Add(RSpinStart, TEXT("Begin preparing it"), ANSI_TO_TCHAR(Fib.Source)).bDim = F.bDim || Inv.Raw[SpinFibre] < SpinHanks;
		Add(RSpinCare, TEXT("Work"), bCareful ? TEXT("carefully (slower, finer)") : TEXT("quickly (rougher)"));
		Add(RSpinWeight, TEXT("Spin it"), GWeightWords[SpinWeight]);
		Add(RSpinBlend, TEXT("Blend in"), SpinBlend < 0 ? FString(TEXT("nothing")) : FString::Printf(TEXT("lot %d: %s"), SpinBlend + 1, ANSI_TO_TCHAR(GFibres[Inv.Lots[SpinBlend].Fibre].Name))).bDim = !Knows("Textile.Spin.Blend");
		if (SpinBlend >= 0) { Add(RSpinShare, TEXT("Share of the blend"), FString::Printf(TEXT("%d%%"), FMath::RoundToInt(SpinShare * 100.f))); }
		Heading(TEXT("Fibre being prepared"));
		if (Inv.Lots.empty()) { Info(TEXT("  (none: begin preparing some raw fibre)")); }
		for (int32 I = 0; I < static_cast<int32>(Inv.Lots.size()); ++I)
		{
			const FFibreLot& L = Inv.Lots[I];
			const int32 Steps = NumSteps(L.Fibre);
			const int32 Next = NextStep(L);
			const FString State = ReadyToSpin(L) ? FString(TEXT("ready: Enter to spin")) : FString::Printf(TEXT("next: %s  (%d of %d steps done)"), ANSI_TO_TCHAR(StepName(Next)), L.StepsDone, Steps);
			Swatch(Add(RSpinLot, FString::Printf(TEXT("Lot %d: %d hank%s of %s"), I + 1, L.Hanks, L.Hanks == 1 ? TEXT("") : TEXT("s"), *FString(ANSI_TO_TCHAR(GFibres[L.Fibre].Name)).ToLower()), State, I), GFibres[L.Fibre].Natural, GFibres[L.Fibre].Natural);
		}
		Heading(TEXT("Yarn"));
		if (Inv.Yarns.empty()) { Info(TEXT("  (none yet)")); }
		for (const FYarn& Y : Inv.Yarns) { Swatch(Info(TEXT("  ") + YarnText(Y)), Y.Colour, Y.Colour2); }
		break;
	}
	case EWWPanel::Dye:
	{
		Title = TEXT("DYE VATS");
		Help = TEXT("Left/Right change    Enter on the last line: dye    R close");
		if (NY == 0)
		{
			Info(TEXT("You have no yarn to dye. Spin some at a spinning wheel."));
			break;
		}
		const FYarn& Y = Inv.Yarns[DyeYarn];
		Swatch(Add(RDyeYarn, TEXT("Yarn"), YarnText(Y)), Y.Colour, Y.Colour2);
		Add(RDyeHanks, TEXT("Hanks to dye"), FString::Printf(TEXT("%d of %d"), DyeHanks, Y.Hanks));
		auto DyeRow = [&](int32 Id, const TCHAR* Label, int32 D)
		{
			FWWPanelRow& R = Add(Id, Label, D < 0 ? FString(TEXT("none")) : FString::Printf(TEXT("%s (you have %d)%s"), ANSI_TO_TCHAR(GDyes[D].Name), Inv.Dyes[D], Knows(GDyes[D].Knowledge) ? TEXT("") : TEXT("  - untried")));
			if (D >= 0)
			{
				R.bDim = Inv.Dyes[D] == 0;
				FYarn Probe;
				Probe.Fibre = Wool;
				Probe.Colour = Probe.Colour2 = GFibres[Wool].Natural;
				FDyeBath B;
				B.Dye[0] = D;
				B.Amount[0] = 1.f;
				B.Mordant = Alum;
				WWTextiles::Dye(Probe, B);
				Swatch(R, Probe.Colour, Probe.Colour2);
			}
		};
		DyeRow(RDyeA, TEXT("First dye"), DyeA);
		if (DyeA >= 0) { Add(RDyeAmtA, TEXT("  strength"), FString::Printf(TEXT("%d%%"), FMath::RoundToInt(DyeAmtA * 100.f))); }
		DyeRow(RDyeB, TEXT("Second dye"), DyeB);
		if (DyeB >= 0) { Add(RDyeAmtB, TEXT("  strength"), FString::Printf(TEXT("%d%%"), FMath::RoundToInt(DyeAmtB * 100.f))); }
		Add(RDyeMordant, TEXT("Mordant"), DyeMordant == NoMordant ? FString(TEXT("none")) : FString::Printf(TEXT("%s (you have %d)"), ANSI_TO_TCHAR(MordantName(DyeMordant)), Inv.Mordants[DyeMordant]));
		Add(RDyeTemp, TEXT("Bath temperature"), FString::Printf(TEXT("%d C"), FMath::RoundToInt(DyeTemp)));
		FFabric Result;
		if (GetClothPreview(Result))
		{
			FDyeBath Bath;
			if (DyeA >= 0) { Bath.Dye[0] = DyeA; Bath.Amount[0] = DyeAmtA; }
			if (DyeB >= 0) { Bath.Dye[1] = DyeB; Bath.Amount[1] = DyeAmtB; }
			Bath.Mordant = DyeMordant;
			Swatch(Info(TEXT("Expected colour"), FString::Printf(TEXT("%s, fastness %d%%"), *ColourWord(Result.Warp.Colour), FMath::RoundToInt(BathFastness(Bath) * 100.f))), Result.Warp.Colour, Result.Warp.Colour2);
			const std::string Block = DyeBlocker(Inv, Bath, DyeHanks);
			Add(RDyeGo, FString::Printf(TEXT("Dye %d hank%s"), DyeHanks, DyeHanks == 1 ? TEXT("") : TEXT("s")), Block.empty() ? FString(TEXT("about an hour")) : ToF(Block)).bDim = !Block.empty() || (DyeA < 0 && DyeB < 0);
		}
		Heading(TEXT("Recipe book"));
		if (Recipes.Num() == 0) { Info(TEXT("  (every bath you make is written here)")); }
		for (int32 I = FMath::Max(0, Recipes.Num() - 6); I < Recipes.Num(); ++I) { Info(TEXT("  ") + Recipes[I]); }
		break;
	}
	case EWWPanel::Weave:
	{
		Title = TEXT("LOOM");
		Help = TEXT("Left/Right change    Enter on the last line: weave    R close");
		if (NY == 0)
		{
			Info(TEXT("You have no yarn. Spin some at a spinning wheel, or buy raw fibre at the clothier's."));
			break;
		}
		Swatch(Add(RWeaveWarp, TEXT("Warp (lengthwise)"), YarnText(Inv.Yarns[WarpYarn])), Inv.Yarns[WarpYarn].Colour, Inv.Yarns[WarpYarn].Colour2);
		Swatch(Add(RWeaveWeft, TEXT("Weft (across)"), YarnText(Inv.Yarns[WeftYarn])), Inv.Yarns[WeftYarn].Colour, Inv.Yarns[WeftYarn].Colour2);
		Add(RWeaveHanks, TEXT("Hanks of each"), FString::FromInt(WeaveHanks));
		const FWeaveDef& W = GWeaves[WeaveKind];
		Add(RWeaveKind, TEXT("Weave"), FString::Printf(TEXT("%s%s"), ANSI_TO_TCHAR(W.Name), Knows(W.Knowledge) ? TEXT("") : TEXT("  - not learned"))).bDim = !Knows(W.Knowledge);
		Add(RWeaveDensity, TEXT("Beat"), GDensityWords[WeaveDensity]);
		if (W.bPattern)
		{
			Add(RWeaveMotif, TEXT("Figure"), MotifName(WeaveMotif));
			Swatch(Add(RWeaveFigure, TEXT("Figure thread"), Palette()[Wrap(FigureColour, Palette().Num())].Name), Palette()[Wrap(FigureColour, Palette().Num())].Colour, Palette()[Wrap(FigureColour, Palette().Num())].Colour);
		}
		Add(RWeaveCare, TEXT("Work"), bCareful ? TEXT("carefully") : TEXT("quickly"));
		FFabric Cloth;
		if (GetClothPreview(Cloth))
		{
			const FFabricProps P = FabricProps(Cloth);
			Info(TEXT("The cloth"), FString::Printf(TEXT("%.1f m per hank, warmth %d, drape %d, sheen %d"), Cloth.Metres, FMath::RoundToInt(P.Warmth * 10.f), FMath::RoundToInt(P.Drape * 10.f), FMath::RoundToInt(P.Sheen * 10.f)));
			const bool bEnough = WarpYarn == WeftYarn ? Inv.Yarns[WarpYarn].Hanks >= 2 * WeaveHanks : (Inv.Yarns[WarpYarn].Hanks >= WeaveHanks && Inv.Yarns[WeftYarn].Hanks >= WeaveHanks);
			Add(RWeaveGo, FString::Printf(TEXT("Weave %.1f m"), Cloth.Metres * WeaveHanks), bEnough ? FString::Printf(TEXT("about %.0f hours"), W.Hours * Cloth.Metres * WeaveHanks * 0.3f) : FString(TEXT("not enough yarn"))).bDim = !bEnough || !Knows(W.Knowledge);
		}
		else
		{
			Info(TEXT("This weave needs a magical fibre in the weft."));
		}
		break;
	}
	case EWWPanel::Sew:
	{
		Title = TEXT("TAILOR'S TABLE: DESIGN STUDIO");
		Help = TEXT("Left/Right change (you wear the design as you work)    Q/E turn    R close");
		const FPatternDef& P = GPatterns[Design.Pattern];
		Add(RSewDesign, TEXT("Start from"), DesignSlot < 0 ? FString(TEXT("a new design (Left/Right: your saved designs, Enter: load)")) : ToF(Designs[DesignSlot].Name));
		bool bOwnOne = false;
		for (const FGarment& G : Inv.Garments) { bOwnOne = bOwnOne || TeachesPattern(G, Design.Pattern); }
		const bool bKnowsPattern = Knows(P.Knowledge);
		FWWPanelRow& PR = Add(RSewPattern, TEXT("Pattern"), FString::Printf(TEXT("%s%s"), ANSI_TO_TCHAR(P.Name),
			bKnowsPattern ? TEXT("") : bOwnOne ? TEXT("  - Enter: study yours to learn it") : TEXT("  - not learned")));
		PR.bDim = !bKnowsPattern && !bOwnOne;
		Add(RSewSimple, TEXT("Mode"), bSimple ? TEXT("simple (standard measurements)") : TEXT("full (every measurement)"));
		if (!bSimple)
		{
			for (int32 I = 0; I < NumParams(Design.Pattern); ++I)
			{
				Add(RSewParam, FString::Printf(TEXT("  %s"), ANSI_TO_TCHAR(P.Params[I].Name)), Bar(Design.Params[I], false), I);
			}
		}
		const float Need = MetresNeeded(Design.Pattern, Design.Params);
		if (P.bLeather)
		{
			Add(RSewFabric, TEXT("Leather"), FString::Printf(TEXT("needs %d hide%s, you have %d"), HidesNeeded(Design.Pattern, Design.Params), HidesNeeded(Design.Pattern, Design.Params) == 1 ? TEXT("") : TEXT("s"), Inv.Hides));
		}
		else if (NF == 0)
		{
			Add(RSewFabric, TEXT("Cloth"), FString::Printf(TEXT("none: weave some or buy a bolt (needs %.1f m)"), Need)).bDim = true;
		}
		else
		{
			FWWPanelRow& R = Add(RSewFabric, TEXT("Cloth"), FString::Printf(TEXT("%s (needs %.1f m)"), *Describe(Inv.Fabrics[SewFabric]), Need));
			R.bDim = Inv.Fabrics[SewFabric].Metres + 1e-3f < Need;
			Swatch(R, FabricProps(Inv.Fabrics[SewFabric]).Colour, Inv.Fabrics[SewFabric].Figure);
			Add(RSewLining, TEXT("Lining"), SewLining < 0 ? FString(TEXT("none")) : Describe(Inv.Fabrics[SewLining])).bDim = SewLining >= 0 && !Knows("Textile.Sew.Lining");
		}
		Add(RSewTrim, TEXT("Trim"), GTrimWords[FMath::Clamp(Design.Trim, 0, 3)]);
		if (Design.Trim > 0) { Swatch(Add(RSewTrimCol, TEXT("  trim colour"), Palette()[Wrap(TrimColour, Palette().Num())].Name), Palette()[Wrap(TrimColour, Palette().Num())].Colour, Palette()[Wrap(TrimColour, Palette().Num())].Colour); }
		Add(RSewEmMotif, TEXT("Embroidery"), MotifName(EmMotif)).bDim = EmMotif >= 0 && !Knows("Textile.Embroidery");
		if (EmMotif >= 0)
		{
			Add(RSewEmPlace, TEXT("  where"), ANSI_TO_TCHAR(PlacementName(EmPlacement)));
			Add(RSewEmThread, TEXT("  thread"), FString::Printf(TEXT("%s (%s)"), ANSI_TO_TCHAR(ThreadName(EmThread)), *Money(ThreadCost(EmThread) * (EmPlacement == AtAllOver ? 4 : 1))));
			if (EmThread != GoldThread && EmThread != SilverThread)
			{
				Swatch(Add(RSewEmCol, TEXT("  colour"), Palette()[Wrap(EmColour, Palette().Num())].Name), Palette()[Wrap(EmColour, Palette().Num())].Colour, Palette()[Wrap(EmColour, Palette().Num())].Colour);
			}
		}
		Add(RSewDraw, TEXT("Draw a motif of your own..."), FString::Printf(TEXT("%d drawn"), static_cast<int32>(Motifs.size())));
		{
			FString Value = TEXT("none");
			bool bDim = false;
			if (Enchant >= 0)
			{
				const FEnchantmentDef& E = GEnchantments[Enchant];
				const std::string Block = EnchantBlocker(DesignPreview(), 1u << Enchant);
				Value = FString::Printf(TEXT("%s%s"), ANSI_TO_TCHAR(E.Name), !Knows(E.Knowledge) ? TEXT("  - not learned") : !Block.empty() ? *(TEXT("  - ") + ToF(Block)) : TEXT("  (costs mana)"));
				bDim = !Knows(E.Knowledge) || !Block.empty();
			}
			Add(RSewEnchant, TEXT("Enchantment"), Value).bDim = bDim;
		}
		Add(RSewSave, TEXT("Save this design"), FString::Printf(TEXT("%d saved"), static_cast<int32>(Designs.size())));
		FString Missing;
		for (int32 B = 0; B < TechniqueCount; ++B)
		{
			if ((P.Techniques & (1u << B)) && !Knows(TechniqueTopic(B)))
			{
				const FString Topic = ANSI_TO_TCHAR(TechniqueTopic(B));
				Missing += (Missing.IsEmpty() ? TEXT("") : TEXT(", ")) + Topic.RightChop(Topic.Find(TEXT(".Sew.")) + 5).ToLower();
			}
		}
		FWWPanelRow& Go = Add(RSewGo, TEXT("Cut and sew it"), !bKnowsPattern ? FString(TEXT("you do not know this pattern"))
			: !Missing.IsEmpty() ? TEXT("you have not learned: ") + Missing : FString::Printf(TEXT("about %.0f hours"), P.Hours * (bCareful ? 0.5f : 0.3f)));
		Go.bDim = !bKnowsPattern || !Missing.IsEmpty();
		const FGarmentProps GP = GarmentProps(DesignPreview());
		Info(TEXT("It would be"), FString::Printf(TEXT("warmth %d, beauty %d, worth about %s"), FMath::RoundToInt(GP.Warmth * 10.f), FMath::RoundToInt(GP.Beauty * 10.f), *Money(GP.Value)));
		break;
	}
	case EWWPanel::Motif:
	{
		Title = TEXT("MOTIF EDITOR");
		Help = TEXT("Arrows move    Enter stitch / unpick    Delete clear    Tab keep it    Backspace back");
		Info(TEXT("Stitches"), FString::FromInt(EditMotif.Count()));
		break;
	}
	case EWWPanel::Shop:
	{
		Title = FString::Printf(TEXT("%s, CLOTHIER"), *AWWTextileWorld::ClothierName().ToUpper());
		Help = ShopTab == 0 ? TEXT("Up/Down: try it on    Enter buy    Q/E turn    R close") : TEXT("Enter: buy / sell / learn / order    R close");
		const AWWTextileWorld* World = TextileWorld();
		if (!World) { break; }
		const FShop& Shop = World->GetTown();
		Add(RShopTab, TEXT("<  ") + FString(GTabWords[ShopTab]) + TEXT("  >"), FString::Printf(TEXT("purse: %s"), *Purse));
		if (ShopTab == 0)
		{
			for (int32 I = 0; I < static_cast<int32>(Shop.Lines.size()); ++I)
			{
				const FShopLine& L = Shop.Lines[I];
				if (L.Kind != WWShopKind::Garment) { continue; }
				FWWPanelRow& R = Add(RShopBuy, ToF(L.Item.Name), L.Stock > 0 ? FString::Printf(TEXT("%s   (%d in stock)%s"), *Money(static_cast<int64>(AskingPrice(L) + 0.5f)), L.Stock, L.bPlayerMade ? TEXT("  your work") : TEXT("")) : FString(TEXT("sold out")), I);
				R.bDim = L.Stock <= 0 || Inv.Coins < static_cast<int64>(AskingPrice(L) + 0.5f);
				Swatch(R, FabricProps(L.Item.Main).Colour, L.Item.TrimColour);
			}
		}
		else if (ShopTab == 1)
		{
			bool bAny = false;
			for (int32 I = 0; I < static_cast<int32>(Inv.Garments.size()); ++I)
			{
				if (IsWorn(I)) { continue; }
				FShop Probe = Shop;
				int64 Coins = 0;
				const int32 Offer = SellGarment(Probe, Inv.Garments[I], Coins);
				FWWPanelRow& R = Add(RShopSell, ToF(Inv.Garments[I].Name), Offer > 0 ? FString::Printf(TEXT("offers %s"), *Money(Offer)) : FString(TEXT("not wanted")), I);
				R.bDim = Offer <= 0;
				Swatch(R, FabricProps(Inv.Garments[I].Main).Colour, Inv.Garments[I].TrimColour);
				bAny = true;
			}
			if (!bAny) { Info(TEXT("  (only clothes you are not wearing can be sold)")); }
		}
		else if (ShopTab == 2)
		{
			for (int32 I = 0; I < static_cast<int32>(Shop.Lines.size()); ++I)
			{
				const FShopLine& L = Shop.Lines[I];
				if (L.Kind == WWShopKind::Garment) { continue; }
				int32 Have = 0;
				const TCHAR* Unit = TEXT("");
				switch (L.Kind)
				{
				case WWShopKind::Fibre: Have = Inv.Raw[L.Index]; Unit = TEXT("a hank"); break;
				case WWShopKind::Dye: Have = Inv.Dyes[L.Index]; Unit = TEXT("a measure"); break;
				case WWShopKind::Mordant: Have = Inv.Mordants[L.Index]; Unit = TEXT("a measure"); break;
				case WWShopKind::Hide: Have = Inv.Hides; Unit = TEXT("each"); break;
				default: Unit = TEXT("a bolt"); break;
				}
				FWWPanelRow& R = Add(RShopBuy, ToF(L.Item.Name), FString::Printf(TEXT("%s %s   (you have %d)"), *Money(static_cast<int64>(AskingPrice(L) + 0.5f)), Unit, Have), I);
				R.bDim = L.Stock <= 0 || Inv.Coins < static_cast<int64>(AskingPrice(L) + 0.5f);
				if (L.Kind == WWShopKind::Cloth) { Swatch(R, FabricProps(L.Item.Main).Colour, L.Item.Main.Figure); }
				if (L.Kind == WWShopKind::Fibre) { Swatch(R, GFibres[L.Index].Natural, GFibres[L.Index].Natural); }
			}
		}
		else if (ShopTab == 3)
		{
			TArray<FString> Ids;
			TArray<int32> Prices;
			Lessons(Ids, Prices);
			for (int32 I = 0; I < Ids.Num(); ++I)
			{
				const bool bKnown = Knowledge && Knowledge->Knows(FName(*Ids[I]));
				FWWPanelRow& R = Add(RShopLesson, UWWKnowledgeComponent::TopicTitle(FName(*Ids[I])), bKnown ? FString(TEXT("known")) : Money(Prices[I]), I);
				R.bDim = bKnown || Inv.Coins < Prices[I];
			}
			// A shelf of books: slower than a lesson, but kept, and read when the wizard likes.
			if (const UWWSatchelComponent* Satchel = GetOwner() ? GetOwner()->FindComponentByClass<UWWSatchelComponent>() : nullptr)
			{
				Heading(TEXT("Books on the shelf"));
				for (int32 I = 0; I < UE_ARRAY_COUNT(GShopBooks); ++I)
				{
					const bool bHave = Satchel->Count(GShopBooks[I].Key) > 0;
					FWWPanelRow& R = Add(RShopBook, UWWSatchelComponent::ItemName(GShopBooks[I].Key), bHave ? FString(TEXT("in your satchel")) : Money(GShopBooks[I].Value), I);
					R.bDim = bHave || Inv.Coins < GShopBooks[I].Value;
				}
			}
		}
		else
		{
			Info(FString::Printf(TEXT("%s's tailors will sew one of your saved designs for you."), *AWWTextileWorld::ClothierName()));
			if (World->NumWaiting() > 0)
			{
				Info(TEXT("Waiting"), FString::Printf(TEXT("%d order%s, next ready in %.0f hours"), World->NumWaiting(), World->NumWaiting() == 1 ? TEXT("") : TEXT("s"), World->HoursUntilNextReady()));
			}
			if (Designs.empty()) { Info(TEXT("  (save a design at a tailor's table first)")); }
			for (int32 I = 0; I < static_cast<int32>(Designs.size()); ++I)
			{
				const int32 Price = static_cast<int32>(GarmentProps(Designs[I]).Value * 1.4f);
				FWWPanelRow& R = Add(RShopCommission, ToF(Designs[I].Name), FString::Printf(TEXT("%s, ready in %.0f hours"), *Money(Price), GPatterns[Designs[I].Pattern].Hours * 0.75f), I);
				R.bDim = Inv.Coins < Price;
				Swatch(R, FabricProps(Designs[I].Main).Colour, Designs[I].TrimColour);
			}
		}
		break;
	}
	case EWWPanel::Boutique:
	{
		Title = TEXT("YOUR BOUTIQUE");
		Help = TEXT("Enter: take the till / put on sale / take back    Left/Right price    R close");
		const AWWTextileWorld* World = TextileWorld();
		if (!World) { break; }
		const FShop& Shop = World->GetBoutique();
		Add(RBoutTill, TEXT("Till"), FString::Printf(TEXT("%s   (Enter: take it)"), *Money(Shop.Money)));
		Info(TEXT("Customers come each day; they buy what suits their taste at the price you ask."));
		Heading(TEXT("On sale"));
		bool bAny = false;
		for (int32 I = 0; I < static_cast<int32>(Shop.Lines.size()); ++I)
		{
			const FShopLine& L = Shop.Lines[I];
			if (L.Kind != WWShopKind::Garment || L.Stock <= 0) { continue; }
			Swatch(Add(RBoutLine, ToF(L.Item.Name), FString::Printf(TEXT("%s  (%d)  worth %s"), *Money(static_cast<int64>(AskingPrice(L) + 0.5f)), L.Stock, *Money(GarmentProps(L.Item).Value)), I), FabricProps(L.Item.Main).Colour, L.Item.TrimColour);
			bAny = true;
		}
		if (!bAny) { Info(TEXT("  (nothing yet)")); }
		Heading(TEXT("Your clothes (not worn)"));
		for (int32 I = 0; I < static_cast<int32>(Inv.Garments.size()); ++I)
		{
			if (IsWorn(I) || IsOwnPiece(Inv.Garments[I].Pattern)) { continue; }
			Swatch(Add(RBoutStock, ToF(Inv.Garments[I].Name), TEXT("Enter: put on sale"), I), FabricProps(Inv.Garments[I].Main).Colour, Inv.Garments[I].TrimColour);
		}
		break;
	}
	default:
		break;
	}
}

// ------------------------------------------------------------------ changing and doing

void UWWWardrobeComponent::Adjust(const FWWPanelRow& R, int32 Dir)
{
	const int32 NY = static_cast<int32>(Inv.Yarns.size()), NF = static_cast<int32>(Inv.Fabrics.size());
	const int32 NMotifs = BuiltinMotifCount + static_cast<int32>(Motifs.size());
	auto NextMotif = [NMotifs](int32 Current, int32 D)
	{
		// -1 none, 0..11 built in, 100.. own; as one list.
		int32 Flat = Current < 0 ? -1 : Current >= 100 ? BuiltinMotifCount + Current - 100 : Current;
		Flat = WrapOptional(Flat + D, NMotifs);
		return Flat < 0 ? -1 : Flat >= BuiltinMotifCount ? 100 + Flat - BuiltinMotifCount : Flat;
	};
	switch (R.Id)
	{
	case RWear:
	{
		FGarment& G = Inv.Garments[R.Arg];
		for (int32 I = 0; I < NumParams(G.Pattern); ++I)
		{
			if (FCStringAnsi::Strcmp(GPatterns[G.Pattern].Params[I].Name, "Hood up") == 0)
			{
				G.Params[I] = G.Params[I] > 0.5f ? 0.f : 1.f;
				RefreshBody();
			}
		}
		break;
	}
	case RLookSkin: Look.Skin = Wrap(Look.Skin + Dir, FWWLook::SkinNames().Num()); break;
	case RLookTone: Look.Tone = FMath::Clamp(Look.Tone + 0.1f * Dir, -1.f, 1.f); break;
	case RLookEyes: Look.Eyes = Wrap(Look.Eyes + Dir, FWWLook::EyeNames().Num()); break;
	case RLookHair: Look.Hair = WrapOptional(Look.Hair + Dir, FWWLook::HairNames().Num()); break;
	case RLookHairCol: Look.HairColour = Wrap(Look.HairColour + Dir, FWWLook::HairColours().Num()); break;
	case RLookBeard: Look.Beard = WrapOptional(Look.Beard + Dir, FWWLook::BeardNames().Num()); break;
	case RLookBeardCol: Look.BeardColour = Wrap(Look.BeardColour + Dir, FWWLook::HairColours().Num()); break;
	case RLookSlider:
		Look.Values[R.Arg] = FMath::Clamp(Look.Values[R.Arg] + 0.1f * Dir, Look.IsSigned(R.Arg) ? -1.f : 0.f, 1.f);
		break;
	case RSpinFibre: SpinFibre = Wrap(SpinFibre + Dir, FibreCount); break;
	case RSpinHanks: SpinHanks = FMath::Clamp(SpinHanks + Dir, 1, FMath::Max(1, Inv.Raw[SpinFibre])); break;
	case RSpinCare: case RWeaveCare: bCareful = !bCareful; break;
	case RSpinWeight: SpinWeight = Wrap(SpinWeight + Dir, 3); break;
	case RSpinBlend:
	{
		const int32 N = static_cast<int32>(Inv.Lots.size());
		for (int32 Step = 0; Step <= N; ++Step)
		{
			SpinBlend = WrapOptional(SpinBlend + Dir, N);
			if (SpinBlend < 0 || ReadyToSpin(Inv.Lots[SpinBlend])) { break; }
		}
		break;
	}
	case RSpinShare: SpinShare = FMath::Clamp(SpinShare + 0.1f * Dir, 0.1f, 0.9f); break;
	case RDyeYarn: DyeYarn = Wrap(DyeYarn + Dir, NY); DyeHanks = 1; break;
	case RDyeHanks: DyeHanks = FMath::Clamp(DyeHanks + Dir, 1, NY > 0 ? Inv.Yarns[DyeYarn].Hanks : 1); break;
	case RDyeA: DyeA = WrapOptional(DyeA + Dir, DyeCount); break;
	case RDyeB: DyeB = WrapOptional(DyeB + Dir, DyeCount); break;
	case RDyeAmtA: DyeAmtA = FMath::Clamp(DyeAmtA + 0.1f * Dir, 0.1f, 1.f); break;
	case RDyeAmtB: DyeAmtB = FMath::Clamp(DyeAmtB + 0.1f * Dir, 0.1f, 1.f); break;
	case RDyeMordant: DyeMordant = Wrap(DyeMordant + Dir, MordantCount); break;
	case RDyeTemp: DyeTemp = FMath::Clamp(DyeTemp + 5.f * Dir, 30.f, 100.f); break;
	case RWeaveWarp: WarpYarn = Wrap(WarpYarn + Dir, NY); break;
	case RWeaveWeft: WeftYarn = Wrap(WeftYarn + Dir, NY); break;
	case RWeaveHanks: WeaveHanks = FMath::Clamp(WeaveHanks + Dir, 1, 8); break;
	case RWeaveKind: WeaveKind = Wrap(WeaveKind + Dir, WeaveCount); break;
	case RWeaveDensity: WeaveDensity = Wrap(WeaveDensity + Dir, 3); break;
	case RWeaveMotif: WeaveMotif = NextMotif(WeaveMotif, Dir); break;
	case RWeaveFigure: FigureColour = Wrap(FigureColour + Dir, Palette().Num()); break;
	case RSewDesign: DesignSlot = WrapOptional(DesignSlot + Dir, static_cast<int32>(Designs.size())); break;
	case RSewPattern:
	{
		// Only patterns with a garment model can be made here.
		for (int32 Step = 0; Step < PatternCount; ++Step)
		{
			const int32 Next = Wrap(Design.Pattern + Dir * (Step + 1), PatternCount);
			if (!IsOwnPiece(Next) && UWWDresserComponent::GarmentMesh(Next))
			{
				ResetDesign(Next);
				break;
			}
		}
		break;
	}
	case RSewSimple: bSimple = !bSimple; if (bSimple) { DefaultParams(Design.Pattern, Design.Params); } break;
	case RSewParam: Design.Params[R.Arg] = FMath::Clamp(Design.Params[R.Arg] + 0.1f * Dir, 0.f, 1.f); break;
	case RSewFabric: SewFabric = Wrap(SewFabric + Dir, NF); break;
	case RSewLining: SewLining = WrapOptional(SewLining + Dir, NF); break;
	case RSewTrim: Design.Trim = Wrap(Design.Trim + Dir, 4); break;
	case RSewTrimCol: TrimColour = Wrap(TrimColour + Dir, Palette().Num()); break;
	case RSewEmMotif: EmMotif = NextMotif(EmMotif, Dir); break;
	case RSewEmPlace: EmPlacement = Wrap(EmPlacement + Dir, PlacementCount); break;
	case RSewEmThread: EmThread = Wrap(EmThread + Dir, ThreadCount); break;
	case RSewEmCol: EmColour = Wrap(EmColour + Dir, Palette().Num()); break;
	case RSewEnchant: Enchant = WrapOptional(Enchant + Dir, EnchantmentCount); break;
	case RShopTab: ShopTab = Wrap(ShopTab + Dir, 5); Row = 0; break;
	case RBoutLine:
		if (AWWTextileWorld* World = TextileWorld())
		{
			FShopLine& L = World->GetBoutique().Lines[R.Arg];
			L.BaseValue = FMath::Max(10, static_cast<int32>(L.BaseValue * (Dir > 0 ? 1.1f : 1.f / 1.1f)));
			L.Price = AskingPrice(L);
		}
		break;
	default:
		break;
	}
	if (Panel == EWWPanel::Looks && Dresser)
	{
		Dresser->ApplyLook(Look);
	}
	ClampSelections();
	PreviewChanged();
}

void UWWWardrobeComponent::Activate(const FWWPanelRow& R)
{
	AWWTextileWorld* World = TextileWorld();
	switch (R.Id)
	{
	case RWear:
		Wear(R.Arg, !IsWorn(R.Arg));
		break;
	case RSpinStart:
	{
		const FFibreDef& F = GFibres[SpinFibre];
		if (!Knows(F.Knowledge))
		{
			Say(FString::Printf(TEXT("You have never prepared %s. %s can teach you."), *FString(ANSI_TO_TCHAR(F.Name)).ToLower(), *AWWTextileWorld::ClothierName()));
		}
		else if (!StartLot(Inv, SpinFibre, SpinHanks))
		{
			Say(FString::Printf(TEXT("You have only %d hank%s of raw %s."), Inv.Raw[SpinFibre], Inv.Raw[SpinFibre] == 1 ? TEXT("") : TEXT("s"), *FString(ANSI_TO_TCHAR(F.Name)).ToLower()));
		}
		else
		{
			Say(FString::Printf(TEXT("You set out %d hank%s of %s to prepare."), SpinHanks, SpinHanks == 1 ? TEXT("") : TEXT("s"), *FString(ANSI_TO_TCHAR(F.Name)).ToLower()));
		}
		break;
	}
	case RSpinLot:
	{
		FFibreLot& L = Inv.Lots[R.Arg];
		const FFibreDef& F = GFibres[L.Fibre];
		if (!ReadyToSpin(L))
		{
			const int32 Step = NextStep(L);
			PrepareLot(Inv, R.Arg, Care());
			Practise(F.Knowledge);
			PassTime((bCareful ? 0.5f : 0.2f) * FMath::Max(1, L.Hanks / 2));
			Say(FString::Printf(TEXT("%s: done%s."), ANSI_TO_TCHAR(StepName(Step)), ReadyToSpin(L) ? TEXT(". It is ready to spin") : TEXT("")));
			break;
		}
		if (!Knows("Textile.Spin"))
		{
			Say(TEXT("You do not know how to spin."));
			break;
		}
		const bool bBlend = SpinBlend >= 0 && SpinBlend != R.Arg;
		if (bBlend && !Knows("Textile.Spin.Blend"))
		{
			Say(TEXT("Blending fibres is a skill you have not learned yet."));
			break;
		}
		const int32 Hanks = L.Hanks + (bBlend ? Inv.Lots[SpinBlend].Hanks : 0);
		if (SpinLot(Inv, R.Arg, bBlend ? SpinBlend : -1, SpinShare, SpinWeight, Care()))
		{
			Practise("Textile.Spin");
			if (bBlend) { Practise("Textile.Spin.Blend"); }
			PassTime((bCareful ? 1.f : 0.5f) * Hanks * 0.5f);
			SpinBlend = -1;
			Say(FString::Printf(TEXT("You spin %d hank%s of %s yarn."), Hanks, Hanks == 1 ? TEXT("") : TEXT("s"), GWeightWords[SpinWeight]));
		}
		break;
	}
	case RDyeGo:
	{
		FDyeBath Bath;
		if (DyeA >= 0) { Bath.Dye[0] = DyeA; Bath.Amount[0] = DyeAmtA; }
		if (DyeB >= 0) { Bath.Dye[1] = DyeB; Bath.Amount[1] = DyeAmtB; }
		Bath.Mordant = DyeMordant;
		Bath.Temperature = DyeTemp;
		if (DyeA < 0 && DyeB < 0) { Say(TEXT("Choose a dye first.")); break; }
		const std::string Block = DyeBlocker(Inv, Bath, DyeHanks);
		if (!Block.empty()) { Say(TEXT("You have ") + ToF(Block) + TEXT(".")); break; }
		// Dyes are learned at the vat: the first bath with a dye teaches it (unless it rests on something not yet understood).
		bool bCan = true;
		for (int32 D : { DyeA, DyeB }) { if (D >= 0) { bCan = bCan && KnowsOrTries(GDyes[D].Knowledge); } }
		if (DyeMordant != NoMordant) { bCan = bCan && KnowsOrTries("Textile.Dye.Mordants"); }
		if (DyeA >= 0 && DyeB >= 0) { bCan = bCan && KnowsOrTries("Textile.Dye.Mixing"); }
		if (!bCan) { break; }
		if (WWTextiles::DyeHanks(Inv, DyeYarn, DyeHanks, Bath))
		{
			for (int32 D : { DyeA, DyeB }) { if (D >= 0) { Practise(GDyes[D].Knowledge); } }
			if (DyeMordant != NoMordant) { Practise("Textile.Dye.Mordants"); }
			const FString Recipe = ToF(RecipeText(Bath));
			if (!Recipes.Contains(Recipe)) { Recipes.Add(Recipe); }
			PassTime(1.f);
			Say(TEXT("Out of the vat: ") + Recipe + TEXT(". Written in your recipe book."), 6.f);
			ClampSelections();
		}
		break;
	}
	case RWeaveGo:
	{
		const FWeaveDef& W = GWeaves[WeaveKind];
		if (!Knows(W.Knowledge)) { Say(FString::Printf(TEXT("You do not know how to weave %s."), *FString(ANSI_TO_TCHAR(W.Name)).ToLower())); break; }
		FFabric Preview;
		const bool bOk = GetClothPreview(Preview);
		if (bOk && WeaveBolt(Inv, WarpYarn, WeftYarn, WeaveHanks, WeaveKind, WeaveDensity, WeaveMotif, Palette()[Wrap(FigureColour, Palette().Num())].Colour, Care()))
		{
			Practise(W.Knowledge);
			PassTime(FMath::Min(10.f, W.Hours * Preview.Metres * WeaveHanks * 0.3f * (bCareful ? 1.f : 0.6f)));
			Say(FString::Printf(TEXT("You weave %s."), *Describe(Inv.Fabrics.back())), 5.f);
			SewFabric = static_cast<int32>(Inv.Fabrics.size()) - 1;
			ClampSelections();
		}
		else
		{
			Say(TEXT("There is not enough yarn on the loom for that."));
		}
		break;
	}
	case RSewDesign:
		if (DesignSlot >= 0)
		{
			const FGarment& D = Designs[DesignSlot];
			Design = D;
			Design.Embroidery.clear();
			Design.Enchantments = 0;
			EmMotif = D.Embroidery.empty() ? -1 : D.Embroidery[0].Motif;
			if (!D.Embroidery.empty()) { EmPlacement = D.Embroidery[0].Placement; EmThread = D.Embroidery[0].Thread; }
			Enchant = D.Enchantments ? EnchantIndex(D.Enchantments & (~D.Enchantments + 1)) : -1;
			Say(TEXT("Design laid out on the table: ") + ToF(D.Name));
		}
		break;
	case RSewPattern:
	{
		const FPatternDef& P = GPatterns[Design.Pattern];
		if (!Knows(P.Knowledge))
		{
			bool bOwn = false;
			for (const FGarment& G : Inv.Garments) { bOwn = bOwn || TeachesPattern(G, Design.Pattern); }
			if (bOwn)
			{
				// Taking a garment's seams apart in the mind: how each piece was cut and joined.
				Knowledge->Learn(FName(ANSI_TO_TCHAR(P.Knowledge)), WWKnowledge::Observation);
				PassTime(1.f);
			}
			else
			{
				Say(FString::Printf(TEXT("You do not know how this is cut. %s teaches it, or study one you own."), *AWWTextileWorld::ClothierName()));
			}
		}
		break;
	}
	case RSewDraw:
		Panel = EWWPanel::Motif;
		if (!GetMotif(EmMotif, EditMotif)) { EditMotif = FMotif(); }
		CurX = CurY = 8;
		break;
	case RSewSave:
	{
		FGarment D = DesignPreview();
		D.Name = ToS(FString::Printf(TEXT("%s %s"), *ColourWord(FabricProps(D.Main).Colour), *FString(ANSI_TO_TCHAR(GPatterns[D.Pattern].Name)).ToLower()));
		D.Name[0] = static_cast<char>(toupper(D.Name[0]));
		D.Maker = "you";
		D.Design = D.Name + " #" + std::to_string(Designs.size() + 1);
		Designs.push_back(D);
		DesignSlot = static_cast<int32>(Designs.size()) - 1;
		if (Knowledge) { Knowledge->Learn(TEXT("Textile.Design"), WWKnowledge::Practice); Practise("Textile.Design"); }
		Say(TEXT("Design saved: ") + ToF(D.Name));
		break;
	}
	case RSewGo:
	{
		const FPatternDef& P = GPatterns[Design.Pattern];
		if (!Knows(P.Knowledge)) { Say(TEXT("You do not know this pattern yet.")); break; }
		for (int32 B = 0; B < TechniqueCount; ++B)
		{
			if ((P.Techniques & (1u << B)) && !Knows(TechniqueTopic(B)))
			{
				Say(FString::Printf(TEXT("You have not learned %s yet."), *UWWKnowledgeComponent::TopicTitle(FName(ANSI_TO_TCHAR(TechniqueTopic(B)))).ToLower()));
				return;
			}
		}
		FGarment D = DesignPreview();
		D.Enchantments = 0;
		if (!D.Embroidery.empty() && !Knows("Textile.Embroidery")) { Say(TEXT("You have not learned embroidery yet.")); break; }
		if (D.bLined && !Knows("Textile.Sew.Lining")) { Say(TEXT("You have not learned how to line a garment yet.")); break; }
		const int64 ThreadBits = D.Embroidery.empty() ? 0 : ThreadCost(D.Embroidery[0].Thread) * (D.Embroidery[0].Placement == AtAllOver ? 4 : 1);
		if (Inv.Coins < ThreadBits) { Say(TEXT("You cannot afford the thread for that embroidery.")); break; }
		uint32 Spell = 0;
		if (Enchant >= 0)
		{
			const FEnchantmentDef& E = GEnchantments[Enchant];
			const std::string Block = EnchantBlocker(DesignPreview(), 1u << Enchant);
			AWWWizardCharacter* Caster = Cast<AWWWizardCharacter>(GetOwner());
			if (!Knows(E.Knowledge)) { Say(FString::Printf(TEXT("You do not know the %s enchantment."), *FString(ANSI_TO_TCHAR(E.Name)).ToLower())); break; }
			if (!Block.empty()) { Say(TEXT("The enchantment will not take: ") + ToF(Block)); break; }
			if (!Caster || !Caster->GetSpellbook()->ConsumeMana(40.f)) { Say(TEXT("You need 40 mana to weave the enchantment into it.")); break; }
			Spell = 1u << Enchant;
		}
		D.Name = ToS(FString::Printf(TEXT("%s %s"), *ColourWord(FabricProps(D.Main).Colour), *FString(ANSI_TO_TCHAR(P.Name)).ToLower()));
		D.Name[0] = static_cast<char>(toupper(D.Name[0]));
		D.Maker = "you";
		if (DesignSlot >= 0) { D.Design = Designs[DesignSlot].Design; }
		if (!SewFromInventory(Inv, D, P.bLeather ? -1 : SewFabric, P.bLeather ? -1 : (D.bLined ? SewLining : -1), Care()))
		{
			Say(P.bLeather ? TEXT("You need more hides for that.") : TEXT("There is not enough cloth for that. Shorten it, or use a bigger bolt."));
			break;
		}
		Inv.Coins -= ThreadBits;
		Inv.Garments.back().Enchantments = Spell;
		Practise(P.Knowledge);
		for (int32 B = 0; B < TechniqueCount; ++B) { if (P.Techniques & (1u << B)) { Practise(TechniqueTopic(B)); } }
		if (!D.Embroidery.empty()) { Practise("Textile.Embroidery"); }
		PassTime(P.Hours * (bCareful ? 0.5f : 0.3f));
		Say(FString::Printf(TEXT("You finish the %s. [I] wardrobe to wear it."), *ToF(Inv.Garments.back().Name).ToLower()), 6.f);
		ClampSelections();
		break;
	}
	case RShopBuy:
	{
		if (!World) { break; }
		FShop& Shop = World->GetTown();
		const FShopLine L = Shop.Lines[R.Arg];
		int32 Paid = 0;
		if (!Buy(Shop, R.Arg, Inv.Coins, &Paid))
		{
			Say(L.Stock <= 0 ? TEXT("Sold out. The tailors will make more.") : TEXT("You cannot afford that."));
			break;
		}
		switch (L.Kind)
		{
		case WWShopKind::Garment: Inv.Garments.push_back(L.Item); break;
		case WWShopKind::Fibre: Inv.Raw[L.Index] += 1; break;
		case WWShopKind::Dye: Inv.Dyes[L.Index] += 1; break;
		case WWShopKind::Mordant: Inv.Mordants[L.Index] += 1; break;
		case WWShopKind::Hide: Inv.Hides += 1; break;
		default: Inv.Fabrics.push_back(L.Item.Main); break;
		}
		Say(FString::Printf(TEXT("Bought %s for %s."), *ToF(L.Item.Name), *Money(Paid)));
		if (Knowledge) { Knowledge->Learn(TEXT("Textile.Trade"), WWKnowledge::Observation); }
		World->RefreshFigures();
		break;
	}
	case RShopSell:
	{
		if (!World) { break; }
		const int32 Price = SellGarment(World->GetTown(), Inv.Garments[R.Arg], Inv.Coins);
		if (Price > 0)
		{
			Say(FString::Printf(TEXT("%s pays you %s for the %s."), *AWWTextileWorld::ClothierName(), *Money(Price), *ToF(Inv.Garments[R.Arg].Name).ToLower()));
			RemoveGarment(R.Arg);
			Practise("Textile.Trade");
		}
		else
		{
			Say(TEXT("\"I have no room for another of those just now.\""));
		}
		break;
	}
	case RShopLesson:
	{
		TArray<FString> Ids;
		TArray<int32> Prices;
		Lessons(Ids, Prices);
		const FName Id(*Ids[R.Arg]);
		if (Knowledge->Knows(Id)) { Say(TEXT("You already understand that.")); break; }
		if (Inv.Coins < Prices[R.Arg]) { Say(TEXT("You cannot afford the lesson.")); break; }
		if (Knowledge->Learn(Id, WWKnowledge::Instruction))
		{
			Inv.Coins -= Prices[R.Arg];
			if (World) { World->GetTown().Money += Prices[R.Arg]; }
			PassTime(1.f);
		}
		break;
	}
	case RShopBook:
	{
		UWWSatchelComponent* Satchel = GetOwner() ? GetOwner()->FindComponentByClass<UWWSatchelComponent>() : nullptr;
		if (!Satchel || R.Arg < 0 || R.Arg >= UE_ARRAY_COUNT(GShopBooks)) { break; }
		const TPair<const TCHAR*, int32>& Book = GShopBooks[R.Arg];
		if (Satchel->Count(Book.Key) > 0) { Say(TEXT("You already have that one.")); break; }
		if (Inv.Coins < Book.Value) { Say(TEXT("You cannot afford the book.")); break; }
		if (Satchel->AddItem(Book.Key))
		{
			Inv.Coins -= Book.Value;
			if (World) { World->GetTown().Money += Book.Value; }
			Say(FString::Printf(TEXT("\"%s. Mind the spine.\" It is in your satchel (U)."), *UWWSatchelComponent::ItemName(Book.Key)));
		}
		break;
	}
	case RShopCommission:
	{
		if (!World) { break; }
		const FGarment& D = Designs[R.Arg];
		const int32 Price = static_cast<int32>(GarmentProps(D).Value * 1.4f);
		if (Inv.Coins < Price) { Say(TEXT("You cannot afford that commission.")); break; }
		Inv.Coins -= Price;
		World->GetTown().Money += Price;
		FGarment Made = D;
		Made.Maker = ToS(AWWTextileWorld::ClothierName());
		Made.Quality = 0.9f;
		World->Commission(Made, GPatterns[D.Pattern].Hours * 0.75f);
		Say(FString::Printf(TEXT("\"Come back in %.0f hours and it will be ready.\""), GPatterns[D.Pattern].Hours * 0.75f));
		break;
	}
	case RBoutTill:
		if (World)
		{
			Inv.Coins += World->GetBoutique().Money;
			Say(FString::Printf(TEXT("You take %s from the till."), *Money(World->GetBoutique().Money)));
			World->GetBoutique().Money = 0;
		}
		break;
	case RBoutStock:
		if (World)
		{
			FShop& Shop = World->GetBoutique();
			const FGarment G = Inv.Garments[R.Arg];
			bool bAdded = false;
			for (FShopLine& L : Shop.Lines)
			{
				if (L.Kind == WWShopKind::Garment && GarmentToText(L.Item) == GarmentToText(G)) { ++L.Stock; L.Target = L.Stock; bAdded = true; break; }
			}
			if (!bAdded)
			{
				FShopLine L = MakeGarmentLine(G, 1, 1);
				L.bPlayerMade = true;
				L.BaseValue = static_cast<int32>(L.BaseValue * 1.2f);
				L.Price = AskingPrice(L);
				Shop.Lines.push_back(L);
			}
			RemoveGarment(R.Arg);
			Practise("Textile.Boutique");
			World->RefreshFigures();
		}
		break;
	case RBoutLine:
		if (World)
		{
			FShopLine& L = World->GetBoutique().Lines[R.Arg];
			if (L.Stock > 0)
			{
				--L.Stock;
				Inv.Garments.push_back(L.Item);
				World->RefreshFigures();
			}
		}
		break;
	default:
		Adjust(R, 1);
		return;
	}
	ClampSelections();
	PreviewChanged();
}

void UWWWardrobeComponent::HandleMotifInput(APlayerController* PC)
{
	if (PC->WasInputKeyJustPressed(EKeys::Left)) { CurX = (CurX + 15) % 16; }
	if (PC->WasInputKeyJustPressed(EKeys::Right)) { CurX = (CurX + 1) % 16; }
	if (PC->WasInputKeyJustPressed(EKeys::Up)) { CurY = (CurY + 15) % 16; }
	if (PC->WasInputKeyJustPressed(EKeys::Down)) { CurY = (CurY + 1) % 16; }
	if (PC->WasInputKeyJustPressed(EKeys::Enter)) { EditMotif.Set(CurX, CurY, !EditMotif.Get(CurX, CurY)); }
	if (PC->WasInputKeyJustPressed(EKeys::Delete)) { EditMotif = FMotif(); }
	if (PC->WasInputKeyJustPressed(EKeys::Tab))
	{
		if (EditMotif.Count() == 0)
		{
			Say(TEXT("Stitch something first."));
			return;
		}
		EditMotif.Name = "Motif " + std::to_string(Motifs.size() + 1);
		Motifs.push_back(EditMotif);
		EmMotif = 100 + static_cast<int32>(Motifs.size()) - 1;
		if (Knowledge) { Knowledge->Learn(TEXT("Textile.Design"), WWKnowledge::Practice); }
		Say(FString::Printf(TEXT("%s kept, and chosen for the embroidery."), *ToF(EditMotif.Name)));
		Panel = EWWPanel::Sew;
		Row = 0;
		PreviewChanged();
		return;
	}
	if (PC->WasInputKeyJustPressed(EKeys::BackSpace))
	{
		Panel = EWWPanel::Sew;
		Row = 0;
	}
}

bool UWWWardrobeComponent::HandleInput(APlayerController* PC)
{
	if (Panel == EWWPanel::None || !PC)
	{
		return false;
	}
	if (Panel == EWWPanel::Motif)
	{
		HandleMotifInput(PC);
		return true;
	}
	if (PC->WasInputKeyJustPressed(EKeys::BackSpace) || (Station.IsValid() && PC->WasInputKeyJustPressed(EKeys::R)))
	{
		ClosePanel();
		return true;
	}
	// A station's panel closes when the wizard walks away from it.
	if (Station.IsValid() && FVector::Dist(Station->GetActorLocation(), GetOwner()->GetActorLocation()) > 800.f)
	{
		ClosePanel();
		return true;
	}
	if (Panel != EWWPanel::Shop && Panel != EWWPanel::Boutique && !Station.IsValid() && (Panel == EWWPanel::Spin || Panel == EWWPanel::Dye || Panel == EWWPanel::Weave || Panel == EWWPanel::Sew))
	{
		ClosePanel();
		return true;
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
		PreviewChanged();
	};
	if (!Rows[Row].bSelectable) { Move(1); }
	if (PC->WasInputKeyJustPressed(EKeys::Up)) { Move(-1); }
	if (PC->WasInputKeyJustPressed(EKeys::Down)) { Move(1); }
	if (PC->WasInputKeyJustPressed(EKeys::PageDown)) { for (int32 I = 0; I < 8; ++I) { Move(1); } }
	if (PC->WasInputKeyJustPressed(EKeys::PageUp)) { for (int32 I = 0; I < 8; ++I) { Move(-1); } }
	const FWWPanelRow Selected = Rows[Row];
	if (PC->WasInputKeyJustPressed(EKeys::Left)) { Adjust(Selected, -1); }
	if (PC->WasInputKeyJustPressed(EKeys::Right)) { Adjust(Selected, 1); }
	if (PC->WasInputKeyJustPressed(EKeys::Enter)) { Activate(Selected); }
	return true;
}

void UWWWardrobeComponent::GiveSampleMaterials()
{
	Inv.Raw[Wool] += 6;
	Inv.Raw[Flax] += 2;
	for (int32 Fibre : { static_cast<int32>(Wool), static_cast<int32>(Wool) })
	{
		if (StartLot(Inv, Fibre, 2))
		{
			const int32 Lot = static_cast<int32>(Inv.Lots.size()) - 1;
			while (!ReadyToSpin(Inv.Lots[Lot])) { PrepareLot(Inv, Lot, 1.f); }
			SpinLot(Inv, Lot, -1, 0.f, 1, 1.f);
		}
	}
	if (!Inv.Yarns.empty() && Inv.Yarns[0].Hanks >= 2)
	{
		FDyeBath Bath;
		Bath.Dye[0] = Woad;
		Bath.Amount[0] = 1.f;
		Bath.Mordant = Alum;
		Inv.Dyes[Woad] += 2;
		Inv.Mordants[Alum] += 2;
		WWTextiles::DyeHanks(Inv, 0, Inv.Yarns[0].Hanks / 2, Bath);
		WarpYarn = 0;
		WeftYarn = static_cast<int32>(Inv.Yarns.size()) - 1;
	}
	Inv.Fabrics.push_back(PlainCloth(Wool, Twill, FColour{ 0.05f, 0.09f, 0.035f }, 6.f));
	Inv.Fabrics.push_back(PlainCloth(Silk, Satin, FColour{ 0.30f, 0.03f, 0.05f }, 4.f));
	WeaveKind = PlainWeave;
	ClampSelections();
}
