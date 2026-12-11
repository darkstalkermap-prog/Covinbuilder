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
	/** R at a spinning wheel, loom, dye vat, tailor's table or shop counter. */
	bool HandleStations(APlayerController* PC, const FWWSpellContext& Context);
	/** R on a tree, plant, stone or the water's edge gathers from it. */
	void HandleGathering(APlayerController* PC, const FWWSpellContext& Context);
	/** Either panel (textiles or satchel) has the keyboard. */
	bool IsAnyPanelOpen() const;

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
	int32 StudioOpenCount = -1;
	/** Real time until which Enter / N answer the "leave the world?" question. */
	double QuitPromptUntil = -1.0;
};
