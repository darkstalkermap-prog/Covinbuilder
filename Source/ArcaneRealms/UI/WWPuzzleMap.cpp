// Arcane Realms: The Worldweaver
#include "UI/WWPuzzleMap.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Building/WWBuildCatalog.h"
#include "Building/WWBuildPiece.h"
#include "Building/WWMechanismSubsystem.h"
#include "Core/WWMechanisms.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "UI/WWPiecePictures.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "UI/WWUIKit.h"
#include "Widgets/SLeafWidget.h"

namespace
{
	/** How far round the centre pieces are gathered (cm). */
	constexpr float GMapReach = 6000.f;

	const FLinearColor GRoleColors[4] = {
		FLinearColor(0.80f, 0.50f, 0.10f),   // triggers: amber
		FLinearColor(0.10f, 0.42f, 0.46f),   // things that open: teal
		FLinearColor(0.45f, 0.25f, 0.78f),   // circles: violet
		FLinearColor(0.70f, 0.14f, 0.18f) }; // traps: red

	int32 RoleOf(const AWWBuildPiece* Piece)
	{
		if (Piece->GetTrigger() >= 0) { return 0; }
		const int32 Opens = Piece->GetOpens();
		if (Opens == WWMechanisms::Circle) { return 2; }
		if (Opens == WWMechanisms::Vent || Opens == WWMechanisms::Snare) { return 3; }
		return 1;
	}

	float DistToSegment(const FVector2f& P, const FVector2f& A, const FVector2f& B)
	{
		const FVector2f AB = B - A;
		const float L2 = AB.SizeSquared();
		const float T = L2 > 1e-4f ? FMath::Clamp(FVector2f::DotProduct(P - A, AB) / L2, 0.f, 1.f) : 0.f;
		return FVector2f::Distance(P, A + AB * T);
	}
}

/** The Slate side of the map: paints it and turns the mouse into ties, cuts, clicks, panning and zooming. */
class SWWPuzzleMap : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SWWPuzzleMap) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, UWWPuzzleMap* InOwner)
	{
		Owner = InOwner;
		Paper = FSlateRoundedBoxBrush(FLinearColor(0.93f, 0.86f, 0.68f, 1.f), 4.f, FLinearColor(0.33f, 0.22f, 0.11f, 1.f), 1.5f);
		Round = FSlateRoundedBoxBrush(FLinearColor::White, 7.f);
		Solid = FSlateColorBrush(FLinearColor::White);
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1200.0, 620.0); }

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override
	{
		const FVector2f Size = Geometry.GetLocalSize();
		FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(), &Paper, ESlateDrawEffect::None, Paper.TintColor.GetSpecifiedColor());
		UWWPuzzleMap* O = Owner.Get();
		if (!O || Size.X < 10.f || Size.Y < 10.f)
		{
			return Layer + 1;
		}
		O->Layout(Size);
		const float Ppm = O->PixelsPerMetre(Size);
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		auto Rect = [&](int32 L, const FVector2f& Min, const FVector2f& Extent, const FSlateBrush* Brush, const FLinearColor& Tint)
		{
			FSlateDrawElement::MakeBox(Out, L, Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(Min)), Brush, ESlateDrawEffect::None, Tint);
		};
		auto Line = [&](int32 L, const TArray<FVector2f>& Points, const FLinearColor& Color, float Thick)
		{
			FSlateDrawElement::MakeLines(Out, L, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, Thick);
		};
		auto Label = [&](int32 L, const FString& Text, const FVector2f& CentreTop, int32 FontSize, const FLinearColor& Color, const TCHAR* Face = TEXT("Bold"))
		{
			const FSlateFontInfo Font = WWUI::Font(FontSize, Face);
			const FVector2f Ext = FVector2f(Measure->Measure(Text, Font));
			FSlateDrawElement::MakeText(Out, L, Geometry.ToPaintGeometry(Ext, FSlateLayoutTransform(CentreTop - FVector2f(Ext.X * 0.5f, 0.f))), Text, Font,
				ESlateDrawEffect::None, Color);
		};
		auto Inside = [&](const FVector2f& P, float Margin) { return P.X > -Margin && P.Y > -Margin && P.X < Size.X + Margin && P.Y < Size.Y + Margin; };

		// A faint grid of five-metre squares, centred on the map's middle.
		const FVector2f Origin = O->ToPixels(FVector2f::ZeroVector, Size);
		const float Step = 5.f * Ppm;
		if (Step > 12.f)
		{
			for (float X = FMath::Fmod(Origin.X, Step); X < Size.X; X += Step)
			{
				Line(Layer + 1, { FVector2f(X, 2.f), FVector2f(X, Size.Y - 2.f) }, FLinearColor(0.45f, 0.33f, 0.18f, 0.12f), 1.f);
			}
			for (float Y = FMath::Fmod(Origin.Y, Step); Y < Size.Y; Y += Step)
			{
				Line(Layer + 1, { FVector2f(2.f, Y), FVector2f(Size.X - 2.f, Y) }, FLinearColor(0.45f, 0.33f, 0.18f, 0.12f), 1.f);
			}
		}

		// What is built round the puzzle, faintly: walls, floors, furniture.
		for (const TPair<FVector2f, FVector2f>& F : O->GetFootprints())
		{
			const FVector2f A = O->ToPixels(F.Key, Size), B = O->ToPixels(F.Value, Size);
			FVector2f Min(FMath::Max(0.f, FMath::Min(A.X, B.X)), FMath::Max(0.f, FMath::Min(A.Y, B.Y)));
			FVector2f Max(FMath::Min(Size.X, FMath::Max(A.X, B.X)), FMath::Min(Size.Y, FMath::Max(A.Y, B.Y)));
			if (Max.X - Min.X > 0.5f && Max.Y - Min.Y > 0.5f)
			{
				Rect(Layer + 1, Min, Max - Min, &Solid, FLinearColor(0.40f, 0.28f, 0.14f, 0.16f));
			}
		}

		const TArray<FWWMapNode>& Nodes = O->GetNodes();
		const TArray<FVector2f>& At = O->GetLaidOut();
		const float Half = UWWPuzzleMap::CardSize * 0.5f;

		// Threads: amber from a trigger (bright while it is set off), violet between paired circles; an arrow at the far end.
		for (const FWWMapThread& T : O->GetThreads())
		{
			if (!At.IsValidIndex(T.From) || !At.IsValidIndex(T.To)) { continue; }
			const FVector2f A = At[T.From], B = At[T.To];
			const FLinearColor C = T.bPair ? FLinearColor(0.50f, 0.30f, 0.85f, 0.9f)
				: (T.bLive ? FLinearColor(0.95f, 0.62f, 0.08f, 1.f) : FLinearColor(0.50f, 0.30f, 0.10f, 0.85f));
			Line(Layer + 2, { A, B }, C, T.bLive ? 3.5f : 2.5f);
			const FVector2f Dir = (B - A).GetSafeNormal();
			if (!Dir.IsNearlyZero() && !T.bPair)
			{
				const FVector2f Tip = B - Dir * (Half + 3.f);
				const FVector2f Side(-Dir.Y, Dir.X);
				Line(Layer + 2, { Tip - Dir * 12.f + Side * 6.f, Tip, Tip - Dir * 12.f - Side * 6.f }, C, 2.5f);
			}
			if (T.Order > 0)
			{
				const FVector2f Mid = (A + B) * 0.5f;
				Rect(Layer + 3, Mid - FVector2f(10.f, 10.f), FVector2f(20.f, 20.f), &Round, FLinearColor(0.97f, 0.92f, 0.80f));
				Label(Layer + 4, FString::FromInt(T.Order), Mid - FVector2f(0.f, 9.f), 11, FLinearColor(0.25f, 0.15f, 0.05f));
			}
		}

		// Cards: a dot where the piece stands, a thin line to its card when spread apart, the card with its picture and name.
		for (int32 I = 0; I < Nodes.Num() && I < At.Num(); ++I)
		{
			const FWWMapNode& N = Nodes[I];
			const FVector2f True = O->ToPixels(N.Metres, Size);
			const FVector2f C = At[I];
			if (!Inside(C, Half))
			{
				continue;
			}
			const FLinearColor Role = GRoleColors[FMath::Clamp(N.Role, 0, 3)];
			if (FVector2f::Distance(True, C) > 8.f)
			{
				Line(Layer + 2, { True, C }, FLinearColor(Role.R, Role.G, Role.B, 0.5f), 1.f);
			}
			Rect(Layer + 2, True - FVector2f(3.f, 3.f), FVector2f(6.f, 6.f), &Round, Role);
			Rect(Layer + 3, C - FVector2f(Half, Half), FVector2f(UWWPuzzleMap::CardSize, UWWPuzzleMap::CardSize), &Round, Role);
			const FLinearColor Fill = N.bLive ? FMath::Lerp(FLinearColor(0.99f, 0.95f, 0.84f), FLinearColor(1.f, 0.85f, 0.45f), 0.6f) : FLinearColor(0.99f, 0.95f, 0.84f);
			Rect(Layer + 4, C - FVector2f(Half - 3.f, Half - 3.f), FVector2f(UWWPuzzleMap::CardSize - 6.f, UWWPuzzleMap::CardSize - 6.f), &Round, Fill);
			if (const FSlateBrush* Picture = O->PictureOf(N.Def))
			{
				Rect(Layer + 5, C - FVector2f(Half - 5.f, Half - 5.f), FVector2f(UWWPuzzleMap::CardSize - 10.f, UWWPuzzleMap::CardSize - 10.f), Picture, FLinearColor::White);
			}
			Label(Layer + 5, N.Name, C + FVector2f(0.f, Half + 1.f), 10, FLinearColor(0.20f, 0.12f, 0.05f));
		}

		// The thread being drawn.
		if (Press >= 0 && bDragging && At.IsValidIndex(Press))
		{
			Line(Layer + 6, { At[Press], Pointer }, FLinearColor(1.f, 0.80f, 0.30f, 1.f), 3.f);
		}

		// The wizard: an arrow where they stand, pointing the way they face.
		FVector2f Me;
		float Deg = 0.f;
		if (O->WizardAt(Me, Deg))
		{
			const FVector2f P = O->ToPixels(Me, Size);
			if (Inside(P, 0.f))
			{
				const float R = FMath::DegreesToRadians(Deg);
				const FVector2f F(FMath::Cos(R), FMath::Sin(R)), S(-F.Y, F.X);
				Line(Layer + 6, { P + F * 14.f, P - F * 8.f + S * 8.f, P - F * 3.f, P - F * 8.f - S * 8.f, P + F * 14.f }, FLinearColor(0.10f, 0.25f, 0.55f), 2.5f);
				Label(Layer + 6, TEXT("you"), P + FVector2f(0.f, 12.f), 10, FLinearColor(0.10f, 0.25f, 0.55f), TEXT("Italic"));
			}
		}

		// North and a scale bar.
		Line(Layer + 6, { FVector2f(30.f, 58.f), FVector2f(30.f, 22.f) }, FLinearColor(0.25f, 0.15f, 0.05f), 2.f);
		Line(Layer + 6, { FVector2f(23.f, 32.f), FVector2f(30.f, 20.f), FVector2f(37.f, 32.f) }, FLinearColor(0.25f, 0.15f, 0.05f), 2.f);
		Label(Layer + 6, TEXT("N"), FVector2f(30.f, 60.f), 12, FLinearColor(0.25f, 0.15f, 0.05f));
		const float Bar = 10.f * Ppm;
		Line(Layer + 6, { FVector2f(20.f, Size.Y - 22.f), FVector2f(20.f + Bar, Size.Y - 22.f) }, FLinearColor(0.25f, 0.15f, 0.05f), 2.f);
		Label(Layer + 6, TEXT("10 m"), FVector2f(20.f + Bar * 0.5f, Size.Y - 40.f), 10, FLinearColor(0.25f, 0.15f, 0.05f), TEXT("Italic"));
		return Layer + 7;
	}

	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		UWWPuzzleMap* O = Owner.Get();
		if (!O)
		{
			return FReply::Unhandled();
		}
		const FVector2f Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
		if (Event.GetEffectingButton() == EKeys::RightMouseButton)
		{
			const int32 Thread = O->ThreadAt(Local);
			if (Thread >= 0) { O->Cut(Thread); }
			else if (const int32 Node = O->NodeAt(Local); Node >= 0) { O->CutAll(Node); }
			return FReply::Handled();
		}
		if (Event.GetEffectingButton() != EKeys::LeftMouseButton)
		{
			return FReply::Unhandled();
		}
		Press = O->NodeAt(Local);
		PressAt = Pointer = Last = Local;
		bDragging = false;
		return FReply::Handled().CaptureMouse(SharedThis(this));
	}

	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		UWWPuzzleMap* O = Owner.Get();
		if (!O)
		{
			return FReply::Unhandled();
		}
		const FVector2f Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
		if (!HasMouseCapture())
		{
			O->Hover(O->NodeAt(Local));
			return FReply::Handled();
		}
		Pointer = Local;
		if (Press >= 0)
		{
			bDragging = bDragging || FVector2f::Distance(Local, PressAt) > 6.f;
		}
		else
		{
			O->PanBy(Local - Last, Geometry.GetLocalSize());
		}
		Last = Local;
		return FReply::Handled();
	}

	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		UWWPuzzleMap* O = Owner.Get();
		if (Event.GetEffectingButton() != EKeys::LeftMouseButton || !HasMouseCapture())
		{
			return FReply::Unhandled();
		}
		const FVector2f Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
		if (O && Press >= 0)
		{
			if (bDragging || FVector2f::Distance(Local, PressAt) > 6.f)
			{
				const int32 Target = O->NodeAt(Local);
				if (Target >= 0 && Target != Press) { O->Tie(Press, Target); }
				else if (O->OnSay) { O->OnSay(TEXT("The thread fades: let go of it over another card to tie it.")); }
			}
			else
			{
				O->Open(Press);
			}
		}
		Press = -1;
		bDragging = false;
		return FReply::Handled().ReleaseMouseCapture();
	}

	virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		if (UWWPuzzleMap* O = Owner.Get())
		{
			O->ZoomBy(Event.GetWheelDelta());
		}
		return FReply::Handled();
	}

	virtual void OnMouseCaptureLost(const FCaptureLostEvent&) override
	{
		Press = -1;
		bDragging = false;
	}

	virtual FCursorReply OnCursorQuery(const FGeometry& Geometry, const FPointerEvent& Event) const override
	{
		const UWWPuzzleMap* O = Owner.Get();
		const bool bOnCard = O && O->NodeAt(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition())) >= 0;
		return FCursorReply::Cursor(bDragging ? EMouseCursor::Crosshairs : (bOnCard ? EMouseCursor::Hand : EMouseCursor::GrabHand));
	}

private:
	TWeakObjectPtr<UWWPuzzleMap> Owner;
	FSlateRoundedBoxBrush Paper = FSlateRoundedBoxBrush(FLinearColor::White, 4.f);
	FSlateRoundedBoxBrush Round = FSlateRoundedBoxBrush(FLinearColor::White, 7.f);
	FSlateColorBrush Solid = FSlateColorBrush(FLinearColor::White);
	int32 Press = -1;
	bool bDragging = false;
	FVector2f PressAt = FVector2f::ZeroVector;
	FVector2f Pointer = FVector2f::ZeroVector;
	FVector2f Last = FVector2f::ZeroVector;
};

// ------------------------------------------------------------------ the map's data

TSharedRef<SWidget> UWWPuzzleMap::RebuildWidget()
{
	Map = SNew(SWWPuzzleMap, this);
	return Map.ToSharedRef();
}

void UWWPuzzleMap::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Map.Reset();
}

void UWWPuzzleMap::Show(const FVector& InCentre)
{
	Centre = InCentre;
	Pan = FVector2f::ZeroVector;
	Hovered = -1;
	Refresh();
}

FVector2f UWWPuzzleMap::MetresOf(const FVector& World) const
{
	// +X is north, +Y east; on the map east is right and north is up.
	return FVector2f(static_cast<float>(World.Y - Centre.Y) / 100.f, -static_cast<float>(World.X - Centre.X) / 100.f);
}

void UWWPuzzleMap::Refresh()
{
	UWWMechanismSubsystem* Sub = UWWMechanismSubsystem::Get(this);
	UWorld* World = GetWorld();
	Nodes.Reset();
	Threads.Reset();
	Footprints.Reset();
	if (!Sub || !World)
	{
		return;
	}
	TArray<AWWBuildPiece*> Pieces;
	Sub->PiecesNear(Centre, GMapReach, Pieces);
	// A steady order (by id), so cards do not swap places between refreshes.
	Pieces.Sort([](const AWWBuildPiece& A, const AWWBuildPiece& B) { return A.Mechanism().Uid < B.Mechanism().Uid; });
	TMap<int32, int32> IndexOfUid;
	for (AWWBuildPiece* Piece : Pieces)
	{
		FWWMapNode& N = Nodes.AddDefaulted_GetRef();
		N.Piece = Piece;
		N.Def = Piece->GetDefId();
		N.Name = Piece->GetDisplayName();
		// The map is flat: a piece well above or below the map's middle says how far (a circle on a platform).
		const int32 Up = FMath::RoundToInt(static_cast<float>(Piece->GetActorLocation().Z - Centre.Z) / 100.f);
		if (FMath::Abs(Piece->GetActorLocation().Z - Centre.Z) > 250.0)
		{
			N.Name += Up > 0 ? FString::Printf(TEXT(" (%d m up)"), Up) : FString::Printf(TEXT(" (%d m down)"), -Up);
		}
		N.Metres = MetresOf(Piece->GetActorLocation());
		N.Role = RoleOf(Piece);
		N.bLive = Piece->GetTrigger() >= 0 ? Sub->IsTriggerActive(Piece) : (WWMechanisms::Wakes(Piece->GetOpens()) ? Sub->IsAwake(Piece) : Piece->IsOpen());
		IndexOfUid.Add(Piece->Mechanism().Uid, Nodes.Num() - 1);
		if (!Pictures.Contains(N.Def))
		{
			if (const FWWPieceDef* Def = FWWBuildCatalog::Find(N.Def))
			{
				UTexture2D* Texture = WWPiecePictures::Piece(this, *Def, 64);
				Pictures.Add(N.Def, Texture);
				FSlateBrush Brush;
				Brush.SetResourceObject(Texture);
				Brush.ImageSize = FVector2D(64.0, 64.0);
				Brush.DrawAs = ESlateBrushDrawType::Image;
				Brushes.Add(N.Def, Brush);
			}
		}
	}
	for (int32 I = 0; I < Nodes.Num(); ++I)
	{
		const AWWBuildPiece* Piece = Pieces[I];
		const FWWMechanismData& M = Piece->Mechanism();
		if (Piece->GetOpens() >= 0)
		{
			const bool bOrder = M.Rule.When == WWMechanisms::InOrder && M.Ties.Num() > 1;
			for (int32 T = 0; T < M.Ties.Num(); ++T)
			{
				if (const int32* From = IndexOfUid.Find(M.Ties[T]))
				{
					FWWMapThread& Thread = Threads.AddDefaulted_GetRef();
					Thread.From = *From;
					Thread.To = I;
					Thread.bLive = Sub->IsTriggerActive(Pieces[*From]);
					Thread.Order = bOrder ? T + 1 : 0;
				}
			}
		}
		// A circle pair once, from the circle with the lower id.
		if (Piece->GetOpens() == WWMechanisms::Circle && M.Partner > M.Uid)
		{
			if (const int32* To = IndexOfUid.Find(M.Partner))
			{
				FWWMapThread& Thread = Threads.AddDefaulted_GetRef();
				Thread.From = I;
				Thread.To = *To;
				Thread.bPair = true;
				Thread.bLive = Sub->IsAwake(Piece);
			}
		}
	}
	for (TActorIterator<AWWBuildPiece> It(World); It; ++It)
	{
		const AWWBuildPiece* Piece = *It;
		if (Piece->IsGhost() || Piece->HasMechanism() || FVector::DistSquared2D(Piece->GetActorLocation(), Centre) > GMapReach * GMapReach)
		{
			continue;
		}
		const FBox Box = Piece->GetComponentsBoundingBox(false);
		// Roofs and upper floors would hide the walls under them: only what stands near the map's own level.
		if (Box.IsValid && Box.Min.Z < Centre.Z + 300.0 && Box.Max.Z > Centre.Z - 400.0)
		{
			const FVector2f A = MetresOf(Box.Min), B = MetresOf(Box.Max);
			Footprints.Emplace(FVector2f(FMath::Min(A.X, B.X), FMath::Min(A.Y, B.Y)), FVector2f(FMath::Max(A.X, B.X), FMath::Max(A.Y, B.Y)));
		}
	}
	if (!Nodes.IsValidIndex(Hovered))
	{
		Hovered = -1;
	}
}

AWWBuildPiece* UWWPuzzleMap::PieceOf(int32 Node) const
{
	return Nodes.IsValidIndex(Node) ? Nodes[Node].Piece.Get() : nullptr;
}

int32 UWWPuzzleMap::FindNode(const AWWBuildPiece* Piece) const
{
	return Nodes.IndexOfByPredicate([Piece](const FWWMapNode& N) { return N.Piece.Get() == Piece; });
}

float UWWPuzzleMap::PixelsPerMetre(const FVector2f& Size) const
{
	return FMath::Min(Size.X, Size.Y) / FMath::Max(1.f, SpanMetres);
}

FVector2f UWWPuzzleMap::ToPixels(const FVector2f& Metres, const FVector2f& Size) const
{
	return Size * 0.5f + (Metres + Pan) * PixelsPerMetre(Size);
}

void UWWPuzzleMap::Layout(const FVector2f& Size) const
{
	LaidSize = Size;
	LaidOut.SetNum(Nodes.Num());
	for (int32 I = 0; I < Nodes.Num(); ++I)
	{
		LaidOut[I] = ToPixels(Nodes[I].Metres, Size);
	}
	// Cards that would overlap are pushed apart (room for the name under each), a little at a time.
	const float Min = CardSize + 22.f;
	for (int32 Pass = 0; Pass < 60; ++Pass)
	{
		bool bMoved = false;
		for (int32 I = 0; I < LaidOut.Num(); ++I)
		{
			for (int32 J = I + 1; J < LaidOut.Num(); ++J)
			{
				const FVector2f D = LaidOut[J] - LaidOut[I];
				const float Len = D.Size();
				if (Len >= Min)
				{
					continue;
				}
				// Exactly on top of each other: part them in a direction of their own (golden-angle spaced).
				const FVector2f Dir = Len > 0.01f ? D / Len : FVector2f(FMath::Cos(J * 2.39996f), FMath::Sin(J * 2.39996f));
				const float Push = (Min - Len) * 0.5f;
				LaidOut[I] -= Dir * Push;
				LaidOut[J] += Dir * Push;
				bMoved = true;
			}
		}
		if (!bMoved)
		{
			break;
		}
	}
}

int32 UWWPuzzleMap::NodeAt(const FVector2f& Pixel) const
{
	const float Half = CardSize * 0.5f;
	for (int32 I = LaidOut.Num() - 1; I >= 0; --I)
	{
		if (FMath::Abs(Pixel.X - LaidOut[I].X) <= Half && FMath::Abs(Pixel.Y - LaidOut[I].Y) <= Half)
		{
			return I;
		}
	}
	return -1;
}

int32 UWWPuzzleMap::ThreadAt(const FVector2f& Pixel) const
{
	int32 Best = -1;
	float BestDist = 8.f;
	for (int32 I = 0; I < Threads.Num(); ++I)
	{
		const FWWMapThread& T = Threads[I];
		if (!LaidOut.IsValidIndex(T.From) || !LaidOut.IsValidIndex(T.To))
		{
			continue;
		}
		const float D = DistToSegment(Pixel, LaidOut[T.From], LaidOut[T.To]);
		if (D < BestDist && NodeAt(Pixel) < 0)
		{
			BestDist = D;
			Best = I;
		}
	}
	return Best;
}

bool UWWPuzzleMap::CardShare(const AWWBuildPiece* Piece, FVector2D& Out) const
{
	const int32 I = FindNode(Piece);
	if (!LaidOut.IsValidIndex(I) || LaidSize.X < 2.f || LaidSize.Y < 2.f)
	{
		return false;
	}
	Out = FVector2D(LaidOut[I].X / LaidSize.X, LaidOut[I].Y / LaidSize.Y);
	return Out.X > 0.0 && Out.Y > 0.0 && Out.X < 1.0 && Out.Y < 1.0;
}

bool UWWPuzzleMap::ThreadShare(const AWWBuildPiece* From, const AWWBuildPiece* To, FVector2D& Out) const
{
	const int32 A = FindNode(From), B = FindNode(To);
	for (const FWWMapThread& T : Threads)
	{
		if (((T.From == A && T.To == B) || (T.bPair && T.From == B && T.To == A)) && LaidOut.IsValidIndex(A) && LaidOut.IsValidIndex(B) && LaidSize.X >= 2.f)
		{
			const FVector2f Mid = (LaidOut[A] + LaidOut[B]) * 0.5f;
			Out = FVector2D(Mid.X / LaidSize.X, Mid.Y / LaidSize.Y);
			return true;
		}
	}
	return false;
}

void UWWPuzzleMap::Tie(int32 FromNode, int32 ToNode)
{
	UWWMechanismSubsystem* Sub = UWWMechanismSubsystem::Get(this);
	AWWBuildPiece* From = PieceOf(FromNode);
	AWWBuildPiece* To = PieceOf(ToNode);
	if (!Sub || !From || !To)
	{
		return;
	}
	// Dragged the other way (from what opens to its trigger): the thread still runs from the trigger.
	if (From->GetTrigger() < 0 && From->GetOpens() != WWMechanisms::Circle && To->GetTrigger() >= 0)
	{
		Swap(From, To);
	}
	bool bTied = false;
	const FString Said = Sub->Tie(From, To, bTied);
	if (OnSay) { OnSay(Said); }
	Refresh();
}

void UWWPuzzleMap::Cut(int32 Index)
{
	UWWMechanismSubsystem* Sub = UWWMechanismSubsystem::Get(this);
	if (!Sub || !Threads.IsValidIndex(Index))
	{
		return;
	}
	const FWWMapThread T = Threads[Index];
	bool bCut = false;
	const FString Said = Sub->CutThread(PieceOf(T.From), PieceOf(T.To), bCut);
	if (OnSay) { OnSay(Said); }
	Refresh();
}

void UWWPuzzleMap::CutAll(int32 Node)
{
	UWWMechanismSubsystem* Sub = UWWMechanismSubsystem::Get(this);
	AWWBuildPiece* Piece = PieceOf(Node);
	if (!Sub || !Piece)
	{
		return;
	}
	const int32 N = Sub->CutThreads(Piece);
	if (OnSay)
	{
		OnSay(N > 0 ? FString::Printf(TEXT("Cut %d thread%s of the %s."), N, N == 1 ? TEXT("") : TEXT("s"), *Piece->GetDisplayName().ToLower())
			: FString::Printf(TEXT("The %s has no threads to cut."), *Piece->GetDisplayName().ToLower()));
	}
	Refresh();
}

void UWWPuzzleMap::Open(int32 Node)
{
	if (AWWBuildPiece* Piece = PieceOf(Node))
	{
		if (OnOpenPiece) { OnOpenPiece(Piece); }
	}
}

void UWWPuzzleMap::Hover(int32 Node)
{
	if (Node == Hovered)
	{
		return;
	}
	Hovered = Node;
	const UWWMechanismSubsystem* Sub = UWWMechanismSubsystem::Get(this);
	const AWWBuildPiece* Piece = PieceOf(Node);
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Sub && Piece && OnSay)
	{
		OnSay(FString::Printf(TEXT("%s: %s."), *Sub->Describe(Piece, Me ? Me->GetActorLocation() : Centre), *Sub->StatePhrase(Piece)));
	}
}

void UWWPuzzleMap::PanBy(const FVector2f& Pixels, const FVector2f& Size)
{
	const float Ppm = PixelsPerMetre(Size);
	if (Ppm > 0.f)
	{
		Pan += Pixels / Ppm;
		const float Limit = GMapReach / 100.f;
		Pan.X = FMath::Clamp(Pan.X, -Limit, Limit);
		Pan.Y = FMath::Clamp(Pan.Y, -Limit, Limit);
	}
}

void UWWPuzzleMap::ZoomBy(float Steps)
{
	SpanMetres = FMath::Clamp(SpanMetres * FMath::Pow(0.85f, Steps), 10.f, 120.f);
}

const FSlateBrush* UWWPuzzleMap::PictureOf(FName Def) const
{
	return Brushes.Find(Def);
}

bool UWWPuzzleMap::WizardAt(FVector2f& OutMetres, float& OutDegrees) const
{
	const APawn* Me = UGameplayStatics::GetPlayerPawn(const_cast<UWWPuzzleMap*>(this), 0);
	if (!Me)
	{
		return false;
	}
	OutMetres = MetresOf(Me->GetActorLocation());
	// World (north, east) = (cos yaw, sin yaw); on the screen that is (east, south) = (sin yaw, -cos yaw).
	const float Yaw = FMath::DegreesToRadians(static_cast<float>(Me->GetActorRotation().Yaw));
	OutDegrees = FMath::RadiansToDegrees(FMath::Atan2(-FMath::Cos(Yaw), FMath::Sin(Yaw)));
	return true;
}

// ------------------------------------------------------------------ the map's page

TSharedRef<SWidget> UWWPuzzleMapScreen::RebuildWidget()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (!WidgetTree->RootWidget)
	{
		Build();
	}
	return Super::RebuildWidget();
}

UButton* UWWPuzzleMapScreen::AddButton(UPanelWidget* Row, const FString& Label, TFunction<void()> Click, bool bPrimary)
{
	UButton* B = WWUI::Button(WidgetTree, Label, 15, false, bPrimary);
	WWUI::StyleButton(B, false, false, bPrimary);
	WWUI::AddTo(Row, B, FMargin(6.f, 0.f, 0.f, 0.f));
	UWWUIRelay* R = NewObject<UWWUIRelay>(this);
	Relays.Add(R);
	R->OnClick = MoveTemp(Click);
	B->OnClicked.AddDynamic(R, &UWWUIRelay::Clicked);
	return B;
}

void UWWPuzzleMapScreen::Build()
{
	using namespace WWUI;
	SetIsFocusable(true);
	UWidgetTree* T = WidgetTree;
	UPanelWidget* Frame = ScreenFrame(T, 1340.f, 940.f, 0.5f);
	UBorder* Cover = Panel(T, Leather, 14.f, FMargin(14.f));
	Frame->AddChild(Cover);
	UBorder* Paper = Panel(T, Parchment, 8.f, FMargin(28.f, 18.f));
	Cover->AddChild(Paper);
	UVerticalBox* Body = T->ConstructWidget<UVerticalBox>();
	Paper->AddChild(Body);

	UHorizontalBox* Top = T->ConstructWidget<UHorizontalBox>();
	AddTo(Body, Top);
	UVerticalBox* Titles = T->ConstructWidget<UVerticalBox>();
	AddTo(Top, Titles, FMargin(0.f), true);
	AddTo(Titles, Text(T, TEXT("Enchantment"), 15, InkFaint, false, TEXT("Italic")));
	AddTo(Titles, Text(T, TEXT("Puzzle map"), 30, Rubric, false, TEXT("Bold")));
	CountLine = Text(T, TEXT(""), 14, InkFaint, false, TEXT("Italic"));
	AddTo(Titles, CountLine);
	// The key: one coloured word per kind of card.
	UVerticalBox* Key = T->ConstructWidget<UVerticalBox>();
	AddTo(Top, Key, FMargin(20.f, 4.f, 0.f, 0.f));
	static const TCHAR* Kinds[4] = { TEXT("amber: triggers (lever, plate, lectern, bowl, dial)"), TEXT("teal: what opens (door, wall, stair, trapdoor, chest)"),
		TEXT("violet: teleport circles"), TEXT("red: traps (gust vent, snare rune)") };
	for (int32 I = 0; I < 4; ++I)
	{
		AddTo(Key, Text(T, Kinds[I], 13, GRoleColors[I], false, TEXT("Bold")));
	}

	Map = T->ConstructWidget<UWWPuzzleMap>();
	AddTo(Body, Map, FMargin(0.f, 8.f, 0.f, 6.f), true);
	TWeakObjectPtr<UWWPuzzleMapScreen> Weak(this);
	Map->OnSay = [Weak](const FString& Text) { if (Weak.IsValid()) { Weak->Say(Text); } };
	Map->OnOpenPiece = [Weak](AWWBuildPiece* Piece) { if (Weak.IsValid() && Weak->OnOpenPiece) { Weak->OnOpenPiece(Piece); } };

	SayLine = Text(T, TEXT(""), 16, Ink, true, TEXT("Italic"));
	AddTo(Body, SayLine, FMargin(0.f, 0.f, 0.f, 6.f));
	UHorizontalBox* Bottom = T->ConstructWidget<UHorizontalBox>();
	AddTo(Body, Bottom);
	AddTo(Bottom, Text(T, TEXT("Drag from a trigger to what it opens to tie a thread, or circle to circle to pair them.   Right-click a thread to cut it, a card to cut all of its threads.   Click a card for its settings.   Wheel zooms, drag the ground to move.   Tab or Esc closes."),
		13, InkFaint, true), FMargin(0.f, 0.f, 12.f, 0.f), true);
	AddButton(Bottom, TEXT("Closer"), [Weak]() { if (Weak.IsValid()) { Weak->Map->ZoomBy(1.f); } });
	AddButton(Bottom, TEXT("Farther"), [Weak]() { if (Weak.IsValid()) { Weak->Map->ZoomBy(-1.f); } });
	AddButton(Bottom, TEXT("Centre on me"), [Weak]()
	{
		if (!Weak.IsValid()) { return; }
		if (const APawn* Me = UGameplayStatics::GetPlayerPawn(Weak.Get(), 0)) { Weak->Open(Me->GetActorLocation(), false); }
	});
	DoneButton = AddButton(Bottom, TEXT("Done"), [Weak]() { if (Weak.IsValid() && Weak->OnDone) { Weak->OnDone(); } }, true);
}

void UWWPuzzleMapScreen::Open(const FVector& InCentre, bool bKeepView)
{
	if (!WidgetTree || !WidgetTree->RootWidget)
	{
		TakeWidget();
	}
	if (bKeepView && bOpenedOnce)
	{
		Map->Refresh();
	}
	else
	{
		Centre = InCentre;
		Map->Show(Centre);
	}
	bOpenedOnce = true;
	RefreshClock = 0.f;
	const int32 Pieces = Map->GetNodes().Num();
	CountLine->SetText(FText::FromString(Pieces == 0
		? FString(TEXT("No puzzle pieces within 60 m. Conjure levers, plates, doors and the like (Conjure, Tab: Doors and mechanisms), or summon a puzzle structure."))
		: FString::Printf(TEXT("%d puzzle piece%s and %d thread%s within 60 m, north up."), Pieces, Pieces == 1 ? TEXT("") : TEXT("s"),
			Map->GetThreads().Num(), Map->GetThreads().Num() == 1 ? TEXT("") : TEXT("s"))));
	Say(TEXT(""));
}

void UWWPuzzleMapScreen::Say(const FString& Text)
{
	Said = Text;
	if (SayLine) { SayLine->SetText(FText::FromString(Text)); }
}

void UWWPuzzleMapScreen::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	// States change while the map is open (a plate is stepped off, a door closes after its time): look again now and then.
	RefreshClock += DeltaTime;
	if (RefreshClock > 0.5f && Map)
	{
		RefreshClock = 0.f;
		Map->Refresh();
	}
}

FReply UWWPuzzleMapScreen::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Tab)
	{
		if (OnDone) { OnDone(); }
		return FReply::Handled();
	}
	if (Map && (Event.GetKey() == EKeys::Add || Event.GetKey() == EKeys::Equals)) { Map->ZoomBy(1.f); return FReply::Handled(); }
	if (Map && (Event.GetKey() == EKeys::Subtract || Event.GetKey() == EKeys::Hyphen)) { Map->ZoomBy(-1.f); return FReply::Handled(); }
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}
