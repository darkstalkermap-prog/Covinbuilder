// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "WWPlaytest.generated.h"

class APlayerController;
class AWWWizardCharacter;
class UWidget;

/**
 * Scripted playtests that play the game through its own input path: key presses, mouse buttons and
 * mouse movement are fed to the player controller exactly as the viewport feeds real ones, so the
 * wizard's movement, camera, spells, saving and quitting code all run as they do for a player.
 *
 *   -WWPlaytest=<folder> -WWPlaytestSet=walk    from the nearest forest to the cottage door and inside
 *   -WWPlaytestSet=edit                         raise a hill, conjure a piece, Esc + Enter (save and quit)
 *   -WWPlaytestSet=reload                       start again: the hill and the piece must be back
 *   -WWPlaytestSet=tour                         jump, fly, blink, every spell, study, grimoire, first person
 *   -WWPlaytestSet=craft / craftload            gather, make and drink, save and quit; the satchel must come back
 *   -WWPlaytestSet=grimoire / grimoireload      the grimoire screen with the mouse: notes, own chapter, drawing, order
 *   -WWPlaytestSet=newworld / newworldload      F7 menu: a new wizard with chosen starting knowledge and seed
 *   -WWPlaytestSet=mechanisms / mechanismsload  build menu, doors, levers, lectern, plate, dial, chest, circles, Enchant
 *   -WWPlaytestSet=ashroad / ashroadload        New world as Ashroad: his body, hair and clothes, wardrobe, mirror, first person; saved and loaded
 *   -WWPlaytestSet=manual                       no script, only the playtest save slot (for hand checks)
 * Options: -WWPlaytestHour=<h> (walk), -WWPlaytestFrames=0 (no pictures: clean frame timings).
 * Frames go to <folder>/frames/f_00000.png with their times in frames.csv; results in result.txt.
 */
UCLASS()
class ARCANEREALMS_API AWWPlaytest : public AActor
{
	GENERATED_BODY()

public:
	AWWPlaytest();

	static FString RequestedFolder();
	static FString RequestedSet();

	void Begin(const FString& InFolder, const FString& InSet);
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	// Input, through APlayerController::InputKey like the game viewport.
	void KeyEvent(const FKey& Key, bool bDown);
	void Hold(const FKey& Key);
	void Let(const FKey& Key);
	void Tap(const FKey& Key);
	void MouseMove(float DeltaX, float DeltaY);
	/** Turns the view toward a world point with mouse movement; returns the angle still to go (degrees). */
	float TurnToward(const FVector& Target, float PitchDeg, float DeltaSeconds, float MaxDegPerSecond = 160.f);
	/** Turns so the aim ray (the camera's centre line) lands on a ground point; returns the miss in cm. */
	float AimAt(const FVector& Ground, float DeltaSeconds);
	void PumpTaps();

	void Record(float DeltaSeconds);
	void OnShot(int32 Width, int32 Height, const TArray<FColor>& Colors);
	FDelegateHandle ShotHandle;
	FString PendingFrame;
	void Note(const FString& Line);
	void Finish(bool bPass, const FString& Why);
	void Quit();
	void WaitForFrames();

	void TickWalk(float DeltaSeconds);
	void TickEdit(float DeltaSeconds);
	void TickReload(float DeltaSeconds);
	void TickTour(float DeltaSeconds);
	// Craft (Game/WWPlaytestCraft.cpp): gather, read, make, drink, then save and quit; craftload checks it all came back.
	void TickCraft(float DeltaSeconds);
	void TickCraftLoad(float DeltaSeconds);
	// Grimoire and new world (Game/WWPlaytestGrimoire.cpp): the two screens are driven with Slate mouse and key events,
	// the way the game window passes a player's clicks and typing on; the load sets check what came back.
	void TickGrimoire(float DeltaSeconds);
	void TickGrimoireLoad(float DeltaSeconds);
	void TickNewWorld(float DeltaSeconds);
	void TickNewWorldLoad(float DeltaSeconds);
	/** Moves the pointer onto a widget (At: shares of its size) and clicks the left button there. False if it has no place yet. */
	bool UiClick(UWidget* Widget, const FVector2D& At = FVector2D(0.5, 0.5));
	/** True once a widget has been laid out (has a place on the screen to click). */
	static bool UiPlaced(UWidget* Widget);
	/** Presses the left button at the first point, drags through the rest and lets go, all in this frame. */
	bool UiDrag(UWidget* Widget, const TArray<FVector2D>& Points);
	void UiKey(const FKey& Key, bool bControl = false);
	void UiType(const FString& Text);
	// Player-made puzzles (Game/WWPlaytestMechanisms.cpp): the build menu with the mouse, threads tied by aiming the
	// Enchant spell, settings on its screen, then every puzzle solved with R and the wizard's feet; the load set
	// checks it all came back and still works.
	void TickMechanisms(float DeltaSeconds);
	void TickMechanismsLoad(float DeltaSeconds);
	// Phase 4, second part (WWPlaytestPuzzles.cpp): ready-made puzzle structures and harmless traps.
	void TickPuzzles(float DeltaSeconds);
	void TickInteriors(float DeltaSeconds);
	// Underground rooms (WWPlaytestUnderground.cpp): delve, walk down, build inside, fill in; the load set checks it came back.
	void TickUnderground(float DeltaSeconds);
	void TickUndergroundLoad(float DeltaSeconds);
	// Sculpted blocks (WWPlaytestSculpt.cpp): raise, carve, add, smooth; the load set checks the block came back exactly.
	void TickSculpt(float DeltaSeconds);
	void TickSculptLoad(float DeltaSeconds);
	void TickDoors(float DeltaSeconds);
	void TickMenus(float DeltaSeconds);
	// Ashroad (WWPlaytestAshroad.cpp): chosen on the New world page, walked, re-dressed, saved; the load set checks he came back.
	void TickAshroad(float DeltaSeconds);
	void TickAshroadLoad(float DeltaSeconds);
	/** Levels a dry yard of this radius away from anything built (flattest of three rings of spots round the wizard)
	 *  and clears its plants; OutCentre is its middle at the levelled height, OutSpread how much the ground varied.
	 *  With MinAbove, only ground at least that high above the water will do (looked for further out). */
	bool MakeYard(float Radius, FVector& OutCentre, float& OutSpread, float MinAbove = -1e9f);
	bool bWalkHeld = false;
	/** Turns the aim onto Point; true when the wizard's own aim ray lands on Target (as the spells and R see it). */
	bool AimOn(const AActor* Target, const FVector& Point, float DeltaSeconds);
	TMap<FName, TWeakObjectPtr<AActor>> Mech;
	FVector MechCentre = FVector::ZeroVector;
	int32 MechTaps = 0;
	TArray<FName> Ticked;
	FName TopicA;
	FName TopicB;
	int32 OwnId = 0;
	int32 StrokesBefore = 0;
	int32 SeedBefore = 0;
	FString KeyBefore;

	/** Puts the wizard Distance from Target, on the floor, with Target in plain sight (Expect: the actor that must be seen, or none). */
	bool StandNear(const FVector& Target, float Distance, const AActor* Expect);
	/** Moves the satchel's selection to the row whose label starts with Label, then presses Enter. True on the frame Enter is pressed. */
	bool PickSatchelRow(const FString& Label);
	/** One gathering: stand by it, aim, wait for the prompt, press R, see Item go up. 0 running, 1 done, -1 failed. */
	int32 GatherStep(const FVector& Aim, const AActor* Expect, const FString& Item, float DeltaSeconds, float MaxMiss = 150.f);
	int32 SatchelCount(const FString& Id) const;
	void NextPhase();
	void Check(bool bOk, const FString& What);
	bool PlanWalk();

	APlayerController* Controller() const;
	AWWWizardCharacter* Wizard() const;
	int32 CountPieces() const;
	FVector Ground(const FVector2D& At) const;

	FString Folder;
	FString Set;
	bool bFrames = true;
	bool bDone = false;
	double Clock = 0.0;
	FString TimedCommands;
	double PhaseClock = 0.0;
	int32 Phase = 0;
	double NextFrame = 0.0;
	int32 FrameIndex = 0;
	FString FrameTimes;
	FString Log;

	TMap<FKey, int32> TapFrames;   // keys pressed by Tap, released a few frames later
	TSet<FKey> HeldKeys;           // keys pressed by Hold and not yet let go
	bool bWasForeground = true;    // the game window had the focus last frame

	// Walk.
	TArray<FVector> Waypoints;
	int32 Waypoint = 0;
	FVector CottageCentre = FVector::ZeroVector;
	float StuckFor = 0.f;
	int32 Sidesteps = 0;
	float SidestepFor = 0.f;
	bool bSidestepRight = true;
	double WalkStart = 0.0;
	TArray<float> FrameMs;

	// Edit / reload.
	FVector HillAt = FVector::ZeroVector;
	FVector PieceAim = FVector::ZeroVector;
	float HillBefore = 0.f;
	float HillAfter = 0.f;
	int32 PiecesBefore = 0;
	FName PieceDef;
	FTransform PieceTransform;
	FString Checks;
	int32 Failures = 0;

	// Tour.
	FVector Mark = FVector::ZeroVector;
	FVector BlinkAt = FVector::ZeroVector;
	float Number = 0.f;
	TWeakObjectPtr<AActor> Thing;
	int32 Passed = 0;
	double ActedAt = -1.0;

	// Craft.
	TArray<FVector> CraftAims;      // flower 1, flower 2, tree, riverbank, flower 3, ground under the water off the bank
	TWeakObjectPtr<AActor> Hearth;
	int32 SubStep = 0;
	double SubClock = 0.0;
	double LastTap = -10.0;
	int32 CountBefore = 0;
	uint8 ModeBefore = 0;
	float HoursBefore = 0.f;
	int32 FlowerSpecies = INDEX_NONE;
	int32 FlowerIndex = INDEX_NONE;
	float FlowerPicked = 0.f;
};
