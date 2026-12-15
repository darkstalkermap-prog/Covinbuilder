// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Magic/WWSpell.h"
#include "WWWizardCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UPointLightComponent;
class UStaticMeshComponent;
class UWWSpellbookComponent;
class UWWFootstepComponent;
class UWWKnowledgeComponent;
class UWWDresserComponent;
class UWWWardrobeComponent;
class UWWSatchelComponent;
class UWWGrimoireWidget;
class UWWNewWorldWidget;
class UWWBuildMenuWidget;
class UWWEnchantWidget;
class UWWPuzzleMapScreen;
class UWWWordWidget;
class UWWMenuWidget;
class UWWSaveGame;
class AWWBuildPiece;

/**
 * The player's wizard: walking, sprinting, flying, blink teleport, first/third
 * person camera, and spellcasting through the spellbook.
 *
 * Input is read by polling keys in ReadInput() - one place, no input assets -
 * and is intended to move to Enhanced Input once rebinding UI is added.
 * The body is a placeholder built from basic shapes until a character asset exists.
 */
UCLASS()
class ARCANEREALMS_API AWWWizardCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AWWWizardCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UWWSpellbookComponent* GetSpellbook() const { return Spellbook; }
	UWWFootstepComponent* GetFootsteps() const { return Footsteps; }
	UWWKnowledgeComponent* GetKnowledge() const { return Knowledge; }
	UWWWardrobeComponent* GetWardrobe() const { return Wardrobe; }
	UWWSatchelComponent* GetSatchel() const { return Satchel; }
	UWWDresserComponent* GetDresser() const { return Dresser; }

	/** The grimoire screen (J) and the new-world menu (F7); null until first opened. */
	UWWGrimoireWidget* GetGrimoireScreen() const { return GrimoireScreen; }
	UWWNewWorldWidget* GetNewWorldScreen() const { return NewWorldScreen; }
	bool IsNewWorldMenuOpen() const { return bNewWorldMenuOpen; }
	/** The build menu (Tab with Conjure or Summon Structure), a puzzle piece's Enchantment screen (R with Enchant)
	 *  and the lectern's word line (R at a lectern); null until first opened. */
	UWWBuildMenuWidget* GetBuildMenuScreen() const { return BuildMenuScreen; }
	UWWEnchantWidget* GetEnchantScreen() const { return EnchantScreen; }
	UWWWordWidget* GetWordScreen() const { return WordScreen; }
	bool IsBuildMenuOpen() const { return bBuildMenuOpen; }
	AWWBuildPiece* GetEnchantTarget() const { return EnchantTarget.Get(); }
	AWWBuildPiece* GetWordTarget() const { return WordTarget.Get(); }
	void OpenEnchantScreen(AWWBuildPiece* Piece);
	/** The puzzle map (Tab with Enchant in hand, or "Puzzle map" on an enchantment); null until first opened. */
	UWWPuzzleMapScreen* GetPuzzleMapScreen() const { return PuzzleMapScreen; }
	bool IsPuzzleMapOpen() const { return bPuzzleMapOpen; }
	void OpenPuzzleMap(const FVector& Centre);
	bool IsEnchantSelected() const;
	/** The grimoire or the new-world menu has the mouse and keyboard. */
	bool IsScreenOpen() const;
	void SetNewWorldMenuOpen(bool bOpen);
	/** A new wizard walks into a new world: knows exactly these ideas, blank grimoire, new satchel, plain clothes. */
	void BeginAnew(const TArray<FName>& Known);

	/** The title screen (at start) and the pause menu (Esc in the world); null until first opened. */
	UWWMenuWidget* GetMenuScreen() const { return MenuScreen; }
	/** Shows the title over the world: Continue (a saved world was loaded) or Begin, New world, Settings, Credits, Quit. */
	void OpenTitle(bool bHasSave);
	bool IsTitleOpen() const { return bTitleOpen; }
	bool IsPauseMenuOpen() const { return bPauseOpen; }
	/** Saves first if asked (and stays if saving fails), then quits the game. */
	void LeaveGame(bool bSave);

	/** What the interact key would do to whatever is being looked at; empty if nothing. */
	const FString& GetAimPrompt() const { return AimPrompt; }
	bool IsFirstPerson() const { return bFirstPerson; }

	/** Lights the spell's target for this frame. Spells call it while casting. */
	void SetCastGlow(const FVector& Location, const FLinearColor& GlowColor);

	/**
	 * Scripted casting for the play-through capture (-WWCaptureSet=play): while active, spells aim at
	 * the ground at Aim (seen from above and to one side) and read Input instead of the mouse.
	 * One-frame flags (pressed, Tab, wheel) are cleared after the frame that used them.
	 */
	struct FScriptedCast
	{
		bool bActive = false;
		bool bNoAim = false;
		FVector2D Aim = FVector2D::ZeroVector;
		FWWSpellInput Input;
	};
	FScriptedCast Scripted;

	UPROPERTY(EditDefaultsOnly, Category = "Movement") float WalkSpeed = 420.f;
	UPROPERTY(EditDefaultsOnly, Category = "Movement") float SprintSpeed = 900.f;
	UPROPERTY(EditDefaultsOnly, Category = "Movement") float FlySpeed = 1600.f;
	UPROPERTY(EditDefaultsOnly, Category = "Movement") float FlySprintSpeed = 5000.f;
	UPROPERTY(EditDefaultsOnly, Category = "Camera") float LookSensitivity = 0.12f;

private:
	void HandleLook(APlayerController* PC);
	void HandleMovement(APlayerController* PC);
	/** Eases the wizard sideways into a doorway he is walking at a little off its middle; pushes ordinary closed doors open. */
	void EaseThroughDoorways(const FVector& Want, float DeltaSeconds);
	void HandleSystemKeys(APlayerController* PC);
	void BuildSpellContext(APlayerController* PC, FWWSpellContext& OutContext) const;
	void SetFirstPerson(bool bInFirstPerson);
	void Blink(const FWWSpellContext& Context);
	void KeepInsideWorld();
	void HandleMysteries(APlayerController* PC, const FWWSpellContext& Context);
	void StudySurroundings(const FWWSpellContext& Context);
	UStaticMeshComponent* MakeBodyPart(const TCHAR* Name);
	/** Turns the camera round to face the wizard while a wardrobe, mirror or design panel is open. */
	void UpdateStudioView(APlayerController* PC, float DeltaSeconds);
	/** The studio view's side has a wall in the camera's way: turn to the nearest side with room. */
	void FindStudioRoom(APlayerController* PC);
	/** R at a spinning wheel, loom, dye vat, tailor's table or shop counter. */
	bool HandleStations(APlayerController* PC, const FWWSpellContext& Context);
	/** R on a player-made puzzle piece: pull a lever, open a door, speak at a lectern; with Enchant, its settings. */
	bool HandleMechanisms(APlayerController* PC, const FWWSpellContext& Context);
	/** Conjure or Summon Structure is in hand (Tab opens the build menu for them). */
	bool IsBuildSpellSelected() const;
	/** R on a tree, plant, stone or the water's edge gathers from it. */
	void HandleGathering(APlayerController* PC, const FWWSpellContext& Context);
	/** Either panel (textiles or satchel) has the keyboard, or a screen (grimoire, new world) is open. */
	bool IsAnyPanelOpen() const;
	/** Shows or hides the grimoire and new-world screens to match what is wanted, and gives them the mouse. */
	void SyncScreens(APlayerController* PC);

	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> CameraBoom;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UWWSpellbookComponent> Spellbook;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UWWFootstepComponent> Footsteps;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UWWKnowledgeComponent> Knowledge;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> CastLight;
	/** A soft glow from the wizard at night, so the ground and trunks close by stay readable under trees. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> WandGlow;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UWWDresserComponent> Dresser;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UWWWardrobeComponent> Wardrobe;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UWWSatchelComponent> Satchel;

	UPROPERTY() TObjectPtr<UWWGrimoireWidget> GrimoireScreen;
	UPROPERTY() TObjectPtr<UWWNewWorldWidget> NewWorldScreen;
	/** The ideas last ticked for a new wizard (the menu opens with them). */
	TArray<FName> LastNewWizardKnowledge;
	bool bNewWorldMenuOpen = false;
	bool bScreenShown = false;
	UPROPERTY() TObjectPtr<UWWBuildMenuWidget> BuildMenuScreen;
	UPROPERTY() TObjectPtr<UWWEnchantWidget> EnchantScreen;
	UPROPERTY() TObjectPtr<UWWWordWidget> WordScreen;
	bool bBuildMenuOpen = false;
	TWeakObjectPtr<AWWBuildPiece> EnchantTarget;
	TWeakObjectPtr<AWWBuildPiece> WordTarget;
	UPROPERTY() TObjectPtr<UWWPuzzleMapScreen> PuzzleMapScreen;
	bool bPuzzleMapOpen = false;
	/** The enchantment on show was opened from the map: closing it brings the map back as it was. */
	bool bMapUnderEnchant = false;
	bool bMapKeepView = false;
	FVector MapCentre = FVector::ZeroVector;
	/** Which screen is on show: 0 none, 1 new world, 2 grimoire, 3 enchantment, 4 word, 5 build menu, 6 puzzle map,
	 *  7 pause menu, 8 title. */
	int32 ShownScreen = 0;
	UPROPERTY() TObjectPtr<UWWMenuWidget> MenuScreen;
	bool bTitleOpen = false;
	bool bPauseOpen = false;
	bool bTitleHasSave = false;
	/** The wardrobe as it was before the title's new-world page tried a look on (Back puts it back). */
	UPROPERTY() TObjectPtr<UWWSaveGame> LookBackup;
	/** Takes the mouse speed, inverted mouse and field of view from the settings. */
	void ApplyControls();
	FDelegateHandle ControlsChangedHandle;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Robe;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> HatBrim;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Hat;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Staff;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> StaffOrb;

	FString AimPrompt;
	/** A panel had the keyboard when this frame began (a key that closed it must not open another this frame). */
	bool bPanelAtFrameStart = false;
	bool bFirstPerson = false;
	/** True when an installed humanoid mesh replaced the stand-in body. */
	bool bHasBody = false;
	bool bGlowThisFrame = false;
	/** True when the human body (customisable, dressed in garments) is worn. */
	bool bHuman = false;
	bool bStudio = false;
	bool bStudioWasFirstPerson = false;
	/** Which framing the studio view has: 0 the wardrobe's, 1 the title's, 2 the new-world page's. */
	int32 StudioFraming = 0;
	int32 StudioOpenCount = -1;
	/** How long the wizard has walked into one closed door. */
	float DoorPush = 0.f;
	TWeakObjectPtr<AActor> DoorPushed;
public:
	/** Door assist (on unless -WWNoDoorAssist): for the doors playtest's before/after numbers. */
	static bool DoorAssistOn();
	/** How many frames the door assist eased the wizard sideways (the doors playtest reads it). */
	int32 GetDoorAssists() const { return DoorAssists; }
private:
	int32 DoorAssists = 0;
};
