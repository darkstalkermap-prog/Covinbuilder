// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Game/WWTypes.h"
#include "WWGameMode.generated.h"

class AWWTerrain;
class AWWVegetationManager;
class AWWMist;
class AWWEnvironment;
class AWWAudioDirector;
class AWWPuzzleManager;
class AWWTextileWorld;
class UWWSaveGame;
struct FWWStructureDef;
class AWWBuildPiece;

/**
 * Builds the world at startup (from the save if there is one, otherwise from a
 * seed), owns the world systems, and handles save / load / new world.
 */
UCLASS()
class ARCANEREALMS_API AWWGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AWWGameMode();

	static AWWGameMode* Get(const UObject* WorldContext);

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual void StartPlay() override;

	AWWTerrain* GetTerrain() const { return Terrain; }
	AWWVegetationManager* GetVegetation() const { return Vegetation; }
	AWWEnvironment* GetEnvironment() const { return Environment; }
	class AWWKarst* GetKarst() const { return Karst; }
	class AWWUnderground* GetUnderground() const { return Underground; }
	class AWWGlowGrove* GetGlow() const { return Glow; }
	AWWAudioDirector* GetAudio() const { return Audio; }
	AWWPuzzleManager* GetPuzzles() const { return Puzzles; }
	AWWTextileWorld* GetTextiles() const { return Textiles; }

	EWWRuleset GetRuleset() const { return Ruleset; }
	void CycleRuleset();
	bool HasUnlimitedMagic() const { return Ruleset == EWWRuleset::GodMode; }

	bool SaveWorld();
	bool LoadWorld();
	/** Discards the current world and generates a new one from a random seed. */
	void NewWorld();
	/** A new world from this seed; with NewWizard, a new wizard who knows only those ideas walks into it. */
	void NewWorld(int32 Seed, const TArray<FName>* NewWizard);

	/** Levels the ground, clears vegetation and places every piece of a structure. */
	TArray<AWWBuildPiece*> SummonStructure(const FWWStructureDef& Structure, const FVector& Location, float Yaw);

	/** Where the village plan put each of its structures (empty in a world loaded from a save). */
	struct FVillageSite { FName Id; FVector Location; float Yaw; };
	const TArray<FVillageSite>& GetVillageSites() const { return VillageSites; }

	/** Shows a short notice on the HUD. */
	void ShowMessage(const FString& Text, float Duration = 4.f);
	bool GetActiveMessage(FString& OutText) const;

	UPROPERTY(EditDefaultsOnly, Category = "World")
	int32 DefaultSeed = 1337;

	/** Continue from the save slot on startup when one exists. */
	UPROPERTY(EditDefaultsOnly, Category = "World")
	bool bAutoLoadOnStart = true;

	/** How many doorways had the ground at their doorstep levelled when this world was made or loaded. */
	int32 GetDoorwaysSettled() const { return DoorwaysSettled; }

	/**
	 * Levels a small patch of ground outside any doorway whose doorstep is too high to step up (more than 32 cm below
	 * the sill) or buried (the ground up at the sill), as later levelling can leave it; props standing on the patch
	 * move with the ground. Runs when a world is made or loaded (so worlds saved before it are mended) and after a
	 * structure is summoned. Returns how many doorways it levelled.
	 */
	int32 SettleDoorways();

private:
	int32 DoorwaysSettled = 0;
	/** A world is being made or loaded: SummonStructure leaves the doorsteps to the pass at the end. */
	bool bBuildingWorld = false;
	void GenerateFreshWorld(int32 Seed);
	void ApplySaveToWorld(const UWWSaveGame* Save);
	void ApplySaveToPlayer(const UWWSaveGame* Save);
	void DestroyAllPieces();
	/** Builds the clothier's shop at its place in the meadow. */
	void SummonClothier();
	/** Finds level, dry ground near the clothier for each village structure and builds it there. */
	/** Summons the village structures (or only those named) on open ground near the clothier's. */
	void SummonVillage(const TArray<FName>& Only = TArray<FName>());
	/** Builds the stilt village in the karst lake: open water between the pillars, its pier toward the shore. */
	void SummonStiltVillage();
	/** Places the karst pillars clear of the start, the shop, the village and everything built. */
	void GenerateKarst(int32 Seed);
	TArray<FVillageSite> VillageSites;
	FTransform GetDefaultStartTransform() const;
	UWWSaveGame* ReadSaveSlot() const;

	UPROPERTY() TObjectPtr<AWWTerrain> Terrain;
	UPROPERTY() TObjectPtr<AWWVegetationManager> Vegetation;
	UPROPERTY() TObjectPtr<AWWMist> Mist;
	UPROPERTY() TObjectPtr<class AWWGlowGrove> Glow;
	UPROPERTY() TObjectPtr<class AWWKarst> Karst;
	UPROPERTY() TObjectPtr<class AWWUnderground> Underground;
	UPROPERTY() TObjectPtr<AWWEnvironment> Environment;
	UPROPERTY() TObjectPtr<AWWAudioDirector> Audio;
	UPROPERTY() TObjectPtr<AWWPuzzleManager> Puzzles;
	UPROPERTY() TObjectPtr<AWWTextileWorld> Textiles;

	/** Save loaded during InitGame, waiting for the wizard to spawn. */
	UPROPERTY() TObjectPtr<UWWSaveGame> PendingSave;

	EWWRuleset Ruleset = EWWRuleset::GodMode;
	FString MessageText;
	double MessageExpiry = 0.0;
};
