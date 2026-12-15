// Arcane Realms: The Worldweaver
#include "Player/WWWizardCharacter.h"
#include "Misc/CommandLine.h"
#include "Game/WWGraphics.h"

#include "Audio/WWAudioDirector.h"
#include "Audio/WWFootstepComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/EditableTextBox.h"
#include "Components/PointLightComponent.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/WWAssets.h"
#include "Game/WWGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Building/WWBuildPiece.h"
#include "Knowledge/WWKnowledgeComponent.h"
#include "Puzzle/WWPuzzle.h"
#include "Textiles/WWDresser.h"
#include "ArcaneRealms.h"
#include "Textiles/WWWardrobeComponent.h"
#include "Items/WWSatchelComponent.h"
#include "World/WWVegetationManager.h"
#include "Puzzle/WWPuzzleManager.h"
#include "Magic/WWSpellbookComponent.h"
#include "Magic/WWSpells.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "World/WWEnvironment.h"
#include "World/WWTerrain.h"
#include "World/WWUnderground.h"
#include "UI/WWGrimoireWidget.h"
#include "UI/WWNewWorldWidget.h"
#include "UI/WWBuildMenuWidget.h"
#include "UI/WWEnchantWidget.h"
#include "UI/WWPuzzleMap.h"
#include "UI/WWMenuWidget.h"
#include "Game/WWSettings.h"
#include "Save/WWSaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Building/WWMechanismSubsystem.h"
#include "Blueprint/UserWidget.h"
#include "Framework/Application/SlateApplication.h"

namespace
{
	const float GAimTraceLength = 30000.f;
	const float GThirdPersonArm = 420.f;
}

UStaticMeshComponent* AWWWizardCharacter::MakeBodyPart(const TCHAR* Name)
{
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Part->SetupAttachment(GetCapsuleComponent());
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	return Part;
}

AWWWizardCharacter::AWWWizardCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	// The pause menu stops the world; the wizard still reads its keys (Esc, Enter) and keeps the menu on screen.
	PrimaryActorTick.bTickEvenWhenPaused = true;

	GetCapsuleComponent()->InitCapsuleSize(34.f, 90.f);

	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = WalkSpeed;
	Move->MaxFlySpeed = FlySpeed;
	Move->BrakingDecelerationFlying = 3000.f;
	Move->JumpZVelocity = 520.f;
	Move->AirControl = 0.5f;
	Move->MaxStepHeight = 45.f;
	Move->SetWalkableFloorAngle(50.f);

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(GetCapsuleComponent());
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 70.f));
	CameraBoom->TargetArmLength = GThirdPersonArm;
	CameraBoom->SocketOffset = FVector(0.f, 55.f, 20.f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 14.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;
	Camera->SetFieldOfView(80.f);

	Spellbook = CreateDefaultSubobject<UWWSpellbookComponent>(TEXT("Spellbook"));
	Footsteps = CreateDefaultSubobject<UWWFootstepComponent>(TEXT("Footsteps"));
	Knowledge = CreateDefaultSubobject<UWWKnowledgeComponent>(TEXT("Knowledge"));
	Dresser = CreateDefaultSubobject<UWWDresserComponent>(TEXT("Dresser"));
	Wardrobe = CreateDefaultSubobject<UWWWardrobeComponent>(TEXT("Wardrobe"));
	Satchel = CreateDefaultSubobject<UWWSatchelComponent>(TEXT("Satchel"));

	CastLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CastLight"));
	CastLight->SetupAttachment(GetCapsuleComponent());
	CastLight->IntensityUnits = ELightUnits::Candelas;
	CastLight->Intensity = 0.f;
	CastLight->AttenuationRadius = 2200.f;
	// Spells light the world like a real source: soft shadows, a faint glow in mist and fog.
	CastLight->CastShadows = true;
	CastLight->SourceRadius = 15.f;
	CastLight->SoftSourceRadius = 30.f;
	CastLight->VolumetricScatteringIntensity = 0.6f;

	WandGlow = CreateDefaultSubobject<UPointLightComponent>(TEXT("WandGlow"));
	WandGlow->SetupAttachment(GetCapsuleComponent());
	WandGlow->SetRelativeLocation(FVector(30.f, 25.f, 110.f));   // above the wand hand
	WandGlow->IntensityUnits = ELightUnits::Candelas;
	WandGlow->Intensity = 0.f;
	WandGlow->AttenuationRadius = 1800.f;
	WandGlow->LightColor = FColor(205, 220, 255);   // pale, like the wand tip
	WandGlow->SourceRadius = 20.f;
	WandGlow->CastShadows = false;
	WandGlow->VolumetricScatteringIntensity = 0.f;
	WandGlow->SetVisibility(false);

	// Placeholder body (engine shapes are 100 units across, centred on their origin).
	Robe = MakeBodyPart(TEXT("Robe"));
	Robe->SetRelativeLocation(FVector(0.f, 0.f, -20.f));
	Robe->SetRelativeScale3D(FVector(0.72f, 0.72f, 1.4f));

	Head = MakeBodyPart(TEXT("Head"));
	Head->SetRelativeLocation(FVector(0.f, 0.f, 62.f));
	Head->SetRelativeScale3D(FVector(0.27f));

	HatBrim = MakeBodyPart(TEXT("HatBrim"));
	HatBrim->SetRelativeLocation(FVector(0.f, 0.f, 76.f));
	HatBrim->SetRelativeScale3D(FVector(0.62f, 0.62f, 0.03f));

	Hat = MakeBodyPart(TEXT("Hat"));
	Hat->SetRelativeLocation(FVector(-4.f, 0.f, 104.f));
	Hat->SetRelativeRotation(FRotator(-10.f, 0.f, 0.f));
	Hat->SetRelativeScale3D(FVector(0.34f, 0.34f, 0.58f));

	Staff = MakeBodyPart(TEXT("Staff"));
	Staff->SetRelativeLocation(FVector(22.f, 40.f, 5.f));
	Staff->SetRelativeScale3D(FVector(0.045f, 0.045f, 1.9f));

	StaffOrb = MakeBodyPart(TEXT("StaffOrb"));
	StaffOrb->SetRelativeLocation(FVector(22.f, 40.f, 106.f));
	StaffOrb->SetRelativeScale3D(FVector(0.14f));
}

void AWWWizardCharacter::BeginPlay()
{
	Super::BeginPlay();

	// The human body (MakeHuman, customisable, dressed in sewn garments) when it is installed; otherwise
	// any animated body (the engine's Third Person content pack, or a mesh/anim blueprint at these paths).
	bHuman = Dresser->Init(GetMesh());
	USkeletalMesh* Body = bHuman ? GetMesh()->GetSkeletalMeshAsset() : Cast<USkeletalMesh>(WWAssets::LoadFirstExisting(USkeletalMesh::StaticClass(), {
		TEXT("/Game/ArcaneRealms/Characters/Wizard/SKM_Wizard.SKM_Wizard"),
		TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple"),
		TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"),
		TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn.SKM_Quinn"),
		TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny.SKM_Manny") }));
	if (Body)
	{
		bHasBody = true;
		GetMesh()->SetSkeletalMeshAsset(Body);
		GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), FRotator(0.f, -90.f, 0.f));
		UClass* Anim = Cast<UClass>(WWAssets::LoadFirstExisting(UClass::StaticClass(), {
			TEXT("/Game/ArcaneRealms/Characters/Wizard/ABP_Wizard.ABP_Wizard_C"),
			TEXT("/Game/Characters/Mannequins/Animations/ABP_Quinn.ABP_Quinn_C"),
			TEXT("/Game/Characters/Mannequins/Animations/ABP_Manny.ABP_Manny_C"),
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C") }));
		if (Anim && Anim->IsChildOf(UAnimInstance::StaticClass()))
		{
			GetMesh()->SetAnimInstanceClass(Anim);
		}
		Robe->SetVisibility(false);
		Head->SetVisibility(false);
		if (bHuman)
		{
			// Hats are sewn now; the conjured stand-in hat goes.
			HatBrim->SetVisibility(false);
			Hat->SetVisibility(false);
		}
		// The hat sits on the head; the staff is carried in the right hand when the skeleton has one.
		HatBrim->SetRelativeLocation(FVector(0.f, 0.f, 82.f));
		Hat->SetRelativeLocation(FVector(-4.f, 0.f, 110.f));
		if (GetMesh()->DoesSocketExist(TEXT("hand_r")))
		{
			Staff->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_r"));
			Staff->SetRelativeLocation(FVector(0.f, 0.f, 35.f));
			StaffOrb->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_r"));
			StaffOrb->SetRelativeLocation(FVector(0.f, 0.f, 136.f));
		}
	}

	Robe->SetStaticMesh(WWAssets::Cone());
	Robe->SetMaterial(0, WWAssets::MakeTint(this, FLinearColor(0.045f, 0.04f, 0.14f), 0.9f));
	Head->SetStaticMesh(WWAssets::Sphere());
	Head->SetMaterial(0, WWAssets::MakeTint(this, FLinearColor(0.55f, 0.36f, 0.26f), 0.6f));
	HatBrim->SetStaticMesh(WWAssets::Cylinder());
	HatBrim->SetMaterial(0, WWAssets::MakeTint(this, FLinearColor(0.03f, 0.027f, 0.09f), 0.9f));
	Hat->SetStaticMesh(WWAssets::Cone());
	Hat->SetMaterial(0, WWAssets::MakeTint(this, FLinearColor(0.03f, 0.027f, 0.09f), 0.9f));
	Staff->SetStaticMesh(WWAssets::Cylinder());
	Staff->SetMaterial(0, WWAssets::MakeTint(this, FLinearColor(0.10f, 0.06f, 0.03f), 0.8f));
	StaffOrb->SetStaticMesh(WWAssets::Sphere());
	StaffOrb->SetMaterial(0, WWAssets::MakeTint(this, FLinearColor(0.4f, 0.7f, 1.f), 0.2f, 8.f));

	Wardrobe->Setup(bHuman ? Dresser.Get() : nullptr, Knowledge);
	// -WWWizard=Ashroad starts as him (the playtests and the frame-time captures; a save brings back whoever it holds).
	FString StartAs;
	FParse::Value(FCommandLine::Get(), TEXT("WWWizard="), StartAs);
	Wardrobe->NewWardrobe(StartAs.Equals(TEXT("Ashroad"), ESearchCase::IgnoreCase) ? EWWWho::Ashroad : EWWWho::Man);
	Satchel->Setup(Knowledge, Spellbook, Wardrobe);
	Satchel->NewSatchel();

	if (Spellbook->GetSpells().Num() == 0)
	{
		Spellbook->LearnSpell(UWWSpell_Terraform::StaticClass());
		Spellbook->LearnSpell(UWWSpell_Growth::StaticClass());
		Spellbook->LearnSpell(UWWSpell_Conjure::StaticClass());
		Spellbook->LearnSpell(UWWSpell_Levitate::StaticClass());
		Spellbook->LearnSpell(UWWSpell_SummonStructure::StaticClass());
		Spellbook->LearnSpell(UWWSpell_Elements::StaticClass());
		Spellbook->LearnSpell(UWWSpell_Enchant::StaticClass());
	}

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
	ApplyControls();
	ControlsChangedHandle = WWSettings::OnControlsChanged().AddUObject(this, &AWWWizardCharacter::ApplyControls);
}

void AWWWizardCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	WWSettings::OnControlsChanged().Remove(ControlsChangedHandle);
	Super::EndPlay(Reason);
}

void AWWWizardCharacter::ApplyControls()
{
	Camera->SetFieldOfView(WWSettings::Controls().FieldOfView);
}

void AWWWizardCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}
	if (GetWorld()->IsPaused())
	{
		// Only the pause menu runs while the world is stopped.
		HandleSystemKeys(PC);
		SyncScreens(PC);
		return;
	}

	// A craft panel (wardrobe, mirror, station, shop, satchel) takes the keyboard; the wizard stands still meanwhile.
	const bool bPanel = IsAnyPanelOpen();
	bPanelAtFrameStart = bPanel;
	HandleLook(PC);
	if (Satchel->IsOpen())
	{
		Satchel->HandleInput(PC);
	}
	else if (Wardrobe->IsPanelOpen())
	{
		Wardrobe->HandleInput(PC);
	}
	else if (!bPanel)
	{
		HandleMovement(PC);
	}
	HandleSystemKeys(PC);
	if (!bPanel && PC->WasInputKeyJustPressed(EKeys::Tab) && IsBuildSpellSelected())
	{
		bBuildMenuOpen = true;
	}
	else if (!bPanel && PC->WasInputKeyJustPressed(EKeys::Tab) && IsEnchantSelected())
	{
		OpenPuzzleMap(GetActorLocation());
	}
	SyncScreens(PC);
	UpdateStudioView(PC, DeltaSeconds);

	FWWSpellContext Context;
	BuildSpellContext(PC, Context);

	if (!bPanel && PC->WasInputKeyJustPressed(EKeys::X))
	{
		Blink(Context);
	}
	if (bPanel)
	{
		AimPrompt.Reset();
	}
	else
	{
		HandleMysteries(PC, Context);
		if (!HandleMechanisms(PC, Context) && !HandleStations(PC, Context) && AimPrompt.IsEmpty())
		{
			HandleGathering(PC, Context);
		}
	}

	bGlowThisFrame = false;
	if (!bPanel)
	{
		Spellbook->UpdateSelectedSpell(DeltaSeconds, Context);
	}
	if (!bGlowThisFrame)
	{
		CastLight->SetIntensity(FMath::FInterpTo(CastLight->Intensity, 0.f, DeltaSeconds, 8.f));
	}

	// The wand glows as the light goes: nothing by day, full from deep dusk on.
	if (const AWWGameMode* Mode = AWWGameMode::Get(this))
	{
		if (const AWWEnvironment* Env = Mode->GetEnvironment())
		{
			const float Dark = 1.f - FMath::SmoothStep(0.05f, 0.45f, Env->GetDaylight());
			const float Glow = AWWEnvironment::Tuned(TEXT("WandGlow"), 5.f) * Dark;
			WandGlow->SetIntensity(Glow);
			WandGlow->SetVisibility(Glow > 0.01f);
		}
	}

	KeepInsideWorld();
}

void AWWWizardCharacter::HandleLook(APlayerController* PC)
{
	if (IsScreenOpen())
	{
		return;
	}
	double DeltaX = 0.0, DeltaY = 0.0;
	PC->GetInputMouseDelta(DeltaX, DeltaY);
	if (DeltaX == 0.0 && DeltaY == 0.0)
	{
		return;
	}
	const WWSettings::FControls& Controls = WWSettings::Controls();
	const float Speed = LookSensitivity * 10.f * Controls.MouseSpeed;
	FRotator Rotation = PC->GetControlRotation();
	Rotation.Yaw += DeltaX * Speed;
	Rotation.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Rotation.Pitch) + DeltaY * Speed * (Controls.bInvertY ? -1.f : 1.f), -85.f, 85.f);
	Rotation.Roll = 0.f;
	PC->SetControlRotation(Rotation);
}

void AWWWizardCharacter::HandleMovement(APlayerController* PC)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();

	if (PC->WasInputKeyJustPressed(EKeys::F))
	{
		Move->SetMovementMode(Move->IsFlying() ? MOVE_Falling : MOVE_Flying);
	}

	const bool bFlying = Move->IsFlying();
	const bool bSprint = PC->IsInputKeyDown(EKeys::LeftShift);
	Move->MaxWalkSpeed = bSprint ? SprintSpeed : WalkSpeed;
	Move->MaxFlySpeed = bSprint ? FlySprintSpeed : FlySpeed;

	const FRotator Control = PC->GetControlRotation();
	const FRotator YawOnly(0.f, Control.Yaw, 0.f);
	const FVector Forward = bFlying ? Control.Vector() : YawOnly.Vector();
	const FVector Right = FRotationMatrix(YawOnly).GetUnitAxis(EAxis::Y);

	const float ForwardAxis = (PC->IsInputKeyDown(EKeys::W) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::S) ? 1.f : 0.f);
	const float RightAxis = (PC->IsInputKeyDown(EKeys::D) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::A) ? 1.f : 0.f);
	if (ForwardAxis != 0.f) { AddMovementInput(Forward, ForwardAxis); }
	if (RightAxis != 0.f) { AddMovementInput(Right, RightAxis); }

	if (bFlying)
	{
		const float UpAxis = (PC->IsInputKeyDown(EKeys::SpaceBar) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::LeftControl) ? 1.f : 0.f);
		if (UpAxis != 0.f) { AddMovementInput(FVector::UpVector, UpAxis); }
	}
	else
	{
		if (PC->WasInputKeyJustPressed(EKeys::SpaceBar)) { Jump(); }
		if (PC->WasInputKeyJustReleased(EKeys::SpaceBar)) { StopJumping(); }
		FVector Want = Forward * ForwardAxis + Right * RightAxis;
		Want.Z = 0.f;
		if (Move->IsMovingOnGround() && Want.SizeSquared() > 0.25f)
		{
			EaseThroughDoorways(Want.GetSafeNormal(), GetWorld()->GetDeltaSeconds());
		}
		else
		{
			DoorPush = 0.f;
		}
	}
}

bool AWWWizardCharacter::DoorAssistOn()
{
	static const bool bOn = !FParse::Param(FCommandLine::Get(), TEXT("WWNoDoorAssist"));
	return bOn;
}

void AWWWizardCharacter::EaseThroughDoorways(const FVector& Want, float DeltaSeconds)
{
	// The wizard is 68 cm wide and doorways 110-130 cm, so a player walking at one a little off its middle meets the
	// jamb and stops. When a built piece blocks the way straight ahead but a short step to one side opens a way on
	// through (a doorway, not just a corner), the wizard is eased sideways into it. Steps under 45 cm don't count: the
	// test shape starts above them.
	UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float Half = Capsule->GetScaledCapsuleHalfHeight();
	const float Lift = 24.f;
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius - 1.f, Half - Lift);
	FCollisionQueryParams Query(FName(TEXT("WizardDoorway")), false, this);
	const FVector Start = GetActorLocation() + FVector(0.f, 0.f, Lift + 2.f);
	FHitResult Hit;
	if (!World->SweepSingleByChannel(Hit, Start, Start + Want * 40.f, FQuat::Identity, ECC_Pawn, Shape, Query)
		|| Hit.ImpactNormal.Z > 0.5f || FVector::DotProduct(Hit.ImpactNormal, -Want) < 0.25f)
	{
		DoorPush = 0.f;
		return;
	}
	AWWBuildPiece* Piece = Cast<AWWBuildPiece>(Hit.GetActor());
	if (!Piece)
	{
		DoorPush = 0.f;
		return;
	}

	// An ordinary closed door opens when walked into (the R key still opens and shuts it). A door bound by an
	// enchantment stays shut without a word: a bookshelf door must not give itself away by saying it is a door.
	if (Piece->GetOpens() == WWMechanisms::Door && !Piece->IsOpen() && Piece->GetTrigger() < 0)
	{
		DoorPush = DoorPushed.Get() == Piece ? DoorPush + DeltaSeconds : DeltaSeconds;
		DoorPushed = Piece;
		UWWMechanismSubsystem* Mechanisms = UWWMechanismSubsystem::Get(this);
		if (Mechanisms && DoorPush > 0.25f && !UWWMechanismSubsystem::IsBound(Piece))
		{
			Mechanisms->Use(Piece, Satchel);
			DoorPush = 0.f;
		}
		return;
	}
	DoorPush = 0.f;
	if (!DoorAssistOn())
	{
		return;
	}

	// The nearest side step (up to 55 cm) from which the way runs on for 90 cm.
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Want);
	const float Lean = FVector::DotProduct(Hit.ImpactNormal, Side);   // the jamb's own push, to break ties
	for (float Offset = 8.f; Offset <= 56.f; Offset += 8.f)
	{
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			const float Sign = (Pass == 0) == (Lean >= 0.f) ? 1.f : -1.f;
			const FVector To = Start + Side * (Offset * Sign);
			FHitResult Ignore;
			if (World->SweepSingleByChannel(Ignore, Start, To, FQuat::Identity, ECC_Pawn, Shape, Query)
				|| World->SweepSingleByChannel(Ignore, To, To + Want * 90.f, FQuat::Identity, ECC_Pawn, Shape, Query))
			{
				continue;
			}
			AddMovementInput(Side * Sign, 1.f);
			++DoorAssists;
			return;
		}
	}
}

void AWWWizardCharacter::HandleSystemKeys(APlayerController* PC)
{
	// The title and the pause menu take the keyboard (the playtests press keys in the game, so they arrive here too):
	// Esc goes back a page or resumes; on the pause menu's first page Enter saves and quits, N quits without saving.
	if (bTitleOpen || bPauseOpen)
	{
		if (PC->WasInputKeyJustPressed(EKeys::Escape))
		{
			if (MenuScreen) { MenuScreen->HandleKey(EKeys::Escape); }
		}
		else if (bPauseOpen && MenuScreen && MenuScreen->GetPage() == UWWMenuWidget::EPage::Main
			&& (PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::N)))
		{
			LeaveGame(PC->WasInputKeyJustPressed(EKeys::Enter));
		}
		return;
	}
	static const FKey SpellKeys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	AWWGameMode* Mode = AWWGameMode::Get(this);
	AWWPuzzleManager* Mysteries = Mode ? Mode->GetPuzzles() : nullptr;
	const bool bRiddleOpen = Mysteries && Mysteries->GetOpenRiddle();
	for (int32 I = 0; I < UE_ARRAY_COUNT(SpellKeys); ++I)
	{
		if (PC->WasInputKeyJustPressed(SpellKeys[I]))
		{
			// While a speaking stone is waiting, the number keys give the answer instead.
			if (IsAnyPanelOpen())
			{
			}
			else if (bRiddleOpen)
			{
				if (I < 4) { Mysteries->AnswerRiddle(I); }
			}
			else
			{
				Spellbook->SelectSpell(I);
			}
		}
	}

	// Wardrobe and mirror.
	if (PC->WasInputKeyJustPressed(EKeys::I) && !Satchel->IsOpen() && !(bPanelAtFrameStart && !Wardrobe->IsPanelOpen()))
	{
		if (Wardrobe->GetPanel() == EWWPanel::Wardrobe) { Wardrobe->ClosePanel(); }
		else if (!Wardrobe->IsPanelOpen()) { Wardrobe->OpenPanel(EWWPanel::Wardrobe); }
	}
	if (PC->WasInputKeyJustPressed(EKeys::P) && !Satchel->IsOpen() && !(bPanelAtFrameStart && !Wardrobe->IsPanelOpen()))
	{
		if (Wardrobe->GetPanel() == EWWPanel::Looks) { Wardrobe->ClosePanel(); }
		else if (!Wardrobe->IsPanelOpen()) { Wardrobe->OpenPanel(EWWPanel::Looks); }
	}
	// The satchel (it closes itself on U while open, so U opens it only when no panel began the frame open).
	if (PC->WasInputKeyJustPressed(EKeys::U) && !bPanelAtFrameStart && !IsAnyPanelOpen())
	{
		Satchel->Open();
	}

	// Grimoire and learning.
	// The grimoire and the new-world menu are screens with the mouse (UI/WWGrimoireWidget, UI/WWNewWorldWidget). While one
	// is open the keyboard goes to it, so these keys arrive here only from the playtests, which press keys in the game.
	const bool bOtherPanel = Wardrobe->IsPanelOpen() || Satchel->IsOpen();
	if (PC->WasInputKeyJustPressed(EKeys::J) && !bNewWorldMenuOpen && !bOtherPanel) { Knowledge->ToggleGrimoire(); }
	if (PC->WasInputKeyJustPressed(EKeys::K)) { Knowledge->CycleMode(); }

	if (PC->WasInputKeyJustPressed(EKeys::V))
	{
		SetFirstPerson(!bFirstPerson);
	}

	AWWGameMode* GameMode = AWWGameMode::Get(this);
	if (!GameMode)
	{
		return;
	}
	if (AWWAudioDirector* Audio = GameMode->GetAudio())
	{
		// Sound mixer: O opens it, arrow keys pick a channel and set its volume.
		if (PC->WasInputKeyJustPressed(EKeys::O)) { Audio->ToggleMixer(); }
		if (Audio->IsMixerOpen())
		{
			if (PC->WasInputKeyJustPressed(EKeys::Up)) { Audio->MoveMixerRow(-1); }
			if (PC->WasInputKeyJustPressed(EKeys::Down)) { Audio->MoveMixerRow(1); }
			if (PC->WasInputKeyJustPressed(EKeys::Left)) { Audio->AdjustMixerRow(-0.05f); }
			if (PC->WasInputKeyJustPressed(EKeys::Right)) { Audio->AdjustMixerRow(0.05f); }
		}
	}

	// F5-F7 are the game's save keys. In non-shipping builds the engine also binds F5 to the
	// shader-complexity debug view, which turned the screen green and red on every save.
	if (PC->PlayerInput)
	{
		PC->PlayerInput->DebugExecBindings.RemoveAll([](const FKeyBind& Bind)
		{
			return Bind.Key == EKeys::F5 || Bind.Key == EKeys::F6 || Bind.Key == EKeys::F7 || Bind.Key == EKeys::F8;
		});
	}
	if (PC->WasInputKeyJustPressed(EKeys::F5)) { GameMode->SaveWorld(); }
	if (PC->WasInputKeyJustPressed(EKeys::F6)) { GameMode->LoadWorld(); }
	if (PC->WasInputKeyJustPressed(EKeys::F7) && !bOtherPanel && !Knowledge->IsGrimoireOpen()) { SetNewWorldMenuOpen(!bNewWorldMenuOpen); }
	if (PC->WasInputKeyJustPressed(EKeys::M)) { GameMode->CycleRuleset(); }

	// Esc closes an open panel, or opens the pause menu (resume, save, settings, the title, quit).
	if (PC->WasInputKeyJustPressed(EKeys::Escape))
	{
		if (bNewWorldMenuOpen)
		{
			SetNewWorldMenuOpen(false);
		}
		else if (Knowledge->IsGrimoireOpen())
		{
			Knowledge->SetGrimoireOpen(false);
		}
		else if (Satchel->IsOpen())
		{
			Satchel->Close();
		}
		else if (Wardrobe->IsPanelOpen())
		{
			Wardrobe->ClosePanel();
		}
		else
		{
			bPauseOpen = true;
		}
	}
	if (PC->WasInputKeyJustPressed(EKeys::F8))
	{
		const WWGraphics::EPreset Preset = WWGraphics::Next(WWGraphics::Current());
		WWGraphics::Apply(Preset);
		GameMode->ShowMessage(FString::Printf(TEXT("Graphics: %s"), WWGraphics::Name(Preset)), 2.5f);
	}

	if (AWWEnvironment* Environment = GameMode->GetEnvironment())
	{
		if (PC->WasInputKeyJustPressed(EKeys::T))
		{
			Environment->AdvanceTime(1.f);
		}
		if (PC->WasInputKeyJustPressed(EKeys::RightBracket))
		{
			Environment->TimeScale = FMath::Clamp(Environment->TimeScale <= 0.f ? 1.f : Environment->TimeScale * 2.f, 0.f, 256.f);
			GameMode->ShowMessage(FString::Printf(TEXT("Time flows at x%.0f"), Environment->TimeScale), 2.f);
		}
		if (PC->WasInputKeyJustPressed(EKeys::LeftBracket))
		{
			Environment->TimeScale = Environment->TimeScale <= 1.f ? 0.f : Environment->TimeScale * 0.5f;
			GameMode->ShowMessage(Environment->TimeScale <= 0.f ? FString(TEXT("Time stands still")) : FString::Printf(TEXT("Time flows at x%.0f"), Environment->TimeScale), 2.f);
		}
	}
}

void AWWWizardCharacter::BuildSpellContext(APlayerController* PC, FWWSpellContext& OutContext) const
{
	AWWGameMode* GameMode = AWWGameMode::Get(this);
	OutContext.Caster = const_cast<AWWWizardCharacter*>(this);
	OutContext.GameMode = GameMode;
	OutContext.Terrain = GameMode ? GameMode->GetTerrain() : nullptr;
	OutContext.Vegetation = GameMode ? GameMode->GetVegetation() : nullptr;
	OutContext.Audio = GameMode ? GameMode->GetAudio() : nullptr;
	OutContext.World = GetWorld();

	OutContext.ViewLocation = Camera->GetComponentLocation();
	OutContext.ViewDirection = PC->GetControlRotation().Vector();

	// In third person, start the aim ray level with the wizard so it cannot hit things behind them.
	const float Skip = bFirstPerson ? 0.f : FMath::Max(0.f, FVector::DotProduct(GetActorLocation() - OutContext.ViewLocation, OutContext.ViewDirection));
	const FVector Start = OutContext.ViewLocation + OutContext.ViewDirection * Skip;
	const FVector End = Start + OutContext.ViewDirection * GAimTraceLength;
	FCollisionQueryParams Query(FName(TEXT("WizardAim")), false, this);
	OutContext.bHasAim = GetWorld()->LineTraceSingleByChannel(OutContext.Aim, Start, End, ECC_Visibility, Query);

	FWWSpellInput& In = OutContext.Input;
	In.bPrimaryDown = PC->IsInputKeyDown(EKeys::LeftMouseButton);
	In.bPrimaryPressed = PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
	In.bPrimaryReleased = PC->WasInputKeyJustReleased(EKeys::LeftMouseButton);
	In.bSecondaryDown = PC->IsInputKeyDown(EKeys::RightMouseButton);
	In.bSecondaryPressed = PC->WasInputKeyJustPressed(EKeys::RightMouseButton);
	In.bTertiaryPressed = PC->WasInputKeyJustPressed(EKeys::MiddleMouseButton);
	const bool bShift = PC->IsInputKeyDown(EKeys::LeftShift);
	// Tab steps through modes, except with Conjure or Summon Structure in hand (it opens the build menu) and with
	// Enchant (the puzzle map).
	const bool bTab = PC->WasInputKeyJustPressed(EKeys::Tab) && !IsBuildSpellSelected() && !IsEnchantSelected();
	In.bNextMode = bTab && !bShift;
	In.bPrevMode = bTab && bShift;
	In.bToggleSnap = PC->WasInputKeyJustPressed(EKeys::G);
	In.Wheel = (PC->WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1.f : 0.f) - (PC->WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1.f : 0.f);
	In.Rotate = (PC->IsInputKeyDown(EKeys::E) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::Q) ? 1.f : 0.f);
	In.Scale = (PC->IsInputKeyDown(EKeys::C) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::Z) ? 1.f : 0.f);

	if (Scripted.bActive)
	{
		OutContext.Input = Scripted.Input;
		OutContext.bHasAim = false;
		if (!Scripted.bNoAim && OutContext.Terrain)
		{
			const FVector Target(Scripted.Aim.X, Scripted.Aim.Y, OutContext.Terrain->GetHeightAt(Scripted.Aim.X, Scripted.Aim.Y));
			OutContext.ViewLocation = Target + FVector(-700.f, -700.f, 1500.f);
			OutContext.ViewDirection = (Target - OutContext.ViewLocation).GetSafeNormal();
			OutContext.bHasAim = GetWorld()->LineTraceSingleByChannel(OutContext.Aim, OutContext.ViewLocation,
				Target + OutContext.ViewDirection * 3000.f, ECC_Visibility, Query);
		}
		FWWSpellInput& Once = const_cast<AWWWizardCharacter*>(this)->Scripted.Input;
		Once.bPrimaryPressed = Once.bPrimaryReleased = Once.bSecondaryPressed = Once.bTertiaryPressed = false;
		Once.bNextMode = Once.bPrevMode = Once.bToggleSnap = false;
		Once.Wheel = 0.f;
	}
}

void AWWWizardCharacter::SetFirstPerson(bool bInFirstPerson)
{
	bFirstPerson = bInFirstPerson;
	CameraBoom->TargetArmLength = bFirstPerson ? 0.f : GThirdPersonArm;
	CameraBoom->SocketOffset = bFirstPerson ? FVector::ZeroVector : FVector(0.f, 55.f, 20.f);
	CameraBoom->bDoCollisionTest = !bFirstPerson;
	CameraBoom->bEnableCameraLag = !bFirstPerson;
	for (UStaticMeshComponent* Part : { Robe.Get(), Head.Get(), HatBrim.Get(), Hat.Get() })
	{
		Part->SetOwnerNoSee(bFirstPerson);
	}
	GetMesh()->SetOwnerNoSee(bFirstPerson);
	if (bHuman)
	{
		Dresser->SetOwnerNoSee(bFirstPerson);
	}
}

void AWWWizardCharacter::UpdateStudioView(APlayerController* PC, float DeltaSeconds)
{
	// The title screen shows the wizard from the front, beside its column (and the new-world page's man or woman).
	const bool bWant = bHuman && (Wardrobe->WantsStudioView() || bTitleOpen);
	// 0 the wardrobe's framing, 1 the title's (the whole figure), 2 the new-world page's (close: who walks into it).
	const int32 Framing = !bTitleOpen || Wardrobe->WantsStudioView() ? 0
		: (MenuScreen && MenuScreen->GetPage() == UWWMenuWidget::EPage::NewWorld ? 2 : 1);
	if (bWant && (!bStudio || StudioOpenCount != Wardrobe->GetOpenCount() || StudioFraming != Framing))
	{
		// Turn the camera round to the wizard's front, a little above, close enough to see the cloth.
		if (!bStudio)
		{
			bStudioWasFirstPerson = bFirstPerson;
			if (bFirstPerson) { SetFirstPerson(false); }
		}
		bStudio = true;
		StudioOpenCount = Wardrobe->GetOpenCount();
		bUseControllerRotationYaw = false;
		// Whole figure in view, standing to the right of the panel on the left of the screen.
		CameraBoom->TargetArmLength = 330.f;
		CameraBoom->SocketOffset = FVector(0.f, -95.f, 25.f);
		Staff->SetVisibility(false);
		StaffOrb->SetVisibility(false);
		CameraBoom->bEnableCameraLag = false;
		// Walls still stop the camera (a thin probe, so the arm slips past table legs and rails).
		CameraBoom->bDoCollisionTest = true;
		CameraBoom->ProbeSize = 4.f;
		PC->SetControlRotation(FRotator(-6.f, GetActorRotation().Yaw + 180.f, 0.f));
		StudioFraming = Framing;
		// The arm turns about a point 160 cm over the feet: the view's line passes the wizard at 160 cm + the offset's
		// height, and the camera stands arm x sin(pitch) below that. Both menu views look from below a hat's brim, so
		// the face shows (from 1.9-2.2 m up, as at first, the brim hid it and the hat's crown filled the picture).
		auto Frame = [&](float Arm, float Side, float LookAt, float CameraAt, float Round)
		{
			CameraBoom->TargetArmLength = Arm;
			CameraBoom->SocketOffset = FVector(0.f, Side, LookAt - 160.f);
			const float Pitch = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp((LookAt - CameraAt) / Arm, -0.5f, 0.5f)));
			PC->SetControlRotation(FRotator(Pitch, GetActorRotation().Yaw + Round, 0.f));
		};
		if (Framing == 1)
		{
			// The title: the whole figure, head to boots, from chest height; right of the title's column, the land behind.
			Frame(430.f, -125.f, 105.f, 145.f, 180.f);
		}
		else if (Framing == 2)
		{
			// Choosing a man or a woman: close, three-quarters on, from just under the eyes.
			Frame(185.f, -62.f, 122.f, 132.f, 155.f);
		}
		FindStudioRoom(PC);
	}
	else if (!bWant && bStudio)
	{
		bStudio = false;
		CameraBoom->bDoCollisionTest = true;
		CameraBoom->ProbeSize = 12.f;
		Staff->SetVisibility(true);
		StaffOrb->SetVisibility(true);
		bUseControllerRotationYaw = true;
		PC->SetControlRotation(FRotator(0.f, GetActorRotation().Yaw, 0.f));
		SetFirstPerson(bStudioWasFirstPerson);
	}
	if (bStudio)
	{
		// Q / E walk the camera round, like turning a dress form.
		const float Turn = (PC->IsInputKeyDown(EKeys::E) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::Q) ? 1.f : 0.f);
		if (Turn != 0.f)
		{
			FRotator R = PC->GetControlRotation();
			R.Yaw += Turn * 90.f * DeltaSeconds;
			PC->SetControlRotation(R);
		}
	}
}

void AWWWizardCharacter::FindStudioRoom(APlayerController* PC)
{
	// The studio view turns to the wizard's front; with a wall there the arm stops at his face and the picture is all hat
	// and hair. Look round, nearest side first, for a side the camera has room on (swept as the boom's own probe sweeps).
	UWorld* World = GetWorld();
	if (!World || !PC || !CameraBoom)
	{
		return;
	}
	const FRotator Wanted = PC->GetControlRotation();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(WWStudioRoom), false, this);
	const FCollisionShape Probe = FCollisionShape::MakeSphere(CameraBoom->ProbeSize);
	const FVector Pivot = CameraBoom->GetComponentLocation() + CameraBoom->TargetOffset;
	auto Room = [&](float Yaw)
	{
		const FRotator R(Wanted.Pitch, Yaw, 0.f);
		const FVector End = Pivot - R.Vector() * CameraBoom->TargetArmLength + FRotationMatrix(R).TransformVector(CameraBoom->SocketOffset);
		FHitResult Hit;
		return World->SweepSingleByChannel(Hit, Pivot, End, FQuat::Identity, CameraBoom->ProbeChannel, Probe, Params) ? Hit.Time : 1.f;
	};
	const float Enough = 0.8f;
	float Best = Room(Wanted.Yaw);
	if (Best >= Enough)
	{
		return;
	}
	float BestYaw = Wanted.Yaw;
	for (const float Step : { 30.f, -30.f, 60.f, -60.f, 90.f, -90.f, 120.f, -120.f, 150.f, -150.f, 180.f })
	{
		const float Here = Room(Wanted.Yaw + Step);
		if (Here > Best + 0.05f)
		{
			Best = Here;
			BestYaw = Wanted.Yaw + Step;
		}
		if (Here >= Enough)
		{
			break;
		}
	}
	PC->SetControlRotation(FRotator(Wanted.Pitch, BestYaw, Wanted.Roll));
}

bool AWWWizardCharacter::IsAnyPanelOpen() const
{
	return Wardrobe->IsPanelOpen() || Satchel->IsOpen() || IsScreenOpen();
}

bool AWWWizardCharacter::IsScreenOpen() const
{
	return bTitleOpen || bPauseOpen || Knowledge->IsGrimoireOpen() || bNewWorldMenuOpen || bBuildMenuOpen || EnchantTarget.IsValid() || WordTarget.IsValid() || bPuzzleMapOpen;
}

void AWWWizardCharacter::OpenTitle(bool bHasSave)
{
	bTitleOpen = true;
	bTitleHasSave = bHasSave;
}

void AWWWizardCharacter::LeaveGame(bool bSave)
{
	AWWGameMode* GameMode = AWWGameMode::Get(this);
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (bSave && GameMode && !GameMode->SaveWorld())
	{
		if (MenuScreen && MenuScreen->IsInViewport()) { MenuScreen->SetStatus(TEXT("Saving failed, so the game stays open: see the log.")); }
		else if (GameMode) { GameMode->ShowMessage(TEXT("Saving failed, so the game stays open. See the log."), 6.f); }
		return;
	}
	UE_LOG(LogArcane, Log, TEXT("Quit requested by the player (%s)."), bSave ? TEXT("saved first") : TEXT("not saved"));
	UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
}

void AWWWizardCharacter::OpenEnchantScreen(AWWBuildPiece* Piece)
{
	EnchantTarget = Piece;
}

void AWWWizardCharacter::OpenPuzzleMap(const FVector& Centre)
{
	MapCentre = Centre;
	bMapKeepView = false;
	bPuzzleMapOpen = true;
}

bool AWWWizardCharacter::IsEnchantSelected() const
{
	return Spellbook && Cast<UWWSpell_Enchant>(Spellbook->GetSelectedSpell()) != nullptr;
}

bool AWWWizardCharacter::IsBuildSpellSelected() const
{
	const UWWSpell* Spell = Spellbook ? Spellbook->GetSelectedSpell() : nullptr;
	return Spell && (Spell->IsA<UWWSpell_Conjure>() || Spell->IsA<UWWSpell_SummonStructure>());
}

bool AWWWizardCharacter::HandleMechanisms(APlayerController* PC, const FWWSpellContext& Context)
{
	UWWMechanismSubsystem* Mechanisms = UWWMechanismSubsystem::Get(this);
	const bool bEnchant = Spellbook && Cast<UWWSpell_Enchant>(Spellbook->GetSelectedSpell()) != nullptr;
	// The Enchant spell reaches its settings from across a room; a hand only what is close.
	const float Reach = bEnchant ? 2500.f : 450.f;
	AWWBuildPiece* Piece = Mechanisms && Context.bHasAim && FVector::Dist(GetActorLocation(), Context.Aim.ImpactPoint) < Reach
		? Mechanisms->Aimed(Context.Aim) : nullptr;
	if (!Mechanisms || !Piece)
	{
		return false;
	}
	if (bEnchant)
	{
		AimPrompt = FString::Printf(TEXT("R  enchantment of the %s"), *Piece->GetDisplayName().ToLower());
		if (PC->WasInputKeyJustPressed(EKeys::R))
		{
			EnchantTarget = Piece;
		}
		return true;
	}
	AimPrompt = Mechanisms->Prompt(Piece, Satchel);
	if (PC->WasInputKeyJustPressed(EKeys::R) && Mechanisms->Use(Piece, Satchel))
	{
		WordTarget = Piece;
	}
	return !AimPrompt.IsEmpty();
}

void AWWWizardCharacter::SetNewWorldMenuOpen(bool bOpen)
{
	bNewWorldMenuOpen = bOpen;
	if (bOpen)
	{
		Knowledge->SetGrimoireOpen(false);
	}
}

void AWWWizardCharacter::BeginAnew(const TArray<FName>& Known)
{
	LastNewWizardKnowledge = Known;
	Knowledge->BeginAnew(Known);
	Satchel->NewSatchel();
	// A new wizard of the same kind: a woman stays a woman, Ashroad stays himself.
	Wardrobe->NewWardrobe(Wardrobe->GetWho());
	UE_LOG(LogArcane, Log, TEXT("A new wizard begins, knowing %d ideas."), Known.Num());
}

void AWWWizardCharacter::SyncScreens(APlayerController* PC)
{
	// One screen at a time, in this order: the new-world menu, the grimoire, a piece's enchantment, the lectern's
	// word line, the build menu. A screen that gives way to a higher one is closed, not hidden behind it.
	if (bNewWorldMenuOpen && Knowledge->IsGrimoireOpen())
	{
		Knowledge->SetGrimoireOpen(false);
	}
	if (WordTarget.IsValid() && FVector::Dist(GetActorLocation(), WordTarget->GetActorLocation()) > 900.f)
	{
		WordTarget.Reset();
	}
	int32 Want = 0;
	if (bTitleOpen || bPauseOpen)
	{
		// The menus come before everything: whatever else was open is closed.
		Want = bTitleOpen ? 8 : 7;
		bPauseOpen = bPauseOpen && !bTitleOpen;
		bNewWorldMenuOpen = false;
		if (Knowledge->IsGrimoireOpen()) { Knowledge->SetGrimoireOpen(false); }
		if (Satchel->IsOpen()) { Satchel->Close(); }
		if (Wardrobe->IsPanelOpen()) { Wardrobe->ClosePanel(); }
	}
	else if (bNewWorldMenuOpen) { Want = 1; }
	else if (Knowledge->IsGrimoireOpen()) { Want = 2; }
	else if (EnchantTarget.IsValid()) { Want = 3; }
	else if (WordTarget.IsValid()) { Want = 4; }
	else if (bBuildMenuOpen) { Want = 5; }
	else if (bPuzzleMapOpen) { Want = 6; }
	if (Want != 0)
	{
		if (Want != 3) { EnchantTarget.Reset(); }
		if (Want != 4) { WordTarget.Reset(); }
		if (Want != 5) { bBuildMenuOpen = false; }
		if (Want != 6) { bPuzzleMapOpen = false; }
	}
	if (Want != 3) { bMapUnderEnchant = false; }
	auto WidgetOf = [this](int32 Screen) -> UUserWidget*
	{
		switch (Screen)
		{
		case 1: return NewWorldScreen;
		case 2: return GrimoireScreen;
		case 3: return EnchantScreen;
		case 4: return WordScreen;
		case 5: return BuildMenuScreen;
		case 6: return PuzzleMapScreen;
		case 7: case 8: return MenuScreen;
		default: return nullptr;
		}
	};
	// The pause menu stops the world (the title does not: the world lives behind it).
	if (UGameplayStatics::IsGamePaused(this) != (Want == 7))
	{
		UGameplayStatics::SetGamePaused(this, Want == 7);
	}
	UUserWidget* Shown = WidgetOf(ShownScreen);
	const bool bShownUp = Shown && Shown->IsInViewport();
	// The enchantment screen follows the piece aimed at: R on another piece while it is open shows that one.
	const bool bOtherPiece = Want == 3 && ShownScreen == 3 && EnchantScreen && EnchantScreen->GetPiece() != EnchantTarget.Get();
	if (Want == ShownScreen && (Want == 0 || bShownUp) && !bOtherPiece)
	{
		// Keep the keyboard on the open screen (a widget that had it may have been rebuilt away).
		if (Shown && !Shown->HasKeyboardFocus() && !Shown->HasFocusedDescendants())
		{
			Shown->SetFocus();
		}
		return;
	}

	if (bShownUp)
	{
		Shown->RemoveFromParent();
	}
	TWeakObjectPtr<AWWWizardCharacter> WeakThis(this);
	auto Resync = [WeakThis]()
	{
		if (WeakThis.IsValid())
		{
			if (APlayerController* P = Cast<APlayerController>(WeakThis->GetController())) { WeakThis->SyncScreens(P); }
		}
	};
	UWidget* Focus = nullptr;
	switch (Want)
	{
	case 1:
		if (!NewWorldScreen)
		{
			NewWorldScreen = CreateWidget<UWWNewWorldWidget>(PC, UWWNewWorldWidget::StaticClass());
			NewWorldScreen->OnDone = [WeakThis, Resync](bool bWoven)
			{
				if (!WeakThis.IsValid()) { return; }
				if (bWoven) { WeakThis->LastNewWizardKnowledge = WeakThis->NewWorldScreen->GetTicked(); }
				WeakThis->bNewWorldMenuOpen = false;
				Resync();
			};
			LastNewWizardKnowledge.Reset();
			for (int32 I = 0; I < WWKnowledge::GNumTopics; ++I)
			{
				if (WWKnowledge::GTopics[I].bStarting) { LastNewWizardKnowledge.Add(FName(ANSI_TO_TCHAR(WWKnowledge::GTopics[I].Id))); }
			}
		}
		NewWorldScreen->AddToViewport(60);
		NewWorldScreen->Open(LastNewWizardKnowledge);
		Focus = NewWorldScreen;
		break;
	case 2:
		if (!GrimoireScreen)
		{
			GrimoireScreen = CreateWidget<UWWGrimoireWidget>(PC, UWWGrimoireWidget::StaticClass());
			GrimoireScreen->Setup(Knowledge);
		}
		GrimoireScreen->AddToViewport(50);
		GrimoireScreen->Refresh();
		Focus = GrimoireScreen;
		break;
	case 3:
		if (!EnchantScreen)
		{
			EnchantScreen = CreateWidget<UWWEnchantWidget>(PC, UWWEnchantWidget::StaticClass());
			EnchantScreen->OnDone = [WeakThis, Resync]()
			{
				if (!WeakThis.IsValid()) { return; }
				WeakThis->EnchantTarget.Reset();
				if (WeakThis->bMapUnderEnchant)
				{
					WeakThis->bPuzzleMapOpen = true;
					WeakThis->bMapKeepView = true;
				}
				Resync();
			};
			EnchantScreen->OnMap = [WeakThis, Resync]()
			{
				if (!WeakThis.IsValid()) { return; }
				AWWBuildPiece* Piece = WeakThis->EnchantTarget.Get();
				const bool bBack = WeakThis->bMapUnderEnchant;
				WeakThis->OpenPuzzleMap(Piece ? Piece->GetActorLocation() : WeakThis->GetActorLocation());
				WeakThis->bMapKeepView = bBack;
				WeakThis->EnchantTarget.Reset();
				Resync();
			};
		}
		EnchantScreen->AddToViewport(45);
		EnchantScreen->Open(EnchantTarget.Get(), Satchel);
		Focus = EnchantScreen;
		break;
	case 4:
		if (!WordScreen)
		{
			WordScreen = CreateWidget<UWWWordWidget>(PC, UWWWordWidget::StaticClass());
			WordScreen->OnDone = [WeakThis, Resync](const TOptional<FString>& Word)
			{
				if (!WeakThis.IsValid()) { return; }
				AWWBuildPiece* Lectern = WeakThis->WordTarget.Get();
				WeakThis->WordTarget.Reset();
				if (Word.IsSet() && Lectern)
				{
					if (UWWMechanismSubsystem* Mechanisms = UWWMechanismSubsystem::Get(Lectern)) { Mechanisms->Say(Lectern, Word.GetValue()); }
				}
				Resync();
			};
		}
		WordScreen->AddToViewport(45);
		WordScreen->Open();
		Focus = WordScreen->GetWordBox();   // the player types the word straight away
		break;
	case 5:
		if (!BuildMenuScreen)
		{
			BuildMenuScreen = CreateWidget<UWWBuildMenuWidget>(PC, UWWBuildMenuWidget::StaticClass());
			BuildMenuScreen->OnPick = [WeakThis, Resync](int32 Index)
			{
				if (!WeakThis.IsValid()) { return; }
				UWWSpell* Spell = WeakThis->Spellbook->GetSelectedSpell();
				if (Index >= 0)
				{
					if (UWWSpell_Conjure* Conjure = Cast<UWWSpell_Conjure>(Spell)) { Conjure->SetPieceIndex(Index); }
					else if (UWWSpell_SummonStructure* Summon = Cast<UWWSpell_SummonStructure>(Spell)) { Summon->SetStructureIndex(Index); }
				}
				WeakThis->bBuildMenuOpen = false;
				Resync();
			};
		}
		{
			UWWSpell* Spell = Spellbook->GetSelectedSpell();
			const UWWSpell_SummonStructure* Summon = Cast<UWWSpell_SummonStructure>(Spell);
			const UWWSpell_Conjure* Conjure = Cast<UWWSpell_Conjure>(Spell);
			BuildMenuScreen->AddToViewport(45);
			BuildMenuScreen->Open(Summon != nullptr, Summon ? Summon->GetStructureIndex() : (Conjure ? Conjure->GetPieceIndex() : -1));
		}
		Focus = BuildMenuScreen->GetFindBox();   // typing finds by name straight away
		break;
	case 6:
		if (!PuzzleMapScreen)
		{
			PuzzleMapScreen = CreateWidget<UWWPuzzleMapScreen>(PC, UWWPuzzleMapScreen::StaticClass());
			PuzzleMapScreen->OnDone = [WeakThis, Resync]()
			{
				if (WeakThis.IsValid()) { WeakThis->bPuzzleMapOpen = false; Resync(); }
			};
			PuzzleMapScreen->OnOpenPiece = [WeakThis, Resync](AWWBuildPiece* Piece)
			{
				if (!WeakThis.IsValid() || !Piece) { return; }
				WeakThis->bPuzzleMapOpen = false;
				WeakThis->EnchantTarget = Piece;
				WeakThis->bMapUnderEnchant = true;
				Resync();
			};
		}
		PuzzleMapScreen->AddToViewport(45);
		PuzzleMapScreen->Open(MapCentre, bMapKeepView);
		bMapKeepView = false;
		Focus = PuzzleMapScreen;
		break;
	case 7:
	case 8:
		if (!MenuScreen)
		{
			MenuScreen = CreateWidget<UWWMenuWidget>(PC, UWWMenuWidget::StaticClass());
			MenuScreen->OnResume = [WeakThis, Resync]()
			{
				if (!WeakThis.IsValid()) { return; }
				if (WeakThis->bTitleOpen)
				{
					if (AWWGameMode* Mode = AWWGameMode::Get(WeakThis.Get()))
					{
						Mode->ShowMessage(WeakThis->bTitleHasSave ? TEXT("World restored. Welcome back, Worldweaver.") : TEXT("A new world awaits. Shape it as you will."), 6.f);
					}
				}
				WeakThis->bTitleOpen = false;
				WeakThis->bPauseOpen = false;
				Resync();
			};
			MenuScreen->OnSave = [WeakThis]()
			{
				AWWGameMode* Mode = WeakThis.IsValid() ? AWWGameMode::Get(WeakThis.Get()) : nullptr;
				if (Mode && WeakThis->MenuScreen)
				{
					WeakThis->MenuScreen->SetStatus(Mode->SaveWorld() ? TEXT("The world is saved.") : TEXT("Saving failed: see the log."));
				}
			};
			MenuScreen->OnToTitle = [WeakThis, Resync]()
			{
				AWWGameMode* Mode = WeakThis.IsValid() ? AWWGameMode::Get(WeakThis.Get()) : nullptr;
				if (!Mode) { return; }
				if (!Mode->SaveWorld())
				{
					WeakThis->MenuScreen->SetStatus(TEXT("Saving failed, so you stay here: see the log."));
					return;
				}
				WeakThis->bPauseOpen = false;
				WeakThis->OpenTitle(true);
				Resync();
			};
			MenuScreen->OnQuit = [WeakThis](bool bSave)
			{
				if (WeakThis.IsValid()) { WeakThis->LeaveGame(bSave); }
			};
			MenuScreen->OnPreviewLook = [WeakThis](EWWWho Who)
			{
				if (!WeakThis.IsValid()) { return; }
				if (!WeakThis->LookBackup)
				{
					WeakThis->LookBackup = NewObject<UWWSaveGame>(WeakThis.Get());
					WeakThis->Wardrobe->Capture(WeakThis->LookBackup);
					WeakThis->LookBackup->bHasTextiles = true;
				}
				WeakThis->Wardrobe->NewWardrobe(Who);
			};
			MenuScreen->OnCancelLook = [WeakThis]()
			{
				if (WeakThis.IsValid() && WeakThis->LookBackup)
				{
					WeakThis->Wardrobe->Restore(WeakThis->LookBackup);
					WeakThis->LookBackup = nullptr;
				}
			};
			MenuScreen->OnWeave = [WeakThis, Resync](int32 Seed, EWWWho Who)
			{
				AWWGameMode* Mode = WeakThis.IsValid() ? AWWGameMode::Get(WeakThis.Get()) : nullptr;
				if (!Mode) { return; }
				// A new wizard with the usual first ideas, a man, a woman or Ashroad as chosen.
				TArray<FName> Known;
				for (int32 I = 0; I < WWKnowledge::GNumTopics; ++I)
				{
					if (WWKnowledge::GTopics[I].bStarting) { Known.Add(FName(ANSI_TO_TCHAR(WWKnowledge::GTopics[I].Id))); }
				}
				WeakThis->LookBackup = nullptr;
				WeakThis->bTitleOpen = false;
				Mode->NewWorld(Seed, &Known);
				WeakThis->Wardrobe->NewWardrobe(Who);
				Resync();
			};
		}
		MenuScreen->AddToViewport(80);
		MenuScreen->Open(Want == 8 ? UWWMenuWidget::EKind::Title : UWWMenuWidget::EKind::Pause, bTitleHasSave);
		Focus = MenuScreen;
		break;
	default:
		break;
	}
	ShownScreen = Want;

	const bool bAnyScreen = Want != 0;
	PC->FlushPressedKeys();
	if (bAnyScreen)
	{
		FInputModeUIOnly Mode;
		if (Focus) { Mode.SetWidgetToFocus(Focus->TakeWidget()); }
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
	}
	else
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
	bScreenShown = bAnyScreen;
}

void AWWWizardCharacter::HandleGathering(APlayerController* PC, const FWWSpellContext& Context)
{
	if (!Context.bHasAim || FVector::Dist(GetActorLocation(), Context.Aim.ImpactPoint) > 500.f)
	{
		return;
	}
	FWWGatherTarget Target;
	if (!Satchel->FindGathering(Context.Aim, Target))
	{
		return;
	}
	AimPrompt = Satchel->GatherPrompt(Target);
	if (PC->WasInputKeyJustPressed(EKeys::R))
	{
		Satchel->Gather(Target);
	}
}

bool AWWWizardCharacter::HandleStations(APlayerController* PC, const FWWSpellContext& Context)
{
	const bool bClose = Context.bHasAim && FVector::Dist(GetActorLocation(), Context.Aim.ImpactPoint) < 450.f;
	AWWBuildPiece* Piece = bClose ? Cast<AWWBuildPiece>(Context.Aim.GetActor()) : nullptr;
	if (Piece && !Piece->IsGhost() && UWWSatchelComponent::StationFor(Piece->GetDefId()) >= 0)
	{
		// Workbench, hearth and cauldron: the satchel opens on what can be made there.
		const int32 Place = UWWSatchelComponent::StationFor(Piece->GetDefId());
		AimPrompt = UWWSatchelComponent::StationPrompt(Place);
		if (PC->WasInputKeyJustPressed(EKeys::R))
		{
			Satchel->Open(Place, Piece);
		}
		return true;
	}
	if (!Piece || Piece->IsGhost() || UWWWardrobeComponent::PanelFor(Piece->GetDefId()) == EWWPanel::None)
	{
		return false;
	}
	AimPrompt = UWWWardrobeComponent::PromptFor(Piece->GetDefId());
	if (PC->WasInputKeyJustPressed(EKeys::R))
	{
		Wardrobe->OpenPanel(UWWWardrobeComponent::PanelFor(Piece->GetDefId()), Piece);
	}
	return true;
}

void AWWWizardCharacter::Blink(const FWWSpellContext& Context)
{
	// Teleportation: step instantly to the spot being looked at.
	if (!Context.bHasAim)
	{
		return;
	}
	if (!Spellbook->ConsumeMana(15.f))
	{
		if (Context.Audio) { Context.Audio->PlayAt(TEXT("Spell.Fizzle"), GetActorLocation()); }
		return;
	}
	const FVector Target = Context.Aim.ImpactPoint + Context.Aim.ImpactNormal * 60.f + FVector(0.f, 0.f, 110.f);
	if (Context.Audio)
	{
		// Heard at both ends: air rushing in where the wizard was, bursting out where they arrive.
		Context.Audio->PlayAt(TEXT("Spell.Blink.Depart"), GetActorLocation());
		Context.Audio->PlayAt(TEXT("Spell.Blink.Arrive"), Target);
	}
	SetActorLocation(Target, false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->StopMovementImmediately();
	SetCastGlow(Target, FLinearColor(0.6f, 0.4f, 1.f));
}

void AWWWizardCharacter::SetCastGlow(const FVector& Location, const FLinearColor& GlowColor)
{
	bGlowThisFrame = true;
	CastLight->SetWorldLocation(Location);
	// Eased toward white so magic lights the scene in its school's hue instead of a neon gel;
	// a slight shimmer keeps it alive.
	CastLight->SetLightColor(FMath::Lerp(GlowColor, FLinearColor(1.f, 0.97f, 0.92f), 0.25f));
	const float T = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	CastLight->SetIntensity(380.f * (0.9f + 0.1f * FMath::PerlinNoise1D(T * 3.f)));
}

void AWWWizardCharacter::KeepInsideWorld()
{
	const AWWGameMode* GameMode = AWWGameMode::Get(this);
	const AWWTerrain* Terrain = GameMode ? GameMode->GetTerrain() : nullptr;
	if (!Terrain)
	{
		return;
	}
	FVector Location = GetActorLocation();
	const float Limit = Terrain->GetHalfExtent() - 300.f;
	const float Ground = Terrain->GetHeightAt(Location.X, Location.Y);
	const bool bOutside = FMath::Abs(Location.X) > Limit || FMath::Abs(Location.Y) > Limit;
	// Deep under the ground is allowed in a delved room (and its stair), nowhere else.
	const AWWUnderground* Underground = GameMode->GetUnderground();
	const bool bBelowGround = Location.Z < Ground - 400.f && !(Underground && Underground->FindAt(Location, 150.f) != INDEX_NONE);
	if (bOutside || bBelowGround)
	{
		Location.X = FMath::Clamp(Location.X, -Limit, Limit);
		Location.Y = FMath::Clamp(Location.Y, -Limit, Limit);
		if (bBelowGround)
		{
			Location.Z = Terrain->GetHeightAt(Location.X, Location.Y) + 140.f;
			GetCharacterMovement()->StopMovementImmediately();
		}
		SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
	}
}

// ------------------------------------------------------- Mysteries and study

void AWWWizardCharacter::HandleMysteries(APlayerController* PC, const FWWSpellContext& Context)
{
	AWWPuzzleManager* Mysteries = Context.GameMode ? Context.GameMode->GetPuzzles() : nullptr;
	AimPrompt.Reset();
	if (!Mysteries)
	{
		return;
	}

	const bool bClose = Context.bHasAim && FVector::Dist(GetActorLocation(), Context.Aim.ImpactPoint) < 700.f;
	AWWPuzzle* Aimed = bClose ? Cast<AWWPuzzle>(Context.Aim.GetActor()) : nullptr;
	if (Aimed)
	{
		Aimed->MarkDiscovered();
		AimPrompt = Aimed->GetPrompt(Context.Aim.GetComponent());
	}

	// Walking away from a speaking stone ends the conversation.
	if (AWWPuzzle* Riddle = Mysteries->GetOpenRiddle())
	{
		if (FVector::Dist(GetActorLocation(), Riddle->GetActorLocation()) > 900.f || PC->WasInputKeyJustPressed(EKeys::R))
		{
			Mysteries->CloseRiddle();
		}
	}
	else if (Aimed && PC->WasInputKeyJustPressed(EKeys::R))
	{
		Aimed->Interact(Context.Aim.GetComponent());
	}

	if (PC->WasInputKeyJustPressed(EKeys::H))
	{
		if (PC->IsInputKeyDown(EKeys::LeftShift))
		{
			Mysteries->ToggleHints();
		}
		else
		{
			Mysteries->GiveHint(GetActorLocation(), Context.ViewDirection);
		}
	}
	if (PC->WasInputKeyJustPressed(EKeys::B))
	{
		StudySurroundings(Context);
	}
}

void AWWWizardCharacter::StudySurroundings(const FWWSpellContext& Context)
{
	// Observation: the wizard learns from what is actually in front of them.
	static const FName FireplaceId(TEXT("Fireplace"));
	static const FName LanternId(TEXT("Lantern"));
	const bool bNear = Context.bHasAim && FVector::Dist(GetActorLocation(), Context.Aim.ImpactPoint) < 900.f;
	AActor* Seen = bNear ? Context.Aim.GetActor() : nullptr;
	const FVector Here = GetActorLocation();
	const float Ground = Context.Terrain ? Context.Terrain->GetHeightAt(Here.X, Here.Y) : Here.Z;

	static const FName WorkbenchId(TEXT("Workbench"));
	FName Topic;
	if (const AWWBuildPiece* Piece = Cast<AWWBuildPiece>(Seen))
	{
		if (Piece->GetDefId() == FireplaceId || Piece->GetDefId() == LanternId)
		{
			Topic = TEXT("Element.Fire");
			// Once fire is understood, a hearth has more to teach: how a pot simmers or burns over it.
			if (Piece->GetDefId() == FireplaceId && Knowledge->Knows(Topic))
			{
				Topic = TEXT("Cooking.Hearth");
			}
		}
		else if (Piece->GetDefId() == WorkbenchId)
		{
			Topic = TEXT("Craft.Woodwork");
		}
	}
	else if (const AWWPuzzle* Mystery = Cast<AWWPuzzle>(Seen))
	{
		if (Mystery->GetKind() == EWWPuzzleKind::RuneDoor || Mystery->GetKind() == EWWPuzzleKind::Elemental)
		{
			Topic = TEXT("Rune.Numerals");
		}
	}
	// Plants and stones close by: how wood splits, how flint breaks, which leaves are which.
	if (Topic.IsNone() && bNear && Context.Vegetation && (Seen == Context.Vegetation || Seen == Context.Terrain))
	{
		int32 Species = INDEX_NONE, Index = INDEX_NONE;
		if (Context.Vegetation->FindGatherablePlant(FVector2D(Context.Aim.ImpactPoint.X, Context.Aim.ImpactPoint.Y), Species, Index))
		{
			FName PlantTopic;
			switch (static_cast<EWWSpecies>(Species))
			{
			case EWWSpecies::Boulder: PlantTopic = TEXT("Craft.Stonework"); break;
			case EWWSpecies::Wildflower:
			case EWWSpecies::Fern:
			case EWWSpecies::Bush: PlantTopic = TEXT("Herb.Meadow"); break;
			default: PlantTopic = TEXT("Craft.Woodwork"); break;
			}
			if (!Knowledge->Knows(PlantTopic))
			{
				Topic = PlantTopic;
			}
		}
	}
	if (Topic.IsNone() && Context.Terrain)
	{
		const bool bWaterAhead = bNear && Seen == Context.Terrain && Context.Aim.ImpactPoint.Z < Context.Terrain->GetWaterLevel() + 5.f;
		const bool bWading = Ground < Context.Terrain->GetWaterLevel();
		if (bWaterAhead || bWading)
		{
			Topic = TEXT("Element.Water");
		}
		else if (Here.Z - Ground > 1500.f)
		{
			Topic = TEXT("Element.Air");
		}
		else if (bNear && Seen == Context.Terrain && Context.Terrain->GetSurfaceAt(Context.Aim.ImpactPoint.X, Context.Aim.ImpactPoint.Y) == EWWSurface::Rock)
		{
			Topic = TEXT("Element.Earth");
		}
	}

	if (Topic.IsNone() || Knowledge->Knows(Topic))
	{
		if (Context.GameMode)
		{
			Context.GameMode->ShowMessage(Topic.IsNone() ? TEXT("You study what is before you, and find nothing you can put into words yet.")
				: TEXT("You watch a while. It is as you already understood."), 4.f);
		}
		return;
	}
	Knowledge->Learn(Topic, WWKnowledge::Observation);
}
