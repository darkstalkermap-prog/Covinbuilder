// Arcane Realms: The Worldweaver
#include "Textiles/WWTextileWorld.h"

#include "Building/WWBuildPiece.h"
#include "EngineUtils.h"
#include "Game/WWGameMode.h"
#include "Save/WWSaveGame.h"
#include "Textiles/WWFigure.h"
#include "World/WWEnvironment.h"

using namespace WWTextiles;

namespace
{
	const FName GMannequin(TEXT("Mannequin"));
	const FName GCounter(TEXT("MerchantCounter"));
	const FName GBoutiqueCounter(TEXT("BoutiqueCounter"));

	FString ToF(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
	std::string ToS(const FString& S) { return std::string(TCHAR_TO_UTF8(*S)); }

	FColour C(float R, float G, float B) { return FColour{ R, G, B }; }

	// Colours of the town's cloth (linear reflectance).
	const FColour Navy = C(0.020f, 0.028f, 0.105f);
	const FColour Maroon = C(0.20f, 0.025f, 0.04f);
	const FColour Forest = C(0.025f, 0.075f, 0.03f);
	const FColour Burgundy = C(0.17f, 0.018f, 0.035f);
	const FColour Ash = C(0.22f, 0.22f, 0.21f);
	const FColour Ivory = C(0.72f, 0.67f, 0.55f);
	const FColour Plum = C(0.11f, 0.025f, 0.10f);
	const FColour Violet = C(0.12f, 0.035f, 0.26f);
	const FColour Ember = C(0.65f, 0.17f, 0.025f);
	const FColour EmberDeep = C(0.28f, 0.025f, 0.02f);
	const FColour Night = C(0.008f, 0.008f, 0.012f);
	const FColour WalnutBrown = C(0.075f, 0.045f, 0.025f);
	const FColour Linen = C(0.70f, 0.64f, 0.50f);
	const FColour Gold = C(0.80f, 0.58f, 0.20f);
	const FColour Silver = C(0.72f, 0.74f, 0.78f);

	FGarment Make(int32 Pattern, const FFabric& Cloth, const char* Name)
	{
		return ReadyMade(Pattern, Cloth, Name, "Tamsin Weft");
	}

	FEmbroidery Stitch(int32 Motif, int32 Placement, int32 Thread, const FColour& Colour, float Scale = 1.f)
	{
		FEmbroidery E;
		E.Motif = Motif;
		E.Placement = Placement;
		E.Thread = Thread;
		E.Colour = Colour;
		E.Scale = Scale;
		return E;
	}

	FShopLine Supply(int32 Kind, int32 Index, const char* Name, int32 Price, int32 Target)
	{
		FShopLine L;
		L.Kind = Kind;
		L.Index = Index;
		L.Item.Name = Name;
		L.BaseValue = Price;
		L.Target = Target;
		L.Stock = Target;
		L.Price = AskingPrice(L);
		return L;
	}

	FShopLine Bolt(const FFabric& Cloth, const char* Name)
	{
		FShopLine L;
		L.Kind = WWShopKind::Cloth;
		L.Item.Main = Cloth;
		L.Item.Name = Name;
		const float Fibre = static_cast<float>(GFibres[Cloth.Warp.Fibre].Price);
		L.BaseValue = static_cast<int32>(Cloth.Metres * (Fibre * 1.2f + GWeaves[Cloth.Weave].Hours * 30.f));
		L.Target = 3;
		L.Stock = 3;
		L.Price = AskingPrice(L);
		return L;
	}
}

AWWTextileWorld::AWWTextileWorld()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AWWTextileWorld::Reset(uint32 Seed)
{
	Town = FShop();
	Town.Seed = Seed ? Seed : 1u;
	Town.Money = 40000;
	Town.Taste.Hue = 230.f;
	Town.Taste.Brightness = 0.4f;
	Town.Taste.Warmth = 0.6f;
	Town.Taste.Ornament = 0.55f;
	Town.Taste.Wealth = 0.5f;
	Town.Taste.Novelty = 0.4f;

	// The clothier's own designs. The first lines are the window displays, in pairs (see DisplaySets).
	auto Add = [this](const FGarment& G, int32 Stock) { Town.Lines.push_back(MakeGarmentLine(G, Stock, Stock)); };

	FFabric NavyTwill = PlainCloth(Wool, Twill, Navy, 6.f);
	FGarment Robe = Make(CeremonialRobe, NavyTwill, "Navy ceremonial robe");
	Robe.bLined = true;
	Robe.Lining = PlainCloth(Silk, Satin, Maroon, 4.f);
	Robe.Trim = 3;
	Robe.TrimColour = Gold;
	Robe.Embroidery.push_back(Stitch(MotifStars, AtHem, GoldThread, Gold));
	Add(Robe, 2);                                                                     // 0

	FGarment StarHat = Make(PointedHat, PlainCloth(Wool, PlainWeave, Navy, 2.f), "Starry pointed hat");
	StarHat.Embroidery.push_back(Stitch(MotifStars, AtAllOver, SilverThread, Silver, 1.2f));
	StarHat.Params[0] = 0.75f;
	Add(StarHat, 3);                                                                  // 1

	FGarment Gown = Make(Dress, PlainCloth(Wool, Twill, Burgundy, 6.f), "Burgundy long gown");
	Gown.Trim = 2;
	Gown.TrimColour = Gold;
	Add(Gown, 2);                                                                     // 2

	FGarment GreenCloak = Make(Cloak, PlainCloth(Silk, Satin, Forest, 6.f), "Forest velvet cloak");
	GreenCloak.Embroidery.push_back(Stitch(MotifVines, AtHem, GoldThread, Gold));
	GreenCloak.Params[0] = 1.f;
	Add(GreenCloak, 2);                                                               // 3

	FFabric Starcloth = PlainCloth(Silk, Jacquard, Night, 6.f);
	Starcloth.Motif = MotifStars;
	Starcloth.Figure = Gold;
	Starcloth.bMetallicFigure = true;
	FGarment Celestial = Make(CeremonialRobe, Starcloth, "Celestial star robe");
	Celestial.Params[1] = 0.9f;
	Add(Celestial, 1);                                                                // 4

	FGarment Witch = Make(WideBrimHat, PlainCloth(Wool, PlainWeave, Burgundy, 2.f), "Burgundy wide-brimmed hat");
	Witch.Params[1] = 0.85f;
	Add(Witch, 2);                                                                    // 5

	FGarment WhiteCoat = Make(CeremonialRobe, PlainCloth(Wool, Twill, Ivory, 6.f), "White bell-sleeved coat");
	WhiteCoat.Params[1] = 1.f;
	WhiteCoat.Params[4] = 0.6f;
	WhiteCoat.Trim = 1;
	WhiteCoat.TrimColour = Violet;
	Add(WhiteCoat, 2);                                                                // 6

	FGarment VioletHat = Make(PointedHat, PlainCloth(Wool, PlainWeave, Violet, 2.f), "Violet pointed hat");
	VioletHat.Params[2] = 0.7f;
	Add(VioletHat, 2);                                                                // 7

	FFabric Ombre = PlainCloth(Wool, Twill, Ember, 6.f);
	Ombre.Warp.Colour2 = Ombre.Weft.Colour2 = EmberDeep;
	Ombre.Warp.Effects = Ombre.Weft.Effects = Variegated;
	Add(Make(CeremonialRobe, Ombre, "Ember ombre robe"), 1);                          // 8

	FGarment GreyRobe = Make(CeremonialRobe, PlainCloth(Wool, PlainWeave, Ash, 6.f), "Grey bell-sleeved robe");
	GreyRobe.Params[1] = 1.f;
	Add(GreyRobe, 2);                                                                 // 9

	FGarment RedCloak = Make(Cloak, PlainCloth(Wool, Twill, Burgundy, 6.f), "Burgundy cloak");
	RedCloak.Trim = 3;
	RedCloak.TrimColour = Gold;
	Add(RedCloak, 2);                                                                 // 10

	Add(Make(TravelRobe, PlainCloth(Wool, Twill, Ash, 5.f), "Grey travelling robe"), 3);  // 11
	Add(Make(Tunic, PlainCloth(Flax, PlainWeave, Linen, 4.f), "Linen tunic"), 4);        // 12
	Add(Make(Trousers, PlainCloth(Wool, Twill, WalnutBrown, 3.f), "Walnut-brown trousers"), 4); // 13
	FGarment Vest = Make(Waistcoat, PlainCloth(Wool, Twill, Plum, 2.f), "Plum waistcoat");
	Vest.Fastener = 1;
	Add(Vest, 2);                                                                     // 14
	FFabric Hide = PlainCloth(Wool, PlainWeave, C(0.09f, 0.05f, 0.025f), 1.f);
	Hide.Density = EDensity::Dense;
	Add(Make(Boots, Hide, "Leather boots"), 3);                                       // 15
	Add(Make(Belt, Hide, "Leather belt"), 4);                                         // 16

	// Supplies.
	const int32 RawFibres[] = { Wool, Flax, Cotton, Hemp, Alpaca, Silk, Moonpetal };
	for (int32 F : RawFibres)
	{
		Town.Lines.push_back(Supply(WWShopKind::Fibre, F, GFibres[F].Name, GFibres[F].Price, GFibres[F].Magic > 0.5f ? 2 : 8));
	}
	for (int32 D = 0; D < DyeCount; ++D)
	{
		Town.Lines.push_back(Supply(WWShopKind::Dye, D, GDyes[D].Name, GDyes[D].Price, GDyes[D].Effects ? 2 : 6));
	}
	const int32 MordantPrices[MordantCount] = { 0, 30, 20, 60, 120 };
	for (int32 M = Alum; M < MordantCount; ++M)
	{
		Town.Lines.push_back(Supply(WWShopKind::Mordant, M, MordantName(M), MordantPrices[M], 6));
	}
	Town.Lines.push_back(Supply(WWShopKind::Hide, 0, "Tanned hide", 150, 6));
	Town.Lines.push_back(Bolt(PlainCloth(Wool, Twill, Navy, 3.f), "Navy wool twill, 3 m"));
	Town.Lines.push_back(Bolt(PlainCloth(Wool, Twill, Forest, 3.f), "Forest-green wool twill, 3 m"));
	Town.Lines.push_back(Bolt(PlainCloth(Wool, PlainWeave, Burgundy, 3.f), "Burgundy wool, 3 m"));
	Town.Lines.push_back(Bolt(PlainCloth(Flax, PlainWeave, Linen, 3.f), "Natural linen, 3 m"));
	Town.Lines.push_back(Bolt(PlainCloth(Silk, Satin, Ivory, 3.f), "Ivory silk satin, 3 m"));
	Town.Lines.push_back(Bolt(PlainCloth(Silk, Satin, Night, 3.f), "Night-black silk satin, 3 m"));

	DisplaySets = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 8 }, { 9, 10 }, { 11 } };

	Boutique = FShop();
	Boutique.Money = 0;
	Boutique.TailorHours = 0.f;
	Boutique.Seed = Town.Seed * 7u + 3u;
	Boutique.Taste = Town.Taste;
	Boutique.Taste.Novelty = 0.65f;
	Commissions.clear();
	Hours = 0.0;
	LastClock = -1.f;
	RefreshFigures();
}

void AWWTextileWorld::Capture(UWWSaveGame* Save) const
{
	Save->bHasTextiles = true;
	Save->TextileShop = ToF(ShopToText(Town));
	Save->TextileBoutique = ToF(ShopToText(Boutique));
	Save->TextileHours = Hours;
	Save->TextileCommissions.Reset();
	Save->TextileCommissionReady.Reset();
	for (const FCommission& Order : Commissions)
	{
		Save->TextileCommissions.Add(ToF(GarmentToText(Order.Garment)));
		Save->TextileCommissionReady.Add(Order.ReadyAt);
	}
}

bool AWWTextileWorld::Restore(const UWWSaveGame* Save)
{
	Reset(static_cast<uint32>(Save->Seed));
	if (!Save->bHasTextiles)
	{
		return false;
	}
	FShop Shop;
	if (ShopFromText(ToS(Save->TextileShop), Shop))
	{
		Town = Shop;
	}
	if (ShopFromText(ToS(Save->TextileBoutique), Shop))
	{
		Boutique = Shop;
	}
	Hours = Save->TextileHours;
	for (int32 I = 0; I < Save->TextileCommissions.Num(); ++I)
	{
		FCommission Order;
		if (GarmentFromText(ToS(Save->TextileCommissions[I]), Order.Garment))
		{
			Order.ReadyAt = Save->TextileCommissionReady.IsValidIndex(I) ? Save->TextileCommissionReady[I] : Hours;
			Commissions.push_back(Order);
		}
	}
	RefreshFigures();
	return true;
}

void AWWTextileWorld::Commission(const FGarment& Garment, float HoursToMake)
{
	FCommission Order;
	Order.Garment = Garment;
	Order.ReadyAt = Hours + HoursToMake;
	Commissions.push_back(Order);
}

void AWWTextileWorld::CollectReady(std::vector<FGarment>& Out)
{
	for (int32 I = static_cast<int32>(Commissions.size()) - 1; I >= 0; --I)
	{
		if (Commissions[I].ReadyAt <= Hours)
		{
			Out.push_back(Commissions[I].Garment);
			Commissions.erase(Commissions.begin() + I);
		}
	}
}

float AWWTextileWorld::HoursUntilNextReady() const
{
	double Best = 1e9;
	for (const FCommission& Order : Commissions)
	{
		Best = FMath::Min(Best, Order.ReadyAt - Hours);
	}
	return static_cast<float>(FMath::Max(0.0, Best));
}

void AWWTextileWorld::Restock(FShop& Shop)
{
	for (FShopLine& L : Shop.Lines)
	{
		if (L.Kind != WWShopKind::Garment)
		{
			L.Stock = FMath::Max(L.Stock, L.Target);
			L.Price = AskingPrice(L);
		}
	}
}

void AWWTextileWorld::StepDay()
{
	StepShopDay(Town, 10);
	Restock(Town);
	const int64 TillBefore = Boutique.Money;
	int32 StockBefore = 0;
	for (const FShopLine& L : Boutique.Lines) { StockBefore += L.Kind == WWShopKind::Garment ? L.Stock : 0; }
	if (StockBefore > 0)
	{
		StepShopDay(Boutique, 6);
		int32 StockAfter = 0;
		for (const FShopLine& L : Boutique.Lines) { StockAfter += L.Kind == WWShopKind::Garment ? L.Stock : 0; }
		if (StockAfter < StockBefore)
		{
			if (AWWGameMode* Mode = AWWGameMode::Get(this))
			{
				Mode->ShowMessage(FString::Printf(TEXT("A new day: your boutique sold %d garment%s (%lld bits taken)."), StockBefore - StockAfter,
					StockBefore - StockAfter == 1 ? TEXT("") : TEXT("s"), static_cast<long long>(Boutique.Money - TillBefore)), 6.f);
			}
		}
	}
	FigureOutfitsDirty = true;
}

void AWWTextileWorld::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AWWGameMode* Mode = AWWGameMode::Get(this);
	const AWWEnvironment* Env = Mode ? Mode->GetEnvironment() : nullptr;
	if (Env)
	{
		const float Clock = Env->GetTimeOfDay();
		if (LastClock >= 0.f)
		{
			float Delta = Clock - LastClock;
			if (Delta < -12.f) { Delta += 24.f; }
			if (Delta > 0.f && Delta < 24.f)
			{
				const int64 DayBefore = static_cast<int64>(FMath::FloorToDouble(Hours / 24.0));
				Hours += Delta;
				const int64 DayAfter = static_cast<int64>(FMath::FloorToDouble(Hours / 24.0));
				for (int64 D = DayBefore; D < DayAfter && D < DayBefore + 7; ++D)
				{
					StepDay();
				}
			}
		}
		LastClock = Clock;
	}

	NextFigureSync -= DeltaSeconds;
	if (NextFigureSync <= 0.f)
	{
		NextFigureSync = 1.f;
		SyncFigures();
	}
}

void AWWTextileWorld::OutfitFor(const AWWBuildPiece* Stand, int32 StandIndex, TArray<FGarment>& Out) const
{
	// A stand near the player's own counter shows the boutique's wares.
	for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
	{
		if (!It->IsGhost() && It->GetDefId() == GBoutiqueCounter && FVector::Dist(It->GetActorLocation(), Stand->GetActorLocation()) < 1500.f)
		{
			TArray<int32> InStock;
			for (int32 I = 0; I < static_cast<int32>(Boutique.Lines.size()); ++I)
			{
				if (Boutique.Lines[I].Kind == WWShopKind::Garment && Boutique.Lines[I].Stock > 0) { InStock.Add(I); }
			}
			if (InStock.Num() > 0)
			{
				Out.Add(Boutique.Lines[InStock[StandIndex % InStock.Num()]].Item);
			}
			return;
		}
	}
	if (DisplaySets.empty())
	{
		return;
	}
	// The window display changes with the days.
	const int32 Day = static_cast<int32>(Hours / 24.0);
	const std::vector<int32>& Set = DisplaySets[(StandIndex + Day) % DisplaySets.size()];
	for (int32 Line : Set)
	{
		if (Line >= 0 && Line < static_cast<int32>(Town.Lines.size()))
		{
			Out.Add(Town.Lines[Line].Item);
		}
	}
}

void AWWTextileWorld::SyncFigures()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// Drop figures whose stand or counter is gone.
	for (int32 I = Links.Num() - 1; I >= 0; --I)
	{
		if (!Links[I].Piece.IsValid() || !Links[I].Figure.IsValid())
		{
			if (Links[I].Figure.IsValid()) { Links[I].Figure->Destroy(); }
			Links.RemoveAt(I);
		}
	}
	int32 StandIndex = 0;
	for (TActorIterator<AWWBuildPiece> It(World); It; ++It)
	{
		AWWBuildPiece* Piece = *It;
		const FName Id = Piece->GetDefId();
		const bool bStand = Id == GMannequin;
		if (Piece->IsGhost() || !(bStand || Id == GCounter))
		{
			continue;
		}
		FFigureLink* Link = Links.FindByPredicate([Piece](const FFigureLink& L) { return L.Piece.Get() == Piece; });
		const FTransform T = Piece->GetActorTransform();
		// Stands: the form on top of the base. Counters: the clothier behind, facing the customer.
		const FVector Local = bStand ? FVector(0.f, 0.f, 12.f) : FVector(0.f, -62.f, 0.f);
		const FVector Location = T.TransformPosition(Local);
		const FRotator Rotation(0.f, T.Rotator().Yaw + 90.f, 0.f);
		if (!Link)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AWWFigure* Figure = World->SpawnActor<AWWFigure>(Location, Rotation, Params);
			if (!Figure)
			{
				continue;
			}
			FWWLook Look;
			if (bStand)
			{
				Look.Values[0] = 0.4f;
				Figure->Setup(true, Look);
			}
			else
			{
				// Tamsin Weft, clothier: older, grey braid, weathered, bright blue eyes.
				Look.Skin = 2;
				Look.Eyes = 5;
				Look.Hair = 4;
				Look.HairColour = 8;
				Look.Values[0] = 0.55f;
				Look.Values[1] = 0.6f;
				Look.Values[6] = 0.5f;
				Look.Values[14] = 0.6f;
				Figure->Setup(false, Look);
				TArray<FGarment> Outfit;
				FGarment Coat = Make(CeremonialRobe, PlainCloth(Wool, Twill, Plum, 6.f), "Plum robe");
				Coat.Params[0] = 0.85f;
				Coat.Params[4] = 0.6f;
				Coat.Trim = 3;
				Coat.TrimColour = Gold;
				Outfit.Add(Coat);
				Outfit.Add(Make(Tunic, PlainCloth(Flax, PlainWeave, Linen, 4.f), "Linen tunic"));
				Outfit.Add(Make(Trousers, PlainCloth(Wool, Twill, WalnutBrown, 3.f), "Trousers"));
				FFabric Leather = PlainCloth(Wool, PlainWeave, C(0.06f, 0.035f, 0.02f), 1.f);
				Outfit.Add(Make(Boots, Leather, "Boots"));
				Outfit.Add(Make(Belt, Leather, "Belt"));
				Figure->Dress(Outfit);
			}
			Link = &Links.AddDefaulted_GetRef();
			Link->Piece = Piece;
			Link->Figure = Figure;
		}
		AWWFigure* Figure = Link->Figure.Get();
		if (!Figure->GetActorLocation().Equals(Location, 1.f))
		{
			Figure->SetActorLocationAndRotation(Location, Rotation);
		}
		if (bStand && Figure->HasHuman())
		{
			TArray<FGarment> Outfit;
			OutfitFor(Piece, StandIndex, Outfit);
			uint32 Key = 17u;
			for (const FGarment& G : Outfit)
			{
				Key = HashCombine(Key, GetTypeHash(ToF(GarmentToText(G))));
			}
			if (Key != Figure->OutfitKey)
			{
				Figure->OutfitKey = Key;
				Figure->Dress(Outfit);
			}
			++StandIndex;
		}
	}
	FigureOutfitsDirty = false;
}
