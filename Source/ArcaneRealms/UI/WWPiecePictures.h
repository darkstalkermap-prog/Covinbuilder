// Arcane Realms: The Worldweaver
// Small pictures of build pieces and structures for the build menu, drawn on the CPU from the pieces' own shapes:
// every part's faces, flat-shaded in the piece's colours, seen from the front, a little to the left and above.
// No render target, no capture actor, nothing cooked: a picture is a transient texture made in about a millisecond.
#pragma once

#include "CoreMinimal.h"

struct FWWPieceDef;
struct FWWStructureDef;
class UTexture2D;

namespace WWPiecePictures
{
	/** A Size x Size picture of a piece on a clear background. Moving parts show shut, except a stair that rises (shown up). */
	UTexture2D* Piece(UObject* Outer, const FWWPieceDef& Def, int32 Size);
	/** A picture of a whole structure, every piece in its place. */
	UTexture2D* Structure(UObject* Outer, const FWWStructureDef& Def, int32 Size);
}
