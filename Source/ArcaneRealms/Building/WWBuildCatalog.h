// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "Building/WWBuildTypes.h"
#include "Game/WWTypes.h"

class AWWBuildPiece;
class UWorld;

/**
 * The catalogue of everything that can be conjured: structural pieces,
 * furniture, and complete structures. Defined in code for the prototype so the
 * project needs no binary assets; intended to move to data assets later.
 */
class ARCANEREALMS_API FWWBuildCatalog
{
public:
	static const TArray<FWWPieceDef>& Pieces();
	static const FWWPieceDef* Find(FName Id);

	static const TArray<FWWStructureDef>& Structures();

	/** Stone or wood - what a piece sounds like underfoot and when set down. */
	static EWWSurface SurfaceOf(FName Id);

	/** Name of the scanned surface (Plaster, Timber, Oak, Stone, Slate, Iron) a stock colour stands for, or null. */
	static const TCHAR* SurfaceNameOf(const FLinearColor& Color);

	/** Colours offered when recolouring a piece. */
	static const TArray<FLinearColor>& Palette();

	static AWWBuildPiece* SpawnPiece(UWorld* World, FName Id, const FTransform& Transform, bool bGhost = false);

	/** Spawns every piece of a structure and gives its puzzle pieces their threads and settings. Each piece stays
	 *  individually editable. Returns the pieces, in entry order (null where one could not be spawned). */
	static TArray<AWWBuildPiece*> SpawnStructure(UWorld* World, const FWWStructureDef& Structure, const FTransform& Origin);
};
