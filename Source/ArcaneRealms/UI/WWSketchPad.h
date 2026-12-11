// Arcane Realms: The Worldweaver
// A drawing on a grimoire page: drag with the left mouse button to draw. Points are kept as shares of the pad's
// width and height, so a drawing looks the same at any screen size (Core/WWGrimoire.h has the limits).
#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "Knowledge/WWKnowledgeComponent.h"
#include "WWSketchPad.generated.h"

class SWWSketchPad;

UCLASS()
class ARCANEREALMS_API UWWSketchPad : public UWidget
{
	GENERATED_BODY()

public:
	/** The finished lines to draw. Called every paint, so the pad always shows what the grimoire holds. */
	TFunction<const TArray<FWWSketchStroke>*()> GetStrokes;
	/** The pen touched the page (the screen takes the keyboard back from any text box). */
	TFunction<void()> OnPenDown;
	/** A line was finished (left button released). */
	TFunction<void(const FWWSketchStroke&)> OnStroke;
	/** Ink for the next line: 0 ink, 1 red ochre, 2 woad blue. */
	int32 Ink = 0;

	/** Points of the line being drawn right now (0 when the pen is up); for the playtests. */
	int32 GetPenPoints() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	TSharedPtr<SWWSketchPad> Pad;
};
