// Arcane Realms: The Worldweaver
#include "UI/WWSketchPad.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Core/WWGrimoire.h"
#include "Rendering/DrawElements.h"
#include "UI/WWUIKit.h"
#include "Widgets/SLeafWidget.h"

/** The Slate side of the pad: paints the lines and turns mouse drags into a new one. */
class SWWSketchPad : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SWWSketchPad) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, UWWSketchPad* InOwner)
	{
		Owner = InOwner;
		Paper = FSlateRoundedBoxBrush(FLinearColor(0.93f, 0.86f, 0.68f, 1.f), 4.f, FLinearColor(0.33f, 0.22f, 0.11f, 1.f), 1.5f);
	}

	int32 PenPoints() const { return Pen.Num(); }

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(880.0, 400.0); }

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override
	{
		FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(), &Paper, ESlateDrawEffect::None, Paper.TintColor.GetSpecifiedColor());
		const FVector2f Size = Geometry.GetLocalSize();
		// Faint ruled lines, like a page meant for sketches.
		for (float Y = 40.f; Y < Size.Y - 4.f; Y += 40.f)
		{
			const TArray<FVector2f> Line = { FVector2f(10.f, Y), FVector2f(Size.X - 10.f, Y) };
			FSlateDrawElement::MakeLines(Out, Layer + 1, Geometry.ToPaintGeometry(), Line, ESlateDrawEffect::None, FLinearColor(0.55f, 0.42f, 0.25f, 0.25f), true, 1.f);
		}
		auto Draw = [&](const TArray<FVector2f>& Points, int32 Ink)
		{
			if (Points.Num() >= 2)
			{
				FSlateDrawElement::MakeLines(Out, Layer + 2, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, WWUI::Inks[FMath::Clamp(Ink, 0, 2)], true, 2.6f);
			}
		};
		if (const TArray<FWWSketchStroke>* Strokes = Owner.IsValid() && Owner->GetStrokes ? Owner->GetStrokes() : nullptr)
		{
			TArray<FVector2f> Points;
			for (const FWWSketchStroke& S : *Strokes)
			{
				Points.Reset();
				for (int32 I = 0; I + 1 < S.Points.Num(); I += 2)
				{
					Points.Add(FVector2f(WWGrimoire::Unquantize(S.Points[I]) * Size.X, WWGrimoire::Unquantize(S.Points[I + 1]) * Size.Y));
				}
				Draw(Points, S.Ink);
			}
		}
		TArray<FVector2f> Live;
		for (const FVector2f& P : Pen) { Live.Add(P * Size); }
		Draw(Live, Owner.IsValid() ? Owner->Ink : 0);
		return Layer + 3;
	}

	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		if (Event.GetEffectingButton() != EKeys::LeftMouseButton)
		{
			return FReply::Unhandled();
		}
		Pen.Reset();
		Pen.Add(Share(Geometry, Event));
		if (Owner.IsValid() && Owner->OnPenDown) { Owner->OnPenDown(); }
		return FReply::Handled().CaptureMouse(SharedThis(this));
	}

	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		if (!HasMouseCapture() || Pen.Num() == 0)
		{
			return FReply::Unhandled();
		}
		const FVector2f P = Share(Geometry, Event);
		const float Aspect = Geometry.GetLocalSize().Y / FMath::Max(1.f, Geometry.GetLocalSize().X);
		if (WWGrimoire::KeepPoint(Pen.Last().X, Pen.Last().Y * Aspect, P.X, P.Y * Aspect) && Pen.Num() < WWGrimoire::MaxPointsPerStroke)
		{
			Pen.Add(P);
		}
		return FReply::Handled();
	}

	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		if (Event.GetEffectingButton() != EKeys::LeftMouseButton || !HasMouseCapture())
		{
			return FReply::Unhandled();
		}
		const FVector2f P = Share(Geometry, Event);
		if (Pen.Num() > 0 && Pen.Last() != P && Pen.Num() < WWGrimoire::MaxPointsPerStroke) { Pen.Add(P); }
		if (Pen.Num() == 1) { Pen.Add(Pen[0] + FVector2f(0.002f, 0.002f)); }   // a dot
		FWWSketchStroke Stroke;
		Stroke.Ink = static_cast<uint8>(Owner.IsValid() ? Owner->Ink : 0);
		for (const FVector2f& Q : Pen)
		{
			Stroke.Points.Add(WWGrimoire::Quantize(Q.X));
			Stroke.Points.Add(WWGrimoire::Quantize(Q.Y));
		}
		Pen.Reset();
		if (Owner.IsValid() && Owner->OnStroke) { Owner->OnStroke(Stroke); }
		return FReply::Handled().ReleaseMouseCapture();
	}

	virtual void OnMouseCaptureLost(const FCaptureLostEvent&) override
	{
		Pen.Reset();
	}

	virtual FCursorReply OnCursorQuery(const FGeometry&, const FPointerEvent&) const override
	{
		return FCursorReply::Cursor(EMouseCursor::Crosshairs);
	}

private:
	static FVector2f Share(const FGeometry& Geometry, const FPointerEvent& Event)
	{
		const FVector2f Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
		const FVector2f Size = Geometry.GetLocalSize();
		return FVector2f(FMath::Clamp(Local.X / FMath::Max(1.f, Size.X), 0.f, 1.f), FMath::Clamp(Local.Y / FMath::Max(1.f, Size.Y), 0.f, 1.f));
	}

	TWeakObjectPtr<UWWSketchPad> Owner;
	FSlateRoundedBoxBrush Paper = FSlateRoundedBoxBrush(FLinearColor::White, 4.f);
	TArray<FVector2f> Pen;
};

TSharedRef<SWidget> UWWSketchPad::RebuildWidget()
{
	Pad = SNew(SWWSketchPad, this);
	return Pad.ToSharedRef();
}

void UWWSketchPad::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Pad.Reset();
}

int32 UWWSketchPad::GetPenPoints() const
{
	return Pad.IsValid() ? Pad->PenPoints() : 0;
}
