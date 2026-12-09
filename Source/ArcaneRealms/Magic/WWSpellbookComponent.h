// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Magic/WWSpell.h"
#include "WWSpellbookComponent.generated.h"

/** The wizard's known spells, the selected spell, and the mana pool. */
UCLASS()
class ARCANEREALMS_API UWWSpellbookComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWWSpellbookComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void LearnSpell(TSubclassOf<UWWSpell> SpellClass);
	const TArray<TObjectPtr<UWWSpell>>& GetSpells() const { return Spells; }
	int32 GetSelectedIndex() const { return SelectedIndex; }
	UWWSpell* GetSelectedSpell() const { return Spells.IsValidIndex(SelectedIndex) ? Spells[SelectedIndex].Get() : nullptr; }
	void SelectSpell(int32 Index);

	/** Runs the selected spell for this frame. */
	void UpdateSelectedSpell(float DeltaSeconds, const FWWSpellContext& Context);

	bool ConsumeMana(float Amount);
	float GetMana() const { return Mana; }
	float GetMaxMana() const { return MaxMana; }
	void SetMana(float InMana) { Mana = FMath::Clamp(InMana, 0.f, MaxMana); }

private:
	UPROPERTY()
	TArray<TObjectPtr<UWWSpell>> Spells;

	int32 SelectedIndex = 0;
	float Mana = 100.f;
	float MaxMana = 100.f;
};
