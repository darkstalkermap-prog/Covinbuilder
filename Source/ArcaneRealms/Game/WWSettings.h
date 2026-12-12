// Arcane Realms: The Worldweaver
// The player's settings that are not graphics presets (Game/WWGraphics) or sound levels (Audio/WWAudioDirector):
// the window (mode, resolution, vertical sync, frame limit) kept in the engine's own user settings file, and the
// controls (mouse speed, inverted mouse, field of view) kept in the same file under the game's own section.
// Every change applies at once and is saved at once.
#pragma once

#include "CoreMinimal.h"
#include "GenericPlatform/GenericWindow.h"

namespace WWSettings
{
	struct FControls
	{
		/** Times the game's own mouse speed (0.25 .. 3). */
		float MouseSpeed = 1.f;
		bool bInvertY = false;
		/** Horizontal field of view, degrees (60 .. 110). */
		float FieldOfView = 80.f;
	};

	/** The controls, read from the settings file on first use. */
	const FControls& Controls();
	void SetMouseSpeed(float Speed);
	void SetInvertY(bool bInvert);
	void SetFieldOfView(float Degrees);
	/** Fired when a control changes (the wizard takes the new field of view). */
	FSimpleMulticastDelegate& OnControlsChanged();

	/** Window modes in the order the menu shows them: full screen, borderless window, window. */
	const TArray<EWindowMode::Type>& WindowModes();
	const TCHAR* WindowModeName(EWindowMode::Type Mode);
	EWindowMode::Type GetWindowMode();
	void SetWindowMode(EWindowMode::Type Mode);

	/** The screen's resolutions, smallest first (always includes the one in use). */
	TArray<FIntPoint> Resolutions();
	FIntPoint GetResolution();
	void SetResolution(FIntPoint Resolution);

	bool GetVSync();
	void SetVSync(bool bOn);

	/** Frame limits the menu offers (0: none). */
	const TArray<float>& FrameLimits();
	float GetFrameLimit();
	void SetFrameLimit(float Limit);

	/** Applies the saved frame limit and vertical sync at start (the engine applies the window itself). */
	void ApplyStartup();
}
