// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "WWMechanismSubsystem.generated.h"

class AWWBuildPiece;
class UWWSatchelComponent;
struct FWWSavedPiece;

/**
 * Runs player-made puzzles. Triggers (lever, pressure plate, password lectern, offering bowl, rune dial) are tied by
 * the Enchant spell's threads to things that open (doors, sinking walls, rising stairs, trapdoors, chests, teleport
 * circles). Every frame it feels the pressure plates, applies each opening thing's rule (Core/WWMechanisms.h) and
 * sends the wizard between paired circles. It also answers what R does on each piece and keeps the ids threads use.
 */
UCLASS()
class ARCANEREALMS_API UWWMechanismSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UWWMechanismSubsystem* Get(const UObject* WorldContext);

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	void Register(AWWBuildPiece* Piece);
	void Unregister(AWWBuildPiece* Piece);
	AWWBuildPiece* Find(int32 Uid) const;
	/** The puzzle piece an aim ray picks: the piece it hit, or a flat one whose inside it hit (a circle's ground, an open trapdoor's hole). */
	AWWBuildPiece* Aimed(const FHitResult& Hit) const;

	// ------------------------------------------------------------- saving
	static void Capture(const AWWBuildPiece* Piece, FWWSavedPiece& Out);
	/** Gives a piece spawned from a save its id, threads, settings and state. */
	void Restore(AWWBuildPiece* Piece, const FWWSavedPiece& In);
	/** After a whole world is loaded: everything takes its saved position at once, and nothing counts as just set off. */
	void SettleAll();

	// ------------------------------------------------------------- the wizard's hand (R)
	/** What R would do, for the aim prompt; empty when R does nothing here. */
	FString Prompt(const AWWBuildPiece* Piece, const UWWSatchelComponent* Satchel) const;
	/** Does it. Returns true when the lectern's word screen should open. */
	bool Use(AWWBuildPiece* Piece, UWWSatchelComponent* Satchel);
	/** A word spoken at a lectern. True when it is the lectern's word. */
	bool Say(AWWBuildPiece* Lectern, const FString& Word);

	// ------------------------------------------------------------- the builder's threads
	/** Threads start at a trigger, or at a circle (to pair it). */
	static bool CanStartThread(const AWWBuildPiece* Piece);
	/** Ties a thread from From to To; returns what happened, in words. bTied: whether anything was tied. */
	FString Tie(AWWBuildPiece* From, AWWBuildPiece* To, bool& bTied);
	/** Cuts every thread to or from Piece; returns how many. */
	int32 CutThreads(AWWBuildPiece* Piece);
	/** Every thread with an end within Radius of At: (trigger or circle, what it opens or pairs with). */
	void ThreadsNear(const FVector& At, float Radius, TArray<TPair<AWWBuildPiece*, AWWBuildPiece*>>& Out) const;
	void TriggersOf(const AWWBuildPiece* Opening, TArray<AWWBuildPiece*>& Out) const;
	void OpeningsOf(const AWWBuildPiece* Trigger, TArray<AWWBuildPiece*>& Out) const;
	bool IsTriggerActive(const AWWBuildPiece* Trigger) const;
	/** Doors, walls, chests that follow an enchantment rather than a hand. */
	static bool IsBound(const AWWBuildPiece* Opening);
	AWWBuildPiece* PartnerOf(const AWWBuildPiece* Circle) const;
	/** A circle sends you on when it is awake: paired, and its triggers (if any) allow it. */
	bool IsAwake(const AWWBuildPiece* Circle) const;
	/** One or two words for the Enchant screen: "pulled", "shows 3", "open". */
	FString StatePhrase(const AWWBuildPiece* Piece) const;
	/** "the lever 4 m north-east" style name for lists. */
	FString Describe(const AWWBuildPiece* Piece, const FVector& From) const;

private:
	void FeelPlates();
	void StepOpenings(double Now, bool bSettle);
	void SendThroughCircles();
	void Say(const FString& Text, float Seconds = 3.5f) const;
	void Play(const TCHAR* Event, const FVector& At, float Volume = 1.f, float Pitch = 1.f) const;
	TArray<AWWBuildPiece*> AllPieces() const;

	TMap<int32, TWeakObjectPtr<AWWBuildPiece>> ById;
	int32 NextUid = 1;
	/** The circle the wizard is standing in (so arriving in one does not send them straight back). */
	int32 InsideCircle = 0;
	double Clock = 0.0;
};
