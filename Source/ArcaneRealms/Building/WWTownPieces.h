// Arcane Realms: The Worldweaver
// The town kit from the style brief (docs/STYLE_BRIEF.md): jettied and leaning timber
// storeys, bow windows, steep street-facing gables, thatch, cobbles, market stalls, a
// crooked wizard tower, a mushroom cottage and a hollow-tree house, and the structures
// built from them (a crooked lane among them).
#pragma once

#include "CoreMinimal.h"
#include "Building/WWBuildTypes.h"

namespace WWTown
{
	void AddPieces(TArray<FWWPieceDef>& Out);
	void AddStructures(TArray<FWWStructureDef>& Out);

	/** Structures the village plan places in a fresh world, in order of importance. */
	const TArray<FName>& VillageStructures();
}
