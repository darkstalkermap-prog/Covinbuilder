// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/WWTextiles.h"
#include <vector>
#include "WWTextileWorld.generated.h"

class AWWBuildPiece;
class AWWFigure;
class UWWSaveGame;

/** Supplies a shop sells besides garments (FShopLine::Kind). */
namespace WWShopKind
{
	enum Type : int32 { Garment = 0, Cloth = 1, Yarn = 2, Dye = 3, Fibre = 4, Mordant = 5, Hide = 6 };
}

/**
 * The textile trade of the world: the town clothier's shop (stock, prices, customers, tailors), the
 * player's own boutique, commissions waiting at the tailor's, and the days that drive them. Also keeps
 * a dressed figure on every mannequin stand and behind every clothier's counter, wherever they are built.
 */
UCLASS()
class ARCANEREALMS_API AWWTextileWorld : public AActor
{
	GENERATED_BODY()

public:
	AWWTextileWorld();
	virtual void Tick(float DeltaSeconds) override;

	/** A new world: a freshly stocked town shop, an empty boutique. */
	void Reset(uint32 Seed);
	void Capture(UWWSaveGame* Save) const;
	/** False if the save predates the textile trade (the caller then sets one up). */
	bool Restore(const UWWSaveGame* Save);

	WWTextiles::FShop& GetTown() { return Town; }
	WWTextiles::FShop& GetBoutique() { return Boutique; }
	const WWTextiles::FShop& GetTown() const { return Town; }
	const WWTextiles::FShop& GetBoutique() const { return Boutique; }
	double GetHours() const { return Hours; }
	static FString ClothierName() { return TEXT("Tamsin Weft"); }

	/** The tailor sews a design for the player; ready after some hours. */
	void Commission(const WWTextiles::FGarment& Garment, float HoursToMake);
	/** Hands over every commission that is ready. */
	void CollectReady(std::vector<WWTextiles::FGarment>& Out);
	int32 NumWaiting() const { return static_cast<int32>(Commissions.size()); }
	float HoursUntilNextReady() const;

	/** Mannequins show the shop's wares; the boutique's when one stands near the player's counter. */
	void RefreshFigures() { NextFigureSync = 0.f; FigureOutfitsDirty = true; }

private:
	void StepDay();
	void SyncFigures();
	void Restock(WWTextiles::FShop& Shop);
	void OutfitFor(const AWWBuildPiece* Stand, int32 StandIndex, TArray<WWTextiles::FGarment>& Out) const;

	WWTextiles::FShop Town;
	WWTextiles::FShop Boutique;
	/** Groups of town lines dressed together on a mannequin. */
	std::vector<std::vector<int32>> DisplaySets;
	struct FCommission { WWTextiles::FGarment Garment; double ReadyAt = 0.0; };
	std::vector<FCommission> Commissions;
	double Hours = 0.0;
	float LastClock = -1.f;

	struct FFigureLink { TWeakObjectPtr<AWWBuildPiece> Piece; TWeakObjectPtr<AWWFigure> Figure; };
	TArray<FFigureLink> Links;
	float NextFigureSync = 0.f;
	bool FigureOutfitsDirty = true;
};
