// Arcane Realms: The Worldweaver
#include "Textiles/WWFigure.h"

#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Game/WWAssets.h"

AWWFigure::AWWFigure()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	// The human mesh faces +Y, as the engine mannequin does; the actor faces +X.
	Body->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Dresser = CreateDefaultSubobject<UWWDresserComponent>(TEXT("Dresser"));
}

bool AWWFigure::HasHuman() const
{
	return Dresser && Dresser->HasHuman();
}

void AWWFigure::Setup(bool bDressForm, const FWWLook& Look)
{
	if (!Dresser->Init(Body, bDressForm))
	{
		return;
	}
	if (!bDressForm)
	{
		UClass* Anim = Cast<UClass>(WWAssets::LoadFirstExisting(UClass::StaticClass(), {
			TEXT("/Game/ArcaneRealms/Characters/Wizard/ABP_Wizard.ABP_Wizard_C"),
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C"),
			TEXT("/Game/Characters/Mannequins/Animations/ABP_Quinn.ABP_Quinn_C") }));
		if (Anim && Anim->IsChildOf(UAnimInstance::StaticClass()))
		{
			Body->SetAnimInstanceClass(Anim);
		}
	}
	Dresser->ApplyLook(Look);
}

void AWWFigure::Dress(const TArray<WWTextiles::FGarment>& Outfit)
{
	Dresser->TakeOffAll();
	for (const WWTextiles::FGarment& G : Outfit)
	{
		Dresser->Wear(WWTextiles::GPatterns[G.Pattern].Slot, &G);
	}
}
