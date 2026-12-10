// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"

/**
 * Graphics quality presets, Low .. Cinematic. Each sets the engine's scalability groups, the render
 * resolution (Temporal Super Resolution upscales the rest) and how densely ground cover grows.
 * Motion blur, chromatic aberration, lens flares and sharpening stay off at every level.
 *
 * The first start picks a preset from the graphics card (name and video memory); F8 cycles presets in
 * game and the choice is saved. -WWPreset=<name> on the command line overrides both (benchmarks).
 */
namespace WWGraphics
{
	enum class EPreset : uint8 { Low, Medium, High, Epic, Cinematic, Count };

	const TCHAR* Name(EPreset Preset);
	/** What this computer's graphics card suggests, and why (shown in the log). */
	EPreset Recommended(FString& OutReason);
	/** Applies the command-line, saved or recommended preset. Call once at start. */
	void ApplyStartup();
	/** Applies and saves a preset. */
	void Apply(EPreset Preset, bool bSave = true);
	EPreset Current();
	EPreset Next(EPreset Preset);

	/** Spacing of ground-cover candidates (cm) and the distance they fade out at, for the preset. */
	float GroundCoverCell();
	float GroundCoverReach();

	/** Fired after a preset is applied. */
	FSimpleMulticastDelegate& OnChanged();
}
