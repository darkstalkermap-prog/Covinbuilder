// Arcane Realms: The Worldweaver
#include "Magic/WWSpellbookComponent.h"

#include "Game/WWGameMode.h"

UWWSpellbookComponent::UWWSpellbookComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UWWSpellbookComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	float RegenPerSecond = 8.f;
	if (const AWWGameMode* GameMode = AWWGameMode::Get(this))
	{
		switch (GameMode->GetRuleset())
		{
		case EWWRuleset::GodMode:  RegenPerSecond = MaxMana; break;
		case EWWRuleset::Survival: RegenPerSecond = 3.f; break;
		default: break;
		}
	}
	Mana = FMath::Min(MaxMana, Mana + RegenPerSecond * DeltaTime);
}

void UWWSpellbookComponent::LearnSpell(TSubclassOf<UWWSpell> SpellClass)
{
	if (*SpellClass)
	{
		Spells.Add(NewObject<UWWSpell>(this, SpellClass));
	}
}

void UWWSpellbookComponent::SelectSpell(int32 Index)
{
	if (!Spells.IsValidIndex(Index) || Index == SelectedIndex)
	{
		return;
	}
	if (UWWSpell* Old = GetSelectedSpell())
	{
		Old->OnDeselected();
	}
	SelectedIndex = Index;
	if (UWWSpell* New = GetSelectedSpell())
	{
		New->OnSelected();
	}
}

void UWWSpellbookComponent::UpdateSelectedSpell(float DeltaSeconds, const FWWSpellContext& Context)
{
	if (UWWSpell* Spell = GetSelectedSpell())
	{
		Spell->TickSpell(DeltaSeconds, Context);
	}
}

bool UWWSpellbookComponent::ConsumeMana(float Amount)
{
	const AWWGameMode* GameMode = AWWGameMode::Get(this);
	if (GameMode && GameMode->HasUnlimitedMagic())
	{
		return true;
	}
	if (Mana < Amount)
	{
		return false;
	}
	Mana -= Amount;
	return true;
}
