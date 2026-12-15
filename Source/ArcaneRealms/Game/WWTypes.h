// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "WWTypes.generated.h"

/** The four ways to play. Only the mana rules differ in the current prototype. */
UENUM(BlueprintType)
enum class EWWRuleset : uint8
{
	GodMode     UMETA(DisplayName = "God Mode"),
	WizardLife  UMETA(DisplayName = "Wizard Life"),
	Survival    UMETA(DisplayName = "Survival"),
	Peaceful    UMETA(DisplayName = "Peaceful"),
	Count       UMETA(Hidden)
};

/** Schools of magic. Every spell belongs to exactly one. */
UENUM(BlueprintType)
enum class EWWMagicSchool : uint8
{
	Earth,
	Water,
	Fire,
	Air,
	Nature,
	Creation,
	Restoration,
	Illusion,
	Enchantment,
	Teleportation,
	Weather,
	Time
};

UENUM(BlueprintType)
enum class EWWTerrainBrush : uint8
{
	Raise,
	Lower,
	Flatten,
	Smooth
};

/** What the wizard is walking on. Drives footstep and impact sounds. */
enum class EWWSurface : uint8
{
	Grass,
	Mud,
	Gravel,
	Rock,
	Snow,
	Wood,
	Stone,
	Water,
	Count
};

/** Independent mix channels, each with its own volume control. */
enum class EWWAudioCategory : uint8
{
	Environment,
	Dialogue,
	Combat,
	Magic,
	Weather,
	Music,
	Count
};

namespace WWNames
{
	inline const TCHAR* Ruleset(EWWRuleset R)
	{
		switch (R)
		{
		case EWWRuleset::GodMode:    return TEXT("God Mode");
		case EWWRuleset::WizardLife: return TEXT("Wizard Life");
		case EWWRuleset::Survival:   return TEXT("Survival");
		case EWWRuleset::Peaceful:   return TEXT("Peaceful");
		default:                     return TEXT("?");
		}
	}

	inline const TCHAR* Surface(EWWSurface S)
	{
		switch (S)
		{
		case EWWSurface::Grass:  return TEXT("Grass");
		case EWWSurface::Mud:    return TEXT("Mud");
		case EWWSurface::Gravel: return TEXT("Gravel");
		case EWWSurface::Rock:   return TEXT("Rock");
		case EWWSurface::Snow:   return TEXT("Snow");
		case EWWSurface::Wood:   return TEXT("Wood");
		case EWWSurface::Stone:  return TEXT("Stone");
		case EWWSurface::Water:  return TEXT("Water");
		default:                 return TEXT("Grass");
		}
	}

	inline const TCHAR* AudioCategory(EWWAudioCategory C)
	{
		switch (C)
		{
		case EWWAudioCategory::Environment: return TEXT("Environment");
		case EWWAudioCategory::Dialogue:    return TEXT("Dialogue");
		case EWWAudioCategory::Combat:      return TEXT("Combat");
		case EWWAudioCategory::Magic:       return TEXT("Magic");
		case EWWAudioCategory::Weather:     return TEXT("Weather");
		case EWWAudioCategory::Music:       return TEXT("Music");
		default:                            return TEXT("?");
		}
	}

	inline const TCHAR* School(EWWMagicSchool S)
	{
		switch (S)
		{
		case EWWMagicSchool::Earth:         return TEXT("Earth");
		case EWWMagicSchool::Water:         return TEXT("Water");
		case EWWMagicSchool::Fire:          return TEXT("Fire");
		case EWWMagicSchool::Air:           return TEXT("Air");
		case EWWMagicSchool::Nature:        return TEXT("Nature");
		case EWWMagicSchool::Creation:      return TEXT("Creation");
		case EWWMagicSchool::Restoration:   return TEXT("Restoration");
		case EWWMagicSchool::Illusion:      return TEXT("Illusion");
		case EWWMagicSchool::Enchantment:   return TEXT("Enchantment");
		case EWWMagicSchool::Teleportation: return TEXT("Teleportation");
		case EWWMagicSchool::Weather:       return TEXT("Weather");
		case EWWMagicSchool::Time:          return TEXT("Time");
		default:                            return TEXT("?");
		}
	}
}

/** Who a new wizard is: a man or a woman of the player's own making, or a named wizard with his own body, face, hair and clothes. */
enum class EWWWho : uint8 { Man, Woman, Ashroad };
