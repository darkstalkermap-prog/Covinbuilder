// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/WWTextiles.h"
#include "Game/WWTypes.h"
#include "Textiles/WWDresser.h"
#include <vector>
#include "WWWardrobeComponent.generated.h"

class APlayerController;
class AWWBuildPiece;
class AWWTextileWorld;
class UWWDresserComponent;
class UWWKnowledgeComponent;
class UWWSaveGame;

enum class EWWPanel : uint8 { None, Wardrobe, Looks, Spin, Dye, Weave, Sew, Motif, Shop, Boutique };

/** One line of a craft panel, as the HUD draws it. */
struct FWWPanelRow
{
	FString Label;
	FString Value;
	int32 Id = 0;
	int32 Arg = 0;
	bool bSelectable = true;
	/** Grey: shown but cannot be done yet (unknown, too few materials). */
	bool bDim = false;
	bool bHeading = false;
	bool bSwatch = false;
	FLinearColor Swatch = FLinearColor::White;
	FLinearColor Swatch2 = FLinearColor::White;
};

/**
 * Everything the wizard owns and wears, and the panels of the clothier's craft: spinning, dyeing,
 * weaving, sewing and designing, the motif editor, the clothier's shop and the wizard's own boutique,
 * the wardrobe and the mirror (looks). Panels are read by the HUD and driven by the keyboard:
 * Up/Down choose a line, Left/Right change it, Enter does it, R or Backspace closes.
 */
UCLASS()
class ARCANEREALMS_API UWWWardrobeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWWWardrobeComponent();

	void Setup(UWWDresserComponent* InDresser, UWWKnowledgeComponent* InKnowledge);
	/**
	 * A first wardrobe: plain clothes, a travelling robe and hat, a little money and wool; a man's look or a woman's. Ashroad
	 * wears his own mantle and robes, hat and boots (made from his sheet) over dark wool trousers, with a spare linen tunic and belt.
	 */
	void NewWardrobe(EWWWho Who = EWWWho::Man);
	/**
	 * The look a new wizard starts with. A man: short hair, a full beard, broad shoulders, a square jaw (from behind, in a
	 * robe, long hair had made him look like a woman). A woman: the female body and skin, a fuller chest, long hair, no beard.
	 * Ashroad: his own (UWWDresserComponent::NamedLook).
	 */
	static FWWLook StartingLook(EWWWho Who);
	/** True if the look is a woman's (the body form slider past half way). */
	static bool IsWomanLook(const FWWLook& Look) { return Look.Get(0) >= 0.5f; }
	/** The named wizard this is (NAME_None: one of the player's own making). Saved with the world. */
	FName GetWizard() const { return Wizard; }
	/** Who this wizard is, as the new-world page names it: a named wizard, else a man or a woman by the look. */
	EWWWho GetWho() const;
	static FName WizardName(EWWWho Who);
	void Capture(UWWSaveGame* Save) const;
	/** False if the save has no wardrobe (made before textiles): keeps a new one. */
	bool Restore(const UWWSaveGame* Save);

	/** Dresses the body in what is worn (plus any preview). */
	void RefreshBody();
	const FWWLook& GetLook() const { return Look; }
	const WWTextiles::FInventory& GetInventory() const { return Inv; }
	/** Dye gathered from the land or ground at the workbench goes into the vats' stores. */
	void AddDye(int32 Dye, int32 Measures) { if (Dye >= 0 && Dye < WWTextiles::DyeCount && Measures > 0) { Inv.Dyes[Dye] += Measures; } }
	bool IsWorn(int32 GarmentIndex) const;

	// Panels
	static EWWPanel PanelFor(FName PieceId);
	static FString PromptFor(FName PieceId);
	void OpenPanel(EWWPanel Panel, AWWBuildPiece* At = nullptr);
	void ClosePanel();
	bool IsPanelOpen() const { return Panel != EWWPanel::None; }
	EWWPanel GetPanel() const { return Panel; }
	/** The camera turns to look at the wizard (wardrobe, mirror, design studio, trying on). */
	bool WantsStudioView() const;
	/** Reads the keys while a panel is open. Returns true if the panel used the frame's input. */
	bool HandleInput(APlayerController* PC);

	void BuildRows(TArray<FWWPanelRow>& Out, FString& Title, FString& Help) const;
	int32 GetSelectedRow() const { return Row; }
	/** Goes up by one every time a panel opens (the studio camera turns round afresh). */
	int32 GetOpenCount() const { return OpenCount; }
	/** For the picture-taking run: choose a line, and fill the bags with some yarn and cloth to work with. */
	void SetSelectedRow(int32 InRow) { Row = InRow; PreviewChanged(); }
	void GiveSampleMaterials();
	/** For the picture-taking run: makes a garment of this pattern in the given sample cloth, with trim and an embroidered
	 *  band, and wears it alone over the shirt (robe, cloak and hat taken off). */
	void CaptureWearDesign(int32 Pattern, int32 Fabric, int32 Trim, int32 Motif, int32 Placement, int32 Thread);
	/** Cloth to draw as a woven swatch next to the panel (loom and sewing table). */
	bool GetClothPreview(WWTextiles::FFabric& Out) const;
	/** Motif editor: the motif and cursor. */
	const WWTextiles::FMotif& GetEditMotif() const { return EditMotif; }
	FIntPoint GetMotifCursor() const { return FIntPoint(CurX, CurY); }
	bool GetMotif(int32 Index, WWTextiles::FMotif& Out) const;
	FString MotifName(int32 Index) const;

	static FString Money(int64 Bits);
	static FString ColourWord(const WWTextiles::FColour& Colour);
	static FString Describe(const WWTextiles::FFabric& F);

	/** Named colours offered for trim, thread and woven figures. */
	struct FPaletteColour { const TCHAR* Name; WWTextiles::FColour Colour; };
	static const TArray<FPaletteColour>& Palette();

private:
	int32 OpenCount = 0;
	// Row ids.
	enum ERow : int32
	{
		RInfo, RWear, RLookSkin, RLookTone, RLookEyes, RLookHair, RLookHairCol, RLookBeard, RLookBeardCol, RLookSlider,
		RSpinFibre, RSpinHanks, RSpinStart, RSpinCare, RSpinWeight, RSpinBlend, RSpinShare, RSpinLot,
		RDyeYarn, RDyeHanks, RDyeA, RDyeAmtA, RDyeB, RDyeAmtB, RDyeMordant, RDyeTemp, RDyeGo,
		RWeaveWarp, RWeaveWeft, RWeaveHanks, RWeaveKind, RWeaveDensity, RWeaveMotif, RWeaveFigure, RWeaveCare, RWeaveGo,
		RSewDesign, RSewPattern, RSewSimple, RSewParam, RSewFabric, RSewLining, RSewTrim, RSewTrimCol, RSewEmMotif, RSewEmPlace,
		RSewEmThread, RSewEmCol, RSewDraw, RSewEnchant, RSewName, RSewSave, RSewGo,
		RShopTab, RShopBuy, RShopSell, RShopLesson, RShopBook, RShopCommission, RShopCollect,
		RBoutTill, RBoutStock, RBoutLine,
	};

	void Adjust(const FWWPanelRow& R, int32 Dir);
	void Activate(const FWWPanelRow& R);
	void HandleMotifInput(APlayerController* PC);

	bool Knows(const char* Topic) const;
	/** Knows it, or learns it now by doing (a dye tried in the vat); false if it cannot be understood yet. */
	bool KnowsOrTries(const char* Topic);
	void Practise(const char* Topic);
	void Say(const FString& Text, float Seconds = 4.f) const;
	void PassTime(float Hours) const;
	AWWTextileWorld* TextileWorld() const;
	float Care() const { return bCareful ? 1.f : 0.45f; }

	void Wear(int32 GarmentIndex, bool bOn);
	void RemoveGarment(int32 GarmentIndex);
	void ResetDesign(int32 Pattern);
	WWTextiles::FGarment DesignPreview() const;
	/** The garment shown on the body while the panel is open (sewing design, shop item); -1 slot when none. */
	bool PreviewGarment(WWTextiles::FGarment& Out) const;
	void PreviewChanged();
	FString GarmentLine(const WWTextiles::FGarment& G) const;
	void Lessons(TArray<FString>& Ids, TArray<int32>& Prices) const;
	void ClampSelections();

	UPROPERTY() TObjectPtr<UWWDresserComponent> Dresser;
	UPROPERTY() TObjectPtr<UWWKnowledgeComponent> Knowledge;

	WWTextiles::FInventory Inv;
	FWWLook Look;
	FName Wizard;
	int32 Worn[WWTextiles::SlotCount];
	std::vector<WWTextiles::FGarment> Designs;
	std::vector<WWTextiles::FMotif> Motifs;
	TArray<FString> Recipes;

	EWWPanel Panel = EWWPanel::None;
	EWWPanel ReturnPanel = EWWPanel::None;
	TWeakObjectPtr<AWWBuildPiece> Station;
	int32 Row = 0;
	int32 ShopRowSeen = -1;

	// Choices at the stations.
	bool bCareful = true;
	int32 SpinFibre = WWTextiles::Wool, SpinHanks = 2, SpinWeight = WWTextiles::Medium, SpinBlend = -1;
	float SpinShare = 0.5f;
	int32 DyeYarn = 0, DyeHanks = 1, DyeA = WWTextiles::Walnut, DyeB = -1, DyeMordant = WWTextiles::Alum;
	float DyeAmtA = 0.6f, DyeAmtB = 0.3f, DyeTemp = 80.f;
	int32 WarpYarn = 0, WeftYarn = 0, WeaveHanks = 1, WeaveKind = WWTextiles::PlainWeave, WeaveDensity = WWTextiles::Standard, WeaveMotif = -1, FigureColour = 0;
	WWTextiles::FGarment Design;
	int32 SewFabric = 0, SewLining = -1, DesignSlot = -1, EmMotif = -1, EmPlacement = WWTextiles::AtHem, EmThread = WWTextiles::SilkThread, EmColour = 0, TrimColour = 0, Enchant = -1;
	bool bSimple = false;
	int32 ShopTab = 0;
	WWTextiles::FMotif EditMotif;
	int32 CurX = 0, CurY = 0;
};
