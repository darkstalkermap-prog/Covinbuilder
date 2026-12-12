// Arcane Realms: The Worldweaver
// The puzzle map: the puzzle pieces round the wizard seen from above (north up), each as a card with its picture, the
// threads between them as lines. Drag from a trigger to what it should open to tie a thread (or from a circle to
// another to pair them); right-click a thread to cut it, or a card to cut all of its threads; click a card for its
// settings. The wheel zooms; dragging empty ground moves the map. Built pieces round them are drawn faintly, so a
// puzzle can be read against the rooms it is built in. Cards that would overlap are spread apart, each joined by a
// thin line to the spot where its piece stands.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Widget.h"
#include "Styling/SlateBrush.h"
#include "WWPuzzleMap.generated.h"

class AWWBuildPiece;
class SWWPuzzleMap;
class UTexture2D;

/** One puzzle piece on the map. */
struct FWWMapNode
{
	TWeakObjectPtr<AWWBuildPiece> Piece;
	FName Def;
	FString Name;
	/** Where it stands, in metres from the map's centre: x east, y south (screen axes). */
	FVector2f Metres = FVector2f::ZeroVector;
	/** 0 a trigger, 1 something that opens, 2 a teleport circle, 3 a trap (vent, snare). */
	int32 Role = 0;
	/** Set off, open or awake. */
	bool bLive = false;
};

/** A thread (trigger to what it opens) or a circle pair, by node index. */
struct FWWMapThread
{
	int32 From = -1;
	int32 To = -1;
	bool bPair = false;
	bool bLive = false;
	/** "In this order": the thread's place in the order (1, 2, ...); 0 when order does not matter. */
	int32 Order = 0;
};

UCLASS()
class ARCANEREALMS_API UWWPuzzleMap : public UWidget
{
	GENERATED_BODY()

public:
	/** A card was clicked: the screen opens that piece's settings. */
	TFunction<void(AWWBuildPiece*)> OnOpenPiece;
	/** Something to tell the player (what a tie or a cut did, what the pointer is over). */
	TFunction<void(const FString&)> OnSay;

	/** Centres the map on a spot and gathers what is round it. */
	void Show(const FVector& Centre);
	/** Gathers the pieces, threads and footprints round the centre again (states change, threads are tied). */
	void Refresh();

	const TArray<FWWMapNode>& GetNodes() const { return Nodes; }
	const TArray<FWWMapThread>& GetThreads() const { return Threads; }
	int32 FindNode(const AWWBuildPiece* Piece) const;
	/** Where a piece's card is drawn, in shares of the map's size; false when it is not on the map (or not laid out yet). */
	bool CardShare(const AWWBuildPiece* Piece, FVector2D& Out) const;
	/** The middle of the thread between two pieces, in shares; false when there is none on the map. */
	bool ThreadShare(const AWWBuildPiece* From, const AWWBuildPiece* To, FVector2D& Out) const;
	float GetSpan() const { return SpanMetres; }

	// Called by the Slate side.
	/** Lays the cards out for a map of this size: each card's centre in pixels. */
	void Layout(const FVector2f& Size) const;
	const TArray<FVector2f>& GetLaidOut() const { return LaidOut; }
	FVector2f ToPixels(const FVector2f& Metres, const FVector2f& Size) const;
	float PixelsPerMetre(const FVector2f& Size) const;
	int32 NodeAt(const FVector2f& Pixel) const;
	int32 ThreadAt(const FVector2f& Pixel) const;
	void Tie(int32 FromNode, int32 ToNode);
	void Cut(int32 Thread);
	void CutAll(int32 Node);
	void Open(int32 Node);
	void Hover(int32 Node);
	void PanBy(const FVector2f& Pixels, const FVector2f& Size);
	void ZoomBy(float Steps);
	const FSlateBrush* PictureOf(FName Def) const;
	/** Built pieces round the puzzle, as rectangles in metres (min, max). */
	const TArray<TPair<FVector2f, FVector2f>>& GetFootprints() const { return Footprints; }
	/** The wizard: where they stand (metres) and which way they face (screen degrees, 0 = east, clockwise). */
	bool WizardAt(FVector2f& OutMetres, float& OutDegrees) const;

	/** Card size in pixels. */
	static constexpr float CardSize = 58.f;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	FVector2f MetresOf(const FVector& World) const;
	AWWBuildPiece* PieceOf(int32 Node) const;

	TSharedPtr<SWWPuzzleMap> Map;
	FVector Centre = FVector::ZeroVector;
	FVector2f Pan = FVector2f::ZeroVector;
	float SpanMetres = 36.f;
	int32 Hovered = -1;
	TArray<FWWMapNode> Nodes;
	TArray<FWWMapThread> Threads;
	TArray<TPair<FVector2f, FVector2f>> Footprints;
	mutable TArray<FVector2f> LaidOut;
	mutable FVector2f LaidSize = FVector2f::ZeroVector;

	UPROPERTY() TMap<FName, TObjectPtr<UTexture2D>> Pictures;
	TMap<FName, FSlateBrush> Brushes;
};

class UButton;
class UTextBlock;
class UWWUIRelay;

/** Tab with Enchant in hand (or "Puzzle map" on a piece's enchantment): the map on a page of its own. */
UCLASS()
class ARCANEREALMS_API UWWPuzzleMapScreen : public UUserWidget
{
	GENERATED_BODY()

public:
	TFunction<void()> OnDone;
	/** A card was clicked: open that piece's enchantment (the map comes back when it is closed). */
	TFunction<void(AWWBuildPiece*)> OnOpenPiece;

	/** Shows the map round a spot; bKeepView keeps the last pan and zoom (coming back from a piece's settings). */
	void Open(const FVector& Centre, bool bKeepView);

	// For the playtests.
	UWWPuzzleMap* GetMap() const { return Map; }
	UButton* GetDoneButton() const { return DoneButton; }
	FString GetSaid() const { return Said; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	void Build();
	void Say(const FString& Text);
	UButton* AddButton(class UPanelWidget* Row, const FString& Label, TFunction<void()> Click, bool bPrimary = false);

	FString Said;
	float RefreshClock = 0.f;
	FVector Centre = FVector::ZeroVector;
	bool bOpenedOnce = false;
	UPROPERTY() TArray<TObjectPtr<UWWUIRelay>> Relays;
	UPROPERTY() TObjectPtr<UWWPuzzleMap> Map;
	UPROPERTY() TObjectPtr<UTextBlock> SayLine;
	UPROPERTY() TObjectPtr<UTextBlock> CountLine;
	UPROPERTY() TObjectPtr<UButton> DoneButton;
};
